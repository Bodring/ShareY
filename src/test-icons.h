// Exercises a temporary, separate test profile. No desktop capture or hotkeys.
static BOOL testWaitImport(void){
    if(!importProcess||WaitForSingleObject(importProcess,9000)!=WAIT_OBJECT_0)return FALSE;
    finishImport();return iconNotice==0;
}
static BOOL testPackMenu(HWND main,int active){
    ZeroMemory(optionList,sizeof(optionList));action(main,PK_LIST);
    for(int i=0;i<PK_BUILTINS;i++){
        if(lstrcmpW(optionList[i].title,P(builtinPacks[i].title))||
           optionList[i].face!=-2||!!optionList[i].checked!=(active==i))return FALSE;
    }
    if(active>=0)return !lstrcmpW(packTitle(PK_LIST),optionList[active].title);
    for(int i=PK_BUILTINS;i<(int)ARRAYSIZE(optionList)&&optionList[i].title[0];i++)
        if(optionList[i].checked)return optionList[i].face==-1&&!lstrcmpW(optionList[i].title,ip.name);
    return FALSE;
}
// Verify the actual premultiplied DIBs that are composited by packBlit.
// A missing archive must not pass by silently displaying the Classic fallback.
static BOOL testArchivePixels(FILE *log,int mode){
    static const int sides[]={12,14,16,20,24,32};
    static const COLORREF ink[]={RGB(32,34,39),RGB(240,241,245)};
    BOOL chromatic=FALSE;
    for(int id=0;id<NROLE;id++){
        if(id==15||id==21)continue;
        int channels=0;
        if(!iconPlane(id,mode==8?1:mode,&channels)||(mode&&channels!=(mode==6?4:1))){
            fprintf(log,"Bad source: mode %d, role %d, channels %d\n",mode,id,channels);return FALSE;
        }
        for(unsigned i=0;i<ARRAYSIZE(sides);i++)for(unsigned j=0;j<ARRAYSIZE(ink);j++){
            int side=sides[i];COLORREF fg=ink[j];
            BITMAP b={0};HBITMAP bmp=packBitmap(id,-1,side,fg);
            if(!bmp||!GetObjectW(bmp,sizeof(b),&b)||!b.bmBits||
                b.bmWidth!=side||b.bmHeight!=side||b.bmBitsPixel!=32)return FALSE;
            int visible=0;
            const BYTE *p=b.bmBits;
            for(int n=0;n<side*side;n++,p+=4){
                int a=p[3];
                if(a>64)visible++;
                if(channels==1){
                    if(abs(p[0]-(GetBValue(fg)*a+127)/255)>1||
                       abs(p[1]-(GetGValue(fg)*a+127)/255)>1||
                       abs(p[2]-(GetRValue(fg)*a+127)/255)>1)return FALSE;
                }else if(a>128&&(p[0]!=p[1]||p[1]!=p[2]))chromatic=TRUE;
            }
            if(!visible){
                fprintf(log,"Empty DIB: mode %d, role %d, size %d, theme %u\n",mode,id,side,j);return FALSE;
            }
        }
    }
    return mode!=6||chromatic;
}
// Compare the same caption at each pack setting, including the imported
// sample. Keep the title bar's own style and hover effects in the comparison.
static BOOL testHeaderPack(FILE *log){
    int width=u(760),height=u(80),mode=ip.mode;
    BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=width,
        .biHeight=-height,.biPlanes=1,.biBitCount=32}};
    SIZE_T bytes=(SIZE_T)width*height*4;
    HDC dc=CreateCompatibleDC(NULL);
    void *bits=NULL,*reference=malloc(bytes);
    HBITMAP bmp=dc?CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,NULL,0):NULL;
    HGDIOBJ old=bmp?SelectObject(dc,bmp):NULL;
    BOOL ok=old&&old!=HGDI_ERROR&&reference&&bits;
    for(int style=0;ok&&style<9;style++){
        int v[ARRAYSIZE(ui.edit.v)];CopyMemory(v,ui.edit.v,sizeof(v));selectCaption(v,style);
        for(int hover=0;ok&&hover<2;hover++){
            for(int pass=0;pass<2;pass++){
                ip.mode=pass?mode:0;
                ZeroMemory(bits,bytes);
                int save=SaveDC(dc);
                previewHeader(dc,760,v,hover);
                RestoreDC(dc,save);GdiFlush();
                if(pass)ok=!memcmp(bits,reference,bytes);
                else CopyMemory(reference,bits,bytes);
            }
        }
    }
    ip.mode=mode;
    if(old&&old!=HGDI_ERROR)SelectObject(dc,old);
    if(bmp)DeleteObject(bmp);
    if(dc)DeleteDC(dc);
    free(reference);
    fprintf(log,"Title bar mode %d, nine styles, idle + hover: %s\n",mode,ok?"identical":"FAILED");
    return ok;
}
static BOOL testBuiltinArchives(HWND main,FILE *log){
    static const LPCWSTR names[]={L"Pixelarticons",L"HackerNoon",L"Retro 16",L"Оптика",L"Windows · Segoe"};
    if(PK_BUILTINS!=7||packBuiltinIndex(3)!=-1)return FALSE;
    for(int mode=0;mode<=1;mode++){setPackMode(mode,NULL);readPack();if(!testArchivePixels(log,mode)||!testHeaderPack(log))return FALSE;}
    for(int j=0;j<(int)ARRAYSIZE(names);j++){
        int index=2+j,mode=4+j;
        if(packBuiltinIndex(mode)!=index)return FALSE;
        setPackMode(mode,NULL);readPack();
        if(ip.mode!=mode||!testPackMenu(main,index)||lstrcmpW(packTitle(PK_LIST),names[j]))return FALSE;
        if(!testArchivePixels(log,mode)||!testHeaderPack(log))return FALSE;
        packLabels();moveItems();preview(51+j);
        fprintf(log,"Mode %d: %d roles at 12, 14, 16, 20, 24 and 32 px, light and dark OK\n",mode,NROLE-2);
        fflush(log);
    }
    return TRUE;
}
static int iconTest(void){
    if(!testing)return 121;
    FILE *log=fopen("icon-test.log","w");if(!log)return 122;
    measure(log,"start");
    showNative(7);
    HWND main=mainWnd;
    if(!main||ui.tab!=7)return 123;
    if(IsWindowVisible(main))return 141;
    setPackMode(0,NULL);
    if(!testPackMenu(main,0))return 142;
    action(main,SHAPE+2);
    ui.edit.v[RADIUS]=9;requestSave();
    ui.hover=0;preview(30);
    // Regression snapshots of both navigation rows, aligned with the idle page.
    ui.hover=PK_MORE;preview(41);
    ui.hover=PK_COLORS;preview(42);ui.hover=0;
    action(main,PK_COLORS);if(ui.tab!=9)return 124;
    preview(31);if(ui.crumb.count!=2||ui.crumb.page[1]!=7||IsRectEmpty(&ui.crumb.area[1])||GetDlgItem(main,PK_PARENT))return 139;
    LPARAM click=MAKELPARAM(ui.crumb.area[1].left+3,ui.crumb.area[1].top+6);
    SendMessageW(main,WM_LBUTTONDOWN,MK_LBUTTON,click);
    SendMessageW(main,WM_LBUTTONUP,0,click);
    if(ui.tab!=7)return 140;
    action(main,PK_ICONS);
    if(ui.tab!=LOOK_ICONS||!(GetWindowLongPtrW(GetDlgItem(main,PK_LIST),GWL_STYLE)&WS_VISIBLE))return 148;
    preview(50);if(!testBuiltinArchives(main,log))return 147;
    setPackMode(1,NULL);
    if(ip.mode!=1||!testPackMenu(main,1)||!packBitmap(0,-1,16,RGB(240,240,240)))return 125;
    action(main,PK_LABELS);if(ui.rail!=78||!cfg.v[SIDEBAR_SLIM])return 126;
    preview(32);changePage(6);
    ui.edit.v[SHOW_TITLE]=ui.edit.v[SHOW_LOGO]=0;requestSave();moveItems();
    preview(33);action(main,FMT_DETAIL);SetDlgItemInt(main,OPT+EXPORT_SCALE,200,FALSE);requestSave();moveItems();
    preview(34);
    changePage(LOOK_ICONS);
    unsigned children=ui.n;
    packLabels();moveItems();preview(35);
    if(ui.tab!=LOOK_ICONS||children!=(unsigned)ui.n||GetDlgItem(main,460))return 128;
    int arrow=roleIndex(L"sharey/tool-arrow");
    if(arrow<0||!packBitmap(arrow,-1,20,ui.fg))return 129;
    // Old profiles can contain an obsolete ID, an unrelated custom name and a preview size.
    // Exercise the actual file reader twice, without going through the current mode picker.
    if(!savePackValue(L"UI",L"Mode",L"3")||!savePackValue(L"UI",L"Name",L"Previous Pack")||
       !savePackValue(L"UI",L"PreviewIndex",L"2"))return 143;
    for(int pass=0;pass<2;pass++){
        readPack();packLabels();
        if(ip.mode!=4||GetPrivateProfileIntW(L"UI",L"PreviewIndex",0,ip.prefs)!=2||!testPackMenu(main,2)||
           lstrcmpW(packTitle(PK_LIST),L"Pixelarticons")||!packBitmap(arrow,-1,16,ui.fg))return 144;
    }
    packLabels();moveItems();preview(43);
    if(ui.tab!=LOOK_ICONS||children!=(unsigned)ui.n)return 145;
    WCHAR pack[MAX_PATH],path[MAX_PATH];
    StringCchCopyW(pack,MAX_PATH,ip.root);PathAppendW(pack,L"ShareY Sample");
    if(!packDirectory(pack))return 131;
    importIcon(pack,L"ShareY Sample");
    if(!testWaitImport()||ip.mode!=2||lstrcmpW(ip.name,L"ShareY Sample")||!testPackMenu(main,-1))return 132;
    if(!packBitmap(1,-1,16,ui.fg)||!ip.src[2].plane[1]||!testHeaderPack(log))return 133;
    savePackValue(L"UI",L"PreviewIndex",L"3");readPack();
    if(GetPrivateProfileIntW(L"UI",L"PreviewIndex",0,ip.prefs)!=3||!packBitmap(arrow,-1,32,ui.fg))return 134;
    // Imported files must remain available after using each embedded collection.
    for(int mode=4;mode<=8;mode++){
        setPackMode(mode,NULL);
        if(ip.mode!=mode||!testPackMenu(main,mode-2)||!packBitmap(arrow,-1,16,ui.fg))return 148;
        setPackMode(2,L"ShareY Sample");readPack();
        if(ip.mode!=2||lstrcmpW(ip.name,L"ShareY Sample")||GetPrivateProfileIntW(L"UI",L"PreviewIndex",0,ip.prefs)!=3||
           !testPackMenu(main,-1)||!packBitmap(1,-1,16,ui.fg)||!ip.src[2].plane[1])return 149;
    }
    StringCchPrintfW(path,MAX_PATH,L"%s\\missing",pack);importIcon(path,L"missing");
    if(!importProcess||testWaitImport()||iconNotice!=23||ip.mode!=2)return 135;
    iconNotice=0;preview(40);setPackMode(4,NULL);readPack();
    if(ip.mode!=4||!testPackMenu(main,2))return 146;
    setPackMode(1,NULL);
    action(main,PK_LABELS);
    if(ip.mode!=1||cfg.v[SIDEBAR_SLIM]||ui.tab!=LOOK_ICONS)return 137;
    preview(39);
    if(GetDlgItem(main,PK_SIZE)||!beforeLook.bitmap)return 150;
    // A hidden EDIT skips WM_PRINT. Use the transparent test window, without activation.
    ShowWindow(main,SW_SHOWNOACTIVATE);
    action(main,RESET_TITLE);
    changePage(6);changePage(7);
    setPackMode(7,NULL);
    HDC probe=GetDC(main);
    BOOL faces=faceAvailable(probe,16)&&faceAvailable(probe,PLEX_MONO);
    ReleaseDC(main,probe);
    if(!faces)return 151;
    action(main,MODEBTN+2);
    ui.edit.v[FACE_OPT]=16;ui.edit.v[THEME]=THEME_PRISM;ui.edit.v[RADIUS]=8;
    ui.edit.v[ACCENT_TITLES]=1;syncRadiusChoice(&ui.edit,TRUE);
    themeChanged();requestSave();readPrefs();
    if(cfg.v[FACE_OPT]!=16||cfg.v[THEME]!=THEME_PRISM||ip.mode!=7)return 152;
    changePage(7);preview(80);
    changePage(LOOK_ICONS);preview(81);
    changePage(LOOK_FONTS);preview(82);
    changePage(LOOK_SHAPE);UpdateWindow(main);preview(83);
    if(GetDlgItemInt(main,RAD_VALUE,NULL,FALSE)!=40)return 158;
    HDC metrics=GetDC(main);
    HFONT original=SelectObject(metrics,(HFONT)SendDlgItemMessageW(main,RAD_VALUE,WM_GETFONT,0,0));
    WCHAR actual[LF_FACESIZE]={0};GetTextFaceW(metrics,LF_FACESIZE,actual);
    SelectObject(metrics,original);ReleaseDC(main,metrics);
    if(lstrcmpiW(actual,L"IBM Plex Mono"))return 159;
    HWND compare=GetDlgItem(main,LOOK_BEFORE);
    Settings live=ui.edit;
    if(!compare||!(GetWindowLongPtrW(compare,GWL_STYLE)&WS_VISIBLE))return 153;
    SendMessageW(compare,WM_KEYDOWN,VK_SPACE,0);
    if(!beforeLook.held)return 154;
    preview(84);SendMessageW(compare,WM_KEYUP,VK_SPACE,0);
    if(beforeLook.held||memcmp(&ui.edit,&live,sizeof(live)))return 155;
    SendMessageW(compare,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(4,4));
    if(!beforeLook.held||GetCapture()!=compare)return 160;
    ReleaseCapture();
    if(beforeLook.held||memcmp(&ui.edit,&live,sizeof(live)))return 161;
    changePage(8);ui.hover=OPT+HEAD_SIZE;preview(85);
    SendMessageW(compare,WM_KEYDOWN,VK_SPACE,0);
    SendMessageW(compare,WM_KILLFOCUS,0,0);
    if(beforeLook.held)return 156;
    changePage(LOOK_THEMES);preview(86);
    changePage(LOOK_SHAPE);
    SendMessageW(GetDlgItem(main,RSLIDER),WM_MOUSEMOVE,0,MAKELPARAM(55,11));preview(89);
    changePage(LOOK_FONTS);
    ui.edit.v[FACE_OPT]=PLEX_MONO;requestSave();readPrefs();
    if(cfg.v[FACE_OPT]!=PLEX_MONO)return 162;
    ui.edit.v[FACE_OPT]=16;requestSave();
    changePage(9);action(main,MODEBTN+1);
    ui.edit.v[THEME]=THEME_PRISM;themeChanged();requestSave();preview(87);
    changePage(6);preview(88);
    ShowWindow(main,SW_HIDE);
    if(beforeLook.bitmap)return 157;
    fprintf(log,"Prism, paired Plex, Optics, hold comparison and focus loss OK\n");
    fprintf(log,"Seven built-in styles, legacy mode 3 -> Pixelarticons, legacy preview key preserved, template import and return, bad pack fallback, slim 52px OK\n");
    measure(log,"icons");
    for(int j=0;j<200;j++){
        for(int k=0;k<NROLE;k++)packBitmap(k,-1,16+j%7,ui.fg);
        if(j==10||j==100||j==199)measure(log,"resize");
    }
    DestroyWindow(main);
    measure(log,"released");fclose(log);
    return 0;
}
