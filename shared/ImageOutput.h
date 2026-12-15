#pragma once
#include <stdint.h>

// Pixel dimensions are integral in both editors. Round halves up using
// integers so the preview, file and clipboard agree even at odd sizes.
typedef struct { int32_t width,height; } SYOutputSize;
static inline SYOutputSize syOutputSize(int32_t width,int32_t height,int32_t percent,int streaming){
    SYOutputSize result={0,0};
    if(width<1||height<1||percent<100||percent>800)return result;
    int64_t w=((int64_t)width*percent+50)/100,h=((int64_t)height*percent+50)/100;
    if(w>65535||h>65535||w*h>536870912)return result;
    if(!streaming&&percent>100&&w*h>33554432)return result;
    result.width=(int32_t)w;result.height=(int32_t)h;
    return result;
}
static inline int syUseJpeg(int format,int64_t pngBytes,int thresholdKB){
    return format==1||(format==2&&pngBytes>(int64_t)thresholdKB*1000);
}
