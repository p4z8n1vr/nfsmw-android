// Vehicle running lights. The road projection and the game's flare requests
// are separate from the light visible on the lenses themselves.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "cpu/x86_ops.h"
#include "d3d/glow.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

namespace game {
extern bool g_vehicle_night;  // ApplyGraphicsSwitches, manual night or SunSet
}

namespace {
using kernel::R32;

constexpr uint32_t kFront = 0x03, kRear = 0x18, kStop = 0x20;

// CarRenderInfo builds a circular list from the fitted parts at 0x255240.
// Match the hashes and individual on/off bits used at 0x24AE25..0x24B31C.
uint32_t LampBit(uint32_t hash) {
    switch (hash) {
        case 0x9DB90133: return 0x01;
        case 0xD09091C6: return 0x02;
        case 0x31A66786: return 0x08;
        case 0xBF700A79: return 0x10;
        case 0xA2A2FC7C: return kStop;
        default: return 0;
    }
}

// Some stock bodies have lamps in the body mesh with no marker on the
// fitted parts. Approximate their centres in metres from KIT00_BODY, keyed
// by the CarTypeInfo name hash (GLOBALB, record +0x50). Positive Y is left.
struct LampPair {
    uint32_t model, left;
    float x, y, z;
};
constexpr LampPair kBodyLamps[] = {
    {0x0000DC00, 0x01,  1.94f, 0.58f, 0.32f},  // RX7
    {0x5412F6B2, 0x01,  2.23f, 0.66f, 0.51f},  // CAMARO
    {0x28C62141, 0x01,  2.55f, 0.70f, 0.51f},  // COPMIDSIZEINT
    {0x28C62141, 0x08, -2.33f, 0.64f, 0.61f},
    {0x001C9AAD, 0x08, -4.40f, 0.53f, 0.59f},  // SEMI
    {0x0015F5BB, 0x08, -3.90f, 0.90f, 0.62f},  // GARB
    {0x19E0D7FC, 0x08, -2.95f, 0.93f, 0.62f},  // TRAFAMB
};

struct LampBatch {
    uint32_t view = 0;
    float camera[16], projection[16];
    std::vector<d3d::Glow> glows;

    void Begin(uint32_t v) {
        view = 0;
        glows.clear();
        const uint32_t matrices = R32(v);
        if (!matrices || matrices > UINT32_MAX - 127 || !mem::IsCommitted(matrices) ||
            !mem::IsCommitted(matrices + 127)) return;
        // 0xC7C86 transposes both matrices after the widescreen correction.
        std::memcpy(camera, kernel::HostPtr(matrices), sizeof(camera));
        std::memcpy(projection, kernel::HostPtr(matrices + 0x40), sizeof(projection));
        if (projection[0] > 0 && projection[0] < 100 && projection[5] < 0 && projection[5] > -100) view = v;
    }

