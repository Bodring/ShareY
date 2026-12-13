#pragma once
// Saved three-colour palettes belong to the local profile, never exported
// with full appearance presets. Do not import a path or settings section.
enum { SAVED_COLORS=3, COLOR_NAME_LEN=21 };
typedef struct { WCHAR name[COLOR_NAME_LEN]; COLORREF c[3]; } SavedColors;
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
    }
    return TRUE;
}
