#include "../shared/Color.h"
#pragma once
// A mouse capture owned by a small temporary window. Only one pixel is sampled
// at a time, and only an explicit click or Enter changes the clipboard.
static void report(HWND w,LPCWSTR msg);
static void playActionSound(void);
static void hdrHistoryChanged(void);
static struct { HWND hwnd;COLORREF color;HFONT font;UINT dpi;BOOL down; } colorPick;
enum { PICKED_COUNT=8, PICKED_TEXT=40 };
static COLORREF recentColors[PICKED_COUNT];
static int recentColorCount;
static void clearPickedColors(void){
    ZeroMemory(recentColors,sizeof(recentColors));recentColorCount=0;
    hdrHistoryChanged();
}
static void rememberPickedColor(COLORREF c){
    if(c==CLR_INVALID)return;
    int pos=0;
    while(pos<recentColorCount&&recentColors[pos]!=c)pos++;
    if(pos==recentColorCount&&pos<PICKED_COUNT)recentColorCount++;
    if(pos>=PICKED_COUNT)pos=PICKED_COUNT-1;
    MoveMemory(recentColors+1,recentColors,pos*sizeof(COLORREF));
    recentColors[0]=c;
}
static void pickedString(COLORREF c,int format,WCHAR text[PICKED_TEXT]){
    int r=GetRValue(c),g=GetGValue(c),b=GetBValue(c);
    if(format==2){
        SYHSL value=syHSL(r,g,b);
        StringCchPrintfW(text,PICKED_TEXT,L"hsl(%d, %d%%, %d%%)",value.h,value.s,value.l);
    }else if(format==1)StringCchPrintfW(text,PICKED_TEXT,L"rgb(%d, %d, %d)",r,g,b);
    else StringCchPrintfW(text,PICKED_TEXT,L"#%02X%02X%02X",r,g,b);
}
static BOOL copyNativeTextAt(HWND w,LPCWSTR text,BOOL guard,DWORD sequence){
    if(testing||!w||!text||!*text)return FALSE;
    size_t size=(wcslen(text)+1)*sizeof(WCHAR);
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,size);
    if(!mem)return FALSE;
    void *bytes=GlobalLock(mem);
    if(!bytes){GlobalFree(mem);return FALSE;}
    CopyMemory(bytes,text,size);GlobalUnlock(mem);
    BOOL ok=FALSE;
    if(OpenClipboard(w)){
        if((!guard||GetClipboardSequenceNumber()==sequence)&&EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,mem))ok=TRUE;
        CloseClipboard();
    }
    if(!ok)GlobalFree(mem);
    return ok;
}
static BOOL copyNativeText(HWND w,LPCWSTR text){return copyNativeTextAt(w,text,FALSE,0);}
static BOOL copyFormattedColor(HWND w,COLORREF c,int format){
    if(c==CLR_INVALID)return FALSE;
    WCHAR text[PICKED_TEXT];pickedString(c,format,text);
    return copyNativeText(w,text);
}
// Appearance dialogs advertise HEX explicitly. Keep them independent.
static BOOL copyPickedColor(HWND w,COLORREF c){return copyFormattedColor(w,c,0);}
static int pickPx(int n){return MulDiv(n,(int)colorPick.dpi,96);}
static void updatePicker(HWND w){
    if(testing)return;
    POINT pt;
    if(!GetCursorPos(&pt)){colorPick.color=CLR_INVALID;return;}
    HMONITOR display=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi={0};mi.cbSize=sizeof(mi);GetMonitorInfoW(display,&mi);
    RECT bounds=mi.rcMonitor;UINT dx=96,dy=96;
    GetDpiForMonitor(display,MDT_EFFECTIVE_DPI,&dx,&dy);
    if(dx!=colorPick.dpi){
        if(colorPick.font)DeleteObject(colorPick.font);
        colorPick.dpi=dx;
        colorPick.font=appFontPx(pickPx(13),FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);
    }
    int width=pickPx(251),height=pickPx(64),gap=pickPx(24);
    int x=pt.x+gap+width<=bounds.right?pt.x+gap:pt.x-gap-width;
    int y=pt.y+gap+height<=bounds.bottom?pt.y+gap:pt.y-gap-height;
    RECT old;
    if(!GetWindowRect(w,&old)||old.left!=x||old.top!=y||old.right-old.left!=width||old.bottom-old.top!=height)
        SetWindowPos(w,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_NOOWNERZORDER);
    HDC screen=GetDC(NULL);
    colorPick.color=screen?GetPixel(screen,pt.x,pt.y):CLR_INVALID;
    if(screen)ReleaseDC(NULL,screen);
    InvalidateRect(w,NULL,FALSE);
}
static void paintPicker(HWND w){
    PAINTSTRUCT ps;HDC target=BeginPaint(w,&ps);
    RECT r;GetClientRect(w,&r);
    HDC d=CreateCompatibleDC(target);
    HBITMAP bitmap=CreateCompatibleBitmap(target,r.right,r.bottom);
    HGDIOBJ prev=SelectObject(d,bitmap);
    HBRUSH brush=(HBRUSH)GetStockObject(DC_BRUSH);
    SetDCBrushColor(d,tone(0));FillRect(d,&r,brush);
    SetDCBrushColor(d,mix(tone(0),tone(1),25));FrameRect(d,&r,brush);
    RECT swatch={pickPx(10),pickPx(11),pickPx(52),pickPx(53)};
    SetDCBrushColor(d,colorPick.color);FillRect(d,&swatch,brush);
    SetDCBrushColor(d,mix(tone(0),tone(1),50));FrameRect(d,&swatch,brush);
    WCHAR value[PICKED_TEXT];pickedString(colorPick.color,cfg.hdr.format,value);
    HGDIOBJ old=SelectObject(d,colorPick.font);SetBkMode(d,TRANSPARENT);
    SetTextColor(d,tone(1));
    LPCWSTR label=colorPick.color==CLR_INVALID?T(40):value;
    TextOutW(d,pickPx(64),pickPx(11),label,lstrlenW(label));
    SetTextColor(d,mix(tone(0),tone(1),77));
    LPCWSTR help=T(41);
    TextOutW(d,pickPx(64),pickPx(34),help,lstrlenW(help));
    SelectObject(d,old);
    BitBlt(target,0,0,r.right,r.bottom,d,0,0,SRCCOPY);
    SelectObject(d,prev);DeleteObject(bitmap);DeleteDC(d);EndPaint(w,&ps);
}
static void finishPicker(HWND w){
    updatePicker(w);COLORREF c=colorPick.color;
    BOOL ok=copyFormattedColor(w,c,cfg.hdr.format);
    DestroyWindow(w);
    if(ok){
        WCHAR value[PICKED_TEXT];pickedString(c,cfg.hdr.format,value);
        rememberPickedColor(c);hdrHistoryChanged();playActionSound();
        feedback(noticeWord(NT_COLOR),value,2,FALSE);
    }else feedback(T(42),noticeWord(NT_RETRY),-1,TRUE);
}
static LRESULT CALLBACK pickerProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    switch(msg){
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:paintPicker(w);return 0;
    case WM_SETCURSOR:SetCursor(LoadCursorW(NULL,IDC_CROSS));return TRUE;
    case WM_MOUSEMOVE:
        if(colorPick.hwnd==w){SetCursor(LoadCursorW(NULL,IDC_CROSS));updatePicker(w);}return 0;
    case WM_LBUTTONDOWN:colorPick.down=TRUE;return 0;
    case WM_LBUTTONUP:if(colorPick.down)finishPicker(w);return 0;
    case WM_KEYDOWN:
        if(a==VK_RETURN)finishPicker(w);
        else if(a==VK_ESCAPE)DestroyWindow(w);
        return 0;
    case WM_ACTIVATE:
        if(LOWORD(a)!=WA_INACTIVE)break;
        // Fall through when another window receives activation.
    case WM_CANCELMODE:case WM_RBUTTONDOWN:case WM_CAPTURECHANGED:
        if(colorPick.hwnd==w)DestroyWindow(w);
        return 0;
    case WM_DESTROY:
        colorPick.hwnd=NULL;
        if(GetCapture()==w)ReleaseCapture();
        if(colorPick.font)DeleteObject(colorPick.font);
        ZeroMemory(&colorPick,sizeof(colorPick));
        SetCursor(LoadCursorW(NULL,IDC_ARROW));return 0;
    }
    return DefWindowProcW(w,msg,a,b);
}
static void pickColor(HWND owner){
    if(testing)return;
    if(colorPick.hwnd){DestroyWindow(colorPick.hwnd);return;}
    WNDCLASSW wc={0};wc.hInstance=inst;wc.hCursor=LoadCursorW(NULL,IDC_CROSS);
    wc.lpfnWndProc=pickerProc;wc.lpszClassName=L"SXL_ColorPick_3";
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){
       report(owner,T(43));return;
    }
    HWND w=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,wc.lpszClassName,T(18),
        WS_POPUP,0,0,1,1,NULL,NULL,inst,NULL);
    if(!w){report(owner,T(44));return;}
    colorPick.hwnd=w;updatePicker(w);
    ShowWindow(w,SW_SHOW);SetForegroundWindow(w);
    if(!IsWindow(w))return;
    SetFocus(w);SetCapture(w);
    if(GetCapture()!=w||GetForegroundWindow()!=w){DestroyWindow(w);return;}
    SetCursor(LoadCursorW(NULL,IDC_CROSS));
}

