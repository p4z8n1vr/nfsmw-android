#include "sunset_atmosphere.h"
#include <cassert>
#include <cmath>
#include <limits>
#include <iostream>
using namespace sunset;
static void put(WeatherState& s,WeatherField f,WeatherVector v){s.values[static_cast<size_t>(f)]=v;}
int main(){
    assert(!InCarRender());
    { CarRenderScope a(true); assert(InCarRender());
      { CarRenderScope b(false); assert(!InCarRender()); }
      assert(InCarRender()); }
    assert(!InCarRender());
    assert(!InCarConnection());
    { CarConnectionScope outer(true);
      assert(InCarConnection() && !InCarRender());
      { CarRenderScope inner(true);
        assert(InCarConnection() && InCarRender()); }
      assert(InCarConnection() && !InCarRender());
      { CarConnectionScope nested(false); assert(!InCarConnection()); }
      assert(InCarConnection()); }
    assert(!InCarConnection() && !InCarRender());
    WeatherState s;
    put(s,WeatherField::FogColor,{.499495357f,.663963497f,.828431368f,0});
    put(s,WeatherField::CloudColor,{.765835285f,.873723626f,.995098054f,.502f});
    put(s,WeatherField::SunFlare,{1,0,0,0});
    auto a=BuildAtmosphere(s,true);
    for(int i=0;i<3;++i){assert(std::abs(a.sky[i]-1)<1e-5f);assert(std::abs(a.cloud[i]-1)<1e-5f);}
    assert(a.sun_visible&&a.suppress_glare);
    assert(!BuildAtmosphere(s,false).suppress_glare);
    s.time=0;put(s,WeatherField::FogColor,{.0513264f,.0688819f,.117647f,0});
    put(s,WeatherField::CloudColor,{.0269127f,.034065f,.0490196f,1});
    put(s,WeatherField::SunFlare,{0,0,0,0});
    a=BuildAtmosphere(s,false);assert(!a.sun_visible&&a.suppress_glare);
    for(int i=0;i<3;++i){assert(a.sky[i]<.2f&&a.cloud[i]<.1f);}
    assert((FogRgb(0xAB123456,a)&0xff000000u)==0xAB000000u);
    a.fog={1,.5f,0};assert(FogRgb(0xAA000000,a)==0xAAFF8000u);
    assert(IsWorldFogCombiner(0x13010c00u));assert(!IsWorldFogCombiner(0x13020c00u));assert(!IsWorldFogCombiner(0x03010c00u));
    put(s,WeatherField::FogColor,{NAN,-5,999,0});a=BuildAtmosphere(s,false);
    for(auto x:a.sky)assert(std::isfinite(x)&&x>=0&&x<=1.35f);
    std::cout<<"PASS: noon neutral, night tint, sun gating, fog packing, combiner signature, invalid floats\n";
}
