#include "sunset_atmosphere.h"
#include "sunset_wet_material.h"
#include "sunset_dynamic_lights.h"
#include <algorithm>
#include <cmath>

namespace sunset {
namespace {
float Safe(float x, float fallback, float hi=1.0f) noexcept {
    return std::isfinite(x) ? std::clamp(x,0.0f,hi) : fallback;
}
}
Atmosphere BuildAtmosphere(const WeatherState& state, bool disable_vanilla_glare) noexcept {
    Atmosphere a;
    a.distance_fog=BuildFog(state);
    a.world_light=BuildWorldLightTint(state);
    a.directional_energy=BuildDirectionalEnergy(state);
    a.world_specular=WorldSpecularEnergy(state);
    a.wet_surface=WetSurfaceParams(state);
    a.water_specular=WaterSpecularParams(state);
    a.local_lights=LocalLightParams(state);
    a.car_energy=CarLightEnergy(state);
    a.car_light=BuildCarLightTint(a.car_energy,state.clear_noon_car);
    a.night_blend=NightModeBlend(state.time);
    if (a.car_light[3] == 1.f) {
        for (size_t i=0; i<3; ++i)
            a.car_light[i]=std::lerp(a.car_light[i], 1.f, kNightBaseLight * a.night_blend);
    }
    a.car_specular_scale=BuildCarSpecularScale(a.car_energy,state.clear_noon_car);
    // Neutral multipliers at the stock 1.15.2 clear noon keyframe. FogColor is a proxy for
    // the horizon hue, not an analytic scattering coefficient. Keep the original dome mesh,
    // UVs, texture alpha and vertex lighting until a dedicated atmospheric shader exists.
    constexpr float noon_fog[] = {.499495357f,.663963497f,.828431368f};
    constexpr float noon_cloud[] = {.765835285f,.873723626f,.995098054f};
    const auto& fog=state.At(WeatherField::FogColor);
    const auto& cloud=state.At(WeatherField::CloudColor);
    for (size_t i=0;i<3;++i) {
        a.fog[i]=Safe(fog[i],noon_fog[i]);
        a.sky[i]=Safe(a.fog[i]/noon_fog[i],1.0f,1.35f);
        a.cloud[i]=Safe(Safe(cloud[i],noon_cloud[i])/noon_cloud[i],1.0f,1.35f);
    }
    // The vanilla sun disk cannot yet follow SunAzimuth or a new sun position.
    // Hide its old pass at night or when the weather's SunFlare is effectively zero.
    a.sun_visible=std::isfinite(state.time) && state.time>=.25 && state.time<.75 &&
        Safe(state.At(WeatherField::SunFlare)[0],0.0f)>.02f;
    a.suppress_glare=disable_vanilla_glare || !a.sun_visible;
    return a;
}
uint32_t FogRgb(uint32_t original,const Atmosphere& a) noexcept {
    uint32_t rgb=0;
    for(size_t i=0;i<3;++i) rgb=(rgb<<8)|static_cast<uint32_t>(std::lround(255.0f*Safe(a.fog[i],0.0f)));
    return (original&0xff000000u)|rgb;
}
bool IsWorldFogCombiner(uint32_t abcd) noexcept {
    // A = fog alpha, B = C0.rgb, C = R0.rgb, D = zero; SDK's final combiner lerp(C,B,A).
    // Only this precise layout is overridden; unrelated post-process constants remain untouched.
    return abcd==0x13010c00u;
}
} // namespace sunset
