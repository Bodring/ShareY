// Disposable GitHub-hosted Windows runners only. No application profile, user
// files, screenshots, existing clipboard payloads or real input are used.
#define COBJMACROS
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <shlobj.h>
#include <wincodec.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static HWND testWindow;
static DWORD expected;
static int refused;
static WCHAR temp[MAX_PATH];

static BOOL envIs(LPCWSTR key,LPCWSTR value){
    WCHAR s[64];
    DWORD n=GetEnvironmentVariableW(key,s,ARRAYSIZE(s));
    return n&&n<ARRAYSIZE(s)&&!wcscmp(s,value);
}
static BOOL hosted(void){
    if(!envIs(L"GITHUB_ACTIONS",L"true")||!envIs(L"RUNNER_ENVIRONMENT",L"github-hosted")||
       !envIs(L"RUNNER_OS",L"Windows")||!envIs(L"CI",L"true"))return FALSE;
    WCHAR exe[MAX_PATH],cwd[MAX_PATH],id[32];
    DWORD len=GetEnvironmentVariableW(L"GITHUB_RUN_ID",id,ARRAYSIZE(id));
    if(!len||len>=ARRAYSIZE(id)||wcsspn(id,L"0123456789")!=len)return FALSE;
    DWORD n=GetEnvironmentVariableW(L"RUNNER_TEMP",temp,MAX_PATH);
    if(n<4||n>MAX_PATH-48||temp[1]!=L':'||temp[2]!=L'\\')return FALSE;
    if(temp[n-1]==L'\\')temp[--n]=0;
    WCHAR drive[]={temp[0],L':',L'\\',0};
    DWORD attrs=GetFileAttributesW(temp);
    if(GetDriveTypeW(drive)!=DRIVE_FIXED||attrs==INVALID_FILE_ATTRIBUTES||
       !(attrs&FILE_ATTRIBUTE_DIRECTORY)||(attrs&FILE_ATTRIBUTE_REPARSE_POINT))return FALSE;
    DWORD a=GetModuleFileNameW(NULL,exe,MAX_PATH),b=GetCurrentDirectoryW(MAX_PATH,cwd);
    if(!a||a>=MAX_PATH||!b||b>=MAX_PATH)return FALSE;
    WCHAR *slash=wcsrchr(exe,L'\\');
    if(!slash)return FALSE;
    *slash=0;
    return !_wcsicmp(temp,exe)&&!_wcsicmp(temp,cwd);
}
static BOOL emptyStation(void){
    if(GetOpenClipboardWindow()!=testWindow||CountClipboardFormats()!=0)return FALSE;
    SetLastError(ERROR_SUCCESS);
    return !EnumClipboardFormats(0)&&GetLastError()==ERROR_SUCCESS;
}
// Recheck after the production code acquires the lock, even if a writer
// intervened while the DIB was being prepared. Never replace foreign data.
static BOOL guardedEmpty(void){
    if(!emptyStation()||GetClipboardSequenceNumber()!=expected){refused=1;return FALSE;}
    return EmptyClipboard();
}
#define EmptyClipboard guardedEmpty
#ifdef BASE
#include <ShotClipboard.h>
#define VARIANT "base"
#else
#include <GifClipboard.h>
#define VARIANT "current"
#endif
#undef EmptyClipboard

static BOOL openTest(void){
    for(int attempt=0;attempt<6;attempt++){
        if(OpenClipboard(testWindow))return TRUE;
        if(attempt<5)Sleep(10);
    }
    return FALSE;
}
static BOOL before(void){
    if(!openTest()){refused=1;return FALSE;}
    BOOL ok=emptyStation();
    expected=GetClipboardSequenceNumber();
    if(!CloseClipboard())return FALSE;
    if(!ok)refused=1;
    return ok;
}
static BOOL owned(DWORD revision){
    return GetOpenClipboardWindow()==testWindow&&GetClipboardOwner()==testWindow&&
           GetClipboardSequenceNumber()==revision;
}
static BOOL endRead(DWORD revision,BOOL ok){
    BOOL cleared=owned(revision)&&EmptyClipboard();
    return CloseClipboard()&&cleared&&ok;
}
static BOOL sameBytes(UINT format,const void *bytes,DWORD length){
    HGLOBAL data=GetClipboardData(format);
    if(!data||GlobalSize(data)<length)return FALSE;
    const void *actual=GlobalLock(data);
    if(!actual)return FALSE;
    BOOL same=memcmp(actual,bytes,length)==0;
    GlobalUnlock(data);
    return same;
}
static BOOL checkShot(UINT64 result,UINT format,const BYTE *png,DWORD size,const BYTE *pixels,int w,int h){
    if(!(result>>32)||!openTest())return FALSE;
    DWORD revision=(DWORD)result;
    BOOL ok=owned(revision)&&sameBytes(format,png,size);
    HGLOBAL dib=ok?GetClipboardData(CF_DIB):NULL;
    BITMAPINFOHEADER *info=dib?GlobalLock(dib):NULL;
    ok=info&&GlobalSize(dib)>=sizeof(*info)+(size_t)w*h*4&&info->biSize==sizeof(*info)&&
       info->biWidth==w&&info->biHeight==h&&info->biBitCount==32&&info->biPlanes==1&&
       info->biCompression==BI_RGB&&info->biSizeImage==(DWORD)(w*h*4);
    for(int y=0;ok&&y<h;y++)
        ok=!memcmp((BYTE*)(info+1)+(size_t)(h-1-y)*w*4,pixels+(size_t)y*w*4,w*4);
    if(info)GlobalUnlock(dib);
    return endRead(revision,ok);
}

