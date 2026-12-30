// The window caption uses independent metrics. All positions are logical.
#define PROFILE_USE 410
#define PROFILE_STORE 414
#define SAVE_LOOK 417
#define LOAD_LOOK 418
#define MEMORY_INFO 419
static int profileMessage=-1,profileSlot=0;
#define OUT_PRESET 395
#define RESET_TITLE 397
static BOOL isExtraOption(int id){
    return id==OPT+FRAME_BUTTONS||id==OPT+FRAME_RATIO||id==OPT+HEAD_SIZE||id==OPT+HEAD_HEIGHT||id==OPT+EXPORT_FILTER||id==OUT_PRESET;
}
static BOOL isExtraToggle(int id){
    return id==OPT+ACCENT_TITLES||id==OPT+HISTORY_ON||id==OPT+SCALE_ALL||(id>=OPT+SHOW_LOGO&&id<=OPT+HEAD_CENTER);
}
static LPCWSTR customText(int id,int value,LPWSTR buf){
    LPCWSTR captions[]={L"Windows 11",L"Fluent",T(215),L"macOS",L"macOS Mono",L"Minimal",L"GNOME",L"Compact",L"KDE Plasma"};
    LPCWSTR filters[]={T(226),L"Lanczos 3",T(227),T(228)};
    if(id==OPT+FRAME_BUTTONS)return P(42+value);
    if(id==OPT+FRAME_RATIO){
        LPCWSTR ratios[]={T(274),L"1:1",L"4:3",L"16:9",L"9:16"};return ratios[value];
    }
    if(id==OPT+CAPTION_OPT)return captions[value];
    if(id==OPT+EXPORT_FILTER)return filters[value];
    if(id==OUT_PRESET){
        if(value%100==0)StringCchPrintfW(buf,18,L"%d×",value/100);
        else StringCchPrintfW(buf,18,L"%d%%",value);
    }else StringCchPrintfW(buf,18,T(198),value);
    return buf;
}
static void extraControls(void){
    item(1,OPT+FRAME_RATIO,T(275),802,290,174,32,-1);
    for(int i=0;i<3;i++){
        item(3,PROFILE_USE+i,T(256),782,505+62*i,94,32,-1);
        item(3,PROFILE_STORE+i,T(257),882,505+62*i,94,32,-1);
    }
    toggle(5,HISTORY_ON,T(250),610);
    item(1,MEMORY_INFO,T(266),782,491,194,31,-1);
    item(6,OUT_PRESET,T(222),758,497,92,33,-1);
    numberBox(6,EXPORT_SCALE,880,503,66);
    item(6,OPT+EXPORT_FILTER,T(224),738,563,238,33,-1);
    toggle(6,SCALE_ALL,T(229),630);
    for(int i=0;i<9;i++){
        WCHAR name[20];item(8,CAPSTYLE+i,customText(OPT+CAPTION_OPT,i,name),0,0,200,46,-1);
    }
    item(8,OPT+HEAD_HEIGHT,T(236),836,389,140,32,-1);
    item(8,OPT+HEAD_SIZE,T(237),836,429,140,32,-1);
    toggle(8,HEAD_SIDE,T(238),470);
    toggle(8,SHOW_LOGO,T(239),590);
    toggle(8,SHOW_TITLE,T(240),630);
    toggle(8,HEAD_CENTER,T(241),670);
    item(8,RESET_TITLE,T(242),786,66,190,30,-1);
}
typedef struct {int height,width,base,fold,nav,navWidth,logo,title,end;BOOL showName;} HeadLayout;
static HeadLayout headerFor(const int *v,int width){
    int mode=v[CAPTION_OPT],sz=v[HEAD_SIZE];
    BOOL mac=mode==3||mode==4;
    HeadLayout a={0};
    a.height=v[HEAD_HEIGHT];
    a.width=mac?sz+9:mode==7?sz+14:mode==2||mode==6?sz+20:sz+30;
    a.base=v[HEAD_SIDE]?(mac?9:0):width-a.width*3-(mac?9:0);
    a.navWidth=min(a.height-5,31);
    a.fold=(v[HEAD_SIDE]?a.base+a.width*3+10:0)+(52-a.navWidth)/2;
    a.nav=a.fold+a.navWidth+6;
    a.logo=a.nav+a.navWidth*2+20;
    a.title=a.logo+(v[SHOW_LOGO]?33:3);
    a.end=v[HEAD_SIDE]?width:a.base;
    a.showName=v[SHOW_TITLE]&&(!v[SIDEBAR_SLIM]||!v[SHOW_LOGO]);
    return a;
}
static HeadLayout measureHeader(void){return headerFor(ui.edit.v,ui.cw);}
static void selectCaption(int *v,int mode){
    int old=v[CAPTION_OPT];if(mode==old)return;
    v[CAPTION_OPT]=mode;v[HEAD_SIDE]=mode==3||mode==4;
    if(mode==7)v[HEAD_HEIGHT]=28;
    else if(old==7&&v[HEAD_HEIGHT]==28)v[HEAD_HEIGHT]=40;
}
static int headIndex(int id){
    if(!ui.edit.v[HEAD_SIDE])return id-MINBTN;
    return id==CLOSEBTN?0:id==MINBTN?1:2;
}
static BOOL headerChild(int id){
    return id==OPEN_PALETTE||(id>=MINBTN&&id<=CLOSEBTN)||id==NAVBACK||id==NAVFORWARD||id==SIDEBAR_FOLD;
}
static void customPosition(Item *p,HeadLayout a,int *x,int *y){
    int id=p->id;
    if(id==OPEN_PALETTE){
        p->cx=76;p->cy=min(27,a.height-6);
        *x=a.end-86;*y=(a.height-p->cy)/2;return;
    }
    if(id==NAVBACK||id==NAVFORWARD||id==SIDEBAR_FOLD){
        
        *x=id==SIDEBAR_FOLD?a.fold:a.nav+(id==NAVBACK?0:a.navWidth+2);
        *y=(a.height-a.navWidth)/2;p->cx=p->cy=a.navWidth;
    }else {
        *x=a.base+headIndex(id)*a.width;*y=0;p->cx=a.width;p->cy=a.height-1;
    }
}
static void headerText(HDC d,HeadLayout a,int widthAvailable,BOOL sample){
    if(!sample)a.end-=86;
    // The logo and caption belong to the draggable title bar, with no
    // focusable child, hover highlight, tooltip or menu command.
    if(ui.edit.v[SHOW_LOGO]){
        int x=u(a.logo)+(u(30)-ui.brandPx)/2,y=(u(a.height-1)-ui.brandPx)/2;
        if(ui.brandMark)
            DrawIconEx(d,x,y,ui.brandMark,ui.brandPx,ui.brandPx,0,NULL,DI_NORMAL);
    }
    if(ui.edit.v[SHOW_LOGO]||!ui.edit.v[HEAD_CENTER]||titleInBar())
        drawRect(d,a.logo-9,(a.height-18)/2,1,18,ui.line);
    if(titleInBar()){
        HFONT font=ui.edit.v[HEAD_FACE]<0?ui.brand:ui.label;
        if(ui.tab)drawCrumbLine(d,a.title,a.end-16,0,u(a.height-1),font,font,!sample);
        else textAt(d,a.title,0,a.end-a.title-16,a.height-1,pages[0],font,activeTitle(TRUE),0);
        return;
    }
    if(!a.showName)return;
    // Measure the two runs together so centering and baselines stay stable
    // when a user changes the font, scale, caption height or button side.
    int old=SaveDC(d);if(!old)return;
    SIZE name={0},build={0};TEXTMETRICW m={0};
    SelectObject(d,ui.brand);GetTextMetricsW(d,&m);
    GetTextExtentPoint32W(d,NAME,lstrlenW(NAME),&name);
    SelectObject(d,ui.small);
    GetTextExtentPoint32W(d,ui.version,lstrlenW(ui.version),&build);
    int left=u(a.title),end=u(a.end-16);
    int width=name.cx+u(8)+build.cx;
    int x=ui.edit.v[HEAD_CENTER]?max(left,min((u(widthAvailable)-width)/2,end-width)):left;
    int y=(u(a.height-1)-m.tmHeight)/2+m.tmAscent;
    IntersectClipRect(d,left,0,end,u(a.height-1));
    SetBkMode(d,TRANSPARENT);SetTextAlign(d,TA_LEFT|TA_BASELINE|TA_NOUPDATECP);
    SetTextColor(d,ui.dim);
    if(ui.version[0]&&x+width<=end)TextOutW(d,x+name.cx+u(8),y,ui.version,lstrlenW(ui.version));
    SelectObject(d,ui.brand);SetTextColor(d,ui.fg);
    TextOutW(d,x,y,NAME,lstrlenW(NAME));
    RestoreDC(d,old);
}
static void drawHeaderText(HDC d,HeadLayout a){headerText(d,a,ui.cw,FALSE);}
static void captionGlyph(HDC dc,int id,int w,int h,BOOL hover,int mode,int s){
    int fontSize=s-4;
    COLORREF glyphColor=ui.fg;
    if(mode==3||mode==4){
        COLORREF color=id==CLOSEBTN?RGB(255,95,87):id==MINBTN?RGB(255,189,46):RGB(40,200,64);
        if(mode==4&&!hover)color=mix(ui.side,ui.fg,38);
        int d=max(10,s-2);
        buttonBox(dc,(w-d)/2,(h-d)/2,d,d,d/2,color,mix(color,RGB(0,0,0),12),FALSE);
        if(!hover)return;
        glyphColor=RGB(48,34,25);fontSize=max(7,d-6);
    }else if(mode==5){
        if(hover)glyphColor=id==CLOSEBTN?RGB(239,77,75):ui.accent;
        fontSize=max(8,s-5);
    }else if(hover||mode==6){
        BOOL red=hover&&id==CLOSEBTN;
        COLORREF fill=red?RGB(194,43,28):mode==8?mix(ui.side,ui.accent,47):hover?ui.hi:mix(ui.side,ui.fg,12);
        if(red)glyphColor=RGB(255,255,255);
        int dh=(mode==0||mode==7)?h:min(h-3,s+(mode==6?10:14));
        int dw=(mode==0||mode==7)?w:mode==1?min(w-2,dh+8):dh;
        int r=(mode==0||mode==7)?0:mode==1?6:mode==8?3:dh/2;
        buttonBox(dc,(w-dw)/2,(h-dh)/2,dw,dh,r,fill,fill,FALSE);
    }
    // Window controls follow the chosen caption style, independently of
    // icon packs, in both the real title bar and the appearance previews.
    LPCWSTR marks[]={L"\xE921",IsZoomed(mainWnd)?L"\xE923":L"\xE922",L"\xE8BB"};
    HFONT custom=fontSize!=12?uiFont(fontSize,FW_NORMAL,L"Segoe MDL2 Assets"):NULL;
    textAt(dc,0,0,w,h,marks[id-MINBTN],custom?custom:ui.symbol,glyphColor,DT_CENTER);
    if(custom)DeleteObject(custom);
}
static void paintCaption(HDC dc,int id,int w,int h,BOOL hover){
    captionGlyph(dc,id,w,h,hover,ui.edit.v[CAPTION_OPT],ui.edit.v[HEAD_SIZE]);
}
static void resetHeader(void){
    ui.edit.theme.unified=FALSE;
    ui.edit.v[CAPTION_OPT]=0;
    for(int k=HEAD_HEIGHT;k<=HEAD_CENTER;k++)ui.edit.v[k]=meta[k].def;
}
typedef struct { DWORD cb,faults;SIZE_T peakws,ws,pagedPeak,paged,npPeak,np,swap,peakSwap,commit,privatews,shared; } Stats;
__declspec(dllimport) BOOL WINAPI K32GetProcessMemoryInfo(HANDLE,void *,DWORD);

