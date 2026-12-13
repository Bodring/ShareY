#pragma once
// Keep the first preview of this appearance session as pixels. Imported packs
// and private fonts can then be released normally while inspecting the old look.
static struct {HBITMAP bitmap;int width,height;BOOL held;} beforeLook;
static void forgetLook(void){
    if(beforeLook.bitmap)DeleteObject(beforeLook.bitmap);
    ZeroMemory(&beforeLook,sizeof(beforeLook));
}
static void rememberLook(void);
static void holdLook(HWND w,BOOL down){
    if(down==beforeLook.held)return;
    beforeLook.held=down;
    RECT r={u(ui.left),u(110),u(ui.right),u(307)};
    InvalidateRect(mainWnd,&r,FALSE);
    InvalidateRect(w,NULL,FALSE);
}
static BOOL compareInput(HWND w,UINT msg,WPARAM a){
    if(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONDBLCLK){
        SetFocus(w);SetCapture(w);holdLook(w,TRUE);return TRUE;
    }
    if((msg==WM_KEYDOWN||msg==WM_KEYUP)&&a==VK_SPACE){
        holdLook(w,msg==WM_KEYDOWN);return TRUE;
    }
    if(msg==WM_CAPTURECHANGED||msg==WM_CANCELMODE||msg==WM_KILLFOCUS||msg==WM_LBUTTONUP||
       (msg==WM_KEYDOWN&&a==VK_ESCAPE)){
        holdLook(w,FALSE);
        if(GetCapture()==w)ReleaseCapture();
        return msg==WM_LBUTTONUP;
    }
    return FALSE;
}
static BOOL previewTarget(int id){
    if(ui.tab==7)return id>=PK_COLORS&&id<=PK_ICONS;
    if(ui.tab==8)return id==PK_HEAD||id==OPT+HEAD_HEIGHT||id==OPT+HEAD_SIZE||
        (id>=OPT+SHOW_LOGO&&id<=OPT+HEAD_CENTER);
    if(ui.tab==LOOK_FONTS)return id==OPT+HEAD_FACE||id==OPT+FACE_OPT;
    if(ui.tab==LOOK_ICONS)return id==PK_LIST||id==PK_LABELS;
    if(ui.tab==LOOK_SHAPE)return id==RSLIDER||id==PSLIDER||id==RAD_VALUE||id==PIX_VALUE;
    return FALSE;
}
