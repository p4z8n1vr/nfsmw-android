#include "sunset_sky.h"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace sunset;
int main(){
    WeatherState w{}; SkyParams p{};
    std::array<float,16> view={1,0,0,0,0,0,1,0,0,-1,0,0,0,0,0,1};
    w.values[size_t(WeatherField::SkyBeta)]={.715686f,.576157f,.410467f,0};
    w.values[size_t(WeatherField::SkyMie)]={1,0,0,0};
    w.values[size_t(WeatherField::SkyRayleigh)]={2,0,0,0};
    w.values[size_t(WeatherField::SkyBrightness)]={15,0,0,0};
    w.values[size_t(WeatherField::SkyPower)]={2,0,0,0};
    w.time=.5;assert(BuildSky(w,0,view,90,p));assert(p[0][3]==1 && p[2][2]>.999f && p[2][3]==1);
    assert(std::abs(p[4][3]-1)<1e-5f);assert(p[5][2]==-1 && p[6][1]==1);
    w.time=0;assert(BuildSky(w,0,view,90,p));assert(p[2][2]<-.999f && p[2][3]==0);
    w.time=.25;assert(BuildSky(w,90,view,90,p));assert(p[2][1]>.999f);
    {SkyScope a(&p);assert(CurrentSky()==&p);{SkyScope b(nullptr);assert(!CurrentSky());}assert(CurrentSky()==&p);}assert(!CurrentSky());
    assert(!BuildSky(w,0,{},90,p));assert(p[0][3]==0);assert(!BuildSky(w,0,view,NAN,p));
    std::string src="cbuffer DC {\n    float4 vattr[16];\n};\nfloat4 main(VOut i, bool front : SV_IsFrontFace) : SV_Target {\nfloat4 outc=0;\nif (t0.a == 0) discard;\nalphatest(outc.a);\nreturn outc;\n}\n";
    auto shader=SkyPixelHlsl(src);assert(!shader.empty());assert(shader.find("sunset_atmosphere(i.pos.xy)")!=std::string::npos);assert(shader.find("float4 sunset_sky[12]")!=std::string::npos);
    assert(shader.find("sunMask")!=std::string::npos && shader.find("moonMask")!=std::string::npos);
    w.values[size_t(WeatherField::SunFlare)]={1,0,0,0};
    w.values[size_t(WeatherField::MoonColor)]={.5f,.6f,.7f,.8f};
    w.values[size_t(WeatherField::MoonSize)]={.046f,0,0,0};
    w.time=.5;assert(BuildSky(w,0,view,90,p,false));
    assert(p[9][2]>.999f && p[9][3]==0 && p[7][3]==1);
    assert(BuildSky(w,0,view,90,p,true));assert(p[7][3]==0 && p[9][2]>.999f);
    w.time=0;assert(BuildSky(w,0,view,90,p));
    assert(p[9][2]==0 && p[9][3]>.999f && p[8][3]==.8f && p[9][1]==.046f);
    w.values[size_t(WeatherField::MoonSize)][0]=0;
    assert(BuildSky(w,0,view,90,p));assert(p[9][3]==0);
    w.values[size_t(WeatherField::MoonSize)][0]=NAN;
    assert(BuildSky(w,0,view,90,p));assert(p[9][1]==0 && p[9][3]==0);
    w.time=.5;w.values[size_t(WeatherField::SunFlare)][0]=0;
    assert(BuildSky(w,0,view,90,p,false));assert(p[9][2]==0 && p[7][3]==0);
    assert(!CelestialPipelineReady());SetCelestialPipelineReady(true);assert(CelestialPipelineReady());
    SetCelestialPipelineReady(false);assert(!CelestialPipelineReady());
    assert(shader.find("alphatest(outc.a);")==std::string::npos);
    assert(shader.find("if (t0.a == 0) discard;")==std::string::npos);
    assert(shader.find("sunset_noise")!=std::string::npos);
    assert(shader.find("sunset_cloud_fbm(uv,footprint*1.5)")!=std::string::npos);
    assert(shader.find("octave<6")!=std::string::npos);
    assert(shader.find("fwidth(density)")!=std::string::npos);
    w.values[size_t(WeatherField::CloudColor)]={.4f,.5f,.6f,.7f};
    w.values[size_t(WeatherField::FogSunColor)]={.2f,.3f,.4f,0};
    w.active_seconds=3700;
    assert(BuildSky(w,0,view,90,p));
    assert(p[10][0]==.4f && p[10][3]==.7f && p[11][0]==.2f && p[11][3]==100.f);
    w.active_seconds=NAN;assert(BuildSky(w,0,view,90,p));assert(p[11][3]==0.f);
    assert(ClassifySkyDraw({1,3,0,0})==1);
    assert(ClassifySkyDraw({2,3,0,0})==2);
    assert(ClassifySkyDraw({3,0,0,0})==3);
    assert(ClassifySkyDraw({1,2,0,0})==0);
    assert(ClassifySkyDraw({1,-1,0,0})==0);
    assert(ClassifySkyDraw({0,0,1,0})==0);
    // Looking up at the midnight moon, a valid orthogonal camera basis.
    const std::array<float,16> up={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    w.time=0;assert(BuildSky(w,0,up,90,p));
    const auto lunar=ProjectSkyBody(p,16.f/9.f,true);
    assert(lunar.status==2 && std::abs(lunar.x)<1e-5f && std::abs(lunar.y)<1e-5f);
    assert(ProjectSkyBody(p,16.f/9.f,false).status==0);
    assert(SkyPixelHlsl("bad").empty());assert(SkyPixelHlsl(src+src).empty());
    std::cout<<"PASS: camera basis, sun direction, day/night, scope, invalid inputs, HLSL source injection\n";
}
