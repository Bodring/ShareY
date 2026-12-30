#pragma once
// A single unobtrusive result window. It has no ownership of the screenshot
// or clipboard and its clock can be paused without changing either of theirs.
static struct {
    HWND w; WCHAR title[256],detail[384]; RECT action,close;
    int dpi,page; BOOL warning,over; ULONGLONG due,left;
} toast;
static int toastPx(int n){return MulDiv(n,toast.dpi,96);}
static void closeFeedback(void){if(toast.w)DestroyWindow(toast.w);}
static void refreshFeedback(void){if(toast.w)InvalidateRect(toast.w,NULL,FALSE);}
static void toastResume(void){
    if(toast.over||!toast.w)return;
    toast.due=GetTickCount64()+toast.left;
    if(!SetTimer(toast.w,1,(UINT)toast.left,NULL))closeFeedback();
}
static void toastText(HDC dc,RECT box,LPCWSTR text,int size,int weight,COLORREF ink,UINT align){
    HFONT f=weight>=FW_SEMIBOLD?headingFontPx(&cfg,toastPx(size)):
        appFontPx(toastPx(size),FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);
    HGDIOBJ old=SelectObject(dc,f);SetTextColor(dc,ink);
    DrawTextW(dc,text,-1,&box,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
    SelectObject(dc,old);DeleteObject(f);
}
static void toastPaint(HWND w,HDC dc){
    RECT r;GetClientRect(w,&r);
    SurfaceStyle p=detachedSurfaceStyle(&cfg);
    HBRUSH b=GetStockObject(DC_BRUSH);
    SetDCBrushColor(dc,p.edge);FillRect(dc,&r,b);InflateRect(&r,-1,-1);
    SetDCBrushColor(dc,p.fill);FillRect(dc,&r,b);SetBkMode(dc,TRANSPARENT);
    int mid=(r.bottom+1)/2,n=min(128,toastPx(18)),pad=toastPx(12);
    COLORREF ink=readableAccent(p.accent,p.fill);
    toast.close=(RECT){r.right-toastPx(36),0,r.right,r.bottom};
    toast.action=(RECT){toast.close.left-(toast.page>=0?toastPx(78):0),0,toast.close.left,r.bottom};
    RECT mark={pad,0,pad+n,r.bottom};
    if(toast.warning||!utilityIcon(dc,L"common/check",pad,mid-n/2,n,ink))
        toastText(dc,mark,toast.warning?L"!":L"✓",17,FW_BOLD,ink,DT_CENTER);
    RECT label={mark.right+pad,toast.detail[0]?mid-toastPx(21):0,toast.action.left-6,toast.detail[0]?mid:r.bottom};
    toastText(dc,label,toast.title,14,FW_SEMIBOLD,p.fg,DT_LEFT);
    if(toast.detail[0]){
        label.top=mid;label.bottom=mid+toastPx(21);
        toastText(dc,label,toast.detail,12,FW_NORMAL,p.dim,DT_LEFT);
    }
    if(toast.page>=0)toastText(dc,toast.action,noticeWord(NT_OPEN),13,FW_SEMIBOLD,ink,DT_CENTER);
    if(!utilityIcon(dc,L"common/close",toast.close.left+(toastPx(36)-n)/2,mid-n/2,n,p.ink))
        toastText(dc,toast.close,L"×",18,FW_NORMAL,p.fg,DT_CENTER);
}
static LRESULT CALLBACK toastProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    switch(msg){
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);toastPaint(w,dc);EndPaint(w,&ps);return 0;
    }
    case WM_MOUSEMOVE:{
        if(!toast.over){
            TRACKMOUSEEVENT e={sizeof(e),TME_LEAVE,w,0};
            if(TrackMouseEvent(&e)){
                toast.over=TRUE;ULONGLONG now=GetTickCount64();
                toast.left=toast.due>now?toast.due-now:1;KillTimer(w,1);
            }
        }
        POINT p={GET_X_LPARAM(b),GET_Y_LPARAM(b)};
        if(PtInRect(&toast.action,p)||PtInRect(&toast.close,p))SetCursor(LoadCursorW(NULL,IDC_HAND));
        return 0;
    }
    case WM_MOUSELEAVE:if(toast.over){toast.over=FALSE;toastResume();}return 0;
    case WM_TIMER:if(!toast.over&&GetTickCount64()>=toast.due)DestroyWindow(w);return 0;
    case WM_LBUTTONUP:{
        POINT p={GET_X_LPARAM(b),GET_Y_LPARAM(b)};
        int target=PtInRect(&toast.action,p)?toast.page:-1;
        if(target>=0||PtInRect(&toast.close,p))DestroyWindow(w);
        if(target>=0&&(!mainWnd||saveChanged()))showNative(target);
        return 0;
    }
    case WM_NCDESTROY:if(toast.w==w)ZeroMemory(&toast,sizeof(toast));break;
    }
    return DefWindowProcW(w,msg,a,b);
}
static void feedback(LPCWSTR title,LPCWSTR detail,int page,BOOL warning){
    if(!title||!title[0]||!trayWnd)return;
    closeFeedback();
    WNDCLASSW wc={.hInstance=inst,.lpfnWndProc=toastProc,.lpszClassName=L"ShareY_Result",
                  .hCursor=LoadCursorW(NULL,IDC_ARROW)};
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
    POINT mouse={0};if(!testing)GetCursorPos(&mouse);
    HMONITOR mon=MonitorFromPoint(mouse,MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi={.cbSize=sizeof(mi)};if(!GetMonitorInfoW(mon,&mi))return;
    UINT dx=96,dy=96;if(FAILED(GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&dx,&dy)))dx=96;
    toast.dpi=dx;toast.page=page;toast.warning=warning;
    StringCchCopyW(toast.title,ARRAYSIZE(toast.title),title);
    StringCchCopyW(toast.detail,ARRAYSIZE(toast.detail),detail?detail:L"");
    RECT desk=mi.rcWork;
    int width=min(toastPx(page>=0?438:356),desk.right-desk.left-toastPx(20));
    int height=toastPx(toast.detail[0]?64:50);
    toast.w=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,toast.title,
        WS_POPUP,(desk.left+desk.right-width)/2,desk.bottom-height-toastPx(26),width,height,
        trayWnd,NULL,inst,NULL);
    if(!toast.w)return;
    DWORD round=2;DwmSetWindowAttribute(toast.w,33,&round,sizeof(round));
    SetWindowDisplayAffinity(toast.w,WDA_EXCLUDEFROMCAPTURE);
    if(!testing)ShowWindow(toast.w,SW_SHOWNOACTIVATE);
    toast.left=warning?5900:page>=0?4400:2500;toastResume();
}
