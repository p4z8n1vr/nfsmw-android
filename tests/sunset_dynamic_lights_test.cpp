#include "sunset_dynamic_lights.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace sunset;
    assert(LightTextureHash("TREAD")==0x03c906efu);
    assert(LightTextureHash("0x1FF171DF")==0x1ff171dfu);
    assert(!LightTextureHash("0xBADZ"));
    WeatherState w{};
    w.values[size_t(WeatherField::TextureLightPower)][0]=.5f;
    w.values[size_t(WeatherField::CarLightsPower)][0]=1.f;
    assert(LocalLightParams(w)==(WeatherVector{0,.5f,1,1}));
    w.world_lights=true;
    const auto lights=LocalLightParams(w);
    assert(lights[0]==1);
    assert(HeadlightBeamColor(VehicleLightProfile{},1)==0x48ffffffu);
    EmissiveRule r{1,"TEST",{1,.5f,0},4,false,false};
    assert(EmissiveEnergy(r,lights)==(WeatherVector{2,1,0,1}));
    assert(!EmissiveEnergy(r,{0,.5f,1,1})[3]);
    r.always_on=true;r.ignore_weather=true;
    assert(EmissiveEnergy(r,{0,.5f,1,1})==(WeatherVector{4,2,0,1}));
    Config c;c.emissive_rules.push_back(r);
    EmissiveBindings ids;
    AddEmissiveBinding(ids,100,{64,32,11,0,false});
    PublishEmissiveBindings(ids);
    assert(MatchEmissive(c,100,64,32,11)==&c.emissive_rules[0]);
    auto snapshot=g_emissive_bindings;
    PublishEmissiveBindings(ids);
    assert(g_emissive_bindings==snapshot);
    assert(!MatchEmissive(c,100,32,32,11));
    AddEmissiveBinding(ids,100,{64,32,11,1,false});
    PublishEmissiveBindings(ids);
    assert(!MatchEmissive(c,100,64,32,11));
    assert(!EmissivePixelHlsl("invalid",17).size());
    assert(EmissivePixelHlsl("    float4 sunset_world_light;\nfloat3 litWorld=max(r0.rgb,0)*sunset_world_light.rgb;\n",17).find("ssEmission.rgb")!=std::string::npos);
    assert(EmissivePixelHlsl("    float4 sunset_directional[9];\nfloat3 litWorld=max(r0.rgb,0)*ssWorldTint;\n",18).find("ssEmission.rgb")!=std::string::npos);
    assert(EmissivePixelHlsl("    float4 vattr[16];\nalphatest(outc.a);\n",19).find("ssEmission.rgb")!=std::string::npos);
    std::cout<<"dynamic light tests passed\n";
}
