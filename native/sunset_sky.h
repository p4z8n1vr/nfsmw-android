#pragma once
#include "sunset_weather.h"
#include <array>
#include <string>
namespace sunset {
// std140 float4s; also carried by the SDK's State delta queue.
using SkyParams = std::array<std::array<float,4>,7>;
bool BuildSky(const WeatherState&, float azimuth, const std::array<float,16>& view,
              float horizontal_fov_degrees, SkyParams& out) noexcept;
class SkyScope {
    const SkyParams* previous_;
public:
    explicit SkyScope(const SkyParams* p) noexcept;
    ~SkyScope();
    SkyScope(const SkyScope&) = delete;
    SkyScope& operator=(const SkyScope&) = delete;
};
const SkyParams* CurrentSky() noexcept;

// A queued draw may be submitted after the guest sky-layer function returns.
// Only the known gradient textures on the captured player target may reuse its parameters.
struct SkyTextureId {
    uint32_t data = 0, format = 0, width = 0, height = 0;
    bool operator==(const SkyTextureId&) const = default;
};
using SkyTextureSet = std::array<SkyTextureId, 6>;
void SetSkyTextures(const SkyTextureSet& textures) noexcept;
bool SkyTexturesReady() noexcept;
// 0 = unknown, 1 = primary gradient, 2 = cloud, 3 = neutral gradient/shared cap.
// Data is a guest virtual address.
int SkyTextureRole(const SkyTextureId& texture) noexcept;
int SkyTextureDataRole(uint32_t data) noexcept;
void ResetDeferredSky() noexcept;
void CaptureDeferredSky(const SkyParams& params, uint32_t target_data) noexcept;
const SkyParams* DeferredSky(uint32_t target_data) noexcept;
// Inject a dedicated atmosphere fragment variant, preserving original alpha/depth.
// Empty result means that the expected generated HLSL layout was not found.
std::string SkyPixelHlsl(std::string source);
}
