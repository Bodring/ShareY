#pragma once
// Inserted after pickPx() in the Preview build. The preview follows the mouse
// on the window thread. Only an explicit confirmation reads synchronously.
enum { PV_PICK_TIMER=0x6B17, PV_PICK_READY=WM_APP+0x66a };
typedef struct {
    HWND window;
    POINT point;
    LONG token;
} PVPickRead;
// The panel is measured when opened or moved between monitors. Its drawing
// code is included after the common native fonts and capture panel palette.
static void pvPickMeasure(HWND w,UINT dpi,RECT bounds);
static void pvPickRelease(void);
static void paintPicker(HWND w);
static struct {
    HMONITOR monitor;
    RECT bounds;
    POINT point,requested;
    BOOL placed,above,reading;
    LONG token;
    ULONGLONG lastRead;
    SIZE size;
    RECT value,hint,swatch;
    HFONT caption;
    int radius,cut,tracking;
    COLORREF face,ink,muted,edge;
    HDC buffer;
    HBITMAP page;
    HGDIOBJ previous;
} pvPick;
static volatile LONG pvPickSerial;
static COLORREF pvPickReadPixel(POINT pt){
#ifdef PREVIEW_PICK_TEST
    return testReadPixel(pt);
#else
    HDC screen=GetDC(NULL);
    if(!screen)return CLR_INVALID;
    COLORREF c=GetPixel(screen,pt.x,pt.y);
    ReleaseDC(NULL,screen);
    return c;
#endif
}
static void CALLBACK pvPickWorker(PTP_CALLBACK_INSTANCE unused,void *data){
    (void)unused;
    PVPickRead job=*(PVPickRead*)data;
    HeapFree(GetProcessHeap(),0,data);
    if(InterlockedCompareExchange(&pvPickSerial,0,0)!=job.token)return;
    COLORREF sample=pvPickReadPixel(job.point);
    // No UI pointers cross threads. A closed picker invalidates the token.
    if(InterlockedCompareExchange(&pvPickSerial,0,0)==job.token)
        PostMessageW(job.window,PV_PICK_READY,(WPARAM)(DWORD)job.token,(LPARAM)sample);
}
static void pvPickRequest(HWND w){
    if(pvPick.reading||!pvPick.placed||colorPick.hwnd!=w)return;
    ULONGLONG now=GetTickCount64();
    BOOL same=pvPick.point.x==pvPick.requested.x&&pvPick.point.y==pvPick.requested.y;
    if(pvPick.lastRead&&now-pvPick.lastRead<(same?96u:12u))return;
    pvPick.lastRead=now;
    PVPickRead *job=HeapAlloc(GetProcessHeap(),0,sizeof(*job));
    if(!job)return;
    pvPick.requested=pvPick.point;
    pvPick.token=InterlockedIncrement(&pvPickSerial);
    *job=(PVPickRead){w,pvPick.point,pvPick.token};
    // A single outstanding read, even when the compositor takes several frames.
    pvPick.reading=TrySubmitThreadpoolCallback(pvPickWorker,job,NULL);
    if(!pvPick.reading)HeapFree(GetProcessHeap(),0,job);
}
static void pvPickReady(HWND w,WPARAM token,COLORREF color){
    if(w!=colorPick.hwnd||!pvPick.reading||(DWORD)token!=(DWORD)pvPick.token)return;
    pvPick.reading=FALSE;
    if(colorPick.color!=color){
        colorPick.color=color;
        InvalidateRect(w,NULL,FALSE);
        UpdateWindow(w);
    }
    pvPickRequest(w);
}
static RECT pvPickPlacement(POINT p,RECT bounds,SIZE size,UINT dpiNow,BOOL *above){
    int rw=bounds.right-bounds.left,rh=bounds.bottom-bounds.top;
    int width=min(rw,size.cx),height=min(rh,size.cy);
    int gap=min(MulDiv(24,(int)dpiNow,96),max(1,rh/2-height));
    // Slide horizontally along the screen edge rather than flipping an entire
    // label width. Hysteresis prevents jitter at the vertical turning point.
    int x=max(bounds.left,min(p.x+gap,bounds.right-width));
    int below=bounds.bottom-p.y-height-gap,aboveRoom=p.y-bounds.top-height-gap;
    if(below<0&&aboveRoom>=0)*above=TRUE;
    if(aboveRoom<0||below>=MulDiv(12,(int)dpiNow,96))*above=FALSE;
    int y=*above?p.y-height-gap:p.y+gap;
    y=max(bounds.top,min(y,bounds.bottom-height));
    if(p.y>=y&&p.y<y+height&&p.x>=x&&p.x<x+width&&p.x-width-gap>=bounds.left)x=p.x-gap-width;
    return (RECT){x,y,x+width,y+height};
}
static void pvPickPosition(HWND w,POINT pt,HMONITOR screen,RECT bounds,UINT density){
    BOOL dpiChanged=colorPick.dpi!=density;
    BOOL switched=screen!=pvPick.monitor||!EqualRect(&bounds,&pvPick.bounds);
    if(!pvPick.placed||switched||dpiChanged||pt.x!=pvPick.point.x||pt.y!=pvPick.point.y){
        BOOL resize=!pvPick.placed||switched||dpiChanged;
        if(resize){
            colorPick.dpi=density;
            pvPickMeasure(w,density,bounds);
            pvPick.above=FALSE;
        }
        RECT r=pvPickPlacement(pt,bounds,pvPick.size,density,&pvPick.above);
        UINT flags=SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_NOZORDER;
        if(!resize)flags|=SWP_NOSIZE;
        pvPick.point=pt;pvPick.monitor=screen;pvPick.bounds=bounds;
        pvPick.placed=SetWindowPos(w,NULL,r.left,r.top,r.right-r.left,r.bottom-r.top,flags);
        if(resize)InvalidateRect(w,NULL,FALSE);
    }
}
static BOOL pvPickFollow(HWND w,POINT *actual){
    if(testing||w!=colorPick.hwnd)return FALSE;
    POINT pt;
#ifdef PREVIEW_PICK_TEST
    pt=testCursorPoint;
    pvPickPosition(w,pt,(HMONITOR)1,(RECT){0,0,1920,1080},96);
#else
    if(!GetCursorPos(&pt))return FALSE;
    HMONITOR display=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
    if(!display)return FALSE;
    RECT bounds=pvPick.bounds;
    UINT dx=colorPick.dpi,dy=96;
    if(!pvPick.placed||display!=pvPick.monitor){
        MONITORINFO mi={.cbSize=sizeof(mi)};
        if(!GetMonitorInfoW(display,&mi))return FALSE;
        bounds=mi.rcMonitor;
        if(FAILED(GetDpiForMonitor(display,MDT_EFFECTIVE_DPI,&dx,&dy))||!dx)dx=96;
    }
    pvPickPosition(w,pt,display,bounds,dx);
#endif
    if(actual)*actual=pt;
    return pvPick.placed;
}
static void updatePicker(HWND w){
    if(pvPickFollow(w,NULL))pvPickRequest(w);
}
static COLORREF pvPickConfirm(HWND w){
    // The color shown while moving may be one GPU read behind. Always sample
    // the actual pointer location for Enter or the release, never the cache.
    POINT pt;
    if(!pvPickFollow(w,&pt))return CLR_INVALID;
    return pvPickReadPixel(pt);
}
static void pvPickStart(HWND w){
    ZeroMemory(&pvPick,sizeof(pvPick));colorPick.color=CLR_INVALID;
    colorPick.hwnd=w;
    updatePicker(w);
    SetTimer(w,PV_PICK_TIMER,15,NULL);
}
static void pvPickStop(HWND w){
    KillTimer(w,PV_PICK_TIMER);
    InterlockedIncrement(&pvPickSerial);
    pvPickRelease();
    ZeroMemory(&pvPick,sizeof(pvPick));
}
