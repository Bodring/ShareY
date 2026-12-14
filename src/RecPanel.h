#pragma once
// The recording HUD shares the application's palette, typeface and geometry.
// Only the small panel DIB and one font stay around during the recording.
static void recFreePanel(void){
    RecLayout *p=&rec.layout;
    if(p->old)SelectObject(p->dc,p->old);
    if(p->dc)DeleteDC(p->dc);
    if(p->image)DeleteObject(p->image);
    if(p->body)DeleteObject(p->body);
    ZeroMemory(p,sizeof(*p));
}
static int recDip(int n){return MulDiv(n,rec.layout.unit,9600);}

static int recMeasure(HFONT font,LPCWSTR text){
    SIZE extent={0};HDC dc=rec.layout.dc;
    HGDIOBJ old=SelectObject(dc,font);
    GetTextExtentPoint32W(dc,text,lstrlenW(text),&extent);
    SelectObject(dc,old);return extent.cx;
}
static LPCWSTR recKeyHint(int i){return i?L"Esc":L"Enter";}
static LPCWSTR recFormat(void){
    if(rec.gif)return L"GIF";
    const VideoPrefs *p=rec.ownsStage?&rec.options:&cfg.video;
    BOOL mic=videoValue(p,VID_MIC),sound=videoValue(p,VID_SOUND);
    return mic?(sound?L"MP4 · MIC + SYS":L"MP4 · MIC"):(sound?L"MP4 · SYS":L"MP4");
}

