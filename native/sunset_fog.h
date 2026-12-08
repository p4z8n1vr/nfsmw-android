#pragma once
#include "sunset_weather.h"
#include <array>
#include <string>
namespace sunset {
// The original guest vertex fog is an amount, not a distance. Only the verified
// Most Wanted world final combiner may use this compatibility mapping.
using FogParams = std::array<float,4>; // start, end, power, exponent
using WorldLightTint = std::array<float,4>;
WorldLightTint BuildWorldLightTint(const WeatherState& weather) noexcept;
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
} // namespace sunset
