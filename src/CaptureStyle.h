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
#endif
static COLORREF captureSurface(BOOL card){
    COLORREF paper=mix(shot.paper,shot.ink,3),fill=mix(shot.paper,shot.ink,6);
#ifdef SY_M1_METRICS
    if(!shot.contrastFrame&&pvStyle.values[pvUI_text]){
        BOOL light=GetRValue(shot.paper)>GetRValue(shot.ink);
        DWORD custom=cfg.theme.side[light].surface;
        if(custom)return card?(COLORREF)(custom-1):paper;
        PvPanelColors p=pvPanelColors(shot.paper,shot.ink,automaticSurface(shot.paper,shot.ink,light),shot.accent,pvStyle.values[pvUI_lift]);
        if(p.paper!=shot.paper)return card?p.card:p.paper;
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
// Native equivalent of OrderEditor.PaintSwitch. The enclosing row is the hit target.
static void captureSwitch(HDC dc,RECT row,int scale,BOOL on,BOOL hot,COLORREF bg,COLORREF ink){
    int size=32;
#ifdef SY_M1_METRICS
    if(pvStyle.values[pvUI_text])size=MulDiv(pvStyle.values[pvUI_toggle],1,100);
#endif
    int w=MulDiv(size,scale,100),h=MulDiv(2*min(11,MulDiv(size,9,32)),scale,100);
    int x=row.right-w,y=(row.top+row.bottom-h)/2,d=max(2,h-2*MulDiv(4,scale,100));
    COLORREF fill=on?shot.accent:mix(bg,ink,14);
    if(hot)fill=mix(fill,ink,15);
    COLORREF dot=on?cdInk(fill):mix(bg,ink,74);
    smoothBoxStep(dc,x,y,w,h,h/2,fill,on||noOutline()?fill:mix(bg,ink,34),1);
    smoothBoxStep(dc,x+(on?w-h:0)+(h-d)/2,y+(h-d)/2,d,d,d/2,dot,dot,1);
}
// SettingRange geometry, retaining the native slider's input and motion model.
static void captureSlider(HDC dc,int left,int right,int cy,int scale,int value,int limit,
                          COLORREF bg,COLORREF ink,COLORREF accent,BOOL hot,int slot){
    if(right<=left||limit<=0)return;
    int r=max(3,MulDiv(7,scale,100)),core=max(1,MulDiv(3,scale,100)),h=max(2,MulDiv(4,scale,100));
    RECT clip={left-r,cy-r,right+r+1,cy+r+1};
    double pos=max(0,min(limit,value))/(double)limit,light=hot?1.:0.;
    sliderState(slot,shot.early,clip,&pos,&light);
    int x=left+(int)((right-left)*pos+.5);
    COLORREF track=mix(bg,ink,22),fill=mix(accent,ink,(int)(light*12));
    smoothBoxStep(dc,left,cy-h/2,right-left,h,h/2,track,track,1);
    if(x>left)smoothBoxStep(dc,left,cy-h/2,x-left,h,h/2,fill,fill,1);
    smoothBoxStep(dc,x-r,cy-r,2*r,2*r,r,fill,fill,1);
    smoothBoxStep(dc,x-core,cy-core,2*core,2*core,core,bg,bg,1);
}
static COLORREF captureEdge(COLORREF paper){
    int contrast=10000;
#ifdef SY_M1_METRICS
    if(pvStyle.values[pvUI_text])contrast=pvStyle.values[pvUI_contrast];
#endif
    return mix(paper,shot.ink,shot.contrastFrame?100:MulDiv(22,contrast,10000));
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
