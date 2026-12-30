// No physical input, screen reads, user profile, encoder, audio or system clipboard.
// Exercise the real layered windows on a new desktop that is never activated.
#include "tests/PrivateClipboard.h"
#include <stdio.h>
#include <string.h>
enum { TW=844, TH=481, BW=800, BH=536 };
static POINT cursor;
static HWND selector;
static DWORD submitted[TW*TH];
static BYTE coverage[BW*BH];
static int full,partial,bandUploads;
static BOOL denyOnce,denyCapture,denyPoint;
static BOOL denyFull,denyFlush,denyMappedDib;
static HANDLE driverGate;
static BOOL tryFlush(void){return !denyFlush&&GdiFlush();}
static HBITMAP tryDib(HDC dc,const BITMAPINFO *info,UINT usage,void **bits,HANDLE map,DWORD at){
    if(map&&denyMappedDib)return NULL;
    return CreateDIBSection(dc,info,usage,bits,map,at);
}
static DWORD tryWait(DWORD n,const HANDLE *events,BOOL all,DWORD ms){
    // Hold the synthetic audio worker inside startup, like a slow driver.
    if(driverGate&&n==2&&ms==10000)WaitForSingleObject(driverGate,8000);
    return WaitForMultipleObjects(n,events,all,ms);
}
static BOOL fakePoint(POINT *p){if(denyPoint)return FALSE;*p=cursor;return TRUE;}
static HWND tryCapture(HWND w){return denyCapture?NULL:SetCapture(w);}
static BOOL skipHotkey(HWND w,int id,UINT mods,UINT vk){
    (void)w;(void)id;(void)mods;(void)vk;return FALSE;
}
static int unexpectedDialog(HWND w,LPCWSTR message,LPCWSTR title,UINT flags){
    (void)w;(void)title;(void)flags;
    fwprintf(stderr,L"Unexpected dialog: %ls\n",message);exit(5);
}
static int checkBand(HWND w,const SIZE *size,HDC source,const RECT *dirty,const BLENDFUNCTION *blend);
static void rememberFrame(HWND w,const SIZE *size,HDC source,const RECT *dirty,const BLENDFUNCTION *blend){
    if(w!=selector){
        if(checkBand(w,size,source,dirty,blend))exit(4);
        bandUploads++;return;
    }
    if(!size||size->cx!=TW||size->cy!=TH)return;
    DIBSECTION b={0};
    if(!source||!blend||blend->AlphaFormat!=AC_SRC_ALPHA||blend->SourceConstantAlpha!=167||
       GetObjectW(GetCurrentObject(source,OBJ_BITMAP),sizeof(b),&b)!=sizeof(b)||!b.dsBm.bmBits||
       b.dsBm.bmWidthBytes!=TW*4||labs(b.dsBmih.biHeight)!=TH){
        fprintf(stderr,"Unexpected mask surface %ld x %ld (%ld byte stride)\n",b.dsBmih.biWidth,b.dsBmih.biHeight,b.dsBm.bmWidthBytes);
        exit(2);
    }
    RECT r=dirty?*dirty:(RECT){0,0,TW,TH};
    if(IsRectEmpty(&r)||r.left<0||r.top<0||r.right>TW||r.bottom>TH){
        fprintf(stderr,"Damage outside surface\n");exit(3);
    }
    for(int y=r.top;y<r.bottom;y++){
        int at=y*TW+r.left;
        memcpy(submitted+at,(DWORD*)b.dsBm.bmBits+at,(r.right-r.left)*4);
    }
    if(dirty)partial++;else full++;
}
static BOOL sendFull(HWND w,HDC dst,POINT *pt,SIZE *size,HDC src,POINT *from,COLORREF key,BLENDFUNCTION *blend,DWORD flags){
    if(denyFull)return FALSE;
    BOOL ok=UpdateLayeredWindow(w,dst,pt,size,src,from,key,blend,flags);
    if(ok)rememberFrame(w,size,src,NULL,blend);
    return ok;
}
static BOOL sendPartial(HWND w,const UPDATELAYEREDWINDOWINFO *info){
    if(denyOnce){denyOnce=FALSE;return FALSE;}
    BOOL ok=UpdateLayeredWindowIndirect(w,info);
    if(ok)rememberFrame(w,info->psize,info->hdcSrc,info->prcDirty,info->pblend);
    return ok;
}
#define UpdateLayeredWindow sendFull
#define UpdateLayeredWindowIndirect sendPartial
#define GdiFlush tryFlush
#define CreateDIBSection tryDib
#define WaitForMultipleObjects tryWait
#define GetCursorPos fakePoint
#define SetCapture tryCapture
#define RegisterHotKey skipHotkey
#define MessageBoxW unexpectedDialog
#define LITE_RECORD_SYNTHETIC
#define wWinMain ShadeApplication
#include "tray.c"
#undef wWinMain
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAILED line %d: %s (%lu)\n",__LINE__,#x,GetLastError());return 1;}}while(0)
#include "RecordingResourceChecks.h"
// Inspect the actual memory DC submitted to the compositor, before the strip
// releases its DIB. Constant alpha applies to RGB, the unused high byte may vary.
static int checkBand(HWND w,const SIZE *size,HDC source,const RECT *dirty,const BLENDFUNCTION *blend){
    RecBand *strip=(RecBand*)GetWindowLongPtrW(w,GWLP_USERDATA);
    CHECK(strip&&strip->window==w&&source&&size&&blend&&!dirty);
    RECT r=strip->box;
    CHECK(size->cx==r.right-r.left&&size->cy==r.bottom-r.top);
    CHECK(r.left>=0&&r.top>=0&&r.right<=BW&&r.bottom<=BH);
    CHECK(blend->BlendOp==AC_SRC_OVER&&!blend->BlendFlags&&!blend->AlphaFormat);
    CHECK(blend->SourceConstantAlpha==(strip->edge?255:56));
    DIBSECTION dib={0};
    GdiFlush();
    CHECK(GetObjectW(GetCurrentObject(source,OBJ_BITMAP),sizeof(dib),&dib)==sizeof(dib));
    CHECK(dib.dsBm.bmBits&&dib.dsBm.bmBitsPixel==32&&dib.dsBm.bmWidthBytes==size->cx*4&&
        labs(dib.dsBmih.biHeight)==size->cy);
    for(int y=r.top;y<r.bottom;y++)for(int x=r.left;x<r.right;x++){
        int index=y*BW+x;
        CHECK(!coverage[index]);
        coverage[index]=strip->edge?2:1;
        DWORD rgb=((DWORD*)dib.dsBm.bmBits)[(y-r.top)*size->cx+x-r.left]&0xffffff;
        DWORD expected=0x0a0d14;
        if(strip->edge){
            BOOL vertical=x<rec.area.left||x>=rec.area.right;
            int offset=(vertical?y-rec.area.top+1:x-rec.area.left+1)%10;
            expected=offset%5==0?0x8c272a:offset<5?0x190707:0xff474d;
        }
        if(rgb!=expected){
            fprintf(stderr,"Live strip (%d,%d) expected %06lx got %06lx\n",x,y,expected,rgb);
            return 1;
        }
    }
    return 0;
}
static int verifyMask(RecSurface *ref,int step){
    RECT client={0,0,TW,TH};
    CHECK(rec.picker.dc&&rec.picker.size.cx==TW&&rec.picker.size.cy==TH);
    RecSurface picker=rec.picker;
    RECT hole=rec.priorHole,frame=rec.priorFrame,tag=rec.priorTag;
    rec.picker=*ref;
    RECT changed;
    CHECK(recDrawSelection(client,TRUE,&changed)&&EqualRect(&changed,&client));
    BOOL same=EqualRect(&rec.priorHole,&hole)&&EqualRect(&rec.priorFrame,&frame)&&EqualRect(&rec.priorTag,&tag);
    rec.picker=picker;
    rec.priorHole=hole;rec.priorFrame=frame;rec.priorTag=tag;
    CHECK(same);
    CHECK(!memcmp(picker.pixels,submitted,sizeof(submitted)));
    for(int y=0;y<TH;y++)for(int x=0;x<TW;x++){
        POINT p={x,y};int i=y*TW+x;
        DWORD value=submitted[i],expected=ref->pixels[i];
        if(!PtInRect(&rec.priorTag,p)){
            if(PtInRect(&rec.priorHole,p))expected=0;
            else if(!PtInRect(&rec.priorFrame,p))expected=REC_SHADE_PIXEL;
            else CHECK((value>>24)==255);
        }
        if(value!=expected){
            fprintf(stderr,"step %d (%d,%d) expected %08lx got %08lx\n",step,x,y,expected,value);
            return 1;
        }
    }
    return 0;
}
static POINT relativePoint(int x,int y){
    return (POINT){x+rec.desktop.left,y+rec.desktop.top};
}
static int exerciseSelection(int dpi){
    rec.desktop=(RECT){-218,-47,TW-218,TH-47};
    rec.pick=surfaceStyle(&cfg);
    recPickDisplay(rec.desktop,rec.desktop,dpi);
    selector=rec.panel=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,REC_CLASS,L"Test picker",WS_POPUP,
        rec.desktop.left,rec.desktop.top,TW,TH,NULL,NULL,inst,NULL);
    CHECK(selector&&recPresentPicker(selector));
    ShowWindow(selector,SW_SHOWNOACTIVATE);
    RecSurface ref={0};CHECK(recMakeSurface(&ref,TW,TH));
    CHECK(!verifyMask(&ref,0));
    for(int failure=0;failure<3;failure++){
        cursor=relativePoint(12,22);denyPoint=failure==0;denyCapture=failure==1;
        SendMessageW(selector,WM_LBUTTONDOWN,MK_LBUTTON,0);
        denyPoint=denyCapture=FALSE;
        cursor=relativePoint(219,130);
        SendMessageW(selector,WM_MOUSEMOVE,MK_LBUTTON,0);
        denyPoint=failure==2;
        SendMessageW(selector,WM_LBUTTONUP,0,0);
        denyPoint=FALSE;
        UpdateWindow(selector);
        CHECK(!rec.dragging&&!GetCapture()&&rec.state==REC_PICK&&!verifyMask(&ref,0));
    }
    full=partial=0;
    for(int i=0;i<180;i++){
        if(i%30==0){
            if(rec.dragging){
                ReleaseCapture();
                if(rec.dragging)SendMessageW(selector,WM_CAPTURECHANGED,0,0);
            }
            cursor=relativePoint(i==0?0:(i*13)%TW,i==0?0:(i*23)%TH);
            SendMessageW(selector,WM_LBUTTONDOWN,MK_LBUTTON,0);
        }
        if(i%30!=0){
            if(i==1)cursor=relativePoint(TW,TH);
            else if(i==2)cursor=relativePoint(1,1);
            else if(i==3)cursor=relativePoint(TW-1,1);
            else if(i==4)cursor=relativePoint(0,TH-1);
            else cursor=relativePoint((i*71+91)%(TW+40)-20,(i*101+71)%(TH+34)-17);
            SendMessageW(selector,WM_MOUSEMOVE,MK_LBUTTON,0);
        }
        if(!rec.dragging)fprintf(stderr,"Lost capture at drag step %d state=%d panel=%p\n",i,rec.state,(void*)rec.panel);
        CHECK(rec.dragging&&rec.scale==dpi);
        RECT damage={i%91,i%127,i%91+12,i%127+17};
        if(i==24)denyOnce=TRUE;
        if(i%2)RedrawWindow(selector,&damage,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
        else UpdateWindow(selector); // Require the actual mouse path to invalidate the window.
        CHECK(!verifyMask(&ref,i+1));
    }
    CHECK(!denyOnce&&full>=1&&partial>=170);
    int previous=full+partial;
    for(int i=0;i<100;i++){
        SendMessageW(selector,WM_MOUSEMOVE,MK_LBUTTON,0);
        RedrawWindow(selector,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    }
    UpdateWindow(selector);CHECK(previous==full+partial);
    CHECK(!verifyMask(&ref,180));
    for(int failure=0;failure<2;failure++){
        cursor=relativePoint(112+failure,109);
        SendMessageW(selector,WM_MOUSEMOVE,MK_LBUTTON,0);
        denyFlush=failure==0;denyFull=denyOnce=failure==1;
        CHECK(!recPresentPicker(selector)&&!rec.picker.dc&&!rec.picker.pixels);
        denyFlush=denyFull=denyOnce=FALSE;
        CHECK(recPresentPicker(selector)&&!verifyMask(&ref,181+failure));
    }
    ReleaseCapture();SendMessageW(selector,WM_CAPTURECHANGED,0,0);UpdateWindow(selector);
    CHECK(!rec.dragging&&!verifyMask(&ref,181));
    printf("Picking %d DPI: 180 changes, %d partial / %d full uploads, matches fresh render, input failures and 100 redundant paints OK\n",dpi,partial,full);
    recDropSurface(&ref);
    cursor=relativePoint(90,140);
    SendMessageW(selector,WM_LBUTTONDOWN,MK_LBUTTON,0);
    cursor=relativePoint(522,374);
    SendMessageW(selector,WM_LBUTTONUP,0,0);
    CHECK(rec.state==REC_WAIT&&!rec.picker.dc&&rec.area.left==-128&&rec.area.right==304);
    KillTimer(selector,1);
    rec.countdown=3;
    CHECK(SetWindowPos(selector,NULL,20,20,recPx(208),recPx(70),SWP_NOZORDER|SWP_NOACTIVATE));
    CHECK(recPresentPicker(selector)&&rec.picker.size.cx==recPx(208));
    recDelayTick(1000);KillTimer(selector,1);
    rec.deadline=0;recDelayTick(2000);KillTimer(selector,1);
    CHECK(!rec.picker.dc&&!IsWindowVisible(selector));
    DestroyWindow(selector);selector=NULL;
    CHECK(!rec.panel&&!rec.picker.dc);
    return 0;
}
static int exercisePreset(void){
    RECT desktop={0,-378,3000,2182},primary={0,0,1920,1080},portrait={1920,-378,3000,2182};
    RECT client={0,0,3000,2560},area={10,5,210,100};
    CHECK(recValidTarget(desktop,primary,area)&&recValidTarget(desktop,portrait,portrait));
    CHECK(!recValidTarget(desktop,portrait,area));
    CHECK(!recValidTarget(desktop,primary,(RECT){10,-10,210,100}));
    CHECK(!recValidTarget(desktop,primary,(RECT){1910,0,1930,120}));
    CHECK(!recValidTarget(desktop,primary,(RECT){10,5,17,100}));
    CHECK(recValidTarget(desktop,primary,(RECT){10,5,18,13}));
    rec.desktop=desktop;rec.dragging=TRUE;
    recPickDisplay(primary,primary,96);
    RECT local=area;OffsetRect(&local,0,378);
    RECT tag=recPickTag(client,local);
    OffsetRect(&tag,0,-378);
    CHECK(tag.left==10&&tag.top==104&&tag.right==146&&tag.bottom==130);
    recPickDisplay(portrait,portrait,144);
    tag=recPickTag(client,(RECT){2900,80,2990,700});
    CHECK(tag.right==3000&&tag.left==2796&&tag.top==35&&tag.bottom==74);
    CHECK(rec.font&&rec.scale==144);
    recRelease();
    VideoPrefs saved=cfg.video;
    videoChange(&cfg.video,VID_FRAME,FALSE);videoChange(&cfg.video,VID_SHADE,FALSE);
    for(int i=0;i<2;i++){
        int delay=i?3:0;
        videoChange(&cfg.video,VID_DELAY,delay);
        recSnapshot();rec.pick=surfaceStyle(&cfg);
        HWND focus=GetFocus();
        recOpenWindow(desktop,&area);
        selector=rec.panel;
        RECT host;
        CHECK(selector&&rec.state==REC_WAIT&&rec.countdown==delay&&EqualRect(&rec.area,&area));
        CHECK(GetWindowRect(selector,&host)&&host.right-host.left==1&&host.bottom-host.top==1);
        CHECK(!IsWindowVisible(selector)&&!rec.picker.dc&&!rec.process&&!rec.font&&GetFocus()==focus);
        KillTimer(selector,1);
        if(delay){
            // Enable only countdown layout. No encoder, hotkeys or actual desktop input.
            testing=FALSE;BOOL prepared=recPrepareDelay();testing=TRUE;
            CHECK(prepared&&rec.scale>0&&rec.font&&IsWindowVisible(selector));
            CHECK(rec.picker.size.cx==recPx(208)&&rec.picker.size.cy==recPx(70));
            recDelayTick(rec.deadline);KillTimer(selector,1);
            CHECK(!IsWindowVisible(selector)&&!rec.picker.dc);
        }
        DestroyWindow(selector);selector=NULL;
        CHECK(!rec.panel&&!rec.font&&!rec.picker.dc);
    }
    cfg.video=saved;
    puts("Preset: mixed-height displays and DPI, valid and invalid targets, hidden 1x1 host, countdown and zero picker uploads OK");
    return 0;
}
// Exercise Preview's command parser and the same save/busy gate as the tray.
// Stop at REC_WAIT, before pumping timers. No physical hotkeys are registered.
static int exerciseDispatch(void){
    CaptureDisplay display;
    CHECK(displayInfo(MonitorFromPoint((POINT){0,0},MONITOR_DEFAULTTOPRIMARY),&display));
    RECT screen=display.info.rcMonitor;
    PVRequest *req=calloc(1,sizeof(*req)+128*sizeof(WCHAR));
    CHECK(req&&!mainWnd&&!trayWnd);
    req->handle=(INT_PTR)display.handle;
    VideoPrefs saved=cfg.video;
    videoChange(&cfg.video,VID_FRAME,FALSE);videoChange(&cfg.video,VID_SHADE,FALSE);
    videoChange(&cfg.video,VID_DELAY,0);
    for(int pass=0;pass<2;pass++){
        req->a=pass?SY_GIF:SY_VIDEO;
        for(int i=0;i<8;i++){
            shot.busy=i==0;queuedShot=i==1;delayedAction=i==2;quitAfterSave=i==3;
            LPCWSTR device=i==4?L"missing":display.info.szDevice;
            LPCWSTR coords=i==5?L"10,15,7,11":i==6?L"99999,15,9,11":L"10,15,61,48";
            CHECK(SUCCEEDED(StringCchPrintfW(req->text,128,L"%s\n%s",device,coords)));
            testing=FALSE;pvAction(req);testing=TRUE;
            if(i!=7){CHECK(!rec.panel);continue;}
            RECT expected={screen.left+10,screen.top+15,screen.left+71,screen.top+63};
            CHECK(rec.panel&&rec.state==REC_WAIT&&rec.gif==pass&&EqualRect(&rec.area,&expected));
            CHECK(!rec.keyEsc&&!rec.process&&!rec.picker.dc&&!IsWindowVisible(rec.panel));
            CHECK(rec.scale==(int)recMonitorDpi(display.handle)&&recPx(24)>0);
            KillTimer(rec.panel,1);
            HWND original=rec.panel;
            testing=FALSE;pvAction(req);testing=TRUE;
            CHECK(rec.panel==original&&rec.state==REC_WAIT);
            CHECK(rec.target.handle==display.handle);
            rec.target.info.szDevice[0]=L'!';
            CHECK(!recLaunch()&&rec.failure==DISPLAY_CHANGED&&!rec.ownsStage&&!rec.process);
            CHECK(!lstrcmpW(recIssue(rec.failure,47),captureLabel(DISPLAY_CHANGED)));
            recStop();CHECK(!rec.panel);
        }
    }
    cfg.video=saved;free(req);pvPending=FALSE;
    puts("MP4/GIF dispatch: busy, queue, delay, shutdown, device, size, bounds, active session and direct start OK");
    return 0;
}
static int exerciseLive(BOOL frame,BOOL shade,BOOL clipped){
    rec.desktop=(RECT){0,0,BW,BH};rec.area=(RECT){clipped?0:111,clipped?0:87,542,282};
    videoChange(&cfg.video,VID_SHADE,shade);
    videoChange(&cfg.video,VID_FRAME,frame);
    recSnapshot();rec.scale=96;
    rec.panel=selector=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,REC_CLASS,L"Test HUD",
                                     WS_POPUP,0,0,200,100,NULL,NULL,inst,NULL);
    CHECK(selector);
    bandUploads=0;
    ZeroMemory(coverage,sizeof(coverage));
    // Enable only the real creation path for the isolated strips.
    testing=FALSE;BOOL ok=recShowBounds();testing=TRUE;
    CHECK(ok);
    int count=bandUploads;
    CHECK(count==(clipped?2:4)*(shade+frame));
    RECT border=rec.area;
    InflateRect(&border,1,1);
    for(int y=0;y<BH;y++)for(int x=0;x<BW;x++){
        POINT p={x,y};
        BYTE expected=PtInRect(&rec.area,p)?0:frame&&PtInRect(&border,p)?2:shade?1:0;
        CHECK(coverage[y*BW+x]==expected);
    }
    rec.state=REC_LIVE;rec.began=GetTickCount64();
    CHECK(recPlacePanel(TRUE)&&recReveal());
    HWND below=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"changing content",WS_POPUP,20,20,200,100,NULL,NULL,inst,NULL);
    CHECK(below);ShowWindow(below,SW_SHOWNOACTIVATE);
    for(int i=0;i<100;i++){
        CHECK(SetWindowPos(below,HWND_BOTTOM,9+i*3,14+i*2,200,100,SWP_NOACTIVATE));
        RedrawWindow(below,NULL,NULL,RDW_ERASE|RDW_INVALIDATE|RDW_UPDATENOW);
        SendMessageW(selector,WM_MOUSEMOVE,0,MAKELPARAM(i*9,14));
        SendMessageW(selector,WM_MOUSELEAVE,0,0);UpdateWindow(selector);
        for(RecBands *set=recIndicators;set;set=set->next)for(int k=0;k<set->count;k++){
            RecBand *b=&set->band[k];RECT r,cut;
            CHECK(IsWindowVisible(b->window)&&GetWindowRect(b->window,&r)&&EqualRect(&r,&b->box));
            CHECK(!IntersectRect(&cut,&r,&rec.area));
            CHECK(SendMessageW(b->window,WM_NCHITTEST,0,0)==HTTRANSPARENT);
            RECT partialPaint={0,0,6+i%33,9+i%70};
            RedrawWindow(b->window,&partialPaint,NULL,RDW_ERASE|RDW_INVALIDATE|RDW_UPDATENOW);
            CHECK(!GetUpdateRect(b->window,NULL,FALSE));
        }
    }
    CHECK(count==bandUploads);
    DestroyWindow(below);DestroyWindow(selector);selector=NULL;
    CHECK(!recIndicators&&!rec.panel&&!rec.layout.dc&&!rec.picker.dc);
    printf("Live shade=%d frame=%d: %d stationary strips, RGB/alpha and coverage OK, 100 moves and partial redraws, zero repeated uploads\n",shade,frame,count);
    return 0;
}
static DWORD WINAPI onTestDesktop(void *arg){
    CHECK(SetThreadDesktop((HDESK)arg));
    WCHAR name[96]={0};DWORD length=0;
    CHECK(GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()),UOI_NAME,name,sizeof(name),&length));
    CHECK(wcsstr(name,L"ShareY_Shade_")==name&&!FindWindowW(L"Shell_TrayWnd",NULL));
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW wc={.hInstance=inst,.lpfnWndProc=recProc,.lpszClassName=REC_CLASS};
    CHECK(RegisterClassW(&wc));videoLoad(&cfg.video,NULL);cfg.v[SCALE]=100;
    CHECK(!exerciseSelection(96)&&!exerciseSelection(144));
    CHECK(!exercisePreset());
    CHECK(!exerciseDispatch());
    CHECK(!exerciseLive(TRUE,TRUE,FALSE));
    DWORD before=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    for(int i=0;i<4;i++)CHECK(!exerciseLive(i&1,(i>>1)&1,FALSE));
    CHECK(!exerciseLive(TRUE,TRUE,TRUE));
    DWORD after=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    CHECK(after<=before&&errors==0);
    printf("GDI before %lu after %lu. No screen readback or physical input. DONE\n",before,after);
    return 0;
}
int wmain(int argc,WCHAR **argv){
    testing=TRUE;pvIsTest=TRUE;inst=GetModuleHandleW(NULL);
    if(argc==4&&!wcscmp(argv[1],L"--child"))return verifyChildHandles(argv[2],argv[3]);
    CHECK(!resourceChecks());
    if(argc==2&&!wcscmp(argv[1],L"--resources"))return 0;
    WCHAR name[96];
    StringCchPrintfW(name,ARRAYSIZE(name),L"ShareY_Shade_%lu_%llu",GetCurrentProcessId(),GetTickCount64());
    HDESK desk=CreateDesktopW(name,NULL,NULL,0,DESKTOP_READOBJECTS|DESKTOP_WRITEOBJECTS|DESKTOP_CREATEWINDOW,NULL);
    CHECK(desk);
    HANDLE thread=CreateThread(NULL,0,onTestDesktop,desk,0,NULL);CHECK(thread);
    CHECK(WaitForSingleObject(thread,60000)==WAIT_OBJECT_0);
    DWORD status=1;CHECK(GetExitCodeThread(thread,&status));
    CloseHandle(thread);CloseDesktop(desk);
    return (int)status;
}
