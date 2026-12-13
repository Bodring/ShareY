#pragma once
// IDs are stable across settings.ini and the export worker. All-zero is the
// original yyyy-MM / [application_]random10 convention.
enum { FP_DIR,FP_APP,FP_DATE,FP_TIME,FP_RANDOM,FP_JOIN,FP_COUNT };
typedef struct { int part[FP_COUNT]; } FilePrefs;
static const unsigned fileLimits[]={6,2,4,4,7,4};
static const LPCWSTR fileKeys[]={L"FileDir",L"FileNoApp",L"FileDate",L"FileTime",L"FileRandom",L"FileJoin"};
static void fileLoad(FilePrefs *p,LPCWSTR file){
    ZeroMemory(p,sizeof(*p));
    for(int i=0;i<FP_COUNT;i++){
        UINT value=GetPrivateProfileIntW(L"Lite",fileKeys[i],0,file);
        if(value<fileLimits[i])p->part[i]=(int)value;
    }
}
static BOOL fileStore(const FilePrefs *p,WCHAR *line,size_t cap){
    for(int i=0;i<FP_COUNT;i++){
        WCHAR s[48];int n=p->part[i];
        if((unsigned)n>=fileLimits[i]||FAILED(StringCchPrintfW(s,ARRAYSIZE(s),L"%s=%d\r\n",fileKeys[i],n))||
           FAILED(StringCchCatW(line,cap,s)))return FALSE;
    }
    return TRUE;
}
