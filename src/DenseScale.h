#pragma once
// Match 19.4's display-relative choices. The rounded percentage is a UI
// identifier only. All pixel sizes are evaluated using the original ratio.
static BOOL windowArea(void){return shot.ctl&&(shot.ctl->afterOptions&AF_WINDOW_AREA);}
// Per-monitor-aware windows already supply physical pixels. Never advertise
// DPI-virtualized bitmaps or a mixed-monitor rectangle as a dense redraw.
static int windowDensity(HWND window,RECT bounds){
    HMONITOR monitor=MonitorFromWindow(window,MONITOR_DEFAULTTONULL);
    MONITORINFO info={.cbSize=sizeof(info)};
    UINT dpi=GetDpiForWindow(window),x=0,y=0;
    RECT intersection;
    if(dpi<=96||dpi>768||!monitor||!GetMonitorInfoW(monitor,&info)||
       FAILED(GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&x,&y))||dpi!=x||dpi!=y||
       !IntersectRect(&intersection,&bounds,&info.rcMonitor)||!EqualRect(&intersection,&bounds))return 0;
    return (int)dpi;
}
static BOOL nativeDensity(void){return windowArea()&&shot.ctl->nativeDpi>96;}
static BOOL denseReady(void){return nativeDensity()||(windowArea()&&(shot.ctl->afterOptions&AF_DENSE_READY));}
static int densityOptions(const Session *s,int targets[5]){
    if(s->nativeDpi>96){targets[0]=96;targets[1]=s->nativeDpi;return 2;}
    int edge=max(1,s->shortEdge),longer=max(edge,s->longEdge);
    targets[0]=edge;
    if(!(s->afterOptions&AF_DENSE_READY))return 1;
    int limit=min(edge*2,min(2880,5120*edge/longer)),n=1;
    if(limit*200<201*edge)return 1;
    int heights[]={720,1080,1440};
    for(unsigned i=0;i<ARRAYSIZE(heights);i++){
        int h=heights[i];
        if(h*100>=targets[n-1]*108&&h*108<=limit*100)targets[n++]=h;
    }
    targets[n++]=limit;
    return n;
}
static int densityPercent(int i){
    int heights[5],n=densityOptions(shot.ctl,heights);
    return i>=0&&i<n?MulDiv(100,heights[i],heights[0]):100;
}
static int outputEdge(int length,int percent){
    if(nativeDensity())return percent==100?max(1,MulDiv(length,96,shot.ctl->nativeDpi)):length;
    if(denseReady()){
        int heights[5],n=densityOptions(shot.ctl,heights);
        for(int i=0;i<n;i++)if(MulDiv(100,heights[i],heights[0])==percent)
            return MulDiv(length,heights[i],heights[0]);
    }
    return MulDiv(length,percent,100);
}
static int densityCount(void){int targets[5];return densityOptions(shot.ctl,targets);}