// Encode once, outside every timed interval. WIC gets exactly the same
// top-down, opaque BGRA that the real capture pipeline gives copyShotPixels.
static IStream *encode(BYTE *pixels,UINT w,UINT h,HGLOBAL *png,DWORD *size){
    IStream *stream=NULL;
    IWICImagingFactory *factory=NULL;
    IWICBitmapEncoder *encoder=NULL;
    IWICBitmapFrameEncode *frame=NULL;
    WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;
    STATSTG stat;
    BOOL ok=SUCCEEDED(CreateStreamOnHGlobal(NULL,TRUE,&stream))&&
        SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
                                   &IID_IWICImagingFactory,(void**)&factory))&&
        SUCCEEDED(IWICImagingFactory_CreateEncoder(factory,&GUID_ContainerFormatPng,NULL,&encoder))&&
        SUCCEEDED(IWICBitmapEncoder_Initialize(encoder,stream,WICBitmapEncoderNoCache))&&
        SUCCEEDED(IWICBitmapEncoder_CreateNewFrame(encoder,&frame,NULL))&&
        SUCCEEDED(IWICBitmapFrameEncode_Initialize(frame,NULL))&&
        SUCCEEDED(IWICBitmapFrameEncode_SetSize(frame,w,h))&&
        SUCCEEDED(IWICBitmapFrameEncode_SetPixelFormat(frame,&fmt))&&
        IsEqualGUID(&fmt,&GUID_WICPixelFormat32bppBGRA)&&
        SUCCEEDED(IWICBitmapFrameEncode_WritePixels(frame,h,w*4,w*h*4,pixels))&&
        SUCCEEDED(IWICBitmapFrameEncode_Commit(frame))&&SUCCEEDED(IWICBitmapEncoder_Commit(encoder))&&
        SUCCEEDED(IStream_Stat(stream,&stat,STATFLAG_NONAME))&&!stat.cbSize.HighPart&&stat.cbSize.LowPart>32&&
        SUCCEEDED(GetHGlobalFromStream(stream,png));
    if(frame)IWICBitmapFrameEncode_Release(frame);
    if(encoder)IWICBitmapEncoder_Release(encoder);
    if(factory)IWICImagingFactory_Release(factory);
    if(!ok){if(stream)IStream_Release(stream);return NULL;}
    *size=stat.cbSize.LowPart;
    return stream;
}
static BOOL shots(int w,int h){
    uint32_t *pixels=malloc((size_t)w*h*4);
    if(!pixels)return FALSE;
    uint32_t seed=0x780db461;
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        pixels[y*w+x]=0xff000000u|(x<w/8?seed:(y%32<3?0x657798:0xf0f4f7));
    }
    HGLOBAL memory=NULL;
    DWORD size=0;
    IStream *stream=encode((BYTE*)pixels,w,h,&memory,&size);
    const BYTE *png=stream?GlobalLock(memory):NULL;
    UINT format=RegisterClipboardFormatW(L"PNG");
    LARGE_INTEGER freq;
    BOOL ok=png&&format&&QueryPerformanceFrequency(&freq);
    enum { N=7 };
    LONGLONG times[N];
    for(int i=-1;ok&&i<N;i++){
        if(!before()){ok=FALSE;break;}
        LARGE_INTEGER start,end;
        QueryPerformanceCounter(&start);
        UINT64 result=copyShotPixels(testWindow,png,size,(BYTE*)pixels,w,h,w*4);
        QueryPerformanceCounter(&end);
        ok=checkShot(result,format,png,size,(BYTE*)pixels,w,h);
        if(i>=0){
            LONGLONG t=end.QuadPart-start.QuadPart;
            int j=i;
            for(;j>0&&times[j-1]>t;j--)times[j]=times[j-1];
            times[j]=t;
        }
    }
    if(ok)printf("CLIP_RESULT variant=%s type=png width=%d height=%d png_bytes=%lu repeats=%d median_ms=%.3f verified=1\n",
                 VARIANT,w,h,size,N,times[N/2]*1000.0/freq.QuadPart);
    else fprintf(stderr,"CLIP_FAIL png %dx%d size=%lu\n",w,h,size);
    if(png)GlobalUnlock(memory);
    if(stream)IStream_Release(stream);
    free(pixels);
    return ok;
}

