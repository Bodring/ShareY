#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdint.h>
#include "../shared/ScreenFrame.h"

namespace hdr {
// DXGI provides either linear scRGB (1.0 = 80 nits) or HDR10 (PQ, Rec.2020).
// Preserve the existing SDR desktop color if all three channels agree within
// four codes. This avoids shifting ordinary UI colors on HDR displays.
inline float halfValue(uint16_t h){
    const unsigned e=(h>>10)&31, m=h&1023;
    if(e==31)return 0.f;
    if(!e)return (h&0x8000?-1.f:1.f)*float(m)/16777216.f;
    uint32_t bits=((h&0x8000u)<<16)|((e+112)<<23)|(m<<13);
    float value;
    std::memcpy(&value,&bits,sizeof(value));
    return value;
}

struct Mapper {
    float white,peak;
    float pq[1024];
    uint8_t srgb[16385];
    Mapper(float scale,float nits,bool tenBit){
        white=std::isfinite(scale)&&scale>=1.f&&scale<=125.f?scale:1.f;
        if(!std::isfinite(nits)||nits<=80)nits=1000;
        peak=std::clamp(nits/(80.f*white),1.25f,125.f);
        if(tenBit)for(unsigned i=0;i<1024;i++){
            double f=std::pow(i/1023.,32./2523.);
            double linear=std::pow(std::max(f-3424./4096.,0.)/(2413./128.-2392./128.*f),16384./2610.);
            pq[i]=float(linear*125./white);
        }
        // Invert the sRGB rounding thresholds once instead of pow per pixel.
        unsigned start=0;
        for(unsigned i=0;i<255;i++){
            double x=(i+.5)/255.;
            double v=x<=.04045?x/12.92:std::pow((x+.055)/1.055,2.4);
            unsigned end=unsigned(std::ceil(v*16384));
            while(start<end)srgb[start++]=uint8_t(i);
        }
        while(start<=16384)srgb[start++]=255;
    }
    uint8_t code(float c)const{
        if(!(c>0))return 0;
        if(c>=1)return 255;
        return srgb[unsigned(c*16384+.5f)];
    }
    float shoulder(float y)const{
        if(y<=.75f)return y;
        float t=std::min(1.f,(y-.75f)/(peak-.75f)),k=4*(peak-.75f);
        return .75f+.25f*k*t/(1+(k-1)*t);
    }
    static uint32_t pack(int red,int green,int blue,uint32_t base,bool reference){
        if(reference&&std::abs(red-int((base>>16)&255))<=4&&std::abs(green-int((base>>8)&255))<=4&&
           std::abs(blue-int(base&255))<=4)return base|0xff000000u;
        return 0xff000000u|(red<<16)|(green<<8)|blue;
    }
    uint32_t map(float r,float g,float b,uint32_t base)const{
        bool reference=r>=0&&g>=0&&b>=0&&r<=1&&g<=1&&b<=1;
        if(!reference){
            r=std::max(0.f,r);g=std::max(0.f,g);b=std::max(0.f,b);
            if(std::max({r,g,b})>1){
                float y=.2126f*r+.7152f*g+.0722f*b;
                float mapped=shoulder(y),gain=mapped/y;
                r*=gain;g*=gain;b*=gain;
                // Reduce chroma around the new luminance to fit sRGB.
                float top=std::max({r,g,b});
                if(top>1){
                    float saturation=(1-mapped)/(top-mapped);
                    r=mapped+(r-mapped)*saturation;
                    g=mapped+(g-mapped)*saturation;
                    b=mapped+(b-mapped)*saturation;
                }
            }
        }
        return pack(code(r),code(g),code(b),base,reference);
    }
    uint32_t fp16(const uint8_t *src,uint32_t base)const{
        uint16_t v[3];std::memcpy(v,src,sizeof(v));
        if((v[0]&0x7c00)==0x7c00||(v[1]&0x7c00)==0x7c00||(v[2]&0x7c00)==0x7c00)
            return base|0xff000000u;
        return map(halfValue(v[0])/white,halfValue(v[1])/white,halfValue(v[2])/white,base);
    }
    uint32_t hdr10(const uint8_t *src,uint32_t base)const{
        uint32_t v;std::memcpy(&v,src,sizeof(v));
        float r=pq[v&1023],g=pq[(v>>10)&1023],b=pq[(v>>20)&1023];
        return map(1.660491f*r-.587641f*g-.072850f*b,
                   -.124550f*r+1.132900f*g-.008349f*b,
                   -.018151f*r-.100579f*g+1.118730f*b,base);
    }
};

// The GPU crop is in the unrotated texture. Destination coordinates are
// desktop pixels relative to the requested area, including portrait displays.
struct Region { int x,y,w,h; };
inline bool fits(Region a,int w,int h){
    return a.w>0&&a.h>0&&a.x>=0&&a.y>=0&&a.w<=w&&a.h<=h&&a.x<=w-a.w&&a.y<=h-a.h;
}
inline Region textureCrop(Region a,int w,int h,int turn){
    if(!fits(a,w,h))return {};
    switch(turn){
        case 0:return a;
        case 1:return {a.y,w-a.x-a.w,a.h,a.w};
        case 2:return {w-a.x-a.w,h-a.y-a.h,a.w,a.h};
        case 3:return {h-a.y-a.h,a.x,a.h,a.w};
        default:return {};
    }
}
struct Source {
    const uint8_t *data;
    uint64_t bytes;
    unsigned pitch;
    int width,height,bpp,turn;
};
inline bool convert(Source src,uint32_t *dst,int width,int height,Region target,float white,float peak){
    if(!src.data||!dst||!syScreenFrameBytes(width,height)||!fits(target,width,height)||
       !syScreenSurfaceBytes(src.width,src.height,src.bpp)||src.turn<0||src.turn>3)return false;
    unsigned row=unsigned(src.width*src.bpp);
    if(src.pitch<row||uint64_t(src.height-1)*src.pitch+row>src.bytes||
       target.w!=(src.turn%2?src.height:src.width)||target.h!=(src.turn%2?src.width:src.height))return false;
    Mapper colors(white,peak,src.bpp==4);
    if(src.turn==0&&src.bpp==4){
        for(int y=0;y<target.h;y++){
            auto p=src.data+size_t(y)*src.pitch;
            auto line=dst+size_t(y+target.y)*width+target.x;
            for(int x=0;x<target.w;x++)line[x]=colors.hdr10(p+4*x,line[x]);
        }
        return true;
    }
    if(src.bpp==8&&src.turn==0&&target.w*target.h>=65536){
        // Nonnegative binary16 values below 128 are ordered by their bits.
        // Map the SDR range with exactly the same rounding as Mapper::map.
        // Negative, HDR and nonfinite channels use the full pixel path.
        uint8_t codes[0x5800];
        unsigned end=0;
        for(;end<sizeof(codes);end++){
            float value=halfValue(uint16_t(end))/colors.white;
            if(value>1)break;
            codes[end]=colors.code(value);
        }
        for(int y=0;y<target.h;y++){
            auto p=src.data+size_t(y)*src.pitch;
            auto line=dst+size_t(y+target.y)*width+target.x;
            for(int x=0;x<target.w;x++,p+=8){
                uint16_t v[3];std::memcpy(v,p,sizeof(v));
                if(v[0]<end&&v[1]<end&&v[2]<end)
                    line[x]=Mapper::pack(codes[v[0]],codes[v[1]],codes[v[2]],line[x],true);
                else line[x]=colors.fp16(p,line[x]);
            }
        }
        return true;
    }
    for(int y=0;y<target.h;y++){
        auto line=dst+size_t(y+target.y)*width+target.x;
        for(int x=0;x<target.w;x++){
            int u=x,v=y;
            switch(src.turn){
                case 1:u=y;v=src.height-1-x;break;
                case 2:u=src.width-1-x;v=src.height-1-y;break;
                case 3:u=src.width-1-y;v=x;break;
            }
            const auto p=src.data+size_t(v)*src.pitch+size_t(u)*src.bpp;
            line[x]=src.bpp==8?colors.fp16(p,line[x]):colors.hdr10(p,line[x]);
        }
    }
    return true;
}
}
