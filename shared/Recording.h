#pragma once
#include <stddef.h>
#include "GifPalette.h"
// Keep recording options out of the capture preset and portable appearance fields.
// Values in the INI are actual frame rates, CRF levels, palette sizes and seconds.
enum { VID_DELAY, VID_POINTER, VID_FRAME, VID_SHADE, VID_MP4_FPS, VID_MP4_CRF,
       VID_GIF_FPS, VID_GIF_COLORS, VID_MP4_WIDTH, VID_GIF_WIDTH, VID_MP4_PRESET, VID_GIF_PRESET,
       VID_HEVC, VID_BITRATE, VID_MIC, VID_SOUND, VID_COUNT };
enum { VID_SMALL, VID_BALANCED, VID_HIGH, VID_CUSTOM };
typedef struct { int value[VID_COUNT],custom[2][3]; } VideoPrefs;
static const struct {
    const wchar_t * key;
    int def,count,values[8];
} videoMeta[VID_COUNT]={
    {L"RecordDelay",0,6,{0,1,2,3,5,10}},
    {L"RecordPointer",0,3,{0,1,2}},
    {L"RecordBorder",1,2,{0,1}},
    {L"RecordDim",1,2,{0,1}},
    {L"MP4Fps",30,6,{15,24,25,30,50,60}},
    {L"MP4Crf",20,7,{16,18,20,23,25,27,30}},
    {L"GIFFps",12,8,{5,8,10,12,15,20,25,30}},
    {L"GIFColors",256,3,{64,128,256}},
    {L"MP4Width",0,8,{0,640,854,960,1280,1600,1920,2560}},
    {L"GIFWidth",0,8,{0,320,480,640,800,960,1280,1920}},
    {L"MP4Preset",VID_BALANCED,4,{VID_SMALL,VID_BALANCED,VID_HIGH,VID_CUSTOM}},
    {L"GIFPreset",VID_BALANCED,4,{VID_SMALL,VID_BALANCED,VID_HIGH,VID_CUSTOM}},
    {L"UseHEVC",0,2,{0,1}},
    {L"Bitrate",0,6,{0,2,5,10,20,40}},
    {L"RecordMicrophone",0,2,{0,1}},
    {L"RecordSound",0,2,{0,1}}
};
static const int videoFields[2][3]={
    {VID_MP4_FPS,VID_MP4_WIDTH,VID_MP4_CRF},{VID_GIF_FPS,VID_GIF_WIDTH,VID_GIF_COLORS}
};
static const int videoPresets[2][3][3]={
    {{15,960,27},{30,1600,23},{60,0,16}},
    {{8,480,64},{12,800,128},{20,1280,256}}
};
static inline int videoAllowed(int key,int n){
    for(int i=0;i<videoMeta[key].count;i++)
        if(n==videoMeta[key].values[i])return 1;
    return 0;
}
static inline int videoValue(const VideoPrefs *p,int key){
    return videoAllowed(key,p->value[key])?p->value[key]:videoMeta[key].def;
}
static inline void videoRemember(VideoPrefs *p,int format){
    for(int j=0;j<3;j++)p->custom[format][j]=videoValue(p,videoFields[format][j]);
}
static inline void videoSelect(VideoPrefs *p,int format,int preset){
    if((unsigned)format>1||(unsigned)preset>VID_CUSTOM)return;
    if(p->value[VID_MP4_PRESET+format]==VID_CUSTOM)videoRemember(p,format);
    const int *values=preset==VID_CUSTOM?p->custom[format]:videoPresets[format][preset];
    for(int j=0;j<3;j++)p->value[videoFields[format][j]]=values[j];
    p->value[VID_MP4_PRESET+format]=preset;
}
static inline void videoChange(VideoPrefs *p,int key,int value){
    if((unsigned)key>=VID_COUNT||!videoAllowed(key,value))return;
    if(key>=VID_HEVC){p->value[key]=value;return;}
    if(key>=VID_MP4_PRESET){videoSelect(p,key-VID_MP4_PRESET,value);return;}
    p->value[key]=value;
    if(key>=VID_MP4_FPS){
        int format=key==VID_GIF_FPS||key==VID_GIF_WIDTH||key==VID_GIF_COLORS;
        p->value[VID_MP4_PRESET+format]=VID_CUSTOM;
        videoRemember(p,format);
    }
}
