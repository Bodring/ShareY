#pragma once
// HDR=0 remains a master switch, including for legacy capture profiles.
// The optional display rules contain only hashed monitor paths, never names.
enum { HDR_AUTO,HDR_ON,HDR_OFF,HDR_INHERIT, HDR_RULES=12 };
typedef struct {ULONGLONG key;int mode;} HdrRule;
typedef struct {int force,format,count;HdrRule rules[HDR_RULES];} HdrPrefs;
static int hdrRule(const HdrPrefs *p,ULONGLONG key){
    for(int i=0;i<p->count;i++)if(p->rules[i].key==key)return p->rules[i].mode;
    return HDR_INHERIT;
}
static BOOL hdrSetRule(HdrPrefs *p,ULONGLONG key,int mode){
    if(!key||mode<0||mode>HDR_INHERIT)return FALSE;
    int n=0;
    while(n<p->count&&p->rules[n].key!=key)n++;
    if(mode==HDR_INHERIT){
        if(n<p->count){
            p->rules[n]=p->rules[--p->count];
            ZeroMemory(&p->rules[p->count],sizeof(HdrRule));
        }
    }else{
        if(n==HDR_RULES)return FALSE;
        p->rules[n].key=key;p->rules[n].mode=mode;
        if(n==p->count)p->count++;
    }
    return TRUE;
}
static void hdrLoad(HdrPrefs *p,LPCWSTR file){
    ZeroMemory(p,sizeof(*p));
    p->force=GetPrivateProfileIntW(L"Lite",L"HDRForce",0,file)==1;
    UINT format=GetPrivateProfileIntW(L"Lite",L"PickerFormat",0,file);
    if(format<=2)p->format=(int)format;
    WCHAR rules[256];
    DWORD n=GetPrivateProfileStringW(L"Lite",L"HDRRules",L"",rules,ARRAYSIZE(rules),file);
    if(!n||n>HDR_RULES*19||n%19)return;
    HdrPrefs tmp=*p;
    for(DWORD k=0;k<n;k+=19){
        WCHAR *r=rules+k;
        if(r[16]!=L':'||r[18]!=L','||r[17]<L'0'||r[17]>L'2'||
           wcsspn(r,L"0123456789ABCDEF")!=16)return;
        ULONGLONG key=wcstoull(r,NULL,16);
        if(hdrRule(&tmp,key)!=HDR_INHERIT||!hdrSetRule(&tmp,key,r[17]-L'0'))return;
    }
    *p=tmp;
}
static BOOL hdrStore(const HdrPrefs *p,WCHAR *line,size_t cap){
    if((unsigned)p->force>1||(unsigned)p->format>2||(unsigned)p->count>HDR_RULES)return FALSE;
    WCHAR spec[80];
    if(FAILED(StringCchPrintfW(spec,ARRAYSIZE(spec),L"HDRForce=%d\r\nPickerFormat=%d\r\nHDRRules=",p->force,p->format))||
       FAILED(StringCchCatW(line,cap,spec)))return FALSE;
    for(int i=0;i<p->count;i++){
        HdrRule r=p->rules[i];
        if(!r.key||(unsigned)r.mode>HDR_OFF||
           FAILED(StringCchPrintfW(spec,ARRAYSIZE(spec),L"%016llX:%d,",r.key,r.mode))||
           FAILED(StringCchCatW(line,cap,spec)))return FALSE;
    }
    return SUCCEEDED(StringCchCatW(line,cap,L"\r\n"));
}
