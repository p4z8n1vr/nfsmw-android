#pragma once
#include "sunset_car_map_identity.h"
#include <string>
#include <string_view>

namespace sunset {
// Exact name lookup plus live draw identity. The caller also requires the
// verified opaque car combiner. Unknown or ambiguous textures use geometry.
inline constexpr uint32_t kVerifiedTreadNormal=0x1a268b3cu;
inline uint32_t VerifiedCarNormal(const CarMapLookup& ids, CarMapTextureId id) noexcept {
    const int match=MatchCarMap(ids,id);
    return match>=0 ? kCarMapCandidates[std::size_t(match)].normal : 0u;
}

// The input already includes the M5B2B split material and fog. Keep the
// original alpha and environment term. A compatibility BRDF, not the PC FX.
inline std::string CarNormalPixelHlsl(std::string s, unsigned mode) {
    if(mode!=7 && mode!=8 && mode!=9)return {};
    auto replace=[&](std::string_view from,std::string_view to){
        auto p=s.find(from);
        if(p==std::string::npos || s.find(from,p+from.size())!=std::string::npos)return false;
        s.replace(p,from.size(),to);
        return true;
    };
    if(!replace("    float4 sunset_car_specular_scale;\n",
                "    float4 sunset_car_specular_scale;\n"
                "    float4 ssCarDirectional[9];\n"
                "    float4 ssCarEnergy[3];\n"
                "    float4 ssCarPower;\n"))return {};
    const std::string entry="float4 main(VOut i, bool front : SV_IsFrontFace) : SV_Target {\n";
    std::string helper=R"HLSL(
Texture2D ssCarNormal : register(t8);
void ssCarMappedLight(float4 pixel,float2 uv,float3 oldSpec,out float3 tint,out float3 spec) {
    tint=sunset_world_light.rgb;
    spec=oldSpec;
    float3 mapN=ssCarNormal.Sample(smp0,uv).rgb*2.0-1.0;
    float4 rect=ssCarDirectional[4];
    float2 ndc=(pixel.xy-rect.xy)/max(rect.zw,1.0)*2.0-1.0;
    float3 ray=ssCarDirectional[3].xyz
        +ssCarDirectional[1].xyz*ndc.x*ssCarDirectional[1].w
        +ssCarDirectional[2].xyz*ndc.y*ssCarDirectional[1].w*rect.w/max(rect.z,1.0);
    float3 P=ray/max(pixel.w,1e-8);
    float3 dx=ddx(P),dy=ddy(P);
    float2 ux=ddx(uv),uy=ddy(uv);
    float3 N=cross(dx,dy);
    float nn=dot(N,N),det=ux.x*uy.y-ux.y*uy.x;
    float mm=dot(mapN,mapN),pp=dot(P,P);
    if(!(rect.z>0 && rect.w>0 && pixel.w>1e-8 && nn>1e-14 && nn<1e20 &&
         abs(det)>1e-12 && mm>1e-6 && pp>1e-12 && pp<1e20 &&
         ssCarDirectional[5].w==1 && ssCarEnergy[0].w==1 && ssCarPower.w>0))return;
    N*=rsqrt(nn);
    if(dot(N,P)>0)N=-N;
    float3 T=(dx*uy.y-dy*ux.y)/det;
    float3 Braw=(dy*ux.x-dx*uy.x)/det;
    T-=N*dot(N,T);
    float tt=dot(T,T);
    if(!(tt>1e-12 && tt<1e20))return;
    T*=rsqrt(tt);
    float3 B=cross(N,T);
    if(dot(B,Braw)<0)B=-B;
    float3 M=T*mapN.x+B*mapN.y+N*mapN.z;
    float mn=dot(M,M);
    if(!(mn>1e-8 && mn<1e4))return;
    M*=rsqrt(mn);
    float3 L=ssCarDirectional[0].xyz;
    // Preserve existing night vertex specular (no fabricated moon direction).
    if(L.z<=0)return;
    float a=saturate(dot(N,L)),b=saturate(dot(M,L));
    float3 A=ssCarEnergy[0].rgb,D=ssCarEnergy[1].rgb;
    // Relative perturbation: retain the existing car tint for a flat normal.
    float3 ref=A+D*a;
    if(any(ref<=0.0001))return;
    tint=clamp(tint*clamp((A+D*b)/ref,0.5,2.0),0.08,1.6);
    // Replace, not add to, the old vertex specular term for the mapped draw.
    // The original combiner alpha is applied by the caller; no invented S map.
    float3 V=-P*rsqrt(pp);
    float highlight=b>0?pow(saturate(dot(reflect(-L,M),V)),ssCarPower.w):0.0;
    spec=max(ssCarEnergy[2].rgb,0.0)*highlight;
}
)HLSL";
    if(mode==9){
        auto modify=[&](std::string_view from,std::string_view to){
            const auto p=helper.find(from);
            if(p==std::string::npos || helper.find(from,p+from.size())!=std::string::npos)return false;
            helper.replace(p,from.size(),to);
            return true;
        };
        if(!modify("Texture2D ssCarNormal : register(t8);\n","") ||
           !modify("    float3 mapN=ssCarNormal.Sample(smp0,uv).rgb*2.0-1.0;\n","") ||
           !modify("    float2 ux=ddx(uv),uy=ddy(uv);\n","") ||
           !modify("float nn=dot(N,N),det=ux.x*uy.y-ux.y*uy.x;","float nn=dot(N,N);") ||
           !modify("float mm=dot(mapN,mapN),pp=dot(P,P);","float pp=dot(P,P);") ||
           !modify("abs(det)>1e-12 && mm>1e-6 && pp>1e-12","pp>1e-12"))return {};
        const auto begin=helper.find("    float3 T=(dx*uy.y-dy*ux.y)/det;");
        const auto end=helper.find("    float3 L=ssCarDirectional[0].xyz;");
        if(begin==std::string::npos || end==std::string::npos || end<=begin)return {};
        helper.replace(begin,end-begin,"    float3 M=N;\n");
        if(!modify("float a=saturate(dot(N,L)),b=saturate(dot(M,L));","float b=saturate(dot(M,L));") ||
           !modify("float3 ref=A+D*a;","float3 ref=A+D*0.35;"))return {};
    }
    if(!replace(entry,helper+entry))return {};
    constexpr std::string_view uv="(tc0.xy / tc0.w) + texsize[0].zw";
    if(mode==8){
        std::string sample="ssCarNormal.Sample(smp0,"+std::string(uv)+").rgb";
        if(s.find("float3 litWorld=max(r0.rgb,0);\n")!=std::string::npos){
            if(!replace("float3 litWorld=max(r0.rgb,0);\n","float3 litWorld="+sample+";\n"))return {};
        } else if(!replace("outc.rgb = max(r0.rgb,0);\n","outc.rgb = "+sample+";\n"))return {};
        return s;
    }
    const std::string old="float3 msc = clamp((float3)((max(r0.rgb, 0) * (1 - saturate(float4(0,0,0,0).rgb)) * sunset_world_light.rgb) + (max(v1.rgb, 0) * max(r0.aaa, 0) * sunset_car_specular_scale.rgb)), -1, 1);\n";
    const std::string mapped="float3 ssTreadTint,ssTreadSpec;\n"
        "ssCarMappedLight(i.pos,"+std::string(mode==9?std::string_view("float2(0,0)"):uv)+",max(v1.rgb,0)*sunset_car_specular_scale.rgb,ssTreadTint,ssTreadSpec);\n"
        "float3 msc = clamp((float3)((max(r0.rgb, 0) * (1 - saturate(float4(0,0,0,0).rgb)) * ssTreadTint) + (ssTreadSpec * max(r0.aaa, 0))), -1, 1);\n";
    if(!replace(old,mapped))return {};
    return s;
}
} // namespace sunset
