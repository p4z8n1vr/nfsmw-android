#include "sunset_car_normal.h"
#include "sunset_world_maps.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace sunset;
    CarMapLookup ids{};
    ids[1]={0x12340000,64,32,0x0b};
    assert(VerifiedCarNormal(ids,ids[1])==0x1a268b3c);
    assert(!VerifiedCarNormal(ids,{0x12340000,128,64,0x0b}));
    ids[2]=ids[1]; assert(!VerifiedCarNormal(ids,ids[1]));
    ids[2]={0x12350000,64,32,0x0b}; assert(VerifiedCarNormal(ids,ids[2])==0x5ef7bdee);
    for(std::size_t k=0;k<ids.size();++k){
        CarMapLookup sample{};
        sample[k]={0x12340000,64,32,0x0b};
        assert(VerifiedCarNormal(sample,sample[k])==kCarMapCandidates[k].normal);
    }
    const std::string prefix="    float4 sunset_car_specular_scale;\n"
       "float4 main(VOut i, bool front : SV_IsFrontFace) : SV_Target {\n";
    const std::string stage="float3 msc = clamp((float3)((max(r0.rgb, 0) * (1 - saturate(float4(0,0,0,0).rgb)) * sunset_world_light.rgb) + (max(v1.rgb, 0) * max(r0.aaa, 0) * sunset_car_specular_scale.rgb)), -1, 1);\n";
    for(const std::string final:{"float3 litWorld=max(r0.rgb,0);\n","outc.rgb = max(r0.rgb,0);\n"}){
        const auto src=prefix+stage+final;
        const auto mapped=CarNormalPixelHlsl(src,7);
        assert(!mapped.empty() && mapped.find("ssTreadSpec * max(r0.aaa, 0)")!=std::string::npos);
        assert(mapped.find("register(t8)")!=std::string::npos);
        assert(CarNormalPixelHlsl(src,8).find("ssCarNormal.Sample(smp0,(tc0.xy / tc0.w) + texsize[0].zw).rgb")!=std::string::npos);
        assert(CarNormalPixelHlsl(prefix+stage+stage+final,7).empty());
        assert(CarNormalPixelHlsl(src,6).empty());
        const auto geometric=CarNormalPixelHlsl(src,9);
        assert(!geometric.empty());
        assert(geometric.find("register(t8)")==std::string::npos);
        assert(geometric.find("mapN")==std::string::npos);
        assert(geometric.find("float3 M=N;")!=std::string::npos);
        assert(geometric.find("float3 ref=A+D*0.35;")!=std::string::npos);
        assert(geometric.find("ssCarMappedLight(i.pos,float2(0,0),")!=std::string::npos);
    }
    assert(kWorldMapPairs.size()==50);
    for(const auto& p:kWorldMapPairs){
        assert(FindWorldMapPair(p.diffuse)==&p);
        assert(!FindWorldMapPair(p.normal) && !FindWorldMapPair(p.specular));
    }
    std::cout<<"car material and ReTex pairing tests passed\n";
}
