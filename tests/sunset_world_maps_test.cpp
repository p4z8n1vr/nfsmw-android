#include "sunset_world_maps.h"
#include "sunset_weather.h"
#include <cassert>
#include <string>
#include <iostream>
using namespace sunset;
int main(){
    for(const auto& p:kWorldMapPairs){
        assert(FindWorldMapPair(p.diffuse)==&p);
        assert(WorldMapProbeHash(p,1)==p.normal && WorldMapProbeHash(p,3)==p.normal);
        assert(WorldMapProbeHash(p,2)==p.specular && WorldMapProbeHash(p,4)==p.specular);
        assert(!WorldMapProbeHash(p,0) && !WorldMapProbeHash(p,7));
        assert(WorldMapProbeHash(p,5)==p.normal && WorldMapProbeHash(p,6)==p.normal);
        assert(!FindWorldMapPair(p.normal) && !FindWorldMapPair(p.specular));
    }
    assert(!FindWorldMapPair(0));
    uint32_t ri[]={0x45490000u,0x0c0c0d0du,0x0c0c0d0du,0x0c0c0d0du,
        0x0c140000u,0x0c180a04u,0x08040c01u,0x0a1d3d0cu};
    uint32_t ro[]={0x000020c0u,0x000000cdu,0x000000cdu,0x000000cdu,
        0x000100c0u,0x000000cdu,0x00010c00u,0x00000c00u};
    auto valid=[&](uint32_t modes,uint32_t count){
        return IsWorldMapProbeKey(0x009ad528a2c41f97ull,0x3ba1c8e7e6a52faeull,
                                  modes,count,0x1c00u,ri,ro);
    };
    assert(valid(0x421,69640)); assert(!valid(0x8421,69640)); assert(!valid(0x421,3));
    ri[2]^=1; assert(!valid(0x421,69640)); ri[2]^=1;
    const std::string prefix="Texture2D tex3 : register(t3);\nSamplerState smp0 : register(s0);\n";
    for(const std::string line:{"float3 litWorld=max(r0.rgb,0)*ssWorldTint;\n",
                                "outc.rgb = max(r0.rgb,0)*ssWorldTint;\n"}){
        for(unsigned m=1;m<=4;++m){
            const auto s=WorldMapProbePixelHlsl(prefix+line,m);
            assert(s.find("tex3.Sample(smp0, (tc0.xy / tc0.w) + texsize[0].zw)")!=std::string::npos);
            assert(s.find(m<=2?".rgb;":".aaa;")!=std::string::npos);
            assert(s.find("ssWorldTint")==std::string::npos);
        }
        assert(WorldMapProbePixelHlsl(prefix+line+line,1).empty());
        assert(WorldMapProbePixelHlsl(line,1).empty());
        assert(WorldMapProbePixelHlsl(prefix+line,0).empty());
    }
    const std::string material_prefix="    float4 sunset_directional[9];\n"+prefix+
        "float4 main(VOut i, bool front : SV_IsFrontFace) : SV_Target {\n";
    for(const std::string line:{"float3 litWorld=max(r0.rgb,0)*ssWorldTint;\n",
                                "outc.rgb = max(r0.rgb,0)*ssWorldTint;\n"}){
        for(unsigned mode:{5u,6u}){
            const auto result=WorldMapProbePixelHlsl(material_prefix+line,mode);
            assert(!result.empty());
            assert(result.find("register(t8)")!=std::string::npos);
            assert(result.find("float4 sunset_world_specular;")!=std::string::npos);
            assert(result.find("ssSpecMap.Sample(smp0,uv)")!=std::string::npos);
            assert(result.find("tex3.Sample(smp0,uv)")!=std::string::npos);
            assert(result.find(mode==6?"texsize[0].zw,-1.0)":"texsize[0].zw,1.0)")!=std::string::npos);
            assert(result.find("max(r0.rgb,0)*ssWorldTint")==std::string::npos);
        }
        assert(WorldMapProbePixelHlsl(material_prefix+line+line,5).empty());
        assert(WorldMapProbePixelHlsl(prefix+line,5).empty());
    }
    WeatherState w{};
    auto set=[&](WeatherField f,WeatherVector v){w.values[static_cast<size_t>(f)]=v;};
    set(WeatherField::SpecularColor,{.5f,1.f,.25f,0.f});
    set(WeatherField::SpecularIntensity,{2.f,0.f,0.f,0.f});
    set(WeatherField::CarSpecularIntensity,{0.f,0.f,0.f,0.f});
    set(WeatherField::SpecularPower,{40.f,0.f,0.f,0.f});
    assert((WorldSpecularEnergy(w)==WeatherVector{1.f,2.f,.5f,40.f}));
    set(WeatherField::SpecularIntensity,{0.f,0.f,0.f,0.f});
    assert((WorldSpecularEnergy(w)==WeatherVector{0.f,0.f,0.f,40.f}));
    set(WeatherField::SpecularPower,{-1.f,0.f,0.f,0.f});
    assert((WorldSpecularEnergy(w)==WeatherVector{}));
    std::cout<<"world map and material shader transform tests passed\n";
}
