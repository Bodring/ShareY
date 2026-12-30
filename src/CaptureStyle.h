#pragma once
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
static COLORREF capturePaper(void){return mix(shot.paper,shot.ink,3);}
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
