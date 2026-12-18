#pragma once
// Keep post-capture options out of the positional legacy profiles.
typedef struct { int show,corner,width,seconds,clear,interval,compact,doubleClick; } AfterPrefs;
static AfterPrefs defaultAfter(void){return (AfterPrefs){0,0,300,5,0,30,1,0};}
static int afterInterval(int value){
    for(int i=0;i<5;i++)if(value==syClipboardInterval(i))return value;
    return 0;
}
static AfterPrefs readAfter(LPCWSTR path){
    AfterPrefs a=defaultAfter();
    if(!path)return a;
    a.compact=GetPrivateProfileIntW(L"Lite",L"PreviewCompact",1,path)==1;
    unsigned action=GetPrivateProfileIntW(L"Lite",L"PreviewDoubleClick",0,path);
    if(action<=4)a.doubleClick=action;
    a.show=GetPrivateProfileIntW(L"Lite",L"ShowPreview",0,path)==1;
    a.clear=GetPrivateProfileIntW(L"Lite",L"ClearClipboard",0,path)==1;
    unsigned corner=GetPrivateProfileIntW(L"Lite",L"PreviewCorner",0,path);
    unsigned width=GetPrivateProfileIntW(L"Lite",L"PreviewWidth",300,path);
    unsigned seconds=GetPrivateProfileIntW(L"Lite",L"PreviewSeconds",5,path);
    int interval=GetPrivateProfileIntW(L"Lite",L"ClipboardSeconds",30,path);
    if(corner<=3)a.corner=(int)corner;
    if(width>=280&&width<=480&&width%20==0)a.width=(int)width;
    if(seconds>=2&&seconds<=30)a.seconds=(int)seconds;
    if(afterInterval(interval))a.interval=interval;
    return a;
}
static BOOL writeAfter(const AfterPrefs *a,WCHAR *dest,size_t count){
    WCHAR line[256];
    return SUCCEEDED(StringCchPrintfW(line,ARRAYSIZE(line),
        L"ShowPreview=%d\r\nPreviewCorner=%d\r\nPreviewWidth=%d\r\nPreviewSeconds=%d\r\nClearClipboard=%d\r\nClipboardSeconds=%d\r\nPreviewCompact=%d\r\nPreviewDoubleClick=%d\r\n",
        !!a->show,a->corner,a->width,a->seconds,!!a->clear,a->interval,!!a->compact,a->doubleClick))&&SUCCEEDED(StringCchCatW(dest,count,line));
}
