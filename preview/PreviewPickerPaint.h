#pragma once
// The theme editor selects a colour, whereas the standalone picker copies it.
static LPCWSTR pvPickHelp(void){
    static const LPCWSTR select[LANG_COUNT]={
        L"ЛКМ — выбрать  ·  Esc",L"Click to select  ·  Esc to cancel",L"Klick wählt  ·  Esc bricht ab",
        L"Clic para elegir · Esc",L"Clic pour choisir · Échap",L"左键选择  ·  Esc"};
    return pvChooseInk?select[currentLanguage]:T(41);
}
static int pvPickFormat(void){return pvChooseInk?0:cfg.hdr.format;}
static void pvPickRelease(void){
    if(pvPick.buffer){
        if(pvPick.previous)SelectObject(pvPick.buffer,pvPick.previous);
        DeleteDC(pvPick.buffer);
    }
    if(pvPick.page)DeleteObject(pvPick.page);
    if(colorPick.font)DeleteObject(colorPick.font);
    if(pvPick.caption)DeleteObject(pvPick.caption);
    pvPick.buffer=NULL;pvPick.previous=NULL;pvPick.page=NULL;
    colorPick.font=pvPick.caption=NULL;
}
// Use the same fractional tracking for measurement and drawing. Every string
// here is short, unformatted literal text or a locally formatted colour.
static SIZE pvPickLine(HDC dc,HFONT font,LPCWSTR text,const RECT *box,COLORREF ink){
    HFONT before=SelectObject(dc,font?font:GetStockObject(DEFAULT_GUI_FONT));
    int n=lstrlenW(text),dx[64],*advance=NULL;
    SIZE s={0};
    if(pvPick.tracking&&n>0&&n<=(int)ARRAYSIZE(dx)&&GetTextExtentExPointW(dc,text,n,INT_MAX,NULL,dx,&s)){
        for(int i=n-1;i>=0;i--)
            dx[i]=dx[i]-(i?dx[i-1]:0)+MulDiv(i+1,pvPick.tracking,9600)-MulDiv(i,pvPick.tracking,9600);
        s.cx+=MulDiv(n-1,pvPick.tracking,9600);
        advance=dx;
    }else GetTextExtentPoint32W(dc,text,n,&s);
    if(box){
        SetTextColor(dc,ink);SetBkMode(dc,TRANSPARENT);
        ExtTextOutW(dc,box->left,(box->top+box->bottom-s.cy)/2,ETO_CLIPPED,box,text,n,advance);
    }
    SelectObject(dc,before);
    return s;
}
static SIZE pvPickValueSize(HDC dc){
    // Hold the width steady while the sampled colour changes. The widest
    // digit is font-specific, as are the letters in a HEX value.
    int format=pvPickFormat(),width=0;
    WCHAR sample[PICKED_TEXT],digit[2]={L'0',0},widest=L'0';
    StringCchCopyW(sample,ARRAYSIZE(sample),format==2?L"hsl(000, 000%, 000%)":format?L"rgb(000, 000, 000)":L"#000000");
    for(LPCWSTR s=format?L"0123456789":L"0123456789ABCDEF";*s;s++){
        digit[0]=*s;
        int pixels=pvPickLine(dc,colorPick.font,digit,NULL,0).cx;
        if(pixels>width){width=pixels;widest=*s;}
    }
    for(WCHAR *s=sample;*s;s++)if(*s==L'0')*s=widest;
    SIZE value=pvPickLine(dc,colorPick.font,sample,NULL,0);
    SIZE error=pvPickLine(dc,colorPick.font,T(40),NULL,0);
    return (SIZE){max(value.cx,error.cx),max(value.cy,error.cy)};
}
static void pvPickLayout(HDC dc,UINT dpi){
    int face=cfg.v[FACE_OPT],unit=MulDiv(dpi,pvPanelValue(pvUI_density),10000);
    int body=pvFontPixels(&pvStyle,MulDiv(14,dpi,96),pvUI_body);
    int caption=pvFontPixels(&pvStyle,MulDiv(13,dpi,96),pvUI_caption);
    colorPick.font=pvPanelValue(pvUI_bodyWeight)==60000?pvHeavy(face,body):settingFontPx(body,face);
    pvPick.caption=pvPanelValue(pvUI_captionWeight)==60000?pvHeavy(face,caption):settingFontPx(caption,face);
    pvPick.tracking=pvPanelValue(pvUI_tracking)*(int)dpi;
    SIZE primary=pvPickValueSize(dc),help=pvPickLine(dc,pvPick.caption,pvPickHelp(),NULL,0);
    int pad=MulDiv(10,unit,96),side=MulDiv(42,unit,96),gap=MulDiv(12,unit,96);
    int label=pad+side+gap,space=MulDiv(pvPanelValue(pvUI_lineSpace)+100,unit,9600);
    int step=max((primary.cy+help.cy+1)/2+1,(body+caption+1)/2+space);
    int height=max(side,step+max(primary.cy,help.cy))+2*MulDiv(11,unit,96);
    int width=max(MulDiv(251,unit,96),label+max(primary.cx,help.cx)+pad+2);
    pvPick.size=(SIZE){width,height};
    int first=(height-step-primary.cy)/2,second=(height+step-help.cy)/2;
    pvPick.value=(RECT){label,first,width-pad,first+primary.cy};
    pvPick.hint=(RECT){label,second,width-pad,second+help.cy};
    pvPick.swatch=(RECT){pad,(height-side)/2,pad+side,(height-side)/2+side};
    pvPick.radius=pvPanelRadius(dpi);
    pvPick.cut=min(pvPanelMetric(dpi,pvUI_corner),max(0,pvPick.radius-pad/2));
}
static void pvPickBackground(HDC dc){
    SIZE s=pvPick.size;
    cardFill(dc,(RECT){0,0,s.cx,s.cy},pvPick.face);
    aaShape(dc,0,0,s.cx,s.cy,pvPick.radius,pvPick.face,pvPick.edge,1,FALSE);
    pvPickLine(dc,pvPick.caption,pvPickHelp(),&pvPick.hint,pvPick.muted);
}
static void pvPickMeasure(HWND w,UINT dpi,RECT bounds){
    pvPickRelease();
    HDC dc=GetDC(w);
    if(!dc){pvPick.size=(SIZE){pickPx(251),pickPx(64)};return;}
    int maxWidth=bounds.right-bounds.left,maxHeight=max(1,(bounds.bottom-bounds.top)/2-1);
    // Very narrow portrait displays may not have enough physical pixels at
    // large scaling. Fit the whole card and always leave the pointer clear.
    for(;;){
        pvPickLayout(dc,dpi);
        if((pvPick.size.cx<=maxWidth&&pvPick.size.cy<=maxHeight)||dpi<=36)break;
        int next=min(MulDiv(dpi,maxWidth,pvPick.size.cx),MulDiv(dpi,maxHeight,pvPick.size.cy));
        dpi=max(36,min(next,(int)dpi-1));
        pvPickRelease();
    }
    SurfaceStyle s=pvPanelStyle();
    pvPick.face=s.fill;pvPick.ink=s.fg;pvPick.edge=pvPanelEdge(s);
    pvPick.muted=highContrast()?s.fg:mix(s.fill,s.fg,min(95,MulDiv(75,pvPanelValue(pvUI_dim),10000)));
    pvPick.page=CreateCompatibleBitmap(dc,pvPick.size.cx,pvPick.size.cy);
    if(pvPick.page)pvPick.buffer=CreateCompatibleDC(dc);
    if(pvPick.buffer){
        pvPick.previous=SelectObject(pvPick.buffer,pvPick.page);
        if(pvPick.previous)pvPickBackground(pvPick.buffer);
        else{DeleteDC(pvPick.buffer);pvPick.buffer=NULL;}
    }
    ReleaseDC(w,dc);
    pvPanelShape(w,pvPick.size.cx,pvPick.size.cy,pvPick.radius);
}
static void pvPickDraw(HDC target){
    HDC dc=pvPick.buffer?pvPick.buffer:target;
    if(!pvPick.buffer)pvPickBackground(dc);
    RECT swatch=pvPick.swatch;
    int side=swatch.right-swatch.left;
    COLORREF color=colorPick.color==CLR_INVALID?pvPick.face:colorPick.color;
    cardFill(dc,swatch,pvPick.face);
    aaShape(dc,swatch.left,swatch.top,side,side,pvPick.cut,color,pvPick.muted,1,FALSE);
    WCHAR value[PICKED_TEXT];pickedString(color,pvPickFormat(),value);
    cardFill(dc,pvPick.value,pvPick.face);
    pvPickLine(dc,colorPick.font,colorPick.color==CLR_INVALID?T(40):value,&pvPick.value,pvPick.ink);
    if(pvPick.buffer)BitBlt(target,0,0,pvPick.size.cx,pvPick.size.cy,dc,0,0,SRCCOPY);
}
static void paintPicker(HWND w){
    PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);
    if(dc&&pvPick.size.cx>0)pvPickDraw(dc);
    EndPaint(w,&ps);
}