    void AddCar(uint32_t car, uint32_t pose, uint32_t disabled) {
        float body[16];
        std::memcpy(body, kernel::HostPtr(pose), sizeof(body));
        const uint32_t active = R32(car + 0x1630);
        auto add = [&](uint32_t bit, float lx, float ly, float lz) {
            if ((disabled & bit) || (bit == kStop && !(active & bit))) return;
            float world[3], p[3], forward[3];
            for (int j = 0; j < 3; ++j)
                world[j] = body[12+j] + lx*body[j] + ly*body[4+j] + lz*body[8+j];
            for (int j = 0; j < 3; ++j) {
                const float* row = camera + j*4;
                p[j] = row[0]*world[0] + row[1]*world[1] + row[2]*world[2] + row[3];
                forward[j] = row[0]*body[0] + row[1]*body[1] + row[2]*body[2];
            }
            const float w = p[2];
            if (!(w > 0.4f && w < 140.f)) return;
            const bool front = bit & kFront;
            const float facing = (front ? -1.f : 1.f) *
                (p[0]*forward[0] + p[1]*forward[1] + w*forward[2]) / std::sqrt(p[0]*p[0] + p[1]*p[1] + w*w);
            const float sx = projection[0]/w, sy = -projection[5]/w;
            const float x = p[0]*sx, y = -p[1]*sy;
            // Pull the glow just clear of the glass. Keep the scene's depth test.
            const float z = projection[10] + projection[11]/(w - 0.14f);
            if (!(facing > 0 && std::abs(x) < 1.2f && std::abs(y) < 1.2f && z >= 0 && z <= 1)) return;
            const float gain = std::min(1.f, 2.f*facing) * std::min(1.f, (140.f-w)/60.f);
            auto glow = [&](float rx, float ry, uint32_t rgb) {
                auto channel = [&](unsigned shift) { return uint32_t(((rgb >> shift) & 255) * gain) << shift; };
                glows.push_back({x, y, z, rx*sx, ry*sy, channel(16) | channel(8) | channel(0)});
            };

            // Parking lamps stay on in daylight. Only the actual brake bits
            // light the high-mounted stop lamp and strengthen the tail lamps.
            if (front) {
                const bool bright = game::g_vehicle_night || (active & bit);
                glow(0.13f, 0.075f, bright ? 0xFFF7E6 : 0xDBCAA0);
                glow(bright ? 0.36f : 0.23f, bright ? 0.30f : 0.18f, bright ? 0x645E51 : 0x302A20);
            } else if (active & bit) {
                glow(0.15f, bit == kStop ? 0.04f : 0.09f, 0xFF6034);
                glow(0.32f, bit == kStop ? 0.12f : 0.25f, 0xA00B03);
            } else {
                glow(0.13f, 0.075f, 0xB00903);
                glow(0.23f, 0.18f, 0x380300);
            }
        };

        uint32_t found = 0;
        const uint32_t head = car + 0x114;
        uint32_t node = R32(head);
        for (unsigned i = 0; node != head && i < 64; ++i, node = R32(node)) {
            if (!node || node > UINT32_MAX - 0x1B || !mem::IsCommitted(node) || !mem::IsCommitted(node + 0x1B)) break;
            const uint32_t bit = LampBit(R32(node + 8));
            if (!bit) continue;
            found |= bit;
            float local[3];
            std::memcpy(local, kernel::HostPtr(node + 0x10), sizeof(local));
            add(bit, local[0], local[1], local[2]);
        }

        // A real marker always wins, including one on an aftermarket kit.
        if ((found & (kFront | kRear)) == (kFront | kRear)) return;
        const uint32_t type = R32(car + 0x94);
        if (!type || type > UINT32_MAX - 0x53 || !mem::IsCommitted(type + 0x50)) return;
        const uint32_t model = R32(type + 0x50);
        for (const auto& pair : kBodyLamps) {
            if (pair.model != model) continue;
            if (!(found & pair.left)) add(pair.left, pair.x, pair.y, pair.z);
            const uint32_t right = pair.left << 1;
            if (!(found & right)) add(right, pair.x, -pair.y, pair.z);
        }
    }
};
thread_local LampBatch lamps;
}  // namespace

// Collect the current poses for one main view, after the opaque scene and
// before post-processing. Skip the mirror, police-only and reflection passes.
X86_EXTERN_FUNC(__imp__sub_00257B60);
X86_FUNC(sub_00257B60) {
    if (R32(ctx.esp) != 0xD80FF) return __imp__sub_00257B60(ctx, base);
    lamps.Begin(R32(ctx.esp + 4));
    __imp__sub_00257B60(ctx, base);
    lamps.view = 0;
    if (!lamps.glows.empty()) d3d::DrawGlows(lamps.glows);
}

X86_EXTERN_FUNC(__imp__sub_0024ABE0);
X86_FUNC(sub_0024ABE0) {
    constexpr uint32_t kVehiclePoseReturn = 0x24D025, kDrawBeam = 0x243690;
    if (R32(ctx.esp) == kVehiclePoseReturn && !R32(ctx.esp + 24)) {
        const uint32_t view = R32(ctx.esp + 4), pose = R32(ctx.esp + 12);
        const bool reflection = R32(ctx.esp + 20) != 0;
        const uint32_t disabled = R32(ctx.ecx + 0x1634);
        if (!reflection && view && lamps.view == view) lamps.AddCar(ctx.ecx, pose, disabled);

        // Arg 4 bit 0 enables the game's headlamp flares. Arg 5 also mirrors
        // the brakes, so draw the night beam separately on the current pose.
        if (game::g_vehicle_night) {
            kernel::W32(ctx.esp + 16, R32(ctx.esp + 16) | 1u);
            const uint32_t next = R32(0x4808C8), end = R32(0x4808CC);
            if (!reflection && (disabled & kFront) != kFront && next && uint64_t(next) + 2 * 64 < end)
                kernel::CallGuest(ctx, kDrawBeam, {view, pose, 0});
        }
    }
    __imp__sub_0024ABE0(ctx, base);
}
