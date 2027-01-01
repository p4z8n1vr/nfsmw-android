#pragma once

#include <filesystem>
#include <array>
#include <cstdint>
#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace sunset {

// Owned, read-only after startup. No YAML library types in the renderer API.
struct Value {
    using Map = std::map<std::string, Value, std::less<>>;
    using List = std::vector<Value>;
    std::variant<std::string, Map, List> data;
    const Value& At(std::string_view key) const;
    const Map& Mapping() const;
    const List& Sequence() const;
    const std::string& Text() const;
    float Number() const;
    bool Boolean() const;
};

struct TimeSettings {
    float force_time, update_rate, lights_on, lights_off, wet_time, dry_time, sun_azimuth;
    bool random_startup_time, real_time, random_windows;
};

using WeatherValues = std::map<std::string, std::vector<float>, std::less<>>;
struct EmissiveRule {
    uint32_t hash=0;
    std::string name;
    std::array<float,3> color{};
    float brightness=0;
    bool always_on=false, ignore_weather=false;
    bool use_vertex_color=false;
    uint32_t mask_hash=0;
    std::filesystem::path mask_path;
};
struct VehicleLightProfile {
    std::array<float,3> color{1.f,1.f,1.f};
    float intensity=2.f;
};
struct WeatherKey {
    float time;
    WeatherValues clear, rain;
};

struct Config {
    std::filesystem::path resource_root;
    Value settings, weather, spotlights, flares, meshes, textures;
    TimeSettings time{};
    std::vector<WeatherKey> weather_keys;
    size_t light_count = 0;
    bool dynamic_lights = true, disable_night_shadows = false;
    VehicleLightProfile headlights{};
    std::vector<EmissiveRule> emissive_rules;
    bool material_trace = false; // opt-in diagnostic marker; no shading changes
    bool car_map_trace = false; // opt-in guest texture identity audit
    unsigned car_normal_mode = 1; // 0 off, 1 shading, 2 raw RGB probe
    unsigned world_map_probe = 5; // 0 off, 1..4 diagnostics, 5 shading, 6 flipped normal Y
    bool wet_materials = true;
    bool wet_car_raindrops = false; // experimental UV/material association
    bool post_effects=true, post_bloom=true, post_exposure=false, post_rays=true;
    bool post_present_experimental=false;
    std::string post_filter_name;
    float post_filter_power=0.f;
};

// Validates the original v1.15.2 schema and prepares typed weather keyframes.
// Throws on malformed data. Unknown keys are retained for subsequent milestones.
void Validate(Config& config);

enum class LoadStatus { Absent, Ready, Invalid };
struct LoadResult { LoadStatus status; std::string message; };

// Main-thread startup only, before kernel::Boot; readers use Get() after boot.
LoadResult Load(const std::filesystem::path& texture_root);
const Config* Get() noexcept;

} // namespace sunset
