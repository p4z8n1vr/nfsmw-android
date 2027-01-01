#include "sunset_config.h"
#include "sunset_material_resources.h"
#include "core/log.h"

#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <fstream>
#include <cstdio>
#include <utility>
#include <sstream>
#include <stdexcept>

namespace sunset {
namespace {
std::unique_ptr<const Config> g_config;
constexpr size_t kMaxFile = 2 * 1024 * 1024;
constexpr size_t kMaxNodes = 100000;

Value Copy(const YAML::Node& node, size_t depth, size_t& budget) {
    if (depth > 24 || budget == 0) throw std::runtime_error("YAML tree limit exceeded");
    --budget;
    if (node.IsScalar()) return Value{node.Scalar()};
    if (node.IsMap()) {
        Value::Map map;
        for (const auto& pair : node) {
            if (!pair.first.IsScalar()) throw std::runtime_error("non-scalar YAML key");
            if (!map.emplace(pair.first.Scalar(), Copy(pair.second, depth + 1, budget)).second)
                throw std::runtime_error("duplicate YAML key: " + pair.first.Scalar());
        }
        return Value{std::move(map)};
    }
    if (node.IsSequence()) {
        Value::List list;
        for (size_t i = 0; i < node.size(); ++i) list.push_back(Copy(node[i], depth + 1, budget));
        return Value{std::move(list)};
    }
    throw std::runtime_error("unexpected null/undefined YAML value");
}

Value ReadYaml(const std::filesystem::path& file) {
    try {
        auto size = std::filesystem::file_size(file);
        if (size == 0 || size > kMaxFile) throw std::runtime_error("invalid YAML file size");
        std::ifstream input(file, std::ios::binary);
        std::string data(static_cast<size_t>(size), '\0');
        if (!input.read(data.data(), static_cast<std::streamsize>(size)) || input.peek() != EOF)
            throw std::runtime_error("cannot read YAML file");
        // SunSet 1.15.2 uses tabs between NosFix's boolean and its inline comment.
        // Normalize that specific separator, without rewriting quoted strings or indentation.
        size_t line = 0;
        while (line < data.size()) {
            auto end = data.find('\n', line);
            if (end == std::string::npos) end = data.size();
            auto first = data.find_first_not_of(' ', line);
            if (first < end && data.compare(first, 7, "NosFix:") == 0) {
                auto tab = data.find('\t', first + 7);
                if (tab < end) {
                    auto next = data.find_first_not_of(" \t", tab);
                    if (next < end && data[next] == '#')
                        for (size_t i = tab; i < next; ++i) if (data[i] == '\t') data[i] = ' ';
                }
            }
            line = end + 1;
        }
        auto docs = YAML::LoadAll(data);
        if (docs.size() != 1 || !docs.front().IsMap()) throw std::runtime_error("expected one YAML mapping document");
        size_t budget = kMaxNodes;
        return Copy(docs.front(), 0, budget);
    } catch (const std::exception& e) {
        throw std::runtime_error(file.filename().string() + ": " + e.what());
    }
}
} // namespace

const Config* Get() noexcept { return g_config.get(); }

LoadResult Load(const std::filesystem::path& texture_root) {
    // Only called during startup. Failed loads never publish partial configuration.
    g_config.reset();
    try {
        auto root = texture_root / "SunSet" / ".sunset";
        std::error_code ec;
        if (!std::filesystem::exists(root, ec)) {
            if (ec) throw std::runtime_error(ec.message());
            return {LoadStatus::Absent, "not installed"};
        }
        auto candidate = std::make_unique<Config>();
        candidate->resource_root = root;
        const auto data = root / "data";
        candidate->settings = ReadYaml(data / "Config.yml");
        candidate->weather = ReadYaml(data / "Weather.yml");
        candidate->spotlights = ReadYaml(data / "SpotLights.yml");
        candidate->flares = ReadYaml(data / "Flares.yml");
        candidate->meshes = ReadYaml(data / "Meshes.yml");
        candidate->textures = ReadYaml(data / "Textures.yml");
        Validate(*candidate);
        const auto& post_flags=candidate->settings.At("Config");
        candidate->post_bloom=post_flags.At("Bloom").Boolean();
        candidate->post_exposure=post_flags.At("Exposure").Boolean();
        candidate->post_rays=post_flags.At("GodRays").Boolean();
        const auto& filter=candidate->settings.At("Filter");
        candidate->post_filter_name=filter.At("Texture").Text();
        candidate->post_filter_power=filter.At("Power").Number();
        ec.clear();
        candidate->post_effects=!std::filesystem::is_regular_file(root/"post-effects-off",ec);
        ec.clear();
        candidate->post_present_experimental=std::filesystem::is_regular_file(root/"post-present-experimental",ec);
        LOGR("sunset: post effects enabled=%d bloom=%d exposure=%d rays=%d experimental_present=%d",
             int(candidate->post_effects),int(candidate->post_bloom),int(candidate->post_exposure),
             int(candidate->post_rays),int(candidate->post_present_experimental));
        ec.clear();
        candidate->dynamic_lights=!std::filesystem::is_regular_file(root/"dynamic-lights-off",ec);
        size_t masked = 0;
        if (candidate->dynamic_lights) {
            // Do this once, off the draw path. A missing private mask only
            // disables its own rule, even if another pack has the same hash.
            std::erase_if(candidate->emissive_rules, [&](const EmissiveRule& rule) {
                if (!rule.mask_hash) return false;
                std::ifstream input(rule.mask_path, std::ios::binary | std::ios::ate);
                const auto bytes = input.tellg();
                DdsHeader header{};
                if (bytes < 128 || !input.seekg(0).read(reinterpret_cast<char*>(header.data()), header.size()) ||
                    !ValidLightMask(header, uint64_t(bytes))) {
                    LOGW("sunset: skipping %s, missing or invalid mask %08X", rule.name.c_str(), rule.mask_hash);
                    return true;
                }
                ++masked;
                return false;
            });
        }
        LOGR("sunset: dynamic lights %s; rules=%zu masked=%zu; night shadows=%d",
             candidate->dynamic_lights?"enabled":"disabled",candidate->emissive_rules.size(),masked,
             int(candidate->disable_night_shadows));
        // Diagnostics never affect whether a valid SunSet installation loads.
        ec.clear();
        candidate->material_trace=std::filesystem::is_regular_file(root/"material-trace",ec);
        ec.clear();
        candidate->car_map_trace=std::filesystem::is_regular_file(root/"car-map-trace",ec);
        ec.clear();
        candidate->wet_materials=!std::filesystem::is_regular_file(root/"wetness-off",ec);
        if(!candidate->wet_materials)LOGR("sunset: wet materials disabled by marker");
        ec.clear();
        candidate->wet_car_raindrops=std::filesystem::is_regular_file(root/"wet-car-raindrops",ec);
        if(candidate->car_map_trace)LOGR("sunset: car map identity trace enabled");
        ec.clear();
        if(std::filesystem::is_regular_file(root/"car-normal-off",ec)){
            candidate->car_normal_mode=0;
            LOGR("sunset: car normal mapping disabled by marker");
        } else {
            ec.clear();
            if(std::filesystem::is_regular_file(root/"car-normal-probe",ec))
                candidate->car_normal_mode=2;
        }
        constexpr const char* probe_markers[]={
            "material-normal-probe","material-specular-probe",
            "material-normal-alpha-probe","material-specular-alpha-probe",
            "material-shading","material-shading-flip-y"};
        unsigned probe_count=0;
        for(unsigned i=0;i<6;++i){
            ec.clear();
            if(std::filesystem::is_regular_file(root/probe_markers[i],ec)){
                ++probe_count;
                candidate->world_map_probe=i+1;
            }
        }
        ec.clear();
        if(std::filesystem::is_regular_file(root/"material-shading-off",ec)){
            candidate->world_map_probe=0;
            LOGR("sunset: world material shading disabled by marker");
        } else if(probe_count>1){
            candidate->world_map_probe=0;
            LOGR("sunset: world map probe disabled; multiple markers");
        } else if(probe_count){
            LOGR("sunset: world map probe requested mode=%s",
                 probe_markers[candidate->world_map_probe-1]);
        }
        if(candidate->material_trace){
            try {
                unsigned ready=0;
                for(const auto& resource:kNormalResources){
                    const auto file=root/"textures"/resource.file;
                    std::error_code size_ec;
                    const auto bytes=std::filesystem::file_size(file,size_ec);
                    DdsHeader h{};
                    std::ifstream in(file,std::ios::binary);
                    const bool valid=!size_ec && in.read(reinterpret_cast<char*>(h.data()),h.size()) &&
                        ValidNormalResource(resource,h,bytes);
                    ready+=unsigned(valid);
                    LOGR("sunset: material resource name=%s hash=%08X size=%ux%u mips=%u fourcc=%08X status=%s",
                         resource.name,resource.hash,resource.width,resource.height,resource.mips,resource.fourcc,
                         valid?"ready":"missing-or-invalid");
                }
                LOGR("sunset: material resources %u/%zu ready; identity audit only",ready,kNormalResources.size());
            } catch(const std::exception& e){
                LOGR("sunset: material resource audit unavailable: %s",e.what());
            }
        }
        std::ostringstream info;
        info << "6 YAML documents, " << candidate->weather_keys.size() << " weather keyframes, "
             << candidate->weather_keys.front().clear.size() << " weather parameters, "
             << candidate->light_count << " light definitions, "
             << candidate->flares.At("Flares").Sequence().size() << " flares, "
             << candidate->meshes.At("Meshes").Sequence().size() << " meshes, "
             << candidate->textures.At("Textures").Sequence().size() << " texture rules";
        info << "; ForceTime=" << candidate->time.force_time << ", TimeUpdateRate=" << candidate->time.update_rate;
        auto message = info.str();
        g_config = std::move(candidate);
        return {LoadStatus::Ready, std::move(message)};
    } catch (const std::exception& e) {
        g_config.reset();
        return {LoadStatus::Invalid, e.what()};
    }
}
} // namespace sunset
