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
    std::string src="cbuffer DC {\n    float4 vattr[16];\n};\nfloat4 main(VOut i, bool front : SV_IsFrontFace) : SV_Target {\nfloat4 outc=0;\nreturn outc;\n}\n";
    auto shader=SkyPixelHlsl(src);assert(!shader.empty());assert(shader.find("sunset_atmosphere(i.pos.xy)")!=std::string::npos);assert(shader.find("float4 sunset_sky[7]")!=std::string::npos);
    assert(SkyPixelHlsl("bad").empty());assert(SkyPixelHlsl(src+src).empty());
    std::cout<<"PASS: camera basis, sun direction, day/night, scope, invalid inputs, HLSL source injection\n";
}
