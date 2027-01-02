#include "sunset_fog.h"
#include <algorithm>
#include <cmath>
namespace sunset {
namespace {
constexpr float kReferenceStart=150.f, kReferenceEnd=500.f;
constexpr float kReferencePower=.5f, kReferenceExponent=.8f;
bool Range(float start,float end) noexcept {
    return std::isfinite(start)&&std::isfinite(end)&&start>=0&&end>start+1.f&&end<=100000.f;
}
float Sat(float x) noexcept { return std::clamp(x,0.f,1.f); }
bool ReplaceOne(std::string& s,const std::string& from,const std::string& to) {
    auto p=s.find(from);
    if(p==std::string::npos||s.find(from,p+from.size())!=std::string::npos)return false;
    s.replace(p,from.size(),to);return true;
}
}
float NightModeBlend(double time) noexcept {
    // Start before sunset so the road stays visible as direct sun vanishes.
    // Fully active by 0.76, fading back to daylight from 0.24 to 0.29.
    if (!std::isfinite(time) || time < 0 || time > 1) return 0.f;
    const float t = Sat(float((std::abs(time - .5) - .21) / .05));
    return t * t * (3.f - 2.f * t);
}
bool ValidFog(const FogParams& p) noexcept {
    return Range(p[0],p[1])&&std::isfinite(p[2])&&p[2]>=0&&p[2]<=8&&
           std::isfinite(p[3])&&p[3]>=.05f&&p[3]<=8;
}
FogParams BuildFog(const WeatherState& w) noexcept {
    FogParams p={w.At(WeatherField::FogStart)[0],w.At(WeatherField::FogEnd)[0],
                 w.At(WeatherField::FogPower)[0],w.At(WeatherField::FogExponent)[0]};
    return ValidFog(p)?p:FogParams{};
}
WorldLightTint BuildWorldLightTint(const WeatherState& w) noexcept {
    constexpr WorldLightTint neutral{1.f,1.f,1.f,0.f};
    const auto energy = WorldLightEnergy(w);
    const float night = NightModeBlend(w.time);
    WorldLightTint result=neutral;
    for (size_t i=0; i<3; ++i) {
        // Match the diffuse weight in WorldLightEnergy on non-directional draws.
        const float reference = w.clear_noon_light[i] - .35f * night * w.clear_noon_diffuse[i];
        if (!std::isfinite(reference) || reference<=.0001f ||
            !std::isfinite(energy[i]) || energy[i]<0.f)
            return neutral;
        result[i]=std::lerp(std::clamp(energy[i]/reference,.08f,1.6f), 1.f, kNightBaseLight * night);
    }
    return result;
}
WorldLightTint BuildCarLightTint(const CarLightSample& now,const CarLightSample& noon) noexcept {
    constexpr WorldLightTint invalid{1.f,1.f,1.f,0.f};
    if(now[0][3]!=1.f||noon[0][3]!=1.f)return invalid;
    WorldLightTint result=invalid;
    for(size_t i=0;i<3;++i){
        const float value=now[0][i]+.35f*now[1][i];
        const float reference=noon[0][i]+.35f*noon[1][i];
        if(!std::isfinite(value)||value<0.f||!std::isfinite(reference)||reference<=.0001f)
            return invalid;
        result[i]=std::clamp(value/reference,.08f,1.6f);
    }
    result[3]=1.f;
    return result;
}
WeatherVector BuildCarSpecularScale(const CarLightSample& now,const CarLightSample& noon) noexcept {
    constexpr WeatherVector invalid{1.f,1.f,1.f,0.f};
    if(now[0][3]!=1.f||noon[0][3]!=1.f)return invalid;
    WeatherVector result=invalid;
    for(size_t i=0;i<3;++i){
        const float value=now[2][i],reference=noon[2][i];
        if(!std::isfinite(value)||value<0.f||!std::isfinite(reference)||reference<=.0001f)
            return invalid;
        result[i]=std::clamp(value/reference,0.f,8.f);
    }
    result[3]=1.f;
    return result;
}
bool IsCarLightingKey(uint64_t vertex_hash,uint64_t vertex_key,uint32_t tex_modes) noexcept {
    // Observed 32-byte position/UV/float3 reflective layout. The fingerprint
    // alone does not establish identity: the verified combiner and pass are required.
    return vertex_hash==0xD8F3D0B9331BA0BFull &&
           vertex_key==0xF6C536D80BC9BD6Cull && tex_modes==0x00021061u;
}
bool IsVerifiedCarMaterial(uint32_t count,uint32_t final_efg,
    const uint32_t* rgb_in,const uint32_t* rgb_out) noexcept {
    return (count&0xffu)==3u && final_efg==0x00001c00u &&
        rgb_in[0]==0x0804090au && rgb_out[0]==0x000000cdu &&
        rgb_in[1]==0x0c20051cu && rgb_out[1]==0x00000c00u &&
        rgb_in[2]==0x0c201c0du && rgb_out[2]==0x00000c00u;
}
DirectionalEnergy BuildDirectionalEnergy(const WeatherState& w) noexcept {
    DirectionalEnergy e{};
    const auto total=WorldLightEnergy(w);
    const auto diffuse=WorldDiffuseEnergy(w);
    const float night = NightModeBlend(w.time);
    const float base = kNightBaseLight * night;
    for(size_t i=0;i<3;++i){
        const float ambient=total[i]-.35f*diffuse[i];
        const float ref=w.clear_noon_light[i]-.35f*w.clear_noon_diffuse[i];
        if(!std::isfinite(ambient)||!std::isfinite(ref)||
           !std::isfinite(diffuse[i])||!std::isfinite(w.clear_noon_diffuse[i])||
           diffuse[i]<0.f||w.clear_noon_diffuse[i]<0.f||
           ambient<-.0001f||ref<=.0001f)return {};
        // Asphalt already contains the game's baked shading. Bring ambient
        // back towards a 1:1 multiplier before the cool Visual Look pass.
        e[0][i]=std::lerp(std::max(ambient,0.f), ref, base);
        e[1][i]=diffuse[i]*(1.f-base);
        e[2][i]=ref;
        e[3][i]=w.clear_noon_diffuse[i]*(1.f-night);
    }
    e[0][3]=1.f;
    return e;
}
WorldLightTint DirectionalTint(const DirectionalEnergy& e,
    const WeatherVector& n,const WeatherVector& sun,
    const WorldLightTint& fallback) noexcept {
    if(e[0][3]!=1.f)return fallback;
    float len2=0.f, dot=0.f;
    for(size_t i=0;i<3;++i){len2+=n[i]*n[i];dot+=n[i]*sun[i];}
    if(!std::isfinite(len2)||len2<1e-8f||!std::isfinite(dot))return fallback;
    const float inv=1.f/std::sqrt(len2);
    const float lambert=sun[2]>0.f?Sat(dot*inv):0.f;
    const float noon=Sat(n[2]*inv);
    WorldLightTint out=fallback;
    for(size_t i=0;i<3;++i){
        const float reference=e[2][i]+e[3][i]*noon;
        const float value=e[0][i]+e[1][i]*lambert;
        if(!std::isfinite(reference)||reference<=.0001f||
           !std::isfinite(value))return fallback;
        out[i]=std::clamp(value/reference,.08f,1.6f);
    }
    return out;
}
bool IsDirectionalWorldKey(uint64_t key) noexcept {
    // Observed opaque world combiner layouts from the M5B1A device logs.
    // The 32-byte reflection-like layout is deliberately not included.
    switch(key){
        case 0xBDB879C96EFED928ull:
        case 0x0F3C0919FD98CCE9ull:
        case 0x3BA1C8E7E6A52FAEull:
        case 0x6257DE7E28B2B3E1ull:
        case 0x537640AEF0E0189Aull: return true;
        default: return false;
    }
}
FogUniform MakeFogUniform(const FogParams& p,float start,float end,
                          const WorldLightTint& light) noexcept {
    FogUniform u{};
    // Lighting remains usable even when fog parameters cannot be used.
    for (size_t i=0; i<3; ++i)
        u.light[i]=std::isfinite(light[i])?std::clamp(light[i],.08f,1.6f):1.f;
    if(!ValidFog(p))return u;
    const bool guest=Range(start,end);
    u.params=p;
    u.reference={guest?start:kReferenceStart,guest?end:kReferenceEnd,guest?0.f:1.f,0.f};
    return u;
}
float RemapFogAmount(float amount,const FogUniform& u) noexcept {
    if(!std::isfinite(amount))return 0;
    amount=Sat(amount);
    if(!ValidFog(u.params)||!Range(u.reference[0],u.reference[1]))return amount;
    const auto& p=u.params;
    // Use only the old fogged portion of the scene. No fog is introduced where
    // the guest supplied zero amount; the original distance cannot be recovered there.
    const float proxy=u.reference[0]+amount*(u.reference[1]-u.reference[0]);
    const float t=Sat((proxy-p[0])/(p[1]-p[0]));
    const float gate=Sat(amount/.05f);
    const float result=std::pow(t,p[3]/kReferenceExponent)*(p[2]/kReferencePower);
    return std::min(Sat(result),gate);
}
std::string FogPixelHlsl(std::string s, bool no_fog) {
    if(!ReplaceOne(s,"    float4 vattr[16];\n","    float4 vattr[16];\n    float4 sunset_fog;\n    float4 sunset_fog_reference;\n    float4 sunset_world_light;\n"))return {};
    // The no-fog key is the ordinary SDK world key with final A cleared.
    // Do not accidentally promote an unrelated shader with a similar layout.
    if (no_fog) {
        constexpr const char* old="outc.rgb = max(float4(0,0,0,0).rgb, 0) + lerp(max(r0.rgb, 0), max(pc[16].rgb, 0), max(float4(0,0,0,0).rgb, 0));\n";
        constexpr const char* replacement="outc.rgb = max(r0.rgb,0)*sunset_world_light.rgb;\n";
        if(!ReplaceOne(s,old,replacement))return {};
        return s;
    }
    // modulate shaded world RGB before fog composition; preserve final alpha
    // and intermediate combiners.
    constexpr const char* old="outc.rgb = max(float4(0,0,0,0).rgb, 0) + lerp(max(r0.rgb, 0), max(pc[16].rgb, 0), max(fogin.aaa, 0));\n";
    constexpr const char* replacement=R"HLSL(    float guestAmount=saturate(fogin.a);
    float proxyDistance=lerp(sunset_fog_reference.x,sunset_fog_reference.y,guestAmount);
    float amount=saturate((proxyDistance-sunset_fog.x)/max(sunset_fog.y-sunset_fog.x,1.0));
    amount=min(saturate(pow(amount,sunset_fog.w/0.8)*(sunset_fog.z/0.5)),saturate(guestAmount/0.05));
    float3 litWorld=max(r0.rgb,0)*sunset_world_light.rgb;
    outc.rgb = lerp(litWorld,max(pc[16].rgb,0),amount);
)HLSL";
    if(!ReplaceOne(s,old,replacement))return {};
    return s;
}
std::string CarMaterialPixelHlsl(std::string s) {
    // Only call for the identity-probed RGB combiner sequence. Stage 0:
    // r0=t0*v0, r1=t1*t2. Stage 1 adds vertex specular v1*r0.a to r0.
    // Stage 2 adds r1*r0.a (environment). Preserve the stage clamps,
    // alpha combiners, cubemap fetch and fog composition.
    if(!ReplaceOne(s,"    float4 sunset_world_light;\n",
        "    float4 sunset_world_light;\n    float4 sunset_car_specular_scale;\n"))return {};
    constexpr const char* stage1=
        "float3 msc = clamp((float3)((max(r0.rgb, 0) * (1 - saturate(float4(0,0,0,0).rgb))) + (max(v1.rgb, 0) * max(r0.aaa, 0))), -1, 1);\n";
    constexpr const char* stage1_lit=
        "float3 msc = clamp((float3)((max(r0.rgb, 0) * (1 - saturate(float4(0,0,0,0).rgb)) * sunset_world_light.rgb) + (max(v1.rgb, 0) * max(r0.aaa, 0) * sunset_car_specular_scale.rgb)), -1, 1);\n";
    if(!ReplaceOne(s,stage1,stage1_lit))return {};
    // Remove the old post-combiner whole-material tint, now applied only
    // to the body term. Do not tint the environment term a second time.
    if(!ReplaceOne(s,"max(r0.rgb,0)*sunset_world_light.rgb","max(r0.rgb,0)"))return {};
    return s;
}
std::string DirectionalPixelHlsl(std::string s) {
    if(!ReplaceOne(s,"    float4 sunset_world_light;\n",
        "    float4 sunset_world_light;\n    float4 sunset_directional[9];\n"))return {};
    const std::string entry="float4 main(VOut i, bool front : SV_IsFrontFace) : SV_Target {\n";
    const std::string helper=R"HLSL(
float3 sunset_directional_tint(float4 pixel) {
    float3 fallback=sunset_world_light.rgb;
    float4 rect=sunset_directional[4];
    if(rect.z<=0 || rect.w<=0 || sunset_directional[5].w!=1) return fallback;
    // The SDK's vertex epilogue supplies perspective clip W. Vulkan fragment
    // position W is its reciprocal. Rebuild camera-relative world position
    // using the same player camera basis and projection as the sky.
    float2 ndc=(pixel.xy-rect.xy)/rect.zw*2.0-1.0;
    float3 ray=sunset_directional[3].xyz
        +sunset_directional[1].xyz*ndc.x*sunset_directional[1].w
        +sunset_directional[2].xyz*ndc.y*sunset_directional[2].w;
    float3 worldPos=ray/max(pixel.w,1e-8);
    float3 dx=ddx(worldPos), dy=ddy(worldPos);
    float3 n=cross(dx,dy);
    float len2=dot(n,n);
    if(!(pixel.w>1e-8) || !(len2>1e-14) || !(len2<1e20))return fallback;
    n*=rsqrt(len2);
    // Geometric orientation only: face the visible side of the surface.
    if(dot(n,worldPos)>0)n=-n;
    float3 sun=sunset_directional[0].xyz;
    float lambert=sun.z>0?saturate(dot(n,sun)):0;
    float noon=saturate(n.z);
    float3 reference=sunset_directional[7].rgb+sunset_directional[8].rgb*noon;
    float3 value=sunset_directional[5].rgb+sunset_directional[6].rgb*lambert;
    if(any(reference<=0.0001))return fallback;
    return clamp(value/reference,0.08,1.6);
}
)HLSL";
    if(!ReplaceOne(s,entry,helper+entry+
        "    float3 ssWorldTint=sunset_directional_tint(i.pos);\n"))return {};
    if(!ReplaceOne(s,"max(r0.rgb,0)*sunset_world_light.rgb",
        "max(r0.rgb,0)*ssWorldTint"))return {};
    return s;
}
} // namespace sunset
