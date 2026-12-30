#pragma once
#include "CaptionAxis.h"
#include "PreviewPanelPalette.h"

// Keep the two native tray layers on the same grid as DesktopMenu.cs.
// dpi already includes application zoom. Density affects geometry only.
static BOOL pvTrayLayer(const MenuLayer *p){return p->mode==SHEET_TRAY||p->mode==SHEET_NEXT;}
static int pvTrayMetric(int key){return pvStyle.values[pvUI_text]?pvStyle.values[key]:pvRules[key].initial;}
static int pvTraySize(int key){return MulDiv(pvTrayMetric(key),dpi,9600);}
static int pvTrayFontSize(int nominal){
    // Preserve fractional sizes until the final device-pixel conversion.
    int pixels=MulDiv(nominal*dpi,pvTrayMetric(pvUI_text)*pvTrayMetric(pvUI_popup),
                      96*10000*pvRules[pvUI_popup].base);
    return max(8,pixels);
}
static HFONT pvTrayFont(int nominal){
    int pixels=pvTrayFontSize(nominal);
    return pvTrayMetric(pvUI_popupWeight)==60000?pvHeavy(headingIndex(&cfg),pixels):
        settingFontPx(pixels,cfg.v[FACE_OPT]);
}
static COLORREF pvTrayAdjust(COLORREF base,COLORREF paper,COLORREF ink,int factor){
    return factor<=10000?pvPanelBlend(paper,base,factor):pvPanelBlend(base,ink,MulDiv(factor-10000,23,100));
}
static int pvTrayLayout(MenuLayer *p){
    p->unit=MulDiv(dpi,pvTrayMetric(pvUI_density),100);
    p->pad=max(2,MulDiv(4*p->unit,pvTrayMetric(pvUI_menuPad),9600*pvRules[pvUI_menuPad].base));
    int curve=MulDiv(pvTrayMetric(pvUI_radius),pvTrayMetric(pvUI_corner),pvRules[pvUI_corner].base);
    p->pixelRadius=MulDiv(min(1500,curve),p->unit,960000);
    HDC dc=CreateCompatibleDC(NULL);
    int height=pvTraySize(pvUI_icon);
    HFONT fonts[]={p->text,p->small};
    for(int i=0;i<2;i++){
        TEXTMETRICW tm={0};SelectObject(dc,fonts[i]);
        if(GetTextMetricsW(dc,&tm))height=max(height,tm.tmHeight);
    }
    DeleteDC(dc);
    p->step=max(sheetPx(p,pvTrayMetric(pvUI_menuRow)/100),height+sheetPx(p,10));
    if(highContrast()){
        p->paper=GetSysColor(COLOR_MENU);p->line=p->ink=GetSysColor(COLOR_MENUTEXT);
        p->highlight=GetSysColor(COLOR_HIGHLIGHT);
    }else{
        SurfaceStyle s=surfaceStyle(&cfg);
        BOOL custom=cfg.theme.side[s.light].surface!=0;
        PvPanelColors c=pvPanelTheme(s.bg,s.fg,s.fill,s.accent,pvTrayMetric(pvUI_lift),s.light,custom);
        BOOL linear=c.ink!=s.fg;
        if(!custom&&!c.resolved){
            c.paper=pvPanelBlend(s.bg,s.fg,450);
            c.card=pvTrayAdjust(pvPanelBlend(s.bg,s.fg,800),c.paper,s.fg,pvTrayMetric(pvUI_lift));
        }
        p->paper=c.card;p->ink=c.ink;
        p->line=linear?RGB(48,49,61):pvPanelBlend(s.bg,s.fg,1500);
        p->highlight=pvPanelBlend(p->paper,p->ink,s.light?650:700);
    }
    return sheetPx(p,176)+2*p->pad;
}
static int pvTrayStart(MenuLayer *p){
    return p->pad+sheetPx(p,12)+pvTraySize(pvUI_icon)+sheetPx(p,pvTrayMetric(pvUI_iconGap)/100);
}
static int pvTrayWidth(MenuLayer *p,HDC dc,MenuLine *r){
    SetTextCharacterExtra(dc,pvTraySize(pvUI_tracking));
    SelectObject(dc,p->text);
    int line=pvTrayStart(p)+galleryTextWidth(dc,menuTitle(r->entry))+sheetPx(p,15)+p->pad;
    if(r->sub)line+=sheetPx(p,21);
    else if(r->binding[0]){
        SelectObject(dc,p->small);line+=galleryTextWidth(dc,r->binding)+sheetPx(p,24);
    }
    // A filename can be arbitrarily long. Keep a useful cap without cutting
    // off normal command names when text is large and density is low.
    int limit=max(sheetPx(p,510),36*pvTrayFontSize(14))+2*p->pad;
    return min(line,limit);
}
// If creating the popup fails, TrackPopupMenuEx dispatches synchronous
// owner-draw messages for both levels. Borrow the prepared layer until return.
static MenuLayer *pvTrayFallback;
static BOOL pvTrayMeasure(MEASUREITEMSTRUCT *item){
    if(!pvTrayFallback||item->CtlType!=ODT_MENU||!item->itemData)return FALSE;
    MenuLine row={.entry=(Entry*)item->itemData};
    for(int i=0;i<KEY_COUNT;i++)if(keyCommand[i]==row.entry->id&&boundKeys[i])
        keyDescription(boundKeys[i],row.binding,ARRAYSIZE(row.binding));
    HDC dc=CreateCompatibleDC(NULL);
    if(!dc)return FALSE;
    int width=pvTrayWidth(pvTrayFallback,dc,&row);
    DeleteDC(dc);
    item->itemHeight=pvTrayFallback->step;item->itemWidth=max(width,sheetPx(pvTrayFallback,176));
    return TRUE;
}
static void pvTrayClip(MenuLayer *p,HWND window){
    int d=2*p->pixelRadius;
    if(!d)return;
    HRGN region=CreateRoundRectRgn(0,0,p->width+1,p->height+1,d,d);
    if(region&&SetWindowRgn(window,region,FALSE))return;
    if(region)DeleteObject(region);
    p->pixelRadius=0;
}
static COLORREF pvTrayLine(MenuLayer *p,BOOL divider,int *pixels){
    int key=divider?pvUI_separators:pvUI_contrast;
    int amount=MulDiv(pvTrayMetric(key),10000,pvRules[key].base);
    int width=pvTrayMetric(divider?pvUI_divider:pvUI_stroke);
    if(divider)width=MulDiv(width,max(9600,p->unit),9600);
    *pixels=max(1,(width+50)/100);
    COLORREF ink=amount>10000?pvPanelBlend(p->line,p->ink,MulDiv(amount-10000,32,100)):p->line;
    return pvPanelBlend(p->paper,ink,MulDiv(min(100,width),min(10000,amount),100));
}
static void pvTrayDraw(MenuLayer *p,HDC dc){
    int saved=SaveDC(dc),pad=p->pad,stroke=1,divider=1;
    BOOL contrast=highContrast();
    COLORREF edge=contrast?p->ink:pvTrayLine(p,FALSE,&stroke);
    COLORREF rule=contrast?p->ink:pvTrayLine(p,TRUE,&divider);
    COLORREF hint=p->ink==RGB(242,242,248)?RGB(177,181,207):mix(p->paper,p->ink,73);
    hint=contrast?p->ink:pvTrayAdjust(hint,p->paper,p->ink,pvTrayMetric(pvUI_dim));
    int radius=p->pixelRadius;
    SetDCBrushColor(dc,p->paper);aaBar(dc,0,0,p->width,p->height);
    aaShape(dc,0,0,p->width,p->height,radius,p->paper,edge,1,FALSE);
    if(stroke>1)aaShape(dc,1,1,p->width-2,p->height-2,max(0,radius-1),p->paper,edge,1,FALSE);
    SetBkMode(dc,TRANSPARENT);SetTextCharacterExtra(dc,pvTraySize(pvUI_tracking));
    int icon=pvTraySize(pvUI_icon),start=pvTrayStart(p);
    int inset=max(1,sheetPx(p,2)),outer=max(0,min(pad-2,inset));
    for(int i=0;i<p->count;i++){
        MenuLine *r=p->rows+i;
        int top=pad+r->top-p->scroll,bottom=top+r->height,mid=(top+bottom)/2;
        if(bottom<=pad||top>=p->height-pad)continue;
        if(r->divider){
            int x=sheetPx(p,4);
            if(mid>=pad&&mid<p->height-pad){SetDCBrushColor(dc,rule);aaBar(dc,x,mid-divider/2,p->width-2*x,divider);}
            continue;
        }
        Entry *e=r->entry;if(!e)continue;
        int clip=SaveDC(dc);
        IntersectClipRect(dc,pad,pad,p->width-pad,p->height-pad);
        BOOL active=p->hot==i&&!r->disabled;
        if(active){
            int y=top+(i?inset:outer),end=bottom-(i==p->count-1?outer:inset);
            aaShape(dc,pad,y,p->width-2*pad,end-y,max(0,radius-pad),p->highlight,p->highlight,1,FALSE);
        }
        COLORREF ink=r->disabled?mix(p->paper,p->ink,47):active&&contrast?GetSysColor(COLOR_HIGHLIGHTTEXT):p->ink;
        int x=pad+sheetPx(p,12),y=mid-icon/2;
        if(!packBlit(dc,roleIndex(menuRole(e)),-1,x,y,icon,ink,r->disabled?112:255)&&
           pvLegacyIcon(e->image)){
            HDC src=CreateCompatibleDC(dc);SelectObject(src,icons[e->image]);
            BLENDFUNCTION blend={AC_SRC_OVER,0,(BYTE)(r->disabled?112:255),AC_SRC_ALPHA};
            AlphaBlend(dc,x,y,icon,icon,src,0,0,32,32,blend);DeleteDC(src);
        }
        RECT line={start,top,p->width-pad-sheetPx(p,13),bottom};
        if(r->sub){
            BOOL left=active&&p==p->chain->panels&&p[1].w&&p[1].area.left<p->area.left;
            int x0=line.right-sheetPx(p,left?2:6),leg=sheetPx(p,4);
            HPEN pen=CreatePen(PS_SOLID,max(1,MulDiv(p->unit,pvTrayMetric(pvUI_arrow),960000)),ink);
            HGDIOBJ old=SelectObject(dc,pen);MoveToEx(dc,x0,mid-leg,NULL);
            LineTo(dc,x0+(left?-leg:leg),mid);LineTo(dc,x0,mid+leg);
            SelectObject(dc,old);DeleteObject(pen);line.right-=sheetPx(p,21);
        }else if(r->binding[0]){
            SelectObject(dc,p->small);SetTextColor(dc,r->disabled||contrast?ink:hint);
            RECT shortcut=captionAxis(dc,line,r->binding);
            DrawTextW(dc,r->binding,-1,&shortcut,DT_RIGHT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
            line.right-=galleryTextWidth(dc,r->binding)+sheetPx(p,18);
        }
        SelectObject(dc,p->text);SetTextColor(dc,ink);
        if(line.right>line.left){
            LPCWSTR title=menuTitle(e);
            line=captionAxis(dc,line,title);
            DrawTextW(dc,title,-1,&line,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
        }
        RestoreDC(dc,clip);
    }
    if(p->total>p->visible){
        int y=pad+MulDiv(p->visible,p->scroll,p->total);
        SetDCBrushColor(dc,mix(p->paper,p->ink,39));
        aaBar(dc,p->width-pad,y,max(1,pad/2),MulDiv(p->visible,p->visible,p->total));
    }
    RestoreDC(dc,saved);
}
