#pragma once
#include "EditorBarWords.h"
// Native overlay only. Nothing here participates in compositing or export.
enum {
    EB_UNDO=1,EB_REDO,EB_OCR,EB_QR,EB_REDACT,EB_MEASURE,
    EB_PROJECT,EB_HELP,EB_DONE,EB_COUNT
};
typedef struct {
    RECT area,keys[EB_COUNT],hint,status,bounds;
    int dpi;
    BOOL undo,redo,plain;
    WCHAR line[220],summary[220];
} EditorBand;
static struct {
    EditorBand band;
    RECT panel;
    BOOL help,swallow;
    int hot,down,focus,dpi;
    HFONT body,heading;
} footer;
static BOOL measuring;
static void scanReset(void);
static BOOL scanActive(void);
static void editorBarReset(void){
    scanReset();measuring=FALSE;
    if(footer.body)DeleteObject(footer.body);
    if(footer.heading)DeleteObject(footer.heading);
    ZeroMemory(&footer,sizeof(footer));SetRectEmpty(&editorObstruction);
}
static int ebDip(int x){return MulDiv(x,footer.dpi,100);}
static void editorBarFonts(int dpi){
    if(footer.dpi==dpi&&footer.body&&footer.heading)return;
    if(footer.body)DeleteObject(footer.body);
    if(footer.heading)DeleteObject(footer.heading);
    footer.dpi=dpi;
    footer.body=captureFont(ebDip(13),CAP_CAPTION);
    footer.heading=headingFontPx(&cfg,ebDip(15));
}
static void rulerBegin(HWND w);
static BOOL rulerAllowed(void){
    return shot.ctl&&shot.ctl->cmd!=SCROLL_REGION&&!shot.scanQr&&!(shot.ctl->afterOptions&AF_TEXT_ONLY);
}
static BOOL canReadArea(void){
    return !inProject()&&!renderSource&&shot.ctl&&shot.ctl->cmd==SY_REGION&&!windowArea()&&
           !shot.scanQr&&!(shot.ctl->afterOptions&AF_TEXT_ONLY);
}
static BOOL scanSupported(void){
    return !renderSource&&rulerAllowed();
}
static BOOL scanReady(void){return scanSupported()&&(inProject()||shot.review);}
static BOOL previousFrameAvailable(void){
    if(!canReadArea()||shot.down||IsRectEmpty(&lastRegion))return FALSE;
    RECT now=frameDesktop();
    return EqualRect(&now,&lastDesktop)&&(testing||canRepeat());
}
static BOOL editorUnobstructed(void){
    return inStudio()&&!lb.inspect&&!ed.modal&&!ed.text&&!ed.action&&!shot.grip&&!lb.press&&
        !mbp.menu&&!mbp.drag&&!mbp.sampler&&!optionsVisible()&&!scaleVisible();
}
static BOOL spaceReadsArea(void){
    return canReadArea()&&shot.review&&editorUnobstructed()&&!lb.hover&&!footer.focus&&!footer.help;
}
static LPCWSTR editorStageHint(void){
    if(inProject())return editorBarWord(EH_PROJECT_KEYS);
    if(!shot.review){
        if(renderSource||windowArea()||shot.ctl->cmd==MULTI_REGION||shot.ctl->cmd==SCROLL_REGION||
           shot.ctl->afterOptions&AF_TEXT_ONLY||shot.scanQr)return editorBarWord(EH_STAGE);
        if(shot.down&&autoCompleteShot())return cfg.spaceText?formWord(FR_OCR):editorBarWord(EH_TIPS);
        return editorWord(previousFrameAvailable()?EW_REPEAT:EW_SELECT);
    }
    if(!canReadArea())return editorBarWord(EH_COMMIT);
    if(!spaceReadsArea())return editorBarWord(EH_COMMIT);
    return viewScale()==1&&studioTool()<=3?editorWord(EW_REVIEW):editorBarWord(EH_SCAN_KEYS);
}
static void editorResult(WCHAR out[220]){
    Session *s=shot.ctl;
    if(!s){*out=0;return;}
    RECT crop=shot.review?selectionRect():lb.desktop;
    int scale=currentPercent();
    int w=outputEdge(crop.right-crop.left,scale),h=outputEdge(crop.bottom-crop.top,scale);
    WCHAR format[64];StringCchCopyW(format,64,L"PNG");
    if(shot.scanQr)StringCchCopyW(format,64,editorBarWord(EH_QR));
    else if(s->afterOptions&AF_TEXT_ONLY)StringCchCopyW(format,64,L"OCR");
    else if(!inProject()&&ed.kind<=1&&cfg.v[SAVE]){
        if(cfg.v[FMT]==2)StringCchCopyW(format,64,workspaceWord(WS_AUTO));
        if(cfg.v[FMT]==1)StringCchPrintfW(format,64,L"JPEG %d%%",cfg.v[QUALITY]);
    }
    if((shot.review||inProject())&&!exportFits(crop,scale)){
        StringCchPrintfW(out,220,L"%d × %d  ·  %s",w,h,scaleHint(TRUE));return;
    }
    if(shot.review||inProject())StringCchPrintfW(out,220,L"%d × %d  ·  %s  ·  %s %d",w,h,format,editorBarWord(EH_COUNT),ed.n);
    else StringCchPrintfW(out,220,L"%s %d",editorBarWord(EH_COUNT),ed.n);
}
static BOOL editorButtonEnabled(int id){
    if(id==EB_UNDO||id==EB_REDO)return historyAvailable(id==EB_UNDO?LB_UNDO:LB_REDO);
    if(id==EB_DONE)return inProject()||shot.review;
    return id>0&&id<EB_COUNT;
}
static LPCWSTR editorButtonName(int id){
    switch(id){
        case EB_UNDO:return editorBarWord(EH_UNDO);
        case EB_REDO:return editorBarWord(EH_REDO);
        case EB_HELP:return editorBarWord(EH_INFO);
        case EB_OCR:return editorBarWord(EH_SCAN);
        case EB_QR:return editorBarWord(EH_QR_TITLE);
        case EB_REDACT:return editorBarWord(EH_PRIVACY);
        case EB_MEASURE:return editorBarWord(EH_RULER);
        case EB_PROJECT:return editorWord(EW_PROJECT);
        case EB_DONE:return inProject()?editorWord(EW_EXPORT):editorBarWord(EH_DONE);
    }
    return L"";
}
static LPCWSTR editorButtonIcon(int id){
    static const LPCWSTR codes[EB_COUNT]={NULL,L"common/undo",L"common/redo",L"sharey/copy-text",
        L"utility/qr",L"utility/redact",L"utility/measure",L"common/save",L"common/info",L"common/check"};
    return codes[id];
}
static LPCWSTR editorButtonGlyph(int id){
    static const LPCWSTR glyph[EB_COUNT]={L"",L"↶",L"↷",L"OCR",L"QR",L"▨",L"U",L"↓",L"?",L"✓"};
    return glyph[id];
}
static void editorBounds(EditorBand *band){
    RECT bounds=lb.work;
    int dpi=lb.tipScale;
    if(inProject())bounds=projectView;
    else if(shot.review&&!IsRectEmpty(&shot.monitor)){
        bounds=shot.monitor;if(!EqualRect(&bounds,&lb.work))dpi=shot.tagScale;
    }else if(!IsRectEmpty(&assist.monitor)){
        bounds=assist.monitor;if(!EqualRect(&bounds,&lb.work))dpi=assist.scale;
    }
    if(IsRectEmpty(&bounds))bounds=lb.desktop;
    band->bounds=bounds;
    int fit=min((bounds.right-bounds.left)*100/204,(bounds.bottom-bounds.top)*100/232);
    band->dpi=max(75,min(fit,min(dpi?dpi:100,240)));editorBarFonts(band->dpi);
}
static INT64 ebCovered(RECT rect,RECT target){
    RECT part;
    return IntersectRect(&part,&rect,&target)?(INT64)(part.right-part.left)*(part.bottom-part.top):0;
}
// Keep controls outside the selection whenever space allows. The view can be
// zoomed or panned and the toolbar can live on any edge of either display.
static RECT editorBandPosition(RECT work,int width,int height){
    int pad=ebDip(8);
    RECT area={0},best={0};
    if(shot.review){
        POINT a=viewPixel(shot.start),b=viewPixel(shot.last);
        area=(RECT){min(a.x,b.x),min(a.y,b.y),max(a.x,b.x),max(a.y,b.y)};
        InflateRect(&area,pad,pad);
    }
    int start=(work.left+work.right-width)/2;
    RECT tag=shot.mark.active&&!inProject()&&viewScale()==1?shot.mark.tag:(RECT){0};
    if(!IsRectEmpty(&tag))InflateRect(&tag,pad/2,pad/2);
    int x[]={start,work.left+pad,work.right-width-pad,area.left-width,area.right};
    int y[]={work.bottom-ebDip(14)-height,area.top-height,area.bottom,lb.box.top-height-pad,
        lb.box.bottom+pad,mbp.box.top-height-pad,mbp.box.bottom+pad,work.top+pad,
        tag.top-height,tag.bottom};
    INT64 bestCost=INT64_MAX;
    for(unsigned j=0;j<ARRAYSIZE(y);j++)for(unsigned i=0;i<ARRAYSIZE(x);i++){
        int l=max(work.left,min(x[i],work.right-width)),t=max(work.top,min(y[j],work.bottom-height));
        RECT next={l,t,l+width,t+height};
        INT64 controls=ebCovered(next,lb.box)+ebCovered(next,mbp.box);
        INT64 cost=ebCovered(next,area)+controls*32+ebCovered(next,tag)*16;
        if(cost<bestCost){bestCost=cost;best=next;if(!cost)return best;}
    }
    return best;
}
static void editorBandLayout(EditorBand *band){
    if(scanActive()||measuring||lb.drag||!editorUnobstructed()||lb.hidden||ed.message[0]||!nativeFrame())return;
    editorBounds(band);RECT b=band->bounds;
    int cx=(b.left+b.right)/2,space=b.right-b.left-ebDip(18);
    if(space<ebDip(175)||b.bottom-b.top<ebDip(138))return;
    BOOL plain=!inProject()&&!shot.review&&!ed.n;
    if(plain&&cfg.hideTips)return;
    band->plain=plain;
    if(!cfg.hideTips)StringCchCopyW(band->line,220,editorStageHint());
    if(plain){
        int width=min(space,ebDip(456)),bottom=b.bottom-ebDip(18);
        band->area=(RECT){cx-width/2,bottom-ebDip(34),cx+(width+1)/2,bottom};
        if(ebCovered(band->area,lb.box)||ebCovered(band->area,mbp.box)||
           (shot.mark.active&&ebCovered(band->area,shot.mark.tag))){
            band->area=editorBandPosition(b,width,ebDip(34));bottom=band->area.bottom;
        }
        band->hint=band->area;
        if(!shot.down){
            band->hint.left+=ebDip(6);band->hint.right-=ebDip(36);
            band->keys[EB_HELP]=(RECT){band->hint.right,band->area.top+ebDip(2),band->area.right-ebDip(3),bottom-ebDip(2)};
        }
        return;
    }
    editorResult(band->summary);
    band->undo=historyAvailable(LB_UNDO);band->redo=historyAvailable(LB_REDO);
    int keys[EB_COUNT],n=0;
    if(shot.ctl->cmd!=SCROLL_REGION){keys[n++]=EB_UNDO;keys[n++]=EB_REDO;}
    if(scanReady()){keys[n++]=EB_OCR;keys[n++]=EB_QR;keys[n++]=EB_REDACT;}
    if(rulerAllowed())keys[n++]=EB_MEASURE;
    if(!renderSource&&!shot.scanQr&&shot.ctl->cmd!=SCROLL_REGION)keys[n++]=EB_PROJECT;
    keys[n++]=EB_HELP;
    if(inProject()||shot.review)keys[n++]=EB_DONE;
    int width=min(space,ebDip(630));
    BOOL split=width-ebDip(14)<n*ebDip(29);
    int cols=split?(n+1)/2:n;
    int step=min(ebDip(min(42,captureStep(cfg.v[COMPACT]))),(width-ebDip(14))/cols),buttons=cols*step;
    BOOL stacked=split||width-buttons<ebDip(260);
    int height=ebDip(46+(stacked?24:0)+(split?36:0)+(*band->line?24:0));
    band->area=editorBandPosition(b,width,height);
    int left=band->area.left,right=band->area.right,top=band->area.top,bottom=band->area.bottom;
    cx=(left+right)/2;
    int y=top+ebDip(stacked?28:5),x=stacked?cx-buttons/2:right-ebDip(6)-buttons;
    band->status=stacked?(RECT){left+ebDip(9),top+ebDip(3),right-ebDip(9),y}:
        (RECT){left+ebDip(14),y,x-ebDip(8),y+ebDip(36)};
    for(int i=0;i<n;i++){
        if(i==cols){x=cx-(n-cols)*step/2;y+=ebDip(36);}
        band->keys[keys[i]]=(RECT){x+ebDip(1),y,x+step-ebDip(1),y+ebDip(36)};x+=step;
    }
    if(*band->line)band->hint=(RECT){left+ebDip(8),y+ebDip(36),right-ebDip(8),bottom-ebDip(3)};
}
static void editorBarUpdate(HWND w){
    if(!inStudio()||footer.help||measuring)return;
    EditorBand next={0};editorBandLayout(&next);
    if(memcmp(&next,&footer.band,sizeof(next))){
        if(IsRectEmpty(&next.keys[footer.focus]))footer.focus=0;
        if(IsRectEmpty(&next.keys[footer.hot]))footer.hot=0;
        barRedraw(w,footer.band.area);footer.band=next;editorObstruction=next.area;barRedraw(w,next.area);
    }
}
static void ebLine(HDC dc,RECT r,LPCWSTR value,COLORREF color,HFONT font,UINT format,int baseline){
    if(IsRectEmpty(&r))return;
    HGDIOBJ old=SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    barFitLine(dc,r,value,format,baseline);
    SelectObject(dc,old);
}
static void ebText(HDC dc,RECT r,LPCWSTR value,COLORREF color,HFONT font,UINT format){
    ebLine(dc,r,value,color,font,format,0);
}
static COLORREF ebSurface(void){
#ifdef SY_M1_METRICS
    if(captureLightSide()&&pvLightSurface(shot.paper,shot.ink))return captureSurface(TRUE);
#endif
    return surfaceStyle(&cfg).fill;
}
static void paintEditorBar(HDC dc){
    EditorBand *b=&footer.band;
    if(IsRectEmpty(&b->area)||!RectVisible(dc,&b->area)||footer.help)return;
    int saved=SaveDC(dc);
    COLORREF bg=capturePaper(),fg=shot.ink,dim=mix(bg,fg,75),accent=readableAccent(shot.accent,bg);
    barBox(dc,b->area,barSurfaceRadius(footer.dpi,ebDip(14)),bg,captureEdge(bg));
    int over=footer.focus?footer.focus:footer.hot;
    if(!b->plain)ebText(dc,b->status,b->summary,fg,footer.body,DT_CENTER);
    LPCWSTR hint=over?editorButtonName(over):b->line;
    if(!IsRectEmpty(&b->hint))ebText(dc,b->hint,hint,over?accent:b->plain?fg:dim,footer.body,DT_CENTER);
    else if(over){
        barBox(dc,b->status,ebDip(4),bg,bg);
        ebText(dc,b->status,hint,accent,footer.body,DT_CENTER);
    }
    int first=b->area.right;
    for(int i=1;i<EB_COUNT;i++){
        RECT r=b->keys[i];if(IsRectEmpty(&r))continue;
        first=min(first,r.left);
        BOOL on=editorButtonEnabled(i),active=over==i&&on;
        COLORREF ink=on?(active||i==EB_DONE?accent:fg):mix(bg,fg,35);
        if(active||i==EB_DONE){
            COLORREF fill=mix(bg,accent,footer.down==i?32:active?18:12);
            int radius=barButtonRadius(r.right-r.left,r.bottom-r.top,barSurfaceRadius(footer.dpi,ebDip(12)));
            barBox(dc,r,radius,fill,footer.focus==i?accent:fill);
        }
        int width=captureIcon(footer.dpi,min(r.right-r.left,r.bottom-r.top)-ebDip(4));LPCWSTR code=editorButtonIcon(i);
        if(!code||!utilityIcon(dc,code,(r.left+r.right-width)/2,(r.top+r.bottom-width)/2,width,ink))
            ebText(dc,r,editorButtonGlyph(i),ink,footer.heading,DT_CENTER);
    }
    if(!b->plain&&first>b->status.right&&first<b->area.right){
        int h=captureIcon(footer.dpi,ebDip(24));
        captureDivider(dc,(first+b->status.right)/2,(b->status.top+b->status.bottom-h)/2,h,footer.dpi,bg);
    }
    RestoreDC(dc,saved);
}
