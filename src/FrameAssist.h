#pragma once
// One visibility snapshot per frozen desktop. Cache only clipped rectangles,
// never window titles, handles or pixels from other applications.
enum { ASSIST_MAX_WINDOWS=512, ASSIST_SIDE=13, ASSIST_PROBE=6607 };
static struct {
    RECT windows[ASSIST_MAX_WINDOWS],cell,hover,tag,monitor,loupe;
    int count,hit,scale,cellSize;
    int zoom,wheel,cells;
    COLORREF color;
    WCHAR hex[12],factor[12];
    BOOL inverted;
    BOOL ready,deferred;
    UINT_PTR timer;
    POINT requested;
    HFONT font;
    POINT mouse;
    WCHAR title[48],coords[64];
} assist;

static void assistReset(void){
    if(assist.timer&&shot.early)KillTimer(shot.early,assist.timer);
    if(assist.font)DeleteObject(assist.font);
    ZeroMemory(&assist,sizeof(assist));
}
static void assistAdd(RECT desktopRect){
    RECT visible,desktop=frameDesktop();
    if(assist.count>=ASSIST_MAX_WINDOWS||!IntersectRect(&visible,&desktop,&desktopRect)
       ||visible.right-visible.left<3||visible.bottom-visible.top<3)return;
    OffsetRect(&visible,-desktop.left,-desktop.top);
    assist.windows[assist.count++]=visible;
}
static BOOL CALLBACK assistWindow(HWND window,LPARAM shell){
    if(window==shot.early||window==(HWND)shell||!IsWindowVisible(window)||IsIconic(window))return TRUE;
    DWORD pid=0;
    if(!GetWindowThreadProcessId(window,&pid)||(pid==GetCurrentProcessId()&&window!=mainWnd))return TRUE;
    LONG_PTR ex=GetWindowLongPtrW(window,GWL_EXSTYLE);
    if(ex&WS_EX_TRANSPARENT)return TRUE;
    // Ignore invisible tool surfaces, disabled animation layers and shells.
    if(ex&WS_EX_LAYERED){
        BYTE opacity=255;DWORD flags=0;
        if(GetLayeredWindowAttributes(window,NULL,&opacity,&flags)&&(flags&LWA_ALPHA)&&!opacity)return TRUE;
    }
    WCHAR cls[64]={0};
    GetClassNameW(window,cls,ARRAYSIZE(cls));
    if(!lstrcmpiW(cls,L"Progman")||!lstrcmpiW(cls,L"WorkerW")||
       !lstrcmpiW(cls,L"tooltips_class32")||!lstrcmpiW(cls,L"SysShadow"))return TRUE;
    DWORD cloaked=0;
    if(SUCCEEDED(DwmGetWindowAttribute(window,DWMWA_CLOAKED,&cloaked,sizeof(cloaked)))&&cloaked)return TRUE;
    RECT r={0};
    if((FAILED(DwmGetWindowAttribute(window,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof(r)))||IsRectEmpty(&r))&&
       !GetWindowRect(window,&r))return TRUE;
    assistAdd(r);
    return assist.count<ASSIST_MAX_WINDOWS;
}
static POINT assistClamp(POINT p){
    return (POINT){max(0,min(p.x,shot.ctl->width-1)),max(0,min(p.y,shot.ctl->height-1))};
}
static BOOL assistFind(POINT p,RECT *out){
    if(!shot.ctl||(shot.ctl->afterOptions&AF_WINDOW_AREA)||!nativeFrame()||!cfg.v[DETECT])return FALSE;
    if(!assist.ready){
        assist.ready=TRUE;
        if(!testing)EnumWindows(assistWindow,(LPARAM)GetShellWindow());
    }
    p=assistClamp(p);
    if(!PtInRect(&assist.cell,p)){
        // Within this cell no window higher in the z order can cover the hit.
        // Most movements need only a single rectangle test, even on the desktop.
        RECT cell={0,0,shot.ctl->width,shot.ctl->height};assist.hit=-1;
        for(int i=0;i<assist.count;i++){
            RECT win=assist.windows[i];
            if(p.x<win.left)cell.right=min(cell.right,win.left);
            else if(p.x>=win.right)cell.left=max(cell.left,win.right);
            else if(p.y<win.top)cell.bottom=min(cell.bottom,win.top);
            else if(p.y>=win.bottom)cell.top=max(cell.top,win.bottom);
            else{
                RECT hit;IntersectRect(&hit,&cell,&win);
                cell=hit;assist.hit=i;break;
            }
        }
        assist.cell=cell;
    }
    if(assist.hit<0)return FALSE;
    *out=assist.windows[assist.hit];return TRUE;
}
static void assistDamage(HWND w){
    if(IsRectEmpty(&assist.hover))return;
    SelectionMark mark={.area=assist.hover,.tag=assist.tag,.active=TRUE};
    RECT bands[5];int n=markBands(&mark,bands);
    for(int i=0;i<n;i++)barRedraw(w,bands[i]);
}
static BOOL assistClick(POINT p){
    RECT hit;
    if(!assistFind(p,&hit))return FALSE;
    assistDamage(shot.early);
    SetRectEmpty(&assist.hover);SetRectEmpty(&assist.tag);
    shot.start=(POINT){hit.left,hit.top};shot.last=(POINT){hit.right,hit.bottom};
    return TRUE;
}
static int assistPx(int n){return MulDiv(n,assist.scale,100);}
static void assistMonitor(POINT p){
    if(PtInRect(&assist.monitor,p))return;
    Session *s=shot.ctl;
    RECT bounds={0,0,s->width,s->height};
    UINT x=96,y=96;
    if(!testing){
        POINT anchor={p.x+s->left,p.y+s->top};
        HMONITOR display=MonitorFromPoint(anchor,MONITOR_DEFAULTTONEAREST);
        MONITORINFO info={.cbSize=sizeof(info)};
        if(GetMonitorInfoW(display,&info)){
            RECT visible;OffsetRect(&info.rcMonitor,-s->left,-s->top);
            if(IntersectRect(&visible,&bounds,&info.rcMonitor))bounds=visible;
            if(FAILED(GetDpiForMonitor(display,MDT_EFFECTIVE_DPI,&x,&y)))x=96;
        }
    }
    assist.monitor=bounds;
    int scale=max(75,min(400,MulDiv(100,x,96)));
    if(assist.scale!=scale){
        if(assist.font)DeleteObject(assist.font);
        assist.scale=scale;
        assist.font=appFontPx(assistPx(12),FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);
    }
}
static RECT assistPlace(POINT p,int width,int height){
    RECT b=assist.monitor;
    if(width>b.right-b.left||height>b.bottom-b.top)return (RECT){0};
    int gap=assistPx(18),best=INT_MAX;RECT choice={0};
    // Keep the pointer clear and avoid covering the toolbar or dimensions tag.
    for(int i=0;i<8;i++){
        int x=(i&1)?p.x-gap-width:p.x+gap,y=(i&2)?p.y-gap-height:p.y+gap;
        if(i==4||i==5)y=p.y-height/2;
        if(i==6||i==7){x=p.x-width/2;y=i==6?p.y+gap:p.y-gap-height;}
        int cx=max(b.left,min(x,b.right-width)),cy=max(b.top,min(y,b.bottom-height));
        RECT r={cx,cy,cx+width,cy+height},unused;
        int score=abs(x-cx)+abs(y-cy)+(i>=4?gap:0);
        if(PtInRect(&r,p))continue;
        if(lb.visible&&!lb.hidden&&IntersectRect(&unused,&r,&lb.box))score+=5000;
        if(IntersectRect(&unused,&r,&lb.tip)||IntersectRect(&unused,&r,&assist.tag))score+=2000;
        if(shot.mark.active&&IntersectRect(&unused,&r,&shot.mark.tag))score+=1000;
        if(IntersectRect(&unused,&r,&editorObstruction))score+=2000;
        if(score<best){choice=r;best=score;}
        if(!best)break;
    }
    return choice;
}
static void assistMove(HWND w,POINT p,BOOL visible,BOOL allowWindow);
static void CALLBACK assistProbe(HWND w,UINT message,UINT_PTR id,DWORD time){
    (void)message;(void)time;
    if(w!=shot.early||!w||id!=assist.timer)return;
    KillTimer(w,id);assist.timer=0;
    if(!shot.ctl||!shot.haveFrame||shot.down||assist.ready||lb.inspect||lb.press||shot.ctl->tool>1)return;
    assistMove(w,assist.requested,TRUE,TRUE);
}
static void assistMove(HWND w,POINT p,BOOL visible,BOOL allowWindow){
    if(!shot.ctl||!shot.haveFrame)return;
    p=assistClamp(p);
    RECT hover={0};int scale=assist.scale;
    BOOL detect=visible&&allowWindow&&!shot.down&&nativeFrame()&&cfg.v[DETECT];
    if(assist.timer&&!detect){KillTimer(w,assist.timer);assist.timer=0;}
    // Keep DWM enumeration off the first-paint path. The single deferred
    // callback also supports a stationary pointer. A click never waits on it.
    if(detect&&!assist.ready&&!assist.deferred&&!shot.drawn&&w&&!testing){
        assist.deferred=TRUE;
        assist.timer=SetTimer(w,ASSIST_PROBE,USER_TIMER_MINIMUM,assistProbe);
    }
    if(detect){
        if(assist.timer)assist.requested=p;
        else assistFind(p,&hover);
    }
    BOOL zoom=visible&&nativeFrame()&&(!!cfg.v[MAGNIFIER]!=assist.inverted)&&shot.bgra;
    if(zoom||!IsRectEmpty(&hover))assistMonitor(p);
    if(scale!=assist.scale||!EqualRect(&hover,&assist.hover)){
        assistDamage(w);assist.hover=hover;SetRectEmpty(&assist.tag);
        if(!IsRectEmpty(&hover)){
            int width=assistPx(118),height=assistPx(24),gap=assistPx(6);
            int x=max(hover.left,assist.monitor.left)+gap,y=max(hover.top,assist.monitor.top)+gap;
            if(hover.right-x>=width&&hover.bottom-y>=height&&assist.monitor.right-x>=width&&assist.monitor.bottom-y>=height)
                assist.tag=(RECT){x,y,x+width,y+height};
            StringCchPrintfW(assist.title,ARRAYSIZE(assist.title),L"%ld × %ld",hover.right-hover.left,hover.bottom-hover.top);
            assistDamage(w);
        }
    }
    if(!assist.zoom)assist.zoom=loupeStep(cfg.lensZoom,0,FALSE);
    RECT old=assist.loupe;
    if(zoom){
        int cell=max(1,assistPx(assist.zoom)),pad=assistPx(5);
        int count=loupeCells(assist.zoom),grid=cell*count;
        int width=max(assistPx(132),grid+2*pad),height=grid+pad+assistPx(47);
        RECT next=assistPlace(p,width,height);
        if(assist.cellSize==cell&&assist.mouse.x==p.x&&assist.mouse.y==p.y&&
           scale==assist.scale&&!IsRectEmpty(&next)&&EqualRect(&old,&next))return;
        assist.mouse=p;assist.cells=count;assist.cellSize=cell;
        assist.loupe=next;
        // BGRA is the original display-referred (including HDR tone mapping)
        // frame, before dimming, guides, selection borders or annotations.
        DWORD bgra=((const DWORD*)shot.bgra)[(size_t)p.y*shot.ctl->width+p.x];
        assist.color=RGB(bgra>>16,bgra>>8,bgra);
        StringCchPrintfW(assist.hex,ARRAYSIZE(assist.hex),L"#%06lX",bgra&0xffffffUL);
        StringCchPrintfW(assist.factor,ARRAYSIZE(assist.factor),L"%d×",assist.zoom);
        StringCchPrintfW(assist.coords,ARRAYSIZE(assist.coords),L"%ld, %ld",p.x+shot.ctl->left,p.y+shot.ctl->top);
    }else{
        SetRectEmpty(&assist.loupe);assist.wheel=0;
    }
    if(!IsRectEmpty(&old)){InflateRect(&old,2,2);barRedraw(w,old);}
    if(!IsRectEmpty(&assist.loupe)){RECT fresh=assist.loupe;InflateRect(&fresh,2,2);barRedraw(w,fresh);}
    setPointerPlate(w,p,visible&&IsRectEmpty(&assist.loupe));
}
static void assistText(HDC dc,RECT r,LPCWSTR text){
    HGDIOBJ old=SelectObject(dc,assist.font?(HGDIOBJ)assist.font:GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,shot.ink);
    DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
    SelectObject(dc,old);
}
static void assistPaint(HDC dc){
    if(!shot.ctl||!shot.haveFrame)return;
    RECT win=assist.hover,lens=assist.loupe;
    BOOL highlight=!shot.down&&!IsRectEmpty(&win)&&RectVisible(dc,&win);
    BOOL zoom=shot.bgra&&!IsRectEmpty(&lens)&&RectVisible(dc,&lens);
    if(!highlight&&!zoom)return;
    int saved=SaveDC(dc);
    HBRUSH brush=(HBRUSH)GetStockObject(DC_BRUSH);
    COLORREF paper=mix(shot.paper,shot.ink,3),edge=mix(paper,shot.ink,24);
    if(highlight){
        SetDCBrushColor(dc,shot.accent);FrameRect(dc,&win,brush);
        if(!IsRectEmpty(&assist.tag)&&RectVisible(dc,&assist.tag)){
            barBox(dc,assist.tag,assistPx(5),paper,edge);
            assistText(dc,assist.tag,assist.title);
        }
    }
    if(zoom){
        int count=assist.cells,cell=assist.cellSize,side=cell*count,half=count/2;
        int x=lens.left+(lens.right-lens.left-side)/2,y=lens.top+assistPx(5);
        DWORD samples[ASSIST_SIDE*ASSIST_SIDE];
        // Keep the center at the pointer. Replicate the border of the active
        // monitor instead of sampling a neighbouring display or a desktop gap.
        RECT b=assist.monitor;
        for(int j=0;j<count;j++){
            int sy=max(b.top,min(b.bottom-1,assist.mouse.y+j-half));
            const DWORD *row=(const DWORD*)shot.bgra+(size_t)sy*shot.ctl->width;
            for(int i=0;i<count;i++){
                int sx=max(b.left,min(b.right-1,assist.mouse.x+i-half));
                samples[j*count+i]=row[sx];
            }
        }
        BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=count,.biHeight=-count,
                                   .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
        barBox(dc,lens,assistPx(6),paper,edge);
        SetStretchBltMode(dc,COLORONCOLOR);
        StretchDIBits(dc,x,y,side,side,0,0,count,count,samples,&bi,DIB_RGB_COLORS,SRCCOPY);
        if(cfg.lensGrid){
            SetDCBrushColor(dc,mix(shot.paper,shot.ink,45));
            for(int i=1;i<count;i++){
                RECT v={x+i*cell,y,x+i*cell+1,y+side},h={x,y+i*cell,x+side,y+i*cell+1};
                FillRect(dc,&v,brush);FillRect(dc,&h,brush);
            }
        }
        RECT focus={x+half*cell,y+half*cell,x+(half+1)*cell,y+(half+1)*cell};
        InflateRect(&focus,1,1);SetDCBrushColor(dc,RGB(0,0,0));FrameRect(dc,&focus,brush);
        InflateRect(&focus,-1,-1);SetDCBrushColor(dc,RGB(255,255,255));FrameRect(dc,&focus,brush);
        int mid=(lens.left+lens.right)/2,line=y+side+assistPx(1);
        RECT label={lens.left+1,line,lens.right-1,line+assistPx(21)};
        assistText(dc,label,assist.coords);
        line+=assistPx(21);
        RECT swatch={mid-assistPx(56),line+assistPx(4),mid-assistPx(42),line+assistPx(18)};
        SetDCBrushColor(dc,assist.color);FillRect(dc,&swatch,brush);
        SetDCBrushColor(dc,mix(paper,shot.ink,55));FrameRect(dc,&swatch,brush);
        assistText(dc,(RECT){mid-assistPx(41),line,mid+assistPx(23),line+assistPx(22)},assist.hex);
        assistText(dc,(RECT){mid+assistPx(24),line,mid+assistPx(60),line+assistPx(22)},assist.factor);
    }
    if(saved)RestoreDC(dc,saved);
}

