#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
namespace sunset {
// ReTex 2.02 destination hashes. A zero specular hash denotes a material
// authored with only a normal map. All declared maps must come from one pack.
struct WorldMapPair {
    const char* name;
    uint32_t diffuse, normal, specular;
};
inline constexpr std::array<WorldMapPair,53> kWorldMapPairs{{
    {"ARC_COURTGD_02",0x05dbf74du,0x623fe275u,0xcb718837u},
    {"ARC_BS_TILES_01",0x6e7dfea9u,0x351c8a51u,0x140a8913u},
    // Both Xbox tile names map to the same RETEX_BS_TILES_01 image.
    {"ARC_BS_TILES_02",0x6e7dfeaau,0x351c8a51u,0x140a8913u},
    {"TRNS_ALL_LZ_PAVEMENTA_WDIAL_01",0xb8c6da93u,0x63ad9afbu,0x06eb673du},
    {"TRNS_ALL_LZ_PAVEMENTB_WDIAL_01",0xbcd16bb4u,0xf6877cfcu,0xaa32d4feu},
    {"TRNS_ALL_LZ_PAVEMENTA_YDIAL_01",0x914a8455u,0xaa3c767du,0xa5a97a3fu},
    {"TRNS_ALL_LZ_PAVEMENTB_YDIAL_01",0x95551576u,0x3d16587eu,0x48f0e800u},
    {"TRNS_ALL_LA_PAVEMENTA_YD_01",0x491d7b26u,0x461d782eu,0xcd4c5bb0u},
    {"TRNS_ALL_LAB_PAVEMENTA_WLYL_01",0xb56a97d3u,0x158ff03bu,0xd5b76c7du},
    {"TRNS_ALL_LAB_PAVEMENTB_WLYL_01",0x29e708d4u,0x21c5161cu,0x10f7a61eu},
    {"TRNS_ALL_LB_PAVEMENTA_WL_01",0xdbd78f2du,0xde05de55u,0xdbc70c17u},
    {"TRNS_ALL_LB_PAVEMENTB_WL_01",0x28d1cbeeu,0x194617f6u,0x0cba6978u},
    {"TRNS_ALL_LAB_PAVEMENTA_WDYD_01",0xa2bcefc3u,0x6fb1fa2bu,0x06ee3a6du},
    {"TRNS_ALL_LAB_PAVEMENTB_WDYD_01",0x173960c4u,0x7be7200cu,0x422e740eu},
    {"TRNS_ALL_LB_PAVEMENTA_WD_01",0xdbd32c25u,0xb320344du,0x37e3840fu},
    {"TRNS_ALL_LB_PAVEMENTB_WD_01",0x28cd68e6u,0xee606deeu,0x68d6e170u},
    {"TRNS_ALL_LA_PAVEMENTA_YL_01",0x4921de2eu,0x71032236u,0x712fe3b8u},
    {"TRNS_ALL_LA_PAVEMENTB_YL_01",0x961c1aefu,0xac435bd7u,0xa2234119u},
    {"TRNS_ALL_LB_PAVEMENTA_NL_01",0xdb34b2a4u,0x257795ecu,0xb767f1eeu},
    {"TRNS_ALL_LB_PAVEMENTB_NL_01",0x282eef65u,0x60b7cf8du,0xe85b4f4fu},
    {"TRNS_ALL_LA_PAVEMENTB_YD_01",0x9617b7e7u,0x815db1cfu,0xfe3fb911u},
    {"TRNS_ALL_LZ_PAVEMENTA_WD_01",0xa0405c3du,0x19035965u,0xf80a8327u},
    {"TRNS_ALL_LZ_PAVEMENTB_WD_01",0xed3a98feu,0x54439306u,0x28fde088u},
    {"TRNS_COBBLEA_01",0x8606124du,0xc09d9d75u,0xf1248337u},
    {"TRNS_GRASSA_LC_PAVA_WL_PAVATRANS_01",0x5c5c9cacu,0x8362e6f4u,0xf2bb60f6u},
    {"TRNS_GRASSA_LC_PAVEMENTA_WL_01",0xc48ab616u,0x6cdd051eu,0xefe3eca0u},
    {"TRNS_GRAVELA_LC_PAVEMENTB_GRAVELA_01",0xdf432877u,0x1e52e05fu,0x4bf803a1u},
    {"TRNS_GRAVELA_LD_GRAVELA_01",0x6af91977u,0xc5cfb15fu,0x9c0c94a1u},
    {"TRNS_ALL_LW_PAVEMENTA_INT_01",0xbe10f98au,0xfc2e5e12u,0x25627894u},
    {"TRNS_ALL_LW_PAVEMENTB_INT_01",0xaa52ce6bu,0x9f75cbd3u,0x74c18215u},
    {"RO_GENFILL_CRK",0xd5a08d5fu,0x7ce0b047u,0x2580b989u},
    {"TRNS_DIRTPATHA_02",0x49de48e7u,0xc3f722cfu,0x39c8ea11u},
    {"TRNS_DIRTPATHA_GRASSA_02",0xc9f5ec67u,0x6fa3d64fu,0xc3b2bd91u},
    {"TRNS_DIRTPATHA_LA_DIRTPATHA_01",0xe834aa72u,0x5ef4f9fau,0xc680fa7cu},
    {"TRNS_DIRTPATHA_LC_DIRTPATHA_GRASSA_01",0xf34f8d74u,0xe11626bcu,0x598c0ebeu},
    {"TRNS_ALL_LZ_SIDEWALKA_01",0xb7bc8b97u,0x92397f7fu,0x916c5ac1u},
    {"TRNS_ALL_LZ_SIDEWALKA_02",0xb7bc8b98u,0x7e7b5460u,0x93c18362u},
    {"TRNS_ALL_LZ_SIDEWALKB_01",0xb7bd17f8u,0x179634c0u,0x05e8cbc2u},
    {"TRNS_ALL_LZ_SIDEWALKA_DRIVEWAY_01",0x5fa6f061u,0x11fd5d09u,0xd6a74dcbu},
    {"TRNS_ALL_LZ_PAVEMENTA_PED_01",0x97fbd9bbu,0x1db6fd23u,0xb7661f65u},
    {"TRNS_ALL_LZ_PAVEMENTB_PED_01",0x843dae9cu,0xc0fe6ae4u,0x06c528e6u},
    {"TRNS_COBBLEA_LA_COBBLEA_01",0x80015be0u,0xc1ba03a8u,0xff7bc0aau},
    {"TRNS_COBBLEA_LC_COBBLEA_CURBA_01",0x07a4f3eeu,0xf5fc3ff6u,0x75c69178u},
    {"TER_COBBLE1",0x8730aa81u,0xa24c7329u,0x45fa5bebu},
    {"TER_COBBLE2",0x8730aa82u,0x8e8e480au,0x484f848cu},
    // This texture uses the shorter _NOR suffix in both the pack and the Xbox TPK.
    {"MD_GRASSYTILE1024",0x9717031du,0x8322b7ebu,0xe77c7607u},
    {"TRN_OLDCONCRETE_SIMPLE",0x032ea50du,0x9d8d9835u,0x3856cdf7u},
    {"TRN_PAINTEDCONCRETE",0x7e39544au,0x558d20d2u,0u},
    {"ARC_CAMPUS_PKD_LOT",0x2f8824a9u,0xec7ff051u,0xaf5c6f13u},
    {"ARC_CAMPUS_PKD_STALLS",0x8747c92du,0x35b0d855u,0x786b8617u},
    {"TRNS_GRUNGA_LD_GRUNGA_01",0xa11b04fbu,0xed2d0063u,0x2f0252a5u},
    {"TRNS_ALL_LW_BOARDWALKB_01",0xa6f5cd78u,0x643bba40u,0x986ef142u},
    {"TRNS_ALL_LZ_BOARDWALKA_01",0x90cb8a5au,0x36e3e4e2u,0x88680b64u},
}};
inline constexpr const WorldMapPair* FindWorldMapPair(uint32_t hash) noexcept {
    for (const auto& m:kWorldMapPairs) if (m.diffuse==hash) return &m;
    return nullptr;
}
// 1/2 RGB probes, 3/4 alpha probes, 5/6 dual-map shading with normal Y +/-.
inline constexpr uint32_t WorldMapProbeHash(const WorldMapPair& m,unsigned mode) noexcept {
    return mode==1||mode==3||mode==5||mode==6 ? m.normal : mode==2||mode==4 ? m.specular : 0;
}
inline constexpr const char* WorldMapProbeName(unsigned mode) noexcept {
    switch(mode) {
        case 1: return "normal-rgb";
        case 2: return "specular-rgb";
        case 3: return "normal-alpha";
        case 4: return "specular-alpha";
        case 5: return "shading";
        case 6: return "shading-flip-y";
        default: return "off";
    }
}
// Only the exact observed eight-stage world material; slot 3 is unused.
// Keep any real Xbox slot 3 binding out of this probe, even if mode==0.
inline bool IsWorldMapProbeKey(uint64_t vs,uint64_t key,uint32_t modes,
    uint32_t count,uint32_t final_efg,const uint32_t* in,const uint32_t* out) noexcept {
    constexpr uint32_t ri[]={0x45490000u,0x0c0c0d0du,0x0c0c0d0du,0x0c0c0d0du,
        0x0c140000u,0x0c180a04u,0x08040c01u,0x0a1d3d0cu};
    constexpr uint32_t ro[]={0x000020c0u,0x000000cdu,0x000000cdu,0x000000cdu,
        0x000100c0u,0x000000cdu,0x00010c00u,0x00000c00u};
    if(vs!=0x009ad528a2c41f97ull || key!=0x3ba1c8e7e6a52faeull ||
       modes!=0x421u || (count&255u)!=8u || final_efg!=0x1c00u) return false;
    for(unsigned i=0;i<8;++i) if(in[i]!=ri[i] || out[i]!=ro[i]) return false;
    return true;
}
// Both maps are sampled with the verified projected diffuse UV.
// This is an initial compatibility BRDF, not a PC shader translation.
inline std::string WorldMaterialPixelHlsl(std::string s,unsigned mode) {
    if(mode!=5 && mode!=6)return {};
    auto replace=[&](std::string_view from,std::string_view to){
        const auto at=s.find(from);
        if(at==std::string::npos||s.find(from,at+from.size())!=std::string::npos)return false;
        s.replace(at,from.size(),to);
        return true;
    };
    if(!replace("    float4 sunset_directional[9];\n",
                "    float4 sunset_directional[9];\n    float4 sunset_world_specular;\n"))return {};
    // Preserve t0..t3 and s0..s3; t8 maps to auxiliary descriptor binding 10.
    if(!replace("Texture2D tex3 : register(t3);\n",
                "Texture2D tex3 : register(t3);\nTexture2D ssSpecMap : register(t8);\n"))return {};
    const std::string entry="float4 main(VOut i, bool front : SV_IsFrontFace) : SV_Target {\n";
    const std::string helper=R"HLSL(
float3 ss_material_lighting(float3 base, float3 fallback, float4 pixel, float2 uv, float ysign) {
    float3 previous=base*fallback;
    float3 mapN=tex3.Sample(smp0,uv).rgb*2.0-1.0;
    mapN.y*=ysign;
    float3 specMask=saturate(ssSpecMap.Sample(smp0,uv).rgb);
    float4 rect=sunset_directional[4];
    float2 ndc=(pixel.xy-rect.xy)/max(rect.zw,1.0)*2.0-1.0;
    float3 ray=sunset_directional[3].xyz
        +sunset_directional[1].xyz*ndc.x*sunset_directional[1].w
        +sunset_directional[2].xyz*ndc.y*sunset_directional[1].w*rect.w/max(rect.z,1.0);
    float3 P=ray/max(pixel.w,1e-8);
    float3 dx=ddx(P),dy=ddy(P);
    float2 ux=ddx(uv),uy=ddy(uv);
    float3 N=cross(dx,dy);
    float nn=dot(N,N);
    float det=ux.x*uy.y-ux.y*uy.x;
    float mm=dot(mapN,mapN);
    if(!(rect.z>0 && rect.w>0 && pixel.w>1e-8 &&
         nn>1e-14 && nn<1e20 && abs(det)>1e-12 && mm>1e-6 &&
         sunset_directional[5].w==1 && sunset_world_specular.w>0))return previous;
    N*=rsqrt(nn);
    if(dot(N,P)>0)N=-N;
    float3 T=(dx*uy.y-dy*ux.y)/det;
    float3 Braw=(dy*ux.x-dx*uy.x)/det;
    T-=N*dot(N,T);
    float tt=dot(T,T);
    if(!(tt>1e-12 && tt<1e20))return previous;
    T*=rsqrt(tt);
    float3 B=cross(N,T);
    if(dot(B,Braw)<0)B=-B;
    float3 mapped=T*mapN.x+B*mapN.y+N*mapN.z;
    float mn=dot(mapped,mapped);
    if(!(mn>1e-8 && mn<1e4))return previous;
    mapped*=rsqrt(mn);
    float3 L=sunset_directional[0].xyz;
    float lambert=L.z>0?saturate(dot(mapped,L)):0;
    // Use geometric noon reference, so the normal map does not cancel its own detail.
    float3 ref=sunset_directional[7].rgb+sunset_directional[8].rgb*saturate(N.z);
    if(any(ref<=0.0001))return previous;
    float3 energy=sunset_directional[5].rgb+sunset_directional[6].rgb*lambert;
    float3 diffuse=base*clamp(energy/ref,0.08,1.6);
    float3 spec=0;
    float pp=dot(P,P);
    if(L.z>0 && lambert>0 && pp>1e-12 && pp<1e20) {
        float3 V=-P*rsqrt(pp);
        // Phong compatibility term; original PC BRDF/exponent convention not verified.
        float highlight=pow(saturate(dot(reflect(-L,mapped),V)),sunset_world_specular.w);
        spec=specMask*sunset_world_specular.rgb*highlight;
    }
    return max(diffuse+spec,0.0);
}
)HLSL";
    if(!replace(entry,helper+entry))return {};
    const std::string call="ss_material_lighting(max(r0.rgb,0),ssWorldTint,i.pos,(tc0.xy / tc0.w) + texsize[0].zw,"
        +std::string(mode==6?"-1.0)":"1.0)");
    if(!replace("max(r0.rgb,0)*ssWorldTint",call))return {};
    return s;
}

inline std::string WorldMapProbePixelHlsl(std::string s,unsigned mode) {
    if(mode==5||mode==6)return WorldMaterialPixelHlsl(s,mode);
    if(mode<1||mode>4)return {};
    auto unique=[&](std::string_view token){
        auto p=s.find(token);
        return p!=std::string::npos && s.find(token,p+token.size())==std::string::npos;
    };
    constexpr std::string_view anchor="max(r0.rgb,0)*ssWorldTint";
    if(!unique(anchor)||!unique("Texture2D tex3 : register(t3);\n")||
       !unique("SamplerState smp0 : register(s0);\n"))return {};
    // Same projected UV and texel offset as SDK TexUv for non-rect,
    // non-target slot 0. Reuse its sampler/addressing.
    std::string sample="tex3.Sample(smp0, (tc0.xy / tc0.w) + texsize[0].zw)";
    sample+=mode<=2?".rgb":".aaa";
    s.replace(s.find(anchor),anchor.size(),sample);
    return s;
}
} // namespace sunset
