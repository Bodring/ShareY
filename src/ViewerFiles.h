#pragma once
#include <wincrypt.h>
#include <shellapi.h>
#include <shlobj.h>
#include <strsafe.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <mutex>
#include <condition_variable>
#include "GalleryPaths.h"
#include "StartImageProcess.h"
#include "OpenMappedShot.h"
static constexpr int LANG_COUNT=6;
static unsigned currentLanguage=1;
#include "GalleryLabels.h"

namespace view {
using std::wstring;
struct File {
    HANDLE h=INVALID_HANDLE_VALUE;
    DWORD size=0;
    File(const File&)=delete;
    File& operator=(const File&)=delete;
    explicit File(LPCWSTR path,DWORD limit=256u*1024*1024){
        if(!alSafeFile(path)||alKind(path)!=1)throw VIEW_FAILED;
        HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
            FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
        if(file==INVALID_HANDLE_VALUE)throw VIEW_FAILED;
        BY_HANDLE_FILE_INFORMATION info{};
        if(!GetFileInformationByHandle(file,&info)||(info.dwFileAttributes&
            (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_REPARSE_POINT))){
            CloseHandle(file);throw VIEW_FAILED;
        }
        if(info.nFileSizeHigh||!info.nFileSizeLow||info.nFileSizeLow>limit){
            CloseHandle(file);throw VIEW_LIMIT;
        }
        size=info.nFileSizeLow;h=file;
    }
    ~File(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
static LPCWSTR mimeType(const BYTE *p,size_t n){
    if(n>=8&&!memcmp(p,"\x89PNG\r\n\x1a\n",8))return L"image/png";
    if(n>=3&&p[0]==255&&p[1]==216&&p[2]==255)return L"image/jpeg";
    if(n>=12&&!memcmp(p,"RIFF",4)&&!memcmp(p+8,"WEBP",4))return L"image/webp";
    if(n>=14&&!memcmp(p,"BM",2))return L"image/bmp";
    if(n>=8&&(!memcmp(p,"II*\0",4)||!memcmp(p,"MM\0*",4)))return L"image/tiff";
    if(n>=16&&!memcmp(p+4,"ftyp",4)){
        if(!memcmp(p+8,"avif",4)||!memcmp(p+8,"avis",4))return L"image/avif";
        if(!memcmp(p+8,"heic",4)||!memcmp(p+8,"heix",4))return L"image/heic";
        if(!memcmp(p+8,"mif1",4)||!memcmp(p+8,"msf1",4))return L"image/heif";
    }
    throw VIEW_FAILED;
}
static wstring markdown(LPCWSTR path){
    wstring label=L"![";
    for(LPCWSTR c=PathFindFileNameW(path);*c;c++){
        if(*c=='['||*c==']'||*c=='\\'||*c=='*'||*c=='_'||*c==96)label+=L'\\';
        label+=*c;
    }
    label+=L"](file:///";
    char utf8[4*MAX_PATH];
    int count=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,path,-1,utf8,sizeof(utf8),nullptr,nullptr);
    if(!count)throw VIEW_FAILED;
    const WCHAR hex[]=L"0123456789ABCDEF";
    for(int i=0;i<count-1;i++){
        unsigned char c=utf8[i];
        if(c=='\\')label+=L'/';
        else if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||
                c=='.'||c=='-'||c=='_'||c=='~'||(i==1&&c==':'))label+=c;
        else{label+=L'%';label+=hex[c>>4];label+=hex[c&15];}
    }
    return label+L")";
}
static wstring asText(LPCWSTR path,DWORD mode){
    File input(path,mode==VIEW_MARKDOWN?MAXDWORD:24u*1024*1024);
    if(mode==VIEW_MARKDOWN)return markdown(path);
    if(mode!=VIEW_BASE64&&mode!=VIEW_URI)throw VIEW_FAILED;
    DWORD n=0;std::vector<BYTE> raw(input.size);
    if(!ReadFile(input.h,raw.data(),input.size,&n,nullptr)||n!=input.size)throw VIEW_FAILED;
    LPCWSTR mime=mimeType(raw.data(),n);
    wstring result;
    if(mode==VIEW_URI)result=wstring(L"data:")+mime+L";base64,";
    DWORD flags=CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,length=0;
    if(!CryptBinaryToStringW(raw.data(),n,flags,nullptr,&length)||!length)throw VIEW_FAILED;
    size_t prefix=result.size();result.resize(prefix+length);
    if(!CryptBinaryToStringW(raw.data(),n,flags,result.data()+prefix,&length))throw VIEW_FAILED;
    result.resize(prefix+length);return result;
}
struct Mapping {
    HANDLE h;
    const WCHAR *data=nullptr;
    ~Mapping(){if(data)UnmapViewOfFile(data);if(h)CloseHandle(h);}
};
static std::vector<wstring> unpack(const ViewerRequest& req){
    Mapping map{req.paths};
    if(!req.paths||!req.count||req.count>req.bytes/8||req.index>=req.count||!req.bytes||
        req.bytes>VIEW_MAX_BYTES||req.bytes%sizeof(WCHAR)||req.mode<VIEW_LIGHTBOX||req.mode>VIEW_MARKDOWN||
        req.style.language>=LANG_COUNT||req.face[LF_FACESIZE-1]||
        (req.mode==VIEW_COMPARE&&(req.count!=2||req.index))||
        (req.mode!=VIEW_COMPARE&&req.mode!=VIEW_LIGHTBOX&&req.count!=1))throw VIEW_FAILED;
    map.data=static_cast<const WCHAR*>(MapViewOfFile(map.h,FILE_MAP_READ,0,0,req.bytes));
    if(!map.data)throw VIEW_FAILED;
    size_t at=0,end=req.bytes/sizeof(WCHAR);
    std::vector<wstring> files;
    while(at<end){
        LPCWSTR start=map.data+at;
        size_t n=wcsnlen(start,std::min<size_t>(end-at,MAX_PATH));
        if(!n||n>=MAX_PATH||n>=end-at||files.size()>=req.count||alKind(start)!=1)throw VIEW_FAILED;
        files.emplace_back(start,n);at+=n+1;
    }
    if(files.size()!=req.count)throw VIEW_FAILED;
    return files;
}
static void showText(const OcrRequest& theme,LPCWSTR language,LPCWSTR path){
    WCHAR app[MAX_PATH];DWORD len=GetModuleFileNameW(nullptr,app,MAX_PATH);
    OcrRequest req=theme;
    if(!len||len>=MAX_PATH||!alSafeFile(path)||FAILED(StringCchCopyW(req.path,MAX_PATH,path)))throw VIEW_FAILED;
    HANDLE proc=nullptr,send=nullptr,receive=nullptr;
    if(!startImageProcess(app,L"--ocr",language,&proc,&send,&receive))throw VIEW_FAILED;
    AllowSetForegroundWindow(GetProcessId(proc));
    DWORD n=0;
    bool success=WriteFile(send,&req,sizeof(req),&n,nullptr)&&n==sizeof(req);
    CloseHandle(send);CloseHandle(receive);CloseHandle(proc);
    if(!success)throw VIEW_FAILED;
}
} // namespace view
