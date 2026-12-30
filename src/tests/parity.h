// Opt-in native regression suite. Same isolated profile and hidden window as --ui-test.
#pragma once
#define CHECK(x) do{if(!(x)){fprintf(log,"FAILED %s:%d %s\n",__FILE__,__LINE__,#x);fclose(log);return __LINE__;}}while(0)
static void parityPreview(int n,HWND w,void(*paint)(HDC)){
    RECT r;GetClientRect(w,&r);
    BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=r.right,.biHeight=-r.bottom,.biBitCount=32,.biPlanes=1}};
    void *bits=NULL;HDC dc=CreateCompatibleDC(NULL);
    HBITMAP bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,NULL,0);
    if(!bmp||!dc){DeleteDC(dc);DeleteObject(bmp);errors++;return;}
    HGDIOBJ old=SelectObject(dc,bmp);paint(dc);
    for(HWND child=GetWindow(w,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
        if(!(GetWindowLongW(child,GWL_STYLE)&WS_VISIBLE))continue;
        RECT box;GetWindowRect(child,&box);MapWindowPoints(NULL,w,(POINT*)&box,2);
        int saved=SaveDC(dc);SetViewportOrgEx(dc,box.left,box.top,NULL);
        IntersectClipRect(dc,0,0,box.right-box.left,box.bottom-box.top);
        SendMessageW(child,WM_PRINT,(WPARAM)dc,PRF_CLIENT|PRF_NONCLIENT|PRF_CHILDREN|PRF_ERASEBKGND);
        RestoreDC(dc,saved);
    }
    GdiFlush();previewPixels(n,bits,r.right,r);
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}
static int parityLayout(FILE *log){
    RECT client;GetClientRect(mainWnd,&client);
    int issues=0;
    for(int i=0;i<ui.n;i++){
        HWND a=ui.items[i].w;
        if(!(GetWindowLongW(a,GWL_STYLE)&WS_VISIBLE))continue;
        RECT p;GetWindowRect(a,&p);MapWindowPoints(NULL,mainWnd,(POINT*)&p,2);
        if(p.left<0||p.right>client.right+1||p.top<0||p.bottom>client.bottom+1||IsRectEmpty(&p)){
            fprintf(log,"out of bounds page=%d width=%d id=%d at %ld %ld %ld %ld\n",ui.tab,ui.cw,ui.items[i].id,p.left,p.top,p.right,p.bottom);issues++;
        }
        for(int j=i+1;j<ui.n;j++){
            HWND b=ui.items[j].w;RECT q,cross;
            if(!(GetWindowLongW(b,GWL_STYLE)&WS_VISIBLE))continue;
            GetWindowRect(b,&q);MapWindowPoints(NULL,mainWnd,(POINT*)&q,2);
            if(IntersectRect(&cross,&p,&q)&&cross.right-cross.left>1&&cross.bottom-cross.top>1){
                fprintf(log,"overlap page=%d width=%d id=%d id=%d (%ld x %ld)\n",ui.tab,ui.cw,ui.items[i].id,ui.items[j].id,cross.right-cross.left,cross.bottom-cross.top);issues++;
            }
        }
    }
    return issues;
}
static int parityCheck(HWND owner){
    (void)owner;
    FILE *log=fopen("parity.log","w");if(!log)return 201;
    setvbuf(log,NULL,_IONBF,0);
    CHECK(testing);
    showNative(9);CHECK(mainWnd&&ui.tab==9);
    Settings original=ui.edit;
    CHECK(contrastRatio(0,0xffffff)==21.0&&contrastRatio(0,0)==1.0);
    CHECK(contrastRatio(0xffffff,0x777777)<4.5&&contrastRatio(0xffffff,0x767676)>4.5);
    char theme[LOOK_CAP];Settings copy=original;
    int n=lookEncode(&original,theme,sizeof(theme));CHECK(n>0);
    copy.theme.side[1].mode=TINT_ACCENT;
    CHECK(lookDecode(theme,n,&copy)&&!copy.theme.side[1].mode);
    for(int mode=1;mode<=2;mode++){
        action(mainWnd,MODEBTN+mode);CHECK(ui.edit.side==mode);
        *activeRoles(&ui.edit)=(ThemeRoles){0x000001+mode,TINT_CUSTOM,0x1000000-mode};
        ui.edit.theme.unified=TRUE;styleUI();requestSave();
        CHECK(ui.header==ui.bg&&ui.fill==(COLORREF)mode&&ui.ink==0xffffffu-mode);
        SetDlgItemTextW(mainWnd,COLOR_NAME,L"Demo");
        action(mainWnd,COLOR_SAVE);readPrefs();
        CHECK(activeRoles(&cfg)->mode==TINT_CUSTOM&&matchingSlot()==0);
        CHECK(cfg.colors.slot[mode==1][0].roles.surface==mode+1);
        action(mainWnd,COLOR_RESTORE);CHECK(!activeRoles(&ui.edit)->surface);
        action(mainWnd,COLOR_USE);CHECK(activeRoles(&ui.edit)->surface==mode+1);
    }
    n=lookEncode(&ui.edit,theme,sizeof(theme));
    CHECK(n>0&&strstr(theme,"Appearance.v3")&&!strstr(theme,"Demo"));
    copy=original;CHECK(lookDecode(theme,n,&copy)&&!memcmp(&ui.edit.theme,&copy.theme,sizeof(ThemeExtras)));
    char *bad=strstr(theme,"IconMode=3");CHECK(bad);bad[9]='9';
    CHECK(!lookDecode(theme,n,&copy));
    ui.edit=original;ui.edit.v[INK]=ui.edit.v[PAPER]=0xdddddd;styleUI();moveItems();
    CHECK(needsInkRepair());action(mainWnd,ROLE_FIX);
    CHECK(!needsInkRepair()&&canRevertInk()&&ui.bg==0xdddddd);
    action(mainWnd,ROLE_FIX);CHECK(needsInkRepair()&&ui.fg==0xdddddd);
    ui.edit=original;ui.edit.v[THEME]=10;ui.edit.v[MODE]=2;ui.edit.side=2;
    ui.edit.v[PAPER]=0x34343c;ui.edit.v[INK]=0x64646c;styleUI();moveItems();
    CHECK(needsInkRepair());action(mainWnd,ROLE_FIX);
    CHECK(contrastRatio(ui.bg,ui.fg)>=4.5&&contrastRatio(ui.fill,ui.fg)>=4.5);
    action(mainWnd,ROLE_FIX);CHECK(ui.fg==0x64646c&&needsInkRepair());
    ui.edit=original;styleUI();requestSave();moveItems();preview(1000);
    changePage(8);action(mainWnd,ROLE_HEADER);preview(1001);action(mainWnd,ROLE_HEADER);
    fprintf(log,"H05-H10 H14: migration, slots, WCAG, repair/undo, header OK\n");
    changePage(LOOK_ICONS);preview(1002);
    CHECK(savePackValue(L"UI",L"EditorIconStyle",L"1"));
    CHECK(savePackValue(L"UI",L"CustomIconBase",L"4"));
    readPack();CHECK(ip.editor==1&&ip.fallback==4);
    fprintf(log,"H12: editor and fallback choices at standard size OK\n");
    // Missing entries of a sparse imported pack use the selected fallback.
    ip.src[2].tried=TRUE;
    HBITMAP missing=packBitmap(1,2,16,ui.ink),fallback=packBitmap(1,ip.fallback,16,ui.ink);
    BITMAP ma={0},mb={0};CHECK(missing&&fallback);
    CHECK(GetObjectW(missing,sizeof(ma),&ma)&&GetObjectW(fallback,sizeof(mb),&mb));
    CHECK(!memcmp(ma.bmBits,mb.bmBits,16*16*4));
    CHECK(savePackValue(L"UI",L"EditorIconStyle",L"-1"));
    readPack();CHECK(ip.editor==-1);
    fprintf(log,"H12: fallback pixels match selected set, inheritance restored\n");
    changePage(12);preview(1004);action(mainWnd,GENERAL_DETAILS);action(mainWnd,GENERAL_TRANSFER);preview(1005);
    Settings saved=ui.edit;
    for(int i=0;i<3;i++){
        ui.edit=saved;ui.edit.video.value[VID_POINTER]=2;
        ui.edit.v[QUICK]=i!=0;ui.edit.v[FMT]=1;ui.edit.after.show=FALSE;ui.edit.v[MAGNIFIER]=0;
        ui.edit.v[SAVE]=0;ui.edit.v[COPY]=1;
        action(mainWnd,SCENARIO+i);
        CHECK(toast.w&&toast.due&&toast.page==(i==2?10:i==1?1:3));
        CHECK(!memcmp(saved.preset,cfg.preset,sizeof(saved.preset))&&!wcscmp(saved.folder,cfg.folder));
        CHECK(!cfg.video.value[VID_MIC]&&!cfg.video.value[VID_SOUND]&&cfg.v[THRESHOLD]==saved.v[THRESHOLD]);
        if(i==0)CHECK(cfg.v[SAVE]&&cfg.v[QUICK]&&cfg.after.show&&cfg.clickRings&&cfg.v[FMT]==2);
        if(i==1)CHECK(cfg.v[SAVE]&&!cfg.v[QUICK]&&cfg.v[MAGNIFIER]&&smartGuides()&&cfg.v[FMT]==0);
        if(i==2)CHECK(!cfg.v[SAVE]&&cfg.v[CURSOR]&&cfg.clickRings&&cfg.video.value[VID_MP4_FPS]==60&&
            cfg.video.value[VID_MP4_CRF]==16&&cfg.video.value[VID_GIF_FPS]==12&&!videoPointer(&cfg.video,TRUE));
        Settings applied=cfg;scenarioApply(mainWnd,i);CHECK(!memcmp(&applied,&cfg,sizeof(cfg)));
        readPrefs();CHECK(cfg.clickRings==applied.clickRings);
        HWND msg=toast.w;
        CHECK((GetWindowLongW(msg,GWL_EXSTYLE)&WS_EX_NOACTIVATE)!=0);
        SendMessageW(msg,WM_TIMER,1,0);CHECK(toast.w==msg);
        toast.due=0;SendMessageW(msg,WM_TIMER,1,0);CHECK(!toast.w);
    }
    CHECK(writeGuides(FALSE));WCHAR savedPath[MAX_PATH];StringCchCopyW(savedPath,MAX_PATH,ini);
    StringCchPrintfW(ini,MAX_PATH,L"%s\\missing\\settings.ini",dataDir);
    Settings pre=cfg;int errorsBefore=errors;scenarioApply(mainWnd,1);
    CHECK(!smartGuides()&&!memcmp(&pre,&cfg,sizeof(cfg))&&errors==errorsBefore+1&&!toast.w);
    errors=errorsBefore;StringCchCopyW(ini,MAX_PATH,savedPath);ui.edit=saved;requestSave();
    changePage(1);action(mainWnd,SMART_GUIDES);CHECK(smartGuides());action(mainWnd,SMART_GUIDES);CHECK(!smartGuides());
    fprintf(log,"S01-S05 S12 A03 A05: presets, idempotence, rollback, guide sync, independent no-activate notices OK\n");
    syncKeys();
    CHECK(keyCommandFromEvent(KEY_ID+1,MAKELPARAM(0,VK_SNAPSHOT))==SY_MONITOR);
    CHECK(captureWorkerCommand(SY_MONITOR)==CHOOSE_MONITOR);
    CHECK(keyCommandFromEvent(KEY_ID,MAKELPARAM(MOD_CONTROL,VK_SNAPSHOT))==SY_REGION);
    CHECK(keyCommandFromEvent(KEY_ID+2,MAKELPARAM(MOD_ALT,VK_SNAPSHOT))==111);
    int dispatched=rawActions;
    SendMessageW(owner,WM_HOTKEY,KEY_ID+1,MAKELPARAM(0,VK_SNAPSHOT));
    CHECK(rawActions==dispatched+1&&displayMatches(&selectedDisplay));
    Session target={0};RECT desktop=virtualDesktop();
    target.left=desktop.left;target.top=desktop.top;target.width=desktop.right-target.left;target.height=desktop.bottom-target.top;shot.ctl=&target;
    CHECK(fillCaptureTarget(&target,SY_MONITOR)&&monitorFrameMatches(&target,desktop));
    if(GetSystemMetrics(SM_CMONITORS)>1){
        target.x=target.y=0;target.w=desktop.right-desktop.left;target.h=desktop.bottom-desktop.top;
        CHECK(!monitorFrameMatches(&target,desktop));
    }
    shot.ctl=NULL;
    fprintf(log,"Print Screen through WM_HOTKEY, exact physical target and modifier commands OK\n");
    changePage(11);SetDlgItemTextW(mainWnd,FIND_EDIT,L"png");SearchResults existing=searchPage;
    int savedLang=currentLanguage;
    for(int lang=0;lang<LANG_COUNT;lang++){
        currentLanguage=lang;action(mainWnd,OPEN_PALETTE);CHECK(commandsOpen()&&palette.edit&&palette.count>25);
        CHECK(palette.rows[0].command==SY_REGION&&palette.rows[0].key[0]);
        if(!lang)parityPreview(1006,palette.w,paintCommands);
        SendMessageW(palette.edit,WM_KEYDOWN,VK_NEXT,0);CHECK(palette.selected==COMMAND_ROWS&&palette.offset==1);
        SendMessageW(palette.edit,WM_KEYDOWN,VK_PRIOR,0);CHECK(!palette.selected&&!palette.offset);
        SetWindowTextW(palette.edit,L"screenshot");CHECK(palette.count>=3);
        SetWindowTextW(palette.edit,L"record");CHECK(palette.count>=2);
        SetWindowTextW(palette.edit,L"hex");CHECK(palette.count>=1);
        SetWindowTextW(palette.edit,L"dark");CHECK(palette.count>=1);
        SetWindowTextW(palette.edit,L"qrcode");CHECK(palette.count&&palette.rows[0].command==QR_REGION);
        SetWindowTextW(palette.edit,L"last image edit");CHECK(palette.count&&palette.rows[0].command==LAST_EDIT);
        SetWindowTextW(palette.edit,L"preset chat");CHECK(palette.count&&palette.rows[0].command==SCENARIO);
        SetWindowTextW(palette.edit,L"zzzqzyui");CHECK(!palette.count);
        SendMessageW(palette.edit,WM_KEYDOWN,VK_RETURN,0);CHECK(commandsOpen());
        SetWindowTextW(palette.edit,L"");commandMove(4);
        SendMessageW(palette.edit,WM_KEYDOWN,VK_RETURN,0);CHECK(commandsOpen()&&palette.more&&palette.count==8);
        SendMessageW(palette.edit,WM_KEYDOWN,VK_BACK,0);CHECK(!palette.more);
        SendMessageW(palette.edit,WM_IME_STARTCOMPOSITION,0,0);
        SendMessageW(palette.edit,WM_KEYDOWN,VK_RETURN,0);CHECK(commandsOpen());
        SendMessageW(palette.edit,WM_IME_ENDCOMPOSITION,0,0);
        SendMessageW(palette.edit,WM_KEYDOWN,VK_ESCAPE,0);CHECK(!commandsOpen());
        CHECK(ui.tab==11&&!memcmp(&searchPage,&existing,sizeof(existing)));
    }
    currentLanguage=savedLang;
    rec.panel=mainWnd;CHECK(commandBlocked(SY_VIDEO)&&commandBlocked(SY_MONITOR)&&!commandBlocked(PAGE+3));rec.panel=NULL;
    openCommands(FALSE);SetWindowTextW(palette.edit,L"screenshot monitor");CHECK(palette.count&&palette.rows[0].command==SY_MONITOR);
    dispatched=rawActions;SendMessageW(palette.edit,WM_KEYDOWN,VK_RETURN,0);CHECK(!commandsOpen()&&rawActions==dispatched+1);
    fprintf(log,"N01 N03: commands, 6 locales, IME, keys, no search changes, recording guard, one monitor dispatch OK\n");
    changePage(4);preview(1007);
    CHECK(keyState(1,0)==26&&keyState(1,2)==31);
    ui.edit.v[KEYS]=0;CHECK(keyState(1,0)==29);ui.edit.v[KEYS]=1;
    setKeyValue(&ui.edit,1,0);CHECK(keyState(1,0)==28);
    setKeyValue(&ui.edit,1,VK_F8);CHECK(keyState(1,0)==30);
    keyEditing=1;CHECK(keyState(1,2)==27);endKeyEdit();
    setKeyValue(&ui.edit,1,keyValue(&cfg,1));action(mainWnd,KEY_HELP);CHECK(keyHelp);preview(1008);
    WCHAR keyTitle[300];GetDlgItemTextW(mainWnd,KEY_BUTTON+1,keyTitle,300);
    CHECK(wcsstr(keyTitle,keyName[1])&&wcsstr(keyTitle,L"Print Screen")&&wcsstr(keyTitle,keyStatus(26)));
    MSG help={.hwnd=mainWnd,.message=WM_KEYDOWN,.wParam=VK_F1};
    CHECK(navMessage(&help)&&!keyHelp);
    changePage(1);CHECK(navMessage(&help)&&keyHelp&&ui.tab==4);goHistory(-1);CHECK(ui.tab==1);
    int history=cfg.v[HISTORY_ON];cfg.v[HISTORY_ON]=0;changePage(0);moveItems();preview(1009);
    CHECK(!al&&(GetWindowLongW(GetDlgItem(mainWnd,EMPTY_SHOT),GWL_STYLE)&WS_VISIBLE));
    dispatched=rawActions;action(mainWnd,EMPTY_SHOT);CHECK(rawActions==dispatched+1);
    action(mainWnd,EMPTY_SETTINGS);CHECK(ui.tab==5);cfg.v[HISTORY_ON]=history;
    fprintf(log,"N06-N09: accessible bindings in 6 states, F1 and history, disabled history actions OK\n");
    Settings beforeHomes=ui.edit;int origMode=ip.mode;
    ui.edit=cfg;ui.edit.v[THEME]=10;ui.edit.v[MODE]=2;ui.edit.v[RADIUS]=5;
    ui.edit.v[FACE_OPT]=0;ui.edit.v[HEAD_FACE]=-1;
    ui.edit.side=2;ip.mode=7;replaceFonts();styleUI();syncKeys();
    action(mainWnd,101);
    CHECK(ui.tab==CAPTURE_PAGE&&markerFor(ui.tab)==railButtonY(101));
    CHECK(GetWindowLongW(GetDlgItem(mainWnd,WP_AREA),GWL_STYLE)&WS_VISIBLE);
    CHECK(GetWindowLongW(GetDlgItem(mainWnd,WP_QR),GWL_STYLE)&WS_VISIBLE);
    dispatched=rawActions;action(mainWnd,WP_QR);CHECK(rawActions==dispatched+1);
    preview(1010);
    wcscpy(workspace.last,L"ShareY 2026-12-26.png");
    wcscpy(workspace.files.path[0],workspace.last);
    wcscpy(workspace.files.path[1],L"Capture 018.mp4");
    wcscpy(workspace.files.path[2],L"Preview 024.jpg");
    workspace.files.count=3;workspaceRefreshNames();moveItems();CHECK(GetWindowLongW(GetDlgItem(mainWnd,WP_LAST_EDIT),GWL_STYLE)&WS_VISIBLE);preview(1011);
    action(mainWnd,WP_MORE);CHECK(commandsOpen()&&palette.more);dismissCommands(TRUE);
    action(mainWnd,WP_TOOLS);CHECK(ui.tab==BAR_PAGE);
    goHistory(-1);CHECK(ui.tab==CAPTURE_PAGE);
    action(mainWnd,102);CHECK(ui.tab==RECORD_PAGE);preview(1012);
    action(mainWnd,WP_TUNE);CHECK(ui.tab==10);goHistory(-1);CHECK(ui.tab==RECORD_PAGE);
    CHECK(ui.n<(int)ARRAYSIZE(ui.items));
    BOOL quick=cfg.v[QUICK];cfg.v[QUICK]=TRUE;shot.forceEdit=TRUE;CHECK(!autoCompleteShot());
    shot.forceEdit=FALSE;CHECK(autoCompleteShot());cfg.v[QUICK]=quick;
    ui.edit.v[MODE]=1;styleUI();changePage(CAPTURE_PAGE);preview(1013);
    changePage(12);preview(1014);changePage(4);preview(1015);
    ui.edit=beforeHomes;ip.mode=origMode;replaceFonts();styleUI();
    fprintf(log,"N04: action pages, toolbar, menu, one-off annotation, recording settings, history OK (%d items)\n",ui.n);
    int collisions=0;
    ui.edit=cfg;ui.edit.v[THEME]=10;ui.edit.v[MODE]=2;ui.edit.side=2;ui.edit.v[RADIUS]=5;ip.mode=7;
    styleUI();ui.edit.v[MAGNIFIER]=TRUE;ui.edit.v[QUICK]=TRUE;ui.edit.v[TOOLBAR_LINKED]=FALSE;ui.edit.after.show=TRUE;
    ui.edit.v[KEEP_WARM]=TRUE;ui.edit.v[COPY]=ui.edit.v[SAVE]=TRUE;
    CHECK(!regionAdvanced);showSearchHit(mainWnd,(SearchHit){.page=1,.id=SMART_GUIDES});
    CHECK(regionAdvanced&&(GetWindowLongW(GetDlgItem(mainWnd,SMART_GUIDES),GWL_STYLE)&WS_VISIBLE));
    for(int k=0;k<3;k++){
        int width=k==0?1040:k==1?700:832;
        SetWindowPos(mainWnd,NULL,0,0,u(width),u(k?728:808),SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOMOVE);
        const int sections[]={1,3,4,6,10,12,7,8,9,LOOK_ICONS,CAPTURE_PAGE,RECORD_PAGE};
        for(int p=0;p<(int)ARRAYSIZE(sections);p++){
            changePage(sections[p]);moveItems();collisions+=parityLayout(log);
            if(k!=2)preview(1020+p+20*k);
        }
    }
    fprintf(log,"N/H/S: %d layout issues in 36 size/page combinations\n",collisions);
    CHECK(!collisions);
    changePage(1);ui.edit=cfg;regionAdvanced=FALSE;styleUI();moveItems();
    WCHAR example[40];pickedString(RGB(59,130,246),0,example);CHECK(!wcscmp(example,L"#3B82F6"));
    pickedString(RGB(59,130,246),1,example);CHECK(!wcscmp(example,L"rgb(59, 130, 246)"));
    pickedString(RGB(59,130,246),2,example);CHECK(!wcscmp(example,L"hsl(217, 91%, 60%)"));
    pickedString(0x808080,2,example);CHECK(!wcscmp(example,L"hsl(0, 0%, 50%)"));
    pickedString(0,2,example);CHECK(!wcscmp(example,L"hsl(0, 0%, 0%)"));
    pickedString(0xffffff,2,example);CHECK(!wcscmp(example,L"hsl(0, 0%, 100%)"));
    changePage(6);formatExpanded=TRUE;ui.edit.v[FMT]=2;ui.edit.v[EXPORT_SCALE]=200;moveItems();
    preview(1060);CHECK(!parityLayout(log));
    fprintf(log,"S08-09: preview, HEX/RGB/HSL and grey levels. Expanded 200%% layout OK\n");
    Settings formBaseline=cfg;
    changePage(1);ui.edit=cfg;
    for(int n=0;n<12;n++){
        ui.edit.v[QUICK]=n%2;ui.edit.spaceText=n%3==2;
        ui.edit.v[FRAME_RATIO]=n%5;ui.edit.v[MAGNIFIER]=n%4!=3;
        ui.edit.v[CURSOR]=n%4>1;ui.edit.lensGrid=n%3;ui.edit.lensZoom=n%2?24:6;
        ui.edit.v[SHADOW]=n%2;ui.edit.v[TOOLBAR_LINKED]=n%2;
        ui.edit.v[KEEP_WARM]=n%3!=2;regionAdvanced=n>3;
        moveItems();CHECK(!parityLayout(log));
        if(n==3||n==8||n==11)preview(1070+n);
    }
    ui.edit=formBaseline;changePage(3);
    for(int n=0;n<12;n++){
        ui.edit.v[COPY]=n%3!=0;ui.edit.v[SAVE]=n%3!=1;
        ui.edit.after.corner=n%4;ui.edit.after.show=TRUE;ui.edit.after.clear=n%2;
        ui.edit.after.interval=n%2?300:15;ui.edit.v[CAPTURE_SOUND]=n%2;
        ui.edit.after.width=n%2?360:240;ui.edit.after.seconds=n%2?10:3;
        moveItems();CHECK(!parityLayout(log));WCHAR summary[144];outputSummary(&ui.edit,summary,TRUE);
        CHECK(!wcscmp(summary,deliveryLabel(&ui.edit))&&summary[0]);if(n<4)preview(1090+n);
    }
    ui.edit=formBaseline;changePage(10);videoDetails=FALSE;
    fprintf(log,"S06-07: 12 area combinations, 3 destinations x 4 corners, lifetime/sound/copy OK\n");
    WCHAR spec[160],tracks[192],profile[160],stamp[40];
    for(int mask=0;mask<4;mask++)for(int pointer=0;pointer<3;pointer++)for(int gif=0;gif<2;gif++){
        ui.edit.v[CURSOR]=mask&1;
        VideoPrefs *v=&ui.edit.video;
        videoSelect(v,0,mask%3);videoSelect(v,1,mask%3);
        videoChange(v,VID_POINTER,pointer);videoChange(v,VID_HEVC,mask&1);
        videoChange(v,VID_BITRATE,mask%2?10:0);videoChange(v,VID_MIC,mask&1);videoChange(v,VID_SOUND,!!(mask&2));
        VideoSummary input=nextRecording(&ui.edit,gif);
        CHECK(input.cursor==(pointer==1||(!pointer&&(mask&1))));
        videoDescription(&input,spec,tracks,profile);
        LPCWSTR expected=gif||!mask?workspaceWord(WS_SILENT):mask==1?workspaceWord(WS_MIC):mask==2?workspaceWord(WS_SYSTEM):recordWord(VW_BOTH);
        CHECK(wcsstr(tracks,expected)&&wcsstr(spec,gif?L"GIF":mask&1?L"HEVC":L"H.264"));
        if(!gif)CHECK(mask%2?wcsstr(spec,L"10 ")&&!wcsstr(spec,L"CRF"):wcsstr(spec,L"CRF")!=NULL);
        CHECK(wcsstr(tracks,input.cursor?workspaceWord(WS_CURSOR):recordWord(VW_HIDDEN)));
    }
    VideoPrefs beforeToggle=ui.edit.video;
    for(int tab=0;tab<3;tab++){
        videoAction(mainWnd,VIDEO_MP4_TAB+tab);
        CHECK(videoDetails&&videoTab==tab&&!parityLayout(log));preview(1100+tab);
        videoAction(mainWnd,VIDEO_MP4_TAB+tab);CHECK(!videoDetails&&!memcmp(&ui.edit.video,&beforeToggle,sizeof(beforeToggle)));
    }
    showSearchHit(mainWnd,(SearchHit){.page=10,.id=VIDEO_ID+VID_GIF_FPS});
    CHECK(videoTab==1&&videoDetails&&(GetWindowLongW(GetDlgItem(mainWnd,VIDEO_ID+VID_GIF_FPS),GWL_STYLE)&WS_VISIBLE));
    videoChange(&ui.edit.video,VID_GIF_FPS,25);requestSave();CHECK(saveChanged());readPrefs();
    CHECK(videoValue(&cfg.video,VID_GIF_FPS)==25);
    cfg.clickRings=TRUE;rec.panel=owner;rec.state=REC_LIVE;rec.area=(RECT){-1024,378,0,1146};recSnapshot();
    rec.began=GetTickCount64();rec.elapsed=59999;
    CHECK(recTimeAt(rec.began)==59999&&recTimeAt(rec.began+1)==60000);
    recordingClock(59,stamp);CHECK(!wcscmp(stamp,L"00:00:59"));recordingClock(60,stamp);CHECK(!wcscmp(stamp,L"00:01:00"));
    recordingClock(3600,stamp);CHECK(!wcscmp(stamp,L"01:00:00"));
    rec.elapsed=3600500;rec.paused=TRUE;
    CHECK(recTimeAt(rec.began+85000)==3600500);
    VideoSummary running={0};CHECK(liveRecordingPrefs(&running)&&running.clicks);
    showNative(0);CHECK(ui.tab==RECORD_PAGE&&workspace.live&&!parityLayout(log)&&workspaceEnabled(WP_PAUSE));preview(1104);
    changePage(10);ui.edit.clickRings=FALSE;videoChange(&ui.edit.video,VID_HEVC,!videoValue(&running.options,VID_HEVC));
    videoChange(&ui.edit.video,VID_BITRATE,0);videoChange(&ui.edit.video,VID_MIC,0);videoChange(&ui.edit.video,VID_SOUND,0);
    requestSave();CHECK(saveChanged());VideoSummary sameRecording={0};
    CHECK(liveRecordingPrefs(&sameRecording)&&sameRecording.clicks&&!memcmp(&sameRecording.options,&running.options,sizeof(running.options)));
    preview(1105);
    rec.gif=TRUE;rec.paused=FALSE;showNative(0);CHECK(!workspaceEnabled(WP_PAUSE)&&!(GetWindowLongW(GetDlgItem(mainWnd,WP_PAUSE),GWL_STYLE)&WS_VISIBLE));
    CHECK(workspaceEnabled(WP_STOP)&&!parityLayout(log));preview(1106);
    rec.state=REC_SAVING;workspaceUpdate();CHECK(!workspaceEnabled(WP_CANCEL)&&!workspaceEnabled(WP_STOP)&&!parityLayout(log));
    rec.state=REC_WAIT;workspaceUpdate();CHECK(workspaceEnabled(WP_CANCEL)&&!workspaceEnabled(WP_STOP)&&!parityLayout(log));
    ZeroMemory(&rec,sizeof(rec));workspaceUpdate();CHECK(!workspace.live&&!liveRecordingPrefs(&sameRecording));
    cfg=ui.edit=formBaseline;videoDetails=FALSE;videoTab=0;
    fprintf(log,"V01-02 V04 V08-09 S10: profile matrix, single clock, frozen active settings, MP4/GIF UI and restore OK\n");
    SetWindowPos(mainWnd,NULL,0,0,u(1040),u(808),SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOMOVE);
    changePage(CAPTURE_PAGE);
    ShowWindow(mainWnd,SW_SHOWNOACTIVATE);
    priorWindow=windowRef(mainWnd);CHECK(resolveWindow(priorWindow)==mainWnd);
    dispatched=rawActions;workspaceAction(WP_WINDOW);CHECK(rawActions==dispatched+1&&captureTarget==mainWnd);
    priorWindow.process++;CHECK(!resolveWindow(priorWindow));workspaceAction(WP_WINDOW);CHECK(rawActions==dispatched+1);
    priorWindow=windowRef(mainWnd);priorWindow.thread++;commandDispatch(SY_WINDOW);CHECK(rawActions==dispatched+1);
    priorWindow=windowRef(mainWnd);ShowWindow(mainWnd,SW_HIDE);CHECK(!resolveWindow(priorWindow));priorWindow=(WindowRef){0};
    int side=ui.edit.side,oldRail=ui.rail;
    commandDispatch(COMMAND_THEME);CHECK(ui.edit.side!=side);
    commandDispatch(COMMAND_THEME);CHECK(side==ui.edit.side);
    action(mainWnd,SIDEBAR_FOLD);CHECK(oldRail!=ui.rail);
    showSearchHit(mainWnd,(SearchHit){.page=10,.id=VIDEO_ID+VID_HEVC});
    CHECK(ui.tab==10&&videoDetails&&videoTab==2&&markerFor(ui.tab)==railButtonY(PAGE+10));
    goHistory(-1);CHECK(ui.tab==CAPTURE_PAGE&&markerFor(ui.tab)==railButtonY(101));
    action(mainWnd,SIDEBAR_FOLD);CHECK(oldRail==ui.rail);
    changePage(12);generalDetails=transferDetails=TRUE;moveItems();preview(1110);CHECK(!parityLayout(log));
    testHighContrast=TRUE;styleUI();moveItems();
    CHECK(ui.contrast&&ui.fg==GetSysColor(COLOR_WINDOWTEXT)&&ui.bg==GetSysColor(COLOR_WINDOW)&&ui.edge==ui.fg&&ui.ink==ui.fg);
    for(int n=0;n<6;n++){
        int tabs[]={1,3,10,12,CAPTURE_PAGE,RECORD_PAGE};changePage(tabs[n]);moveItems();
        CHECK(!parityLayout(log));preview(1111+n);
    }
    testHighContrast=FALSE;styleUI();moveItems();
    fprintf(log,"H11 N04 N09: high contrast, stale/hidden target declined, compact sidebar, theme and history OK\n");
    changePage(1);ui.edit.lensZoom=24;
    for(int i=0;i<7;i++){action(mainWnd,LENS_ZOOM);CHECK(saveChanged());readPrefs();CHECK(cfg.lensZoom==loupeSteps[i]);}
    CHECK(loupeStep(11,0,0)==8&&loupeStep(6,-1,0)==6&&loupeStep(24,1,0)==24);
    fprintf(log,"C03: all 7 loupe values survive reload; invalid value uses 8x\n");
    // More checks below.
    CHECK(!errors);
    DestroyWindow(mainWnd);DestroyWindow(owner);
    fprintf(log,"All tests passed\n");fclose(log);return 0;
}
#undef CHECK