#ifndef BASE
static BOOL gifTest(DWORD n){
    // Two 1x1 frames (red and blue), 120/240 ms. Vary only the size of
    // the standards-compliant comment extension before the GIF trailer.
    static const BYTE body[]={
        'G','I','F','8','9','a',1,0,1,0,128,0,0,255,0,0,0,0,255,
        33,249,4,0,12,0,0,0,44,0,0,0,0,1,0,1,0,0,2,2,68,1,0,
        33,249,4,0,24,0,0,0,44,0,0,0,0,1,0,1,0,0,2,2,76,1,0,33,254};
    BYTE *bytes=malloc(n);
    if(!bytes)return FALSE;
    memcpy(bytes,body,sizeof(body));
    DWORD k=sizeof(body);
    while(k<n-2){
        DWORD len=n-k-3;
        if(len>255)len=255;
        if(!len){free(bytes);return FALSE;}
        bytes[k++]=(BYTE)len;
        memset(bytes+k,'S',len);k+=len;
    }
    bytes[k++]=0;bytes[k]=59;
    WCHAR path[MAX_PATH];
    swprintf(path,MAX_PATH,L"%ls\\sharey-ci-%lu-\x0416.gif",temp,GetCurrentProcessId());
    HANDLE file=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY,NULL);
    if(file==INVALID_HANDLE_VALUE){free(bytes);return FALSE;}
    DWORD count=0;
    BOOL ok=WriteFile(file,bytes,n,&count,NULL)&&count==n;
    CloseHandle(file);
    UINT gif=RegisterClipboardFormatW(L"GIF"),mime=RegisterClipboardFormatW(L"image/gif");
    ok=ok&&gif&&mime&&before();
    UINT64 result=ok?copyRecordedGif(testWindow,path,expected):0;
    BOOL embedded=n<=16*1024*1024;
    if((result>>32)&&openTest()){
        DWORD rev=(DWORD)result;
        HDROP drop=owned(rev)?GetClipboardData(CF_HDROP):NULL;
        WCHAR actual[MAX_PATH];
        ok=drop&&DragQueryFileW(drop,0xffffffffu,NULL,0)==1&&
            DragQueryFileW(drop,0,actual,MAX_PATH)==wcslen(path)&&!wcscmp(path,actual);
        if(embedded)ok=ok&&sameBytes(gif,bytes,n)&&sameBytes(mime,bytes,n);
        else ok=ok&&!IsClipboardFormatAvailable(gif)&&!IsClipboardFormatAvailable(mime);
        ok=endRead(rev,ok);
    }else ok=FALSE;
    if(!DeleteFileW(path))ok=FALSE;
    if(ok)printf("CLIP_RESULT variant=current type=gif bytes=%lu embedded=%d hdrop=1 verified=1\n",n,embedded);
    else fprintf(stderr,"CLIP_FAIL gif bytes=%lu\n",n);
    free(bytes);
    return ok;
}
#endif

int main(void){
    if(!hosted()){puts("CLIP_SKIP hosted Windows runner in RUNNER_TEMP required");return 77;}
    testWindow=CreateWindowExW(0,L"STATIC",L"ShareY clipboard CI",WS_POPUP,0,0,0,0,NULL,NULL,GetModuleHandleW(NULL),NULL);
    if(!testWindow)return 1;
    BOOL ok=before();
    if(ok&&SUCCEEDED(CoInitializeEx(NULL,COINIT_MULTITHREADED))){
        ok=shots(1920,1080)&&shots(3840,2160)&&shots(7680,4320);
#ifndef BASE
        ok=ok&&gifTest(1024*1024)&&gifTest(16*1024*1024)&&gifTest(16*1024*1024+1);
#endif
        CoUninitialize();
    }else ok=FALSE;
    DestroyWindow(testWindow);
    if(refused){puts("CLIP_SKIP clipboard not empty, changed or unavailable");return 77;}
    if(!ok){fprintf(stderr,"CLIP_FAIL publication or byte comparison failed\n");return 1;}
    return 0;
}
