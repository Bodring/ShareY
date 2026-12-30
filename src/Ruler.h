#pragma once
#include "RulerWords.h"
// U is a transient overlay, not a new project tool ID. All measurements are
// in source pixels; only the overlay is transformed by canvas zoom and pan.
static struct {
    BOOL dragging,fixed;
    POINT start,end;
    RECT gap,damage,badge;
    unsigned edges;
    WCHAR text[180];
} ruler;
static POINT rulerLimit(POINT p){
    return (POINT){max(0,min(p.x,shot.ctl->width-1)),max(0,min(p.y,shot.ctl->height-1))};
}
static POINT rulerSnap(POINT a,POINT b){
    int dx=b.x-a.x,dy=b.y-a.y;if(!dx&&!dy)return b;
    int k=(int)round(atan2(dy,dx)*4/MARK_PI);
    int sx=(int)round(cos(k*MARK_PI/4)),sy=(int)round(sin(k*MARK_PI/4));
    int step=(int)round(hypot(dx,dy)/(sx&&sy?sqrt(2.):1.));
    if(sx)step=min(step,sx<0?a.x:shot.ctl->width-1-a.x);
    if(sy)step=min(step,sy<0?a.y:shot.ctl->height-1-a.y);
    return (POINT){a.x+sx*step,a.y+sy*step};
}
static void rulerValue(POINT a,POINT b,WCHAR out[180]){
    LONG x=b.x-a.x,y=b.y-a.y;
    double length=hypot(x,y),angle=length?atan2(y,x)*180/MARK_PI:0;
    StringCchPrintfW(out,180,L"ΔX %ld  ×  ΔY %ld   ·   %.1f %s   ·   %.1f°",x,y,length,editorBarWord(EH_PX),angle);
    if(currentLanguage==0||currentLanguage==2||currentLanguage==3||currentLanguage==4)
        for(WCHAR *p=out;*p;p++)if(*p==L'.')*p=L',';
}
static int edgeContrast(DWORD a,DWORD b){
    int d=0;
    for(int i=0;i<32;i+=8){
        int channel=abs((int)((a>>i)&255)-(int)((b>>i)&255));
        d=max(d,channel);
    }
    return d;
}
static int nearestEdge(POINT p,int dx,int dy,int maximum){
    const DWORD *first=(const DWORD*)shot.bgra+(size_t)p.y*shot.ctl->width+p.x;
    int stride=dy*shot.ctl->width+dx;
    // Require a local step. A slow gradient across a large flat area isn't
    // an edge. Compare a three-pixel span for anti-aliased boundaries.
    for(int k=1;k<=maximum;k++){
        DWORD sample=first[k*stride];
        if(edgeContrast(sample,first[(k-1)*stride])>=22||
            (k>=3&&edgeContrast(sample,first[(k-3)*stride])>=35))return k;
    }
    return 0;
}
static void rulerProbe(POINT p){
    ruler.edges=0;ruler.gap=(RECT){p.x,p.y,p.x+1,p.y+1};
    if(!shot.bgra)return;
    RECT bounds=lb.desktop;
    if(!inProject()&&!renderSource&&!IsRectEmpty(&assist.monitor)&&PtInRect(&assist.monitor,p))bounds=assist.monitor;
    int l=nearestEdge(p,-1,0,p.x-bounds.left),r=nearestEdge(p,1,0,bounds.right-p.x-1);
    int t=nearestEdge(p,0,-1,p.y-bounds.top),b=nearestEdge(p,0,1,bounds.bottom-p.y-1);
    if(l){ruler.gap.left=p.x-l+1;ruler.edges|=1;}
    if(r){ruler.gap.right=p.x+r;ruler.edges|=2;}
    if(t){ruler.gap.top=p.y-t+1;ruler.edges|=4;}
    if(b){ruler.gap.bottom=p.y+b;ruler.edges|=8;}
    BOOL width=(ruler.edges&3)==3,height=(ruler.edges&12)==12;
    if(width&&height)StringCchPrintfW(ruler.text,180,L"%s   ·   %ld × %ld %s",rulerWord(RW_EDGE),ruler.gap.right-ruler.gap.left,ruler.gap.bottom-ruler.gap.top,editorBarWord(EH_PX));
    else if(width||height)StringCchPrintfW(ruler.text,180,L"%s   ·   %s %ld %s",rulerWord(RW_EDGE),width?L"↔":L"↕",width?ruler.gap.right-ruler.gap.left:ruler.gap.bottom-ruler.gap.top,editorBarWord(EH_PX));
    else StringCchCopyW(ruler.text,180,rulerWord(RW_START));
}
static void rulerLayout(HWND w){
    if(!measuring)return;
    barRedraw(w,ruler.damage);barRedraw(w,ruler.badge);
    POINT a=viewPixel(ruler.start),b=viewPixel(ruler.end);
    BOOL line=ruler.dragging||ruler.fixed;
    if(!line){
        a=viewPixel((POINT){ruler.gap.left,ruler.gap.top});
        b=viewPixel((POINT){ruler.gap.right,ruler.gap.bottom});
    }
    ruler.damage=(RECT){min(a.x,b.x),min(a.y,b.y),max(a.x,b.x)+1,max(a.y,b.y)+1};
    InflateRect(&ruler.damage,ebDip(18),ebDip(18));
    RECT bounds=footer.band.bounds;
    if(IsRectEmpty(&bounds))bounds=inProject()?projectView:lb.work;
    int width=min(ebDip(348),bounds.right-bounds.left-ebDip(8)),height=ebDip(40);
    POINT pointer=viewPixel(ruler.end);
    int x=max(bounds.left,min(pointer.x-width/2,bounds.right-width)),y=pointer.y+ebDip(24);
    if(y+height>bounds.bottom-ebDip(55))y=max(bounds.top,pointer.y-height-ebDip(24));
    ruler.badge=(RECT){x,y,x+width,y+height};
    barRedraw(w,ruler.damage);barRedraw(w,ruler.badge);
}
static void rulerUpdate(HWND w,POINT p,BOOL snap){
    p=rulerLimit(viewPoint(p));
    if(!inProject()&&!renderSource){
        assistMonitor(p);
        if(!EqualRect(&footer.band.bounds,&assist.monitor))barRedraw(w,lb.desktop);
        footer.band.bounds=assist.monitor;
        editorBarFonts(assist.scale);
    }
    if(ruler.dragging){
        ruler.edges=0;ruler.end=snap?rulerSnap(ruler.start,p):p;
        rulerValue(ruler.start,ruler.end,ruler.text);
    }else if(!ruler.fixed){
        ruler.start=ruler.end=p;rulerProbe(p);
    }
    rulerLayout(w);
}
static void rulerBegin(HWND w){
    if(!rulerAllowed()||!editorUnobstructed()||!shot.bgra)return;
    ZeroMemory(&ruler,sizeof(ruler));measuring=TRUE;
    POINT p=ed.mouse;
    if(!ed.mouseKnown){
        if(!testing&&GetCursorPos(&p))p=framePoint(p);
        else p=(POINT){(lb.work.left+lb.work.right)/2,(lb.work.top+lb.work.bottom)/2};
    }
    hoverBar(w,0);assistMove(w,p,FALSE,FALSE);
    footer.focus=footer.hot=footer.down=0;
    editorBounds(&footer.band);rulerUpdate(w,p,FALSE);
    barRedraw(w,inProject()?projectView:lb.desktop);
}
static void rulerEnd(HWND w){
    measuring=FALSE;
    ZeroMemory(&ruler,sizeof(ruler));editorBarUpdate(w);barRedraw(w,inProject()?projectView:lb.desktop);
}
static BOOL rulerAdd(HWND w){
    if(!ruler.fixed||ed.n>MAX_MARKS-2||!studioPrepare()||!startPaint())return FALSE;
    POINT a=ruler.start,b=ruler.end;
    if(a.x==b.x&&a.y==b.y)return FALSE;
    Mark line={.tool=7,.a=a,.b=b,.style=ed.style[7]};
    line.style.stroke=shot.accent;line.style.alpha=255;line.style.width=2;line.style.dash=0;
    Mark label={.tool=11,.style=ed.style[11],.text=_wcsdup(ruler.text)};
    if(!label.text)return FALSE;
    label.style.size=14;label.style.bold=0;label.style.stroke=shot.ink;label.style.alpha=255;
    label.style.fill=shot.paper;label.style.fillAlpha=255;label.style.radius=5;label.style.width=0;
    fitMarkText(&label);
    RECT bounds=shot.review?selectionRect():lb.desktop;
    int ww=label.b.x,hh=label.b.y;
    label.a.x=max(bounds.left,min((a.x+b.x-ww)/2,bounds.right-ww));
    label.a.y=max(bounds.top,min((a.y+b.y)/2+7,bounds.bottom-hh));
    label.b=(POINT){label.a.x+ww,label.a.y+hh};
    BYTE both[MAX_MARKS]={0};both[ed.n]=both[ed.n+1]=1;
    if(!recordBatch(both,TRUE,FALSE)){releaseMark(&label);return FALSE;}
    ed.list[ed.n++]=line;ed.list[ed.n++]=label;
    setPick(w,makePick(both));finishChange();rulerEnd(w);return TRUE;
}
static BOOL rulerMouse(HWND w,UINT msg,POINT p){
    if(!measuring)return FALSE;
    if(msg==WM_LBUTTONDOWN){
        ruler.fixed=FALSE;ruler.dragging=TRUE;ruler.start=rulerLimit(viewPoint(p));
    }
    if(ruler.dragging||!ruler.fixed)rulerUpdate(w,p,GetKeyState(VK_SHIFT)<0);
    if(msg==WM_LBUTTONUP&&ruler.dragging){
        ruler.dragging=FALSE;ruler.fixed=ruler.start.x!=ruler.end.x||ruler.start.y!=ruler.end.y;
        if(!ruler.fixed)rulerUpdate(w,p,FALSE);
    }
    return TRUE;
}
static void rulerKey(HWND w,UINT msg,WPARAM key,LPARAM flags){
    if(msg!=WM_KEYDOWN||(flags&(1L<<30)))return;
    if(key==VK_ESCAPE||key=='U'){rulerEnd(w);return;}
    if(key=='C'&&(ruler.fixed||(ruler.edges&3)==3||(ruler.edges&12)==12)){
        BOOL ok=copyNativeText(w,ruler.text);studioNotice(rulerWord(ok?RW_COPIED:RW_COPY_ERROR));
    }
    if(key==VK_RETURN&&ruler.fixed&&!rulerAdd(w))studioNotice(rulerWord(RW_ERROR));
}
static void rulerStroke(HDC dc,POINT a,POINT b,int size,COLORREF ink,BOOL endCaps){
    HPEN pen=CreatePen(PS_SOLID,max(1,size),ink);if(!pen)return;
    HGDIOBJ old=SelectObject(dc,pen);MoveToEx(dc,a.x,a.y,NULL);LineTo(dc,b.x,b.y);
    if(endCaps){
        int d=ebDip(4);
        POINT ends[]={a,b};
        for(int i=0;i<2;i++){
            POINT p=ends[i];
            MoveToEx(dc,p.x-d,p.y,NULL);LineTo(dc,p.x+d+1,p.y);
            MoveToEx(dc,p.x,p.y-d,NULL);LineTo(dc,p.x,p.y+d+1);
        }
    }
    SelectObject(dc,old);DeleteObject(pen);
}
static void rulerPaint(HDC dc){
    if(!measuring)return;
    int saved=SaveDC(dc);POINT a=viewPixel(ruler.start),b=viewPixel(ruler.end);
    COLORREF bg=ebSurface(),ink=shot.ink,accent=readableAccent(shot.accent,bg);
    if(RectVisible(dc,&ruler.damage)){
        for(int pass=0;pass<2;pass++){
            COLORREF color=pass?accent:shot.paper;
            int width=ebDip(pass?2:4);
            if(ruler.dragging||ruler.fixed)rulerStroke(dc,a,b,width,color,TRUE);
            else{
                POINT l=viewPixel((POINT){ruler.gap.left,ruler.gap.top});
                POINT r=viewPixel((POINT){ruler.gap.right,ruler.gap.bottom});
                if(ruler.edges&3)rulerStroke(dc,(POINT){l.x,b.y},(POINT){r.x,b.y},width,color,TRUE);
                if(ruler.edges&12)rulerStroke(dc,(POINT){b.x,l.y},(POINT){b.x,r.y},width,color,TRUE);
                int d=ebDip(10);
                rulerStroke(dc,(POINT){b.x-d,b.y},(POINT){b.x+d,b.y},width,color,FALSE);
                rulerStroke(dc,(POINT){b.x,b.y-d},(POINT){b.x,b.y+d},width,color,FALSE);
            }
        }
    }
    if(RectVisible(dc,&ruler.badge)){
        barBox(dc,ruler.badge,ebDip(9),bg,accent);
        ebText(dc,ruler.badge,ruler.text,ink,footer.body,DT_CENTER);
    }
    RECT r=footer.band.bounds;
    if(IsRectEmpty(&r))r=inProject()?projectView:lb.work;
    int half=min(ebDip(337),(r.right-r.left)/2-ebDip(5)),cx=(r.left+r.right)/2;
    RECT hint={cx-half,r.bottom-ebDip(48),cx+half,r.bottom-ebDip(14)};
    if(!ed.message[0]&&RectVisible(dc,&hint)){
        barBox(dc,hint,ebDip(8),bg,mix(bg,ink,24));
        ebText(dc,hint,rulerWord(half>=ebDip(288)?RW_HINT:RW_SHORT),ink,footer.body,DT_CENTER);
    }
    RestoreDC(dc,saved);
}
