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
    const auto& reference = w.clear_noon_light;
    for (size_t i=0; i<3; ++i)
        if (!std::isfinite(reference[i]) || reference[i]<=.0001f ||
            !std::isfinite(energy[i]) || energy[i]<0.f)
            return neutral;
    WorldLightTint result=neutral;
    for (size_t i=0; i<3; ++i)
        result[i]=std::clamp(energy[i]/reference[i],.08f,1.6f);
    return result;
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
} // namespace sunset
