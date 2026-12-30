#pragma once
#include "../shared/ScreenFrame.h"
// A repeat keeps geometry only. A desktop change invalidates it even when
// two different arrangements have exactly the same virtual bounding box.
typedef struct { HMONITOR handle; MONITORINFOEXW info; } CaptureDisplay;
static CaptureDisplay selectedDisplay,regionDisplay,queuedDisplay;
static WCHAR latestShot[MAX_PATH];

static RECT virtualDesktop(void){
    int x=GetSystemMetrics(SM_XVIRTUALSCREEN),y=GetSystemMetrics(SM_YVIRTUALSCREEN);
    return (RECT){x,y,x+GetSystemMetrics(SM_CXVIRTUALSCREEN),y+GetSystemMetrics(SM_CYVIRTUALSCREEN)};
}
static BOOL displayInfo(HMONITOR h,CaptureDisplay *d){
    *d=(CaptureDisplay){.handle=h,.info.cbSize=sizeof(d->info)};
    return h&&GetMonitorInfoW(h,(MONITORINFO*)&d->info);
}
// Snapshot at command dispatch, before any delay, file I/O or worker startup.
// Never turn missing/disconnected monitors into the entire virtual desktop.
static BOOL singleDisplayBounds(RECT desk,RECT area,int count,RECT *relative){
    if(count<1||!syScreenRectBytes(area.left,area.top,area.right,area.bottom)||
       area.left<desk.left||area.top<desk.top||area.right>desk.right||area.bottom>desk.bottom||
       (INT64)area.right-desk.left>LONG_MAX||(INT64)area.bottom-desk.top>LONG_MAX||
       (count>1&&EqualRect(&area,&desk)))return FALSE;
    *relative=(RECT){area.left-desk.left,area.top-desk.top,area.right-desk.left,area.bottom-desk.top};
    return TRUE;
}
static BOOL displayAtPointer(CaptureDisplay *d){
    POINT p;RECT local;
    return GetCursorPos(&p)&&displayInfo(MonitorFromPoint(p,MONITOR_DEFAULTTONULL),d)&&
        PtInRect(&d->info.rcMonitor,p)&&singleDisplayBounds(virtualDesktop(),d->info.rcMonitor,GetSystemMetrics(SM_CMONITORS),&local);
}
static BOOL displayMatches(const CaptureDisplay *saved){
    CaptureDisplay now;
    return displayInfo(saved->handle,&now)&&EqualRect(&saved->info.rcMonitor,&now.info.rcMonitor)&&
        !lstrcmpW(saved->info.szDevice,now.info.szDevice);
}
static BOOL validRegion(RECT desktop,RECT local){
    return local.left>=0&&local.top>=0&&syScreenRectBytes(local.left,local.top,local.right,local.bottom)&&
        local.right-local.left>=3&&local.bottom-local.top>=3&&
        local.right<=(INT64)desktop.right-desktop.left&&local.bottom<=(INT64)desktop.bottom-desktop.top;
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
static UINT captureWorkerCommand(UINT command){
    return command==SY_MONITOR?CHOOSE_MONITOR:command;
}
static BOOL fillCaptureTarget(Session *s,UINT cmd){
    RECT desktop=frameDesktop(),r=lastRegion;
    if(cmd==CHOOSE_MONITOR||cmd==SY_MONITOR){
        if(!displayMatches(&selectedDisplay)||
           !singleDisplayBounds(desktop,selectedDisplay.info.rcMonitor,GetSystemMetrics(SM_CMONITORS),&r))return FALSE;
    }else if(cmd==SY_REPEAT){
        if(!canRepeat())return FALSE;
    }else return TRUE;
    if(!validRegion(desktop,r))return FALSE;
    s->x=r.left;s->y=r.top;s->w=r.right-r.left;s->h=r.bottom-r.top;
    return TRUE;
}

static BOOL monitorFrameMatches(const Session *s,RECT desktop){
    RECT r;
    if(!displayMatches(&selectedDisplay)||
       !singleDisplayBounds(desktop,selectedDisplay.info.rcMonitor,GetSystemMetrics(SM_CMONITORS),&r))return FALSE;
    return r.left==s->x&&r.top==s->y&&r.right-r.left==s->w&&r.bottom-r.top==s->h;
}