// Rasterise only at export. Eight sub-rows with analytic horizontal coverage
// avoid a supersampled image. The mask needs one row plus the lasso edges.
typedef struct { LONG from,to; double x,slope; } AssistEdge;
static int assistEdgeOrder(const void *a,const void *b){
    LONG u=((const AssistEdge*)a)->from,v=((const AssistEdge*)b)->from;
    return (u>v)-(u<v);
}
static int assistCrossOrder(const void *a,const void *b){
    double u=*(const double*)a,v=*(const double*)b;
    return (u>v)-(u<v);
}
static void assistSpan(int *changes,int width,double x,int sign){
    // Difference array of a step at subpixel x. Pair two opposite steps
    // to account for a filled span in constant time, including both ends.
    double edge=fmax(0.,fmin(x,(double)width));
    int start=(int)edge,part=(int)((edge-start)*256+.5);
    changes[start]+=sign*(256-part);changes[start+1]+=sign*part;
}
static DWORD assistPremul(DWORD p,unsigned a){
    if(a==255)return p|0xff000000u;
    if(!a)return 0;
    unsigned r=(((p>>16)&255)*a+127)/255,g=(((p>>8)&255)*a+127)/255,b=((p&255)*a+127)/255;
    return (a<<24)|(r<<16)|(g<<8)|b;
}
// Input is opaque top-down BGRA. All coordinates are relative to the supplied
// buffer, stride is measured in pixels. Only the crop receives premultiplied
// alpha; RGB is erased outside the shape to avoid exposing discarded pixels.
static BOOL assistMask(DWORD *pixels,int stride,RECT area,const POINT *path,int count){
    if(!pixels||area.left<0||area.top<0||area.right>stride||IsRectEmpty(&area)||
       (path?(count<3||count>1048576):count!=0))return FALSE;
    int width=area.right-area.left,height=area.bottom-area.top;
    if(width>16777216||height>16777216)return FALSE;
    size_t rowBytes=((size_t)width+2)*sizeof(int);
    int *changes=(int*)malloc(rowBytes);
    AssistEdge *edges=path?(AssistEdge*)malloc((size_t)count*sizeof(AssistEdge)):NULL;
    double *cross=path?(double*)malloc((size_t)count*sizeof(double)):NULL;
    BOOL result=FALSE;
    int total=0,live=0,next=0;
    if(!changes||(path&&(!edges||!cross)))goto done;
    if(path){
        for(int i=0;i<count;i++){
            POINT a=path[i],b=path[i+1<count?i+1:0];
            if(a.y==b.y)continue;
            if(a.y>b.y){POINT swap=a;a=b;b=swap;}
            if(b.y<=area.top||a.y>=area.bottom)continue;
            double slope=((double)b.x-a.x)/((double)b.y-a.y);
            edges[total++]=(AssistEdge){a.y,b.y,(double)a.x-area.left,slope};
        }
        if(total<2)goto done;
        qsort(edges,total,sizeof(*edges),assistEdgeOrder);
    }
    enum { samples=8, maximum=256*samples };
    for(int y=area.top;y<area.bottom;y++){
        memset(changes,0,rowBytes);
        if(path){
            // The consumed prefix doubles as the active-edge list.
            int keep=0;
            for(int i=0;i<live;i++)if(edges[i].to>y)edges[keep++]=edges[i];
            live=keep;
            while(next<total&&edges[next].from<=y){
                if(edges[next].to>y)edges[live++]=edges[next];
                next++;
            }
        }
        for(int j=0;j<samples;j++){
            double scan=y+(j+.5)/samples;
            if(path){
                // Even-odd fill, including self-intersecting freehand loops.
                for(int i=0;i<live;i++)cross[i]=edges[i].x+(scan-edges[i].from)*edges[i].slope;
                if(live==2){
                    if(cross[0]>cross[1]){double t=cross[0];cross[0]=cross[1];cross[1]=t;}
                }else if(live>2)qsort(cross,live,sizeof(double),assistCrossOrder);
                for(int i=0;i+1<live;i+=2){
                    assistSpan(changes,width,cross[i],1);
                    assistSpan(changes,width,cross[i+1],-1);
                }
            }else{
                double ny=(scan-area.top)*2./height-1.,rx=width*.5;
                double half=rx*sqrt(fmax(0.,1.-ny*ny));
                assistSpan(changes,width,rx-half,1);
                assistSpan(changes,width,rx+half,-1);
            }
        }
        DWORD *row=pixels+(size_t)y*stride+area.left;
        int sum=0;
        for(int i=0;i<width;i++){
            sum+=changes[i];
            unsigned alpha=(unsigned)((sum*255+maximum/2)/maximum);
            row[i]=assistPremul(row[i],alpha);
        }
    }
    result=TRUE;
done:
    free(changes);free(cross);free(edges);return result;
}
