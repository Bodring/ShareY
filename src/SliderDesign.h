#pragma once
// All six numeric sliders share the same motion and drawing code. The editor
// and the toolbar draw into an existing window, so invalidate only their row.
enum { SL_RADIUS,SL_PIXEL,SL_QUALITY,SL_COMPRESSION,SL_BAR,SL_MARK,SL_COUNT,SL_TIMER=4086 };
typedef struct {double start,end; ULONGLONG time; unsigned duration;} SliderTween;
typedef struct {
    HWND target;
    RECT clip;
    SliderTween position,light;
    BOOL active,initialized,drag;
    int wheel,grab;
    double pointer;
} SliderMotion;
static SliderMotion sliderMotion[SL_COUNT];
// Sample elapsed time, never a frame counter. A coalesced WM_TIMER or a
// high-refresh display should not change the length of a transition.
static ULONGLONG sliderTime(void){
    static LARGE_INTEGER frequency;
    LARGE_INTEGER now;
    if(!frequency.QuadPart)QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&now);
    return (ULONGLONG)(now.QuadPart*(1000./frequency.QuadPart));
}
static double easeSlide(double t){return t<=0?0:t>=1?1:t*t*(3.-2.*t);}
static double slideValue(const SliderTween *a,ULONGLONG now){
    if(!a->duration||now-a->time>=a->duration)return a->end;
    double t=(now-a->time)/(double)a->duration;
    return a->start+(a->end-a->start)*easeSlide(t);
}
static BOOL slideToward(SliderTween *a,double end,ULONGLONG now,unsigned duration){
    if(!duration)*a=(SliderTween){end,end,now,0};
    else if(a->end!=end)*a=(SliderTween){slideValue(a,now),end,now,duration};
    return now-a->time<a->duration;
}
static void sliderReset(int slot){
    SliderMotion *m=sliderMotion+slot;
    if(m->active)KillTimer(m->target,SL_TIMER+slot);
    ZeroMemory(m,sizeof(*m));
}
static void resetSettingsSliders(void){for(int i=0;i<SL_BAR;i++)sliderReset(i);}
static void CALLBACK sliderFrame(HWND w,UINT message,UINT_PTR id,DWORD time){
    (void)message;(void)time;
    if(id<SL_TIMER||id>=SL_TIMER+SL_COUNT)return;
    int slot=(int)id-SL_TIMER;
    SliderMotion *m=sliderMotion+slot;
    if(!m->active||m->target!=w)return;
    if(!IsWindowVisible(w)){sliderReset(slot);return;}
    ULONGLONG now=sliderTime();
    if(now-m->position.time>=m->position.duration&&now-m->light.time>=m->light.duration){
        KillTimer(w,id);m->active=FALSE;
    }
    InvalidateRect(w,&m->clip,FALSE);
}
static void sliderState(int slot,HWND w,RECT clip,double *fraction,double *light){
    SliderMotion *m=sliderMotion+slot;
    if(m->target&&w!=m->target)sliderReset(slot);
    m->target=w;m->clip=clip;
    ULONGLONG now=sliderTime();
    double goal=m->drag?m->pointer:*fraction,hot=m->drag?1.:*light;
    BOOL animate=m->initialized&&w&&!testing;
    BOOL move=slideToward(&m->position,goal,now,animate&&!m->drag?96:0);
    BOOL glow=slideToward(&m->light,hot,now,animate?(hot?125:150):0);
    m->initialized=TRUE;
    if((move||glow)&&!m->active){
        BOOL effects=FALSE;
        if(IsWindowVisible(w)&&SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&effects,0)&&effects)
            m->active=SetTimer(w,SL_TIMER+slot,USER_TIMER_MINIMUM,sliderFrame)!=0;
        if(!m->active)m->position.duration=m->light.duration=0;
    }
    *fraction=slideValue(&m->position,now);
    *light=slideValue(&m->light,now);
}
// Grab the inset handle without changing the value on mouse-down. Keep the
// fill under the pointer between steps. Only the stored value is quantized.
static int sliderPoint(int slot,int x,int span,int current,int range,int grip){
    SliderMotion *m=sliderMotion+slot;
    span=max(1,span);
    if(!m->drag){
        int at=MulDiv(current,span,range);
        m->grab=(x>=at-grip/2&&x<=at+grip/2&&x>0&&x<span)?at-x:0;
        m->drag=TRUE;
    }
    int p=x<=0?0:x>=span?span:max(0,min(span,x+m->grab));
    m->pointer=p/(double)span;
    return MulDiv(p,range,span);
}
static void sliderRelease(int slot,BOOL cancel){
    SliderMotion *m=sliderMotion+slot;
    m->drag=FALSE;
    if(cancel)m->initialized=FALSE;
}
static int sliderNotches(int slot,int delta){
    SliderMotion *m=sliderMotion+slot;
    int sum=m->wheel+delta;m->wheel=sum%WHEEL_DELTA;
    return sum/WHEEL_DELTA;
}
// Rounding is stored in logical pixels. All other values use native units.
static int radiusPercent(int radius){return radius*5;}
static int percentRadius(int percent){return (percent+2)/5;}
static COLORREF slideMix(COLORREF a,COLORREF b,double weight){
    unsigned q=(unsigned)(weight*256+.5);
#define SL_COMP(k) ((k(a)*(256-q)+k(b)*q+128)>>8)
    return RGB(SL_COMP(GetRValue),SL_COMP(GetGValue),SL_COMP(GetBValue));
#undef SL_COMP
}
static double slideContrast(COLORREF a,COLORREF b){
    double x=textLuminance(a)+.05,y=textLuminance(b)+.05;
    return max(x,y)/min(x,y);
}
// A whole track is composed in one top-down strip. No GDI object per mark,
// and the corners use the application's actual coverage and pixel grid.
static void sliderBand(DWORD *dst,int stride,int x,int y,int w,int h,int radius,int step,
                       COLORREF color){
    if(w<=0||h<=0)return;
    int side=min(w,h),n=min(radius,side/2);
    PixelCorner p=pixelCorner(w,h,n,step);
    double r=n==side/2?side*.5:n;
    for(int col=0;col<w;col++){
        int edge=min(col,w-1-col);
        DWORD solid=aaSolid(color),*ptr=dst+y*stride+x+col;
        int skip=p.cell?pixelCut(p,edge/p.cell):0;
        for(int j=skip;j<h-skip;j++){
            int dy=min(j,h-1-j);
            DWORD out=solid;
            if(!p.cell&&edge<n&&dy<n){
                unsigned alpha=aaCoverage(r-1-edge,r-1-dy,r);
                DWORD under=ptr[j*stride];
                COLORREF old=RGB(under>>16,(under>>8)&255,under&255);
                out=aaSolid(slideMix(old,color,alpha/255.));
            }
            ptr[j*stride]=out;
        }
    }
}
static void paintStrokes(HDC dc,RECT clip,int scale,int radius,COLORREF paper,COLORREF ink,
                         COLORREF accent,double portion,double light){
    int w=clip.right-clip.left,h=clip.bottom-clip.top;
    if(w<4||w>32768||h<4||h>512||w<h||scale<1)return;
    int step=pixelStep?max(1,MulDiv(pixelStep,scale,100)):0;
    int unit=max(1,MulDiv(2,scale,100)),pitch=max(unit+2,MulDiv(6,scale,100));
    int grip=min(w,max(unit+1,MulDiv(6,scale,100)));
    int head=(int)(portion*(w-grip)+.5);
    DWORD *pixels=malloc((size_t)w*h*sizeof(DWORD));
    if(!pixels)return;
    DWORD back=aaSolid(paper);
    for(int i=0;i<w*h;i++)pixels[i]=back;
    if(slideContrast(accent,paper)<2.35)accent=readableAccent(accent,paper);
    COLORREF tick=slideMix(paper,ink,.30+.07*light);
    COLORREF bright=slideMix(accent,textLuminance(paper)<.3?RGB(255,255,255):RGB(0,0,0),.38*light);
    int count=max(1,(w-unit+pitch/2)/pitch);
    int pad=max(1,(int)(h*(.245-.075*light)+.5));
    // Fixed pitch. Crossfade marks at the handle, highlight only the lit end.
    for(int i=0;i<=count;i++){
        int x=MulDiv(i,w-unit,count);
        double d=x+(unit-grip)*.5-head;
        double opacity=easeSlide((fabs(d)-(grip+unit)*.5)/(.65*pitch));
        if(opacity<=0.)continue;
        double rim=easeSlide(1.+d/max(1.,head*.16));
        COLORREF c=d<0?slideMix(accent,bright,rim):tick;
        sliderBand(pixels,w,x,pad,unit,h-2*pad,radius,step,slideMix(paper,c,opacity));
    }
    int trim=(int)(h*.075*(1.-light)+.5);
    sliderBand(pixels,w,head,trim,grip,h-2*trim,radius,step,bright);
    BITMAPINFO info={0};BITMAPINFOHEADER *b=&info.bmiHeader;
    b->biSize=sizeof(*b);b->biWidth=w;b->biHeight=-h;b->biPlanes=1;b->biBitCount=32;
    SetDIBitsToDevice(dc,clip.left,clip.top,w,h,0,0,0,h,pixels,&info,DIB_RGB_COLORS);
    free(pixels);
}
static void sliderTrack(HDC dc,int left,int right,int cy,int scale,int radius,int value,int limit,
                        COLORREF paper,COLORREF ink,COLORREF accent,BOOL hot,HWND window,int slot){
    if(right<=left||limit<=0)return;
    int h=max(6,MulDiv(right-left<MulDiv(185,scale,100)?14:20,scale,100));
    RECT clip={left,cy-h/2,right,cy-h/2+h};
    double portion=max(0,min(limit,value))/(double)limit,light=hot?1.:0.;
    sliderState(slot,window,clip,&portion,&light);
    paintStrokes(dc,clip,scale,radius,paper,ink,accent,portion,light);
}
