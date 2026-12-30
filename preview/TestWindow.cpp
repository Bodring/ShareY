// Test DLL only. Substitute private memory DCs before LiteCapture loads any capture code.
#define screenGrab unusedDesktopGrab
#define screenGrabHdr unusedDesktopGrabHdr
#define screenNeedsHdr unusedHdrProbe
#define screenWindowSource testedSource
#include "ScreenCapture.cpp"
#include "PreviewWindow.cpp"
#undef screenGrab
#undef screenGrabHdr
#undef screenNeedsHdr
#undef screenWindowSource
#include <cassert>

static constexpr Box target{-103,7,73,48};
static int reads,scenario,lastGrab;
API void qaBegin(int mode){reads=lastGrab=0;scenario=mode;}
API int qaResult(){return reads*10+lastGrab;}
API int screenWindowSource(HWND w,preview_window::Source *result){
    *result={};reads++;
    if(INT_PTR(w)!=-793||scenario==1||(scenario==2&&reads>1))return Unavailable;
    *result={target.x,target.y,target.w,target.h,138};
    if(reads>1&&scenario==3)result->pid++;
    if(reads>1&&scenario==4)result->x++;
    return Ok;
}
API int screenNeedsHdr(const Box *area,int force,const WCHAR *,int){return force&&same(*area,target);}
API int screenGrab(const Box *area,int full,int cursor,HANDLE mapping,Frame *out){
    *out={};
    assert(!full&&!mapping&&same(*area,target));
    lastGrab+=1+cursor;
    if(scenario==5)return Unavailable;
    if(scenario==6)return Changed;
    if(scenario==7)return Ok; // A success code with a missing frame is still a failed capture.
    Surface surface(nullptr);
    auto raw=surface.select(*area,nullptr);
    assert(raw&&SetWindowOrgEx(surface.dc,area->x,area->y,nullptr)&&GdiFlush());
    for(int y=0;y<area->h;y++)for(int x=0;x<area->w;x++){
        // Composited translucent red over blue. The GDI high byte must never leak.
        uint32_t a=(x*23+y*11)%256;
        raw[y*area->w+x]=(a<<24)|(a<<16)|(y<<8)|(255-a);
    }
    return readFrame(surface.dc,*area,nullptr,SRCCOPY,[&](HDC dc,Box rect,uint32_t*){
        if(cursor){
            BYTE mask[128]{},paint[128];memset(paint,255,sizeof(paint));
            HCURSOR icon=CreateCursor(GetModuleHandleW(nullptr),4,7,32,32,mask,paint);
            assert(icon);
            drawPointer(dc,rect,icon,{rect.x+10,rect.y+3});
            DestroyCursor(icon);
        }
    },out);
}
API int screenGrabHdr(const Box *area,int full,int cursor,HANDLE mapping,Frame *out,hdr::Stats *stats){
    *stats={};lastGrab+=4;
    return screenGrab(area,full,cursor,mapping,out);
}
API int qaGeometry(){
    using namespace preview_window;
    Source s{};
    RECT desktop{-1920,-100,3840,2160};
    assert(!clip({100,100,100,100},desktop,100,s));
    assert(!clip({-9999,-9999,-2000,40},desktop,100,s));
    assert(!clip({-100,0,50,40},desktop,0,s));
    assert(!clip({INT32_MIN,1,INT32_MAX,10},{INT32_MIN,1,INT32_MAX,10},4,s));
    int n=0;
    for(int y=-540;y<3120;y+=67)for(int x=-3080;x<4600;x+=137)for(int w=1;w<700;w+=120){
        RECT r{x,y,x+w,y+589};
        bool valid=clip(r,desktop,33,s);
        int l=x<desktop.left?desktop.left:x,t=y<desktop.top?desktop.top:y;
        int rr=r.right>desktop.right?desktop.right:r.right,b=r.bottom>desktop.bottom?desktop.bottom:r.bottom;
        assert(valid==(rr>l&&b>t));
        if(valid)assert(s.x==l&&s.y==t&&s.w==rr-l&&s.h==b-t&&s.pid==33);
        n++;
    }
    assert(testedSource(nullptr,&s)!=Ok&&!s.pid&&!s.w&&!s.h);
    assert(testedSource(nullptr,nullptr)!=Ok);
    HWND window=CreateWindowExW(WS_EX_LAYERED,L"STATIC",L"fixture",WS_POPUP,-400,20,128,233,nullptr,nullptr,nullptr,nullptr);
    assert(window&&!IsWindowVisible(window));
    RECT r{};
    assert(frame(window,r)&&r.right>r.left&&r.bottom>r.top);
    assert(testedSource(window,&s)!=Ok&&!s.pid);
    DestroyWindow(window);
    assert(testedSource(window,&s)!=Ok&&!s.pid);
    return n;
}
