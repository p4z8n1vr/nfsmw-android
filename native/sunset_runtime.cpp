#include "sunset_weather.h"
#include "core/log.h"

#include <chrono>
#include <cmath>
#include <ctime>
#include <exception>
#include <memory>
#include <mutex>

namespace sunset {
namespace {
using Clock = std::chrono::steady_clock;
std::unique_ptr<WeatherEngine> g_engine; // game thread only
bool g_failed = false;
bool g_previous_active = false;
uint32_t g_focus_epoch = 0;
Clock::time_point g_last{};
double g_next_log = 0;
RainPhase g_last_phase = RainPhase::Dry;
std::mutex g_lock;
WeatherState g_snapshot;
bool g_ready = false; // guarded by g_lock

double LocalDay() {
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
    if (now == std::time_t(-1) || !localtime_r(&now, &tm)) return -1;
    return (tm.tm_hour * 3600.0 + tm.tm_min * 60.0 + tm.tm_sec) / 86400.0;
}
void Publish(const WeatherState& state) {
    std::lock_guard lock(g_lock);
    g_snapshot = state;
    g_ready = true;
}
void LogState(const WeatherState& state) {
    const int minute = static_cast<int>(state.time * 1440.0) % 1440;
    const auto& ambient = state.At(WeatherField::AmbientColor);
    LOGR("sunset: weather %02d:%02d time=%.5f active=%d elapsed=%.1fs phase=%s remaining=%.1fs rain=%.3f wet=%.3f lights=%d ambient=%.3f/%.3f/%.3f fog=%.1f..%.1f lightning=%llu",
        minute / 60, minute % 60, state.time, int(state.active), state.active_seconds,
        PhaseName(state.phase), state.phase_remaining, double(state.rain), double(state.wetness),
        int(state.world_lights), double(ambient[0]), double(ambient[1]), double(ambient[2]),
        double(state.At(WeatherField::FogStart)[0]), double(state.At(WeatherField::FogEnd)[0]),
        static_cast<unsigned long long>(state.lightning_serial));
}
} // namespace

bool ReadWeather(WeatherState& out) {
    std::lock_guard lock(g_lock);
    if (!g_ready) return false;
    out = g_snapshot;
    return true;
}

void WeatherFrame(bool active, uint32_t focus_epoch) noexcept {
    const Config* config = Get();
    if (!config || g_failed) return;
    try {
        auto now = Clock::now();
        double local_day = config->time.real_time && config->time.force_time < 0 ? LocalDay() : -1;
        bool initial = !g_engine;
        if (initial) {
            g_engine = std::make_unique<WeatherEngine>(*config, std::random_device{}(), local_day);
            g_last = now;
            g_focus_epoch = focus_epoch;
            LOGR("sunset: weather runtime ready; day=%.0fs at rate 1 (provisional), rate=%.3f force=%.3f realtime=%d",
                 kDaySeconds, double(config->time.update_rate), double(config->time.force_time), int(config->time.real_time));
        }
        // No catch-up when resuming from pause, loading screens or focus loss.
        double dt = std::chrono::duration<double>(now - g_last).count();
        if (initial || !active || !g_previous_active || focus_epoch != g_focus_epoch || dt > 1.0) dt = 0;
        g_last = now;
        g_focus_epoch = focus_epoch;
        g_engine->Step(dt, active, local_day);
        const auto& state = g_engine->State();
        Publish(state);
        if (initial || active != g_previous_active || state.phase != g_last_phase ||
            (active && state.active_seconds >= g_next_log)) {
            LogState(state);
            g_next_log = state.active_seconds + 15.0;
            g_last_phase = state.phase;
        }
        g_previous_active = active;
    } catch (const std::exception& e) {
        g_failed = true;
        g_engine.reset();
        { std::lock_guard lock(g_lock); g_ready = false; }
        LOGE("sunset: weather runtime disabled: %s", e.what());
    }
}
} // namespace sunset
