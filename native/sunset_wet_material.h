#pragma once
#include "sunset_weather.h"
#include <string>
#include <string_view>

namespace sunset {
// x=road wetness, y=precipitation, z=RoadMaskIntensity, w=valid.
// Independent drying and rain blending come from the original weather engine.
inline WeatherVector WetSurfaceParams(const WeatherState& w) noexcept {
    const float mask=w.At(WeatherField::RoadMaskIntensity)[0];
    if(!std::isfinite(w.wetness)||!std::isfinite(w.rain)||!std::isfinite(mask)||mask<0)return {};
    return {std::clamp(w.wetness,0.f,1.f),std::clamp(w.rain,0.f,1.f),std::clamp(mask,0.f,4.f),1.f};
}
inline WeatherVector WaterSpecularParams(const WeatherState& w) noexcept {
    auto c=w.At(WeatherField::WaterColor);
    const float p=w.At(WeatherField::WaterSpecularPower)[0];
    if(!std::isfinite(p)||p<=0)return {};
    for(unsigned i=0;i<3;++i){
        if(!std::isfinite(c[i])||c[i]<0)return {};
        c[i]=std::clamp(c[i],0.f,4.f);
    }
    c[3]=std::clamp(p,1.f,1024.f);
    return c;
}
// Restrict wet road material to explicit pavement names; don't coat grass,
// sidewalks, dirt, or interior pavement. Not a tunnel-volume test.
inline bool WetRoadMaterial(std::string_view n) noexcept {
    return n.starts_with("TRNS_ALL_") && n.find("_PAVEMENT")!=n.npos &&
        n.find("_INT_")==n.npos && n.find("_PED_")==n.npos;
}
inline bool WetReplace(std::string& s,std::string_view old,std::string_view replacement){
    auto p=s.find(old);
    if(p==s.npos || s.find(old,p+old.size())!=s.npos)return false;
    s.replace(p,old.size(),replacement);
    return true;
}
// Modes 10/11 build on the verified world normal/specular shader.
// Compatibility wet BRDF: original water parameters, bounded albedo response;
// not a recovered PC shader or a substitute for a planar reflection target.
inline std::string WetWorldPixelHlsl(std::string s) {
    if(!WetReplace(s,"    float4 sunset_world_specular;\n",
        "    float4 sunset_world_specular;\n    float4 ssWet;\n    float4 ssWater;\n"))return {};
    if(!WetReplace(s,"    float3 spec=0;\n",
        "    float wet=saturate(ssWet.x*ssWet.z);\n"
        "    diffuse*=lerp(1.0,0.72,wet);\n"
        "    float3 spec=0;\n"))return {};
    if(!WetReplace(s,"        spec=specMask*sunset_world_specular.rgb*highlight;\n",
        "        float waterHighlight=pow(saturate(dot(reflect(-L,normalize(lerp(mapped,N,wet*0.5))),V)),ssWater.w);\n"
        "        spec=specMask*sunset_world_specular.rgb*lerp(highlight.xxx,waterHighlight*ssWater.rgb,wet);\n"))return {};
    return s;
}
// Modes 12/13 retain dry geometry/normal map, mode 14 samples the original
// rain-normal texture using the compatible vehicle diffuse UV. The rain
// normal is blended toward a flat tangent-space normal as precipitation dries.
inline std::string WetCarPixelHlsl(std::string s,bool drops) {
    if(!WetReplace(s,"    float4 ssCarPower;\n",
        "    float4 ssCarPower;\n    float4 ssWet;\n    float4 ssWater;\n"))return {};
    if(drops && !WetReplace(s,"    float3 mapN=ssCarNormal.Sample(smp0,uv).rgb*2.0-1.0;\n",
        "    float3 mapN=lerp(float3(0,0,1),ssCarNormal.Sample(smp0,uv).rgb*2.0-1.0,saturate(ssWet.y));\n"))return {};
    // Only the verified stage-2 environment contribution, not the whole car.
    // Preserve alpha and the guest cubemap lookup; raise its weight when wet.
    if(!WetReplace(s,"float3 msc = clamp((float3)((max(r0.rgb, 0) * (1 - saturate(float4(0,0,0,0).rgb))) + (max(r0.aaa, 0) * max(r1.rgb, 0))), -1, 1);\n",
        "float3 msc = clamp((float3)((max(r0.rgb, 0) * (1 - saturate(float4(0,0,0,0).rgb))) + (max(r0.aaa, 0) * max(r1.rgb, 0) * (1.0 + 0.35*saturate(ssWet.x)))), -1, 1);\n"))return {};
    if(!WetReplace(s,"ssCarPower.w):0.0;",
        "lerp(ssCarPower.w,ssWater.w,saturate(ssWet.x))):0.0;"))return {};
    return s;
}
// Only an existing, identified road-reflection draw with an additive or
// ordinary src-alpha blend may use this path. Do not manufacture reflection
// geometry or modulate the whole opaque world.
inline std::string WetReflectionPixelHlsl(std::string s,bool alpha) {
    if(!WetReplace(s,"    float4 vattr[16];\n",
        "    float4 vattr[16];\n    float4 ssWet;\n"))return {};
    const std::string tail=alpha?
        "alphatest(outc.a);\noutc.a *= saturate(ssWet.x*ssWet.z);\n":
        "alphatest(outc.a);\noutc.rgb *= saturate(ssWet.x*ssWet.z);\n";
    if(!WetReplace(s,"alphatest(outc.a);\n",tail))return {};
    return s;
}
} // namespace sunset
