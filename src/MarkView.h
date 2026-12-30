#pragma once
// View coordinates are for input and display only. Neither crop geometry nor
// export scale is rewritten when the user zooms or pans the canvas.
static int viewScale(void){return max(1,ed.zoom);}
static POINT viewPoint(POINT p){
    int z=viewScale();
    return (POINT){p.x/z+ed.pan.x,p.y/z+ed.pan.y};
}
static POINT viewPixel(POINT p){
    int z=viewScale();
    return (POINT){(p.x-ed.pan.x)*z,(p.y-ed.pan.y)*z};
}
static int projectPan(int pos,int pixels,int screen,int z,int padding){
    int span=(screen+z-1)/z;
    if(span>=pixels+2*padding/z)return (pixels-span)/2;
    return max(-padding/z,min(pixels-span+padding/z,pos));
}
static void changeView(HWND w,int zoom,POINT anchor,int dx,int dy){
    if(!shot.ctl||ed.action||shot.grip||lb.press||ed.modal||mbp.drag||lb.inspect||(shot.down&&!shot.review))return;
    POINT at=viewPoint(anchor);int z=max(1,min(8,zoom));
    ed.pan.x=max(0,min(shot.ctl->width-(shot.ctl->width+z-1)/z,at.x-anchor.x/z+dx));
    ed.pan.y=max(0,min(shot.ctl->height-(shot.ctl->height+z-1)/z,at.y-anchor.y/z+dy));
    if(inProject()){
        ed.pan.x=projectPan(at.x-anchor.x/z+dx,shot.ctl->width,projectView.right,z,24);
        ed.pan.y=projectPan(at.y-anchor.y/z+dy,shot.ctl->height,projectView.bottom,z,120);
    }
    if(z!=viewScale()){
        WCHAR label[72];StringCchPrintfW(label,72,currentLanguage?L"View  %d%%    ·    Ctrl + 0":L"Просмотр  %d%%    ·    Ctrl + 0",z*100);
        studioNotice(label);
    }
    ed.zoom=z;
    assistMove(w,anchor,FALSE,FALSE);
    barRedraw(w,lb.desktop);
}
static BOOL viewWheel(HWND w,POINT pt,int delta,WPARAM flags){
    if(!inStudio()||barHit(pt)||markBarHit(pt)||mbp.menu||!delta)return FALSE;
    int z=viewScale();
    if(!inProject()&&z==1&&!(flags&MK_CONTROL)){
        if(IsRectEmpty(&assist.loupe)||ed.text||GetKeyState(VK_MENU)<0)return FALSE;
        int ticks=wheelTicks(&assist.wheel,delta);
        if(ticks){
            assist.zoom=loupeStep(assist.zoom,ticks,FALSE);
            assistMove(w,pt,TRUE,!shot.down&&!ed.n&&studioTool()==1);
        }
        return TRUE;
    }
    int step=wheelTicks(&ed.wheel,delta);
    if(step){
        if(flags&MK_CONTROL)changeView(w,z+step,pt,0,0);
        else changeView(w,z,pt,(flags&MK_SHIFT)?-step*64:0,(flags&MK_SHIFT)?0:-step*64);
    }
    return TRUE;
}
static void paintViewLayers(HDC dc,RECT r,const RECT *extents){
    int z=viewScale();
    if(!inProject()&&z==1){paintEarly(dc,r,extents);return;}
    if(inProject()){SetDCBrushColor(dc,shot.paper);FillRect(dc,&r,GetStockObject(DC_BRUSH));}
    POINT a=viewPoint((POINT){r.left,r.top}),b=viewPoint((POINT){r.right+z-1,r.bottom+z-1});
    a.x=max(0,a.x);a.y=max(0,a.y);
    RECT src={a.x,a.y,min(shot.ctl->width,b.x),min(shot.ctl->height,b.y)};
    int width=src.right-src.left,height=src.bottom-src.top;
    if(width<=0||height<=0)return;
    // At 100% the existing presentation buffer is already at source
    // resolution. Retain the caller's viewport and clip on all exits.
    if(z==1){
        int saved=SaveDC(dc);
        if(saved){
            if(OffsetViewportOrgEx(dc,-ed.pan.x,-ed.pan.y,NULL)&&
               IntersectClipRect(dc,src.left,src.top,src.right,src.bottom)!=ERROR){
                paintEarly(dc,src,extents);
                RestoreDC(dc,saved);return;
            }
            RestoreDC(dc,saved);
        }
    }
    HDC tile=CreateCompatibleDC(dc);
    HBITMAP bmp=tile?CreateCompatibleBitmap(dc,width,height):NULL;
    if(bmp){
        HGDIOBJ old=SelectObject(tile,bmp);
        SetViewportOrgEx(tile,-a.x,-a.y,NULL);
        paintEarly(tile,src,extents);
        SetViewportOrgEx(tile,0,0,NULL);
        POINT out=viewPixel(a);
        int mode=SetStretchBltMode(dc,COLORONCOLOR);
        StretchBlt(dc,out.x,out.y,width*z,height*z,tile,0,0,width,height,SRCCOPY);
        SetStretchBltMode(dc,mode);SelectObject(tile,old);DeleteObject(bmp);
    }
    if(tile)DeleteDC(tile);
}
static inline void paintView(HDC dc,RECT r){paintViewLayers(dc,r,NULL);}
