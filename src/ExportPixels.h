#pragma once
#include "../shared/ImageOutput.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include <immintrin.h>

namespace output {
// Borrowed for the duration of a synchronous call only. bytes ends at the
// last readable byte, not necessarily at the end of the final padded row.
struct Pixels {
    uint32_t *data;
    uint64_t bytes;
    int w,h,stride,opaque;
    bool valid()const{
        return data&&w>0&&h>0&&w<=65535&&h<=65535&&stride>=w*4&&!(stride&3)&&
            !(uintptr_t(data)&3)&&uint64_t(h-1)*stride+w*4<=bytes&&(opaque==0||opaque==1);
    }
    uint32_t *row(int y)const{return data+size_t(y)*(stride/4);}
};
static_assert(sizeof(Pixels)==32);
enum Status { Ok,Invalid,TooLarge,BufferLimit,CodecError,WriteError,Collision };
inline SYOutputSize sizeFor(const Pixels& src,int percent,int filter,bool stream){
    if(!src.valid()||filter<0||filter>3)throw Invalid;
    auto size=syOutputSize(src.w,src.h,percent,1);
    if(!size.width)throw TooLarge;
    if(!stream&&!syOutputSize(src.w,src.h,percent,0).width)throw BufferLimit;
    return size;
}

struct Taps {
    int first;
    float weights[6];
    static double sinc(double x){
        if(x==0)return 1;
        if(std::abs(x)>=3)return 0;
        double a=3.141592653589793*x;
        return std::sin(a)*std::sin(a/3)*3/(a*a);
    }
    Taps(int index,int src,int dst,int count){
        double p=(index+.5)*src/dst-.5;
        int left=int(std::floor(p));
        double t=p-left;
        first=left-(count/2-1);
        if(count==6){
            double a[6],sum=0;
            for(int j=0;j<6;j++)sum+=(a[j]=sinc(t+2-j));
            for(int j=0;j<6;j++)weights[j]=float(a[j]/sum);
        }else{
            weights[0]=float(-.5*t*(1-t)*(1-t));
            weights[1]=float(1+t*t*(1.5*t-2.5));
            weights[2]=float(t*(.5+t*(2-1.5*t)));
            weights[3]=float(-.5*t*t*(1-t));
        }
    }
};
// Four premultiplied channels per vector. Signed lobes are preserved through
// both passes. Saturate once, constraining RGB to alpha before packing.
inline __m128 unpack(uint32_t pixel){
    auto v=_mm_cvtsi32_si128(int(pixel)),zero=_mm_setzero_si128();
    return _mm_cvtepi32_ps(_mm_unpacklo_epi16(_mm_unpacklo_epi8(v,zero),zero));
}
inline uint32_t pack(__m128 value){
    value=_mm_max_ps(_mm_add_ps(value,_mm_set1_ps(.5f)),_mm_setzero_ps());
    auto capped=_mm_min_ps(value,_mm_shuffle_ps(value,value,255));
    auto words=_mm_packs_epi32(_mm_cvttps_epi32(capped),_mm_setzero_si128());
    return uint32_t(_mm_cvtsi128_si32(_mm_packus_epi16(words,words)));
}
class Rows {
    const Pixels src;
    const int w,h;
    int count=0,keys[6]={-1,-1,-1,-1,-1,-1};
    std::vector<Taps> taps;
    std::vector<int> nearest;
    std::vector<__m128> padded,cache;
    static int closest(int i,int s,int d){return int((int64_t(2*i+1)*s)/(2*d));}
    const __m128 *horizontal(int y){
        y=std::clamp(y,0,src.h-1);
        int slot=y%count;
        auto out=cache.data()+size_t(slot)*w;
        if(keys[slot]==y)return out;
        auto input=src.row(y);
        uint32_t mask=src.opaque?0xff000000u:0;
        for(int i=0;i<src.w;i++)padded[i+3]=unpack(input[i]|mask);
        for(int i=0;i<3;i++){padded[i]=padded[3];padded[src.w+3+i]=padded[src.w+2];}
        for(int x=0;x<w;x++){
            const auto& k=taps[x];
            auto p=padded.data()+(k.first+3);
            __m128 sum=_mm_setzero_ps();
            for(int j=0;j<count;j++)sum=_mm_add_ps(sum,_mm_mul_ps(p[j],_mm_set1_ps(k.weights[j])));
            out[x]=sum;
        }
        keys[slot]=y;
        return out;
    }
public:
    Rows(Pixels source,SYOutputSize size,int filter):src(source),w(size.width),h(size.height){
        if(w==src.w&&h==src.h)return;
        if(filter==3){
            nearest.resize(w);
            for(int x=0;x<w;x++)nearest[x]=closest(x,src.w,w);
        }else{
            count=(filter==1||(filter==0&&int64_t(w)*h<=12000000))?6:4;
            taps.reserve(w);
            for(int x=0;x<w;x++)taps.emplace_back(x,src.w,w,count);
            padded.resize(src.w+6);
            cache.resize(size_t(w)*count);
        }
    }
    void render(int y,uint32_t *dst){
        if(!count){
            auto input=src.row(closest(y,src.h,h));
            uint32_t mask=src.opaque?0xff000000u:0;
            if(nearest.empty())for(int x=0;x<w;x++)dst[x]=input[x]|mask;
            else for(int x=0;x<w;x++)dst[x]=input[nearest[x]]|mask;
            return;
        }
        Taps k(y,src.h,h,count);
        const __m128 *lines[6];__m128 weights[6];
        for(int j=0;j<count;j++){
            lines[j]=horizontal(k.first+j);
            weights[j]=_mm_set1_ps(k.weights[j]);
        }
        for(int x=0;x<w;x++){
            __m128 sum=_mm_setzero_ps();
            for(int j=0;j<count;j++)sum=_mm_add_ps(sum,_mm_mul_ps(lines[j][x],weights[j]));
            dst[x]=pack(sum);
        }
    }
};

// Bilinear preview only. Thumbnail pixels are opaque over white. PNG and
// clipboard data retain their original transparency.
inline void thumbnail(Pixels src,Pixels dst){
    if(!src.valid()||!dst.valid()||dst.w>960||dst.h>560)throw Invalid;
    auto blend=[](__m128 a,__m128 b,float t){return _mm_add_ps(a,_mm_mul_ps(_mm_sub_ps(b,a),_mm_set1_ps(t)));};
    for(int y=0;y<dst.h;y++){
        double fy=std::clamp((y+.5)*src.h/dst.h-.5,0.,double(src.h-1));
        auto a=src.row(int(fy)),b=src.row(std::min(int(fy)+1,src.h-1));
        for(int x=0;x<dst.w;x++){
            double fx=std::clamp((x+.5)*src.w/dst.w-.5,0.,double(src.w-1));
            int i=int(fx),j=std::min(i+1,src.w-1);
            auto line=[&](const uint32_t *p){return blend(unpack(p[i]),unpack(p[j]),float(fx-i));};
            auto value=blend(line(a),line(b),float(fy-int(fy)));
            if(!src.opaque)value=_mm_add_ps(value,_mm_sub_ps(_mm_set1_ps(255),_mm_shuffle_ps(value,value,255)));
            dst.row(y)[x]=pack(_mm_add_ps(value,_mm_set_ps(255,0,0,0)));
        }
    }
}
}
