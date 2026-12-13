#pragma once
#include "sunset_weather.h"
#include <string>
#include <string_view>

namespace sunset {
struct PostLutResource {std::string_view name; uint32_t hash; const char* file;};
inline constexpr PostLutResource kPostLuts[]={
    {"FILTER_CARBON0",0x533f27e9u,"533f27e9.dds"},
    {"FILTER_CARBON1",0x533f27eau,"533f27ea.dds"},
    {"FILTER_CARBON2",0x533f27ebu,"533f27eb.dds"},
    {"FILTER_DEFAULT",0xa8b46e29u,"a8b46e29.dds"},
    {"FILTER_WORLD0",0xcd51413cu,"cd51413c.dds"},
    {"FILTER_WORLD1",0xcd51413du,"cd51413d.dds"},
    {"FILTER_WORLD2",0xcd51413eu,"cd51413e.dds"},
};
inline const PostLutResource* FindPostLut(std::string_view name) noexcept {
    for(const auto& r:kPostLuts)if(r.name==name)return &r;
    return nullptr;
}
// 32^3 RGB cube: R across, G within each row of 32, B selects the slice.
// Archive data confirms this axis order. PC interpolation is not recovered.
inline bool ValidPostLut(const std::array<uint8_t,128>& h,uint64_t size) noexcept {
    auto word=[&](unsigned p){return uint32_t(h[p])|(uint32_t(h[p+1])<<8)|
        (uint32_t(h[p+2])<<16)|(uint32_t(h[p+3])<<24);};
    return size==128+32*1024*4 && word(0)==0x20534444 && word(4)==124 &&
        word(12)==1024 && word(16)==32 && word(28)<=1 && word(76)==32 &&
        (word(80)&0x40)!=0 && word(84)==0 && word(88)==32 &&
        word(92)==0x00ff0000 && word(96)==0x0000ff00 && word(100)==0x000000ff &&
        word(112)==0;
}
struct PostParams {
    WeatherVector bloom{};    // power, threshold, enabled, valid
    WeatherVector exposure{}; // key, min, max, enabled
    WeatherVector rays{};     // RGB, enabled
};
inline PostParams BuildPostParams(const WeatherState& w,bool bloom,bool exposure,bool rays) noexcept {
    PostParams p{};
    const float power=w.At(WeatherField::BloomPower)[0], threshold=w.At(WeatherField::BloomThreshold)[0];
    if(std::isfinite(power) && power>=0 && std::isfinite(threshold) && threshold>=0)
        p.bloom={std::clamp(power,0.f,8.f),std::clamp(threshold,0.f,16.f),bloom?1.f:0.f,1.f};
    const float key=w.At(WeatherField::ExposureKey)[0], lo=w.At(WeatherField::ExposureMin)[0],
                hi=w.At(WeatherField::ExposureMax)[0];
    if(exposure && std::isfinite(key) && key>0 && std::isfinite(lo) && lo>0 &&
       std::isfinite(hi) && hi>=lo)
        p.exposure={std::clamp(key,0.001f,4.f),std::clamp(lo,0.05f,8.f),
                    std::clamp(hi,0.05f,8.f),1.f};
    const auto& color=w.At(WeatherField::GodRaysColor);
    // Stock keyframes have alpha=0 even with nonzero RGB; alpha convention
    // is unknown. Do not interpret it as opacity in this compatibility pass.
    if(rays && w.time>=.25 && w.time<.75 && std::isfinite(w.rain)){
        for(unsigned i=0;i<3;++i){
            if(!std::isfinite(color[i])||color[i]<0){p.rays={};return p;}
            p.rays[i]=std::clamp(color[i],0.f,2.f)*(1.f-std::clamp(w.rain,0.f,1.f));
        }
        p.rays[3]=p.rays[0]+p.rays[1]+p.rays[2]>0?1.f:0.f;
    }
    return p;
}
inline float BloomIntensity(float guest,const WeatherVector& p) noexcept {
    if(p[3]!=1.f || !std::isfinite(guest) || guest<0.f)return guest;
    return p[2]==1.f?guest*p[0]:0.f;
}
inline bool PostReplace(std::string& s,std::string_view old,std::string_view next){
    auto pos=s.find(old);
    if(pos==s.npos || s.find(old,pos+old.size())!=s.npos)return false;
    s.replace(pos,old.size(),next);
    return true;
}
// Opt-in LDR compatibility pass. No HDR history, depth or occlusion texture.
// Sample final game frame (including guest HUD) before Android/ImGui UI.
// Existing AA, user filters and gamma remain in their original order.
inline std::string PostPresentHlsl(std::string s){
    if(!PostReplace(s,"float4 src; float4 post; };",
        "float4 src; float4 post; float4 ssExposure; float4 ssRays; float4 ssSun; float4 ssBloom; float4 ssFilter; };"))return {};
    const std::string entry="float4 psmain(O i) : SV_Target {";
    const std::string helper=R"HLSL(
Texture2D ssColorCube : register(t2);
float3 ssCube(float3 c){
    // Use Load instead of a sampler: explicit trilinear interpolation with
    // no bleed between slices and no mip/filter-state dependencies.
    float3 p=saturate(c)*31.0;
    int3 a=int3(floor(p)), b=min(a+1,31);
    float3 f=frac(p);
    float3 c00=lerp(ssColorCube.Load(int3(a.x,a.y+32*a.z,0)).rgb,
                     ssColorCube.Load(int3(b.x,a.y+32*a.z,0)).rgb,f.x);
    float3 c10=lerp(ssColorCube.Load(int3(a.x,b.y+32*a.z,0)).rgb,
                     ssColorCube.Load(int3(b.x,b.y+32*a.z,0)).rgb,f.x);
    float3 c01=lerp(ssColorCube.Load(int3(a.x,a.y+32*b.z,0)).rgb,
                     ssColorCube.Load(int3(b.x,a.y+32*b.z,0)).rgb,f.x);
    float3 c11=lerp(ssColorCube.Load(int3(a.x,b.y+32*b.z,0)).rgb,
                     ssColorCube.Load(int3(b.x,b.y+32*b.z,0)).rgb,f.x);
    return lerp(lerp(c00,c10,f.y),lerp(c01,c11,f.y),f.z);
}
float3 ssBright(float2 uv){
    float3 c=Tap(saturate(uv));
    // Weather threshold is HDR-valued; map it to LDR monotonically.
    // This is supplementary highlight bloom, not the original PC HDR extraction.
    float t=ssBloom.y/(1.0+ssBloom.y);
    return c*smoothstep(t,min(t+0.15,1.0),Luma(c));
}
float3 ssPost(float3 c,float2 uv){
    if(ssBloom.z>0 && ssBloom.w>0 && ssBloom.x>0){
        float2 r=src.xy*5.0;
        float3 glow=ssBright(uv+float2(r.x,0))+ssBright(uv-float2(r.x,0))
                   +ssBright(uv+float2(0,r.y))+ssBright(uv-float2(0,r.y));
        c+=glow*(0.04*ssBloom.x);
    }
    if(ssRays.w>0 && ssSun.z>0){
        // Screen-space radial bright-source scattering, not volumetric rays.
        float2 toward=ssSun.xy-uv;
        float3 accum=0;
        [unroll] for(int n=1;n<=8;n++){
            float2 sampleUV=uv+toward*(float(n)/9.0);
            float3 sampleRGB=Tap(saturate(sampleUV));
            float bright=smoothstep(0.65,1.0,Luma(sampleRGB));
            accum+=sampleRGB*bright*(1.0-float(n)/10.0);
        }
        float solar=smoothstep(0.60,0.95,Luma(Tap(ssSun.xy)));
        c+=accum*(0.08/8.0)*ssRays.rgb*solar;
    }
    if(ssExposure.w>0){
        // Spatial LDR luminance estimate; identical 9 samples at every pixel.
        // No time adaptation or HDR exposure history is claimed.
        float avg=0;
        [unroll] for(int y=0;y<3;y++)
            [unroll] for(int x=0;x<3;x++)
                avg+=Luma(Tap((float2(x,y)+0.5)/3.0));
        avg/=9.0;
        float gain=clamp(ssExposure.x/max(avg,0.025),ssExposure.y,ssExposure.z);
        c*=gain;
    }
    if(ssFilter.x>0)c=lerp(c,ssCube(c),saturate(ssFilter.x));
    return c;
}
)HLSL";
    if(!PostReplace(s,entry,helper+entry))return {};
    if(!PostReplace(s,"    float3 c = Source(uv, px);",
        "    float3 c = ssPost(Source(uv, px),uv);"))return {};
    return s;
}
} // namespace sunset
