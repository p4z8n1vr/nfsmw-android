#pragma once
#include "sunset_weather.h"
#include <array>
#include <string>
namespace sunset {
// std140 float4s; also carried by the SDK's State delta queue.
// 0..3: atmosphere. 4..6: camera right, down and forward. The w lanes hold
// inverse horizontal and vertical projection scales and the draw role.
// 7: solar RGB/halo; 8: lunar RGBA;
// 9: solar radius, lunar radius (radians), solar/lunar visibility.
// 10: cloud RGBA; 11: sunward horizon RGB, bounded cloud animation clock.
using SkyParams = std::array<std::array<float,4>,12>;
// Same world-space solar vector for sky and future directional materials.
bool BuildSunDirection(double time, float azimuth, WeatherVector& out) noexcept;
// The player's final transposed view and signed projection diagonal from eView.
bool BuildSky(const WeatherState&, float azimuth, const std::array<float,16>& view,
              float projection_x, float projection_y, SkyParams& out, bool disable_glare = true) noexcept;
// Published only after the renderer records a real celestial sky draw.
void SetCelestialPipelineReady(bool ready) noexcept;
bool CelestialPipelineReady() noexcept;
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
// -1 = non-sky bound texture; 0 = empty; 1/2/3 = known gradient/cloud/cap.
// A mixed or unknown draw cannot be promoted to the opaque sky variant.
int ClassifySkyDraw(const std::array<int,4>& roles) noexcept;
struct BodyProjection { float x=0, y=0; int status=0; }; // 0 behind, 1 offscreen, 2 on screen
BodyProjection ProjectSkyBody(const SkyParams& p, bool moon) noexcept;
void ResetDeferredSky() noexcept;
void CaptureDeferredSky(const SkyParams& params, uint32_t target_data) noexcept;
const SkyParams* DeferredSky(uint32_t target_data) noexcept;
// Inject a dedicated atmosphere fragment variant, preserving original alpha/depth.
// Empty result means that the expected generated HLSL layout was not found.
std::string SkyPixelHlsl(std::string source);
// A dedicated fragment variant uses the same sky constants, but only the two
// host panorama descriptors; no Xbox texture sampling or alpha-kill.
std::string SkyPanoramaPixelHlsl(std::string source, size_t base_float4s, bool rain_texture);
// Exact 2x2 box-filter mip for opaque BGRA panorama data. Returns empty on invalid input.
std::vector<uint8_t> DownsampleSkyBgra(const std::vector<uint8_t>& pixels, uint32_t w, uint32_t h);
}
