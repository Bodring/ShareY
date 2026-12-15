#pragma once
#include "../shared/Recording.h"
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
