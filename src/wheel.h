#pragma once
// Rasterize at the current physical icon size. Thin transparent edges are
// premultiplied for AlphaBlend; the color wheel needs no external resources.
static void paletteWheel(HDC dc,int x,int y,int pxSize){
    static const COLORREF stops[]={
        RGB(255,56,89),RGB(255,128,26),RGB(255,225,66),RGB(180,239,37),
        RGB(47,213,94),RGB(19,221,178),RGB(22,210,244),RGB(31,144,247),
        RGB(76,83,241),RGB(145,58,228),RGB(219,65,247),RGB(255,59,169)
    };
    int size=max(4,u(pxSize));
    BITMAPINFO bi={0};BITMAPINFOHEADER *head=&bi.bmiHeader;
    head->biSize=sizeof(*head);head->biWidth=size;head->biHeight=-size;head->biPlanes=1;head->biBitCount=32;
    DWORD *pixels=NULL;HBITMAP icon=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
    if(!icon)return;
    double radius=size*.47;
    for(int j=0;j<size;j++)for(int i=0;i<size;i++){
        double dx=(i+.5-size*.5)/radius,dy=(j+.5-size*.5)/radius;
        double r=sqrt(dx*dx+dy*dy);
        double hue=atan2(dy,dx)*(6./3.141592653589793)+12.7;
        int a=(int)hue,b=a+1;
        double white=.88*max(0.,1.-r)*max(.3,1.-.45*(dx+dy));
        COLORREF shade=mix(stops[a%12],stops[b%12],(int)((hue-a)*100+.5));
        shade=mix(shade,RGB(255,255,255),(int)(min(1.,white)*100));
        unsigned alpha=(unsigned)min(255.,max(0.,(radius*(1.-r)+.5)*255+.5));
        unsigned red=(GetRValue(shade)*alpha+127)/255,green=(GetGValue(shade)*alpha+127)/255,blue=(GetBValue(shade)*alpha+127)/255;
        pixels[j*size+i]=(alpha<<24)|(red<<16)|(green<<8)|blue;
    }
    HDC src=CreateCompatibleDC(dc);HGDIOBJ old=SelectObject(src,icon);
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    AlphaBlend(dc,u(x),u(y),size,size,src,0,0,size,size,blend);
    SelectObject(src,old);DeleteDC(src);DeleteObject(icon);
}
