#pragma once

#include "sunset_config.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <cstdint>
#include <random>
#include <vector>

namespace sunset {

// Renderer-facing values; fixed-size snapshots avoid allocations on the frame path.
#define SUNSET_WEATHER_FIELDS(X) \
    X(DiffuseColor,3) X(AmbientColor,3) X(SpecularColor,3) X(WaterColor,3) \
    X(SkyBeta,3) X(FogColor,3) X(FogSunColor,3) X(GodRaysColor,4) X(CloudColor,4) X(MoonColor,4) \
    X(SpecularPower,1) X(DiffuseIntensity,1) X(AmbientIntensity,1) X(SpecularIntensity,1) \
    X(CarDiffuseIntensity,1) X(CarAmbientIntensity,1) X(CarSpecularIntensity,1) \
    X(TunnelDiffuseIntensity,1) X(TunnelAmbientIntensity,1) X(SunFlare,1) X(MoonSize,1) \
    X(WaterSpecularPower,1) X(CarLightsPower,1) X(TextureLightPower,1) X(BloomPower,1) \
    X(BloomThreshold,1) X(RoadMaskIntensity,1) X(SkyMie,1) X(SkyRayleigh,1) X(SkyBrightness,1) \
    X(SkyPower,1) X(FogStart,1) X(FogEnd,1) X(FogPower,1) X(FogExponent,1) \
    X(ExposureKey,1) X(ExposureMin,1) X(ExposureMax,1)

enum class WeatherField : size_t {
#define SUNSET_ENUM(name, n) name,
    SUNSET_WEATHER_FIELDS(SUNSET_ENUM)
#undef SUNSET_ENUM
    Count
};
struct FieldInfo { const char* name; size_t components; };
inline constexpr std::array<FieldInfo, static_cast<size_t>(WeatherField::Count)> kWeatherFields{{
#define SUNSET_INFO(name, n) {#name, n},
    SUNSET_WEATHER_FIELDS(SUNSET_INFO)
#undef SUNSET_INFO
}};
#undef SUNSET_WEATHER_FIELDS
static_assert(kWeatherFields.size() == 38);

using WeatherVector = std::array<float, 4>;
using WeatherSample = std::array<WeatherVector, kWeatherFields.size()>;
using CarLightSample = std::array<WeatherVector,3>; // ambient, diffuse, specular; ambient.w=valid
enum class RainPhase : uint8_t { Dry, Light, Heavy };
const char* PhaseName(RainPhase phase) noexcept;

struct WeatherState {
    double time = 0.5;            // normalized [0,1), midnight = 0
    double active_seconds = 0;
    double phase_remaining = 0;
    float rain = 0;              // clear/rain interpolation factor
    float wetness = 0;           // road surface wetness, independent of sky blend
    bool world_lights = false;
    bool active = false;
    RainPhase phase = RainPhase::Dry;
    uint64_t lightning_serial = 0; // event counter, not a rendered flash
    WeatherSample values{};
    WeatherVector clear_noon_light{};
    WeatherVector clear_noon_diffuse{};
    CarLightSample clear_noon_car{};
    const WeatherVector& At(WeatherField field) const noexcept {
        return values[static_cast<size_t>(field)];
    }
};

// compatibility proxy for already shaded guest RGB, not directional lighting.
inline WeatherVector WorldLightEnergy(const WeatherState& w) noexcept {
    const auto& ambient = w.At(WeatherField::AmbientColor);
    const auto& diffuse = w.At(WeatherField::DiffuseColor);
    const float ai = w.At(WeatherField::AmbientIntensity)[0];
    const float di = w.At(WeatherField::DiffuseIntensity)[0];
    if (!std::isfinite(ai) || !std::isfinite(di) || ai < 0.f || di < 0.f)
        return {-1.f,-1.f,-1.f,0.f};
    WeatherVector result{};
    for (size_t i=0; i<3; ++i) {
        if (!std::isfinite(ambient[i]) || !std::isfinite(diffuse[i]) ||
            ambient[i]<0.f || diffuse[i]<0.f)
            return {-1.f,-1.f,-1.f,0.f};
        result[i] = std::min(ambient[i],4.f)*std::min(ai,8.f) +
            .35f*std::min(diffuse[i],4.f)*std::min(di,8.f);
    }
    return result;
}

// Keep the same input bounds as the original compatibility energy calculation.
inline WeatherVector WorldDiffuseEnergy(const WeatherState& w) noexcept {
    const float intensity=w.At(WeatherField::DiffuseIntensity)[0];
    const auto& color=w.At(WeatherField::DiffuseColor);
    WeatherVector result{};
    if(!std::isfinite(intensity)||intensity<0.f)return {-1.f,-1.f,-1.f,0.f};
    for(size_t i=0;i<3;++i){
        if(!std::isfinite(color[i])||color[i]<0.f)return {-1.f,-1.f,-1.f,0.f};
        result[i]=std::min(color[i],4.f)*std::min(intensity,8.f);
    }
    return result;
}

// World specular uses world intensity (not CarSpecularIntensity).
// w is the exponent; zero means invalid. Zero RGB is valid.
inline WeatherVector WorldSpecularEnergy(const WeatherState& w) noexcept {
    const float intensity=w.At(WeatherField::SpecularIntensity)[0];
    const float power=w.At(WeatherField::SpecularPower)[0];
    const auto& color=w.At(WeatherField::SpecularColor);
    if(!std::isfinite(intensity)||intensity<0.f||
       !std::isfinite(power)||power<=0.f)return {};
    WeatherVector result{};
    for(size_t i=0;i<3;++i){
        if(!std::isfinite(color[i])||color[i]<0.f)return {};
        result[i]=std::min(color[i],4.f)*std::min(intensity,8.f);
    }
    result[3]=std::clamp(power,1.f,1024.f);
    return result;
}

// Car-specific intensity replaces the world intensity in this compatibility
// mapping. Keep the original weather colors; never apply both intensities.
inline CarLightSample CarLightEnergy(const WeatherState& w) noexcept {
    constexpr WeatherField colors[]={WeatherField::AmbientColor,WeatherField::DiffuseColor,
                                      WeatherField::SpecularColor};
    constexpr WeatherField intensities[]={WeatherField::CarAmbientIntensity,WeatherField::CarDiffuseIntensity,
                                           WeatherField::CarSpecularIntensity};
    CarLightSample result{};
    for(size_t k=0;k<3;++k){
        const float intensity=w.At(intensities[k])[0];
        if(!std::isfinite(intensity)||intensity<0.f)return {};
        for(size_t i=0;i<3;++i){
            const float color=w.At(colors[k])[i];
            if(!std::isfinite(color)||color<0.f)return {};
            result[k][i]=std::min(color,4.f)*std::min(intensity,8.f);
        }
    }
    result[0][3]=1.f;
    return result;
}

// Provisional Android calibration, not a verified vanilla PC day length.
inline constexpr double kDaySeconds = 1800.0;
inline constexpr double kRainBlendSeconds = 10.0;

class WeatherEngine {
public:
    WeatherEngine(const Config& config, uint32_t seed, double local_day);
    // dt is active elapsed time in seconds. Negative/invalid dt and inactive frames do not advance.
    // local_day is only used by RealTime; a negative value means unavailable.
    void Step(double dt, bool active, double local_day = -1.0);
    const WeatherState& State() const noexcept { return state_; }
private:
    struct Key { double time; WeatherSample clear, rain; };
    TimeSettings time_{};
    std::vector<Key> keys_;
    std::array<double, 3> base_seconds_{}, random_seconds_{};
    double lightning_interval_ = 0, lightning_remaining_ = 0;
    std::mt19937 rng_;
    WeatherState state_{};
    double Uniform();
    void Enter(RainPhase phase);
    void Sample();
};

// Game-thread adapter and synchronized read-only copy for later rendering milestones.
void WeatherFrame(bool active, uint32_t focus_epoch) noexcept;
bool ReadWeather(WeatherState& out);

} // namespace sunset
