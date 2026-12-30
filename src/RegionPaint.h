#pragma once
#include "grip-alpha.h"
// Source-pixel rendering, as in ShareX 22.5 RegionSelectionOverlay. One tiny
// DIB holds both the black dimmer pixel and the resizable handle with shadow.
static BOOL ensureStamp(HDC dc){
    if(shot.stamp)return TRUE;
    BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=27,.biHeight=-26,
        .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    DWORD *data=NULL;
    HDC src=CreateCompatibleDC(dc);
    HBITMAP bitmap=src?CreateDIBSection(src,&bi,DIB_RGB_COLORS,(void**)&data,NULL,0):NULL;
    if(!src||!bitmap||!data){
        if(src)DeleteDC(src);if(bitmap)DeleteObject(bitmap);return FALSE;
    }
    for(int j=0;j<26;j++)for(int i=0;i<26;i++){
        const BYTE *av=gripAV[j<13?12-j:j-13][i<13?12-i:i-13];
        data[j*27+i]=((DWORD)av[0]<<24)|((DWORD)av[1]*0x010101);
    }
    data[26]=0xff000000;
    shot.stampOld=SelectObject(src,bitmap);shot.stampBitmap=bitmap;shot.stamp=src;
    return TRUE;
}
// Difference of two rectangles as at most four non-overlapping strips.
static int regionStrips(RECT area,RECT except,RECT *out){
    if(IsRectEmpty(&area))return 0;
    RECT r;
    if(!IntersectRect(&r,&area,&except)){out[0]=area;return 1;}
    int n=0;
    if(area.top<r.top)out[n++]=(RECT){area.left,area.top,area.right,r.top};
    if(area.bottom>r.bottom)out[n++]=(RECT){area.left,r.bottom,area.right,area.bottom};
    if(area.left<r.left)out[n++]=(RECT){area.left,r.top,r.left,r.bottom};
    if(area.right>r.right)out[n++]=(RECT){r.right,r.top,area.right,r.bottom};
    return n;
}
static int changedRegions(const SelectionMark *a,const SelectionMark *b,RECT bands[20]){
    int n=markBands(a,bands);
    n+=markBands(b,bands+n);
    RECT x=a->active?a->area:(RECT){0},y=b->active?b->area:(RECT){0};
    n+=regionStrips(x,y,bands+n);
    n+=regionStrips(y,x,bands+n);
    RECT bounds[2]={x,y};
    for(int i=0;i<2;i++)if(!IsRectEmpty(&bounds[i])){
        LONG cx=(bounds[i].left+bounds[i].right)/2,cy=(bounds[i].top+bounds[i].bottom)/2;
        bands[n++]=(RECT){cx-12,cy-12,cx+12,cy+12};
    }
    return n;
}
static void dimOutside(HDC dc,RECT clip){
    if(!ensureStamp(dc))return;
    RECT areas[4];int n=regionStrips(clip,shot.mark.active?shot.mark.area:(RECT){0},areas);
    BLENDFUNCTION dim={AC_SRC_OVER,0,(BYTE)MulDiv(cfg.dimPercent,255,100),0};
    for(int i=0;i<n;i++){
        RECT r=areas[i];if(!RectVisible(dc,&r))continue;
        AlphaBlend(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,shot.stamp,26,0,1,1,dim);
    }
}
static void barFitCaption(HDC,RECT,LPCWSTR,UINT);
static void infoPlate(HDC dc,RECT r,LPCWSTR line){
    if(IsRectEmpty(&r)||!RectVisible(dc,&r))return;
    HFONT old=SelectObject(dc,shot.tagFont?(HGDIOBJ)shot.tagFont:GetStockObject(DEFAULT_GUI_FONT));
    BOOL metric=line==shot.mark.label||line==shot.pointerLabel;
    COLORREF bg=RGB(39,39,39),edge=RGB(31,31,31),ink=RGB(216,218,219);
    if(metric&&shot.ink!=shot.paper){
        bg=capturePaper();ink=shot.ink;
        if(abs(cdLum(bg)-cdLum(ink))<96)ink=cdInk(bg);
        edge=captureEdge(bg);
    }
    int radius=metric?captureRadius(shot.tagScale,(r.bottom-r.top)/2):MulDiv(5,shot.tagScale,100);
    smoothBoxStep(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,radius,bg,edge,MulDiv(pixelStep,shot.tagScale,100));
    SetTextColor(dc,ink);SetBkMode(dc,TRANSPARENT);
    if(metric){
        int pad=min((r.right-r.left)/8,MulDiv(6,shot.tagScale,100));
        InflateRect(&r,-pad,0);barFitCaption(dc,r,line,DT_CENTER);
    }else{
        r=captionAxis(dc,r,line);
        DrawTextW(dc,line,-1,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
    }
    SelectObject(dc,old);
}
static void setPointerPlate(HWND w,POINT pt,BOOL visible){
    if(!shot.haveFrame||!w)return;
    if(visible==shot.pointerKnown&&(!visible||(pt.x==shot.pointer.x&&pt.y==shot.pointer.y)))return;
    if(!IsRectEmpty(&shot.pointerBox))InvalidateRect(w,&shot.pointerBox,FALSE);
    shot.pointerKnown=visible;shot.pointer=pt;SetRectEmpty(&shot.pointerBox);
    if(!visible)return;
    RECT bounds=tagMonitor((RECT){pt.x,pt.y,pt.x+1,pt.y+1});
    StringCchPrintfW(shot.pointerLabel,64,L"X: %ld Y: %ld",pt.x+shot.ctl->left,pt.y+shot.ctl->top);
    SIZE ext={0};
    int scale=shot.tagScale;
    if(!shot.source||!GetTextExtentPoint32W(shot.source,shot.pointerLabel,lstrlenW(shot.pointerLabel),&ext))ext.cx=MulDiv(98,scale,100);
    int width=ext.cx+MulDiv(16,scale,100),height=MulDiv(26,scale,100);
    int gap=MulDiv(18,scale,100),x=pt.x+gap,y=pt.y+gap;
    if(x+width>bounds.right)x=max(bounds.left,pt.x-width-gap);
    if(y+height>bounds.bottom)y=max(bounds.top,pt.y-height-gap);
    shot.pointerBox=(RECT){x,y,x+width,y+height};
    InvalidateRect(w,&shot.pointerBox,FALSE);
}
// A ten-pixel brush avoids thousands of individual GDI calls for the dashes
// of a large region. Keep the origin in device coordinates, including when a
// cropped toolbar shot uses a translated viewport.
static BOOL drawAntEdges(HDC dc,int x,int y,int w,int h){
    for(int axis=0;axis<2;axis++)if(!shot.ant[axis]){
        struct {BITMAPINFOHEADER head;DWORD pixels[100];} pattern={.head={
            .biSize=sizeof(BITMAPINFOHEADER),.biWidth=10,.biHeight=-10,.biBitCount=32,
            .biPlanes=1,.biCompression=BI_RGB}};
        for(int i=0;i<100;i++){
            int offset=axis?i/10:i%10;
            pattern.pixels[i]=offset%5==0?0xff045d8c:offset<5?0xff011119:0xff09aaff;
        }
        shot.ant[axis]=CreateDIBPatternBrushPt(&pattern,DIB_RGB_COLORS);
        if(!shot.ant[axis])return FALSE;
    }
    POINT origin={x,y},old;LPtoDP(dc,&origin,1);
    SetBrushOrgEx(dc,origin.x,origin.y,&old);
    HGDIOBJ prev=SelectObject(dc,shot.ant[0]);
    PatBlt(dc,x,y,w,1,PATCOPY);PatBlt(dc,x,y+h-1,w,1,PATCOPY);
    SelectObject(dc,shot.ant[1]);
    PatBlt(dc,x,y,1,h,PATCOPY);PatBlt(dc,x+w-1,y,1,h,PATCOPY);
    SelectObject(dc,prev);SetBrushOrgEx(dc,old.x,old.y,NULL);
    return TRUE;
}
static void paintRegion(HDC dc){
    RECT r=shot.mark.area;
    int x=r.left,y=r.top,w=r.right-x,h=r.bottom-y;
    if(w<=0||h<=0)return;
    COLORREF accent=RGB(9,170,255);
    SetDCBrushColor(dc,accent);
    if(!drawAntEdges(dc,x,y,w,h))FrameRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
    int cx=x+w/2,cy=y+h/2;
    for(int i=-1;i<=0;i++){
        SetDCBrushColor(dc,i?RGB(0,0,0):accent);
        aaBar(dc,cx-10+i,cy+i,21,1);aaBar(dc,cx+i,cy-10+i,1,21);
    }
    if(shot.mark.review&&shot.stamp){
        int xs[]={x,cx,r.right},ys[]={y,cy,r.bottom};
        BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        for(int i=0;i<3;i++)for(int j=0;j<3;j++)if(i!=1||j!=1)
            AlphaBlend(dc,xs[i]-13,ys[j]-13,26,26,shot.stamp,0,0,26,26,blend);
    }
    if(shot.mark.holdCue&&RectVisible(dc,&shot.mark.tag))shot.showedHold=TRUE;
    infoPlate(dc,shot.mark.tag,shot.mark.label);
}
