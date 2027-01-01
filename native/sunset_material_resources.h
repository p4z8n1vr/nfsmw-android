#pragma once
#include <array>
#include <bit>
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
inline uint64_t BcDdsBytes(uint32_t w, uint32_t h, uint32_t mips, uint32_t fourcc) noexcept {
    uint64_t bytes=128;
    const uint32_t block=fourcc==0x31545844u?8:16;
    for(uint32_t i=0;i<mips;++i){
        bytes+=uint64_t((w+3)/4)*((h+3)/4)*block;
        w=w>1?w/2:1; h=h>1?h/2:1;
    }
    return bytes;
}
inline uint64_t NormalResourceBytes(const NormalResource& r) noexcept {
    return BcDdsBytes(r.width, r.height, r.mips, r.fourcc);
}
// Verify the importer-produced legacy BC DDS header and complete mip payload.
inline bool ValidBcHeader(const DdsHeader& h, uint32_t fourcc) noexcept {
    return DdsWord(h,0)==0x20534444u && DdsWord(h,4)==124 && DdsWord(h,76)==32 &&
        (DdsWord(h,80)&4u)!=0 && DdsWord(h,84)==fourcc && DdsWord(h,112)==0;
}
inline bool ValidNormalResource(const NormalResource& r,const DdsHeader& h,
                                uint64_t bytes) noexcept {
    return ValidBcHeader(h,r.fourcc) && DdsWord(h,12)==r.height && DdsWord(h,16)==r.width &&
        DdsWord(h,28)==r.mips && bytes==NormalResourceBytes(r);
}

// The SunSet window and sign masks are single-surface BC1 textures.
// They include partial mip chains, down to 16x16 on the larger facades.
inline bool ValidLightMask(const DdsHeader& h, uint64_t bytes) noexcept {
    const uint32_t w = DdsWord(h, 16), height = DdsWord(h, 12), mips = DdsWord(h, 28);
    if (!std::has_single_bit(w) || !std::has_single_bit(height) || w > 1024 || height > 1024 ||
        !mips || mips > std::bit_width(w > height ? w : height) ||
        (mips > 1 && !(DdsWord(h, 8) & 0x20000))) return false;
    constexpr uint32_t bc1 = 0x31545844;
    return ValidBcHeader(h, bc1) && bytes == BcDdsBytes(w, height, mips, bc1);
}
} // namespace sunset
