#pragma once
// Keep recording options out of the capture preset and portable appearance fields.
// Values in the INI are actual frame rates, CRF levels, palette sizes and seconds.
enum { VID_DELAY, VID_POINTER, VID_FRAME, VID_SHADE, VID_MP4_FPS, VID_MP4_CRF,
       VID_GIF_FPS, VID_GIF_COLORS, VID_MP4_WIDTH, VID_GIF_WIDTH, VID_MP4_PRESET, VID_GIF_PRESET, VID_COUNT };
enum { VID_SMALL, VID_BALANCED, VID_HIGH, VID_CUSTOM };
typedef struct { int value[VID_COUNT],custom[2][3]; } VideoPrefs;
static const struct {
    LPCWSTR key;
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
    {L"GIFPreset",VID_BALANCED,4,{VID_SMALL,VID_BALANCED,VID_HIGH,VID_CUSTOM}}
};
static const int videoFields[2][3]={
    {VID_MP4_FPS,VID_MP4_WIDTH,VID_MP4_CRF},{VID_GIF_FPS,VID_GIF_WIDTH,VID_GIF_COLORS}
};
static const int videoPresets[2][3][3]={
    {{15,960,27},{30,1600,23},{60,0,16}},
    {{8,480,64},{12,800,128},{20,1280,256}}
};
static BOOL videoAllowed(int key,int n){
    for(int i=0;i<videoMeta[key].count;i++)
        if(n==videoMeta[key].values[i])return TRUE;
    return FALSE;
}
static int videoValue(const VideoPrefs *p,int key){
    return videoAllowed(key,p->value[key])?p->value[key]:videoMeta[key].def;
}
static void videoRemember(VideoPrefs *p,int format){
    for(int j=0;j<3;j++)p->custom[format][j]=videoValue(p,videoFields[format][j]);
}
static void videoSelect(VideoPrefs *p,int format,int preset){
    if((unsigned)format>1||(unsigned)preset>VID_CUSTOM)return;
    if(p->value[VID_MP4_PRESET+format]==VID_CUSTOM)videoRemember(p,format);
    const int *values=preset==VID_CUSTOM?p->custom[format]:videoPresets[format][preset];
    for(int j=0;j<3;j++)p->value[videoFields[format][j]]=values[j];
    p->value[VID_MP4_PRESET+format]=preset;
}
static void videoChange(VideoPrefs *p,int key,int value){
    if((unsigned)key>=VID_COUNT||!videoAllowed(key,value))return;
    if(key>=VID_MP4_PRESET){videoSelect(p,key-VID_MP4_PRESET,value);return;}
    p->value[key]=value;
    if(key>=VID_MP4_FPS){
        int format=key==VID_GIF_FPS||key==VID_GIF_WIDTH||key==VID_GIF_COLORS;
        p->value[VID_MP4_PRESET+format]=VID_CUSTOM;
        videoRemember(p,format);
    }
}
static void videoLoad(VideoPrefs *p,LPCWSTR file){
    ZeroMemory(p,sizeof(*p));
    BOOL given[VID_COUNT]={0};
    for(int k=0;k<VID_COUNT;k++){
        int value=file?(int)GetPrivateProfileIntW(L"Lite",videoMeta[k].key,-1,file):-1;
        given[k]=videoAllowed(k,value);
        p->value[k]=given[k]?value:videoMeta[k].def;
    }
    for(int f=0;f<2;f++){
        int presetKey=VID_MP4_PRESET+f,mode=p->value[presetKey];
        // Explicit legacy values keep their original cadence, resolution and quality.
        // A profile with no recording fields starts with the balanced preset.
        for(int j=0;j<3;j++){
            int k=videoFields[f][j];
            if(given[k]&&(!given[presetKey]||(mode!=VID_CUSTOM&&p->value[k]!=videoPresets[f][mode][j])))
                mode=VID_CUSTOM;
            WCHAR key[48];StringCchPrintfW(key,ARRAYSIZE(key),L"Custom%s",videoMeta[k].key);
            int v=file?(int)GetPrivateProfileIntW(L"Lite",key,-1,file):-1;
            p->custom[f][j]=videoAllowed(k,v)?v:videoMeta[k].def;
        }
        p->value[presetKey]=mode;
        if(mode==VID_CUSTOM)videoRemember(p,f);
        else videoSelect(p,f,mode);
    }
}
static BOOL videoStore(const VideoPrefs *p,WCHAR *line,size_t cap){
    for(int k=0;k<VID_COUNT;k++){
        WCHAR row[64];
        if(FAILED(StringCchPrintfW(row,ARRAYSIZE(row),L"%s=%d\r\n",videoMeta[k].key,videoValue(p,k)))||
           FAILED(StringCchCatW(line,cap,row)))return FALSE;
    }
    for(int f=0;f<2;f++)for(int j=0;j<3;j++){
        int k=videoFields[f][j],v=p->custom[f][j];
        WCHAR row[64];
        if(!videoAllowed(k,v))v=videoMeta[k].def;
        if(FAILED(StringCchPrintfW(row,ARRAYSIZE(row),L"Custom%s=%d\r\n",videoMeta[k].key,v))||
           FAILED(StringCchCatW(line,cap,row)))return FALSE;
    }
    return TRUE;
}
static BOOL videoPointer(const VideoPrefs *p,BOOL screenshotPointer){
    int mode=videoValue(p,VID_POINTER);
    return mode?mode==1:!!screenshotPointer;
}
