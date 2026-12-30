#pragma once
#include "CaptionAxis.h"
// Presentation units only. Capture geometry and export resolution are
// always calculated from source pixels, independently of this profile.
enum { CAP_CAPTION, CAP_ACTION, CAP_POPUP };
static int captureScale(UINT dpi){
    int preference=cfg.v[cfg.v[TOOLBAR_LINKED]?SCALE:TOOLBAR];
    if(preference<=0)preference=100;
    return max(75,MulDiv(max(75,preference),dpi,96));
}
static int captureStep(BOOL compact){
    int step=40;
#ifdef SY_M1_METRICS
    if(pvStyle.values[pvUI_text]){
        // Normalize density against the shipping profile, not 100%.
        step=MulDiv(pvStyle.values[pvUI_step],pvStyle.values[pvUI_density],
                    100*pvRules[pvUI_density].initial);
        step=max(32,min(step,52));
    }
#endif
    return compact?MulDiv(step,28,40):step;
}
static int captureIcon(int scale,int room){
    int icon=16;
#ifdef SY_M1_METRICS
    if(pvStyle.values[pvUI_icon])icon=pvStyle.values[pvUI_icon]/100;
#endif
    return max(1,min(min(128,room),MulDiv(icon,scale,100)));
}
static HFONT captureFont(int px,int role){
    int face=cfg.v[FACE_OPT];
#ifdef SY_M1_METRICS
    static const int sizes[]={pvUI_caption,pvUI_action,pvUI_popup};
    static const int weights[]={pvUI_captionWeight,pvUI_actionWeight,pvUI_popupWeight};
    px=max(8,pvFontPixels(&pvStyle,px,sizes[role]));
    if(pvStyle.values[weights[role]]==60000)return pvHeavy(face,px);
    return pvRawFont(px,FW_NORMAL,appFaces[face]);
#else
    (void)role;
    return appFontPx(max(8,px),FW_NORMAL,appFaces[face]);
#endif
}
static int captureRadius(int scale,int limit){
    int radius=800;
#ifdef SY_M1_METRICS
    if(pvStyle.values[pvUI_text])radius=pvStyle.values[pvUI_radius];
#endif
    return min(limit,MulDiv(radius,scale,10000));
}
#ifdef SY_M1_METRICS
#include "PreviewPanelPalette.h"
static BOOL captureLightSide(void){
    // The active palette is synchronised on settings changes. Avoid querying
    // the system's theme registry value in the middle of each paint.
    if(cfg.v[MODE])return cfg.v[MODE]==1;
    return cfg.side?cfg.side==1:pvLightSurface(shot.paper,shot.ink);
}
#endif
static COLORREF captureSurface(BOOL card){
    COLORREF paper=mix(shot.paper,shot.ink,3),fill=mix(shot.paper,shot.ink,6);
#ifdef SY_M1_METRICS
    if(shot.contrastFrame)return shot.paper;
    if(pvStyle.values[pvUI_text]){
        BOOL light=captureLightSide();
        DWORD custom=cfg.theme.side[light].surface;
        if(custom)return card?(COLORREF)(custom-1):paper;
        PvPanelColors p=pvPanelTheme(shot.paper,shot.ink,automaticSurface(shot.paper,shot.ink,light),
                                     shot.accent,pvStyle.values[pvUI_lift],light,FALSE);
        if(p.resolved)return card?p.card:p.paper;
        fill=mix(paper,shot.ink,MulDiv(4,pvStyle.values[pvUI_lift],10000));
    }
#endif
    return card?fill:paper;
}
static COLORREF capturePaper(void){return captureSurface(FALSE);}
static int captureControlRadius(int scale,int limit){
#ifdef SY_M1_METRICS
    if(pvStyle.values[pvUI_text])
        return min(limit,MulDiv(pvStyle.values[pvUI_corner],scale*pvStyle.values[pvUI_radius],10000*pvRules[pvUI_radius].base));
#endif
    return captureRadius(scale,limit);
}
#ifdef SY_M1_METRICS
// Match InterfaceChrome.Blend (nearest even) and ReadableInk. For a thumb
// shared by two states use the less favourable contrast against either fill.
static COLORREF captureBlend(COLORREF a,COLORREF b,double t){
    return RGB((int)nearbyint(GetRValue(a)+(GetRValue(b)-GetRValue(a))*t),
               (int)nearbyint(GetGValue(a)+(GetGValue(b)-GetGValue(a))*t),
               (int)nearbyint(GetBValue(a)+(GetBValue(b)-GetBValue(a))*t));
}
static COLORREF captureReadable(COLORREF a,COLORREF b,COLORREF color){
    double x=textLuminance(a)+.05,y=a==b?x:textLuminance(b)+.05;
    double dark=min(x,y)/3,light=max(x,y)*3,value=textLuminance(color)+.05;
    if(value<=dark||value>=light)return color;
    BOOL brighten=1.05/max(x,y)>min(x,y)/.05;
    COLORREF end=brighten?RGB(255,255,255):RGB(0,0,0);
    int lo=0,hi=255;
    while(lo+1<hi){
        int mid=(lo+hi)/2;
        value=textLuminance(captureBlend(color,end,mid/255.))+.05;
        if(brighten?value>=light:value<=dark)hi=mid;
        else lo=mid;
    }
    return captureBlend(color,end,hi/255.);
}
#endif
typedef struct {
    COLORREF paper,accent,off,hover,edge,dot,track,active,activeEnd,lockedTrack,locked;
} CaptureTints;
static const CaptureTints *captureTints(COLORREF background){
#ifdef SY_M1_METRICS
    if(!shot.contrastFrame){
        COLORREF paper=cfg.theme.side[captureLightSide()].surface?background:capturePaper();
        // Only the capture UI thread paints these controls. Both inputs are
        // resolved for every paint, including profile and system theme changes.
        static CaptureTints t={.paper=CLR_INVALID};
        if(t.paper!=paper||t.accent!=shot.accent){
            COLORREF a=captureReadable(paper,paper,shot.accent);
            t.paper=paper;t.accent=shot.accent;
            t.off=captureBlend(paper,a,.16);t.hover=captureBlend(paper,a,.24);
            t.edge=captureBlend(paper,a,.38);
            t.dot=captureReadable(t.off,t.hover,captureBlend(paper,a,.84));
            t.track=captureBlend(paper,a,.25);
            t.active=captureReadable(t.track,paper,a);
            // The user's ink can be on the wrong side of a custom track.
            // Animate towards the endpoint that increases thumb contrast.
            t.activeEnd=textLuminance(t.active)>textLuminance(t.track)?RGB(255,255,255):RGB(0,0,0);
            t.lockedTrack=captureBlend(paper,a,.12);t.locked=captureBlend(paper,a,.58);
        }
        return &t;
    }
#endif
    return NULL;
}
// Native equivalent of OrderEditor.PaintSwitch. The enclosing row is the hit target.
static void captureSwitch(HDC dc,RECT row,int scale,BOOL on,BOOL hot,COLORREF bg,COLORREF ink,
                          const CaptureTints *t){
    int size=32;
#ifdef SY_M1_METRICS
    if(pvStyle.values[pvUI_text])size=MulDiv(pvStyle.values[pvUI_toggle],1,100);
#endif
    int w=MulDiv(size,scale,100),h=MulDiv(2*min(11,MulDiv(size,9,32)),scale,100);
    int x=row.right-w,y=(row.top+row.bottom-h)/2,d=max(2,h-2*MulDiv(4,scale,100));
    COLORREF fill,dot,edge;
    if(!on&&t){
        fill=hot?t->hover:t->off;dot=t->dot;edge=t->edge;
    }else{
        fill=on?shot.accent:mix(bg,ink,14);
        if(hot)fill=mix(fill,ink,15);
        dot=on?cdInk(fill):mix(bg,ink,74);
        edge=on?fill:mix(bg,ink,34);
    }
    smoothBoxStep(dc,x,y,w,h,h/2,fill,on||noOutline()?fill:edge,1);
    smoothBoxStep(dc,x+(on?w-h:0)+(h-d)/2,y+(h-d)/2,d,d,d/2,dot,dot,1);
}
// SettingRange geometry, retaining the native slider's input and motion model.
static void captureSliderState(HDC dc,int left,int right,int cy,int scale,int value,int limit,
                          COLORREF bg,COLORREF ink,COLORREF accent,BOOL hot,int slot,BOOL locked){
    if(right<=left||limit<=0)return;
    int r=max(3,MulDiv(7,scale,100)),core=max(1,MulDiv(3,scale,100)),h=max(2,MulDiv(4,scale,100));
    RECT clip={left-r,cy-r,right+r+1,cy+r+1};
    double pos=max(0,min(limit,value))/(double)limit,light=hot?1.:0.;
    sliderState(slot,shot.early,clip,&pos,&light);
    int x=left+(int)((right-left)*pos+.5);
    const CaptureTints *t=captureTints(bg);
    COLORREF track=t?(locked?t->lockedTrack:t->track):mix(bg,ink,22);
    COLORREF fill=t&&locked?t->locked:mix(t?t->active:accent,t?t->activeEnd:ink,(int)(light*12));
    smoothBoxStep(dc,left,cy-h/2,right-left,h,h/2,track,track,1);
    if(x>left)smoothBoxStep(dc,left,cy-h/2,x-left,h,h/2,fill,fill,1);
    smoothBoxStep(dc,x-r,cy-r,2*r,2*r,r,fill,fill,1);
    smoothBoxStep(dc,x-core,cy-core,2*core,2*core,core,bg,bg,1);
}
static void captureSlider(HDC dc,int left,int right,int cy,int scale,int value,int limit,
                          COLORREF bg,COLORREF ink,COLORREF accent,BOOL hot,int slot){
    captureSliderState(dc,left,right,cy,scale,value,limit,bg,ink,accent,hot,slot,FALSE);
}
static COLORREF captureEdge(COLORREF paper){
    int contrast=10000;
#ifdef SY_M1_METRICS
    if(pvStyle.values[pvUI_text])contrast=pvStyle.values[pvUI_contrast];
#endif
    return mix(paper,shot.ink,shot.contrastFrame?100:MulDiv(22,contrast,10000));
}
// Keyboard focus must remain visible on a selected or borderless button.
static void captureFocusMark(HDC dc,RECT r,int scale,COLORREF ink){
    int pad=1+MulDiv(8,scale,100),width=r.right-r.left-2*pad;
    if(width<=0)return;
    // A one-pixel line needs only one pixel of inset. Leave room for
    // descenders when the panel has been fitted to a short screen.
    int stroke=max(1,MulDiv(2,scale,100));
    int inset=stroke==1?2:1+MulDiv(3,scale,100);
    SetDCBrushColor(dc,ink);
    aaBar(dc,r.left+pad,r.bottom-inset,width,stroke);
}
static void captureDivider(HDC dc,int x,int y,int height,int scale,COLORREF bg){
    int thickness=100,contrast=8000;
#ifdef SY_M1_METRICS
    if(pvStyle.values[pvUI_text]){
        thickness=pvStyle.values[pvUI_divider];contrast=pvStyle.values[pvUI_separators];
    }
#endif
    if(!thickness||!contrast||height<=0)return;
    int width=max(1,MulDiv(thickness,scale,10000));
    RECT r={x-width/2,y,x-width/2+width,y+height};
    SetDCBrushColor(dc,mix(bg,shot.ink,MulDiv(30,contrast,10000)));
    FillRect(dc,&r,GetStockObject(DC_BRUSH));
}
