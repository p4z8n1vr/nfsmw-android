#include "sunset_weather.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace sunset {
namespace {
double Wrap(double t) { return t - std::floor(t); }
float Approach(float value, float target, double dt, double seconds) {
    if (seconds <= 0) return target;
    const auto delta = static_cast<float>(std::min(1.0, dt / seconds));
    return value < target ? std::min(target, value + delta) : std::max(target, value - delta);
}
WeatherSample Pack(const WeatherValues& values) {
    WeatherSample result{};
    for (size_t i = 0; i < kWeatherFields.size(); ++i) {
        const auto& field = kWeatherFields[i];
        const auto it = values.find(field.name);
        if (it == values.end() || it->second.size() != field.components)
            throw std::runtime_error(std::string("invalid weather field: ") + field.name);
        for (size_t c = 0; c < field.components; ++c) {
            if (!std::isfinite(it->second[c])) throw std::runtime_error("non-finite weather value");
            result[i][c] = it->second[c];
        }
    }
    return result;
}
} // namespace

const char* PhaseName(RainPhase phase) noexcept {
    switch (phase) {
        case RainPhase::Dry: return "dry";
        case RainPhase::Light: return "light";
        case RainPhase::Heavy: return "heavy";
    }
    return "unknown";
}

WeatherEngine::WeatherEngine(const Config& config, uint32_t seed, double local_day)
    : time_(config.time), rng_(seed) {
    if (config.weather_keys.size() < 2 || config.weather_keys.size() > 256)
        throw std::runtime_error("invalid weather keyframe count");
    double prev = -1;
    for (const auto& k : config.weather_keys) {
        if (!std::isfinite(k.time) || k.time <= prev || k.time < 0 || k.time >= 1)
            throw std::runtime_error("invalid weather keyframe time");
        keys_.push_back({k.time, Pack(k.clear), Pack(k.rain)});
        prev = k.time;
    }
    const auto& rain = config.settings.At("Rain");
    constexpr const char* names[] = {"DryTime", "LightTime", "HeavyTime"};
    for (size_t i = 0; i < 3; ++i) {
        base_seconds_[i] = 60.0 * rain.At(names[i]).Number();
        random_seconds_[i] = 60.0 * rain.At(std::string(names[i]) + "Random").Number();
        if (base_seconds_[i] < 0 || random_seconds_[i] < 0)
            throw std::runtime_error("negative rain phase duration");
    }
    lightning_interval_ = rain.At("LightningTimeOut").Number();
    if (lightning_interval_ < 0) throw std::runtime_error("negative lightning timeout");
    if (time_.force_time >= 0) state_.time = Wrap(time_.force_time);
    else if (time_.real_time && std::isfinite(local_day) && local_day >= 0) state_.time = Wrap(local_day);
    else if (time_.random_startup_time) state_.time = Uniform();
    Enter(RainPhase::Dry);
    // sample clear noon with the runtime interpolation, regardless of startup time.
    const double initial_time = state_.time;
    state_.time = .5;
    Sample();
    state_.clear_noon_light = WorldLightEnergy(state_);
    state_.clear_noon_diffuse = WorldDiffuseEnergy(state_);
    state_.clear_noon_car = CarLightEnergy(state_);
    state_.time = initial_time;
    Sample();
}

double WeatherEngine::Uniform() {
    return std::generate_canonical<double, 32>(rng_);
}
void WeatherEngine::Enter(RainPhase phase) {
    state_.phase = phase;
    const size_t i = static_cast<size_t>(phase);
    // Avoid zero-duration loops; a zero setting means a minimum one-second phase for this implementation.
    state_.phase_remaining = std::max(1.0, base_seconds_[i] + Uniform() * random_seconds_[i]);
    lightning_remaining_ = std::max(1.0, lightning_interval_);
}

void WeatherEngine::Sample() {
    const auto next = std::upper_bound(keys_.begin(), keys_.end(), state_.time,
        [](double t, const Key& k) { return t < k.time; });
    const auto& left = next == keys_.begin() ? keys_.back() : *(next - 1);
    const auto& right = next == keys_.end() ? keys_.front() : *next;
    double a = left.time, b = right.time, t = state_.time;
    if (b <= a) b += 1.0;
    if (t < a) t += 1.0;
    const float alpha = static_cast<float>(std::clamp((t-a)/(b-a), 0.0, 1.0));
    for (size_t i = 0; i < kWeatherFields.size(); ++i) {
        for (size_t c = 0; c < kWeatherFields[i].components; ++c) {
            const float clear = std::lerp(left.clear[i][c], right.clear[i][c], alpha);
            const float rain = std::lerp(left.rain[i][c], right.rain[i][c], alpha);
            state_.values[i][c] = std::lerp(clear, rain, state_.rain);
        }
    }
    const double on = Wrap(time_.lights_on), off = Wrap(time_.lights_off);
    // A wrapped interval (e.g. 18:29 through 05:46) includes midnight.
    // Use normalized state_.time, not the unwrapped interpolation cursor.
    state_.world_lights = on < off ? state_.time >= on && state_.time < off :
        on > off && (state_.time >= on || state_.time < off);
}

void WeatherEngine::Step(double dt, bool active, double local_day) {
    state_.active = active;
    if (!active) return;
    if (!std::isfinite(dt) || dt < 0) dt = 0;
    // The adapter also clamps frame delta; this cap protects direct callers from suspend/catch-up.
    dt = std::min(dt, 0.25);
    state_.active_seconds += dt;
    if (time_.force_time >= 0) state_.time = Wrap(time_.force_time);
    else if (time_.real_time) {
        if (std::isfinite(local_day) && local_day >= 0) state_.time = Wrap(local_day);
    } else state_.time = Wrap(state_.time + dt * time_.update_rate / kDaySeconds);

    // Consume a phase boundary accurately; phase lengths are at least one second.
    while (dt > 0) {
        const double step = std::min(dt, state_.phase_remaining);
        const bool dry = state_.phase == RainPhase::Dry;
        const float target = dry ? 0.0f : state_.phase == RainPhase::Light ? 0.5f : 1.0f;
        state_.rain = Approach(state_.rain, target, step, kRainBlendSeconds);
        state_.wetness = Approach(state_.wetness, dry ? 0.0f : 1.0f, step,
                                 dry ? time_.dry_time : time_.wet_time);
        if (state_.phase == RainPhase::Heavy && lightning_interval_ > 0) {
            lightning_remaining_ -= step;
            if (lightning_remaining_ <= 0) {
                ++state_.lightning_serial;
                lightning_remaining_ += std::max(1.0, lightning_interval_);
            }
        }
        state_.phase_remaining -= step;
        dt -= step;
        if (state_.phase_remaining <= 0) {
            const auto next = state_.phase == RainPhase::Dry ? RainPhase::Light :
                state_.phase == RainPhase::Light ? RainPhase::Heavy : RainPhase::Dry;
            Enter(next);
        }
    }
    Sample();
}
} // namespace sunset
