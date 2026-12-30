// Window geometry for Preview's composited desktop capture.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <dwmapi.h>
#include <stdint.h>

namespace preview_window {
struct Source {
    int x,y,w,h;
    DWORD pid;
};
static_assert(sizeof(Source)==20);
static bool frame(HWND window,RECT &bounds){
    if(SUCCEEDED(DwmGetWindowAttribute(window,DWMWA_EXTENDED_FRAME_BOUNDS,&bounds,sizeof bounds))&&
       bounds.left<bounds.right&&bounds.top<bounds.bottom)return true;
    if(!GetWindowRect(window,&bounds))return false;
    if(IsZoomed(window)){
        MONITORINFO monitor{};monitor.cbSize=sizeof(monitor);
        if(!GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&monitor))return false;
        RECT clipped{};
        if(!IntersectRect(&clipped,&bounds,&monitor.rcWork))return false;
        bounds=clipped;
    }
    return bounds.left<bounds.right&&bounds.top<bounds.bottom;
}
static bool clip(const RECT &bounds,const RECT &desktop,DWORD pid,Source &result){
    RECT area{};
    if(!pid||!IntersectRect(&area,&bounds,&desktop))return false;
    int64_t w=int64_t(area.right)-area.left,h=int64_t(area.bottom)-area.top;
    if(w<=0||h<=0||w>INT32_MAX||h>INT32_MAX)return false;
    result={area.left,area.top,int(w),int(h),pid};return true;
}
}
extern "C" __declspec(dllexport) int screenWindowSource(HWND window,preview_window::Source *source){
    if(!source)return 1;
    *source={};
    DWORD pid=0,cloaked=0;
    if(!window||!IsWindowVisible(window)||IsIconic(window)||!GetWindowThreadProcessId(window,&pid)||
       (SUCCEEDED(DwmGetWindowAttribute(window,DWMWA_CLOAKED,&cloaked,sizeof cloaked))&&cloaked))return 3;
    RECT bounds{};
    if(!preview_window::frame(window,bounds))return 3;
    int x=GetSystemMetrics(SM_XVIRTUALSCREEN),y=GetSystemMetrics(SM_YVIRTUALSCREEN);
    int w=GetSystemMetrics(SM_CXVIRTUALSCREEN),h=GetSystemMetrics(SM_CYVIRTUALSCREEN);
    if(w<=0||h<=0||int64_t(x)+w>INT32_MAX||int64_t(y)+h>INT32_MAX)return 3;
    return preview_window::clip(bounds,{x,y,x+w,y+h},pid,*source)?0:3;
}
