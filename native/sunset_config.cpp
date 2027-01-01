#include "sunset_config.h"
#include "sunset_dynamic_lights.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace sunset {
namespace {
[[noreturn]] void Fail(const std::string& message) { throw std::runtime_error(message); }
using Keys = std::initializer_list<const char*>;

void Numbers(const Value& node, Keys keys) {
    for (const char* key : keys) (void)node.At(key).Number();
}
void Booleans(const Value& node, Keys keys) {
    for (const char* key : keys) (void)node.At(key).Boolean();
}
void Texts(const Value& node, Keys keys) {
    for (const char* key : keys) (void)node.At(key).Text();
}
std::vector<float> Vector(const Value& value, size_t count) {
    const auto& seq = value.Sequence();
    if (seq.size() != count) Fail("invalid vector length");
    std::vector<float> out;
    out.reserve(count);
    for (const auto& item : seq) out.push_back(item.Number());
    return out;
}
void Vectors(const Value& node, Keys keys, size_t count) {
    for (const char* key : keys) (void)Vector(node.At(key), count);
}
void Light(const Value& node) {
    Vectors(node, {"Position", "Direction", "Color"}, 3);
    Numbers(node, {"InnerAngle", "OuterAngle", "Intensity", "Range", "Specular"});
}

WeatherValues Weather(const Value& node) {
    WeatherValues out;
    for (const char* key : {"DiffuseColor", "AmbientColor", "SpecularColor", "WaterColor",
                            "SkyBeta", "FogColor", "FogSunColor"})
        out.emplace(key, Vector(node.At(key), 3));
    for (const char* key : {"GodRaysColor", "CloudColor", "MoonColor"})
        out.emplace(key, Vector(node.At(key), 4));
    for (const char* key : {"SpecularPower", "DiffuseIntensity", "AmbientIntensity", "SpecularIntensity",
                            "CarDiffuseIntensity", "CarAmbientIntensity", "CarSpecularIntensity",
                            "TunnelDiffuseIntensity", "TunnelAmbientIntensity", "SunFlare", "MoonSize",
                            "WaterSpecularPower", "CarLightsPower", "TextureLightPower", "BloomPower",
                            "BloomThreshold", "RoadMaskIntensity", "SkyMie", "SkyRayleigh", "SkyBrightness",
                            "SkyPower", "FogStart", "FogEnd", "FogPower", "FogExponent", "ExposureKey",
                            "ExposureMin", "ExposureMax"})
        out.emplace(key, std::vector<float>{node.At(key).Number()});
    return out;
}

template<class Fn> void Section(const char* name, Fn fn) {
    try { fn(); }
    catch (const std::exception& error) { Fail(std::string(name) + ": " + error.what()); }
}
} // namespace

const Value::Map& Value::Mapping() const {
    if (auto p = std::get_if<Map>(&data)) return *p;
    Fail("expected mapping");
}
const Value::List& Value::Sequence() const {
    if (auto p = std::get_if<List>(&data)) return *p;
    Fail("expected sequence");
}
const std::string& Value::Text() const {
    if (auto p = std::get_if<std::string>(&data)) return *p;
    Fail("expected scalar");
}
const Value& Value::At(std::string_view key) const {
    const auto& map = Mapping();
    auto it = map.find(key);
    if (it == map.end()) Fail("missing field " + std::string(key));
    return it->second;
}
float Value::Number() const {
    std::istringstream input(Text());
    input.imbue(std::locale::classic());
    float value = 0;
    if (!(input >> value) || !std::isfinite(value)) Fail("invalid numeric value: " + Text());
    input >> std::ws;
    if (!input.eof()) Fail("invalid numeric suffix: " + Text());
    return value;
}
bool Value::Boolean() const {
    const auto& s = Text();
    if (s == "true" || s == "True" || s == "TRUE") return true;
    if (s == "false" || s == "False" || s == "FALSE") return false;
    Fail("expected boolean: " + s);
}

