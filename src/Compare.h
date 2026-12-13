#pragma once
#define HDR_COMPARE 640
#define FMT_COMPARE 429
// Both settings pages use the same non-persistent comparison control.
// Mouse, keyboard and paint do not touch the configuration or the encoder.
static int splitAt[2]={48,48},splitStart;
static void moveSplit(HWND w,int value){
    int *pos=splitAt+(GetDlgCtrlID(w)==FMT_COMPARE);
    value=max(0,min(100,value));
    if(*pos!=value){*pos=value;InvalidateRect(w,NULL,FALSE);}
}
static LRESULT CALLBACK compareProc(HWND w,UINT m,WPARAM key,LPARAM data,UINT_PTR id,DWORD_PTR ref){
    (void)ref;
    switch(m){
    case WM_GETDLGCODE:return DLGC_WANTARROWS;
    case WM_SETCURSOR:SetCursor(LoadCursorW(NULL,IDC_SIZEWE));return TRUE;
    case WM_LBUTTONDBLCLK:moveSplit(w,50);return 0;
    case WM_LBUTTONDOWN:splitStart=splitAt[GetDlgCtrlID(w)==FMT_COMPARE];SetFocus(w);SetCapture(w);
        // fall through
    case WM_MOUSEMOVE:case WM_LBUTTONUP:
        if(GetCapture()==w){
            RECT bounds;GetClientRect(w,&bounds);
            moveSplit(w,MulDiv(GET_X_LPARAM(data),100,max(1,bounds.right)));
            if(m==WM_LBUTTONUP)ReleaseCapture();
        }
        return 0;
    case WM_CANCELMODE:
        if(GetCapture()==w){moveSplit(w,splitStart);ReleaseCapture();}
        return 0;
    case WM_KEYDOWN:{
        int v=splitAt[GetDlgCtrlID(w)==FMT_COMPARE];
        switch(key){
        case VK_HOME:v=0;break;case VK_END:v=100;break;
        case VK_LEFT:case VK_DOWN:v-=2;break;case VK_RIGHT:case VK_UP:v+=2;break;
        case VK_SPACE:v=50;break;
        default:return DefSubclassProc(w,m,key,data);
        }
        moveSplit(w,v);return 0;
    }
    case WM_NCDESTROY:RemoveWindowSubclass(w,compareProc,id);break;
    }
    return DefSubclassProc(w,m,key,data);
}
static void compareControl(int tab,int id,LPCWSTR label){
    HWND w=item(tab,id,label,0,0,336,144,-1);
    if(w)SetWindowSubclass(w,compareProc,3,0);
}
static void compareDraw(HDC d,int id,int w,int h,const DWORD *before,const DWORD *after,int sw,int sh){
    if(!before||!after||sw<=0||sh<=0){textAt(d,0,0,w,h,ST(22),ui.body,ui.dim,DT_CENTER);return;}
    const int split=MulDiv(splitAt[id==FMT_COMPARE],w,100);
    int W=u(w),H=u(h),X=u(split);
    BITMAPINFO bi={0};bi.bmiHeader=(BITMAPINFOHEADER){.biSize=sizeof(BITMAPINFOHEADER),
        .biWidth=sw,.biHeight=-sh,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB};
    int dw=max(W,MulDiv(sw,H,sh)),dh=max(H,MulDiv(sh,W,sw));
    int prior=SaveDC(d);int radius=u(min(12,radiusFor(32)));
    if(radius>0){
        POINT origin={0};LPtoDP(d,&origin,1);
        HRGN clip=CreateRoundRectRgn(origin.x,origin.y,origin.x+W+1,origin.y+H+1,2*radius,2*radius);
        if(clip){ExtSelectClipRgn(d,clip,RGN_AND);DeleteObject(clip);}
    }
    SetStretchBltMode(d,HALFTONE);SetBrushOrgEx(d,0,0,NULL);
    for(int k=0;k<2;k++){
        int a=k?X:0,b=k?W:X;
        if(a>=b)continue;
        int state=SaveDC(d);IntersectClipRect(d,a,0,b,H);
        StretchDIBits(d,(W-dw)/2,(H-dh)/2,dw,dh,0,0,sw,sh,k?after:before,&bi,DIB_RGB_COLORS,SRCCOPY);
        RestoreDC(d,state);
    }
    COLORREF white=RGB(252,252,254),black=RGB(28,32,39);
    for(int k=0;k<2;k++){
        HFONT old=SelectObject(d,ui.small);SIZE size;
        LPCWSTR label=ST(17+k);GetTextExtentPoint32W(d,label,lstrlenW(label),&size);SelectObject(d,old);
        int width=max(38,logical(size.cx)+18),x=k?w-10-width:10;
        if((k?w-split:split)<width+18)continue;
        box(d,x,9,width,21,6,black,black);
        textAt(d,x,9,width,21,label,ui.small,white,DT_CENTER);
    }
    if(split>0&&split<w)drawRect(d,split-1,0,2,h,white);
    int cx=max(15,min(w-15,split)),cy=h/2;
    box(d,cx-13,cy-13,26,26,13,white,RGB(215,219,226));
    textAt(d,cx-11,cy-10,12,20,L"\xE76B",ui.symbol,black,DT_CENTER);
    textAt(d,cx-1,cy-10,12,20,L"\xE76C",ui.symbol,black,DT_CENTER);
    RestoreDC(d,prior);
}
