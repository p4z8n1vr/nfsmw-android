#include "sunset_post.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){
    using namespace sunset;
    WeatherState w{};
    auto set=[&](WeatherField f,WeatherVector v){w.values[static_cast<size_t>(f)]=v;};
    set(WeatherField::BloomPower,{1.5,0,0,0});
    set(WeatherField::BloomThreshold,{2,0,0,0});
    set(WeatherField::ExposureKey,{.3f,0,0,0});
    set(WeatherField::ExposureMin,{.8f,0,0,0});
    set(WeatherField::ExposureMax,{1.2f,0,0,0});
    set(WeatherField::GodRaysColor,{1,.5f,.25f,0});
    auto p=BuildPostParams(w,true,true,true);
    assert(p.bloom[0]==1.5f && p.bloom[1]==2.f);
    assert(BloomIntensity(.2f,p.bloom)==.2f*1.5f);
    assert(BloomIntensity(.2f,BuildPostParams(w,false,false,false).bloom)==0.f);
    assert(p.exposure[3]==1 && p.rays[3]==1);
    w.rain=1;assert(BuildPostParams(w,true,true,true).rays[3]==0);
    w.rain=0;w.time=0;assert(BuildPostParams(w,true,true,true).rays[3]==0);
    set(WeatherField::ExposureMax,{.1f,0,0,0});
    assert(BuildPostParams(w,true,true,true).exposure[3]==0);
    set(WeatherField::BloomPower,{std::numeric_limits<float>::quiet_NaN(),0,0,0});
    assert(BloomIntensity(.2f,BuildPostParams(w,true,true,true).bloom)==.2f);
    const std::string src="float4 src; float4 post; };\nfloat4 psmain(O i) : SV_Target {\n    float3 c = Source(uv, px);\n}";
    const auto shader=PostPresentHlsl(src);
    assert(!shader.empty() && shader.find("ssPost(Source(uv, px),uv)")!=shader.npos);
    assert(PostPresentHlsl(src+src).empty());
    assert(FindPostLut("FILTER_CARBON2")->hash==0x533f27ebu);
    assert(!FindPostLut("../wrong"));
    std::array<uint8_t,128> dds{};
    auto put=[&](unsigned p,uint32_t x){for(unsigned i=0;i<4;++i)dds[p+i]=uint8_t(x>>(8*i));};
    put(0,0x20534444);put(4,124);put(12,1024);put(16,32);put(28,1);
    put(76,32);put(80,0x41);put(88,32);put(92,0xff0000);put(96,0xff00);put(100,0xff);
    assert(ValidPostLut(dds,131200));
    assert(!ValidPostLut(dds,131199));
    put(12,512);assert(!ValidPostLut(dds,131200));
    assert(shader.find("ssColorCube.SampleLevel(ls,uv0,0)")!=shader.npos);
    assert(shader.find("ssColorCube.Load")==shader.npos);
    assert(shader.find("ssExposure.y==ssExposure.z")!=shader.npos);
    assert(shader.find("p.y+32.0*z1+0.5")!=shader.npos);
    assert(shader.find("ssBloom.y/(1.0+ssBloom.y)")!=shader.npos);
    std::cout<<"post parameter and shader transform tests passed\n";
}
