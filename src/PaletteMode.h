#pragma once
#include "../shared/Themes.h"
static const int paletteKeys[]={THEME,PAPER,INK,ACCENT};
static const LPCWSTR otherKeys[]={L"OtherTheme",L"OtherBackground",L"OtherForeground",L"OtherAccent"};
static BOOL lightMode(const Settings *pref){
    if(pref->v[MODE])return pref->v[MODE]==1;
    LPCWSTR key=L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
    DWORD l=1,n=sizeof(l);
    if(RegGetValueW(HKEY_CURRENT_USER,key,L"AppsUseLightTheme",RRF_RT_REG_DWORD,NULL,&l,&n)!=ERROR_SUCCESS||l>1){
        n=sizeof(l);
        if(RegGetValueW(HKEY_CURRENT_USER,key,L"SystemUsesLightTheme",RRF_RT_REG_DWORD,NULL,&l,&n)!=ERROR_SUCCESS||l>1)return TRUE;
    }
    return l==1;
}
enum { THEME_COUNT=ARRAYSIZE(themeFamilies) };
static int themeAt(int index,BOOL light){
    return themeVariant(themeFamilies[index],light);
}
static int themeForSide(const Settings *s,BOOL light){
    BOOL swap=s->side&&s->side!=(light?1:2);
    return themeVariant(swap&&s->hasOther?s->other[0]:s->v[THEME],light);
}
static int themeFor(const Settings *s){
    return themeForSide(s,lightMode(s));
}
static void resetPaletteSide(Settings *s){
    s->side=0;s->hasOther=FALSE;ZeroMemory(s->other,sizeof(s->other));
}
// Keep the current palette in the legacy fields. On first switch take the
// matching palette of this family, with independent colours from then on.
static void syncPaletteSide(Settings *s){
    int side=lightMode(s)?1:2;
    if(s->side&&s->side!=side){
        int next=themeForSide(s,side==1);
        for(int k=0;k<4;k++){
            int prior=s->v[paletteKeys[k]];
            s->v[paletteKeys[k]]=k==0?next:s->hasOther?s->other[k]:16777216;
            s->other[k]=prior;
        }
        s->hasOther=TRUE;
    }
    s->side=side;
    s->v[THEME]=themeVariant(s->v[THEME],side==1);
    if(s->hasOther&&s->other[0]==LEGACY_GITHUB)s->other[0]=THEME_PRISM;
}
static void loadPaletteSide(Settings *s,LPCWSTR file){
    resetPaletteSide(s);
    int side=(int)GetPrivateProfileIntW(L"Lite",L"PaletteSide",0,file);
    if(side==1||side==2){
        s->side=side;
        int fields[4],k;
        for(k=0;k<4;k++){
            int value=(int)GetPrivateProfileIntW(L"Lite",otherKeys[k],-1,file);
            int key=paletteKeys[k];
            if(value<meta[key].min||value>meta[key].max)break;
            fields[k]=value;
        }
        if(k==4){
            s->hasOther=TRUE;
            CopyMemory(s->other,fields,sizeof(fields));
        }
    }
    syncPaletteSide(s);
}
static BOOL appendPaletteSide(const Settings *s,WCHAR *line,size_t cap){
    if(!s->side)return TRUE;
    WCHAR spec[64];
    StringCchPrintfW(spec,ARRAYSIZE(spec),L"PaletteSide=%d\r\n",s->side);
    if(FAILED(StringCchCatW(line,cap,spec)))return FALSE;
    if(s->hasOther)for(int k=0;k<4;k++){
        StringCchPrintfW(spec,ARRAYSIZE(spec),L"%s=%d\r\n",otherKeys[k],s->other[k]);
        if(FAILED(StringCchCatW(line,cap,spec)))return FALSE;
    }
    return TRUE;
}
