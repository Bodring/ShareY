#pragma once
// One short-lived clock for visible controls. Sliders retain their own drag state.
enum { CONTROL_TIMER=4098 };
typedef struct { SliderTween hover,toggle; BOOL moving; } ControlMotion;
static ControlMotion motions[ARRAYSIZE(ui.items)];
static BOOL ticking;
static void clearMotion(void){
    if(ticking)KillTimer(mainWnd,CONTROL_TIMER);
    ticking=FALSE;
    ZeroMemory(motions,sizeof(motions));
}
static void controlFrame(void){
    ULONGLONG now=sliderTime();
    BOOL busy=FALSE;
    for(int i=0;i<ui.n;i++){
        ControlMotion *m=&motions[i];
        if(!m->moving)continue;
        m->moving=now-m->hover.time<m->hover.duration||now-m->toggle.time<m->toggle.duration;
        busy|=m->moving;
        if(IsWindowVisible(ui.items[i].w))InvalidateRect(ui.items[i].w,NULL,FALSE);
    }
    if(!busy){KillTimer(mainWnd,CONTROL_TIMER);ticking=FALSE;}
}
static double controlMotion(int slot,BOOL toggle,BOOL target){
    ControlMotion *m=&motions[slot];
    SliderTween *t=toggle?&m->toggle:&m->hover;
    ULONGLONG now=sliderTime();
    if(!t->time||testing){
        slideToward(t,!!target,now,0);
        return !!target;
    }
    if(t->end!=!!target){
        BOOL allowed=FALSE;
        if(!ticking&&IsWindowVisible(mainWnd)&&SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&allowed,0)&&allowed)
            ticking=SetTimer(mainWnd,CONTROL_TIMER,USER_TIMER_MINIMUM,NULL)!=0;
        m->moving|=slideToward(t,!!target,now,ticking?(toggle?150:125):0);
    }
    return slideValue(t,now);
}
static void drawSwitch(HDC dc,int slot,BOOL on,double heat){
    double t=controlMotion(slot,TRUE,on);
    COLORREF track=slideMix(slideMix(ui.edge,ui.dim,heat*.62),ui.accent,t);
    COLORREF thumb=slideMix(ui.fg,ui.bg,t);
    if(ui.contrast){
        track=on?ui.fg:ui.bg;thumb=on?ui.bg:ui.fg;
        box(dc,12,5,42,21,11,track,ui.fg);
        box(dc,on?36:15,8,15,15,8,thumb,thumb);return;
    }
    box(dc,12,5,42,21,11,track,track);
    box(dc,15+(int)(21*t+.5),8,15,15,8,thumb,thumb);
}
