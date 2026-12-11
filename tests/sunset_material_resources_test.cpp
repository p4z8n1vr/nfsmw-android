#include "sunset_material_resources.h"
#include <cassert>
#include <iostream>
using namespace sunset;
static void Put(DdsHeader& h,size_t p,uint32_t v){
    for(unsigned i=0;i<4;++i)h[p+i]=uint8_t(v>>(8*i));
}
int main(){
    constexpr uint64_t sizes[]={43776,4224,4224,349680,32896,43832,21888};
    for(size_t i=0;i<kNormalResources.size();++i){
        const auto& r=kNormalResources[i];
        DdsHeader h{};
        Put(h,0,0x20534444u);Put(h,4,124);
        Put(h,12,r.height);Put(h,16,r.width);Put(h,28,r.mips);
        Put(h,76,32);Put(h,80,4);Put(h,84,r.fourcc);
        assert(NormalResourceBytes(r)==sizes[i]);
        assert(ValidNormalResource(r,h,sizes[i]));
        assert(!ValidNormalResource(r,h,sizes[i]-1));
        assert(!ValidNormalResource(r,h,sizes[i]+1));
        for(size_t p:{size_t(0),size_t(4),size_t(12),size_t(16),size_t(28),
                      size_t(76),size_t(80),size_t(84),size_t(112)}){
            auto bad=h;bad[p]^=p==80?4:1;
            assert(!ValidNormalResource(r,bad,sizes[i]));
        }
    }
    std::cout<<"PASS: seven original SunSet normal-resource DDS layouts, invalid headers and truncated payloads\n";
}
