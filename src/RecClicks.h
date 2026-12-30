#pragma once
// Show one short, click-through ring at the start of a mouse press. No
// hooks or event history. Allocate the tiny surface only on the first
// in-frame press of an opted-in live recording.
enum { REC_CLICK_TIMER=37, REC_CLICK_MS=420 };
static struct {
    HWND window;
    HDC dc;
    HBITMAP bitmap;
    HGDIOBJ previous;
    DWORD *pixels;
    int size;
    UINT buttons;
    POINT at;
    ULONGLONG started;
    BOOL running,visible;
} recClick;

static void recClicksStop(void){
    if(recClick.running&&rec.panel)KillTimer(rec.panel,REC_CLICK_TIMER);
    if(recClick.window)DestroyWindow(recClick.window);
    if(recClick.previous&&recClick.previous!=HGDI_ERROR&&recClick.dc)SelectObject(recClick.dc,recClick.previous);
    if(recClick.dc)DeleteDC(recClick.dc);
    if(recClick.bitmap)DeleteObject(recClick.bitmap);
    ZeroMemory(&recClick,sizeof(recClick));
}
static UINT recMouseButtons(void){
    return ((GetAsyncKeyState(VK_LBUTTON)&0x8000)?1u:0u)|
           ((GetAsyncKeyState(VK_RBUTTON)&0x8000)?2u:0u)|
           ((GetAsyncKeyState(VK_MBUTTON)&0x8000)?4u:0u);
}
static BOOL recClicksAllowed(void){
    return rec.panel&&rec.clickRings&&rec.state==REC_LIVE&&!rec.paused&&!rec.pausing&&!rec.joining;
}
static void recClicksStart(void){
    if(testing||recClick.running||!recClicksAllowed())return;
    recClick.buttons=recMouseButtons(); // ignore a button held during selection
    recClick.running=SetTimer(rec.panel,REC_CLICK_TIMER,16,NULL)!=0;
}
static BOOL recClickSurface(void){
    if(recClick.window)return TRUE;
    int n=recClick.size=2*max(18,min(80,recPx(24)));
    BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=n,.biHeight=-n,
        .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    recClick.dc=CreateCompatibleDC(NULL);
    if(!recClick.dc)return FALSE;
    recClick.bitmap=CreateDIBSection(recClick.dc,&info,DIB_RGB_COLORS,(void**)&recClick.pixels,NULL,0);
    if(!recClick.bitmap||!recClick.pixels)return FALSE;
    recClick.previous=SelectObject(recClick.dc,recClick.bitmap);
    if(!recClick.previous||recClick.previous==HGDI_ERROR)return FALSE;
    recClick.window=CreateWindowExW(REC_BOUNDS_STYLE,L"STATIC",L"",WS_POPUP,0,0,n,n,NULL,NULL,inst,NULL);
    return !!recClick.window;
}
static void recRingPixels(DWORD *data,int n,COLORREF ink,ULONGLONG age){
    double t=(double)min(age,(ULONGLONG)REC_CLICK_MS)/REC_CLICK_MS;
    double radius=n*(0.19+0.24*t*(2.0-t)),half=n*.027;
    for(int y=0;y<n;y++){
        int dy=y-n/2;
        for(int x=0;x<n;x++){
            int dx=x-n/2;
            double distance=fabs(sqrt((double)(dx*dx+dy*dy))-radius)-half;
            double coverage=max(0.0,min(1.0,0.6-distance));
            // A faint dark hairline keeps the accent visible on white.
            double halo=max(0.0,min(1.0,1.6-distance))*(1-coverage)*.50;
            unsigned opacity=(unsigned)(238*(1-t*t));
            unsigned a=(unsigned)((coverage+halo)*opacity),v=(unsigned)(coverage*opacity);
            *data++=(a<<24)|((GetRValue(ink)*v/255)<<16)|((GetGValue(ink)*v/255)<<8)|(GetBValue(ink)*v/255);
        }
    }
}
static BOOL recPress(UINT buttons){
    BOOL pressed=!!(buttons&~recClick.buttons);recClick.buttons=buttons;
    return pressed&&recClicksAllowed();
}
static BOOL recClickClip(RECT *clip,int n,POINT at){
    RECT bounds={at.x-n/2,at.y-n/2,at.x+n/2,at.y+n/2};
    return PtInRect(&rec.area,at)&&IntersectRect(clip,&bounds,&rec.area);
}
static void recClickTick(void){
    if(!recClick.running||testing)return;
    if(!recClicksAllowed()){recClicksStop();return;}
    ULONGLONG now=GetTickCount64();
    if(recPress(recMouseButtons())){
        POINT at;
        if(GetCursorPos(&at)&&PtInRect(&rec.area,at)){
            if(!recClickSurface()){recClicksStop();return;}
            recClick.at=at;recClick.started=now;recClick.visible=TRUE;
        }
    }
    if(!recClick.visible)return;
    ULONGLONG age=now-recClick.started;
    int n=recClick.size;RECT clip;
    if(age>=REC_CLICK_MS||!recClickClip(&clip,n,recClick.at)){
        ShowWindow(recClick.window,SW_HIDE);recClick.visible=FALSE;return;
    }
    recRingPixels(recClick.pixels,n,rec.pick.accent,age);
    POINT dest={clip.left,clip.top},src={clip.left-recClick.at.x+n/2,clip.top-recClick.at.y+n/2};
    SIZE size={clip.right-clip.left,clip.bottom-clip.top};
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    if(!UpdateLayeredWindow(recClick.window,NULL,&dest,&size,recClick.dc,&src,0,&blend,ULW_ALPHA)){
        recClicksStop();return;
    }
    if(!IsWindowVisible(recClick.window))ShowWindow(recClick.window,SW_SHOWNOACTIVATE);
}
