#pragma once
// Allocate the monitor list only while the user is choosing a display.
typedef struct { CaptureDisplay items[32]; int count; } DisplayList;
static BOOL CALLBACK collectDisplay(HMONITOR h,HDC dc,LPRECT rect,LPARAM user){
    (void)dc;(void)rect;
    DisplayList *list=(DisplayList*)user;
    if(list->count<(int)ARRAYSIZE(list->items)&&displayInfo(h,&list->items[list->count]))list->count++;
    return TRUE;
}
static BOOL captureChoice(HWND owner,BOOL monitors){
    DisplayList list={0};
    if(monitors&&(!EnumDisplayMonitors(NULL,NULL,collectDisplay,(LPARAM)&list)||!list.count)){
        report(owner,captureLabel(DISPLAY_CHANGED));return FALSE;
    }
    int count=monitors?list.count:11;
    HMENU menu=CreatePopupMenu();
    if(!menu)return FALSE;
    WCHAR names[32][96];Entry choices[32];
    for(int i=0;i<count;i++){
        if(monitors){
            MONITORINFOEXW *m=&list.items[i].info;
            RECT r=m->rcMonitor;
            StringCchPrintfW(names[i],96,L"%s%s   %ld × %ld   (%ld, %ld)",
                m->dwFlags&MONITORINFOF_PRIMARY?L"★  ":L"",!wcsncmp(m->szDevice,L"\\\\.\\",4)?m->szDevice+4:m->szDevice,
                r.right-r.left,r.bottom-r.top,r.left,r.top);
        }else{
            LPCWSTR mark=i==cfg.captureDelay?L"✓  ":L"";
            if(i)StringCchPrintfW(names[i],96,L"%s%d %s",mark,i,currentLanguage==0?L"с":currentLanguage==5?L"秒":L"s");
            else StringCchPrintfW(names[i],96,L"%s%s",mark,captureLabel(NO_DELAY));
        }
        choices[i]=(Entry){4500u+i,monitors?3:4,0,names[i]};
        AppendMenuW(menu,MF_OWNERDRAW,choices[i].id,(LPCWSTR)&choices[i]);
    }
    POINT pt={0};GetCursorPos(&pt);setup(pt);
    UINT result=trackSheet(menu,SHEET_FILE,NULL,owner,pt);
    DestroyMenu(menu);releaseStyle();
    if(result<4500||result>=4500u+count)return FALSE;
    int i=(int)result-4500;
    if(monitors){selectedDisplay=list.items[i];return TRUE;}
    Settings next=cfg;next.captureDelay=i;
    if(!storePrefs(&next)){report(owner,T(206));return FALSE;}
    cfg.captureDelay=i;
    if(mainWnd)ui.edit.captureDelay=i;
    return TRUE;
}

static struct {
    HWND badge;
    ULONGLONG deadline;
    BOOL escape;
    int seconds;
} countdown;
static void cancelShot(HWND owner){
    KillTimer(owner,CAPTURE);
    delayedAction=0;
    if(countdown.escape)UnregisterHotKey(owner,COUNTDOWN_KEY);
    if(countdown.badge)DestroyWindow(countdown.badge);
    ZeroMemory(&countdown,sizeof(countdown));
}
static void showCountdown(int remaining){
    if(countdown.seconds==remaining)return;
    countdown.seconds=remaining;
    WCHAR text[64];
    StringCchPrintfW(text,64,L"ShareY   ·   %d%s",remaining,countdown.escape?L"   ·   Esc":L"");
    if(countdown.badge)SetWindowTextW(countdown.badge,text);
}
static void scheduleShot(HWND owner,UINT cmd){
    int seconds=cmd==SY_OCR?0:syCaptureDelay(cfg.captureDelay);
    delayedAction=cmd;
    if(!seconds){
        if(!PostMessageW(owner,WM_TIMER,CAPTURE,0)){delayedAction=0;report(owner,T(68));}
        return;
    }
    countdown.deadline=GetTickCount64()+seconds*1000;
    if(testing)return;
    countdown.escape=RegisterHotKey(owner,COUNTDOWN_KEY,MOD_NOREPEAT,VK_ESCAPE);
    POINT p={0};GetCursorPos(&p);
    MONITORINFO m={.cbSize=sizeof(m)};
    GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&m);
    int x=(m.rcWork.left+m.rcWork.right)/2;
    countdown.badge=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"",
        WS_POPUP|SS_CENTER|SS_CENTERIMAGE|WS_BORDER,x-100,m.rcWork.top+20,200,38,NULL,NULL,inst,NULL);
    showCountdown(seconds);
    if(countdown.badge)ShowWindow(countdown.badge,SW_SHOWNOACTIVATE);
    if(!SetTimer(owner,CAPTURE,100,NULL)){cancelShot(owner);report(owner,T(68));}
}
static BOOL tickCountdown(HWND owner){
    ULONGLONG now=GetTickCount64();
    if(countdown.deadline>now){
        showCountdown((int)((countdown.deadline-now+999)/1000));return TRUE;
    }
    if(countdown.deadline){
        // Remove the badge before reading the desktop, including on fast warm captures.
        UINT cmd=delayedAction;
        cancelShot(owner);delayedAction=cmd;
        if(!SetTimer(owner,CAPTURE,80,NULL)){cancelShot(owner);report(owner,T(68));}
        return TRUE;
    }
    return FALSE;
}
