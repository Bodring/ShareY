#pragma once
#include "CaptionAxis.h"
// A passive, per-monitor badge. Keep countdown ownership, hotkey registration,
// timing and capture ordering in CaptureMenu.h.
static SIZE pvTimerText(HDC dc,LPCWSTR text,HFONT font){
    SIZE size={0};
    HGDIOBJ old=SelectObject(dc,font);
    GetTextExtentPoint32W(dc,text,lstrlenW(text),&size);
    SelectObject(dc,old);
    return size;
}
static void pvTimerLabel(HDC dc,RECT box,LPCWSTR text,HFONT font,COLORREF color){
    HGDIOBJ old=SelectObject(dc,font);
    SetTextColor(dc,color);
    // The measured advance excludes a possible pixel of glyph overhang.
    InflateRect(&box,1,0);
    int baseline=0;
    if(*text>=L'0'&&*text<=L'9'){
        // Keep the unit's fallback font in the measurement for every tick.
        LPCWSTR sample=currentLanguage==0?L"0 с":currentLanguage==5?L"0 秒":L"0 s";
        baseline=captionGroup(dc,box.bottom-box.top,&sample,1);
    }
    captionDraw(dc,box,text,DT_CENTER,baseline);
    SelectObject(dc,old);
}
static SIZE pvTimerDraw(HDC dc,int dpi,BOOL paint){
    int unit=MulDiv(dpi,pvPanelValue(pvUI_density),10000);
    int pad=MulDiv(15,unit,96),gap=MulDiv(11,unit,96),keyPad=MulDiv(7,unit,96);
    HFONT body=appFontPx(MulDiv(14,dpi,96),FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);
    HFONT strong=headingFontPx(&cfg,MulDiv(15,dpi,96));
    LPCWSTR suffix=currentLanguage==0?L"с":currentLanguage==5?L"秒":L"s";
    WCHAR number[32];
    StringCchPrintfW(number,ARRAYSIZE(number),L"00 %s",suffix);
    SIZE title=pvTimerText(dc,L"ShareY",body),value=pvTimerText(dc,number,strong),hint=pvTimerText(dc,L"Esc",body);
    int keyWidth=hint.cx+2*keyPad,keyHeight=max(hint.cy+MulDiv(6,dpi,96),MulDiv(24,unit,96));
    SIZE size={2*pad+title.cx+gap+value.cx+(countdown.escape?gap+keyWidth:0),
        max(MulDiv(44,unit,96),max(value.cy,keyHeight)+MulDiv(14,unit,96))};
    if(paint){
        SurfaceStyle style=pvPanelStyle();
        int radius=pvPanelRadius(dpi),corner=min(pvPanelMetric(dpi,pvUI_corner),max(0,radius-keyPad/2));
        RECT r={0,0,size.cx,size.cy},titleBox={pad,0,pad+title.cx,size.cy};
        RECT numBox={titleBox.right+gap,0,titleBox.right+gap+value.cx,size.cy};
        cardFill(dc,r,style.fill);
        aaShape(dc,0,0,size.cx,size.cy,radius,style.fill,pvPanelEdge(style),1,FALSE);
        SetBkMode(dc,TRANSPARENT);
        pvTimerLabel(dc,titleBox,L"ShareY",body,style.fg);
        StringCchPrintfW(number,ARRAYSIZE(number),L"%d %s",countdown.seconds,suffix);
        pvTimerLabel(dc,numBox,number,strong,readableAccent(style.accent,style.fill));
        if(countdown.escape){
            int top=(size.cy-keyHeight)/2;
            RECT key={numBox.right+gap,top,size.cx-pad,top+keyHeight};
            aaShape(dc,key.left,key.top,keyWidth,keyHeight,corner,style.bg,pvPanelEdge(style),1,FALSE);
            pvTimerLabel(dc,key,L"Esc",body,style.fg);
        }
    }
    DeleteObject(body);DeleteObject(strong);
    return size;
}
static void pvTimerPlace(HWND w,RECT work,int dpi){
    HDC dc=GetDC(w);if(!dc)return;
    SIZE size=pvTimerDraw(dc,dpi,FALSE);
    ReleaseDC(w,dc);
    SetWindowPos(w,NULL,(work.left+work.right-size.cx)/2,work.top+MulDiv(20,dpi,96),
        size.cx,size.cy,SWP_NOZORDER|SWP_NOACTIVATE);
    pvPanelShape(w,size.cx,size.cy,pvPanelRadius(dpi));
    InvalidateRect(w,NULL,FALSE);
}
static LRESULT CALLBACK pvTimerProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    switch(msg){
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_NCHITTEST:return HTTRANSPARENT;
    case WM_ERASEBKGND:return 1;
    case WM_DPICHANGED:{
        MONITORINFO m={.cbSize=sizeof(m)};
        if(GetMonitorInfoW(MonitorFromRect((RECT*)b,MONITOR_DEFAULTTONEAREST),&m))
            pvTimerPlace(w,m.rcWork,LOWORD(a));
        return 0;
    }
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);
        pvTimerDraw(dc,GetDpiForWindow(w),TRUE);EndPaint(w,&ps);return 0;
    }
    case WM_PRINTCLIENT:if(a)pvTimerDraw((HDC)a,GetDpiForWindow(w),TRUE);return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}
static HWND pvTimerCreate(RECT work){
    static const WCHAR name[]=L"ShareY_Preview_CaptureTimer";
    WNDCLASSW wc={.hInstance=inst,.lpszClassName=name,.lpfnWndProc=pvTimerProc};
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return NULL;
    HWND w=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT,
        name,L"ShareY",WS_POPUP,work.left,work.top,1,1,NULL,NULL,inst,NULL);
    if(w)pvTimerPlace(w,work,GetDpiForWindow(w));
    return w;
}
