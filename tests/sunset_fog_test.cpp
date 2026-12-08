#include "sunset_fog.h"
#include "gpu/shaders.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
using namespace sunset;
int main(){
    WeatherState w{};
    w.values[size_t(WeatherField::FogStart)][0]=150;
    w.values[size_t(WeatherField::FogEnd)][0]=500;
    w.values[size_t(WeatherField::FogPower)][0]=.5f;
    w.values[size_t(WeatherField::FogExponent)][0]=.8f;
    auto p=BuildFog(w);assert(ValidFog(p));
    auto u=MakeFogUniform(p,0,0);assert(u.reference[2]==1);
    for(int i=0;i<=100;i++){float a=i/100.f;assert(std::abs(RemapFogAmount(a,u)-a)<1e-5f);}
    u=MakeFogUniform(p,150,500);assert(u.reference[2]==0);
    auto night=MakeFogUniform({150,750,.2f,.8f},150,500);
    auto rain=MakeFogUniform({30,150,.7f,.6f},150,500);
    assert(RemapFogAmount(.5f,night)<.5f&&RemapFogAmount(.5f,rain)>.5f);
    assert(RemapFogAmount(0,rain)==0&&RemapFogAmount(1,rain)==1);
    assert(RemapFogAmount(.5f,MakeFogUniform({150,500,0,.8f},150,500))==0);
    assert(!ValidFog({500,150,.5f,.8f}));assert(!ValidFog({0,500,.5f,NAN}));
    assert(RemapFogAmount(.3f,MakeFogUniform({0,0,0,0},0,0))==.3f);
    assert(RemapFogAmount(NAN,u)==0);
    std::string src="cbuffer DC {\n    float4 vattr[16];\n};\nfloat4 outc;\noutc.rgb = max(float4(0,0,0,0).rgb, 0) + lerp(max(r0.rgb, 0), max(pc[16].rgb, 0), max(fogin.aaa, 0));\noutc.a = max(r0.a, 0);\nalphatest(outc.a);\nreturn outc;\n";
    auto shader=FogPixelHlsl(src);assert(!shader.empty());
    assert(shader.find("float4 sunset_fog_reference;")!=std::string::npos);
    assert(shader.find("proxyDistance")!=std::string::npos);
    assert(shader.find("float4 sunset_world_light;")!=std::string::npos);
    assert(shader.find("max(r0.rgb,0)*sunset_world_light.rgb")!=std::string::npos);
    WeatherState lighting{};
    lighting.values[size_t(WeatherField::AmbientColor)]={.5f,.5f,.5f,0};
    lighting.values[size_t(WeatherField::DiffuseColor)]={1.f,1.f,1.f,0};
    lighting.values[size_t(WeatherField::AmbientIntensity)][0]=2.f;
    lighting.values[size_t(WeatherField::DiffuseIntensity)][0]=1.f;
    lighting.clear_noon_light=WorldLightEnergy(lighting);
    auto noon=BuildWorldLightTint(lighting);
    for(size_t i=0;i<3;++i)assert(std::abs(noon[i]-1.f)<1e-5f);
    lighting.values[size_t(WeatherField::AmbientIntensity)][0]=.4f;
    lighting.values[size_t(WeatherField::DiffuseIntensity)][0]=0.f;
    lighting.values[size_t(WeatherField::AmbientColor)]={.3f,.4f,.5f,0};
    auto night_light=BuildWorldLightTint(lighting);
    assert(night_light[0]<night_light[2]);
    for(size_t i=0;i<3;++i)assert(night_light[i]>=.08f&&night_light[i]<.5f);
    assert(MakeFogUniform(p,150,500,night_light).light==night_light);
    assert(MakeFogUniform(p,150,500).light[0]==1.f);
    lighting.values[size_t(WeatherField::AmbientIntensity)][0]=NAN;
    auto invalid=BuildWorldLightTint(lighting);
    for(size_t i=0;i<3;++i)assert(invalid[i]==1.f);
    lighting.values[size_t(WeatherField::AmbientIntensity)][0]=.4f;
    lighting.clear_noon_light={};
    assert(BuildWorldLightTint(lighting)[0]==1.f);
    assert(shader.find("outc.a = max(r0.a, 0);")!=std::string::npos);
    assert(shader.find("alphatest(outc.a);")!=std::string::npos);
    assert(FogPixelHlsl(src+src).empty()&&FogPixelHlsl("invalid").empty());
    gpu::PixelKey key{};
    key.programmable=1;
    key.final_abcd=0x13010c00u;
    key.final_efg=0x00001c00u;
    const auto original_fog=gpu::PixelHlsl(key);
    const auto generated_fog=FogPixelHlsl(original_fog);
    assert(!generated_fog.empty());
    assert(FogPixelHlsl(original_fog,true).empty());
    key.final_abcd=0x00010c00u;
    const auto original_nofog=gpu::PixelHlsl(key);
    const auto generated_nofog=FogPixelHlsl(original_nofog,true);
    assert(!generated_nofog.empty());
    assert(generated_nofog.find("outc.rgb = max(r0.rgb,0)*sunset_world_light.rgb;")!=std::string::npos);
    assert(generated_nofog.find("proxyDistance")==std::string::npos);
    assert(generated_nofog.find("alphatest(outc.a);")!=std::string::npos);
    assert(FogPixelHlsl(original_nofog).empty());
    assert(MakeFogUniform({},0,0,night_light).light==night_light);
    const auto dfog=DirectionalPixelHlsl(generated_fog);
    const auto dclear=DirectionalPixelHlsl(generated_nofog);
    for(const auto* source:{&dfog,&dclear}){
        assert(!source->empty());
        assert(source->find("float4 sunset_directional[9];")!=std::string::npos);
        assert(source->find("ddx(worldPos)")!=std::string::npos);
        assert(source->find("ssWorldTint")<source->find("alphatest(outc.a);"));
        assert(source->find("max(r0.rgb,0)*ssWorldTint")!=std::string::npos);
        assert(source->find("alphatest(outc.a);")!=std::string::npos);
    }
    assert(DirectionalPixelHlsl(original_fog).empty());
    assert(DirectionalPixelHlsl(dfog).empty());
    assert(IsDirectionalWorldKey(0xBDB879C96EFED928ull));
    assert(!IsDirectionalWorldKey(0xF6C536D80BC9BD6Cull));
    assert(!IsDirectionalWorldKey(0));
    WeatherState dw{};
    dw.values[size_t(WeatherField::AmbientColor)]={.5f,.5f,.5f,0};
    dw.values[size_t(WeatherField::DiffuseColor)]={1.f,1.f,1.f,0};
    dw.values[size_t(WeatherField::AmbientIntensity)][0]=1.f;
    dw.values[size_t(WeatherField::DiffuseIntensity)][0]=1.f;
    dw.clear_noon_light=WorldLightEnergy(dw);
    dw.clear_noon_diffuse=WorldDiffuseEnergy(dw);
    auto de=BuildDirectionalEnergy(dw);
    const WorldLightTint neutral{1.f,1.f,1.f,0.f};
    const WeatherVector up{0,0,1,0}, east{1,0,0,0}, west{-1,0,0,0};
    assert(de[0][3]==1.f);
    for(const auto& n:{up,east,west}){
        auto tint=DirectionalTint(de,n,up,neutral);
        for(size_t i=0;i<3;++i)assert(std::abs(tint[i]-1.f)<1e-5f);
    }
    const WeatherVector lowSun{.8660254f,0,.5f,0};
    const auto litEast=DirectionalTint(de,east,lowSun,neutral);
    const auto litWest=DirectionalTint(de,west,lowSun,neutral);
    assert(litEast[0]>litWest[0]);
    assert(DirectionalTint(de,{},lowSun,neutral)==neutral);
    assert(DirectionalTint({},east,lowSun,neutral)==neutral);
    dw.values[size_t(WeatherField::DiffuseIntensity)][0]=0.f;
    de=BuildDirectionalEnergy(dw);
    assert(DirectionalTint(de,east,lowSun,neutral)==
           DirectionalTint(de,west,lowSun,neutral));
    dw.clear_noon_light={};
    assert(BuildDirectionalEnergy(dw)[0][3]==0.f);
    std::cout<<"PASS: world lighting, fog/no-fog SDK HLSL variants, alpha preservation, fallback\n";
}