void Validate(Config& c) {
    Section("Config.yml", [&] {
        const auto& flags = c.settings.At("Config");
        Booleans(flags, {"Console", "ShaderLoader", "ShaderCompiler", "X360Effects", "LiveReload",
                         "Editor", "SkipFE", "CarVinylPaintFix", "BrakeGlow", "GodRays", "Bloom",
                         "RealFeReflections", "WorldVertexColor", "CarVertexColor", "TunnelWetnessFix",
                         "TunnelLightIntensity", "DisableNightShadows", "MSAAx8", "DisableSunFlare",
                         "RoadblockLights", "Exposure", "NosLight", "NosEmmiter", "NosFix"});
        Numbers(flags, {"CustomMeshDist", "MaxLights", "FlareDistance", "EditorScale"});
        c.disable_night_shadows=flags.At("DisableNightShadows").Boolean();
        const auto& t = c.settings.At("Time");
        c.time = {t.At("ForceTime").Number(), t.At("TimeUpdateRate").Number(),
                  t.At("LightsOn").Number(), t.At("LightsOff").Number(),
                  t.At("WetTime").Number(), t.At("DryTime").Number(), t.At("SunAzimuth").Number(),
                  t.At("RandomStartupTime").Boolean(), t.At("RealTime").Boolean(), t.At("RandomWindows").Boolean()};
        const auto& time = c.time;
        if (time.force_time > 1 || time.update_rate < 0 || time.lights_on < 0 || time.lights_on > 1 ||
            time.lights_off < 0 || time.lights_off > 1 || time.wet_time < 0 || time.dry_time < 0)
            Fail("invalid Time settings");
        Numbers(c.settings.At("Blur"), {"MinSpeed", "MaxSpeed", "Depth"});
        Numbers(c.settings.At("Hotkeys"), {"ShaderReload", "ToggleEditor"});
        const auto& rain = c.settings.At("Rain");
        Numbers(rain, {"DryTime", "DryTimeRandom", "LightTime", "LightTimeRandom", "HeavyTime",
                       "HeavyTimeRandom", "LightningTimeOut"});
        Booleans(rain, {"RainCloudsTexture"});
        const auto& window = c.settings.At("WindowGlow");
        Booleans(window, {"Override"}); Numbers(window, {"Power"}); Vectors(window, {"Color"}, 3);
        Texts(c.settings.At("Filter"), {"Texture"}); Numbers(c.settings.At("Filter"), {"Power"});
    });
    Section("Weather.yml", [&] {
        c.weather_keys.clear();
        const auto& keys = c.weather.At("Weather").Sequence();
        if (keys.size() < 2 || keys.size() > 256) Fail("invalid keyframe count");
        float previous = -1;
        for (const auto& key : keys) {
            float t = key.At("Time").Number();
            if (t < 0 || t >= 1 || t <= previous) Fail("keyframe times must increase in [0, 1)");
            previous = t;
            c.weather_keys.push_back({t, Weather(key), Weather(key.At("Rain"))});
        }
    });
    Section("SpotLights.yml", [&] {
        c.light_count = 0;
        for (const char* key : {"CarHeadLights", "CarAiHeadLights", "CarBrakeLightsOn", "CarBrakeLightsOff",
                                "CarReverse", "CopLightBlue", "CopLightRed", "ExhaustLight", "NosLight",
                                "HelicopterLight"}) {
            Light(c.spotlights.At(key)); ++c.light_count;
        }
        Texts(c.spotlights.At("HelicopterLight"), {"Flare"});
        const auto& head=c.spotlights.At("CarHeadLights");
        const auto rgb=Vector(head.At("Color"),3);
        for(size_t i=0;i<3;++i)c.headlights.color[i]=rgb[i];
        c.headlights.intensity=head.At("Intensity").Number();
        for (const auto& group : c.spotlights.At("FrontEndLights").Sequence()) {
            Numbers(group, {"Type", "Time"}); Texts(group, {"Flare"});
            for (const auto& l : group.At("SpotLights").Sequence()) { Light(l); ++c.light_count; }
        }
        for (const auto& group : c.spotlights.At("SolidLights").Sequence()) {
            Texts(group, {"SolidLodA", "Flare"}); Numbers(group, {"Blink"});
            Booleans(group, {"AlwaysOn", "UseFirstLight"});
            for (const auto& l : group.At("SpotLights").Sequence()) { Light(l); ++c.light_count; }
        }
    });
    Section("Flares.yml", [&] {
        for (const auto& node : c.flares.At("Flares").Sequence()) {
            Texts(node, {"Name", "Texture"}); Numbers(node, {"Intensity", "Size", "Type"});
        }
    });
    Section("Meshes.yml", [&] {
        for (const auto& node : c.meshes.At("Meshes").Sequence()) {
            Texts(node, {"Solid"}); Numbers(node, {"Distance"}); Booleans(node, {"CastShadow"});
            Vectors(node, {"Position", "Rotation", "Scale"}, 3);
        }
    });
    Section("Textures.yml", [&] {
        c.emissive_rules.clear();
        const auto& glow = c.settings.At("WindowGlow");
        const bool override_windows = glow.At("Override").Boolean();
        const auto window_color = Vector(glow.At("Color"), 3);
        const float window_power = glow.At("Power").Number();
        for (const auto& node : c.textures.At("Textures").Sequence()) {
            EmissiveRule r;
            r.name = node.At("Name").Text();
            const auto& mask = node.At("Mask").Text();
            const bool prelit = node.At("Prelit").Boolean();
            r.always_on = node.At("AlwaysOn").Boolean();
            r.ignore_weather = node.At("IgnoreWeather").Boolean();
            r.use_vertex_color = node.At("UseVertexColor").Boolean();
            auto rgb = Vector(node.At("Color"), 3);
            r.brightness = node.At("Brightness").Number();
            r.hash = LightTextureHash(GuestLightTexture(r.name));
            if (!mask.empty()) {
                r.mask_hash = LightTextureHash(mask);
                if (!r.mask_hash) continue; // A broken mask must never light the entire surface.
                char file[13];
                std::snprintf(file, sizeof(file), "%08x.dds", r.mask_hash);
                r.mask_path = c.resource_root / "textures" / file;
                if (override_windows && IsWindowMask(mask)) {
                    rgb = window_color;
                    r.brightness = window_power;
                }
            } else if (!prelit) {
                continue;
            }
            std::copy(rgb.begin(), rgb.end(), r.color.begin());
            if (r.hash && r.brightness >= 0) c.emissive_rules.push_back(std::move(r));
        }
    });
}
} // namespace sunset
