// Where the textures the packs replace are (src/common/texture_packs.h). GetTextureInfo (0xC5900, cdecl: hash, default,
// unloaded) with no default is a lookup and nothing more: the loaded packs (the list at 0x4830A8, each searched by
// 0xC5380 behind the hash filter at 0x483384), then the table at 0x47FA00; 0 when none has it. A TextureInfo's first field is
// its platform info, whose +0x10 is the D3D texture the draws bind. The track streams its packs in and out as the car goes,
// an address freed and taken by another texture: asked again every few frames, and the size kept to tell them apart.
#include <unordered_map>

#include "common/options.h"
#include "common/texture_packs.h"
#include "sunset_sky.h"
#include "sunset_car_map_identity.h"
#include "sunset_dynamic_lights.h"
#include "core/log.h"
#include "cpu/x86_ops.h"
#include "gpu/texture.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

namespace game {

namespace {
constexpr uint32_t kGetTextureInfo = 0xC5900, kPlatD3D = 0x10;
constexpr uint32_t kEvery = 8;  // presents
}  // namespace

void TexturePacksFrame(X86Context& ctx) {
    const std::vector<uint32_t>& hashes = texpacks::Hashes();
    static uint32_t frames = 0;
    if ((hashes.empty() && !sunset::Get()) || frames++ % kEvery) return;
    std::unordered_map<uint32_t, texpacks::Bound> bound;
    // TEXTURE PACKS off: none found, and native/vulkan.cpp binds the game's own again at the next draw
    if (!Opt().texture_packs) {
        sunset::SetSkyTextures({});
        sunset::ResetDeferredSky();
        sunset::PublishCarMapLookup({});
        sunset::PublishEmissiveBindings({});
        texpacks::Publish(std::move(bound));
        return;
    }
    uint32_t saved[] = {ctx.eax, ctx.ecx, ctx.edx, ctx.ebx, ctx.esi, ctx.edi, ctx.ebp};
    // The Xbox sky layer table described in game.cpp: two entries per layer,
    // GRADIENT, CLOUDS_A, CLOUDS_B. Treat these as candidate name hashes only;
    // require successful real GetTextureInfo lookup and texture validation.
    if (sunset::Get()) {
        constexpr uint32_t kSkyTable = 0x4D4148;
        std::array<uint32_t, 6> names{};
        sunset::SkyTextureSet textures{};
        if (mem::IsCommitted(kSkyTable) && mem::IsCommitted(kSkyTable + 23)) {
            for (size_t i=0; i<names.size(); ++i) names[i]=kernel::R32(kSkyTable+uint32_t(i*4));
            // The observed table shares DE38D700 between gradient and cloud A caps.
            // Resolve each distinct nonzero candidate once, including shared caps.
            static std::array<uint32_t,6> logged_name{}, logged_info{}, logged_data{};
            static unsigned lookup_logs=0;
            for (size_t i=0;i<names.size();++i) {
                if (!names[i]) continue;
                size_t previous=0;
                while (previous<i && names[previous]!=names[i]) ++previous;
                if (previous<i) { textures[i]=textures[previous]; continue; }
                const uint32_t info=kernel::CallGuest(ctx,kGetTextureInfo,{names[i],0,0});
                uint32_t plat=0;
                if (info && mem::IsCommitted(info)) plat=kernel::R32(info);
                gpu::TextureDesc d{};
                if (plat && plat<=0xffffffdbu && mem::IsCommitted(plat+kPlatD3D) &&
                    mem::IsCommitted(plat+kPlatD3D+0x14) && gpu::Describe(plat+kPlatD3D,d) &&
                    d.data && !d.cube && d.depth==1 && d.width && d.height && !gpu::Format(d.format).depth)
                    textures[i]={d.data,d.format,d.width,d.height};
                if (lookup_logs<30 && (logged_name[i]!=names[i] || logged_info[i]!=info || logged_data[i]!=textures[i].data)) {
                    ++lookup_logs;
                    logged_name[i]=names[i]; logged_info[i]=info; logged_data[i]=textures[i].data;
                    LOGR("sunset: scattering lookup slot=%zu hash=%08X info=%08X plat=%08X data=%08X size=%ux%u",
                         i,names[i],info,plat,textures[i].data,textures[i].width,textures[i].height);
                }
            }
        }
        bool primary_unique=names[0]!=0;
        for (size_t i=1;i<names.size();++i) if (names[i]==names[0]) primary_unique=false;
        sunset::SetSkyTextures(primary_unique ? textures : sunset::SkyTextureSet{});
        static std::array<uint32_t,6> old_names{};
        static sunset::SkyTextureSet old_textures{};
        static bool first=true;
        static unsigned shown=0;
        if (shown<12 && (first || names!=old_names || textures!=old_textures)) {
            ++shown; first=false; old_names=names; old_textures=textures;
            LOGR("sunset: scattering texture table=%08X/%08X %08X/%08X %08X/%08X resolved=%08X/%08X %08X/%08X %08X/%08X ready=%d",
                 names[0],names[1],names[2],names[3],names[4],names[5],
                 textures[0].data,textures[1].data,textures[2].data,textures[3].data,textures[4].data,textures[5].data,
                 int(sunset::SkyTexturesReady()));
        }
        ctx.eax=saved[0];ctx.ecx=saved[1];ctx.edx=saved[2];ctx.ebx=saved[3];ctx.esi=saved[4];ctx.edi=saved[5];ctx.ebp=saved[6];
    }
    // Resolve live guest identities; never publish these as texture replacements.
    if(const auto* cfg=sunset::Get(); cfg && (cfg->car_map_trace || cfg->car_normal_mode)){
        sunset::CarMapLookup ids{};
        static sunset::CarMapLookup last{};
        static bool first=true;
        static unsigned logged=0;
        for(size_t i=0;i<ids.size();++i){
            const auto& candidate=sunset::kCarMapCandidates[i];
            const uint32_t hash=sunset::CarTextureNameHash(candidate.name);
            const uint32_t info=kernel::CallGuest(ctx,kGetTextureInfo,{hash,0,0});
            uint32_t plat=0;
            if(info && info<=0xfffffffcu && mem::IsCommitted(info) &&
               mem::IsCommitted(info+3))plat=kernel::R32(info);
            gpu::TextureDesc d{};
            if(plat && plat<=0xffffffdbu && mem::IsCommitted(plat+kPlatD3D) &&
               mem::IsCommitted(plat+kPlatD3D+0x14) &&
               gpu::Describe(plat+kPlatD3D,d) && d.data && !d.cube &&
               d.depth==1 && !d.linear && d.width && d.height &&
               !gpu::Format(d.format).depth)
                ids[i]={d.data,d.width,d.height,d.format};
            if(cfg->car_map_trace && logged<40 && (first || ids[i]!=last[i])){
                ++logged;
                LOGR("sunset: car map lookup name=%s hash=%08X normal=%08X data=%08X size=%ux%u format=%02X status=%s",
                     candidate.name,hash,candidate.normal,ids[i].data,
                     ids[i].width,ids[i].height,ids[i].format,
                     ids[i].data?"resolved":"not-loaded");
            }
        }
        first=false; last=ids;
        sunset::PublishCarMapLookup(ids);
    }
    // Bounded refresh on the game thread; never publish light IDs as
    // replacement textures. Reject aliases and stale dimension/format matches.
    if(const auto* cfg=sunset::Get(); cfg && cfg->dynamic_lights){
        static unsigned light_refresh=0;
        if(light_refresh++%4u==0){
            sunset::EmissiveBindings light_ids;
            light_ids.reserve(cfg->emissive_rules.size());
            for(size_t i=0;i<cfg->emissive_rules.size();++i){
                const auto& rule=cfg->emissive_rules[i];
                const uint32_t info=kernel::CallGuest(ctx,kGetTextureInfo,{rule.hash,0,0});
                uint32_t plat=0;
                if(info && info<=0xfffffffcu && mem::IsCommitted(info) &&
                   mem::IsCommitted(info+3))plat=kernel::R32(info);
                gpu::TextureDesc d{};
                if(plat && plat<=0xffffffdbu && mem::IsCommitted(plat+kPlatD3D) &&
                   mem::IsCommitted(plat+kPlatD3D+0x14) &&
                   gpu::Describe(plat+kPlatD3D,d) && d.data && !d.cube && !d.linear &&
                   d.depth==1 && d.width && d.height && !gpu::Format(d.format).depth)
                    sunset::AddEmissiveBinding(light_ids,d.data,{d.width,d.height,d.format,uint32_t(i),false});
            }
            static size_t last=~size_t(0);
            if(last!=light_ids.size()){
                last=light_ids.size();
                LOGR("sunset: emissive lookup resolved=%zu/%zu",last,cfg->emissive_rules.size());
            }
            sunset::PublishEmissiveBindings(std::move(light_ids));
            ctx.eax=saved[0];ctx.ecx=saved[1];ctx.edx=saved[2];ctx.ebx=saved[3];
            ctx.esi=saved[4];ctx.edi=saved[5];ctx.ebp=saved[6];
        }
    }
    for (uint32_t hash : hashes) {
        uint32_t info = kernel::CallGuest(ctx, kGetTextureInfo, {hash, 0, 0});
        if (!info || info > 0xfffffffcu || !mem::IsCommitted(info) || !mem::IsCommitted(info + 3)) continue;
        uint32_t plat = kernel::R32(info);
        if (!plat || plat > 0xffffffdbu || !mem::IsCommitted(plat + kPlatD3D) ||
            !mem::IsCommitted(plat + kPlatD3D + 0x14)) continue;
        gpu::TextureDesc d;
        if (!gpu::Describe(plat + kPlatD3D, d) || !d.data || d.cube || d.depth != 1 || d.linear ||
            gpu::Format(d.format).depth) continue;
        // More than one name can resolve to a shared placeholder while streaming.
        // Leave that address on the guest texture until its identity is unique.
        auto [it, unique] = bound.try_emplace(d.data, texpacks::Bound{hash, d.width, d.height, d.format});
        if (!unique) it->second = {};
    }
    std::erase_if(bound, [](const auto& entry) { return !entry.second.width; });
    ctx.eax = saved[0], ctx.ecx = saved[1], ctx.edx = saved[2], ctx.ebx = saved[3], ctx.esi = saved[4],
    ctx.edi = saved[5], ctx.ebp = saved[6];
    // the count as the track streams, every 10 s at most (75 times kEvery presents at 60 fps)
    static size_t shown = ~size_t(0);
    static uint32_t quiet = 0;
    if (bound.size() != shown && quiet == 0) {
        shown = bound.size();
        quiet = 75;
        LOGR("texpacks: %zu of %zu replaced textures loaded in the game", shown, hashes.size());
    }
    if (quiet) quiet--;
    texpacks::Publish(std::move(bound));
}

}  // namespace game
