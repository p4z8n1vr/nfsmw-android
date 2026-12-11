#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <mutex>

namespace sunset {
// Candidate guest diffuse names are inferred from the corresponding original
// SunSet normal resource names; the game lookup and draw trace must confirm them.
constexpr uint32_t CarTextureNameHash(const char* name) noexcept {
    uint32_t hash=0xffffffffu;
    for(;*name;++name) hash=hash*33u+static_cast<unsigned char>(*name);
    return hash;
}
struct CarMapCandidate {
    const char* name;
    uint32_t normal;
};
inline constexpr std::array<CarMapCandidate,5> kCarMapCandidates{{
    {"UNIVERSAL_TIRE",0x13ccf4d8u},
    {"TREAD",0x1a268b3cu},
    {"TREADR",0x5ef7bdeeu},
    {"DAMAGE0",0xadc991dbu},
    {"DOORLINE",0xc6ede248u},
}};
struct CarMapTextureId {
    uint32_t data=0, width=0, height=0, format=0;
    bool operator==(const CarMapTextureId&) const = default;
};
using CarMapLookup=std::array<CarMapTextureId,kCarMapCandidates.size()>;
inline std::mutex g_car_map_lookup_mutex;
inline CarMapLookup g_car_map_lookup{};
inline void PublishCarMapLookup(const CarMapLookup& ids) {
    std::lock_guard lock(g_car_map_lookup_mutex);
    g_car_map_lookup=ids;
}
inline CarMapLookup SnapshotCarMapLookup() {
    std::lock_guard lock(g_car_map_lookup_mutex);
    return g_car_map_lookup;
}
// -1: absent; -2: ambiguous alias. Neither is a valid material identity.
inline int MatchCarMap(const CarMapLookup& ids,CarMapTextureId texture) noexcept {
    if(!texture.data || !texture.width || !texture.height)return -1;
    int match=-1;
    for(std::size_t i=0;i<ids.size();++i){
        if(ids[i]!=texture)continue;
        if(match>=0)return -2;
        match=static_cast<int>(i);
    }
    return match;
}
} // namespace sunset
