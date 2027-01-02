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
    WeatherVector world_specular{};
    WeatherVector wet_surface{}, water_specular{};
    WeatherVector local_lights{};
    CarLightSample car_energy{};
    WorldLightTint car_light{1.f,1.f,1.f,0.f};
    WeatherVector car_specular_scale{1.f,1.f,1.f,0.f};
    float night_blend = 0.f;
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
// Per-submitting-thread scope, nested calls restore the previous value.
inline thread_local bool g_car_render_scope=false;
class CarRenderScope {
    bool previous_;
public:
    explicit CarRenderScope(bool enabled) noexcept : previous_(g_car_render_scope) {
        g_car_render_scope=enabled;
    }
    ~CarRenderScope(){g_car_render_scope=previous_;}
    CarRenderScope(const CarRenderScope&)=delete;
    CarRenderScope& operator=(const CarRenderScope&)=delete;
};
inline bool InCarRender() noexcept {return g_car_render_scope;}

// Diagnostic-only outer scope: does not grant permission to change shading.
inline thread_local bool g_car_connection_scope=false;
class CarConnectionScope {
    bool previous_;
public:
    explicit CarConnectionScope(bool enabled) noexcept : previous_(g_car_connection_scope) {
        g_car_connection_scope=enabled;
    }
    ~CarConnectionScope(){g_car_connection_scope=previous_;}
    CarConnectionScope(const CarConnectionScope&)=delete;
    CarConnectionScope& operator=(const CarConnectionScope&)=delete;
};
inline bool InCarConnection() noexcept {return g_car_connection_scope;}
void NoteSkyLayer(uint32_t layer) noexcept;
void NoteFogDraw(bool combiner) noexcept;
} // namespace sunset
