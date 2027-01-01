#pragma once
#include "sunset_weather.h"
#include <charconv>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <string>
#include <string_view>

namespace sunset {
// SunSet 1.15.2 names two replacement images and two masks as the
// material. GetTextureInfo still uses the original Xbox diffuse names.
inline constexpr std::string_view GuestLightTexture(std::string_view name) noexcept {
    if (name == "ARC_FLATTHINTOWER_A_RB_R") return "ARC_FLATTHINTOWER_A_RB";
    if (name == "LICENSEPLATE_T") return "LICENSEPLATE";
    if (name == "ARC_CAMPUS_RESIDENCE1_M") return "ARC_CAMPUS_RESIDENCE1";
    if (name == "ARC_FANCYBUILDINGB_M") return "ARC_FANCYBUILDINGB";
    return name;
}
inline constexpr bool IsWindowMask(std::string_view mask) noexcept {
    return mask.ends_with("_M") && (mask.starts_with("ARC_") || mask.starts_with("PAN_"));
}

// Original texture name hash; literal 0x-prefixed rules use their numeric ID.
inline uint32_t LightTextureHash(std::string_view name) noexcept {
    if(name.starts_with("0x") || name.starts_with("0X")){
        name.remove_prefix(2);
        uint32_t h=0;
        auto [end,ec]=std::from_chars(name.data(),name.data()+name.size(),h,16);
        return ec==std::errc{} && end==name.data()+name.size()?h:0;
    }
    if(name.empty())return 0;
    uint32_t h=0xffffffffu;
    for(unsigned char ch:name)h=h*33u+ch;
    return h;
}
// x=world lights, y=TextureLightPower, z=CarLightsPower, w=valid.
inline WeatherVector LocalLightParams(const WeatherState& w) noexcept {
    const float tex=w.At(WeatherField::TextureLightPower)[0];
    const float car=w.At(WeatherField::CarLightsPower)[0];
    if(!std::isfinite(tex)||!std::isfinite(car)||tex<0||car<0)return {};
    return {w.world_lights?1.f:0.f,std::clamp(tex,0.f,8.f),std::clamp(car,0.f,8.f),1.f};
}
inline uint32_t HeadlightBeamColor(const VehicleLightProfile& p,float power) noexcept {
    if(!std::isfinite(p.intensity)||p.intensity<0||!std::isfinite(power)||power<0)return 0x48fff4d8u;
    uint32_t c=0;
    for(float x:p.color){
        if(!std::isfinite(x)||x<0)return 0x48fff4d8u;
        c=(c<<8)|uint32_t(std::lround(std::clamp(x,0.f,1.f)*255.f));
    }
    // Existing guest projection alpha, scaled by PC intensity relative to
    // the supplied default 2.0. This is not a world-space spotlight.
    const auto a=uint32_t(std::lround(std::clamp(72.f*(p.intensity/2.f)*power,0.f,255.f)));
    return (a<<24)|c;
}
inline WeatherVector EmissiveEnergy(const EmissiveRule& r,const WeatherVector& lights) noexcept {
    if(lights[3]!=1.f || (!r.always_on && lights[0]!=1.f) ||
       !std::isfinite(r.brightness) || r.brightness<0)return {};
    const float strength=std::clamp(r.brightness,0.f,8.f)*(r.ignore_weather?1.f:lights[1]);
    WeatherVector result{};
    for(size_t i=0;i<3;++i){
        if(!std::isfinite(r.color[i])||r.color[i]<0)return {};
        result[i]=std::clamp(r.color[i]*strength,0.f,8.f);
    }
    result[3]=1.f;
    return result;
}
struct EmissiveBinding {
    uint32_t width=0,height=0,format=0,rule=0;
    bool ambiguous=false;
    bool operator==(const EmissiveBinding&) const = default;
};
using EmissiveBindings=std::unordered_map<uint32_t,EmissiveBinding>;
inline std::mutex g_emissive_bindings_mutex;
inline std::shared_ptr<const EmissiveBindings> g_emissive_bindings;
inline void AddEmissiveBinding(EmissiveBindings& out,uint32_t data,EmissiveBinding b){
    if(!data||!b.width||!b.height)return;
    auto [it,inserted]=out.emplace(data,b);
    if(!inserted && (it->second.rule!=b.rule || it->second.width!=b.width ||
        it->second.height!=b.height || it->second.format!=b.format))it->second.ambiguous=true;
}
inline void PublishEmissiveBindings(EmissiveBindings out){
    std::shared_ptr<const EmissiveBindings> next;
    {
        std::lock_guard lock(g_emissive_bindings_mutex);
        if(g_emissive_bindings && *g_emissive_bindings==out)return;
        next=std::make_shared<const EmissiveBindings>(std::move(out));
        g_emissive_bindings.swap(next);
    }
}
inline const EmissiveRule* MatchEmissive(const Config& c,uint32_t data,uint32_t w,uint32_t h,uint32_t fmt){
    std::shared_ptr<const EmissiveBindings> map;
    {
        std::lock_guard lock(g_emissive_bindings_mutex);
        map=g_emissive_bindings;
    }
    if(!map)return nullptr;
    const auto it=map->find(data);
    if(it==map->end())return nullptr;
    const auto& b=it->second;
    if(b.ambiguous||b.width!=w||b.height!=h||b.format!=fmt||b.rule>=c.emissive_rules.size())return nullptr;
    return &c.emissive_rules[b.rule];
}
inline bool LightReplace(std::string& s,std::string_view a,std::string_view b){
    const auto p=s.find(a);
    if(p==s.npos||s.find(a,p+a.size())!=s.npos)return false;
    s.replace(p,a.size(),b);
    return true;
}
// Modes 17..19 use fog, directional fog and prelit respectively. Modes
// 20..22 add a private mask at t8 without replacing any guest sampler.
inline std::string EmissivePixelHlsl(std::string s, unsigned mode) {
    if (mode < 17 || mode > 22) return {};
    const bool masked = mode >= 20;
    if (masked) mode -= 3;
    const std::string field = mode == 17 ? "    float4 sunset_world_light;\n" :
        mode == 18 ? "    float4 sunset_directional[9];\n" : "    float4 vattr[16];\n";
    if (!LightReplace(s, field, field + "    float4 ssEmission;\n")) return {};

    // Capture the original projected sample before any texture register
    // writes or alpha kills. Only the light term uses the optional vertex tint.
    const std::string fetch = "float4 t0 = tex0.Sample(smp0, (tc0.xy / tc0.w) + texsize[0].zw);\n";
    std::string light = "float3 ssLight = saturate(t0.rgb) * ssEmission.rgb * lerp(float3(1,1,1), saturate(v0.rgb), ssEmission.w);\n";
    if (masked) {
        const std::string tex = "Texture2D tex0 : register(t0);\n";
        if (!LightReplace(s, tex, tex + "Texture2D ssLightMask : register(t8);\n")) return {};
        light += "ssLight *= ssLightMask.Sample(smp0, (tc0.xy / tc0.w) + texsize[0].zw).r;\n";
    }
    if (!LightReplace(s, fetch, fetch + light)) return {};
    if (mode == 19) {
        if (!LightReplace(s, "alphatest(outc.a);\n",
            "alphatest(outc.a);\noutc.rgb = max(outc.rgb, ssLight);\n")) return {};
    } else {
        const std::string base = mode == 17 ? "max(r0.rgb,0)*sunset_world_light.rgb" : "max(r0.rgb,0)*ssWorldTint";
        if (!LightReplace(s, base, "max(" + base + ",ssLight)")) return {};
    }
    return s;
}
} // namespace sunset
