#pragma once
// A repeat keeps geometry only. A desktop change invalidates it even when
// two different arrangements have exactly the same virtual bounding box.
typedef struct { HMONITOR handle; MONITORINFOEXW info; } CaptureDisplay;
static CaptureDisplay selectedDisplay,regionDisplay;
static WCHAR latestShot[MAX_PATH];

static RECT virtualDesktop(void){
    int x=GetSystemMetrics(SM_XVIRTUALSCREEN),y=GetSystemMetrics(SM_YVIRTUALSCREEN);
    return (RECT){x,y,x+GetSystemMetrics(SM_CXVIRTUALSCREEN),y+GetSystemMetrics(SM_CYVIRTUALSCREEN)};
}
static BOOL displayInfo(HMONITOR h,CaptureDisplay *d){
    *d=(CaptureDisplay){.handle=h,.info.cbSize=sizeof(d->info)};
    return h&&GetMonitorInfoW(h,(MONITORINFO*)&d->info);
}
static BOOL displayMatches(const CaptureDisplay *saved){
    CaptureDisplay now;
    return displayInfo(saved->handle,&now)&&EqualRect(&saved->info.rcMonitor,&now.info.rcMonitor)&&
        !lstrcmpW(saved->info.szDevice,now.info.szDevice);
}
static BOOL validRegion(RECT desktop,RECT local){
    return local.left>=0&&local.top>=0&&local.right-local.left>=3&&local.bottom-local.top>=3&&
        local.right<=desktop.right-desktop.left&&local.bottom<=desktop.bottom-desktop.top;
}
static void rememberRegion(RECT local,RECT desktop){
    lastDesktop=desktop;lastRegion=local;
    OffsetRect(&local,desktop.left,desktop.top);
    if(!displayInfo(MonitorFromRect(&local,MONITOR_DEFAULTTONULL),&regionDisplay))SetRectEmpty(&lastRegion);
}
static BOOL canRepeat(void){
    RECT desktop=virtualDesktop();
    return EqualRect(&lastDesktop,&desktop)&&validRegion(desktop,lastRegion)&&displayMatches(&regionDisplay);
}
static BOOL fillCaptureTarget(Session *s,UINT cmd){
    if(cmd==SY_OCR){
        StringCchCopyW(s->file,ARRAYSIZE(s->file),latestShot);
        return TRUE;
    }
    RECT desktop=frameDesktop(),r=lastRegion;
    if(cmd==CHOOSE_MONITOR){
        if(!displayMatches(&selectedDisplay))return FALSE;
        r=selectedDisplay.info.rcMonitor;OffsetRect(&r,-desktop.left,-desktop.top);
    }else if(cmd==SY_REPEAT){
        if(!canRepeat())return FALSE;
    }else return TRUE;
    if(!validRegion(desktop,r))return FALSE;
    s->x=r.left;s->y=r.top;s->w=r.right-r.left;s->h=r.bottom-r.top;
    return TRUE;
}
