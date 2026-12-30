// Windows x64. Synchronous SDR capture with optional HDR correction. No worker
// threads, clipboard, file I/O or persistent GDI handles in this module.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdint.h>
#include "DisplayColor.h"
#include "../shared/ScreenFrame.h"

namespace sdr {
struct Box { int x,y,w,h; };
static_assert(sizeof(Box)==16);
enum Status { Ok, Invalid, Changed, Unavailable };

static bool valid(Box a){
    return a.w>0&&a.h>0&&int64_t(a.x)+a.w<=INT32_MAX&&int64_t(a.y)+a.h<=INT32_MAX;
}
static bool inside(Box a,Box b){
    return valid(a)&&valid(b)&&a.x>=b.x&&a.y>=b.y&&a.x+a.w<=b.x+b.w&&a.y+a.h<=b.y+b.h;
}
static bool same(Box a,Box b){
    return a.x==b.x&&a.y==b.y&&a.w==b.w&&a.h==b.h;
}
static Box desktop(){
    return {GetSystemMetrics(SM_XVIRTUALSCREEN),GetSystemMetrics(SM_YVIRTUALSCREEN),
            GetSystemMetrics(SM_CXVIRTUALSCREEN),GetSystemMetrics(SM_CYVIRTUALSCREEN)};
}

enum Mode { Auto, AlwaysCheck, Disabled };
static Mode displayRule(ULONGLONG key,const WCHAR *rules,int length,Mode fallback){
    if(!key||!rules||length<=0||length>12*19||length%19)return fallback;
    constexpr WCHAR hex[]=L"0123456789ABCDEF";
    for(int i=0;i<length;i+=19){
        const WCHAR *r=rules+i;
        if(r[16]!=L':'||r[18]!=L','||r[17]<L'0'||r[17]>L'2')continue;
        int digit=0;
        while(digit<16&&r[digit]==hex[(key>>(60-4*digit))&15])digit++;
        if(digit==16)return Mode(r[17]-L'0');
    }
    return fallback;
}
// An unknown configuration, a configuration change or an ambiguous legacy
// color flag must still go through the existing HDR-aware camera.
template<class ReadColor,class ReadKey>
static bool needsHdr(Box area,Mode mode,const WCHAR *rules,int length,
                     const DISPLAYCONFIG_PATH_INFO *paths,UINT n,
                     const DISPLAYCONFIG_MODE_INFO *modes,UINT m,
                     ReadColor color,ReadKey key){
    if(!valid(area))return true;
    UINT hits=0,last=0;
    for(UINT i=0;i<n;i++){
        auto k=paths[i].sourceInfo.modeInfoIdx;
        if(k>=m||modes[k].infoType!=DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE)return true;
        const auto& d=modes[k].sourceMode;
        int64_t x=d.position.x,y=d.position.y;
        if(!d.width||!d.height)return true;
        if(x<area.x+area.w&&y<area.y+area.h&&x+d.width>area.x&&y+d.height>area.y){
            hits++;last=i;
        }
    }
    if(!hits)return true;
    if(hits==1){
        auto target=paths[last].targetInfo;
        if(length)mode=displayRule(key(target),rules,length,mode);
        return mode==AlwaysCheck||(mode==Auto&&color(target)!=ColorSDR);
    }
    // A mixed desktop is a single exposure. Per-display overrides apply
    // only to one unambiguous target, as on the settings page.
    if(mode==AlwaysCheck)return true;
    for(UINT i=0;i<n;i++)if(color(paths[i].targetInfo)!=ColorSDR)return true;
    return false;
}
static ULONGLONG targetKey(DISPLAYCONFIG_PATH_TARGET_INFO t){
    DISPLAYCONFIG_TARGET_DEVICE_NAME name{};
    name.header={DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME,sizeof(name),t.adapterId,t.id};
    return DisplayConfigGetDeviceInfo(&name.header)?0:hdrDisplayHash(name.monitorDevicePath);
}

struct ScreenDC {
    HDC dc=GetDC(nullptr);
    ~ScreenDC(){if(dc)ReleaseDC(nullptr,dc);}
};
struct View {
    void *ptr;
    ~View(){if(ptr)UnmapViewOfFile(ptr);}
};
struct Surface {
    HDC dc;
    HBITMAP dib=nullptr;
    HGDIOBJ old=nullptr;
    explicit Surface(HDC source):dc(CreateCompatibleDC(source)){}
    ~Surface(){
        if(old&&old!=HGDI_ERROR)SelectObject(dc,old);
        if(dc)DeleteDC(dc);
        if(dib)DeleteObject(dib);
    }
    uint32_t *select(Box a,HANDLE section){
        if(!dc||dib||!syScreenFrameBytes(a.w,a.h))return nullptr;
        BITMAPINFO bi{};
        auto& h=bi.bmiHeader;
        h.biSize=sizeof(h);h.biWidth=a.w;h.biHeight=-a.h;
        h.biPlanes=1;h.biBitCount=32;h.biCompression=BI_RGB;
        void *bits=nullptr;
        dib=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,section,0);
        if(!dib||!bits)return nullptr;
        old=SelectObject(dc,dib);
        return old&&old!=HGDI_ERROR?static_cast<uint32_t*>(bits):nullptr;
    }
};
static void drawPointer(HDC dc,Box area,HICON icon,POINT point){
    ICONINFO info{};
    if(!icon||!GetIconInfo(icon,&info))return;
    // Use the cursor's actual size, hotspot and virtual-desktop position.
    // GDI clips partial cursors at the edges, including negative coordinates.
    int64_t x=int64_t(point.x)-area.x-info.xHotspot,y=int64_t(point.y)-area.y-info.yHotspot;
    if(x>=INT32_MIN&&y>=INT32_MIN&&x<area.w&&y<area.h)
        DrawIconEx(dc,int(x),int(y),icon,0,0,0,nullptr,DI_NORMAL);
    if(info.hbmMask)DeleteObject(info.hbmMask);
    if(info.hbmColor)DeleteObject(info.hbmColor);
}
static void pointer(HDC dc,Box area){
    CURSORINFO ci{};ci.cbSize=sizeof(ci);
    if(!GetCursorInfo(&ci)||ci.flags!=CURSOR_SHOWING)return;
    HICON icon=CopyIcon(ci.hCursor);
    if(icon){drawPointer(dc,area,icon,ci.ptScreenPos);DestroyIcon(icon);}
}
// With the editor's section the caller receives a view independent of
// the DIB. Private captures keep the DIB itself, avoiding a second mapping
// and page faults when the encoder first reads the pixels.
struct Frame {
    void *pixels;
    HBITMAP bitmap;
    void release(){
        if(bitmap)DeleteObject(bitmap);
        else if(pixels)UnmapViewOfFile(pixels);
        *this={};
    }
};
static_assert(sizeof(Frame)==16);
template<class Overlay>
static int readFrame(HDC source,Box area,HANDLE shared,DWORD operation,Overlay overlay,Frame *out){
    if(!out)return Invalid;
    *out={};
    DWORD bytes=syScreenFrameBytes(area.w,area.h);
    if(!source||!valid(area)||!bytes)return Invalid;
    View view{shared?MapViewOfFile(shared,FILE_MAP_WRITE,0,0,bytes):nullptr};
    if(shared&&!view.ptr)return Unavailable;
    Surface dest(source);
    auto pixels=dest.select(area,shared);
    if(!pixels||!BitBlt(dest.dc,0,0,area.w,area.h,source,area.x,area.y,operation))return Unavailable;
    overlay(dest.dc,area,pixels);
    if(!GdiFlush())return Unavailable;
    // GDI leaves the high byte undefined. Mark even black pixels opaque for
    // Skia subsets, DIB consumers and alpha-preserving export.
    for(DWORD i=0;i<bytes/4;i++)pixels[i]|=0xff000000u;
    if(shared){
        out->pixels=view.ptr;view.ptr=nullptr;
    }else{
        out->pixels=pixels;out->bitmap=dest.dib;dest.dib=nullptr;
    }
    return Ok;
}
}

