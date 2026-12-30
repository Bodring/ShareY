// One private command page per child. Each interactive frame gets
// its own short-lived mapping. Neither section has a name or a disk file.
#pragma once
#include "../shared/ScreenFrame.h"
#include "CaptureProcess.h"
enum { FRAME_READY=WM_APP+92, FINISHED=WM_APP+94, NEXT_REGION=WM_APP+95, SHOT_SAVED=WM_APP+96, CHECK_LAYOUT=WM_APP+97, SHOT_COPIED=WM_APP+98, SHOT_PREVIEW=WM_APP+99, SHOT_PNG=WM_APP+100 };
// Session.afterOptions must match AfterShot.cs.
enum { AF_PREVIEW=1, AF_EXPIRE=2, AF_EARLY_DIB=4, AF_TEXT_ONLY=8, AF_WINDOW_AREA=16,
       AF_DENSE_REQUEST=32, AF_DENSE_READY=64, AF_FAST_PNG=128, AF_DRAFT=256, AF_LOGICAL=512, AF_COMPOSITED=1024,
       AF_CLIP_PNG=2048 }; // Clipboard-only notification, without a visible card.
enum { STARTING, PRESENTED, CANCELLED, CROPPED, DRAGGING, FRAME_FAILED };
typedef struct {
    LONG state,phase,cmd,reserved;
    INT64 target,frame;
    LONG left,top,width,height,x,y,w,h;
    INT64 decision;
    INT64 pngEvent; // Optional inherited event. No change to the command page layout.
    LONG tool;
    WCHAR file[MAX_PATH];
    LONG layoutChanged;
    DWORD afterOptions,revision;
    INT64 previewSection;
    DWORD pngBytes,thumbWidth,thumbHeight;
    volatile LONG pngReady;
    INT64 earlySection;
    DWORD earlyLength,ocrSequence;
    INT64 denseSection;
    LONG denseWidth,denseHeight,shortEdge,longEdge;
    LONG nativeDpi;
    LONG canOverlap;
    INT64 dibSignal;
    BYTE reserved696[3936-696]; // Keep the worker's fixed result offsets.
    INT64 panelFrame;
    LONG panelWidth,panelHeight,confirm,masked;
    INT64 output;
    LONG percent;
} Session;
_Static_assert(offsetof(Session,pngEvent)==72&&offsetof(Session,canOverlap)==684&&offsetof(Session,dibSignal)==688,"Clipboard handshake");
_Static_assert(sizeof(Session)<=4096&&offsetof(Session,file)==84&&offsetof(Session,afterOptions)==608&&offsetof(Session,revision)==612&&offsetof(Session,previewSection)==616&&offsetof(Session,thumbHeight)==632&&offsetof(Session,pngReady)==636&&offsetof(Session,earlySection)==640&&offsetof(Session,ocrSequence)==652&&offsetof(Session,denseSection)==656&&offsetof(Session,denseWidth)==664&&offsetof(Session,nativeDpi)==680&&offsetof(Session,decision)==64&&offsetof(Session,panelFrame)==3936&&offsetof(Session,output)==3960&&offsetof(Session,percent)==3968,"Shared layout must match CaptureSession.cs");
typedef struct { RECT area,tag; WCHAR label[176]; BOOL active,review,holdCue; } SelectionMark;
static struct {
    Session *ctl;HANDLE section,wake,pixels,decision,pngEvent,dibReady;DWORD pid;BOOL busy;
    HWND early;POINT start,last;void *bgra;BITMAPINFO header;
    HDC source;HBITMAP dib;HGDIOBJ oldDib;SelectionMark mark;
    HDC stamp;HBITMAP stampBitmap;HGDIOBJ stampOld;
    HBRUSH ant[2];
    RECT monitor; // source-pixel bounds, refreshed when the anchor crosses screens
    HFONT tagFont;int tagScale;
    POINT pointer;RECT pointerBox;WCHAR pointerLabel[64];BOOL pointerKnown;
    int grip;POINT pressed;RECT original;
    BOOL haveFrame,down,quick,drawn,review,showedHold,forceEdit,scanQr,contrastFrame;
    int windowRelease;
    COLORREF accent,paper,ink;
} shot;
static BOOL autoCompleteShot(void){return cfg.v[QUICK]&&!shot.forceEdit;}
#include "DenseScale.h"
// Keep only coordinates, never pixels. The layout must still match on repeat.
static RECT lastRegion,lastDesktop;
// The source editor is a one-shot child. It shares no state with the tray.
static RECT projectView; // Client bounds of the standalone document window, in screen pixels.
static BOOL inProject(void){return projectView.right>0;}
static BOOL saveDocument(HWND w,BOOL flattened);
static BOOL confirmProjectClose(HWND w);
static int renderSource; // 0 desktop, 1 browser tab, 2 PDF page
static LPCWSTR scaleOrigin(void){
    static const LPCWSTR labels[LANG_COUNT]={L"Экран",L"Screen",L"Bild",L"Pantalla",L"Écran",L"屏幕"};
    if(shot.ctl&&(shot.ctl->afterOptions&AF_WINDOW_AREA))return denseReady()?L"HiDPI":L"1:1";
    return renderSource==1?L"Web":renderSource==2?L"PDF":labels[currentLanguage];
}
static BOOL renderFits(INT64 width,INT64 height){
    return width>0&&height>0&&width<=16384&&height<=16384&&width*height<=24000000;
}
static BOOL nativeFrame(void){return shot.quick;}
static void endLaunchBar(void);
static RECT frameDesktop(void){
    Session *s=shot.ctl;
    return (RECT){s->left,s->top,s->left+s->width,s->top+s->height};
}
#include "CaptureTargets.h"
static int testStep,testFramePass;
static void previewPixels(int n,const DWORD *pixels,int stride,RECT crop);
static ULONGLONG testRender;
static double testActiveWS;
static ULONGLONG testStart,testReady;
static ULONGLONG testMicros(void){
    LARGE_INTEGER f,value;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&value);
    return (ULONGLONG)(value.QuadPart*1000000.0/f.QuadPart);
}
static RECT selectionRect(void){
    RECT r={min(shot.start.x,shot.last.x),min(shot.start.y,shot.last.y),
            max(shot.start.x,shot.last.x),max(shot.start.y,shot.last.y)};
    return r;
}
static void invalidateMark(HWND w);
static void dropPixels(void){
    for(int i=0;i<2;i++)if(shot.ant[i]){DeleteObject(shot.ant[i]);shot.ant[i]=NULL;}
    if(shot.stamp){
        SelectObject(shot.stamp,shot.stampOld);DeleteDC(shot.stamp);DeleteObject(shot.stampBitmap);
        shot.stamp=NULL;shot.stampBitmap=NULL;shot.stampOld=NULL;
    }
    if(shot.source){
        if(shot.oldDib)SelectObject(shot.source,shot.oldDib);
        DeleteDC(shot.source);
    }
    if(shot.dib)DeleteObject(shot.dib);
    else if(shot.bgra&&!inProject())UnmapViewOfFile(shot.bgra);
    if(shot.tagFont)DeleteObject(shot.tagFont);
    shot.tagFont=NULL;shot.tagScale=0;
    shot.source=NULL;shot.dib=NULL;shot.oldDib=NULL;shot.bgra=NULL;
    if(shot.pixels){CloseHandle(shot.pixels);shot.pixels=NULL;}
    shot.haveFrame=FALSE;shot.mark=(SelectionMark){0};SetRectEmpty(&shot.monitor);
    shot.pointerKnown=FALSE;SetRectEmpty(&shot.pointerBox);
}
// Let GDI read the very same pages the capture worker writes. The source
// is immutable after FRAME_READY. No second desktop-sized staging bitmap.
static BOOL mapFrame(HANDLE section){
    Session *s=shot.ctl;
    if(!s||!section||shot.bgra||shot.source||shot.dib)return FALSE;
    DWORD size=syScreenFrameBytes(s->width,s->height);
    if(!size)return FALSE;
    shot.header=(BITMAPINFO){.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),
        .biWidth=s->width,.biHeight=-s->height,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    shot.source=CreateCompatibleDC(NULL);
    if(shot.source){
        shot.dib=CreateDIBSection(shot.source,&shot.header,DIB_RGB_COLORS,&shot.bgra,section,0);
        if(shot.dib&&shot.bgra){
            shot.oldDib=SelectObject(shot.source,shot.dib);
            if(shot.oldDib&&shot.oldDib!=HGDI_ERROR)return TRUE;
        }
        if(shot.dib)DeleteObject(shot.dib);
        DeleteDC(shot.source);shot.dib=NULL;shot.oldDib=NULL;shot.source=NULL;
    }
    // GDI resource exhaustion should not disable selection.
    // DIB creation also fails for an undersized section. Mapping all of
    // that section would succeed but leave the last rows unreadable.
    shot.bgra=MapViewOfFile(section,FILE_MAP_READ,0,0,size);
    return shot.bgra!=NULL;
}
static void studioEnd(void);
static void optionsReset(void);
static void scaleReset(void);
static void paintScene(HDC dc,RECT clip,const RECT *extents);
static void dimCut(HDC dc);
static void studioRegionChange(HWND w,RECT previous,RECT current);
static int currentPercent(void);
static void scaleChoose(HWND w,int value);
static void stopEarly(void){
    if(shot.showedHold&&guideUses<2)guideUses++;
    shot.showedHold=FALSE;
    scaleReset();optionsReset();studioEnd();
    endLaunchBar();
    HWND early=shot.early;shot.early=NULL;
    if(early){if(GetCapture()==early)ReleaseCapture();DestroyWindow(early);}
    shot.down=FALSE;shot.review=FALSE;shot.grip=0;shot.windowRelease=0;dropPixels();
}
static void selectionFinished(void){
    if(renderSource&&shot.ctl&&shot.ctl->phase==CROPPED){
        // Close the preview and release its pixels. Keep just the annotations
        // alive until the provider has rendered the target rectangle.
        HWND w=shot.early;shot.early=NULL;
        if(w){if(GetCapture()==w)ReleaseCapture();DestroyWindow(w);}
        dropPixels();
    }else stopEarly();
    if(shot.decision&&(!shot.ctl||!shot.ctl->dibSignal))SetEvent(shot.decision);
}
static void cancelEarly(void){
    if(shot.early&&shot.haveFrame&&!confirmProjectClose(shot.early))return;
    if(shot.ctl)InterlockedExchange(&shot.ctl->phase,CANCELLED);
    selectionFinished();
}
#include "../shared/Geometry.h"
static POINT fitRatio(POINT start,POINT end,int ratio){
    SYPoint point=syFitRatio((SYPoint){start.x,start.y},(SYPoint){end.x,end.y},ratio);
    return (POINT){point.x,point.y};
}
static POINT framePoint(POINT p){
    Session* s=shot.ctl;
    if(inProject())return (POINT){p.x-s->left,p.y-s->top};
    POINT local={max(0,min(s->width,p.x-s->left)),max(0,min(s->height,p.y-s->top))};
    // Convert the desktop's final addressable pixel to an exclusive crop edge.
    if(local.x==s->width-1)local.x++;
    if(local.y==s->height-1)local.y++;
    return local;
}
static POINT viewPoint(POINT p);
static int viewScale(void);
static void earlyPoint(POINT p){
    shot.last=viewPoint(framePoint(p));
    if(inProject()){shot.last.x=max(0,min(shot.ctl->width,shot.last.x));shot.last.y=max(0,min(shot.ctl->height,shot.last.y));}
    if(shot.down&&nativeFrame())shot.last=fitRatio(shot.start,shot.last,GetKeyState(VK_SHIFT)<0?1:shot.decision?cfg.v[FRAME_RATIO]:0);
}
#include "EarlyClipboard.h"
static BOOL stageCrop(RECT area,StagedCrop *local);
static void prepareCard(Session *s);
static void previewComplete(void);
static BOOL textAtRelease(void){
    return shot.ctl->cmd==SY_REGION&&!renderSource&&!inProject()&&
           GetKeyState(VK_SPACE)<0&&((GetKeyState(VK_CONTROL)<0)!=(autoCompleteShot()&&cfg.spaceText));
}
static void scanStart(HWND w,DWORD kind);
static BOOL finishOnRelease(void){
    return shot.scanQr||textAtRelease()||(autoCompleteShot()&&GetKeyState(VK_SPACE)>=0);
}
static void dragDoneMode(BOOL asText){
    if(inProject()&&shot.review){saveDocument(shot.early,TRUE);return;}
    Session* s=shot.ctl;
    RECT r=selectionRect();
    if(r.right-r.left>=3&&r.bottom-r.top>=3){
        if(shot.scanQr){
            shot.review=shot.down=TRUE;
            shot.start=(POINT){r.left,r.top};shot.last=(POINT){r.right,r.bottom};
            invalidateMark(shot.early);
            if(shot.haveFrame)scanStart(shot.early,SCAN_QR);
            return;
        }
        StagedCrop crop={0};
        if(!stageCrop(r,asText||!cfg.v[COPY]?NULL:&crop)){
            shot.review=TRUE;shot.down=TRUE;
            if(testing)errors++;
            else MessageBeep(MB_ICONWARNING);
            invalidateMark(shot.early);return;
        }
        shot.down=FALSE;
        if(asText)s->afterOptions|=AF_TEXT_ONLY;
        if(nativeFrame()&&!testing&&!renderSource&&s->cmd==SY_REGION&&!(s->afterOptions&(AF_TEXT_ONLY|AF_WINDOW_AREA))&&!s->masked&&!s->layoutChanged)
            rememberRegion(r,frameDesktop());
        s->x=r.left;s->y=r.top;s->w=r.right-r.left;s->h=r.bottom-r.top;
        if(s->afterOptions&AF_TEXT_ONLY)s->ocrSequence=GetClipboardSequenceNumber();
        if(!testing&&!renderSource&&s->cmd==SY_REGION){
            recentTimes.confirmed=testMicros();
            recentTimes.png=recentTimes.preview=recentTimes.clipboard=recentTimes.saved=0;
        }
        // A previous nested copy may have published its own saved file.
        if(s->cmd==SY_REGION&&!s->reserved){previewComplete();s->file[0]=0;}
        announcePrepared(s,crop.dib?&crop.image:NULL);
        releaseStaged(&crop);
        if(s->afterOptions&AF_EARLY_DIB)recentTimes.clipboard=testMicros()-recentTimes.confirmed;
        prepareCard(s);
        if(s->afterOptions&AF_DRAFT)recentTimes.preview=testMicros()-recentTimes.confirmed;
        InterlockedExchange(&s->phase,CROPPED);
        selectionFinished();
    }else{
        shot.down=shot.review=FALSE;
        InterlockedExchange(&s->phase,shot.haveFrame?PRESENTED:STARTING);
        if(shot.early)invalidateMark(shot.early);
    }
}
static void dragDone(void){dragDoneMode(textAtRelease());}
// The input window is live before a slow PrintWindow finishes. Keep the
// release modifiers and geometry, but never publish an unvalidated frame.
enum { WINDOW_CROP=1,WINDOW_TEXT,WINDOW_REVIEW };
static void earlyWindowInput(UINT message,POINT p){
    if(shot.windowRelease)return;
    if(message==WM_LBUTTONDOWN){
        RECT bounds=frameDesktop();
        if(!PtInRect(&bounds,p))return;
        shot.start=shot.last=framePoint(p);shot.down=TRUE;
        InterlockedExchange(&shot.ctl->phase,DRAGGING);
    }else if(shot.down){
        earlyPoint(p);
        if(message!=WM_LBUTTONUP)return;
        RECT area=selectionRect();
        if(area.right-area.left<3||area.bottom-area.top<3){
            shot.down=FALSE;InterlockedExchange(&shot.ctl->phase,STARTING);return;
        }
        shot.windowRelease=textAtRelease()?WINDOW_TEXT:finishOnRelease()?WINDOW_CROP:WINDOW_REVIEW;
    }
}
static void finishWindowInput(void){
    int release=shot.windowRelease;shot.windowRelease=0;
    if(release==WINDOW_REVIEW){
        RECT area=selectionRect();
        shot.review=TRUE;shot.start=(POINT){area.left,area.top};shot.last=(POINT){area.right,area.bottom};
    }else if(release)dragDoneMode(release==WINDOW_TEXT);
}
// The early selection runs in source pixels. Match OutputScale.Validate's
// nearest-integer rounding, including odd dimensions at 150%.
#include "CaptureStyle.h"
static int captureMonitorScale(RECT bounds,UINT dpi);
static RECT tagMonitor(RECT r){
    Session *s=shot.ctl;
    RECT bounds={0,0,s->width,s->height};
    if(PtInRect(&shot.monitor,(POINT){r.left,r.top}))return shot.monitor;
    UINT dpiX=96,dpiY=96;
    if(!testing){
        POINT anchor={s->left+r.left,s->top+r.top};
        MONITORINFO monitor={.cbSize=sizeof(monitor)};
        HMONITOR display=MonitorFromPoint(anchor,MONITOR_DEFAULTTONEAREST);
        if(GetMonitorInfoW(display,&monitor)){
            OffsetRect(&monitor.rcMonitor,-s->left,-s->top);
            RECT visible;
            if(IntersectRect(&visible,&bounds,&monitor.rcMonitor))bounds=visible;
            if(FAILED(GetDpiForMonitor(display,MDT_EFFECTIVE_DPI,&dpiX,&dpiY)))dpiX=96;
        }
    }
    shot.monitor=bounds;
    if(testing&&!shot.source){shot.tagScale=100;return bounds;}
    int scale=captureMonitorScale(bounds,dpiX);
    if(shot.tagScale!=scale){
        HFONT font=captureFont(MulDiv(13,scale,100),CAP_CAPTION);
        if(font){
            if(shot.source)SelectObject(shot.source,font);
            if(shot.tagFont)DeleteObject(shot.tagFont);
            shot.tagFont=font;shot.tagScale=scale;
        }else if(!shot.tagScale)shot.tagScale=100;
    }
    return bounds;
}
static RECT tagObstacle(void);
static RECT scaledSelectionTag(RECT r,RECT bounds,LONG width){
    width=min(width,bounds.right-bounds.left);
    LONG height=min(MulDiv(26,shot.tagScale,100),bounds.bottom-bounds.top);
    int gap=max(shot.review?14:2,MulDiv(8,shot.tagScale,100));
    RECT bar=tagObstacle(),overlap,best={0};
    if(!IsRectEmpty(&bar))InflateRect(&bar,3,3);
    // Try the two horizontal edges first, then the sides. For full-screen
    // crops keep the tag inside the frame, clear of grips and the toolbar.
    LONG xs[]={r.left,r.left,r.right+gap,r.left-width-gap,r.left+gap,r.left+gap,
               r.left,r.left,bar.right,bar.left-width,bounds.left,bounds.right-width};
    LONG ys[]={r.bottom+gap,r.top-height-gap,r.top,r.top,r.top+gap,r.bottom-height-gap,
               bar.bottom,bar.top-height,r.top,r.top,bounds.bottom-height,bounds.top};
    int bestCost=INT_MAX;
    for(unsigned i=0;i<ARRAYSIZE(xs);i++){
        LONG x=max(bounds.left,min(xs[i],bounds.right-width));
        LONG y=max(bounds.top,min(ys[i],bounds.bottom-height));
        RECT next={x,y,x+width,y+height};
        int cost=IntersectRect(&overlap,&bar,&next)?100:0;
        if(IntersectRect(&overlap,&r,&next)){
            BOOL inset=x>=r.left+gap&&y>=r.top+gap&&next.right<=r.right-gap&&next.bottom<=r.bottom-gap;
            cost+=inset?1:2;
        }
        if(cost<bestCost){best=next;bestCost=cost;if(!cost)break;}
    }
    return best;
}
static void refreshSelectionTag(HWND w){
    if(!shot.mark.active||IsRectEmpty(&shot.mark.tag)||inProject()||viewScale()!=1)return;
    RECT old=shot.mark.tag;
    shot.mark.tag=scaledSelectionTag(shot.mark.area,tagMonitor(shot.mark.area),old.right-old.left);
    if(w&&!EqualRect(&old,&shot.mark.tag)){
        InvalidateRect(w,&old,FALSE);InvalidateRect(w,&shot.mark.tag,FALSE);
    }
}
static SelectionMark selectionMark(void){
    SelectionMark m={0};
    if(!shot.haveFrame||!shot.down)return m;
    RECT r=selectionRect();
    if(IsRectEmpty(&r))return m;
    m.area=r;m.active=TRUE;m.review=shot.review;
    int percent=currentPercent();
    LONG width=r.right-r.left,height=r.bottom-r.top;
    StringCchPrintfW(m.label,ARRAYSIZE(m.label),L"X: %ld   Y: %ld    ·    %ld × %ld",
        shot.ctl->left+r.left,shot.ctl->top+r.top,width,height);
    if(renderSource)StringCchPrintfW(m.label,ARRAYSIZE(m.label),L"%s   %ld × %ld",scaleOrigin(),width,height);
    else if(percent>100||nativeDensity())StringCchPrintfW(m.label,ARRAYSIZE(m.label),L"%s   X: %ld Y: %ld   %ld × %ld",
        scaleOrigin(),shot.ctl->left+r.left,shot.ctl->top+r.top,width,height);
    if(nativeDensity()?percent==100:percent>100){
        WCHAR suffix[32];
        StringCchPrintfW(suffix,ARRAYSIZE(suffix),L"  →  %ld × %ld",
            (LONG)outputEdge(width,percent),(LONG)outputEdge(height,percent));
        StringCchCatW(m.label,ARRAYSIZE(m.label),suffix);
    }
    RECT monitor=tagMonitor(r);
    LONG pixels=MulDiv(percent>100?305:212,shot.tagScale,100);
    if(shot.source){
        SIZE extent={0};
        if(GetTextExtentPoint32W(shot.source,m.label,lstrlenW(m.label),&extent))
            pixels=extent.cx+MulDiv(16,shot.tagScale,100);
    }
    // Reuse the existing dimensions plate and damage region. Never cover the
    // coordinates with truncated help on a narrow display or a large font.
    if(!cfg.hideTips&&!shot.review&&shot.source&&nativeFrame()&&shot.decision&&!renderSource&&
       autoCompleteShot()&&guideUses<2){
        WCHAR extra[96];SIZE size={0};
        StringCchPrintfW(extra,96,L"    ·    %s",!shot.review&&cfg.spaceText&&shot.ctl->cmd==SY_REGION?afterWord(AW_SPACE):discovery(shot.review?GUIDE_ENTER:GUIDE_HOLD));
        if(GetTextExtentPoint32W(shot.source,extra,lstrlenW(extra),&size)&&
           pixels+size.cx<=monitor.right-monitor.left&&lstrlenW(m.label)+lstrlenW(extra)<(int)ARRAYSIZE(m.label)){
            StringCchCatW(m.label,ARRAYSIZE(m.label),extra);pixels+=size.cx;m.holdCue=!shot.review;
        }
    }
    m.tag=scaledSelectionTag(r,monitor,pixels);return m;
}
// Drag damage is two 1px outlines plus the dimension tag. Queued mouse events
// may coalesce before WM_PAINT, so keep the union of every old and new band.
static int markBands(const SelectionMark *mark,RECT bands[5]){
    if(!mark->active)return 0;
    RECT r=mark->area;
    int pad=mark->review?16:1;
    InflateRect(&r,pad,pad);
    bands[0]=mark->tag;
    int band=mark->review?32:2;
    if(r.right-r.left<=2*band||r.bottom-r.top<=2*band){bands[1]=r;return 2;}
    bands[1]=(RECT){r.left,r.top,r.right,r.top+band};
    bands[2]=(RECT){r.left,r.bottom-band,r.right,r.bottom};
    bands[3]=(RECT){r.left,r.top+band,r.left+band,r.bottom-band};
    bands[4]=(RECT){r.right-band,r.top+band,r.right,r.bottom-band};
    return 5;
}
#include "RegionPaint.h"
static void redrawBarConfirm(HWND w);
static void updateSizeButton(HWND w);
static void invalidateMark(HWND w){
    if(!shot.haveFrame||!w)return;
    SelectionMark previous=shot.mark;shot.mark=selectionMark();
    studioRegionChange(w,previous.area,shot.mark.area);
    if(inProject()||viewScale()>1){InvalidateRect(w,NULL,FALSE);return;}
    if(previous.review!=shot.mark.review)redrawBarConfirm(w);
    if(previous.review||shot.mark.review)updateSizeButton(w);
    RECT bands[20];int n=changedRegions(&previous,&shot.mark,bands);
    for(int i=0;i<n;i++)InvalidateRect(w,bands+i,FALSE);
}
static void paintEarly(HDC dc,RECT clip,const RECT *extents){
    if(!shot.haveFrame||!shot.bgra||!shot.ctl||IsRectEmpty(&clip))return;
    Session *s=shot.ctl;
    // BeginPaint's clip region excludes the untouched interior of a selection.
    if((shot.source&&BitBlt(dc,clip.left,clip.top,clip.right-clip.left,clip.bottom-clip.top,
            shot.source,clip.left,clip.top,SRCCOPY))||
       SetDIBitsToDevice(dc,0,0,s->width,s->height,0,0,0,s->height,shot.bgra,&shot.header,DIB_RGB_COLORS)>0)
        shot.drawn=TRUE;
    paintScene(dc,clip,extents);
    if(!inProject()||shot.mark.active)dimOutside(dc,clip);
    dimCut(dc);
    if(shot.mark.active)paintRegion(dc);
    if(shot.pointerKnown)infoPlate(dc,shot.pointerBox,shot.pointerLabel);
}
static int gripAt(RECT r,POINT p){
    if(p.x<r.left-7||p.x>r.right+7||p.y<r.top-7||p.y>r.bottom+7)return 0;
    int dx=min(7,(r.right-r.left-2)/2),dy=min(7,(r.bottom-r.top-2)/2);
    int x=p.x<=r.left+dx?GRIP_LEFT:p.x>=r.right-dx?GRIP_RIGHT:0;
    int y=p.y<=r.top+dy?GRIP_TOP:p.y>=r.bottom-dy?GRIP_BOTTOM:0;
    return (x|y)?(x|y):GRIP_MOVE;
}
static void setFrameCursor(int grip){
    LPCWSTR id=IDC_CROSS;
    switch(grip){
    case GRIP_MOVE:id=IDC_SIZEALL;break;
    case GRIP_LEFT:case GRIP_RIGHT:id=IDC_SIZEWE;break;
    case GRIP_TOP:case GRIP_BOTTOM:id=IDC_SIZENS;break;
    case GRIP_TOP|GRIP_LEFT:case GRIP_BOTTOM|GRIP_RIGHT:id=IDC_SIZENWSE;break;
    case GRIP_TOP|GRIP_RIGHT:case GRIP_BOTTOM|GRIP_LEFT:id=IDC_SIZENESW;break;
    }
    SetCursor(LoadCursorW(NULL,id));
}
// All review edits start from the initial rectangle and cursor position.
// Reversing the drag after reaching a boundary must restore the original.
static RECT adjustFrame(RECT r,int grip,LONG dx,LONG dy,int ratio){
    SYBox box=syAdjustFrame((SYBox){r.left,r.top,r.right,r.bottom},grip,dx,dy,ratio,shot.ctl->width,shot.ctl->height);
    return (RECT){box.left,box.top,box.right,box.bottom};
}
static BOOL reviewMouse(HWND w,UINT message,POINT p){
    RECT r=selectionRect();p=viewPoint(framePoint(p));
    int grip=shot.grip?shot.grip:gripAt(r,p);
    setFrameCursor(grip);
    if(message==WM_LBUTTONDOWN){
        if(!grip)return FALSE; // outside the reviewed bounds starts a fresh selection
        shot.grip=grip;shot.pressed=p;shot.original=r;
    }else if(shot.grip){
        LONG dx=p.x-shot.pressed.x,dy=p.y-shot.pressed.y;
        RECT next=!dx&&!dy?shot.original:adjustFrame(shot.original,shot.grip,dx,dy,
            GetKeyState(VK_SHIFT)<0?1:shot.decision?cfg.v[FRAME_RATIO]:0);
        if(!EqualRect(&next,&r)){
            shot.start=(POINT){next.left,next.top};shot.last=(POINT){next.right,next.bottom};
            invalidateMark(w);
        }
        if(message==WM_LBUTTONUP){shot.grip=0;redrawBarConfirm(w);}
    }
    return TRUE;
}
static BOOL reviewFrame(HWND w,WPARAM key,LPARAM flags){
    if(!nativeFrame()||!shot.haveFrame)return FALSE;
    if(inProject()&&key=='R')return FALSE;
    RECT screen=frameDesktop();
    if(key=='R'&&!(shot.ctl->afterOptions&(AF_TEXT_ONLY|AF_WINDOW_AREA))&&!renderSource&&!shot.down&&EqualRect(&screen,&lastDesktop)&&!IsRectEmpty(&lastRegion)&&
        (testing||canRepeat())){
        shot.start=(POINT){lastRegion.left,lastRegion.top};shot.last=(POINT){lastRegion.right,lastRegion.bottom};
        shot.review=shot.down=TRUE;InterlockedExchange(&shot.ctl->phase,DRAGGING);
    }else if(!shot.review||shot.grip)return FALSE;
    else if(key==VK_RETURN){
        if(!(flags&(1L<<30)))dragDone();
        return TRUE;
    }else{
        int dx=(key==VK_RIGHT)-(key==VK_LEFT),dy=(key==VK_DOWN)-(key==VK_UP);
        if(!dx&&!dy)return FALSE;
        BOOL first=GetKeyState(VK_CONTROL)<0,second=GetKeyState(VK_SHIFT)<0;
        POINT a=shot.start,b=shot.last;
        if(!second){a.x+=dx;a.y+=dy;}
        if(!first){b.x+=dx;b.y+=dy;}
        if(a.x<0||a.y<0||b.x>shot.ctl->width||b.y>shot.ctl->height||b.x-a.x<3||b.y-a.y<3)return TRUE;
        shot.start=a;shot.last=b;
    }
    invalidateMark(w);return TRUE;
}
#include "LaunchBar.h"
static RECT editorObstruction;
#include "FrameAssist.h"
#include "MarkApi.h"
#include "MarkBar.h"
static void editorBarReset(void);
#include "MarkScene.h"
#include "MarkView.h"
#include "MarkActions.h"
#include "BarOptions.h"
#include "FrameScale.h"
static int currentPercent(void){return ed.scale?ed.scale:cfg.v[EXPORT_SCALE];}
#include "EditorBar.h"
#include "EditorHelp.h"
#include "Ruler.h"
#include "EditorScan.h"
static void studioPaintLayers(HDC dc,RECT r,const RECT *extents){
    paintViewLayers(dc,r,extents);
    if(inStudio()){assistPaint(dc);drawSelection(dc);}
    if(measuring){rulerPaint(dc);if(ed.message[0])infoPlate(dc,ed.notice,ed.message);return;}
    paintLaunchBar(dc,r);
    if(inStudio()){paintEditorBar(dc);markControls(dc,r);optionsPaint(dc,r);scalePaint(dc,r);paintEditorHelp(dc);scanPaint(dc);}
}
static void studioPaint(HDC dc,RECT r){studioPaintLayers(dc,r,NULL);}
#include "FrameCopy.h"
static void presentStudio(HDC dst,RECT r){
    if(!shot.haveFrame||!shot.bgra||!shot.ctl||IsRectEmpty(&r))return;
    // The same update may also include a toolbar or guide off the tile grid.
    // Restore its origin without extending the destination DC's update region.
    if(ed.tileDamage){
        ed.tileDamage=FALSE;
        r.left=r.left/STUDIO_TILE_W*STUDIO_TILE_W;
        r.top=r.top/STUDIO_TILE_H*STUDIO_TILE_H;
    }
    // A thin moving outline can have a desktop-sized bounding box. Never put
    // the undimmed source on screen between the copy and the shading pass.
    int width=min(STUDIO_TILE_W,r.right-r.left),height=min(STUDIO_TILE_H,r.bottom-r.top);
    PaintBuffer buf={0};
    HDC dc=beginBuffer(&buf,dst,(RECT){0,0,width,height});
    if(dc==dst){
        freePaintBuffer(&buf);studioPaint(dst,r);copyGuide(dst);return;
    }
    // The same immutable geometry is visited for every presentation and
    // compositing tile. In particular, a pen extent walks the entire path.
    // Keep only bounds and only for this synchronous paint, never for export.
    RECT extents[MAX_MARKS];
    for(int i=0;i<ed.n;i++)extents[i]=markExtent(ed.list+i);
    for(int y=r.top;y<r.bottom;y+=height)for(int x=r.left;x<r.right;x+=width){
        RECT tile={x,y,min(x+width,r.right),min(y+height,r.bottom)};
        if(!RectVisible(dst,&tile))continue;
        // Narrow a tile to the actual damage (often just a 2 px strip).
        int saved=SaveDC(dst);
        if(saved){
            IntersectClipRect(dst,tile.left,tile.top,tile.right,tile.bottom);
            RECT dirty;if(GetClipBox(dst,&dirty)>NULLREGION)tile=dirty;
            RestoreDC(dst,saved);
        }
        int state=SaveDC(dc);
        SetViewportOrgEx(dc,-tile.left,-tile.top,NULL);
        IntersectClipRect(dc,tile.left,tile.top,tile.right,tile.bottom);
        studioPaintLayers(dc,tile,extents);copyGuide(dc);
        BitBlt(dst,tile.left,tile.top,tile.right-tile.left,tile.bottom-tile.top,dc,tile.left,tile.top,SRCCOPY);
        RestoreDC(dc,state);
    }
    freePaintBuffer(&buf);
}
#ifdef GALLERY_CHECK
// Compare a translated, multi-tile redraw with a single offscreen pass.
static BOOL checkStudioPaint(HDC dc,DWORD *pixels,int stride,int rows){
    int x=47,y=79,w=min(stride-100,2160),h=min(rows-120,1150);
    if(w<200||h<200)return FALSE;
    RECT r={x,y,x+w,y+h};
    SelectionMark old=shot.mark;int kind=ed.kind,n=ed.shapeN;POINT *shape=ed.shape;
    POINT triangle[]={{0,0},{w-51,h/2},{0,h-92}};
    DWORD *ref=malloc(w*h*sizeof(DWORD));if(!ref)return FALSE;
    int saved=SaveDC(dc);IntersectClipRect(dc,x,y,x+w,y+h);
    BOOL ok=TRUE;
    ed.shape=triangle;ed.shapeN=3;
    for(int k=1;k<=4;k++){
        ed.kind=k==4?1:k;shot.mark=(SelectionMark){.active=TRUE,.area={x+31,y+53,x+w-20,y+h-39},.review=k!=4};
        studioPaint(dc,r);copyGuide(dc);GdiFlush();
        for(int j=0;j<h;j++)memcpy(ref+j*w,pixels+(y+j)*stride+x,w*sizeof(DWORD));
        if(k==4){
            // An actual drag updates only a set of narrow strips.
            SelectionMark next=shot.mark;
            shot.mark.area.bottom-=17;shot.mark.area.right-=11;
            studioPaint(dc,r);copyGuide(dc);
            RECT bands[20];int count=changedRegions(&shot.mark,&next,bands);
            shot.mark=next;
            int state=SaveDC(dc);HRGN damage=CreateRectRgn(0,0,0,0);
            for(int i=0;i<count;i++){
                HRGN band=CreateRectRgnIndirect(bands+i);CombineRgn(damage,damage,band,RGN_OR);DeleteObject(band);
            }
            ExtSelectClipRgn(dc,damage,RGN_AND);DeleteObject(damage);
            RECT bounds;GetClipBox(dc,&bounds);presentStudio(dc,bounds);RestoreDC(dc,state);
        }else{
            PatBlt(dc,x,y,w,h,WHITENESS);presentStudio(dc,r);
        }
        GdiFlush();
        int errors=0;
        for(int j=0;j<h;j++)for(int i=0;i<w;i++){
            DWORD a=ref[j*w+i],b=pixels[(y+j)*stride+x+i];
            if(((a^b)&0xffffff)&&errors++<3){
                FILE *f=fopen("dim-test.log","a");
                if(f){fprintf(f,"%d: %d,%d expected %lx got %lx\n",k,x+i,y+j,a,b);fclose(f);}
            }
        }
        FILE *log=fopen("dim-test.log","a");
        if(log){fprintf(log,"pass %d: %dx%d, %d mismatched pixels\n",k,w,h,errors);fclose(log);}
        if(errors)ok=FALSE;
    }
    RestoreDC(dc,saved);free(ref);
    shot.mark=old;ed.kind=kind;ed.shapeN=n;ed.shape=shape;
    return ok;
}
#endif
static LRESULT earlyMessage(HWND w,UINT m,WPARAM a,LPARAM b){
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_PAINT){
        if(inStudio()&&w==shot.early)editorBarUpdate(w);
        PAINTSTRUCT ps;HDC dst=BeginPaint(w,&ps);
        presentStudio(dst,ps.rcPaint);
        EndPaint(w,&ps);return 0;
    }
    if(w!=shot.early||!shot.ctl)return DefWindowProcW(w,m,a,b);
    if(scan.kind&&scanMessage(w,m,a,b))return m==WM_SETCURSOR?TRUE:0;
    if(ed.modal&&(m==WM_CLOSE||m==WM_CANCELMODE||m==WM_DISPLAYCHANGE))return 0;
    if(inProject()){
        if(m==WM_SETFOCUS&&!ed.modal){SetCapture(w);return 0;}
        if(m==WM_KILLFOCUS||m==WM_CAPTURECHANGED||m==WM_CANCELMODE)return 0;
    }
    switch(m){
    case WM_TIMER:if(a==6604){KillTimer(w,a);ed.message[0]=0;barRedraw(w,ed.notice);return 0;}if(a==BAR_TOOLTIP){barTip(w);return 0;}break;
    case WM_CHAR:case WM_KEYDOWN:case WM_SYSKEYDOWN:case WM_KEYUP:case WM_SYSKEYUP:
        if(lb.inspect||lb.escHeld){
            if(a==VK_ESCAPE){
                if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN){lb.escHeld=TRUE;cancelInspect(w);}
                else lb.escHeld=FALSE;
            }
            return 0;
        }
        if(m==WM_SYSKEYDOWN&&a==VK_F4&&(b&(1L<<29))){
            if(!(b&(1L<<30)))cancelEarly();
            return 0;
        }
        if(measuring){rulerKey(w,m,a,b);return 0;}
        if(inStudio()&&editorBarKey(w,m,a,b))return 0;
        if(inStudio()&&optionsKey(w,m,a))return 0;
        if(scaleKey(w,m,a,b))return 0;
        if(studioKey(w,m,a,b))return 0;
        if(m==WM_CHAR)return 0;
        if(a==VK_ESCAPE&&(m==WM_KEYDOWN||m==WM_SYSKEYDOWN))cancelEarly();
        else if(m==WM_KEYDOWN&&!barKey(w,a))reviewFrame(w,a,b);
        return 0;
    case WM_DISPLAYCHANGE:case WM_CAPTURECHANGED:case WM_KILLFOCUS:
        if(ed.modal&&m!=WM_DISPLAYCHANGE)return 0;
        if(m==WM_CAPTURECHANGED&&GetCapture()==w)return 0;
        if(shot.ctl->phase==DRAGGING||shot.ctl->phase==PRESENTED||
           (shot.ctl->phase==STARTING&&m==WM_DISPLAYCHANGE))cancelEarly();
        return 0;
    case WM_CANCELMODE:if(ed.modal)return 0;
        // Only cancel the selection while this surface owns the input.
    case WM_RBUTTONDOWN:case WM_CLOSE:
        if(m==WM_RBUTTONDOWN&&measuring){rulerEnd(w);return 0;}
        if(m==WM_RBUTTONDOWN&&footer.help){editorShowHelp(w,FALSE);return 0;}
        if(m==WM_RBUTTONDOWN&&lb.inspect)cancelInspect(w);
        else if(m==WM_RBUTTONDOWN&&scaleVisible()){
            POINT p={GET_X_LPARAM(b),GET_Y_LPARAM(b)};
            BOOL onBar=barHit(p)!=0;
            closeScale(w);
            if(onBar)optionsMouse(w,m,p,0);
            return 0;
        }
        else if(m==WM_RBUTTONDOWN&&inStudio()&&optionsMouse(w,m,(POINT){GET_X_LPARAM(b),GET_Y_LPARAM(b)},0))return 0;
        else if(m==WM_RBUTTONDOWN&&propsMouse(w,m,(POINT){GET_X_LPARAM(b),GET_Y_LPARAM(b)},0))return 0;
        else if(m==WM_RBUTTONDOWN&&markContext(w,viewPoint((POINT){GET_X_LPARAM(b),GET_Y_LPARAM(b)})))return 0;
        else cancelEarly();
        return 0;
    case WM_SETCURSOR:
        if(measuring){SetCursor(LoadCursorW(NULL,IDC_CROSS));return TRUE;}
        if(footer.help||footer.hot||footer.down){SetCursor(LoadCursorW(NULL,footer.help?IDC_ARROW:IDC_HAND));return TRUE;}
        if(lb.inspect){setFrameCursor(0);return TRUE;}
        if(scaleVisible()){POINT v;BOOL hand=GetCursorPos(&v)&&scaleHit(framePoint(v));
            SetCursor(LoadCursorW(NULL,hand?IDC_HAND:IDC_ARROW));return TRUE;}
        if(optionsVisible()){SetCursor(LoadCursorW(NULL,IDC_ARROW));return TRUE;}
        if(barCursor())return TRUE;
        if(inStudio()){
            POINT pt;
            if(GetCursorPos(&pt)&&markBarHit(framePoint(pt))){
                SetCursor(LoadCursorW(NULL,mbp.sampler?IDC_CROSS:IDC_HAND));return TRUE;
            }
        }
        if(inStudio()&&ed.pick.count){
            POINT p;if(GetCursorPos(&p)&&selectionCursor(viewPoint(framePoint(p))))return TRUE;
        }
        if(shot.review){
            POINT p;if(GetCursorPos(&p)){setFrameCursor(shot.grip?shot.grip:gripAt(selectionRect(),viewPoint(framePoint(p))));return TRUE;}
        }
        setFrameCursor(0);return TRUE;
    case WM_MOUSEWHEEL:{
        if(measuring||footer.help||footer.down)return 0;
        POINT v=framePoint((POINT){GET_X_LPARAM(b),GET_Y_LPARAM(b)});
        int delta=GET_WHEEL_DELTA_WPARAM(a);
        if(!lb.inspect&&!scaleWheel(w,v,delta)&&!optionsMouse(w,m,v,delta)&&!viewWheel(w,v,delta,a))propsMouse(w,m,v,delta);
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:{
        if(!shot.quick)return 0;
        // Use the coordinates from the queued event, including quick press/release
        // pairs queued during the first paint, rather than a later cursor sample.
        DWORD xy=GetMessagePos();
        POINT p={GET_X_LPARAM(xy),GET_Y_LPARAM(xy)};
        Session *s=shot.ctl;
        if(s->left<SHRT_MIN||s->top<SHRT_MIN||s->left+s->width-1>SHRT_MAX||
           s->top+s->height-1>SHRT_MAX)GetCursorPos(&p);
        if(windowArea()&&!shot.haveFrame){earlyWindowInput(m,p);return 0;}
        if(lb.inspect){copyInput(w,m,framePoint(p));return 0;}
        POINT local=framePoint(p);
        if(inStudio()){
            ed.mouse=local;ed.mouseKnown=TRUE;
            if(rulerMouse(w,m,local)||editorBarMouse(w,m,local))return 0;
            if(m==WM_LBUTTONUP&&lb.hidden){lb.hidden=FALSE;barRedraw(w,lb.box);}
            if(lb.visible&&!inProject()){
                BOOL moving=shot.grip||(shot.down&&!shot.review);
                barProximity(w,local,moving&&m!=WM_LBUTTONUP);
            }
            if(scaleMouse(w,m,local))return 0;
            if(optionsVisible()&&optionsMouse(w,m,local,0))return 0;
            BOOL over=(!(shot.grip||(shot.down&&!shot.review))&&barHit(local))||markBarHit(local)||lb.press;
            assistMove(w,local,!inProject()&&viewScale()==1&&!over&&!ed.action&&!ed.text&&studioTool()<=3,
                !inProject()&&viewScale()==1&&!over&&!ed.n&&!ed.action&&studioTool()==1&&!shot.down&&m==WM_MOUSEMOVE);
            if(ed.action){studioMouse(w,m,viewPoint(local));return 0;}
            if(propsMouse(w,m,local,0))return 0;
        }else setPointerPlate(w,local,!barHit(local)&&!lb.press);
        BOOL moving=lb.drag;
        if(launchInput(w,m,local)){
            if(moving&&inStudio())layoutForPick(w);
            return 0;
        }
        if(inProject()&&m==WM_LBUTTONDOWN&&!shot.grip&&!PtInRect(&lb.desktop,viewPoint(local))&&!pickGrip(viewPoint(local))&&!gripAt(selectionRect(),viewPoint(local)))return 0;
        if(studioMouse(w,m,viewPoint(local)))return 0;
        if(shot.review&&reviewMouse(w,m,p))return 0;
        if(m==WM_LBUTTONDOWN){
            shot.review=shot.down=FALSE;setFrameCursor(0);
            earlyPoint(p);shot.start=shot.last;shot.down=TRUE;
            InterlockedExchange(&shot.ctl->phase,DRAGGING);SetCapture(w);invalidateMark(w);
        }else if(shot.down&&!shot.review){
            POINT old=shot.last;earlyPoint(p);
            if(m==WM_LBUTTONUP){
                if(inStudio()&&studioTool()==1&&abs(shot.start.x-shot.last.x)<=2&&abs(shot.start.y-shot.last.y)<=2)
                    assistClick(shot.start);
                if(nativeFrame()&&!finishOnRelease()){
                    RECT r=selectionRect();
                    if(r.right-r.left>=3&&r.bottom-r.top>=3){
                        if(autoCompleteShot()&&shot.decision&&!renderSource)guideUses=2;
                        shot.review=TRUE;shot.start=(POINT){r.left,r.top};shot.last=(POINT){r.right,r.bottom};
                        invalidateMark(w);return 0;
                    }
                }
                dragDone();return 0;
            }
            if(shot.last.x!=old.x||shot.last.y!=old.y)invalidateMark(w);
        }
        return 0;
    }}
    return DefWindowProcW(w,m,a,b);
}
static LRESULT CALLBACK earlyProc(HWND w,UINT m,WPARAM a,LPARAM b){
    LRESULT result=earlyMessage(w,m,a,b);
    if(w==shot.early&&inStudio()&&(m==WM_KEYDOWN||m==WM_SYSKEYDOWN||m==WM_CHAR||
       m==WM_LBUTTONUP||m==WM_LBUTTONDOWN||m==WM_MOUSEWHEEL||m==WM_TIMER||m==WM_RBUTTONDOWN))
        editorBarUpdate(w);
    return result;
}
static void beginEarly(void){
    if(testing)return;
    WNDCLASSW wc={0};wc.hInstance=inst;wc.lpfnWndProc=earlyProc;wc.hCursor=LoadCursorW(NULL,IDC_CROSS);
    wc.lpszClassName=L"SXL_CaptureInput4";
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
    // This tiny input-only window stays outside the desktop while the camera reads it.
    shot.early=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,wc.lpszClassName,L"",WS_POPUP,
        -32000,-32000,1,1,NULL,NULL,inst,NULL);
    if(!shot.early)return;
    shot.accent=tone(2);shot.paper=tone(0);shot.ink=tone(1);
    ShowWindow(shot.early,SW_SHOW);SetForegroundWindow(shot.early);SetFocus(shot.early);
    SetCapture(shot.early);
    if(worker)AllowSetForegroundWindow(GetProcessId(worker));
}
static void frameFailed(void){
    // The worker can report the failure after the input surface has released focus.
    InterlockedExchange(&shot.ctl->phase,FRAME_FAILED);
    selectionFinished();
}
static void displayFrame(void){
    Session *s=shot.ctl;
    if(!s||s->phase==CANCELLED||s->phase==CROPPED)return;
    if((!shot.early&&!testing)||!shot.bgra){frameFailed();return;}
    if(!shot.down)InterlockedExchange(&s->phase,PRESENTED);
    shot.haveFrame=TRUE;shot.drawn=FALSE;shot.contrastFrame=highContrast();
    if(windowArea()){
        ed.scale=densityPercent(densityCount()-1);
        if(shot.windowRelease){
            if(!testing&&(GetCapture()!=shot.early||GetForegroundWindow()!=shot.early||GetFocus()!=shot.early)){
                cancelEarly();return;
            }
            finishWindowInput();
            if(s->phase==CROPPED)return;
        }
    }
    if(shot.source)SelectObject(shot.source,GetStockObject(DEFAULT_GUI_FONT));
    if(nativeFrame())beginLaunchBar();
    shot.mark=selectionMark();
    if(nativeDensity())studioNotice(scaleTip());
    else if((s->afterOptions&AF_DENSE_REQUEST)&&!(s->afterOptions&AF_DENSE_READY))
        studioNotice(currentLanguage?L"HiDPI unavailable · original 1:1":L"HiDPI недоступен · исходный кадр 1:1");
    else if(s->afterOptions&AF_TEXT_ONLY)studioNotice(afterWord(AW_TEXT));
    if(testing){
        HDC dc=CreateCompatibleDC(NULL);void *pixels=NULL;
        HBITMAP bmp=CreateDIBSection(dc,&shot.header,DIB_RGB_COLORS,&pixels,NULL,0);
        if(!bmp||!pixels)errors++;
        else{
            HGDIOBJ old=SelectObject(dc,bmp);RECT clip={0,0,s->width,s->height};
            studioPaint(dc,clip);GdiFlush();
            if(testFramePass>=6&&testFramePass<=9){
                if(lb.raised!=(cfg.raised&&!highContrast()))errors++;
                previewPixels(720+testFramePass,pixels,s->width,lb.box);
            }
#ifdef GALLERY_CHECK
            if(testFramePass==9&&!checkStudioPaint(dc,pixels,s->width,s->height))errors++;
            if(testFramePass>=6&&testFramePass<=10){
                for(int i=0;i<lb.count;i++){
                    int id=lb.order[i];RECT r=lb.key[id];
                    if(IsRectEmpty(&r))continue;
                    int x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
                    COLORREF original=GetPixel(dc,x,y);
                    hoverBar(NULL,id);presentStudio(dc,r);
                    hoverBar(NULL,0);presentStudio(dc,r);
                    if(GetPixel(dc,x,y)!=original)errors++;
                }
            }
#endif
            COLORREF outside=GetPixel(dc,s->width-20,s->height-25);
            if(abs(GetRValue(outside)-10)>1||abs(GetGValue(outside)-104)>1||abs(GetBValue(outside)-160)>1)errors++;
            SelectObject(dc,old);
        }
        if(bmp)DeleteObject(bmp);DeleteDC(dc);return;
    }
    HWND early=shot.early;
    POINT cursor;
    if(GetCursorPos(&cursor)){POINT p=framePoint(cursor);
        if(inStudio())assistMove(early,p,!barHit(p),!barHit(p)&&!shot.down);
        else setPointerPlate(early,p,!barHit(p));
    }
    BOOL placed=SetWindowPos(early,HWND_TOPMOST,s->left,s->top,s->width,s->height,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    if(shot.early!=early)return;
    SetCursor(LoadCursorW(NULL,IDC_CROSS));InvalidateRect(early,NULL,FALSE);UpdateWindow(early);
    if(shot.decision&&shot.early==early){
        RECT client;
        if(!placed||!shot.drawn||!IsWindowVisible(early)||GetCapture()!=early||GetForegroundWindow()!=early||
            GetFocus()!=early||!GetClientRect(early,&client)||client.right!=s->width||client.bottom!=s->height)
            frameFailed();
        else if(shot.scanQr&&shot.review)scanStart(early,SCAN_QR);
    }
}
static void endCapture(void){
    stopEarly();previewComplete();shot.busy=FALSE;
    if(quitAfterSave&&trayWnd){PostMessageW(trayWnd,WM_CLOSE,0,0);return;}
    if(queuedShot&&trayWnd&&!PostMessageW(trayWnd,RUN_QUEUED,0,0))queuedShot=0;
    // Leave the foreground, activation, z-order and settings tab untouched.
    if(mainWnd&&!ui.tab&&IsWindowVisible(mainWnd)&&(!shot.ctl||shot.ctl->phase!=CANCELLED))
        PostMessageW(mainWnd,REFRESH_HISTORY,0,0);
}
static void freeSession(void){
    if(shot.ctl)UnmapViewOfFile(shot.ctl);
    if(shot.section)CloseHandle(shot.section);
    if(shot.wake)CloseHandle(shot.wake);
    if(shot.pngEvent){CloseHandle(shot.pngEvent);shot.pngEvent=NULL;}
    if(shot.dibReady){CloseHandle(shot.dibReady);shot.dibReady=NULL;}
    if(shot.decision){CloseHandle(shot.decision);shot.decision=NULL;}
    if(worker)CloseHandle(worker);
    shot.ctl=NULL;shot.section=NULL;shot.wake=NULL;shot.pid=0;worker=NULL;
}
static void quitIdle(void){
    if(shot.ctl&&InterlockedCompareExchange(&shot.ctl->state,2,1)==1){
        SetEvent(shot.wake);freeSession();
    }
}
static BOOL makeSession(void){
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    shot.section=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,4096,NULL);
    shot.wake=CreateEventW(&sa,FALSE,FALSE,NULL);
    shot.pngEvent=CreateEventW(&sa,FALSE,FALSE,NULL);
    shot.dibReady=CreateEventW(&sa,TRUE,FALSE,NULL);
    shot.ctl=shot.section?MapViewOfFile(shot.section,FILE_MAP_WRITE,0,0,4096):NULL;
    return shot.ctl&&shot.wake;
}
static void allocateCaptureFrame(Session *s,BOOL reuse){
    DWORD size=syScreenFrameBytes(s->width,s->height);
    if(size){
        SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
        shot.pixels=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,(DWORD)size,NULL);
        if(mapFrame(shot.pixels)){
            HANDLE dest=shot.pixels;
            if(!reuse||DuplicateHandle(GetCurrentProcess(),shot.pixels,worker,&dest,0,FALSE,DUPLICATE_SAME_ACCESS))
                s->frame=(INT64)(INT_PTR)dest;
        }
    }
}
static BOOL nextRegion(Session *s){
    if(s->cmd!=MULTI_REGION||s->phase!=CROPPED||s->layoutChanged||shot.pixels||shot.early||!shot.decision)return FALSE;
    RECT old=frameDesktop(),now=virtualDesktop();
    if(!EqualRect(&old,&now))return FALSE;
    ResetEvent(shot.decision);
    s->phase=STARTING;s->frame=s->output=0;s->masked=s->tool=s->percent=0;
    s->afterOptions&=~AF_COMPOSITED;
    allocateCaptureFrame(s,TRUE);
    if(!s->frame){dropPixels();return FALSE;}
    SetHandleInformation(shot.pixels,HANDLE_FLAG_INHERIT,0);
    beginEarly();
    return TRUE;
}
static BOOL beginSession(HWND owner,Entry* entry,HWND target){
    if(shot.busy)return FALSE;
    DWORD extra=entry->id==OCR_REGION?AF_TEXT_ONLY:entry->id==WINDOW_REGION?AF_WINDOW_AREA:
                entry->id==WINDOW_DENSE?(AF_WINDOW_AREA|AF_DENSE_REQUEST):0;
    BOOL forceEdit=entry->id==ANNOTATE_REGION,scanQr=entry->id==QR_REGION;
    if(extra||forceEdit||scanQr)entry=getItem(SY_REGION);
    shot.quick=entry->id==SY_REGION||entry->id==MULTI_REGION||entry->id==SCROLL_REGION;
    if(entry->id!=SY_REGION||!shot.decision)quitIdle();
    BOOL reuse=worker&&WaitForSingleObject(worker,0)==WAIT_TIMEOUT&&shot.ctl&&
        InterlockedCompareExchange(&shot.ctl->state,0,1)==1;
    if(!reuse){
        freeSession();
        if(!makeSession()){freeSession();return FALSE;}
        if(shot.quick){
            SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
            shot.decision=CreateEventW(&sa,FALSE,FALSE,NULL);
            if(!shot.decision){freeSession();return FALSE;}
        }
    }
    shot.forceEdit=forceEdit;shot.scanQr=scanQr;
    if(shot.decision)ResetEvent(shot.decision);
    Session *s=shot.ctl;
    // The explicit monitor protocol is also understood by 0.9 workers.
    // The worker must not sample the mouse a second time or widen the area.
    *s=(Session){.cmd=(LONG)captureWorkerCommand(entry->id),.target=(INT64)(INT_PTR)target,
        .afterOptions=extra|(cfg.fastPng?AF_FAST_PNG:0)|(cfg.after.show?AF_PREVIEW:0)|(cfg.after.clear&&cfg.v[COPY]?AF_EXPIRE:0),
        .decision=(INT64)(INT_PTR)shot.decision,
        .left=GetSystemMetrics(SM_XVIRTUALSCREEN),.top=GetSystemMetrics(SM_YVIRTUALSCREEN),
        .width=GetSystemMetrics(SM_CXVIRTUALSCREEN),.height=GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    if(extra&AF_WINDOW_AREA){
        RECT r;
        if(!target||!GetWindowRect(target,&r)||IsIconic(target)||
           !syScreenRectBytes(r.left,r.top,r.right,r.bottom)||r.right-r.left<96||r.bottom-r.top<64){
            freeSession();report(owner,T(70));return TRUE;
        }
        s->left=r.left;s->top=r.top;s->width=r.right-r.left;s->height=r.bottom-r.top;
        MONITORINFO mi={.cbSize=sizeof(mi)};
        if(GetMonitorInfoW(MonitorFromWindow(target,MONITOR_DEFAULTTONEAREST),&mi)){
            int mw=mi.rcMonitor.right-mi.rcMonitor.left,mh=mi.rcMonitor.bottom-mi.rcMonitor.top;
            s->shortEdge=min(mw,mh);s->longEdge=max(mw,mh);
        }
        if(extra&AF_DENSE_REQUEST)s->nativeDpi=windowDensity(target,r);
        if(s->nativeDpi||!s->shortEdge||s->longEdge>32767||s->shortEdge>=2880||s->longEdge>=5120)
            s->afterOptions&=~AF_DENSE_REQUEST;
    }
    if(!fillCaptureTarget(s,entry->id)){freeSession();report(owner,captureLabel(DISPLAY_CHANGED));return TRUE;}
    if(shot.quick){
        allocateCaptureFrame(s,reuse);
        if(!s->frame){
            dropPixels();
            if(reuse){InterlockedExchange(&s->state,2);SetEvent(shot.wake);}
            freeSession();report(owner,P(38));return TRUE;
        }
    }
    shot.busy=TRUE;
    if(!testing&&s->cmd==SY_REGION)recentTimes.start=testMicros();
    if(!reuse){
        WCHAR args[MAX_PATH+180];STARTUPINFOW si={0};si.cb=sizeof(si);PROCESS_INFORMATION pi={0};
        StringCchPrintfW(args,ARRAYSIZE(args),L"\"%s\" %s %llu %llu %llu",engine,testing?L"--session-test":L"session",(UINT64)(UINT_PTR)owner,
            (UINT64)(UINT_PTR)shot.section,(UINT64)(UINT_PTR)shot.wake);
        HANDLE inherit[]={shot.section,shot.wake,shot.pngEvent,shot.dibReady,shot.decision,shot.pixels};
        if(!startCaptureProcess(engine,args,0,si,inherit,ARRAYSIZE(inherit),&pi)){
            endCapture();freeSession();return FALSE;
        }
        worker=pi.hProcess;shot.pid=pi.dwProcessId;CloseHandle(pi.hThread);
        SetHandleInformation(shot.section,HANDLE_FLAG_INHERIT,0);
        SetHandleInformation(shot.wake,HANDLE_FLAG_INHERIT,0);
        if(shot.pngEvent)SetHandleInformation(shot.pngEvent,HANDLE_FLAG_INHERIT,0);
        if(shot.dibReady)SetHandleInformation(shot.dibReady,HANDLE_FLAG_INHERIT,0);
        if(shot.decision)SetHandleInformation(shot.decision,HANDLE_FLAG_INHERIT,0);
    }
    if(shot.pixels)SetHandleInformation(shot.pixels,HANDLE_FLAG_INHERIT,0);
    if(shot.quick)beginEarly();
    AllowSetForegroundWindow(shot.pid);
    if(reuse)SetEvent(shot.wake);
    return TRUE;
}
// The second command captures the current toolbar without changing the original selection.
static BOOL captureOverlay(UINT cmd){
    Session *s=shot.ctl;
    if(s&&!shot.scanQr&&!scan.kind&&shot.busy&&shot.decision&&shot.haveFrame&&!ed.action&&!ed.modal&&
        (s->phase==PRESENTED||s->phase==DRAGGING)&&(cmd==109||cmd==110))
        return inspectFrame(cmd);
    return FALSE;
}
#include "AfterShot.h"
static LRESULT sessionEvent(UINT m,WPARAM pid){
    if(!shot.ctl||shot.pid!=(DWORD)pid||!shot.busy)return m==FRAME_READY?CANCELLED:0;
    Session *s=shot.ctl;
    BOOL measured=!testing&&s->cmd==SY_REGION&&s->phase==CROPPED&&recentTimes.confirmed;
    if(m==SHOT_PNG){if(measured)recentTimes.png=testMicros()-recentTimes.confirmed;renderEarlyClip(FALSE);return 1;}
    if(m==NEXT_REGION)return nextRegion(s);
    if(m==SHOT_COPIED)return (s->afterOptions&AF_EXPIRE)&&armShotClear(s->revision);
    if(m==SHOT_PREVIEW){
        if(s->afterOptions&AF_TEXT_ONLY){
            ShotData *p=openShotData(s);
            if(!p)return FALSE;
            BOOL started=recognizeShot(p,s->ocrSequence);
            shotRelease(&p->object);return started;
        }
        if(measured&&!recentTimes.preview)recentTimes.preview=testMicros()-recentTimes.confirmed;
        return (s->afterOptions&AF_PREVIEW)&&receivePreview(s);
    }
    if(m==SHOT_SAVED){
        if(measured)recentTimes.saved=testMicros()-recentTimes.confirmed;
        if(s->file[0]&&!s->file[MAX_PATH-1]){
            StringCchCopyW(latestShot,MAX_PATH,s->file);
            if(mainWnd&&workspacePage(ui.tab))PostMessageW(mainWnd,WM_APP+136,0,0);
            if(!testing)alRecordShot(latestShot);
            if(!testing&&published&&published->w&&!published->file.path[0]&&alIdentify(latestShot,&published->file)){
                cardLayout(published,FALSE);InvalidateRect(published->w,NULL,FALSE);
            }
        }
        return TRUE;
    }
    if(m==CHECK_LAYOUT){
        RECT expected=frameDesktop(),actual=virtualDesktop();
        return !s->layoutChanged&&EqualRect(&expected,&actual)&&
            ((s->cmd!=CHOOSE_MONITOR&&s->cmd!=SY_MONITOR)||monitorFrameMatches(s,actual))&&(s->cmd!=SY_REPEAT||canRepeat());
    }
    if(m==FRAME_READY){
        if(!testing&&s->cmd==SY_REGION)recentTimes.frame=testMicros()-recentTimes.start;
        if(testing){
            testReady=testMicros()-testStart;
            if(!shot.bgra||((DWORD*)shot.bgra)[40]!=0xff0c82c8u)errors++;
            if(testStep!=3&&testStep!=4){
                shot.accent=tone(2);shot.paper=tone(0);shot.ink=tone(1);
                displayFrame();
                if(shot.decision){
                    // Trigger the same native interaction paths used by the live editor.
                    if(currentPercent()!=100||scaleVisible()){errors++;cancelEarly();return CANCELLED;}
                    shot.start=(POINT){32,60};shot.last=testFramePass>=9?(POINT){213,185}:(POINT){212,186};
                    shot.down=shot.review=TRUE;shot.mark=selectionMark();
                    InterlockedExchange(&s->phase,DRAGGING);
                    if(!inspectFrame(109)){errors++;cancelEarly();return CANCELLED;}
                    cancelInspect(NULL);
                    if(!shot.review||lb.inspect||s->phase!=DRAGGING||!renderCopy(lb.box,109)){
                        errors++;cancelEarly();return CANCELLED;
                    }
                    RECT key=lb.key[8];POINT center={(key.left+key.right)/2,(key.top+key.bottom)/2};
                    if(barHit(center)!=8){errors++;cancelEarly();return CANCELLED;}
                    launchInput(NULL,WM_LBUTTONDOWN,center);launchInput(NULL,WM_LBUTTONUP,center);
                    studioMouse(NULL,WM_LBUTTONDOWN,(POINT){54,93});
                    studioMouse(NULL,WM_MOUSEMOVE,(POINT){89,125});
                    studioMouse(NULL,WM_LBUTTONUP,(POINT){154,144});
                    if(ed.n!=1||ed.list[0].tool!=8||s->phase!=DRAGGING){errors++;cancelEarly();return CANCELLED;}
                    undoMark(NULL,FALSE);if(ed.n)errors++;undoMark(NULL,TRUE);if(ed.n!=1)errors++;
                    if(testFramePass>=9){
                        int idx=testFramePass-9;
                        RECT k=lb.key[LB_SCALE];POINT at={(k.left+k.right)/2,(k.top+k.bottom)/2};
                        if(barHit(at)!=LB_SCALE){errors++;cancelEarly();return CANCELLED;}
                        launchInput(NULL,WM_LBUTTONDOWN,at);launchInput(NULL,WM_LBUTTONUP,at);
                        if(!scaleVisible()){errors++;cancelEarly();return CANCELLED;}
                        k=zoomPick.key[idx];at=(POINT){(k.left+k.right)/2,(k.top+k.bottom)/2};
                        scaleMouse(NULL,WM_MOUSEMOVE,at);scaleMouse(NULL,WM_LBUTTONDOWN,at);scaleMouse(NULL,WM_LBUTTONUP,at);
                        if(scaleVisible()||currentPercent()!=scaleSteps[idx]||!shot.review||studioTool()!=8||
                           ed.n!=1||s->phase!=DRAGGING||ed.pick.focus!=1){errors++;cancelEarly();return CANCELLED;}
                    }
                    if(testFramePass==7)ed.kind=2;
                    if(testFramePass==8){
                        ed.kind=3;ed.shapeBase=selectionRect();
                        POINT diamond[]={{122,60},{212,123},{122,186},{32,123}};
                        for(int i=0;i<4;i++)pushPoint(&ed.path,&ed.pathN,&ed.pathCap,diamond[i]);
                    }
                    ULONGLONG before=testMicros();
                    Scratch z={0};
                    if(!makeScratch(&z,selectionRect(),NULL))errors++;
                    else{
                        SetViewportOrgEx(z.c.dc,-32,-60,NULL);
                        studioPaint(z.c.dc,selectionRect());GdiFlush();
                        DWORD pixel=z.c.pixels[58*z.c.w+73];
                        if((pixel&0xffffff)==0x0c82c8)errors++;
                    }
                    testRender=testMicros()-before;
                    Stats mem={0};K32GetProcessMemoryInfo(GetCurrentProcess(),&mem,sizeof(mem));
                    testActiveWS=mem.privatews/1048576.;
                    dropScratch(&z);
                    barKey(NULL,VK_RETURN);
                }else cancelEarly();
            }
            if(testStep==3){
                    shot.start=(POINT){23,18};shot.last=(POINT){113,63};
                    shot.review=shot.down=TRUE;InterlockedExchange(&s->phase,DRAGGING);
                    // Main and extended Enter share VK_RETURN. Neither depends
                    // on toolbar visibility or the automatic mouse-up setting.
                    if(shot.decision&&testFramePass>=3){
                        shot.haveFrame=TRUE;reviewFrame(NULL,VK_RETURN,testFramePass==5?1L<<24:0);
                    }else dragDone();
            }else if(testStep==4)cancelEarly();
        }else displayFrame();
        return s->phase;
    }
    if(m==FINISHED){endCapture();return 1;}
    return 0;
}

