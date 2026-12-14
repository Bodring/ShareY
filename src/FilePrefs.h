#pragma once
#include "../shared/Files.h"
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
