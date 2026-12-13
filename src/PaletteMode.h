#pragma once
// Stable IDs from palette.h are also used by older profiles and the capture worker.
enum {
    SX_DARK=1, SX_LIGHT=2, SX_NIGHT=3,
    SX_NORD_DARK=4, SX_NORD_LIGHT=5, SX_DRACULA=6,
    LEGACY_GITHUB=12, THEME_PRISM=24
};
static const int paletteKeys[]={THEME,PAPER,INK,ACCENT};
static const LPCWSTR otherKeys[]={L"OtherTheme",L"OtherBackground",L"OtherForeground",L"OtherAccent"};
static BOOL lightMode(const Settings *pref){
    if(pref->v[MODE])return pref->v[MODE]==1;
    DWORD l=0,n=sizeof(l);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,NULL,&l,&n);
    return !!l;
}
static int themeVariant(int theme,BOOL light){
    switch(theme){
        case LEGACY_GITHUB:return THEME_PRISM;
        case SX_DARK:case SX_LIGHT:return light?SX_LIGHT:SX_DARK;
        case SX_NORD_DARK:case SX_NORD_LIGHT:return light?SX_NORD_LIGHT:SX_NORD_DARK;
        // The original light colour arrays for these two entries are ShareX Light.
        case SX_NIGHT:case SX_DRACULA:return light?SX_LIGHT:theme;
        default:return theme;
    }
}
// Public gallery order is independent of profile IDs. Keep retired IDs
// readable in both old .ini files and imported appearance presets.
static const int themeFamilies[]={
    SX_DARK,THEME_PRISM,22, 16,17,19, 14,9,10, 20,15,23, 7,8,21, 13,11,18
};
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
