#pragma once
// Coordinates are pixels in the destination DC. Never read back the destination.
// Area coverage is evaluated only where the arc actually crosses a pixel.
#include <limits.h>
#include <math.h>

#ifndef SHAREY_PIXEL_STEP_DEFINED
#define SHAREY_PIXEL_STEP_DEFINED
static int pixelStep;
#endif
static int pixelUiScale=9600;

static inline unsigned aaCoverage(double x,double y,double r){
    if(r<=0)return 0;
    double r2=r*r;
    if(x*x+y*y>=r2)return 0;
    if((x+1)*(x+1)+(y+1)*(y+1)<=r2)return 255;
    // Integrate on the shallower axis. Results are identical across the diagonal.
    if(y>x){double t=x;x=y;y=t;}
    double amount=0;
    for(int i=0;i<8;i++){
        double pos=y+(i+.5)*.125;
        double span=r2-pos*pos;
        if(span<=0)break;
        double line=sqrt(span)-x;
        if(line<=0)break;
        amount+=line<1?line:1;
    }
    return (unsigned)(amount*(255./8.)+.5);
}
static inline DWORD aaSolid(COLORREF c){
    return 0xff000000u | ((DWORD)GetRValue(c)<<16) | ((DWORD)GetGValue(c)<<8) | GetBValue(c);
}
static inline DWORD aaPixel(unsigned outer,unsigned inside,COLORREF bg,COLORREF stroke,BOOL ring){
    unsigned border=outer-inside;
    if(ring){outer=border;inside=0;}
    if(!outer)return 0;
    if(inside==255)return aaSolid(bg);
    if(border==255)return aaSolid(stroke);
    // The two coverage terms are disjoint. Blend once in premultiplied BGRA.
    unsigned r=(GetRValue(bg)*inside+GetRValue(stroke)*border+127)/255;
    unsigned g=(GetGValue(bg)*inside+GetGValue(stroke)*border+127)/255;
    unsigned b=(GetBValue(bg)*inside+GetBValue(stroke)*border+127)/255;
    return ((DWORD)outer<<24)|(r<<16)|(g<<8)|b;
}
static inline BOOL aaBar(HDC d,int x,int y,int w,int h){
    if(w<1||h<1)return TRUE;
    RECT rc={x,y,x+w,y+h};
    return FillRect(d,&rc,(HBRUSH)GetStockObject(DC_BRUSH))!=0;
}
static BOOL aaShape(HDC d,int x,int y,int w,int h,int radius,COLORREF bg,COLORREF stroke,int thickness,BOOL ring){
    if(!d)return FALSE;
    if(w<=0||h<=0)return TRUE;
    if(x>INT_MAX-w||y>INT_MAX-h)return FALSE;
    RECT bounds={x,y,x+w,y+h};
    if(!RectVisible(d,&bounds))return TRUE;
    int shortSide=min(w,h),n=min(radius,shortSide/2);
    BOOL solid=!ring&&bg==stroke;
    if(n<=0){
        COLORREF old=SetDCBrushColor(d,stroke);
        BOOL ok=aaBar(d,x,y,w,h);
        if(!solid&&!ring&&w>2&&h>2){SetDCBrushColor(d,bg);ok&=aaBar(d,x+1,y+1,w-2,h-2);}
        SetDCBrushColor(d,old);return ok;
    }
    // Keep half-pixel centers for odd diameters. The middle column/row is straight.
    double r=n==shortSide/2?shortSide*.5:n;
    BOOL compact=(w<=2*n+1&&h<=2*n+1);
    int sw=compact?w:2*n,sh=compact?h:2*n;
    if((ULONGLONG)sw*sh>INT_MAX/4)return FALSE;
    BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=sw;info.bmiHeader.biHeight=-sh;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    DWORD *pixels=NULL;
    HDC src=CreateCompatibleDC(d);if(!src)return FALSE;
    HBITMAP image=CreateDIBSection(src,&info,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
    if(!image){DeleteDC(src);return FALSE;}
    HGDIOBJ old=SelectObject(src,image);
    if(!old){DeleteObject(image);DeleteDC(src);return FALSE;}
    for(int j=0;j<n;j++){
        DWORD *top=pixels+j*sw,*bottom=pixels+(sh-1-j)*sw;
        double dy=r-1-j;
        for(int i=0;i<n;i++){
            double dx=r-1-i;
            unsigned outer=aaCoverage(dx,dy,r);
            unsigned inner=solid||!outer?0:aaCoverage(dx,dy,r-thickness);
            DWORD pixel=aaPixel(outer,inner,bg,stroke,ring);
            top[i]=top[sw-i-1]=bottom[i]=bottom[sw-i-1]=pixel;
        }
    }
    const BLENDFUNCTION alpha={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    BOOL ok=TRUE;
    if(compact){
        DWORD core=ring?0:aaSolid(bg),edge=aaSolid(stroke);
        if(sw&1)for(int j=0;j<sh;j++)pixels[j*sw+n]=j<thickness||j>=sh-thickness?edge:core;
        if(sh&1)for(int i=0;i<sw;i++)pixels[n*sw+i]=i<thickness||i>=sw-thickness?edge:core;
        ok=AlphaBlend(d,x,y,w,h,src,0,0,w,h,alpha);
    }else{
        // Only the four corners need alpha. The intervening bars remain pure GDI.
        COLORREF prev=SetDCBrushColor(d,bg);
        int b=solid?0:1;
        ok&=aaBar(d,x+b,y+n,w-2*b,h-2*n);
        ok&=aaBar(d,x+n,y+b,w-2*n,n-b);
        ok&=aaBar(d,x+n,y+h-n,w-2*n,n-b);
        if(b){
            SetDCBrushColor(d,stroke);
            ok&=aaBar(d,x+n,y,w-2*n,1);
            ok&=aaBar(d,x+n,y+h-1,w-2*n,1);
            ok&=aaBar(d,x,y+n,1,h-2*n);
            ok&=aaBar(d,x+w-1,y+n,1,h-2*n);
        }
        SetDCBrushColor(d,prev);
        ok&=AlphaBlend(d,x,y,n,n,src,0,0,n,n,alpha);
        ok&=AlphaBlend(d,x+w-n,y,n,n,src,n,0,n,n,alpha);
        ok&=AlphaBlend(d,x,y+h-n,n,n,src,0,n,n,n,alpha);
        ok&=AlphaBlend(d,x+w-n,y+h-n,n,n,src,n,n,n,n,alpha);
    }
    SelectObject(src,old);DeleteObject(image);DeleteDC(src);
    return ok;
}
// A single mirrored staircase for the fill, outline, popup region and HUD
// alpha. Its step is a design unit, while borders remain one device pixel.
typedef struct {int cell,count;} PixelCorner;
static PixelCorner pixelCorner(int w,int h,int radius,int step){
    int side=min(w,h);
    if(radius<=0||side<3||step<=0)return (PixelCorner){0};
    // Small switch knobs and window glyphs need a recognizable flat middle.
    int cell=min(step,max(1,side/5));
    int count=(min(radius,side/2)+cell/2)/cell;
    return (PixelCorner){cell,max(1,min(count,(side-1)/2/cell))};
}
static inline int pixelCut(PixelCorner p,int i){
    if(i>=p.count)return 0;
    // Sample the same point on both axes so a diagonal stays symmetric.
    double r=p.count,y=r-i-.25;
    int cells=(int)ceil(r-sqrt(r*r-y*y)-.25);
    return max(cells,i==0?1:0)*p.cell;
}
// Draw only horizontal spans. No allocations, bitmap resampling or readback.
// The inside contour is the same staircase translated inward one pixel.
static BOOL pixelBands(HDC dc,int x,int y,int w,int h,PixelCorner p){
    BOOL ok=TRUE;
    int row=0;
    for(int i=0;i<p.count;i++){
        int cut=pixelCut(p,i);
        if(!cut)break;
        int n=min(p.cell,h/2-row);
        ok&=aaBar(dc,x+cut,y+row,w-2*cut,n);
        ok&=aaBar(dc,x+cut,y+h-row-n,w-2*cut,n);
        row+=n;
    }
    return ok&aaBar(dc,x,y+row,w,h-2*row);
}
static BOOL smoothBoxStep(HDC d,int x,int y,int w,int h,int radius,COLORREF bg,COLORREF stroke,int step){
    if(!pixelStep||radius<=0)return aaShape(d,x,y,w,h,radius,bg,stroke,1,FALSE);
    if(!d)return FALSE;
    if(w<=0||h<=0)return TRUE;
    if(x>INT_MAX-w||y>INT_MAX-h)return FALSE;
    RECT bounds={x,y,x+w,y+h};
    if(!RectVisible(d,&bounds))return TRUE;
    PixelCorner p=pixelCorner(w,h,radius,max(1,step));
    COLORREF old=SetDCBrushColor(d,stroke);
    BOOL ok=pixelBands(d,x,y,w,h,p);
    if(bg!=stroke&&w>2&&h>2){
        SetDCBrushColor(d,bg);
        ok&=pixelBands(d,x+1,y+1,w-2,h-2,p);
    }
    SetDCBrushColor(d,old);
    return ok;
}
static BOOL smoothBox(HDC d,int x,int y,int w,int h,int radius,COLORREF bg,COLORREF stroke){
    int step=pixelStep?MulDiv(pixelStep,pixelUiScale,9600):0;
    return smoothBoxStep(d,x,y,w,h,radius,bg,stroke,step);
}
// Borderless popup only. The system owns the region after SetWindowRgn.
static inline BOOL pixelPopup(HWND wnd,int w,int h,int radius,int step){
    if(!pixelStep||!wnd||radius<=0)return FALSE;
    PixelCorner p=pixelCorner(w,h,radius,max(1,step));
    if(!p.cell)return FALSE;
    HRGN region=CreateRectRgn(0,0,w,h),cutout=CreateRectRgn(0,0,0,0);
    BOOL ok=region&&cutout;
    for(int i=0;ok&&i<p.count;i++){
        int cut=pixelCut(p,i);
        if(!cut)break;
        for(int k=0;k<4&&ok;k++){
            int x=k&1?w-cut:0,y=k&2?h-(i+1)*p.cell:i*p.cell;
            ok=SetRectRgn(cutout,x,y,x+cut,y+p.cell)&&CombineRgn(region,region,cutout,RGN_DIFF)!=ERROR;
        }
    }
    if(cutout)DeleteObject(cutout);
    if(ok&&SetWindowRgn(wnd,region,FALSE))return TRUE;
    if(region)DeleteObject(region);
    return FALSE;
}
static BOOL smoothRing(HDC d,int cx,int cy,int radius,int thickness,COLORREF stroke){
    if(thickness<=0||radius<0)return TRUE;
    if(radius>(INT_MAX-1)/2||cx<INT_MIN+radius||cy<INT_MIN+radius)return FALSE;
    int size=2*radius+1;
    if(thickness>radius)return aaShape(d,cx-radius,cy-radius,size,size,radius,stroke,stroke,1,FALSE);
    return aaShape(d,cx-radius,cy-radius,size,size,radius,stroke,stroke,thickness,TRUE);
}

