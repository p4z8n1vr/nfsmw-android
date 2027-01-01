#pragma once
#include <cstdint>
#include <span>

namespace d3d {
// Centre and radii in normalized device coordinates, diffuse RGB at the centre.
struct Glow {
    float x, y, z, rx, ry;
    uint32_t rgb;
};

void DrawGlows(std::span<const Glow> glows);
}  // namespace d3d
