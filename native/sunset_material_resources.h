#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace sunset {
// Hashes, dimensions, formats and mip counts from the supplied SunSet 1.15.2
// TPK records. These identify resources, NOT a material-to-texture binding.
struct NormalResource {
    const char* name;
    const char* file;
    uint32_t hash, width, height, fourcc, mips;
};
inline constexpr std::array<NormalResource,7> kNormalResources{{
    {"UNIVERSAL_TIRE_N","13ccf4d8.dds",0x13ccf4d8u,256,256,0x31545844u,5},
    {"TREAD_N","1a268b3c.dds",0x1a268b3cu,128,64,0x31545844u,1},
    {"TREADR_N","5ef7bdee.dds",0x5ef7bdeeu,128,64,0x31545844u,1},
    {"SR_CAR_RAINDROPS_N","99052b97.dds",0x99052b97u,512,512,0x35545844u,10},
    {"DAMAGE0_N","adc991db.dds",0xadc991dbu,512,128,0x31545844u,1},
    {"SR_PLAIN_NORMAL","bd2a1cbf.dds",0xbd2a1cbfu,256,256,0x31545844u,9},
    {"DOORLINE_N","c6ede248.dds",0xc6ede248u,256,128,0x31545844u,4},
}};
using DdsHeader=std::array<uint8_t,128>;
inline uint32_t DdsWord(const DdsHeader& h,size_t p) noexcept {
    return uint32_t(h[p]) | uint32_t(h[p+1])<<8 |
           uint32_t(h[p+2])<<16 | uint32_t(h[p+3])<<24;
}
inline uint64_t NormalResourceBytes(const NormalResource& r) noexcept {
    uint64_t bytes=128;
    uint32_t w=r.width,h=r.height;
    const uint32_t block=r.fourcc==0x31545844u?8:16;
    for(uint32_t i=0;i<r.mips;++i){
        bytes+=uint64_t((w+3)/4)*((h+3)/4)*block;
        w=w>1?w/2:1; h=h>1?h/2:1;
    }
    return bytes;
}
// Verify the importer-produced legacy BC DDS header and complete mip payload.
// This does not assert that a texture's RGB channels have a particular encoding.
inline bool ValidNormalResource(const NormalResource& r,const DdsHeader& h,
                                uint64_t bytes) noexcept {
    return DdsWord(h,0)==0x20534444u && DdsWord(h,4)==124 &&
        DdsWord(h,12)==r.height && DdsWord(h,16)==r.width &&
        DdsWord(h,28)==r.mips && DdsWord(h,76)==32 &&
        (DdsWord(h,80)&4u)!=0 && DdsWord(h,84)==r.fourcc &&
        DdsWord(h,112)==0 && bytes==NormalResourceBytes(r);
}
} // namespace sunset
