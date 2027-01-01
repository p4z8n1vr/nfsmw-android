#include "sunset_sky.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <numbers>
#include <limits>
namespace sunset {
namespace {
thread_local const SkyParams* g_sky = nullptr;
std::atomic<bool> g_celestial_ready{false};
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
void SetCelestialPipelineReady(bool ready) noexcept {
    g_celestial_ready.store(ready, std::memory_order_release);
}
bool CelestialPipelineReady() noexcept {
    return g_celestial_ready.load(std::memory_order_acquire);
}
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
int ClassifySkyDraw(const std::array<int,4>& roles) noexcept {
    if (roles[0]<=0 && roles[1]<=0) return 0;
    bool gradient=false, cloud=false, cap=false;
    for (int role:roles) {
        if (role<0 || role>3) return 0;
        gradient |= role==1;
        cloud |= role==2;
        cap |= role==3;
    }
    if (gradient && cloud) return 0;
    return gradient?1:cloud?2:cap?3:0;
}
BodyProjection ProjectSkyBody(const SkyParams& p, bool moon) noexcept {
    BodyProjection out{};
    if (!(p[4][3]>0 && p[5][3]>0)) return out;
    const float sign=moon?-1.f:1.f;
    const float z=sign*Dot(p[2],p[6]);
    if (!std::isfinite(z) || z<=1e-5f) return out;
    out.x=sign*Dot(p[2],p[4])/(z*p[4][3]);
    out.y=sign*Dot(p[2],p[5])/(z*p[5][3]);
    if (!std::isfinite(out.x) || !std::isfinite(out.y)) return {};
    out.status=std::abs(out.x)<=1.f && std::abs(out.y)<=1.f?2:1;
    return out;
}
void ResetDeferredSky() noexcept {g_player_target=0;}
void CaptureDeferredSky(const SkyParams& params,uint32_t target_data) noexcept {
    g_player_target=params[0][3]==1.f?target_data:0;
    g_deferred_sky=params;
}
const SkyParams* DeferredSky(uint32_t target_data) noexcept {
    return g_textures_ready && g_player_target && target_data==g_player_target?&g_deferred_sky:nullptr;
}
bool BuildSunDirection(double time,float azimuth,WeatherVector& out) noexcept {
    out={};
    if(!std::isfinite(time)||time<0||time>=1||!std::isfinite(azimuth))return false;
    constexpr float pi=std::numbers::pi_v<float>;
    // Same provisional equatorial path used by the celestial renderer.
    const float angle=2*pi*(float(time)-.25f);
    const float az=std::remainder(azimuth,360.f)*pi/180.f;
    out={std::cos(angle)*std::cos(az),std::cos(angle)*std::sin(az),std::sin(angle),0};
    const float daylight=std::clamp((out[2]+.12f)/.32f,0.f,1.f);
    out[3]=daylight*daylight*(3-2*daylight);
    return true;
}
bool BuildSky(const WeatherState& w,float azimuth,const std::array<float,16>& view,
              float projection_x,float projection_y,SkyParams& out,bool disable_glare) noexcept {
    out={}; SkyParams p{};
    // A missing camera produces an identity projection. The player projection
    // has negative Y because its view-space down axis maps to decreasing clip Y.
    if (!(projection_x>0.01f && projection_x<100.f && projection_y<-0.01f && projection_y>-100.f)) return false;
    // eView holds the transposed view used for world draws. Ignore translation.
    for(size_t j=0;j<3;++j){
        for(size_t i=0;i<3;++i)p[4+j][i]=view[j*4+i];
        float l2=Dot(p[4+j],p[4+j]);
        if(!std::isfinite(l2)||l2<.8f||l2>1.2f)return false;
        float inv=1/std::sqrt(l2);for(size_t i=0;i<3;++i)p[4+j][i]*=inv;
    }
    if(std::abs(Dot(p[4],p[5]))>.05f||std::abs(Dot(p[4],p[6]))>.05f||std::abs(Dot(p[5],p[6]))>.05f)return false;
    p[4][3]=1.f/projection_x;
    p[5][3]=-1.f/projection_y;
    if(!BuildSunDirection(w.time,azimuth,p[2]))return false;
    for(size_t i=0;i<3;++i){
        p[0][i]=Safe(w.At(WeatherField::SkyBeta)[i],.001f,4.f,.6f);
        p[3][i]=Safe(w.At(WeatherField::FogColor)[i],0.f,1.f,.1f);
    }
    p[0][3]=1;
    p[1]={Safe(w.At(WeatherField::SkyMie)[0],0,8,1),Safe(w.At(WeatherField::SkyRayleigh)[0],0,12,1),
          Safe(w.At(WeatherField::SkyBrightness)[0],0,40,10),Safe(w.At(WeatherField::SkyPower)[0],.1f,8,2)};
    p[3][3]=Safe(w.rain,0,1,0);
    // Provisional analytic discs. The moon follows the opposite solar direction;
    // MoonSize is treated as an angular radius (not verified against the PC shader).
    const float flare=Safe(w.At(WeatherField::SunFlare)[0],0.f,1.f,0.f);
    const float altitude=p[2][2];
    const float warm=std::clamp(altitude*4.f,0.f,1.f);
    p[7]={1.f,std::lerp(.48f,.98f,warm),std::lerp(.19f,.90f,warm),disable_glare?0.f:flare};
    const auto& moon=w.At(WeatherField::MoonColor);
    for(size_t i=0;i<4;++i)p[8][i]=Safe(moon[i],0.f,1.f,0.f);
    const auto horizon_fade=[](float z) noexcept {
        const float x=std::clamp(z/.06f,0.f,1.f);
        return x*x*(3.f-2.f*x);
    };
    const float moon_radius=Safe(w.At(WeatherField::MoonSize)[0],0.f,.12f,0.f);
    p[9]={.016f,moon_radius,flare*horizon_fade(altitude),
          moon_radius>1e-5f?horizon_fade(-altitude):0.f};
    const auto& cloud=w.At(WeatherField::CloudColor);
    const auto& fog_sun=w.At(WeatherField::FogSunColor);
    for (size_t i=0;i<4;++i) p[10][i]=Safe(cloud[i],0.f,1.f,0.f);
    for (size_t i=0;i<3;++i) p[11][i]=Safe(fog_sun[i],0.f,1.f,p[3][i]);
    // Bounded animation uses active game seconds, not frame number or wall clock.
    // The shader uses a periodic drift so wraparound is continuous.
    p[11][3]=std::isfinite(w.active_seconds)?float(std::fmod(std::max(0.0,w.active_seconds),3600.0)):0.f;
    out=p;return true;
}
std::string SkyPixelHlsl(std::string s){
    if(!One(s,"    float4 vattr[16];\n","    float4 vattr[16];\n    float4 sunset_sky[12];\n    float4 sunset_rect;\n"))return {};
    const std::string function=R"HLSL(
// Analytic, bounded single-scattering approximation. The YAML coefficients are artistic
// controls, not measured SI optical depths. No textures, loops or extra render targets.
// World-direction cloud layer, not a screen-space ring or a legacy cap texture.
// Cheap value noise; no extra texture, sampler, loop, or render pass.
float sunset_hash(float2 p) {
    float3 q=frac(float3(p.x,p.y,p.x)*0.1031);
    q+=dot(q,q.yzx+33.33);
    return frac((q.x+q.y)*q.z);
}
float sunset_noise(float2 p) {
    float2 cell=floor(p), f=frac(p);
    f=f*f*(3.0-2.0*f);
    return lerp(lerp(sunset_hash(cell),sunset_hash(cell+float2(1,0)),f.x),
                lerp(sunset_hash(cell+float2(0,1)),sunset_hash(cell+float2(1,1)),f.x),f.y);
}
// Band-limited, rotated six-octave fBm. Higher octaves form small cloud
// structures; suppress only frequencies smaller than the rendered pixel.
float sunset_cloud_fbm(float2 p, float footprint) {
    float sum=0.0, weightSum=0.0, amplitude=0.50, frequency=1.0;
    [unroll] for (int octave=0; octave<6; ++octave) {
        float weight=amplitude*(1.0-smoothstep(0.35,0.9,footprint*frequency));
        sum+=sunset_noise(p)*weight;
        weightSum+=weight;
        p=float2(0.8*p.x-0.6*p.y,0.6*p.x+0.8*p.y)*2.03+float2(17.3,41.7);
        amplitude*=0.56;
        frequency*=2.03;
    }
    return weightSum>0.0001 ? sum/weightSum : 0.5;
}
float3 sunset_atmosphere(float2 pixel) {
    float2 ndc=(pixel-sunset_rect.xy)/max(sunset_rect.zw,float2(1,1))*2-1;
    float3 ray=normalize(sunset_sky[6].xyz + sunset_sky[4].xyz*ndc.x*sunset_sky[4].w
                         + sunset_sky[5].xyz*ndc.y*sunset_sky[5].w);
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
    // FogSunColor supplies the warm/cool sun-facing horizon, independently of the
    // camera. A broad directional transition avoids the fixed circular sky cap.
    float sunward=pow(saturate(mu),3.0)*daylight;
    horizon=lerp(horizon,sunset_sky[11].xyz,sunward);
    float air=1.0/(0.22+0.78*h);
    float rayPhase=0.75*(1+mu*mu);
    const float g=0.72;
    float miePhase=(1-g*g)/pow(max(1+g*g-2*g*mu,0.05),1.5);
    float3 spectral=float3(0.45,0.75,1.0)/beta;
    spectral/=max(max(spectral.r,spectral.g),spectral.b);
    float3 extinction=exp(-beta*air*0.23);
    float3 scattering=spectral*rayPhase*rayleigh*0.22*(1-extinction);
    scattering+=float3(1.0,0.78,0.55)*miePhase*mie*0.035;
    // The original approximation made the zenith nearly black even in daylight.
    // Add an artistic blue base controlled by the same spectral coefficients and
    // daylight; preserve the YAML horizon and directional scattering.
    float3 day=1-exp(-max(scattering*brightness,0));
    float dayStrength=saturate(0.35+0.65*brightness);
    day=max(day,spectral*float3(0.20,0.40,0.68)*dayStrength);
    float3 night=max(horizon*0.42,float3(0.008,0.014,0.028)*saturate(brightness));
    float3 zenith=lerp(night,day,daylight);
    float blend=1-exp(-h*clamp(power*1.2,0.5,5.0));
    float3 color=lerp(horizon,zenith,saturate(blend));
    float gray=dot(color,float3(0.299,0.587,0.114));
    color=lerp(color,float3(gray,gray,gray),rain*0.30);
    // Angular-distance masks use derivatives for a stable edge at different resolutions.
    // Draw in the existing sky dome; original alpha/depth and cloud passes are unchanged.
    float sunDistance=length(ray-sunset_sky[2].xyz);
    float moonDistance=length(ray+sunset_sky[2].xyz);
    float sunRadius=2.0*sin(sunset_sky[9].x*0.5);
    float moonRadius=2.0*sin(sunset_sky[9].y*0.5);
    float sunAA=max(fwidth(sunDistance)*0.75,0.00015);
    float moonAA=max(fwidth(moonDistance)*0.75,0.00015);
    float sunMask=(1-smoothstep(max(sunRadius-sunAA,0.0),sunRadius+sunAA,sunDistance))*sunset_sky[9].z;
    float moonMask=(1-smoothstep(max(moonRadius-moonAA,0.0),moonRadius+moonAA,moonDistance))*sunset_sky[9].w*sunset_sky[8].w;
    float halo=exp(-sunDistance*sunDistance/0.0036)*sunset_sky[7].w*sunset_sky[9].z;
    color=lerp(color,sunset_sky[7].rgb,saturate(halo*0.45));
    color=lerp(color,sunset_sky[7].rgb,saturate(sunMask));
    color=lerp(color,sunset_sky[8].rgb,saturate(moonMask));
    // Cloud plane direction is independent of camera rotation; fade smoothly at
    // the horizon rather than switching to a different texture cap.
    float angle=sunset_sky[11].w*0.00174532925;
    float2 drift=float2(sin(angle),cos(angle))*0.75;
    float2 uv=ray.xy/max(ray.z+0.40,0.35)*5.0+drift;
    float footprint=max(length(ddx(uv)),length(ddy(uv)));
    // Two inexpensive low-frequency offsets break the rounded noise cells.
    float2 warp=float2(sunset_noise(uv*0.63+float2(12.8,7.1)),
                       sunset_noise(uv*0.63+float2(51.2,19.4)))-0.5;
    uv+=warp*0.75;
    float density=sunset_cloud_fbm(uv,footprint*1.5);
    // Narrower, antialiased density threshold gives clouds defined edges rather
    // than a broad translucent haze. Weather changes coverage and optical depth.
    float threshold=lerp(0.49,0.34,rain);
    float edge=max(0.018,min(0.09,fwidth(density)*0.85));
    float cover=smoothstep(threshold-edge,threshold+edge,density);
    float body=saturate((density-threshold)*5.0+0.25);
    float opacity=cover*smoothstep(0.0,0.10,h)*
                  saturate(sunset_sky[10].w*lerp(1.05,1.65,body)+rain*0.25);
    // Approximate lit rims and darker interiors using a displaced coarse sample.
    // Not volumetric ray marching: keep the existing mobile sky pass inexpensive.
    float2 lightDir=sunset_sky[2].xy;
    lightDir/=max(length(lightDir),0.15);
    float side=sunset_noise(uv+lightDir*0.19)-sunset_noise(uv);
    float shade=saturate(0.78-body*0.24+side*0.85*daylight);
    float3 cloud=sunset_sky[10].rgb*lerp(0.44,1.15,shade);
    cloud+=sunset_sky[11].xyz*max(side,0.0)*daylight*0.16;
    cloud=lerp(cloud,cloud*0.65+color*0.35,rain);
    // Preserve celestial occlusion and world-space animation.
    color=lerp(color,saturate(cloud),saturate(opacity));
    return saturate(color);
}
)HLSL";
    if(!One(s,"float4 main(VOut i, bool front",function+"float4 main(VOut i, bool front"))return {};
    if(!One(s,"alphatest(outc.a);\n",""))return {};
    // The SDK also emits per-stage alpha-kill independently from alphatest.
    // Remove only those exact generated statements in this dedicated sky variant.
    for(int i=0;i<4;++i) {
        const std::string kill="if (t"+std::to_string(i)+".a == 0) discard;\n";
        const auto pos=s.find(kill);
        if(pos!=std::string::npos) {
            if(s.find(kill,pos+kill.size())!=std::string::npos) return {};
            s.erase(pos,kill.size());
        }
    }
    if(!One(s,"return outc;\n}","outc.rgb = sunset_atmosphere(i.pos.xy);\nreturn outc;\n}"))return {};
    return s;
}

std::vector<uint8_t> DownsampleSkyBgra(const std::vector<uint8_t>& src, uint32_t w, uint32_t h) {
    if (!w || !h || w>4096 || h>4096 || (w>1 && w%2) || (h>1 && h%2) ||
        src.size()!=size_t(w)*h*4 || (w==1 && h==1)) return {};
    const uint32_t dw=std::max(w/2,1u), dh=std::max(h/2,1u);
    std::vector<uint8_t> dst(size_t(dw)*dh*4);
    for(uint32_t y=0;y<dh;++y) for(uint32_t x=0;x<dw;++x) {
        const uint32_t x0=x*2,y0=y*2,x1=std::min(x0+1,w-1),y1=std::min(y0+1,h-1);
        for(size_t k=0;k<4;++k) {
            unsigned sum=unsigned(src[(size_t(y0)*w+x0)*4+k])+src[(size_t(y0)*w+x1)*4+k]+
                         src[(size_t(y1)*w+x0)*4+k]+src[(size_t(y1)*w+x1)*4+k];
            dst[(size_t(y)*dw+x)*4+k]=uint8_t((sum+2)/4);
        }
    }
    return dst;
}
std::string SkyPanoramaPixelHlsl(std::string source,size_t base_float4s,bool rain_texture) {
    // Reuse the tested camera, scattering and celestial math, not the guest
    // combiner body. Standalone fragment shader only consumes SV_Position.
    if (!base_float4s || base_float4s>160) return {};
    source=SkyPixelHlsl(std::move(source));
    const auto begin=source.find("float3 sunset_atmosphere(float2 pixel) {");
    const auto end=source.find("float4 main(VOut i, bool front");
    if(begin==std::string::npos || end==std::string::npos || end<=begin) return {};
    std::string body=source.substr(begin,end-begin);
    const auto cloud=body.find("    // Cloud plane direction is independent of camera rotation;");
    const auto ret=body.find("    return saturate(color);",cloud);
    if(cloud==std::string::npos || ret==std::string::npos) return {};
    body.erase(cloud,ret-cloud);
    const std::string panorama=R"HLSL(
    // Original SunSet equirectangular sky images are opaque RGB, not cloud masks.
    // Sample their upper hemisphere; wrap longitude, clamp latitude. One full
    // turn in 3600 active seconds matches the bounded CPU clock without a jump.
    const float pi=3.141592653589793;
    float longitude=atan2(ray.y,ray.x)/(2*pi)+0.5-sunset_sky[11].w/3600.0;
    float latitude=acos(clamp(ray.z,-1.0,1.0))/pi;
    float2 uv=float2(longitude,latitude);
    // atan2 has a seam: correct longitude derivatives before SampleGrad.
    float2 dx=ddx(uv),dy=ddy(uv);
    dx.x-=round(dx.x);dy.x-=round(dy.x);
    float3 clearSky=ssClear.SampleGrad(ssSampler,uv,dx,dy).rgb;
    float3 rainSky=RAIN_SAMPLE;
    float3 photo=lerp(clearSky,rainSky,rain);
    float lum=dot(photo,float3(0.299,0.587,0.114));
    // Preserve the photographic cloud texture, but adapt the baked daylight
    // to SunSet weather. Night intensity is based on configured cloud RGB.
    float3 tint=saturate(sunset_sky[10].rgb);
    float3 dayPhoto=photo*lerp(float3(0.75,0.75,0.75),tint*1.25,0.55);
    // The opaque daylight photograph is not a physical cloud mask. At night,
    // remap its luminance to retain detail instead of multiplying two dark
    // values. The blue floor and contrast are an Android artistic calibration.
    // The clear panorama's upper hemisphere has median luminance 0.446;
    // the rain panorama's is 0.500. Expand the useful central tonal range.
    float detail=smoothstep(lerp(0.30,0.33,rain),lerp(0.60,0.61,rain),lum);
    float3 nightFloor=max(tint*0.55,float3(0.026,0.039,0.065));
    float3 nightCloud=max(tint*2.0,float3(0.16,0.21,0.30));
    float3 nightPhoto=lerp(nightFloor,nightCloud,detail);
    // Broad, subtle lunar illumination of the cloud relief; no extra disc.
    float moonFacing=pow(saturate(-mu),4.0)*saturate(sunset_sky[9].w*sunset_sky[8].w);
    nightPhoto+=float3(0.018,0.022,0.028)*detail*moonFacing*lerp(1.0,0.35,rain);
    // Preserve the existing daytime response. Blend smoothly through twilight.
    float3 litPhoto=lerp(nightPhoto,dayPhoto,daylight);
    float horizonFade=lerp(smoothstep(0.0,0.020,h),smoothstep(0.0,0.12,h),daylight);
    float weight=horizonFade*lerp(0.80,0.94,rain);
    // A dark but nonzero horizon avoids losing all visible detail at low elevation.
    float3 nightHorizon=max(color,float3(0.025,0.035,0.055));
    color=lerp(nightHorizon,color,daylight);
    color=lerp(color,litPhoto,weight);
    // The opaque panorama has no true cloud coverage. A conservative chroma
    // estimate attenuates discs in clouds; it is not physical optical depth.
    float cloudEstimate=saturate(1.0-3.0*(max(photo.r,max(photo.g,photo.b))-min(photo.r,min(photo.g,photo.b))));
    float transmission=lerp(1.0,0.48,cloudEstimate*saturate(sunset_sky[10].w));
    transmission*=lerp(1.0,0.25,rain);
)HLSL";
    std::string insert=panorama;
    if(!One(insert,"RAIN_SAMPLE",rain_texture?"ssRain.SampleGrad(ssSampler,uv,dx,dy).rgb":"clearSky"))return {};
    if(!One(body,"    // Angular-distance masks use derivatives",insert+"    // Angular-distance masks use derivatives"))return {};
    if(!One(body,"saturate(sunMask)","saturate(sunMask*transmission)"))return {};
    if(!One(body,"saturate(moonMask)","saturate(moonMask*transmission)"))return {};
    if(!One(body,"saturate(halo*0.45)","saturate(halo*0.45*transmission)"))return {};
    return "cbuffer DC : register(b1) {\n    float4 unusedBase["+std::to_string(base_float4s)+
        "];\n    float4 sunset_sky[12];\n    float4 sunset_rect;\n};\n"
        "Texture2D ssClear : register(t0);\nTexture2D ssRain : register(t1);\nSamplerState ssSampler : register(s0);\n"+
        body+"\nfloat4 main(float4 pos : SV_Position) : SV_Target { return float4(sunset_atmosphere(pos.xy),1.0); }\n";
}
}
