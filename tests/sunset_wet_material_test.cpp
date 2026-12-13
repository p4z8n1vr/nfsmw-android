#include "sunset_wet_material.h"
#include "sunset_car_normal.h"
#include "sunset_world_maps.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){
    using namespace sunset;
    WeatherState w{};
    w.wetness=1.5f;w.rain=.4f;
    w.values[static_cast<size_t>(WeatherField::RoadMaskIntensity)][0]=1;
    w.values[static_cast<size_t>(WeatherField::WaterColor)]={.5f,.6f,.7f,0};
    w.values[static_cast<size_t>(WeatherField::WaterSpecularPower)][0]=300;
    assert(WetSurfaceParams(w)==(WeatherVector{1,.4f,1,1}));
    assert(WaterSpecularParams(w)==(WeatherVector{.5f,.6f,.7f,300}));
    w.wetness=0;w.rain=0;
    assert(WetSurfaceParams(w)[0]==0);
    w.rain=std::numeric_limits<float>::quiet_NaN();
    assert(WetSurfaceParams(w)[3]==0);
    assert(WetRoadMaterial("TRNS_ALL_LA_PAVEMENTA_YL_01"));
    assert(!WetRoadMaterial("TRNS_ALL_LW_PAVEMENTA_INT_01"));
    assert(!WetRoadMaterial("TRNS_ALL_LZ_PAVEMENTA_PED_01"));
    assert(!WetRoadMaterial("TRNS_GRASSA_LC_PAVEMENTA_WL_01"));
    const std::string world="    float4 sunset_directional[9];\nTexture2D tex3 : register(t3);\n"
       "float4 main(VOut i, bool front : SV_IsFrontFace) : SV_Target {\n"
       "float3 litWorld=max(r0.rgb,0)*ssWorldTint;\n";
    for(unsigned mode:{5u,6u}){
        auto s=WetWorldPixelHlsl(WorldMapProbePixelHlsl(world,mode));
        assert(!s.empty() && s.find("ssWater.w")!=s.npos);
    }
    const std::string car="    float4 sunset_car_specular_scale;\n"
       "float4 main(VOut i, bool front : SV_IsFrontFace) : SV_Target {\n"
       "float3 msc = clamp((float3)((max(r0.rgb, 0) * (1 - saturate(float4(0,0,0,0).rgb)) * sunset_world_light.rgb) + (max(v1.rgb, 0) * max(r0.aaa, 0) * sunset_car_specular_scale.rgb)), -1, 1);\n"
       "float3 msc = clamp((float3)((max(r0.rgb, 0) * (1 - saturate(float4(0,0,0,0).rgb))) + (max(r0.aaa, 0) * max(r1.rgb, 0))), -1, 1);\n";
    for(unsigned mode:{7u,9u}){
        auto s=WetCarPixelHlsl(CarNormalPixelHlsl(car,mode),false);
        assert(!s.empty() && s.find("0.35*saturate(ssWet.x)")!=s.npos);
    }
    auto drops=WetCarPixelHlsl(CarNormalPixelHlsl(car,7),true);
    assert(!drops.empty() && drops.find("saturate(ssWet.y)")!=drops.npos);
    const std::string ref="    float4 vattr[16];\nalphatest(outc.a);\nreturn outc;\n";
    assert(WetReflectionPixelHlsl(ref,true).find("outc.a *=")!=std::string::npos);
    assert(WetReflectionPixelHlsl(ref,false).find("outc.rgb *=")!=std::string::npos);
    assert(WetReflectionPixelHlsl("",true).empty());
    std::cout<<"wet material tests passed\n";
}
