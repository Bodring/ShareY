#pragma once
// The editor passes raw theme colours, whereas M1 dialogs use the raised
// paper/card pair from InterfaceChrome.cs. Translate only the two factory
// Linear variants. Leave explicit surfaces and high-contrast colours intact.
typedef struct {COLORREF paper,card,ink;} PvPanelColors;
static inline COLORREF pvPanelBlend(COLORREF a,COLORREF b,int amount){
    int q=10000-amount;
    return RGB((GetRValue(a)*q+GetRValue(b)*amount+5000)/10000,
               (GetGValue(a)*q+GetGValue(b)*amount+5000)/10000,
               (GetBValue(a)*q+GetBValue(b)*amount+5000)/10000);
}
static inline PvPanelColors pvPanelColors(COLORREF base,COLORREF ink,COLORREF fill,COLORREF accent,int lift){
    PvPanelColors result={base,fill,ink};
    if(base==RGB(16,17,20)&&ink==RGB(242,242,243)&&accent==RGB(156,159,255)&&fill==RGB(29,30,33)){
        result.paper=RGB(25,26,34);result.card=RGB(32,33,43);result.ink=RGB(242,242,248);
    }else if(base==RGB(250,250,251)&&ink==RGB(38,39,43)&&accent==RGB(87,91,198)&&fill==RGB(239,239,240)){
        result.paper=pvPanelBlend(base,ink,450);
        result.card=pvPanelBlend(base,ink,800);
    }else return result;
    if(lift<=10000)result.card=pvPanelBlend(result.paper,result.card,lift);
    else result.card=pvPanelBlend(result.card,result.ink,MulDiv(lift-10000,23,100));
    return result;
}
