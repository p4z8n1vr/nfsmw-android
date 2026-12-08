#include "sunset_atmosphere.h"
#include "sunset_sky.h"
#include "core/log.h"
#include <exception>

namespace sunset {
namespace {
thread_local Atmosphere g_atmosphere;
thread_local bool g_scoped=false;
thread_local bool g_announced=false;
thread_local bool g_failed=false;
thread_local bool g_first_sky=false, g_first_cloud=false, g_first_fog=false, g_first_combiner=false;
thread_local double g_next_log=0;
thread_local uint64_t g_sky=0,g_cloud=0,g_fog=0,g_combiner=0;
}
void BeginAtmosphereFrame(bool enabled) noexcept {
    ResetDeferredSky();
    g_scoped=false;
    if(!enabled || g_failed) return;
    try {
        const auto* cfg=Get();
        WeatherState weather;
        if(!cfg || !ReadWeather(weather)) return;
        const bool disable_glare=cfg->settings.At("Config").At("DisableSunFlare").Boolean();
        g_atmosphere=BuildAtmosphere(weather,disable_glare);
        g_scoped=true;
        if(!g_announced || (weather.active && weather.active_seconds>=g_next_log)) {
            auto& a=g_atmosphere;
            WeatherVector sun{};
            if(BuildSunDirection(weather.time,cfg->time.sun_azimuth,sun)) {
                LOGR("sunset: directional input sun=%.3f/%.3f/%.3f daylight=%.3f",
                     double(sun[0]),double(sun[1]),double(sun[2]),double(sun[3]));
            }
            LOGR("sunset: atmosphere time=%.5f sky=%.3f/%.3f/%.3f cloud=%.3f/%.3f/%.3f fog=%.3f/%.3f/%.3f sun=%d glare_off=%d draws=%llu/%llu/%llu/%llu",
                weather.time,double(a.sky[0]),double(a.sky[1]),double(a.sky[2]),double(a.cloud[0]),double(a.cloud[1]),double(a.cloud[2]),
                double(a.fog[0]),double(a.fog[1]),double(a.fog[2]),int(a.sun_visible),int(a.suppress_glare),
                static_cast<unsigned long long>(g_sky),static_cast<unsigned long long>(g_cloud),
                static_cast<unsigned long long>(g_fog),static_cast<unsigned long long>(g_combiner));
            g_announced=true;
            g_next_log=weather.active_seconds+15;
        }
    } catch(const std::exception& e) {
        g_scoped=false;
        g_failed=true;
        LOGE("sunset: atmosphere disabled: %s",e.what());
    }
}
void EndAtmosphereFrame() noexcept {g_scoped=false;ResetDeferredSky();}
const Atmosphere* CurrentAtmosphere() noexcept {return g_scoped?&g_atmosphere:nullptr;}
void NoteSkyLayer(uint32_t layer) noexcept {
    if(layer==0){++g_sky;if(!g_first_sky){g_first_sky=true;LOGR("sunset: sky dome draw connected (layer 0)");}}
    else if(layer==1 || layer==2){++g_cloud;if(!g_first_cloud){g_first_cloud=true;LOGR("sunset: cloud draw connected (layer %u)",layer);}}
}
void NoteFogDraw(bool combiner) noexcept {
    ++g_fog;
    if(!g_first_fog){g_first_fog=true;LOGR("sunset: fog render-state color connected");}
    if(combiner){++g_combiner;if(!g_first_combiner){g_first_combiner=true;LOGR("sunset: world fog final combiner connected");}}
}
} // namespace sunset