static BOOL recSetupPanel(int dpi,int maxWidth){
    RecLayout *p=&rec.layout;
    int scale=cfg.v[cfg.v[TOOLBAR_LINKED]?SCALE:TOOLBAR];
    int unit=dpi*max(75,scale);
    BOOL compact=cfg.v[COMPACT];
    for(int pass=0;pass<4;pass++){
        recFreePanel();
        p->style=surfaceStyle(&cfg);p->unit=unit;
        p->dc=CreateCompatibleDC(NULL);
        p->body=appFontPx(recDip(13),FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);
        if(!p->dc||!p->body)break;
        StringCchPrintfW(p->size,ARRAYSIZE(p->size),L"%s%s%ld × %ld",rec.whole?recWord(2):L"",
            rec.whole?L"   ":L"",rec.area.right-rec.area.left,rec.area.bottom-rec.area.top);
        p->pad=recDip(compact?4:6);p->gap=recDip(6);
        int h=recDip(compact?28:32),x=recDip(compact?29:34);
        p->cy=h+2*p->pad;p->radius=min(p->cy/2,recDip(p->style.radius));
        TEXTMETRICW metrics={0};
        HGDIOBJ old=SelectObject(p->dc,p->body);
        GetTextMetricsW(p->dc,&metrics);
        SelectObject(p->dc,old);
        p->baseline=(p->cy-metrics.tmHeight)/2+metrics.tmAscent;
        for(WCHAR ch=L'0';ch<=L'9';ch++){
            WCHAR one[]={ch,0};int advance=recMeasure(p->body,one);
            p->digit=max(p->digit,advance);
        }
        p->colon=recMeasure(p->body,L":")+max(1,recDip(1));
        p->format=(RECT){x,0,x+recMeasure(p->body,recFormat())+recDip(2),p->cy};
        x=p->format.right+recDip(7);
        p->time=(RECT){x,0,x+6*p->digit+2*p->colon+recDip(2),p->cy};
        x=p->time.right+recDip(compact?18:24);
        p->dimensions=(RECT){x,0,x+recMeasure(p->body,p->size)+recDip(3),p->cy};
        x=p->dimensions.right+recDip(compact?10:16);
        for(int i=0;i<(rec.gif?2:3);i++){
            p->label[i]=(i==2?max(recMeasure(p->body,videoLabel(39)),recMeasure(p->body,videoLabel(40))):recMeasure(p->body,recWord(i)))+recDip(2);
            if(i<2&&(i?rec.keyEsc:rec.keyEnter)&&pass<3)p->hint[i]=recMeasure(p->body,recKeyHint(i))+recDip(2);
            int w=p->label[i]+(p->hint[i]?p->hint[i]+recDip(8):0)+recDip(compact?20:26);
            p->button[i]=(RECT){x,p->pad,x+w,p->pad+h};
            x+=w+p->gap;
        }
        p->cx=p->button[rec.gif?1:2].right+p->pad;
        if(p->cx>maxWidth){
            unit=max(6720,MulDiv(unit,maxWidth-4,p->cx));compact=TRUE;continue;
        }
        BITMAPINFO bmi={0};
        bmi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bmi.bmiHeader.biWidth=p->cx;
        bmi.bmiHeader.biHeight=-p->cy;bmi.bmiHeader.biPlanes=1;bmi.bmiHeader.biBitCount=32;
        p->image=CreateDIBSection(p->dc,&bmi,DIB_RGB_COLORS,(void**)&p->pixels,NULL,0);
        if(!p->image)break;
        p->old=SelectObject(p->dc,p->image);
        if(!p->old)break;
        SetBkMode(p->dc,TRANSPARENT);
        SetTextAlign(p->dc,TA_LEFT|TA_BASELINE|TA_NOUPDATECP);return TRUE;
    }
    recFreePanel();return FALSE;
}
static int recHit(HWND panel,POINT pt){
    if(panel!=rec.panel||rec.state!=REC_LIVE)return 0;
    for(int i=0;i<(rec.gif?2:3);i++)if(PtInRect(&rec.layout.button[i],pt))return i+1;
    return 0;
}
static void recLabel(RECT r,HFONT font,COLORREF ink,LPCWSTR text){
    HDC dc=rec.layout.dc;HGDIOBJ old=SelectObject(dc,font);
    SetTextColor(dc,ink);
    SIZE extent={0};int count=lstrlenW(text);
    GetTextExtentPoint32W(dc,text,count,&extent);
    ExtTextOutW(dc,(r.left+r.right-extent.cx)/2,rec.layout.baseline,ETO_CLIPPED,&r,text,count,NULL);
    SelectObject(dc,old);
}
static void recDrawAction(int i){
    RecLayout *p=&rec.layout;SurfaceStyle s=p->style;
    RECT r=p->button[i];int w=r.right-r.left,h=r.bottom-r.top;
    BOOL hot=rec.hot==i+1,down=hot&&rec.pressed==i+1;
    COLORREF fill=i?s.fill:mix(s.bg,s.accent,15);
    COLORREF edge=i?s.edge:mix(s.bg,s.accent,64);
    if(hot){fill=mix(fill,s.accent,down?24:11);edge=mix(edge,s.accent,60);}
    if(!cfg.raised||highContrast()||!relief(p->dc,r.left,r.top,w,h,min(h/2,p->radius),recDip(pixelStep),fill,edge,down))
        smoothBoxStep(p->dc,r.left,r.top,w,h,min(h/2,p->radius),fill,noOutline()?fill:edge,recDip(pixelStep));
    if(p->hint[i]){
        int x=r.left+(w-p->label[i]-p->hint[i]-recDip(8))/2;
        RECT key={x+p->label[i]+recDip(8),r.top,r.right,r.bottom};
        key.right=key.left+p->hint[i];
        recLabel(key,p->body,mix(fill,s.fg,73),recKeyHint(i));
        r.left=x;r.right=x+p->label[i];
    }
    recLabel(r,p->body,s.fg,i==2?(rec.pausing?L"…":videoLabel(rec.paused?40:39)):recWord(i));
}
static BOOL recPaintSurface(void){
    RecLayout *p=&rec.layout;SurfaceStyle s=p->style;
    if(!p->pixels)return FALSE;
    HDC dc=p->dc;
    SetDCBrushColor(dc,s.bg);aaBar(dc,0,0,p->cx,p->cy);
    if(!smoothBoxStep(dc,0,0,p->cx,p->cy,p->radius,s.bg,noOutline()?s.bg:s.edge,recDip(pixelStep)))return FALSE;
    int n=recDip(8),mid=p->cy/2;
    COLORREF dot=rec.state==REC_SAVING||rec.paused?s.dim:(s.light?RGB(213,41,53):RGB(255,88,95));
    aaShape(dc,p->format.left-recDip(17),mid-n/2,n,n,n/2,dot,dot,1,FALSE);
    recLabel(p->format,p->body,s.fg,recFormat());
    WCHAR t[40];
    if(rec.state==REC_LIVE)p->elapsed=recTime()/1000;
    StringCchPrintfW(t,ARRAYSIZE(t),L"%02llu:%02llu:%02llu",p->elapsed/3600,(p->elapsed/60)%60,p->elapsed%60);
    // Keep each digit in its own cell even with a proportional UI font.
    HGDIOBJ old=SelectObject(dc,p->body);SetTextColor(dc,s.fg);
    int x=p->time.left+recDip(1);
    for(int i=0;t[i];i++){
        SIZE extent={0};int advance=t[i]==L':'?p->colon:p->digit;
        GetTextExtentPoint32W(dc,t+i,1,&extent);
        ExtTextOutW(dc,x+(advance-extent.cx)/2,p->baseline,ETO_CLIPPED,&p->time,t+i,1,NULL);
        x+=advance;
    }
    SelectObject(dc,old);
    SetDCBrushColor(dc,s.edge);
    aaBar(dc,(p->time.right+p->dimensions.left)/2,mid-recDip(8),max(1,recDip(1)),2*recDip(8));
    recLabel(p->dimensions,p->body,s.dim,p->size);
    if(rec.state==REC_SAVING){
        RECT r=p->button[0];r.right=p->button[rec.gif?1:2].right;
        recLabel(r,p->body,s.dim,rec.cancelled?recWord(3):T(52));
    }else{recDrawAction(0);recDrawAction(1);if(!rec.gif)recDrawAction(2);}
    // GDI text clears alpha. Restore the opaque interior and premultiply
    // the four exterior arcs for compositing on any desktop background.
    GdiFlush();
    for(int i=0;i<p->cx*p->cy;i++)p->pixels[i]|=0xff000000u;
    if(pixelStep){
        PixelCorner corner=pixelCorner(p->cx,p->cy,p->radius,max(1,recDip(pixelStep)));
        for(int i=0;i<corner.count;i++){
            int cut=pixelCut(corner,i);
            if(!cut)break;
            for(int y=i*corner.cell;y<(i+1)*corner.cell;y++){
                int top=y*p->cx,bottom=(p->cy-1-y)*p->cx;
                for(int x=0;x<cut;x++){
                    int right=p->cx-x-1;
                    p->pixels[top+x]=p->pixels[top+right]=p->pixels[bottom+x]=p->pixels[bottom+right]=0;
                }
            }
        }
        return TRUE;
    }
    double radius=p->radius==p->cy/2?p->cy*.5:p->radius;
    for(int y=0;y<p->radius;y++)for(int x=0;x<p->radius;x++){
        unsigned a=aaCoverage(radius-x-1,radius-y-1,radius);
        if(a==255)continue;
        DWORD v=aaPixel(a,0,s.bg,s.edge,FALSE);
        int top=y*p->cx,bottom=(p->cy-1-y)*p->cx,right=p->cx-x-1;
        p->pixels[top+x]=p->pixels[top+right]=p->pixels[bottom+x]=p->pixels[bottom+right]=v;
    }
    return TRUE;
}
static inline BOOL recCompositePanel(HDC dc,int x,int y){
    RecLayout *p=&rec.layout;
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    return recPaintSurface()&&AlphaBlend(dc,x,y,p->cx,p->cy,p->dc,0,0,p->cx,p->cy,blend);
}
static BOOL recPresentPanel(void){
    RecLayout *p=&rec.layout;
    SIZE size={p->cx,p->cy};POINT src={0};
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    return recPaintSurface()&&UpdateLayeredWindow(rec.panel,NULL,NULL,&size,p->dc,&src,0,&blend,ULW_ALPHA);
}
static BOOL recPlacePanel(BOOL first){
    HWND panel=rec.panel;
    HMONITOR monitor=MonitorFromRect(&rec.area,MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi={0};mi.cbSize=sizeof(mi);
    if(!GetMonitorInfoW(monitor,&mi))return FALSE;
    RECT r=rec.area,b=mi.rcWork;
    rec.whole=EqualRect(&r,&mi.rcMonitor)||EqualRect(&r,&rec.desktop);
    UINT dx=96,dy=96;GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&dx,&dy);
    ShowWindow(panel,SW_HIDE);
    if(!recSetupPanel(dx,b.right-b.left))return FALSE;
    int width=rec.layout.cx,height=rec.layout.cy,gap=recDip(8);
    int x=min(max(b.left,(r.left+r.right-width)/2),b.right-width),y=r.bottom+gap;
    if(y+height>b.bottom)y=r.top-height-gap;
    if(y<b.top){
        y=max(b.top,min(r.top,b.bottom-height));
        x=r.right+gap;
        if(x+width>b.right)x=r.left-width-gap;
    }
    BOOL outside=x>=b.left&&x+width<=b.right&&y>=b.top&&y+height<=b.bottom;
    if(!outside){x=max(b.left,b.right-width-gap);y=b.top+gap;}
    if(first){
        // Switching from colour-keyed selection to premultiplied alpha
        // requires resetting WS_EX_LAYERED before UpdateLayeredWindow.
        LONG_PTR style=WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE;
        SetWindowLongPtrW(panel,GWL_EXSTYLE,style);
        SetWindowLongPtrW(panel,GWL_EXSTYLE,style|WS_EX_LAYERED);
    }
    RECT actual,overlap;
    if(!SetWindowPos(panel,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_FRAMECHANGED)||
       !GetWindowRect(panel,&actual))return FALSE;
    return !IntersectRect(&overlap,&actual,&r)||SetWindowDisplayAffinity(panel,WDA_EXCLUDEFROMCAPTURE);
}
static BOOL recReveal(void){
    return recPresentPanel()&&SetWindowPos(rec.panel,HWND_TOPMOST,0,0,0,0,
        SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
}
static void refreshRecordStyle(void){
    if(!rec.panel||rec.state!=REC_LIVE||rec.refreshing)return;
    rec.refreshing=TRUE;
    // Keep the last working panel until the replacement is on screen.
    RecLayout prior=rec.layout;
    RECT saved;
    BOOL restore=IsWindowVisible(rec.panel)&&GetWindowRect(rec.panel,&saved);
    ZeroMemory(&rec.layout,sizeof(rec.layout));
    rec.pressed=rec.hot=0;
    if(recPlacePanel(FALSE)&&recReveal()){
        RecLayout current=rec.layout;
        rec.layout=prior;recFreePanel();rec.layout=current;
    }else{
        recFreePanel();rec.layout=prior;
        if(restore&&SetWindowPos(rec.panel,HWND_TOPMOST,saved.left,saved.top,prior.cx,prior.cy,SWP_NOACTIVATE))
            recReveal();
    }
    rec.refreshing=FALSE;
}
