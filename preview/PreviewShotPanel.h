#pragma once
#include "PreviewPanelPalette.h"
// Shared M1 surface for the two non-activating capture windows. All dimensions
// are in device pixels. A first capture can precede the first settings reload.
static int pvPanelValue(int key){
    return pvStyle.values[pvUI_text]?pvStyle.values[key]:pvRules[key].initial;
}
static int pvPanelMetric(UINT dpi,int key){
    return MulDiv(pvPanelValue(key),dpi,9600);
}
static int pvPanelRadius(UINT dpi){
    return pvPanelMetric(dpi,pvUI_radius);
}
static SurfaceStyle pvPanelStyle(void){
    SurfaceStyle s=surfaceStyle(&cfg);
    PvPanelColors t=pvPanelTheme(s.bg,s.fg,s.fill,s.accent,pvPanelValue(pvUI_lift),
                                 s.light,cfg.theme.side[s.light].surface!=0);
    if(s.ink==s.fg)s.ink=t.ink;
    s.bg=t.paper;s.fg=t.ink;s.fill=t.card;
    return s;
}
static COLORREF pvPanelEdge(SurfaceStyle style){
    if(highContrast())return style.fg;
    if(!pvPanelValue(pvUI_stroke))return style.fill;
    return mix(style.fill,style.fg,MulDiv(13,pvPanelValue(pvUI_contrast),10000));
}
static void pvPanelShape(HWND w,int width,int height,int radius){
    // Avoid the fixed DWM radius competing with the user's M1 corner setting.
    if(!radius){SetWindowRgn(w,NULL,FALSE);return;}
    HRGN clip=CreateRoundRectRgn(0,0,width+1,height+1,2*radius,2*radius);
    if(clip&&!SetWindowRgn(w,clip,FALSE))DeleteObject(clip);
}
static void pvCardName(ShotCard *c){
    WCHAR text[256];
    if(c->focused&&c->hot>=CARD_COPY&&c->hot<=CARD_CLOSE)
        StringCchPrintfW(text,ARRAYSIZE(text),L"%s · %s",afterWord(AW_PREVIEW),cardLabel(c,c->hot));
    else StringCchCopyW(text,ARRAYSIZE(text),afterWord(AW_PREVIEW));
    SetWindowTextW(c->w,text);
}
static RECT pvCardProgress(ShotCard *c,RECT r){
    r.left+=cardPx(c,9);r.right-=cardPx(c,9);r.bottom-=cardPx(c,3);
    r.top=r.bottom-max(2,cardPx(c,2));
    return r;
}
static void cardPaint(ShotCard *c,HDC dc){
    RECT r;GetClientRect(c->w,&r);
    SurfaceStyle style=pvPanelStyle();
    COLORREF bg=style.fill,ink=style.ink,accent=readableAccent(style.accent,bg);
    int radius=pvPanelRadius(c->dpi);
    RECT track=pvCardProgress(c,r),content=r;content.bottom=track.top;
    BOOL full=RectVisible(dc,&content);
    if(full){
        cardFill(dc,r,bg);
        aaShape(dc,0,0,r.right,r.bottom,radius,bg,c->pinned?accent:pvPanelEdge(style),1,FALSE);
    }
    // Timer ticks invalidate only the inset strip. Never resample a full
    // resolution image or reload icons just to move the progress indicator.
    if(c->duration&&!c->pinned&&RectVisible(dc,&track)){
        ULONGLONG now=GetTickCount64(),left=c->deadline?(c->deadline>now?c->deadline-now:0):c->remaining;
        int wide=track.right-track.left,high=track.bottom-track.top;
        int filled=MulDiv(wide,(int)min(left,c->duration),(int)c->duration);
        COLORREF line=mix(bg,accent,16);
        cardFill(dc,track,bg);
        aaShape(dc,track.left,track.top,wide,high,min(radius,high/2),line,line,1,FALSE);
        if(filled>0)aaShape(dc,track.left,track.top,filled,high,min(radius,high/2),accent,accent,1,FALSE);
    }
    if(!full)return;
    BOOL compact=cfg.after.compact&&!c->focused&&!c->over&&!c->pinned&&!c->down&&!c->busy;
    RECT area=c->box[CARD_IMAGE];
    if(compact)area.bottom=r.bottom-cardPx(c,8);
    int w=area.right-area.left,h=area.bottom-area.top;
    if(w<1||h<1)return;
    ShotData *p=c->data;
    int dw=min(w,MulDiv(h,p->width,p->height)),dh=min(h,MulDiv(w,p->height,p->width));
    int cut=min(radius,pvPanelMetric(c->dpi,pvUI_corner));
    int saved=SaveDC(dc);
    if(saved&&cut){
        HRGN photo=CreateRoundRectRgn(area.left,area.top,area.right+1,area.bottom+1,2*cut,2*cut);
        if(photo){ExtSelectClipRgn(dc,photo,RGN_AND);DeleteObject(photo);}
    }
    cardFill(dc,area,style.bg);
    BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=p->width,.biHeight=-p->height,
        .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,NULL);
    StretchDIBits(dc,area.left+(w-dw)/2,area.top+(h-dh)/2,max(1,dw),max(1,dh),
        0,0,p->width,p->height,p->view,&bi,DIB_RGB_COLORS,SRCCOPY);
    if(saved)RestoreDC(dc,saved);
    if(compact)return;
    SetBkMode(dc,TRANSPARENT);
    int side=min(128,pvPanelMetric(c->dpi,pvUI_icon));
    HFONT symbols=appFontPx(side,FW_NORMAL,L"Segoe MDL2 Assets");
    HGDIOBJ old=SelectObject(dc,symbols);
    LPCWSTR glyphs[]={NULL,NULL,L"\xE7C2",L"\xE8C8",L"\xE74E",L"\xE70F",L"\xE8C1",c->pinned?L"\xE77A":L"\xE718",L"\xE74D",L"\xE711"};
    LPCWSTR keys[]={NULL,NULL,NULL,L"common/copy",L"common/save",L"sharey/tool-freehand",L"sharey/copy-text",
        c->pinned?L"sharey/pin-filled":L"sharey/pin",L"common/delete",L"common/close"};
    for(int i=CARD_MOVE;i<=CARD_CLOSE;i++){
        RECT b=c->box[i];if(IsRectEmpty(&b))continue;
        BOOL active=i==CARD_PIN&&c->pinned,hot=i==c->hot;
        int span=min(b.right-b.left,b.bottom-b.top)-cardPx(c,2);
        int x=(b.left+b.right)/2,y=(b.top+b.bottom)/2;
        if(active||hot){
            COLORREF face=mix(bg,active?accent:style.fg,i==c->down?18:active?14:8);
            aaShape(dc,x-span/2,y-span/2,span,span,pvButtonRadius(&pvStyle,span,span,min(cut,span/3)),face,c->focused&&hot?accent:face,1,FALSE);
        }
        if(i==CARD_MOVE){
            int dot=max(2,cardPx(c,3)),step=max(dot+1,side/3);
            for(int row=-1;row<=1;row++)for(int col=0;col<2;col++)
                aaShape(dc,x+col*step-(step+dot)/2,y+row*step-dot/2,dot,dot,dot/2,style.dim,style.dim,1,FALSE);
            continue;
        }
        COLORREF color=active?accent:ink;
        SetTextColor(dc,color);
        if(!keys[i]||!utilityIcon(dc,keys[i],x-side/2,y-side/2,side,color))
            DrawTextW(dc,glyphs[i],-1,&b,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    }
    SelectObject(dc,old);DeleteObject(symbols);
}