static BOOL memoryInfo(HWND w){
    Stats p={0},child={0};MEMORYSTATUSEX sys={.dwLength=sizeof(sys)};
    if(!K32GetProcessMemoryInfo(GetCurrentProcess(),&p,sizeof(p))||!GlobalMemoryStatusEx(&sys))return FALSE;
    BOOL have=worker&&WaitForSingleObject(worker,0)==WAIT_TIMEOUT&&K32GetProcessMemoryInfo(worker,&child,sizeof(child));
    WCHAR detail[160],msg[576];
    if(have)StringCchPrintfW(detail,160,L"%s  %.1f MiB\n%s  %.1f MiB",T(267),child.privatews/1048576.,T(268),child.peakws/1048576.);
    else StringCchCopyW(detail,160,T(271));
    StringCchPrintfW(msg,ARRAYSIZE(msg),L"ShareY\n%s  %.1f MiB\n%s  %.1f MiB\n\nLiteCapture\n%s\n\n%s  %.1f GiB\n%s",
        T(267),p.privatews/1048576.,T(268),p.peakws/1048576.,detail,T(269),sys.ullAvailPhys/1073741824.,T(270));
    if(!testing)MessageBoxW(w,msg,T(266),MB_OK|MB_ICONINFORMATION);
    return TRUE;
}

