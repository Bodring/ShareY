#pragma once
// Recording indicators are stationary, click-through strips in physical
// screen coordinates. No window, even a transparent one, covers a captured
// pixel. Unrelated monitors stay clear and no desktop bitmap is required.
#define REC_BOUNDS_CLASS L"ShareY_RecordingBounds_1"
#define REC_BOUNDS_STYLE (WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST)
enum { REC_SHADE_ALPHA=56 };
typedef struct {
    RECT box; // screen coordinates
    POINT origin; // unclipped frame origin relative to this strip
    BOOL edge,vertical;
    HWND window;
} RecBand;
typedef struct RecBands {
    struct RecBands *next;
    int count;
    RecBand band[8];
} RecBands;
static RecBands *recIndicators;
static HBRUSH recDashes[2];

// The vertical edges own the four corner pixels, just as in drawAntEdges.
static void recPartition(RecBands *out,RECT outer,RECT inner,BOOL edge,RECT frame){
    RECT parts[]={
        {inner.left,outer.top,inner.right,inner.top},
        {inner.left,inner.bottom,inner.right,outer.bottom},
        {outer.left,outer.top,inner.left,outer.bottom},
        {inner.right,outer.top,outer.right,outer.bottom}
    };
    for(int i=0;i<4;i++){
        RECT r=parts[i];
        if(IsRectEmpty(&r))continue;
        RecBand *b=&out->band[out->count++];
        b->box=r;b->edge=edge;b->vertical=i>=2;
        b->origin=(POINT){frame.left-r.left,frame.top-r.top};
    }
}
static void recPlanBands(RecBands *out,RECT display,RECT area,BOOL border,BOOL dim){
    RECT cut,frame=area,visible;
    out->count=0;
    if(!IntersectRect(&cut,&display,&area))return;
    // The reference stroke is one physical pixel, independent of UI scaling.
    // Move it one pixel outward to keep every recorded pixel unobscured.
    if(border)InflateRect(&frame,1,1);
    if(!IntersectRect(&visible,&display,&frame))return;
    if(dim)recPartition(out,display,visible,FALSE,frame);
    if(border)recPartition(out,visible,cut,TRUE,frame);
}
// RegionPaint.h's static 10 px pattern, tinted recording red. The brush
// starts at the common frame origin, including across monitor boundaries.
static HBRUSH recDashBrush(int axis){
    if(recDashes[axis])return recDashes[axis];
    struct {BITMAPINFOHEADER head;DWORD pixels[100];} pattern={.head={
        .biSize=sizeof(BITMAPINFOHEADER),.biWidth=10,.biHeight=-10,.biBitCount=32,
        .biPlanes=1,.biCompression=BI_RGB}};
    for(int i=0;i<100;i++){
        int offset=axis?i/10:i%10;
        pattern.pixels[i]=offset%5==0?0xff8c272a:offset<5?0xff190707:0xffff474d;
    }
    recDashes[axis]=CreateDIBPatternBrushPt(&pattern,DIB_RGB_COLORS);
    return recDashes[axis];
}
// The picker draws both pairs of edges. A live strip needs only one.
static BOOL recPaintDashes(HDC dc,RECT r,POINT origin,BOOL vertical){
    HBRUSH brush=recDashBrush(vertical?1:0);
    POINT old;
    if(!brush||!LPtoDP(dc,&origin,1)||!SetBrushOrgEx(dc,origin.x,origin.y,&old))return FALSE;
    HGDIOBJ prev=SelectObject(dc,brush);
    BOOL ok=FALSE;
    if(prev){
        int w=r.right-r.left,h=r.bottom-r.top;
        ok=PatBlt(dc,r.left,r.top,vertical?1:w,vertical?h:1,PATCOPY);
        if(vertical&&w>1)ok&=PatBlt(dc,r.right-1,r.top,1,h,PATCOPY);
        if(!vertical&&h>1)ok&=PatBlt(dc,r.left,r.bottom-1,w,1,PATCOPY);
        SelectObject(dc,prev);
    }
    SetBrushOrgEx(dc,old.x,old.y,NULL);
    return ok;
}
static void recPickEdges(HDC dc,RECT r){
    POINT origin={r.left,r.top};
    if(IsRectEmpty(&r))return;
    if(recPaintDashes(dc,r,origin,FALSE)&&recPaintDashes(dc,r,origin,TRUE))return;
    COLORREF old=SetDCBrushColor(dc,RGB(255,71,77));
    FrameRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc,old);
}
static BOOL recPaintBand(HDC dc,const RecBand *b){
    RECT local={0,0,b->box.right-b->box.left,b->box.bottom-b->box.top};
    if(b->edge&&recPaintDashes(dc,local,b->origin,b->vertical))return TRUE;
    COLORREF old=SetDCBrushColor(dc,b->edge?RGB(255,71,77):RGB(10,13,20));
    BOOL ok=FillRect(dc,&local,(HBRUSH)GetStockObject(DC_BRUSH))!=0;
    SetDCBrushColor(dc,old);
    return ok;
}
// One upload per stationary strip. The compositor retains the image while
// the window is alive. Release the temporary DIB before creating the next one.
static BOOL recPresentBand(const RecBand *b){
    RecSurface surface={0};
    if(!recMakeSurface(&surface,b->box.right-b->box.left,b->box.bottom-b->box.top))return FALSE;
    BOOL ok=recPaintBand(surface.dc,b)&&GdiFlush()&&
        recCommitSurface(b->window,&surface,b->edge?255:REC_SHADE_ALPHA,FALSE,NULL);
    recDropSurface(&surface);
    return ok;
}
static LRESULT CALLBACK recBandProc(HWND w,UINT msg,WPARAM a,LPARAM l){
    switch(msg){
    case WM_NCCREATE:
        SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)l)->lpCreateParams);
        return TRUE;
    case WM_NCHITTEST:return HTTRANSPARENT;
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:ValidateRect(w,NULL);return 0;
    case WM_DPICHANGED:return 0; // accept no automatic resizing into the recording
    case WM_DISPLAYCHANGE:ShowWindow(w,SW_HIDE);return 0;
    case WM_NCDESTROY:{
        RecBand *b=(RecBand*)GetWindowLongPtrW(w,GWLP_USERDATA);
        if(b)b->window=NULL;
        break;
    }}
    return DefWindowProcW(w,msg,a,l);
}
static void recDropDashes(void){
    for(int i=0;i<2;i++)if(recDashes[i]){DeleteObject(recDashes[i]);recDashes[i]=NULL;}
}
static void recHideBounds(void){
    while(recIndicators){
        RecBands *set=recIndicators;recIndicators=set->next;
        for(int i=0;i<set->count;i++)if(set->band[i].window)DestroyWindow(set->band[i].window);
        HeapFree(GetProcessHeap(),0,set);
    }
    recDropDashes();
}
static BOOL CALLBACK recBandMonitor(HMONITOR mon,HDC dc,LPRECT screen,LPARAM count){
    (void)mon;(void)dc;
    RECT display,visible;
    if(!IntersectRect(&display,screen,&rec.desktop)||!IntersectRect(&visible,&rec.area,&display)||
       EqualRect(&display,&visible))return TRUE;
    RecBands *set=(RecBands*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(RecBands));
    if(!set)return FALSE;
    set->next=recIndicators;recIndicators=set;
    recPlanBands(set,display,rec.area,videoValue(rec.hasOptions?&rec.options:&cfg.video,VID_FRAME),videoValue(rec.hasOptions?&rec.options:&cfg.video,VID_SHADE));
    for(int i=0;i<set->count;i++){
        RecBand *b=&set->band[i];RECT r=b->box,actual;
        HWND w=CreateWindowExW(REC_BOUNDS_STYLE,REC_BOUNDS_CLASS,L"",WS_POPUP,
            r.left,r.top,r.right-r.left,r.bottom-r.top,NULL,NULL,inst,b);
        b->window=w;
        if(!w||!recPresentBand(b)||!GetWindowRect(w,&actual)||!EqualRect(&r,&actual))return FALSE;
        (*(int*)count)++;
    }
    return TRUE;
}
static BOOL recShowBounds(void){
    recHideBounds();
    if(testing||(!videoValue(rec.hasOptions?&rec.options:&cfg.video,VID_FRAME)&&!videoValue(rec.hasOptions?&rec.options:&cfg.video,VID_SHADE)))return TRUE;
    WNDCLASSW wc={0};wc.hInstance=inst;wc.lpfnWndProc=recBandProc;wc.lpszClassName=REC_BOUNDS_CLASS;
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return FALSE;
    int count=0;
    if(!EnumDisplayMonitors(NULL,NULL,recBandMonitor,(LPARAM)&count))goto fail;
    if(!count)return TRUE; // full monitors have no exterior pixels
    HDWP batch=BeginDeferWindowPos(count);
    if(!batch)goto fail;
    for(RecBands *set=recIndicators;set;set=set->next)for(int i=0;i<set->count;i++){
        batch=DeferWindowPos(batch,set->band[i].window,HWND_TOPMOST,0,0,0,0,
            SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOOWNERZORDER);
        if(!batch)goto fail;
    }
    if(EndDeferWindowPos(batch))return TRUE;
fail:
    recHideBounds();return FALSE;
}
