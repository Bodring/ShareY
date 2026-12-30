#pragma once
// Native panels receive a raw background and an optional custom surface.
// Mirror the M1 paper/card pair without tinting explicit surface colours.
// Light paper can equal the input background. Do not infer whether
// the palette was applied by comparing the two colours.
typedef struct {COLORREF paper,card,ink;BOOL resolved;} PvPanelColors;
static inline COLORREF pvPanelBlend(COLORREF a,COLORREF b,int amount){
    int q=10000-amount;
    return RGB((GetRValue(a)*q+GetRValue(b)*amount+5000)/10000,
               (GetGValue(a)*q+GetGValue(b)*amount+5000)/10000,
               (GetBValue(a)*q+GetBValue(b)*amount+5000)/10000);
}
static inline int pvOffsetChannel(int channel,int amount){
    int value=channel+amount;
    return value<0?0:value>255?255:value;
}
static inline COLORREF pvLightOffset(COLORREF color,int amount){
    return RGB(pvOffsetChannel(GetRValue(color),amount),pvOffsetChannel(GetGValue(color),amount),
               pvOffsetChannel(GetBValue(color),amount));
}
static inline BOOL pvLightSurface(COLORREF base,COLORREF ink){
    return 299*(GetRValue(base)-GetRValue(ink))+587*(GetGValue(base)-GetGValue(ink))+
        114*(GetBValue(base)-GetBValue(ink))>0;
}
// Resolve the active side separately from brightness. A saved surface can
// legitimately have the same RGB as the factory fill, or even pure black.
static inline PvPanelColors pvPanelTheme(COLORREF base,COLORREF ink,COLORREF fill,COLORREF accent,
                                         int lift,BOOL light,BOOL custom){
    PvPanelColors result={base,fill,ink,FALSE};
    if(custom||fill==base)return result;
    if(light){
        if(!pvLightSurface(base,ink))return result;
        // Reserve four levels for the brightest card without shifting hue.
        int peak=GetRValue(base);
        if(GetGValue(base)>peak)peak=GetGValue(base);
        if(GetBValue(base)>peak)peak=GetBValue(base);
        result.paper=pvLightOffset(base,peak>251?251-peak:0);
        result.card=pvLightOffset(result.paper,(lift*3+5000)/10000);
        result.resolved=TRUE;
        return result;
    }
    if(base==RGB(16,17,20)&&ink==RGB(242,242,243)&&accent==RGB(156,159,255)&&fill==RGB(29,30,33)){
        result.paper=RGB(25,26,34);result.card=RGB(32,33,43);result.ink=RGB(242,242,248);
    }else return result;
    result.resolved=TRUE;
    if(lift<=10000)result.card=pvPanelBlend(result.paper,result.card,lift);
    else result.card=pvPanelBlend(result.card,result.ink,MulDiv(lift-10000,23,100));
    return result;
}
// File-based OCR receives raw theme colours without the editor's Settings.
// Distinguish a legacy automatic fill using automaticSurface's truncation.
static inline PvPanelColors pvPanelColors(COLORREF base,COLORREF ink,COLORREF fill,COLORREF accent,int lift){
    BOOL light=pvLightSurface(base,ink);
    COLORREF automatic=RGB((95*GetRValue(base)+5*GetRValue(ink))/100,
        (95*GetGValue(base)+5*GetGValue(ink))/100,(95*GetBValue(base)+5*GetBValue(ink))/100);
    return pvPanelTheme(base,ink,fill,accent,lift,light,light&&fill!=automatic);
}
