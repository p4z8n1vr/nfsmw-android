// The texture packs' index (src/common/texture_packs.h): each folder of mods/textures is a pack, its info.txt written last
// by the Mods Loader (a pack without one is half written), its images named by the game texture's hash. Packs go in the
// order they came, except for ReTex's documented priority over SunSet.
#include "common/texture_packs.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <mutex>

#include "core/log.h"

namespace texpacks {
namespace {

struct Replacement {
    std::string path;
    size_t pack;
};
std::map<uint32_t, Replacement> g_paths;
std::vector<uint32_t> g_hashes;
std::mutex g_lock;
std::unordered_map<uint32_t, Bound> g_bound;
uint64_t g_generation = 0;

}  // namespace

void Load(const std::string& dir) {
    namespace fs = std::filesystem;
    g_paths.clear();
    g_hashes.clear();
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) return;
    struct Pack {
        fs::file_time_type time;
        fs::path path;
    };
    std::vector<Pack> packs;
    for (const fs::directory_entry& e : fs::directory_iterator(dir, ec)) {
        fs::path info = e.path() / "info.txt";
        // Interrupted installs can leave .new_* and .old_* with valid info.txt.
        if (e.path().filename().string().starts_with('.') || !e.is_directory(ec) ||
            !fs::is_regular_file(info, ec)) continue;
        packs.push_back({fs::last_write_time(info, ec), e.path()});
    }
    std::sort(packs.begin(), packs.end(), [](const Pack& a, const Pack& b) {
        return a.time != b.time ? a.time < b.time : a.path < b.path;
    });
    for (size_t i = 0; i < packs.size(); ++i) {
        const Pack& p = packs[i];
        const bool sunset = p.path.filename() == "SunSet";
        size_t n = 0;
        for (const fs::directory_entry& e : fs::directory_iterator(p.path, ec)) {
            std::string name = e.path().filename().string();
            uint32_t hash;
            char tail[8] = {};
            if (name.size() != 12 || std::sscanf(name.c_str(), "%8x.%3s", &hash, tail) != 2 || std::string(tail) != "dds") continue;
            if (!e.is_regular_file(ec)) continue;
            // Both packs supply the boardwalk. Keep its ReTex diffuse and
            // companions together without changing the order of other packs.
            if (sunset) {
                auto prev = g_paths.find(hash);
                if (prev != g_paths.end() && packs[prev->second.pack].path.filename() == "ReTex") continue;
            }
            g_paths[hash] = {e.path().string(), i};
            n++;
        }
        LOGR("texpacks: %s, %zu textures", p.path.filename().string().c_str(), n);
    }
    for (const auto& [hash, path] : g_paths) g_hashes.push_back(hash);
}

const std::vector<uint32_t>& Hashes() { return g_hashes; }

std::string PathOf(uint32_t hash) {
    auto it = g_paths.find(hash);
    return it == g_paths.end() ? std::string() : it->second.path;
}

bool SamePack(uint32_t a, uint32_t b) {
    auto first = g_paths.find(a), second = g_paths.find(b);
    return first != g_paths.end() && second != g_paths.end() && first->second.pack == second->second.pack;
}

void Publish(std::unordered_map<uint32_t, Bound>&& bound) {
    std::lock_guard<std::mutex> lock(g_lock);
    if (bound == g_bound) return;
    g_bound = std::move(bound);
    g_generation++;
}

uint64_t Generation() {
    std::lock_guard<std::mutex> lock(g_lock);
    return g_generation;
}

void Snapshot(std::unordered_map<uint32_t, Bound>& out, uint64_t& generation) {
    std::lock_guard<std::mutex> lock(g_lock);
    out = g_bound;
    generation = g_generation;
}

}  // namespace texpacks
