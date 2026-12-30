#pragma once
// A preview is painted in the parent DC. It never receives clicks or changes
// the real caption geometry, window hit tests, navigation state or focus.
static int previewOrigin(HDC dc,int x,int y,int w,int h){
    int saved=SaveDC(dc);
    if(saved){
        OffsetViewportOrgEx(dc,u(x),u(y),NULL);
        IntersectClipRect(dc,0,0,u(w),u(h));
    }
    return saved;
}
static void previewButtons(HDC d,int x,int y,int mode,BOOL showHover){
    int ids[]={MINBTN,MAXBTN,CLOSEBTN};
    if(mode==3||mode==4){ids[0]=CLOSEBTN;ids[1]=MINBTN;ids[2]=MAXBTN;}
    int cell=mode==7?18:mode==3||mode==4?20:26;
    for(int i=0;i<3;i++){
        int saved=previewOrigin(d,x+(78-3*cell)/2+i*cell,y,cell,26);
        if(!saved)continue;
        captionGlyph(d,ids[i],cell,26,showHover&&i==1,mode,14);
        RestoreDC(d,saved);
    }
}
static void drawCaptionChoice(HDC d,int mode,int w,int h,BOOL over){
    BOOL chosen=mode==ui.edit.v[CAPTION_OPT];
    COLORREF face=chosen?mix(ui.bg,ui.accent,12):over?ui.hi:ui.fill;
    buttonBox(d,0,0,w,h,radiusFor(20),face,chosen?ui.accent:over?ui.dim:ui.edge,chosen);
    WCHAR tmp[18];
    textAt(d,12,0,w-100,h,customText(OPT+CAPTION_OPT,mode,tmp),ui.body,chosen?ui.activePage:ui.fg,0);
    previewButtons(d,w-87,(h-26)/2,mode,mode!=3&&mode!=4);
}
static void captionPosition(int id,int *x,int *y,int *width,int *height){
    int k=id-CAPSTYLE,step=ui.right-ui.left+9;
    *x=ui.left+MulDiv(step,k%3,3);*y=232+k/3*52;
    *width=ui.left+MulDiv(step,k%3+1,3)-9-*x;*height=45;
}
static void previewHeader(HDC d,int width,const int *v,BOOL hover){
    HeadLayout a=headerFor(v,width);
    drawRect(d,0,0,width,a.height,ui.header);
    headerText(d,a,width,TRUE);
    int buttons[]={SIDEBAR_FOLD,NAVBACK,NAVFORWARD,MINBTN,MAXBTN,CLOSEBTN};
    if(v[HEAD_SIDE]){buttons[3]=CLOSEBTN;buttons[4]=MINBTN;buttons[5]=MAXBTN;}
    for(int i=0;i<6;i++){
        BOOL nav=i<3;
        int x=nav?(i==0?a.fold:a.nav+(i-1)*(a.navWidth+2)):a.base+(i-3)*a.width;
        int w=nav?a.navWidth:a.width,h=nav?a.navWidth:a.height-1;
        int saved=previewOrigin(d,x,nav?(a.height-h)/2:0,w,h);
        if(!saved)continue;
        if(nav)drawNavButton(d,buttons[i],w,h,FALSE,i!=2);
        else captionGlyph(d,buttons[i],w,h,hover&&v[CAPTION_OPT]!=3&&v[CAPTION_OPT]!=4&&buttons[i]==MAXBTN,v[CAPTION_OPT],v[HEAD_SIZE]);
        RestoreDC(d,saved);
    }
    if(!ui.edit.theme.unified)drawRect(d,0,a.height-1,width,1,ui.line);
}
static void previewToolRow(HDC d,int x,int y,int room){
    int cell=ui.edit.v[COMPACT]?26:31,px=ui.edit.v[COMPACT]?16:20;
    const int tools[]={36,39,40,44,45,46,47,52,53};
    int n=min((int)ARRAYSIZE(tools),max(1,(room-10)/cell));
    box(d,x,y,n*cell+10,cell+10,radiusFor(24),ui.side,ui.edge);
    for(int k=0;k<n;k++){
        int xx=x+5+k*cell;
        if(!k||ui.edit.raised){
            int inset=ui.edit.raised?1:0;
            buttonBox(d,xx+inset,y+5+inset,cell-2*inset,cell-2*inset,radiusFor(cell),k?ui.fill:mix(ui.fill,ui.accent,18),k?ui.edge:ui.accent,!k);
        }
        packBlit(d,tools[k],ip.editor,u(xx+(cell-px)/2),u(y+5+(cell-px)/2),u(px),ip.mode==7&&!k?ui.activeRail:ui.fg,255);
    }
}
static void renderSample(HDC d,BOOL header,BOOL initial){
    int x=ui.left,y=111,span=ui.right-x;
    int height=header?76:195;
    RECT area={u(x),u(y),u(ui.right),u(y+height)};
    if(!RectVisible(d,&area))return;
    int v[NSET];CopyMemory(v,ui.edit.v,sizeof(v));
    int candidate=initial?0:ui.sampleFocus?ui.sampleFocus:ui.hover;
    BOOL hover=header&&captionChoice(candidate)&&candidate-CAPSTYLE!=v[CAPTION_OPT];
    if(hover)selectCaption(v,candidate-CAPSTYLE);
    int hh=v[HEAD_HEIGHT];
    int w=span-44,h=header?hh:159;
    COLORREF field=mix(ui.bg,ui.accent,10);
    box(d,x,y,span,height,radiusFor(24),field,mix(field,ui.fg,8));
    int left=x+22,top=y+(height-h)/2;
    // Use the very same drawing code and logical sizes as the live title bar.
    aaShape(d,u(left-1),u(top-1),u(w+2),u(h+2),ui.edit.roundWindow?u(6):0,ui.edge,ui.edge,1,FALSE);
    int saved=previewOrigin(d,left,top,w,h);
    if(!saved)return;
    // Region coordinates are in device space even with a shifted viewport.
    POINT bounds[]={{0,0},{u(w),u(h)}};
    LPtoDP(d,bounds,2);
    HRGN clip=ui.edit.roundWindow?CreateRoundRectRgn(bounds[0].x,bounds[0].y,bounds[1].x+1,bounds[1].y+1,u(10),u(10)):NULL;
    if(clip){ExtSelectClipRgn(d,clip,RGN_AND);DeleteObject(clip);}
    drawRect(d,0,0,w,h,ui.bg);
    previewHeader(d,w,v,hover);
    // Mark only the part affected by the hovered or keyboard-focused control.
    if(candidate==PK_COLORS)drawRect(d,0,hh-2,w,2,ui.activePage);
    if(header||candidate==PK_MORE){
        HeadLayout bar=headerFor(v,w);
        int a=0,b=0;
        if(candidate==PK_MORE||candidate==OPT+HEAD_HEIGHT)b=w;
        if(candidate==OPT+HEAD_SIDE||candidate==OPT+HEAD_SIZE||captionChoice(candidate)){
            a=bar.base;b=a+3*bar.width;
        }
        if(candidate==PK_HEAD||candidate==OPT+SHOW_LOGO){a=bar.logo;b=bar.logo+30;}
        if(candidate==OPT+HEAD_CENTER||candidate==OPT+SHOW_TITLE||candidate==PK_HEAD){
            if(candidate!=PK_HEAD)a=bar.title;
            b=bar.end;
        }
        if(b>a)drawRect(d,a,hh-2,b-a,2,ui.activeBar);
    }
    if(!header){
        int rail=v[SIDEBAR_SLIM]?52:min(196,w/3),cy=hh+(h-hh)/2;
        drawRect(d,0,hh,rail,h-hh,ui.side);drawRect(d,rail-1,hh,1,h-hh,ui.line);
        int ids[]={12,1,2},legacy[]={9,1,2};
        for(int i=0;i<3;i++){
            int yy=cy+(i-1)*31;
            if(i==1){
                COLORREF fill=mix(ui.side,ui.accent,13);
                box(d,7,yy-14,rail-14,28,radiusFor(28),fill,fill);
                box(d,3,yy-8,3,16,1,ui.accent,ui.accent);
            }
            if(!packDraw(d,railIcon(PAGE+ids[i]),u(18),u(yy-8),u(16),ip.mode==7?(i==1?ui.activeRail:ui.dim):ui.fg))glyph(d,legacy[i],18,yy-8);
            if(!v[SIDEBAR_SLIM])labelAt(d,43,yy-14,rail-55,28,pages[ids[i]],
                i==1&&v[ACCENT_TITLES]?ui.activeRail:ui.fg,0);
        }
        int start=rail+24,room=w-start-18;
        if(ui.tab==LOOK_SHAPE&&!initial){
            int radius=shapeChoice(candidate)?shapeValue(candidate-SHAPE):buttonRadius(&ui.edit);
            BOOL raised=finishChoice(candidate)?candidate==RAISED_BUTTON:ui.edit.raised;
            textAt(d,start,cy-42,room/2,24,appearanceWord(LOOK_SAMPLE),ui.heading,activeTitle(FALSE),0);
            textAt(d,start+room/2,cy-42,room-room/2,24,surfaceWord(raised),ui.small,ui.dim,DT_RIGHT);
            for(int i=0;i<3;i++){
                int gap=8,cell=(room-2*gap)/3;
                COLORREF fill=i==2?mix(ui.fill,ui.accent,15):i?ui.hi:ui.fill;
                COLORREF edge=i==2?ui.activePage:i?mix(ui.edge,ui.fg,18):ui.edge;
                int bx=start+i*(cell+gap);
                surfaceBox(d,bx,cy-7,cell,36,min(18,radius),fill,edge,raised,FALSE);
                textAt(d,bx+3,cy-7,cell-6,36,appearanceWord(LOOK_NORMAL+i),ui.small,i==2?ui.activePage:ui.fg,DT_CENTER);
            }
            RestoreDC(d,saved);return;
        }
        textAt(d,start,cy-45,room,23,pages[1],ui.heading,activeTitle(FALSE),0);
        textAt(d,start,cy-20,room,21,ST(3+!v[QUICK]),ui.body,ui.dim,0);
        previewToolRow(d,start,cy+6,room);
        if(candidate==PK_ICONS||candidate==PK_LIST||candidate==PK_LABELS)
            drawRect(d,rail-2,hh,2,h-hh,ui.activeRail);
        if(candidate==OPT+HEAD_FACE||candidate==PK_FONTS||candidate==OPT+FACE_OPT)
            drawRect(d,start,cy-(candidate==OPT+FACE_OPT?0:23),min(156,room),1,ui.activePage);
        if(candidate==PK_SHAPE||candidate==RSLIDER||candidate==PSLIDER||candidate==RAD_VALUE||candidate==PIX_VALUE)
            drawRect(d,start,cy+48,min(room,ui.edit.v[COMPACT]?244:289),2,ui.activePage);
    }
    RestoreDC(d,saved);
}
static void rememberLook(void){
    // Store both sample layouts in one bounded bitmap, never the user's desktop.
    int w=u(ui.right)-u(ui.left),h=u(306)-u(111),small=u(187)-u(111);
    if(w<1||h<1||w>4096||h>1024)return;
    HDC dc=CreateCompatibleDC(NULL);
    if(!dc)return;
    BITMAPINFO info={0};
    info.bmiHeader=(BITMAPINFOHEADER){.biSize=sizeof(BITMAPINFOHEADER),.biWidth=w,.biHeight=-h-small,.biPlanes=1,.biBitCount=32};
    void *pixels=NULL;
    HBITMAP image=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,NULL,0);
    if(image){
        HGDIOBJ old=SelectObject(dc,image);
        drawRect(dc,0,0,ui.right-ui.left+2,273,ui.bg);
        SetViewportOrgEx(dc,-u(ui.left),-u(111),NULL);
        renderSample(dc,FALSE,TRUE);
        SetViewportOrgEx(dc,-u(ui.left),h-u(111),NULL);
        renderSample(dc,TRUE,TRUE);
        SelectObject(dc,old);
        beforeLook.bitmap=image;beforeLook.width=w;beforeLook.height=h;
    }
    DeleteDC(dc);
    EnableWindow(GetDlgItem(mainWnd,LOOK_BEFORE),image!=NULL);
}
static void windowSample(HDC d){
    BOOL header=ui.tab==8;
    if(beforeLook.held&&beforeLook.bitmap){
        HDC src=CreateCompatibleDC(d);
        if(src){
            HGDIOBJ old=SelectObject(src,beforeLook.bitmap);
            BITMAP desc={0};GetObjectW(beforeLook.bitmap,sizeof(desc),&desc);
            int top=header?beforeLook.height:0;
            int saved=SaveDC(d);
            SetStretchBltMode(d,HALFTONE);SetBrushOrgEx(d,0,0,NULL);
            StretchBlt(d,u(ui.left),u(111),u(ui.right)-u(ui.left),u(header?187:306)-u(111),
                src,0,top,beforeLook.width,header?desc.bmHeight-top:beforeLook.height,SRCCOPY);
            RestoreDC(d,saved);
            SelectObject(src,old);DeleteDC(src);
            return;
        }
    }
    renderSample(d,header,FALSE);
}
static void lookIcon(HDC dc,int role,int x,int y,int size){
    if(!packBlit(dc,role,-1,u(x),u(y),u(size),ui.fg,255)&&roles[role].legacy>=0)
        sizedGlyph(dc,roles[role].legacy,x,y,size);
}
static void appearanceLink(HDC dc,int id,int w,int h,BOOL over,double heat){
    WCHAR summary[160]={0},buf[64];int *v=ui.edit.v,cy=h/2;
    COLORREF card=slideMix(ui.fill,ui.accent,.09*heat);
    COLORREF field=mix(ui.bg,ui.accent,9);
    box(dc,0,0,w,h,radiusFor(22),card,slideMix(ui.edge,ui.activePage,.65*heat));
    int saved=previewOrigin(dc,14,cy-29,80,58);
    if(saved){
        box(dc,0,0,80,58,radiusFor(18),field,field);
        if(id==PK_COLORS){
            COLORREF values[]={ui.bg,ui.fg,ui.accent};
            for(int i=0;i<3;i++){
                glyphBox(dc,7+19*i,15,28,28,14,field,field);
                glyphBox(dc,9+19*i,17,24,24,12,values[i],noOutline()?values[i]:mix(values[i],ui.dim,34));
            }
        }else if(id==PK_MORE){
            previewButtons(dc,1,16,v[CAPTION_OPT],FALSE);
        }else if(id==PK_FONTS){
            textAt(dc,0,0,80,58,L"Aa",ui.title,ui.activePage,DT_CENTER);
        }else if(id==PK_SHAPE){
            box(dc,14,14,52,30,radiusFor(30),mix(ui.bg,ui.accent,18),ui.activePage);
            textAt(dc,14,14,52,30,L"\xE73E",ui.symbol,ui.activePage,DT_CENTER);
        }else{
            lookIcon(dc,1,8,20,18);lookIcon(dc,11,31,20,18);lookIcon(dc,44,54,20,18);
        }
        RestoreDC(dc,saved);
    }
    int textWidth=w-148;
    if(id==PK_COLORS)
        StringCchPrintfW(summary,160,L"%s  ·  %s",paletteTitle(),T(128+v[MODE]));
    else if(id==PK_MORE)
        StringCchPrintfW(summary,160,L"%s  ·  %d %s",customText(OPT+CAPTION_OPT,v[CAPTION_OPT],buf),v[HEAD_HEIGHT],currentLanguage?L"px":L"пкс");
    else if(id==PK_FONTS)
        StringCchPrintfW(summary,160,L"%s  ·  %s",nativeNames[v[LANG_OPT]],fontLabel(v[FACE_OPT],buf));
    else if(id==PK_SHAPE)
        StringCchPrintfW(summary,160,L"%d%%  ·  %s %d%%",v[SCALE],currentLanguage?L"◜":L"Углы",radiusPercent(buttonRadius(&ui.edit)));
    else{
        StringCchPrintfW(summary,160,L"%s  ·  %s",packTitle(PK_LIST),appearanceWord(v[SIDEBAR_SLIM]?LOOK_NO_TEXT:LOOK_WITH_TEXT));
        const int keys[]={0,2,3,4,5,7};
        int n=min((int)ARRAYSIZE(keys),max(0,(w-402)/28));
        for(int i=0;i<n;i++)lookIcon(dc,keys[i],w-42-(n-i)*28,cy-9,18);
        textWidth-=28*n;
    }
    textAt(dc,110,cy-24,textWidth,24,packTitle(id),ui.heading,ui.fg,0);
    textAt(dc,110,cy+2,textWidth,21,summary,ui.body,ui.dim,0);
    COLORREF ink=over?ui.activePage:ui.dim;
    if(!packDraw(dc,L"common/submenu",u(w-29),u(cy-7),u(14),ink))
        textAt(dc,w-32,cy-12,20,24,L"\xE76C",ui.symbol,ink,DT_CENTER);
}
static void drawThemeTransfer(HDC dc,int id,int w,int h,BOOL over){
    LPCWSTR name=T(id==LOAD_LOOK?265:264);
    HFONT old=SelectObject(dc,ui.body);SIZE size={0};
    GetTextExtentPoint32W(dc,name,lstrlenW(name),&size);SelectObject(dc,old);
    int x=max(6,(w-logical(size.cx)-24)/2);
    buttonBox(dc,0,0,w,h,radiusFor(h),over?ui.hi:ui.bg,over?ui.dim:ui.edge,FALSE);
    textAt(dc,x,0,16,h,id==LOAD_LOOK?L"\xE896":L"\xE898",ui.symbol,ui.activePage,DT_CENTER);
    textAt(dc,x+24,0,w-x-30,h,name,ui.body,ui.fg,0);
}
static void drawShapeChoice(HDC dc,int choice,int w,int h,BOOL over){
    int radius=shapeValue(choice);
    BOOL selected=shapeIndex(&ui.edit)==choice;
    COLORREF face=selected?mix(ui.bg,ui.accent,11):over?mix(ui.fill,ui.accent,8):ui.fill;
    COLORREF edge=selected?mix(ui.bg,ui.activePage,60):over?ui.activePage:mix(ui.edge,ui.fg,15);
    buttonBox(dc,0,0,w,h,radius,face,edge,selected);
    if(selected)textAt(dc,12,0,20,h,L"\xE73E",ui.symbol,ui.activePage,DT_CENTER);
    textAt(dc,selected?28:5,0,w-(selected?56:10),h,shapeLabel(choice),ui.body,selected?ui.activePage:ui.fg,DT_CENTER);
}
static void drawThemeTile(HDC d,int index,int w,int h,BOOL hover){
    BOOL light=ui.edit.side==1;
    int id=themeAt(index,light);
    BOOL chosen=id==ui.edit.v[THEME]&&!customPalette();
    const COLORREF *p=themes[id].c[light];
    int rad=radiusFor(20);
    COLORREF surface=chosen?mix(ui.fill,ui.accent,11):hover?ui.hi:ui.fill;
    buttonBox(d,0,0,w,h,rad,surface,chosen?ui.activePage:hover?ui.dim:ui.edge,chosen);
    colorSpecimen(d,8,(h-36)/2,48,36,p);
    textAt(d,66,0,w-(chosen?95:74),h,visibleThemeName(id,light),ui.body,ui.fg,0);
    if(chosen)textAt(d,w-28,0,20,h,L"\xE73E",ui.symbol,ui.activePage,DT_CENTER);
}
static int gallerySample(HDC d){
    int id=ui.sampleFocus?ui.sampleFocus:ui.hover;
    int theme=themeTile(id)?themeAt(id-THEME_TILE,ui.edit.side==1):ui.edit.v[THEME];
    BOOL personal=ui.tab==9&&colorSlot(id)&&myColors()[id-COLOR_USE].name[0];
    BOOL inspecting=ui.tab==LOOK_THEMES&&themeTile(id)&&(theme!=ui.edit.v[THEME]||customPalette());
    if(!personal&&!inspecting){windowSample(d);return -1;}
    // This is a synchronous paint only. Keep the active profile, brushes,
    // caption hit targets, and the foreground application's colours intact.
    Settings sample=ui.edit;
    if(personal)useColors(&sample,&myColors()[id-COLOR_USE]);
    else {
        sample.v[THEME]=theme;
        *activeRoles(&sample)=(ThemeRoles){0};
        sample.v[PAPER]=sample.v[INK]=sample.v[ACCENT]=16777216;
    }
    SurfaceStyle surface=surfaceForSide(&sample,sample.side==1);
    sampleRadius=surface.radius;
    paintColors(surface);
    windowSample(d);
    paintColors(currentSurface);
    sampleRadius=-1;
    return theme;
}
static void appearancePaint(HDC d){
    int x=ui.left,r=ui.right,w=r-x;
    if(ui.tab==LOOK_THEMES){
        int theme=gallerySample(d);
        BOOL comparing=theme>=0;
        textAt(d,x,315,w-410,23,comparing?visibleThemeName(theme,ui.edit.side==1):paletteTitle(),ui.heading,comparing?ui.activePage:ui.fg,0);
        textAt(d,x,338,w-410,22,appearanceWord(comparing?LOOK_USE:LOOK_COMPARE),ui.small,ui.dim,0);
        return;
    }
    if(ui.tab==9)gallerySample(d);else windowSample(d);
    switch(ui.tab){
        case 7:
            divider(d,636);
            if(!measureHeader().showName)textAt(d,x,652,w-410,34,ui.windowTitle,ui.small,ui.dim,0);
            break;
        case 8:
            textAt(d,x,197,w/3,24,T(235),ui.heading,ui.fg,0);
            textAt(d,x+w/3,197,w-w/3,24,appearanceWord(LOOK_HOVER),ui.small,ui.dim,DT_RIGHT);
            for(int i=0;i<3;i++)row(d,385+i*40,40,T(236+i),NULL,162);
            row(d,505,40,roleWord(RW_HEADER),NULL,84);
            textAt(d,x,545,w-250,40,appearanceWord(LOOK_CONTENT),ui.heading,ui.fg,0);
            for(int i=0;i<3;i++)if(i!=2||measureHeader().showName)row(d,585+i*40,40,T(239+i),NULL,84);
            break;
        case 9:
            row(d,312,48,T(187),NULL,416);
            row(d,360,48,activeThemeLabel(&ui.edit),NULL,423);
            userColorRow(d,x,r);
            row(d,548,33,accentLabel(),NULL,402);
            row(d,581,33,ST(29),NULL,78);
            break;
        case LOOK_FONTS:
            row(d,326,58,T(210),NULL,253);
            row(d,384,58,ST(23),NULL,253);
            row(d,442,58,ST(24),NULL,253);
            textAt(d,x,526,w,24,ST(21),ui.heading,ui.fg,0);
            box(d,x,562,w,139,radiusFor(24),ui.flat,ui.edge);
            for(int j=0;j<2;j++){
                int yy=566+43*j;
                textAt(d,x+18,yy,178,44,ST(24-j),ui.small,ui.dim,0);
                textAt(d,x+202,yy,w-222,44,appearanceWord(LOOK_DIGITS),j?ui.body:ui.heading,ui.fg,0);
            }
            textAt(d,x+18,654,178,38,appearanceWord(LOOK_VALUES),ui.small,ui.dim,0);
            textAt(d,x+202,654,w-222,38,L"1920 × 1080   00:01:24   Ctrl+F",ui.number,ui.fg,0);
            break;
        case LOOK_SHAPE:
            row(d,325,58,T(132),NULL,244);
            editBorder(d,r-132,338,78);textAt(d,r-50,340,16,26,L"%",ui.body,ui.fg,0);
            textAt(d,x,389,w-240,27,T(196),ui.heading,ui.fg,0);
            row(d,475,52,T(197),NULL,400);
            row(d,527,52,ST(30),NULL,400);
            for(int i=0;i<2;i++){
                int y=485+i*52;
                BOOL focused=GetFocus()==GetDlgItem(mainWnd,i?PIX_VALUE:RAD_VALUE);
                box(d,r-78,y,78,33,radiusFor(33),noOutline()&&focused?mix(ui.fill,ui.activePage,14):ui.fill,focused?ui.activePage:ui.edge);
                textAt(d,r-31,y,28,33,i?(currentLanguage==0?L"пкс":currentLanguage==5?L"像素":L"px"):L"%",ui.body,ui.dim,0);
            }
            row(d,579,60,surfaceWord(3),NULL,358);
            row(d,639,40,surfaceWord(5),NULL,80);
            textAt(d,x,680,w-80,30,surfaceWord(2),ui.label,ui.fg,0);
            break;
        case LOOK_ICONS:paintIcons(d);break;
    }
}
