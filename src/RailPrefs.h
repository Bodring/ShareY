#pragma once
#include "../shared/WorkspaceLayout.h"

// Keep the gallery pinned. The other identifiers match SectionID.icon on Mac.
static const int railDefault[]={0,12,1,2,3,4,5,6,10,7,11,13};
static const LPCWSTR railToken[]={L"recent",L"region",L"hdr",L"after-capture",L"shortcuts",
    L"folder-settings",L"format",L"appearance",NULL,NULL,L"record-gif",L"tool-magnify",L"settings",L"info"};
enum { RAIL_COUNT=ARRAYSIZE(railDefault) };
typedef struct {int order[RAIL_COUNT],hidden,density;} RailPrefs;

static RailPrefs railParse(LPCWSTR value,int density){
    RailPrefs prefs={0};
    prefs.density=density>=0&&density<=2?density:0;
    int n=1,seen=0;
    while(*value){
        BOOL hide=*value==L'-';
        if(hide)value++;
        size_t len=wcscspn(value,L",");
        for(int i=1;i<RAIL_COUNT;i++){
            int p=railDefault[i];
            if(!(seen&(1<<p))&&len==wcslen(railToken[p])&&!wcsncmp(value,railToken[p],len)){
                seen|=1<<p;prefs.order[n++]=p;
                if(hide&&p!=7)prefs.hidden|=1<<p;
                break;
            }
        }
        value+=len;if(*value)value++;
    }
    for(int i=1;i<RAIL_COUNT;i++)if(!(seen&(1<<railDefault[i])))prefs.order[n++]=railDefault[i];
    return prefs;
}
static BOOL railWrite(const RailPrefs *prefs,WCHAR *line,size_t capacity){
    WCHAR part[64];
    StringCchPrintfW(part,64,L"SidebarDensity=%d\r\nSidebarSections=",prefs->density);
    if(FAILED(StringCchCatW(line,capacity,part)))return FALSE;
    for(int i=1;i<RAIL_COUNT;i++){
        int page=prefs->order[i];
        StringCchPrintfW(part,64,L"%s%s%s",i==1?L"":L",",prefs->hidden&(1<<page)?L"-":L"",railToken[page]);
        if(FAILED(StringCchCatW(line,capacity,part)))return FALSE;
    }
    return SUCCEEDED(StringCchCatW(line,capacity,L"\r\n"));
}