#include "HdrCapture.h"

#define API extern "C" __declspec(dllexport)
using namespace sdr;
// Ask a cooperating window to paint into a scaled DC. Some renderers ignore
// the transform. In that case keep the original and never label a resize HiDPI.
static bool matchesRedraw(const uint32_t *base,const uint32_t *dense,int w,int h){
    if(!base||!dense||w<1||h<1)return false;
    int samples=0,miss=0,details=0;
    int step=1+(w>h?w:h)/512;
    for(int y=0;y<h;y+=step)for(int x=0;x<w;x+=step){
        uint32_t a=base[y*w+x];
        auto p=dense+4*y*w+2*x;
        int error=0;
        for(int k=0;k<24;k+=8){
            int c=((p[0]>>k&255)+(p[1]>>k&255)+(p[2*w]>>k&255)+(p[2*w+1]>>k&255))/4;
            int d=c-int(a>>k&255);
            error+=d<0?-d:d;
        }
        samples++;miss+=error>90;
        details+=((p[0]^p[1])|(p[0]^p[2*w])|(p[0]^p[2*w+1]))&0xffffff?1:0;
    }
    return miss*20<samples&&details>8;
}
// Normalize the otherwise undefined high bytes and reject flat captures.
static bool opaqueWindow(uint32_t *p,int count){
    const uint32_t first=p[0]|0xff000000u;
    uint32_t different=0;
    for(int i=0;i<count;i++){
        p[i]|=0xff000000u;
        different|=p[i]^first;
    }
    return different!=0;
}
API int windowRedraw(HWND window,const Box *request,int scale,const uint32_t *base,Frame *out){
    if(!out)return Invalid;
    *out={};
    if(!request||!valid(*request)||(scale!=1&&scale!=2))return Invalid;
    Box a=*request;
    if(!syScreenFrameBytes(a.w,a.h)||IsIconic(window)||!IsWindowVisible(window)||IsHungAppWindow(window))return Unavailable;
    RECT r{};
    if(!GetWindowRect(window,&r)||!same(a,{r.left,r.top,r.right-r.left,r.bottom-r.top}))return Changed;
    if(scale==2){
        if(!base||GetDpiForWindow(window)>96||IsZoomed(window)||
           (a.w>a.h?a.w:a.h)>2560||(a.w<a.h?a.w:a.h)>1440)return Unavailable;
        MONITORINFO info{sizeof(info),{},{},0};
        if(!GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONULL),&info)||
           !inside(a,{info.rcMonitor.left,info.rcMonitor.top,info.rcMonitor.right-info.rcMonitor.left,info.rcMonitor.bottom-info.rcMonitor.top}))return Unavailable;
    }
    Surface target(nullptr);
    Box area={0,0,a.w*scale,a.h*scale};
    auto p=target.select(area,nullptr);if(!p)return Unavailable;
    if(scale==2&&(!SetMapMode(target.dc,MM_ANISOTROPIC)||!SetWindowExtEx(target.dc,a.w,a.h,nullptr)||
       !SetViewportExtEx(target.dc,area.w,area.h,nullptr)))return Unavailable;
    // PW_RENDERFULLCONTENT may return success after drawing only the
    // unscaled top-left quarter. Detect holes even on an all-black background.
    constexpr uint32_t sentinel=0x592857a3u;
    if(scale==2)for(int i=0;i<area.w*area.h;i++)p[i]=sentinel;
    if(!PrintWindow(window,target.dc,2)||!GdiFlush())return Unavailable;
    RECT now{};
    if(!GetWindowRect(window,&now)||!EqualRect(&r,&now))return Changed;
    if(scale==1){
        if(!opaqueWindow(p,area.w*area.h))return Unavailable;
    }else{
        int untouched=0;
        bool painted=false;
        for(int i=0;i<area.w*area.h;i++){
            if(p[i]==sentinel){
                if(++untouched>area.w*area.h/100)return Unavailable;
                p[i]=base[(i/area.w/2)*a.w+(i%area.w)/2];
            }
            p[i]|=0xff000000u;
            if(p[i]!=p[0])painted=true;
        }
        if(!painted||!matchesRedraw(base,p,a.w,a.h))return Unavailable;
    }
    out->pixels=p;out->bitmap=target.dib;target.dib=nullptr;
    return Ok;
}
API int screenBounds(int active,Box *out){
    if(!out)return Invalid;
    Box all=desktop();
    if(!valid(all))return Unavailable;
    if(!active){*out=all;return Ok;}
    POINT point;
    MONITORINFO info{};info.cbSize=sizeof(info);
    if(!GetCursorPos(&point)||!GetMonitorInfoW(MonitorFromPoint(point,MONITOR_DEFAULTTONULL),&info))
        return Unavailable;
    RECT r=info.rcMonitor;
    if(r.left<all.x||r.top<all.y||r.right>all.x+all.w||r.bottom>all.y+all.h||
       r.left>=r.right||r.top>=r.bottom)return Changed;
    if(GetSystemMetrics(SM_CMONITORS)>1&&same(all,{r.left,r.top,r.right-r.left,r.bottom-r.top}))return Changed;
    *out={r.left,r.top,r.right-r.left,r.bottom-r.top};
    return Ok;
}
API int screenNeedsHdr(const Box *area,int force,const WCHAR *rules,int length){
    if(!area||(force&&!length)||length<0||length>228)return 1;
    UINT32 n=0,m=0;
    if(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&n,&m)||!n||n>64||!m||m>256)return 1;
    DISPLAYCONFIG_PATH_INFO paths[64];
    DISPLAYCONFIG_MODE_INFO modes[256];
    if(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&n,paths,&m,modes,nullptr)||n>64||m>256)return 1;
    return needsHdr(*area,force?AlwaysCheck:Auto,rules,length,paths,n,modes,m,displayColor,targetKey);
}
static int grab(const Box *request,int full,int cursor,HANDLE section,Frame *frame,hdr::Stats *stats){
    if(!frame)return Invalid;
    *frame={};
    if(!request||!valid(*request)||!syScreenFrameBytes(request->w,request->h))return Invalid;
    Box all=desktop(),area=*request;
    if(!inside(area,all)||(full&&!same(area,all)))return Changed;
    ScreenDC screen;
    if(!screen.dc)return Unavailable;
    auto capture=[&](hdr::Session *session){
        return readFrame(screen.dc,area,section,SRCCOPY|CAPTUREBLT,
            [&](HDC dc,Box rect,uint32_t *pixels){
                if(session){
                    if(GdiFlush())session->apply(rect,pixels);
                    else stats->failure(E_FAIL);
                }
                if(cursor)pointer(dc,rect);
            },frame);
    };
    int status;
    if(stats){
        hdr::Session session(area,*stats);
        status=capture(&session);
    }else status=capture(nullptr);
    if(status==Ok&&!same(all,desktop())){
        frame->release();return Changed;
    }
    return status;
}
API int screenGrab(const Box *request,int full,int cursor,HANDLE section,Frame *frame){
    return grab(request,full,cursor,section,frame,nullptr);
}
API int screenGrabHdr(const Box *request,int full,int cursor,HANDLE section,Frame *frame,hdr::Stats *stats){
    if(!stats){if(frame)*frame={};return Invalid;}
    *stats={};
    return grab(request,full,cursor,section,frame,stats);
}
