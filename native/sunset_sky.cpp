#include "sunset_sky.h"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace sunset {
namespace {
thread_local const SkyParams* g_sky = nullptr;
float Safe(float v, float lo, float hi, float fallback) noexcept {
    return std::isfinite(v) ? std::clamp(v,lo,hi) : fallback;
}
float Dot(const std::array<float,4>& a,const std::array<float,4>& b) noexcept {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
bool One(std::string& s, const std::string& from, const std::string& to) {
    const auto pos=s.find(from);
    if(pos==std::string::npos || s.find(from,pos+from.size())!=std::string::npos) return false;
    s.replace(pos,from.size(),to);return true;
}
}
SkyScope::SkyScope(const SkyParams* p) noexcept : previous_(g_sky) {g_sky=p;}
SkyScope::~SkyScope(){g_sky=previous_;}
const SkyParams* CurrentSky() noexcept{return g_sky;}
namespace {
thread_local SkyTextureSet g_sky_textures{};
thread_local bool g_textures_ready=false;
thread_local SkyParams g_deferred_sky{};
thread_local uint32_t g_player_target=0;
}
void SetSkyTextures(const SkyTextureSet& textures) noexcept {
    g_sky_textures = {};
    g_textures_ready = false;
    // Layer layout: primary gradient, gradient cap, cloud A, cloud A cap,
    // cloud B, cloud B cap. A cap can legitimately be shared between layers.
    // Only the primary gradient may identify a scattering draw.
    if (!textures[0].data) return;
    for (size_t i = 1; i < textures.size(); ++i)
        if (textures[i].data == textures[0].data) return;
    g_sky_textures = textures;
    g_textures_ready = true;
}
bool SkyTexturesReady() noexcept { return g_textures_ready; }
int SkyTextureDataRole(uint32_t data) noexcept {
    if (!g_textures_ready || !data) return 0;
    if (data == g_sky_textures[0].data) return 1;
    // Cloud primary textures always disqualify a deferred gradient draw.
    if (data == g_sky_textures[2].data || data == g_sky_textures[4].data) return 2;
    // A gradient cap may also be used by clouds. It is neutral, never sufficient
    // to select the sky shader, and never vetoes an independently matched gradient.
    if (data == g_sky_textures[1].data) return 3;
    if (data == g_sky_textures[3].data || data == g_sky_textures[5].data) return 2;
    return 0;
}
int SkyTextureRole(const SkyTextureId& texture) noexcept {
    const int role = SkyTextureDataRole(texture.data);
    if (!role) return 0;
    for (const auto& known : g_sky_textures)
        if (texture == known) return role;
    return 0;
}
void ResetDeferredSky() noexcept {g_player_target=0;}
void CaptureDeferredSky(const SkyParams& params,uint32_t target_data) noexcept {
    g_player_target=params[0][3]==1.f?target_data:0;
    g_deferred_sky=params;
}
const SkyParams* DeferredSky(uint32_t target_data) noexcept {
    return g_textures_ready && g_player_target && target_data==g_player_target?&g_deferred_sky:nullptr;
}
bool BuildSky(const WeatherState& w,float azimuth,const std::array<float,16>& m,float fov,SkyParams& out) noexcept {
    out={}; SkyParams p{};
    if(!std::isfinite(w.time)||w.time<0||w.time>=1||!std::isfinite(fov)||fov<8||fov>140||!std::isfinite(azimuth))return false;
    // Camera key stores world-to-view row-vector matrix: right, down, forward are columns.
    for(size_t j=0;j<3;++j){
        for(size_t i=0;i<3;++i)p[4+j][i]=m[i*4+j];
        float l2=Dot(p[4+j],p[4+j]);
        if(!std::isfinite(l2)||l2<.8f||l2>1.2f)return false;
        float inv=1/std::sqrt(l2);for(size_t i=0;i<3;++i)p[4+j][i]*=inv;
    }
    if(std::abs(Dot(p[4],p[5]))>.05f||std::abs(Dot(p[4],p[6]))>.05f||std::abs(Dot(p[5],p[6]))>.05f)return false;
    constexpr float pi=std::numbers::pi_v<float>;
    p[4][3]=std::tan(fov*pi/360.f);
    // Provisional equatorial sun path (world up +Z). Azimuth is degrees, not a PC coordinate copy.
    float angle=2*pi*(float(w.time)-.25f), az=std::remainder(azimuth,360.f)*pi/180.f;
    p[2]={std::cos(angle)*std::cos(az),std::cos(angle)*std::sin(az),std::sin(angle),0};
    float daylight=std::clamp((p[2][2]+.12f)/.32f,0.f,1.f);
    p[2][3]=daylight*daylight*(3-2*daylight);
    for(size_t i=0;i<3;++i){
        p[0][i]=Safe(w.At(WeatherField::SkyBeta)[i],.001f,4.f,.6f);
        p[3][i]=Safe(w.At(WeatherField::FogColor)[i],0.f,1.f,.1f);
    }
    p[0][3]=1;
    p[1]={Safe(w.At(WeatherField::SkyMie)[0],0,8,1),Safe(w.At(WeatherField::SkyRayleigh)[0],0,12,1),
          Safe(w.At(WeatherField::SkyBrightness)[0],0,40,10),Safe(w.At(WeatherField::SkyPower)[0],.1f,8,2)};
    p[3][3]=Safe(w.rain,0,1,0);
    out=p;return true;
}
std::string SkyPixelHlsl(std::string s){
    if(!One(s,"    float4 vattr[16];\n","    float4 vattr[16];\n    float4 sunset_sky[7];\n    float4 sunset_rect;\n"))return {};
    const std::string function=R"HLSL(
// Analytic, bounded single-scattering approximation. The YAML coefficients are artistic
// controls, not measured SI optical depths. No textures, loops or extra render targets.
float3 sunset_atmosphere(float2 pixel) {
    float2 ndc=(pixel-sunset_rect.xy)/max(sunset_rect.zw,float2(1,1))*2-1;
    float aspect=sunset_rect.z/max(sunset_rect.w,1.0);
    float3 ray=normalize(sunset_sky[6].xyz + sunset_sky[4].xyz*ndc.x*sunset_sky[4].w
                         + sunset_sky[5].xyz*ndc.y*sunset_sky[4].w/max(aspect,0.1));
    float h=saturate(ray.z);
    float mu=clamp(dot(ray,sunset_sky[2].xyz),-1.0,1.0);
    float3 beta=max(sunset_sky[0].xyz,0.001);
    float mie=sunset_sky[1].x;
    float rayleigh=sunset_sky[1].y;
    float brightness=sunset_sky[1].z/15.0;
    float power=sunset_sky[1].w;
    float daylight=sunset_sky[2].w;
    float rain=sunset_sky[3].w;
    float3 horizon=saturate(sunset_sky[3].xyz);
    float air=1.0/(0.22+0.78*h);
    float rayPhase=0.75*(1+mu*mu);
    const float g=0.72;
    float miePhase=(1-g*g)/pow(max(1+g*g-2*g*mu,0.05),1.5);
    float3 spectral=float3(0.45,0.75,1.0)/beta;
    spectral/=max(max(spectral.r,spectral.g),spectral.b);
    float3 extinction=exp(-beta*air*0.23);
    float3 scattering=spectral*rayPhase*rayleigh*0.22*(1-extinction);
    scattering+=float3(1.0,0.78,0.55)*miePhase*mie*0.035;
    float3 day=1-exp(-max(scattering*brightness,0));
    float3 night=horizon*lerp(0.30,0.65,saturate(brightness));
    float3 zenith=lerp(night,day,daylight);
    float blend=pow(h,clamp(power*0.5,0.25,4.0));
    float3 color=lerp(horizon,zenith,blend);
    float gray=dot(color,float3(0.299,0.587,0.114));
    color=lerp(color,float3(gray,gray,gray),rain*0.30);
    return saturate(color);
}
)HLSL";
    if(!One(s,"float4 main(VOut i, bool front",function+"float4 main(VOut i, bool front"))return {};
    if(!One(s,"return outc;\n}","outc.rgb = sunset_atmosphere(i.pos.xy);\nreturn outc;\n}"))return {};
    return s;
}
}
