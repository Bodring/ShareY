#pragma once
// Local, modal appearance editor. HSV planes and drawing surfaces live only while open.
#include <math.h>
#include <wctype.h>
enum {CD_WIDTH=472,CD_HEIGHT=414,CD_PLANE=216,CD_SWATCH_COUNT=12};
enum {CD_NONE,CD_SV,CD_HUE,CD_BEFORE,CD_HEX,CD_COPY,CD_FIRST,
      CD_DEFAULT=CD_FIRST+CD_SWATCH_COUNT,CD_CANCEL,CD_OK,CD_X};
typedef struct {
    HWND w,edit; int unit,dpi,key,hover,down,focus;
    HFONT body,small,bold,icons; HBRUSH field;
    COLORREF bg,fg,dim,border,fill,active,accent,initial,value;
    double hue,sat,val,planeHue;
    BOOL quiet,valid,accepted,theme,done,copied,pixelFrame;
    HBITMAP plane; int planeSize;
} SxlColor;
static const COLORREF cdColors[CD_SWATCH_COUNT]={
    RGB(255,255,255),RGB(174,180,192),RGB(83,90,102),RGB(19,20,23),
    RGB(238,83,78),RGB(250,148,57),RGB(248,203,77),RGB(68,189,129),
    RGB(41,186,205),RGB(57,139,244),RGB(154,106,238),RGB(236,102,176)
};
static double cdClamp(double v){return v<0?0:v>1?1:v;}
static COLORREF cdHSV(double h,double s,double v){
    double hue=h>=360?0:h/60.0;int sector=(int)hue;
    double f=hue-sector,off=v*(1-s),dec=v*(1-f*s),inc=v*(1-(1-f)*s);
    double r,g,b;
    switch(sector){
        case 0:r=v;g=inc;b=off;break;
        case 1:r=dec;g=v;b=off;break;
        case 2:r=off;g=v;b=inc;break;
        case 3:r=off;g=dec;b=v;break;
        case 4:r=inc;g=off;b=v;break;
        default:r=v;g=off;b=dec;break;
    }
    return RGB((int)(r*255+.5),(int)(g*255+.5),(int)(b*255+.5));
}
static void cdFromRGB(SxlColor* c,COLORREF color){
    double r=GetRValue(color)/255.0,g=GetGValue(color)/255.0,b=GetBValue(color)/255.0;
    double top=max(r,max(g,b)),floor=min(r,min(g,b)),delta=top-floor;
    c->val=top;c->sat=top>0?delta/top:0;
    if(delta>0){
        double hue=top==r?(g-b)/delta:top==g?2+(b-r)/delta:4+(r-g)/delta;
        c->hue=hue<0?360+hue*60:hue*60;
    }
    c->value=color;c->valid=TRUE;
}
static BOOL cdParse(LPCWSTR s,COLORREF *value){
    while(iswspace(*s))s++;
    if(*s==L'#')s++;
    int n=0;unsigned rgb=0;
    while(iswxdigit(*s)){
        if(n++==6)return FALSE;
        unsigned k=(unsigned)(*s>=L'0'&&*s<=L'9'?*s-L'0':towupper(*s)-L'A'+10);
        rgb=rgb*16+k;s++;
    }
    while(iswspace(*s))s++;
    if(*s||(n!=6&&n!=3))return FALSE;
    *value=n==3?RGB((rgb>>8)*17,((rgb>>4)&15)*17,(rgb&15)*17):RGB(rgb>>16,rgb>>8,rgb);
    return TRUE;
}
static void cdFormat(COLORREF c,WCHAR out[8]){
    StringCchPrintfW(out,8,L"#%02X%02X%02X",GetRValue(c),GetGValue(c),GetBValue(c));
}
static int cdUnit(SxlColor *c,int n){return MulDiv(n,c->unit,9600);}
static COLORREF cdInk(COLORREF bg){
    return 299*GetRValue(bg)+587*GetGValue(bg)+114*GetBValue(bg)>145000?RGB(12,12,12):RGB(255,255,255);
}
static int cdLum(COLORREF a){return (299*GetRValue(a)+587*GetGValue(a)+114*GetBValue(a))/1000;}
static RECT cdArea(int id){
    if(id>=CD_FIRST&&id<CD_DEFAULT){
        int x=21+(id-CD_FIRST)*37;return (RECT){x,301,x+25,326};
    }
    switch(id){
        case CD_SV:return (RECT){20,64,236,280};
        case CD_HUE:return (RECT){254,64,272,280};
        case CD_BEFORE:return (RECT){292,89,372,131};
        case CD_HEX:return (RECT){292,169,411,203};
        case CD_COPY:return (RECT){418,169,452,203};
        case CD_DEFAULT:return (RECT){20,362,144,396};
        case CD_CANCEL:return (RECT){244,362,342,396};
        case CD_OK:return (RECT){352,362,452,396};
        case CD_X:return (RECT){418,9,452,43};
        default:return (RECT){0,0,0,0};
    }
}
static RECT cdScaleRect(SxlColor *c,RECT a){
    return (RECT){cdUnit(c,a.left),cdUnit(c,a.top),cdUnit(c,a.right),cdUnit(c,a.bottom)};
}
static void cdPixelShape(SxlColor *c){
    BOOL hadShape=c->pixelFrame;
    c->pixelFrame=pixelPopup(c->w,cdUnit(c,CD_WIDTH),cdUnit(c,CD_HEIGHT),
        cdUnit(c,radiusFor(24)),cdUnit(c,pixelStep));
    if(hadShape&&!c->pixelFrame)SetWindowRgn(c->w,NULL,FALSE);
}
static int cdHit(SxlColor *c,int x,int y){
    POINT p={x,y};
    for(int i=CD_SV;i<=CD_X;i++){
        RECT r=cdScaleRect(c,cdArea(i));
        if(i==CD_HUE)InflateRect(&r,cdUnit(c,6),cdUnit(c,3));
        if(PtInRect(&r,p))return i;
    }
    return CD_NONE;
}
static void cdBox(SxlColor *c,HDC d,RECT a,COLORREF fill,COLORREF outline,int rad){
    RECT p=cdScaleRect(c,a);
    int w=p.right-p.left,h=p.bottom-p.top;
    int arc=rad>0&&rad*2+1>=min(a.right-a.left,a.bottom-a.top)?min(w,h)/2:cdUnit(c,rad);
    if(noOutline())outline=fill;
    if(smoothBoxStep(d,p.left,p.top,w,h,arc,fill,outline,cdUnit(c,pixelStep)))return;
    HGDIOBJ pen=SelectObject(d,GetStockObject(DC_PEN)),brush=SelectObject(d,GetStockObject(DC_BRUSH));
    SetDCBrushColor(d,fill);SetDCPenColor(d,outline);
    int diam=cdUnit(c,rad*2);
    if(diam>0)RoundRect(d,p.left,p.top,p.right,p.bottom,diam,diam);
    else Rectangle(d,p.left,p.top,p.right,p.bottom);
    SelectObject(d,pen);SelectObject(d,brush);
}
static void cdText(SxlColor *c,HDC d,RECT a,LPCWSTR txt,HFONT f,COLORREF fg,UINT align){
    RECT p=cdScaleRect(c,a);
    HGDIOBJ old=SelectObject(d,f);SetBkMode(d,TRANSPARENT);SetTextColor(d,fg);
    DrawTextW(d,txt,-1,&p,DT_NOPREFIX|DT_SINGLELINE|DT_VCENTER|align);
    SelectObject(d,old);
}
static HFONT cdFont(SxlColor *c,int n,int wt,LPCWSTR face){
    return appFontPx(cdUnit(c,n),wt,face);
}
static void cdFree(SxlColor *c){
    DeleteObject(c->body);DeleteObject(c->small);DeleteObject(c->bold);DeleteObject(c->icons);
    DeleteObject(c->field);DeleteObject(c->plane);c->plane=NULL;
}
static void cdFonts(SxlColor *c){
    c->body=cdFont(c,13,FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);c->small=cdFont(c,12,FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);
    c->bold=headingFontPx(&cfg,cdUnit(c,17));c->icons=cdFont(c,13,FW_NORMAL,L"Segoe MDL2 Assets");
    c->field=CreateSolidBrush(c->fill);
}
static void cdInit(SxlColor *c,int key){
    c->key=key;c->unit=ui.unit;c->focus=CD_HEX;c->planeHue=-1;
    c->bg=ui.bg;c->fg=ui.fg;c->accent=ui.accent;
    // Keep the dialog readable even if the user just made the text and background identical.
    if(abs(cdLum(c->fg)-cdLum(c->bg))<80)c->fg=cdInk(c->bg);
    c->dim=mix(c->bg,c->fg,72);c->border=mix(c->bg,c->fg,22);
    c->fill=mix(c->bg,c->fg,6);c->active=mix(c->bg,c->fg,17);
    c->initial=key==ROLE_SURFACE?ui.fill:key==ROLE_TINT?ui.ink:key==INK?ui.fg:key==PAPER?ui.bg:ui.accent;
    cdFromRGB(c,c->initial);cdFonts(c);
}
static COLORREF cdFocusColor(SxlColor *c){
    return abs(cdLum(c->accent)-cdLum(c->bg))>60?c->accent:c->fg;
}
static void cdSquare(SxlColor *c,HDC d){
    RECT a=cdScaleRect(c,cdArea(CD_SV));
    int w=a.right-a.left,h=a.bottom-a.top;
    if(w<2||h<2)return;
    if(!c->plane||w!=c->planeSize||c->hue!=c->planeHue){
        DWORD *pixels=NULL;
        if(c->plane)DeleteObject(c->plane);
        BITMAPINFO bi={0};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biPlanes=1;
        c->plane=CreateDIBSection(d,&bi,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
        if(!c->plane||!pixels)return;
        c->planeSize=w;c->planeHue=c->hue;
        const COLORREF base=cdHSV(c->hue,1,1);
        for(int y=0;y<h;y++){
            double v=(h-1-y)/(double)(h-1);
            double r=v*(255-GetRValue(base))/(w-1),g=v*(255-GetGValue(base))/(w-1),b=v*(255-GetBValue(base))/(w-1);
            double v255=v*255+.5;
            for(int x=0;x<w;x++)
                *pixels++=((DWORD)(v255-x*r)<<16)|((DWORD)(v255-x*g)<<8)|(DWORD)(v255-x*b);
        }
    }
    HDC src=CreateCompatibleDC(d);HGDIOBJ old=SelectObject(src,c->plane);
    BitBlt(d,a.left,a.top,w,h,src,0,0,SRCCOPY);SelectObject(src,old);DeleteDC(src);
    int x=a.left+(int)(c->sat*(w-1)+.5),y=a.top+(int)((1-c->val)*(h-1)+.5);
    smoothRing(d,x,y,cdUnit(c,8),max(1,cdUnit(c,4)),RGB(25,25,25));
    smoothRing(d,x,y,cdUnit(c,7),max(1,cdUnit(c,2)),RGB(255,255,255));
    RECT hue=cdScaleRect(c,cdArea(CD_HUE));HBRUSH dcbrush=(HBRUSH)GetStockObject(DC_BRUSH);
    for(int j=0;j<h;j++){
        RECT band={hue.left,hue.top+j,hue.right,hue.top+j+1};
        SetDCBrushColor(d,cdHSV(360.0*j/(h-1),1,1));FillRect(d,&band,dcbrush);
    }
    int j=64+(int)(c->hue*(CD_PLANE-1)/360+.5);
    cdBox(c,d,(RECT){249,j-4,277,j+5},RGB(255,255,255),RGB(30,30,30),3);
    cdBox(c,d,(RECT){252,j-1,274,j+2},cdHSV(c->hue,1,1),cdHSV(c->hue,1,1),1);
}

static void cdPaint(SxlColor *c,HDC d,BOOL sample){
    RECT bounds={0,0,cdUnit(c,CD_WIDTH),cdUnit(c,CD_HEIGHT)};
    HBRUSH brush=GetStockObject(DC_BRUSH);SetDCBrushColor(d,c->bg);FillRect(d,&bounds,brush);
    if(c->pixelFrame)cdBox(c,d,(RECT){0,0,CD_WIDTH,CD_HEIGHT},c->bg,c->border,radiusFor(24));
    else{SetDCBrushColor(d,c->border);FrameRect(d,&bounds,brush);}
    COLORREF accent=cdFocusColor(c);
    LPCWSTR title=c->key==ROLE_SURFACE?roleWord(RW_SURFACE):c->key==ROLE_TINT?roleWord(RW_TINT):c->key==INK?T(1):c->key==PAPER?T(2):T(3);
    cdText(c,d,(RECT){20,10,405,42},title,c->bold,c->fg,DT_LEFT);
    cdBox(c,d,(RECT){1,50,471,51},c->fill,c->fill,0);
    cdText(c,d,(RECT){292,60,364,81},T(4),c->small,c->dim,0);
    cdText(c,d,(RECT){376,60,452,81},T(5),c->small,c->dim,DT_RIGHT);
    RECT before={292,89,369,131};int rad=min(9,radiusFor(42));
    cdBox(c,d,before,c->initial,c->hover==CD_BEFORE?c->fg:c->border,rad);
    cdBox(c,d,(RECT){375,89,452,131},c->value,c->border,rad);
    if(c->hover==CD_BEFORE)cdText(c,d,before,L"\xE7A7",c->icons,cdInk(c->initial),DT_CENTER);
    cdText(c,d,(RECT){292,143,452,164},L"HEX",c->small,c->dim,0);
    COLORREF error=cdLum(c->bg)<120?RGB(255,146,135):RGB(171,35,29);
    cdBox(c,d,cdArea(CD_HEX),c->fill,!c->valid?error:c->focus==CD_HEX?accent:c->border,radiusFor(34));
    if(sample){
        WCHAR hex[8];cdFormat(c->value,hex);cdText(c,d,(RECT){305,169,409,203},hex,c->body,c->fg,0);
    }
    if(!c->valid)cdText(c,d,(RECT){292,204,452,224},T(6),c->small,error,0);
    cdText(c,d,(RECT){292,224,452,245},L"RGB",c->small,c->dim,0);
    WCHAR rgb[32];StringCchPrintfW(rgb,32,L"%u, %u, %u",GetRValue(c->value),GetGValue(c->value),GetBValue(c->value));
    cdText(c,d,(RECT){292,246,452,274},rgb,c->body,c->fg,0);
    cdSquare(c,d);
    for(int i=0;i<CD_SWATCH_COUNT;i++){
        int id=CD_FIRST+i;RECT a=cdArea(id);COLORREF color=cdColors[i];
        if(c->hover==id){
            RECT ring=a;InflateRect(&ring,3,3);cdBox(c,d,ring,c->bg,c->fg,min(15,radiusFor(31)));
        }
        cdBox(c,d,a,color,mix(color,c->fg,12),min(13,radiusFor(25)));
        if(c->value==color)cdText(c,d,a,L"\xE73E",c->icons,cdInk(color),DT_CENTER);
    }
    cdBox(c,d,(RECT){1,345,471,346},c->fill,c->fill,0);
    const int buttons[]={CD_COPY,CD_DEFAULT,CD_CANCEL,CD_OK,CD_X};
    LPCWSTR names[]={c->copied?L"\xE73E":L"\xE8C8",T(7),T(8),T(9),L"\xE8BB"};
    for(int i=0;i<5;i++){
        int id=buttons[i];BOOL hover=c->hover==id;RECT a=cdArea(id);
        BOOL plain=id==CD_X||id==CD_DEFAULT;
        COLORREF bg=plain?c->bg:c->fill,fg=c->fg;
        if(hover)bg=c->active;
        if(c->down==id)bg=mix(c->bg,c->fg,27);
        if(id==CD_OK){
            bg=c->valid?accent:c->fill;fg=c->valid?cdInk(bg):c->dim;
            if(hover&&c->valid)bg=mix(bg,fg,10);
            if(c->down==id)bg=mix(bg,fg,10);
        }
        if(id==CD_X&&hover){bg=RGB(184,48,48);fg=RGB(255,255,255);}
        COLORREF edge=id==CD_OK||plain?bg:hover?c->dim:c->border;
        RECT p=cdScaleRect(c,a);
        if(!ui.edit.raised||ui.contrast||(plain&&!hover)||!relief(d,p.left,p.top,p.right-p.left,p.bottom-p.top,
            cdUnit(c,radiusFor(34)),cdUnit(c,pixelStep),bg,edge,c->down==id))cdBox(c,d,a,bg,edge,radiusFor(34));
        cdText(c,d,a,names[i],id==CD_X||id==CD_COPY?c->icons:c->body,fg,DT_CENTER);
    }
    if(c->focus!=CD_HEX&&c->focus!=CD_NONE){
        RECT ring=cdScaleRect(c,cdArea(c->focus));InflateRect(&ring,cdUnit(c,3),cdUnit(c,3));
        SetDCBrushColor(d,accent);FrameRect(d,&ring,brush);
    }
}
static HBITMAP cdBuffer(SxlColor *c,HDC d,void **bits){
    BITMAPINFO bi={0};BITMAPINFOHEADER *info=&bi.bmiHeader;info->biSize=sizeof(*info);info->biWidth=cdUnit(c,CD_WIDTH);
    info->biHeight=-cdUnit(c,CD_HEIGHT);info->biBitCount=32;info->biPlanes=1;
    return CreateDIBSection(d,&bi,DIB_RGB_COLORS,bits,NULL,0);
}
static void cdInvalidate(SxlColor *c){
    if(c->w)InvalidateRect(c->w,NULL,FALSE);
}
static void cdUpdateHex(SxlColor *c){
    WCHAR hex[8];cdFormat(c->value,hex);
    c->quiet=TRUE;c->valid=TRUE;c->copied=FALSE;SetWindowTextW(c->edit,hex);c->quiet=FALSE;
    cdInvalidate(c);
}
static void cdDrag(SxlColor *c,int x,int y){
    RECT r=cdScaleRect(c,cdArea(c->down));
    double yPos=cdClamp((y-r.top)/(double)max(1,r.bottom-r.top-1));
    if(c->down==CD_HUE)c->hue=yPos*360;
    else{c->val=1-yPos;c->sat=cdClamp((x-r.left)/(double)max(1,r.right-r.left-1));}
    c->theme=FALSE;c->value=cdHSV(c->hue,c->sat,c->val);cdUpdateHex(c);
}
static void cdFocus(SxlColor *c,int id){
    c->focus=id;
    if(id==CD_HEX){SetFocus(c->edit);SendMessageW(c->edit,EM_SETSEL,0,-1);}
    else SetFocus(c->w);
    cdInvalidate(c);
}
static void cdAction(SxlColor *c,int id){
    if(id==CD_X||id==CD_CANCEL){c->done=TRUE;return;}
    if(id==CD_OK){
        if(!c->valid){cdFocus(c,CD_HEX);return;}
        c->accepted=TRUE;c->done=TRUE;return;
    }
    if(id==CD_COPY){
        if(!c->valid){cdFocus(c,CD_HEX);return;}
        if(!testing&&copyPickedColor(c->w,c->value)){
            c->copied=TRUE;SetTimer(c->w,1,1100,NULL);
        }
    }else if(id==CD_BEFORE||id==CD_DEFAULT||(id>=CD_FIRST&&id<CD_DEFAULT)){
        c->theme=id==CD_DEFAULT;
        if(id==CD_DEFAULT){
            Settings s=ui.edit;
            if(c->key==ROLE_SURFACE){activeRoles(&s)->surface=0;cdFromRGB(c,surfaceForSide(&s,s.side==1).fill);}
            else if(c->key==ROLE_TINT)cdFromRGB(c,ui.fg);
            else{s.v[c->key]=16777216;cdFromRGB(c,colorOf(&s,c->key==PAPER?0:c->key==INK?1:2));}
        }else cdFromRGB(c,id==CD_BEFORE?c->initial:cdColors[id-CD_FIRST]);
        cdUpdateHex(c);
    }
    cdInvalidate(c);
}
static BOOL cdKey(SxlColor *c,UINT vk,BOOL ctrl,BOOL shift){
    if(vk==VK_ESCAPE){cdAction(c,CD_CANCEL);return TRUE;}
    if(vk==VK_TAB){
        int n=c->focus+(shift?-1:1);
        cdFocus(c,n<CD_SV?CD_X:n>CD_X?CD_SV:n);return TRUE;
    }
    if(vk==VK_RETURN){
        int id=c->focus;
        cdAction(c,id==CD_HEX||id==CD_SV||id==CD_HUE||ctrl?CD_OK:id);
        return TRUE;
    }
    if(ctrl&&vk=='A'){cdFocus(c,CD_HEX);return TRUE;}
    if(ctrl&&vk=='C'&&(c->focus!=CD_HEX||LOWORD(SendMessageW(c->edit,EM_GETSEL,0,0))==HIWORD(SendMessageW(c->edit,EM_GETSEL,0,0)))){
        cdAction(c,CD_COPY);return TRUE;
    }
    if(ctrl&&vk=='V'&&c->focus!=CD_HEX){
        cdFocus(c,CD_HEX);if(!testing)SendMessageW(c->edit,WM_PASTE,0,0);return TRUE;
    }
    if(c->focus==CD_HEX)return FALSE;
    if(vk==VK_SPACE){cdAction(c,c->focus);return TRUE;}
    if(vk<VK_LEFT||vk>VK_DOWN)return FALSE;
    int dx=(vk==VK_RIGHT)-(vk==VK_LEFT),dy=(vk==VK_DOWN)-(vk==VK_UP);
    if(c->focus>=CD_FIRST&&c->focus<CD_DEFAULT){
        cdFocus(c,CD_FIRST+(c->focus-CD_FIRST+dx+dy+CD_SWATCH_COUNT)%CD_SWATCH_COUNT);return TRUE;
    }
    if(c->focus==CD_HUE)c->hue=max(0.,min(360.,c->hue+(dx+dy)*(shift?10:1)));
    else if(c->focus==CD_SV){
        c->sat=cdClamp(c->sat+dx*(shift?.1:.01));c->val=cdClamp(c->val-dy*(shift?.1:.01));
    }else return FALSE;
    c->theme=FALSE;c->value=cdHSV(c->hue,c->sat,c->val);cdUpdateHex(c);return TRUE;
}

static void cdLayout(SxlColor *c){
    SendMessageW(c->edit,WM_SETFONT,(WPARAM)c->body,FALSE);
    MoveWindow(c->edit,cdUnit(c,305),cdUnit(c,177),cdUnit(c,93),cdUnit(c,21),TRUE);
}
static LRESULT CALLBACK cdWindow(HWND w,UINT m,WPARAM a,LPARAM b){
    SxlColor* c=(SxlColor*)GetWindowLongPtrW(w,GWLP_USERDATA);
    if(m==WM_NCCREATE){
        c=(SxlColor*)((CREATESTRUCTW*)b)->lpCreateParams;c->w=w;
        SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)c);
    }
    if(!c)return DefWindowProcW(w,m,a,b);
    switch(m){
        case WM_NCHITTEST:{
            POINT p={GET_X_LPARAM(b),GET_Y_LPARAM(b)};ScreenToClient(w,&p);
            if(p.y<cdUnit(c,50)&&cdHit(c,p.x,p.y)!=CD_X)return HTCAPTION;
            return HTCLIENT;
        }
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps;HDC out=BeginPaint(w,&ps),d=CreateCompatibleDC(out);void *bits=NULL;
            HBITMAP buf=cdBuffer(c,d,&bits);
            if(buf){
                HGDIOBJ old=SelectObject(d,buf);cdPaint(c,d,FALSE);
                BitBlt(out,0,0,cdUnit(c,CD_WIDTH),cdUnit(c,CD_HEIGHT),d,0,0,SRCCOPY);
                SelectObject(d,old);DeleteObject(buf);
            }
            DeleteDC(d);EndPaint(w,&ps);return 0;
        }
        case WM_MOUSEMOVE:{
            int x=GET_X_LPARAM(b),y=GET_Y_LPARAM(b);
            if(c->down==CD_SV||c->down==CD_HUE){cdDrag(c,x,y);return 0;}
            int id=cdHit(c,x,y);
            if(c->hover!=id){
                TRACKMOUSEEVENT tr={sizeof(tr),TME_LEAVE,w,0};TrackMouseEvent(&tr);
                c->hover=id;cdInvalidate(c);
            }
            return 0;
        }
        case WM_MOUSELEAVE:c->hover=CD_NONE;cdInvalidate(c);return 0;
        case WM_SETCURSOR:
            if(LOWORD(b)==HTCLIENT){
                POINT p;GetCursorPos(&p);ScreenToClient(w,&p);int id=cdHit(c,p.x,p.y);
                SetCursor(LoadCursorW(NULL,id==CD_SV||id==CD_HUE?IDC_CROSS:id==CD_HEX?IDC_IBEAM:id?IDC_HAND:IDC_ARROW));return TRUE;
            }break;
        case WM_LBUTTONDOWN:{
            int x=GET_X_LPARAM(b),y=GET_Y_LPARAM(b);int id=cdHit(c,x,y);
            if(!id)return 0;
            cdFocus(c,id);if(id==CD_HEX)return 0;
            c->down=id;SetCapture(w);
            if(id==CD_SV||id==CD_HUE)cdDrag(c,x,y);
            return 0;
        }
        case WM_LBUTTONUP:{
            int id=c->down;c->down=0;
            if(GetCapture()==w)ReleaseCapture();
            if(id&&id==cdHit(c,GET_X_LPARAM(b),GET_Y_LPARAM(b)))cdAction(c,id);
            cdInvalidate(c);return 0;
        }
        case WM_CAPTURECHANGED:c->down=0;cdInvalidate(c);return 0;
        case WM_TIMER:if(a==1){KillTimer(w,1);c->copied=FALSE;cdInvalidate(c);}return 0;
        case WM_COMMAND:
            if((HWND)b==c->edit){
                if(HIWORD(a)==EN_SETFOCUS){c->focus=CD_HEX;cdInvalidate(c);}
                if(HIWORD(a)==EN_CHANGE&&!c->quiet){
                    WCHAR hex[64];COLORREF v;GetWindowTextW(c->edit,hex,64);
                    c->theme=FALSE;c->copied=FALSE;
                    if(cdParse(hex,&v))cdFromRGB(c,v);else c->valid=FALSE;
                    cdInvalidate(c);
                }
            }
            return 0;
        case WM_CTLCOLOREDIT:SetTextColor((HDC)a,c->fg);SetBkColor((HDC)a,c->fill);return (LRESULT)c->field;
        case WM_DPICHANGED:{
            RECT *r=(RECT*)b;int dpiNow=HIWORD(a);
            if(!c->edit||dpiNow==c->dpi)break;
            c->unit=MulDiv(c->unit,dpiNow,c->dpi);c->dpi=dpiNow;
            SendMessageW(c->edit,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),FALSE);
            cdFree(c);cdFonts(c);cdLayout(c);
            SetWindowPos(w,NULL,r->left,r->top,cdUnit(c,CD_WIDTH),cdUnit(c,CD_HEIGHT),SWP_NOACTIVATE|SWP_NOZORDER);
            cdPixelShape(c);
            cdInvalidate(c);return 0;
        }
        case WM_CLOSE:c->done=TRUE;return 0;
        case WM_NCDESTROY:c->done=TRUE;c->w=NULL;SetWindowLongPtrW(w,GWLP_USERDATA,0);break;
    }
    return DefWindowProcW(w,m,a,b);
}
static void colorDialog(int key){
    if(testing||!mainWnd)return;
    HWND owner=mainWnd;
    WNDCLASSW wc={0};wc.hInstance=inst;wc.lpszClassName=L"SXL_Profile_Palette_3";
    wc.lpfnWndProc=cdWindow;wc.hCursor=LoadCursorW(NULL,IDC_ARROW);
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){report(owner,T(10));return;}
    SxlColor c={0};cdInit(&c,key);c.dpi=GetDpiForWindow(owner);
    RECT r;GetWindowRect(owner,&r);
    int width=cdUnit(&c,CD_WIDTH),height=cdUnit(&c,CD_HEIGHT);
    MONITORINFO mi={0};mi.cbSize=sizeof(mi);
    GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&mi);
    int x=max(mi.rcWork.left,min((r.left+r.right-width)/2,mi.rcWork.right-width));
    int y=max(mi.rcWork.top,min((r.top+r.bottom-height)/2,mi.rcWork.bottom-height));
    HWND w=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,T(11),WS_POPUP|WS_CLIPCHILDREN,
        x,y,width,height,owner,NULL,inst,&c);
    if(!w){cdFree(&c);report(owner,T(10));return;}
    c.edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,0,0,1,1,w,(HMENU)(INT_PTR)110,inst,NULL);
    if(!c.edit){DestroyWindow(w);cdFree(&c);report(owner,T(12));return;}
    SendMessageW(c.edit,EM_SETLIMITTEXT,63,0);cdLayout(&c);cdUpdateHex(&c);
    int contour=!pixelStep&&radiusFor(34)>3?2:1;DwmSetWindowAttribute(w,33,&contour,sizeof(contour));
    cdPixelShape(&c);
    EnableWindow(owner,FALSE);ShowWindow(w,SW_SHOW);cdFocus(&c,CD_HEX);
    while(!c.done&&IsWindow(owner)){
        MSG msg;
        if(!nextMessage(&msg))break;
        if(msg.message==WM_QUIT){PostQuitMessage((int)msg.wParam);break;}
        if(recKeyEvent(&msg)){cdKey(&c,HIWORD(msg.lParam),FALSE,FALSE);continue;}
        if((msg.hwnd==w||msg.hwnd==c.edit)&&msg.message==WM_KEYDOWN&&
            cdKey(&c,(UINT)msg.wParam,GetKeyState(VK_CONTROL)<0,GetKeyState(VK_SHIFT)<0))continue;
        if(msg.hwnd==trayWnd&&msg.message==WM_HOTKEY){
            UINT cmd=keyCommandFromEvent(msg.wParam,msg.lParam);
            if((cmd<109||cmd>111)&&cmd!=SY_OCR&&cmd!=SY_REPEAT&&msg.wParam!=COUNTDOWN_KEY)continue;
        }
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    if(IsWindow(owner))EnableWindow(owner,TRUE);
    if(c.w)DestroyWindow(c.w);
    cdFree(&c);
    if(mainWnd==owner&&IsWindow(owner)){
        SetActiveWindow(owner);
        if(c.accepted){
            ThemeRoles *r=activeRoles(&ui.edit);
            if(key==ROLE_SURFACE)r->surface=c.theme?0:1+(int)c.value;
            else if(key==ROLE_TINT){
                r->mode=c.theme?TINT_TEXT:TINT_CUSTOM;
                if(!c.theme)r->tint=1+(int)c.value;
            }else ui.edit.v[key]=c.theme?16777216:(int)c.value;
            styleUI();repaint();
        }
        SetFocus(GetDlgItem(owner,roleButton(key)?key:OPT+key));
    }
}
static inline BOOL colorSelfTest(void){
    if(!testing)return FALSE;
    SxlColor c={0};COLORREF rgb;
    if(!cdParse(L"#A6D4FF",&rgb)||rgb!=RGB(166,212,255)||!cdParse(L" a24 ",&rgb)||rgb!=RGB(170,34,68)||
       cdParse(L"#ZZZZZZ",&rgb)||cdParse(L"#2982",&rgb)||cdParse(L"#012345678",&rgb))return FALSE;
    for(int a=0;a<256;a+=17)for(int b=0;b<256;b+=17)for(int d=0;d<256;d+=17){
        COLORREF k=RGB(a,b,d);cdFromRGB(&c,k);
        if(cdHSV(c.hue,c.sat,c.val)!=k)return FALSE;
    }
    c.unit=9600;
    return cdHit(&c,36,84)==CD_SV&&cdHit(&c,254,90)==CD_HUE&&cdHit(&c,358,375)==CD_OK;
}
static inline BOOL previewColorDialog(LPCWSTR bmp){
    if(!testing||!ui.unit||!bmp)return FALSE;
    SxlColor c={0};cdInit(&c,ACCENT);
    HDC d=CreateCompatibleDC(NULL);void *pixels=NULL;HBITMAP image=cdBuffer(&c,d,&pixels);
    BOOL ok=FALSE;
    if(image&&pixels){
        HGDIOBJ old=SelectObject(d,image);cdPaint(&c,d,TRUE);GdiFlush();
        BITMAPFILEHEADER h={0};BITMAPINFOHEADER b={0};
        b.biSize=sizeof(b);b.biWidth=cdUnit(&c,CD_WIDTH);b.biHeight=-cdUnit(&c,CD_HEIGHT);
        b.biPlanes=1;b.biBitCount=32;b.biSizeImage=(DWORD)(-b.biWidth*b.biHeight*4);
        h.bfType=0x4D42;h.bfOffBits=sizeof(h)+sizeof(b);h.bfSize=h.bfOffBits+b.biSizeImage;
        FILE* f=_wfopen(bmp,L"wb");if(f){
            ok=fwrite(&h,sizeof(h),1,f)==1&&fwrite(&b,sizeof(b),1,f)==1&&fwrite(pixels,b.biSizeImage,1,f)==1;
            fclose(f);
        }
        SelectObject(d,old);
    }
    if(image)DeleteObject(image);DeleteDC(d);cdFree(&c);return ok;
}

