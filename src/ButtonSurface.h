#pragma once
#include "ButtonLight.h"

enum { FLAT_BUTTON=865, RAISED_BUTTON, ROUND_WINDOW, FILL_SELECTION };
static LPCWSTR surfaceWord(int i){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Плоские",L"Flat",L"Flach",L"Planos",L"Plats",L"扁平"},
        {L"Объёмные",L"Raised",L"Plastisch",L"Con relieve",L"En relief",L"立体"},
        {L"Скруглять углы окна",L"Round window corners",L"Fensterecken abrunden",L"Redondear esquinas de la ventana",L"Arrondir les angles de la fenêtre",L"圆角窗口"},
        {L"Стиль кнопок",L"Button style",L"Tastenstil",L"Estilo de botones",L"Style des boutons",L"按钮样式"},
        {L"При разворачивании углы остаются прямыми",L"Maximized windows keep square corners",L"Maximierte Fenster behalten gerade Ecken",L"Al maximizar, las esquinas quedan rectas",L"Les angles restent droits en plein écran",L"最大化时保留直角"},
        {L"Заливка вместо обводки",L"Use fills instead of outlines",L"Füllung statt Umrandung",L"Relleno en vez de contorno",L"Remplissage sans contour",L"使用填充代替描边"}
    };
    return labels[i][currentLanguage<LANG_COUNT?currentLanguage:1];
}
static BOOL finishChoice(int id){return id==FLAT_BUTTON||id==RAISED_BUTTON;}
static COLORREF litColor(COLORREF c,int light){
    return RGB(litChannel(GetRValue(c),light),litChannel(GetGValue(c),light),litChannel(GetBValue(c),light));
}
// A narrow vertical strip contains the two end caps and ONE repeatable column.
// Even a full-width row needs at most (height + 1) * height pixels, freed immediately.
static BOOL reliefRun(HDC dc,const POINT *positions,int count,int w,int h,int radius,int step,COLORREF bg,COLORREF edge,BOOL down){
    if(w<6||h<6||h>512)return FALSE;
    int side=min(w,h),n=max(0,min(radius,side/2));
    double r=n==side/2?side*.5:n;
    PixelCorner p=pixelCorner(w,h,n,step);
    int cap=min(w/2,max(1,p.count?p.count*p.cell+1:n)),sw=cap*2+1;
    BITMAPINFO bi={0};
    bi.bmiHeader=(BITMAPINFOHEADER){.biSize=sizeof(BITMAPINFOHEADER),.biWidth=sw,.biHeight=-h,.biPlanes=1,.biBitCount=32};
    HDC src=CreateCompatibleDC(dc);if(!src)return FALSE;
    DWORD *data=NULL;
    HBITMAP bmp=CreateDIBSection(src,&bi,DIB_RGB_COLORS,(void**)&data,NULL,0);
    if(!bmp){DeleteDC(src);return FALSE;}
    HGDIOBJ old=SelectObject(src,bmp);
    if(!old){DeleteObject(bmp);DeleteDC(src);return FALSE;}
    BOOL dark=GetRValue(bg)*3+GetGValue(bg)*6+GetBValue(bg)<1200;
    BOOL accent=abs((int)GetRValue(edge)-GetRValue(bg))+abs((int)GetGValue(edge)-GetGValue(bg))+abs((int)GetBValue(edge)-GetBValue(bg))>225;
    BOOL filled=noOutline();
    for(int j=0;j<h;j++){
        int dist=min(j,h-1-j);
        ButtonLight light=buttonLight(j,h,filled?0:max(1,h/28),down,dark);
        COLORREF face=litColor(bg,light.face),rim=litColor(edge,accent?light.rim/6:light.rim);
        if(filled)rim=face;
        DWORD *line=data+sw*j;
        int cut=p.count?pixelCut(p,dist/p.cell):0;
        int inset=p.count&&dist?1+pixelCut(p,(dist-1)/p.cell):1;
        for(int i=0;i<=cap;i++){
            unsigned a=255,b=dist&&i?255:0;
            if(p.count){
                if(i<cut)a=0;
                if(i<inset)b=0;
            }else if(i<n&&dist<n){
                a=aaCoverage(r-1-i,r-1-dist,r);
                b=a?aaCoverage(r-1-i,r-1-dist,r-1):0;
            }
            line[i]=line[sw-1-i]=aaPixel(a,min(a,b),face,rim,FALSE);
        }
    }
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    BOOL ok=TRUE;
    for(int i=0;i<count;i++){
        int x=positions[i].x,y=positions[i].y;
        ok&=AlphaBlend(dc,x,y,cap,h,src,0,0,cap,h,blend);
        if(w>2*cap)ok&=AlphaBlend(dc,x+cap,y,w-2*cap,h,src,cap,0,1,h,blend);
        ok&=AlphaBlend(dc,x+w-cap,y,cap,h,src,cap+1,0,cap,h,blend);
    }
    SelectObject(src,old);DeleteObject(bmp);DeleteDC(src);return ok;
}
static BOOL relief(HDC dc,int x,int y,int w,int h,int radius,int step,COLORREF bg,COLORREF edge,BOOL down){
    RECT rc={x,y,x+w,y+h};
    POINT at={x,y};
    return !RectVisible(dc,&rc)||reliefRun(dc,&at,1,w,h,radius,step,bg,edge,down);
}
static void surfaceBox(HDC d,int x,int y,int w,int h,int radius,COLORREF bg,COLORREF edge,BOOL raised,BOOL down){
    if(raised&&!ui.contrast){
        int width=u(x+w)-u(x),height=u(y+h)-u(y);
        int arc=radius>0&&radius*2+1>=min(w,h)?min(width,height)/2:u(radius);
        if(relief(d,u(x),u(y),width,height,arc,pixelStep?max(1,u(pixelStep)):0,bg,edge,down))return;
    }
    box(d,x,y,w,h,radius,bg,edge);
}
static void buttonBox(HDC d,int x,int y,int w,int h,int radius,COLORREF bg,COLORREF edge,BOOL selected){
    if(selected&&noOutline())bg=mix(bg,ui.activePage,12);
    if(selected&&ui.edit.raised&&edge==bg)edge=mix(bg,ui.activePage,55);
    surfaceBox(d,x,y,w,h,radius,bg,edge,ui.edit.raised,ui.pressed);
}