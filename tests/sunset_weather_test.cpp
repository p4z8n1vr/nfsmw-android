#include "sunset_weather.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
using namespace sunset;
static bool near(double a,double b,double tol=1e-5){return std::abs(a-b)<tol;}
static Config fixture() {
    Config c;
    c.time={-1,1,.77f,.24f,2,30,0,false,false,true};
    Value::Map rain;
    for(auto n:{"DryTime","LightTime","HeavyTime"}) {
        rain.emplace(n,Value{std::string("0.01666666666666667")});
        rain.emplace(std::string(n)+"Random",Value{std::string("0")});
    }
    rain.emplace("LightningTimeOut",Value{std::string("1")});
    c.settings=Value{Value::Map{{"Rain",Value{std::move(rain)}}}};
    for(float time:{.25f,.75f}){
        WeatherKey k; k.time=time;
        for(auto f:kWeatherFields){k.clear[f.name]=std::vector<float>(f.components, time*4); k.rain[f.name]=std::vector<float>(f.components, time*4+10);}
        c.weather_keys.push_back(std::move(k));
    }
    return c;
}
static void tick(WeatherEngine& e,int n){while(n--)e.Step(.25,true);}
int main(){
    auto c=fixture(); WeatherEngine e(c,5,-1);
    assert(near(e.State().time,.5)); assert(near(e.State().At(WeatherField::FogEnd)[0],2));
    for (size_t i=0;i<3;++i)
        assert(near(e.State().clear_noon_light[i],5.4));
    const auto noon_reference=e.State().clear_noon_light;
    const auto noon_diffuse=e.State().clear_noon_diffuse;
    const auto noon_car=e.State().clear_noon_car;
    assert(noon_car[0][3]==1.f);
    for(size_t i=0;i<3;++i)assert(near(noon_diffuse[i],4.f));
    e.Step(.25,false); assert(near(e.State().time,.5)); assert(e.State().phase==RainPhase::Dry);
    tick(e,2); assert(near(e.State().time,.5+.5/kDaySeconds));
    tick(e,3); assert(e.State().phase==RainPhase::Light); assert(e.State().wetness>0);
    auto state=e.State(); e.Step(60,false); assert(near(e.State().active_seconds,state.active_seconds)); assert(near(e.State().wetness,state.wetness));
    tick(e,4); assert(e.State().phase==RainPhase::Heavy);
    tick(e,4); assert(e.State().phase==RainPhase::Dry); assert(e.State().lightning_serial==1);
    assert(e.State().rain>0 && e.State().rain<1); assert(e.State().wetness>0 && e.State().wetness<=1);
    c.time.force_time=0; WeatherEngine midnight(c,5,-1); assert(near(midnight.State().At(WeatherField::FogEnd)[0],2)); assert(midnight.State().world_lights);
    assert(midnight.State().clear_noon_light==noon_reference);
    assert(e.State().clear_noon_light==noon_reference);
    assert(midnight.State().clear_noon_diffuse==noon_diffuse);
    assert(e.State().clear_noon_diffuse==noon_diffuse);
    assert(e.State().clear_noon_car==noon_car);
    assert(midnight.State().clear_noon_car==noon_car);
    c.time.force_time=.25f; WeatherEngine at(c,5,-1); assert(near(at.State().At(WeatherField::FogEnd)[0],1)); assert(!at.State().world_lights);
    c.time.real_time=true; at.Step(.25,true,.99); assert(near(at.State().time,.25));
    c.time.force_time=-1; WeatherEngine real(c,5,.99); assert(near(real.State().time,.99)); real.Step(.25,false,.02); assert(near(real.State().time,.99)); real.Step(.25,true,.02); assert(near(real.State().time,.02));
    c.time.real_time=false; c.time.update_rate=3600; WeatherEngine wrap(c,5,-1); tick(wrap,2); assert(near(wrap.State().time,.5));
    c.time.update_rate=0; WeatherEngine frozen(c,5,-1); tick(frozen,4); assert(near(frozen.State().time,.5));
    c.time.random_startup_time=true; WeatherEngine rand1(c,123,-1),rand2(c,123,-1); assert(rand1.State().time==rand2.State().time); assert(rand1.State().time>=0 && rand1.State().time<1);
    c.weather_keys.front().clear.erase("FogEnd"); bool rejected=false; try{WeatherEngine bad(c,5,-1);}catch(const std::exception&){rejected=true;}assert(rejected);
    std::cout<<"PASS synthetic: interpolation, midnight, pause, rain phases, wetness, lightning, time modes, malformed input\n";
}
