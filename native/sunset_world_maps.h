#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
namespace sunset {
// Exact destination hashes from ReTex 2.02 meta.json. Only the three
// diffuse materials observed in the M5B3A multi-texture device trace.
// This is a resource pairing, not a claim about normal/specular encoding.
struct WorldMapPair {
    const char* name;
    uint32_t diffuse, normal, specular;
};
inline constexpr std::array<WorldMapPair,3> kWorldMapPairs{{
    {"TRNS_ALL_LA_PAVEMENTA_YL_01",0x4921de2eu,0x71032236u,0x712fe3b8u},
    {"TRNS_ALL_LZ_PAVEMENTA_WD_01",0xa0405c3du,0x19035965u,0xf80a8327u},
    {"TRNS_ALL_LZ_SIDEWALKA_01",0xb7bc8b97u,0x92397f7fu,0x916c5ac1u},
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
// Input is the already translated directional/fog shader. Preserve every
// combiner, alpha, fog and the guest texture bindings in slots 0..2.
// This shows raw map channels only, not normal mapping or specular lighting.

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
