#pragma once
#include "sunset_weather.h"
#include "sunset_fog.h"
#include <array>
#include <cstdint>

namespace sunset {
struct Atmosphere {
    std::array<float,3> sky{}, cloud{}, fog{};
    FogParams distance_fog{};
    WorldLightTint world_light{1.f,1.f,1.f,0.f};
    DirectionalEnergy directional_energy{};
    bool sun_visible = false, suppress_glare = false;
};
// Compatibility mapping for the Xbox sky textures, not the original PC atmospheric shader.
Atmosphere BuildAtmosphere(const WeatherState& state, bool disable_vanilla_glare) noexcept;
uint32_t FogRgb(uint32_t original, const Atmosphere& state) noexcept;
bool IsWorldFogCombiner(uint32_t abcd) noexcept;

// Scoped to the existing guest world render. All these calls are on the submitting thread.
void BeginAtmosphereFrame(bool enabled) noexcept;
void EndAtmosphereFrame() noexcept;
const Atmosphere* CurrentAtmosphere() noexcept;
void NoteSkyLayer(uint32_t layer) noexcept;
void NoteFogDraw(bool combiner) noexcept;
} // namespace sunset
