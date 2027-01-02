#pragma once
#include "sunset_weather.h"
#include <array>
#include <string>
namespace sunset {
// The original guest vertex fog is an amount, not a distance. Only the verified
// Most Wanted world final combiner may use this compatibility mapping.
using FogParams = std::array<float,4>; // start, end, power, exponent
using WorldLightTint = std::array<float,4>;
// Fade to Android Night Mode as the sun reaches the horizon. Keep a
// contribution from SunSet weather on already shaded world and car RGB.
float NightModeBlend(double time) noexcept;
inline constexpr float kNightBaseLight = .85f;
WorldLightTint BuildWorldLightTint(const WeatherState& weather) noexcept;
// Already-shaded RGB compatibility only. Do not fold specular into this tint.
WorldLightTint BuildCarLightTint(const CarLightSample& now,const CarLightSample& noon) noexcept;
// RGB scale of existing vertex specular, w=valid. Zero is a valid scale.
WeatherVector BuildCarSpecularScale(const CarLightSample& now,const CarLightSample& noon) noexcept;
std::string CarMaterialPixelHlsl(std::string source);
bool IsCarLightingKey(uint64_t vertex_hash,uint64_t vertex_key,uint32_t tex_modes) noexcept;
// Exact opaque material verified by the on-device identity probe.
bool IsVerifiedCarMaterial(uint32_t count,uint32_t final_efg,
    const uint32_t* rgb_in,const uint32_t* rgb_out) noexcept;
struct FogUniform {
    FogParams params{};
    std::array<float,4> reference{}; // start, end, provisional reference flag, reserved
    WorldLightTint light{1.f,1.f,1.f,0.f};
};
FogParams BuildFog(const WeatherState& weather) noexcept;
bool ValidFog(const FogParams& params) noexcept;
FogUniform MakeFogUniform(const FogParams& params, float guest_start, float guest_end,
                          const WorldLightTint& light = {1.f,1.f,1.f,0.f}) noexcept;
float RemapFogAmount(float amount, const FogUniform& fog) noexcept;
std::string FogPixelHlsl(std::string source, bool no_fog = false);

// Current ambient/diffuse and reference ambient/diffuse, respectively.
// Night Mode fades reference sunlight and restores the base ambient lighting.
// [0].w marks valid energy; all other w lanes are reserved.
using DirectionalEnergy = std::array<WeatherVector,4>;
// sun, camera right/down/forward, pixel viewport, then four energy vectors.
using DirectionalParams = std::array<WeatherVector,9>;
DirectionalEnergy BuildDirectionalEnergy(const WeatherState& weather) noexcept;
WorldLightTint DirectionalTint(const DirectionalEnergy& energy,
    const WeatherVector& normal, const WeatherVector& sun,
    const WorldLightTint& fallback) noexcept;
bool IsDirectionalWorldKey(uint64_t key) noexcept;
std::string DirectionalPixelHlsl(std::string source);
} // namespace sunset
