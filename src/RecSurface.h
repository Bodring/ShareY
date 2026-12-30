#pragma once
#include "../shared/ScreenFrame.h"
// The recording overlays are supplied to the compositor as complete surfaces.
// No screen pixels are read. A WM_PAINT for an unrelated window cannot clear
// part of a shade strip or expose an unfinished selection frame.
typedef struct {
    HDC dc;
    HBITMAP bitmap;
    HGDIOBJ old;
    DWORD *pixels;
    SIZE size;
} RecSurface;

static void recDropSurface(RecSurface *s){
    if(s->old&&s->old!=HGDI_ERROR)SelectObject(s->dc,s->old);
    if(s->dc)DeleteDC(s->dc);
    if(s->bitmap)DeleteObject(s->bitmap);
    ZeroMemory(s,sizeof(*s));
}
static BOOL recMakeSurface(RecSurface *s,int width,int height){
    if(s->dc||!syScreenFrameBytes(width,height))return FALSE;
    BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),
        .biWidth=width,.biHeight=-height,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    s->size=(SIZE){width,height};
    s->dc=CreateCompatibleDC(NULL);
    if(s->dc)s->bitmap=CreateDIBSection(s->dc,&info,DIB_RGB_COLORS,(void**)&s->pixels,NULL,0);
    if(s->bitmap&&s->pixels)s->old=SelectObject(s->dc,s->bitmap);
    if(s->old&&s->old!=HGDI_ERROR)return TRUE;
    recDropSurface(s);return FALSE;
}
static BOOL recCommitSurface(HWND w,const RecSurface *s,BYTE alpha,BOOL perPixel,const RECT *dirty){
    POINT source={0};
    SIZE size=s->size;
    BLENDFUNCTION blend={AC_SRC_OVER,0,alpha,perPixel?AC_SRC_ALPHA:0};
    // Always retain a complete backing image even when only a sub-rectangle
    // changed. A first presentation, resize or failed partial update uses it all.
    if(dirty&&!IsRectEmpty(dirty)){
        UPDATELAYEREDWINDOWINFO info={.cbSize=sizeof(info),.psize=&size,
            .hdcSrc=s->dc,.pptSrc=&source,.pblend=&blend,.dwFlags=ULW_ALPHA|ULW_EX_NORESIZE,.prcDirty=dirty};
        if(UpdateLayeredWindowIndirect(w,&info))return TRUE;
    }
    return UpdateLayeredWindow(w,NULL,NULL,&size,s->dc,&source,0,&blend,ULW_ALPHA);
}
