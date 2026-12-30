#pragma once
// Surface and custom tint use RGB+1. Zero is automatic and is the
// migration path for all pre-1.0 themes, including local palette slots.
enum { TINT_TEXT, TINT_MUTED, TINT_ACCENT, TINT_CUSTOM };
typedef struct { int surface,mode,tint; } ThemeRoles;
typedef struct { ThemeRoles side[2]; BOOL unified; } ThemeExtras;
static const LPCWSTR roleKeys[]={L"DarkSurface",L"DarkIconMode",L"DarkIconTint",
    L"LightSurface",L"LightIconMode",L"LightIconTint",L"UnifiedHeader"};
static BOOL validRole(int k,int v){
    return v>=0&&v<=(k==6?1:k%3==1?TINT_CUSTOM:0x1000000);
}
static int *roleField(ThemeExtras *t,int k){
    if(k==6)return &t->unified;
    ThemeRoles *r=t->side+k/3;
    return k%3==0?&r->surface:k%3==1?&r->mode:&r->tint;
}
static void readRoles(ThemeExtras *t,LPCWSTR path){
    for(int k=0;k<(int)ARRAYSIZE(roleKeys);k++){
        int v=(int)GetPrivateProfileIntW(L"Lite",roleKeys[k],0,path);
        *roleField(t,k)=validRole(k,v)?v:0;
    }
}
static BOOL appendRoles(ThemeExtras t,LPWSTR str,size_t n){
    for(int k=0;k<(int)ARRAYSIZE(roleKeys);k++){
        WCHAR pair[64];int v=*roleField(&t,k);
        if(!validRole(k,v))return FALSE;
        if(v&&(FAILED(StringCchPrintfW(pair,64,L"%s=%d\r\n",roleKeys[k],v))||
               FAILED(StringCchCatW(str,n,pair))))return FALSE;
    }
    return TRUE;
}
// Saved five-colour palettes belong to the local profile, never exported
// with full appearance presets. Do not import a path or settings section.
enum { SAVED_COLORS=3, COLOR_NAME_LEN=21 };
typedef struct { WCHAR name[COLOR_NAME_LEN]; COLORREF c[3]; ThemeRoles roles; } SavedColors;
typedef struct { SavedColors slot[2][SAVED_COLORS]; } ColorLibrary;
static int colorIndex(int light,int n){return light*SAVED_COLORS+n+1;}
static void readColors(ColorLibrary *lib,LPCWSTR path){
    ZeroMemory(lib,sizeof(*lib));
    for(int mode=0;mode<2;mode++)for(int i=0;i<SAVED_COLORS;i++){
        WCHAR key[32],raw[64];
        StringCchPrintfW(key,32,L"ColorSet%d",colorIndex(mode,i));
        DWORD len=GetPrivateProfileStringW(L"Lite",key,L"",raw,64,path);
        if(len<20||len>18+COLOR_NAME_LEN||raw[18]!=L' ')continue;
        SavedColors entry={0};BOOL ok=TRUE;
        for(int k=0;k<18;k++){
            WCHAR ch=raw[k];
            int digit=ch>=L'0'&&ch<=L'9'?ch-L'0':ch>=L'A'&&ch<=L'F'?ch-L'A'+10:-1;
            if(digit<0){ok=FALSE;break;}
            entry.c[k/6]=(entry.c[k/6]<<4)|(unsigned)digit;
        }
        if(!ok)continue;
        // Keep the v1 name/colour record intact so older Windows builds can use it.
        ThemeExtras decoded={0};
        for(int k=0;k<3;k++){
            StringCchPrintfW(key,32,L"ColorSet%d.%s",colorIndex(mode,i),roleKeys[k]+4);
            int v=(int)GetPrivateProfileIntW(L"Lite",key,0,path);
            if(validRole(k,v))*roleField(&decoded,k)=v;
        }
        entry.roles=decoded.side[0];
        StringCchCopyW(entry.name,COLOR_NAME_LEN,raw+19);cleanProfileName(entry.name);
        if(entry.name[0])lib->slot[mode][i]=entry;
    }
}
static BOOL appendColors(const ColorLibrary *lib,WCHAR *out,size_t cap){
    for(int mode=0;mode<2;mode++)for(int i=0;i<SAVED_COLORS;i++){
        const SavedColors *p=&lib->slot[mode][i];
        if(!p->name[0])continue;
        WCHAR line[96];
        if(FAILED(StringCchPrintfW(line,96,L"ColorSet%d=%06lX%06lX%06lX %s\r\n",
            colorIndex(mode,i),p->c[0],p->c[1],p->c[2],p->name))||FAILED(StringCchCatW(out,cap,line)))return FALSE;
        ThemeExtras saved={.side={p->roles}};
        for(int k=0;k<3;k++){
            int v=*roleField(&saved,k);
            if(v&&(FAILED(StringCchPrintfW(line,96,L"ColorSet%d.%s=%d\r\n",colorIndex(mode,i),roleKeys[k]+4,v))||
                   FAILED(StringCchCatW(out,cap,line))))return FALSE;
        }
    }
    return TRUE;
}
