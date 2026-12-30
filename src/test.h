// Test mode neither registers hotkeys nor launches capture commands.
static void measure(FILE *f,const char *state){
   Stats s={0};HANDLE p=GetCurrentProcess();
   if(!K32GetProcessMemoryInfo(p,&s,sizeof(s)))errors++;
   fprintf(f,"%-12s %.3f %.3f %.3f %lu %lu\n",state,s.privatews/1048576.,s.commit/1048576.,s.ws/1048576.,GetGuiResources(p,GR_GDIOBJECTS),GetGuiResources(p,GR_USEROBJECTS));
   fflush(f);
}
static void previewPixels(int n,const DWORD *pixels,int stride,RECT crop){
    #if defined(GALLERY_CHECK) || defined(PARITY_CHECK)
    WCHAR images[1024],id[24];
    if(GetEnvironmentVariableW(L"SHAREY_TEST_IMAGES",images,1024)>0){
        StringCchPrintfW(id,24,L",%d,",n);
        if(!wcsstr(images,id))return;
    }
    if(GetEnvironmentVariableW(L"SHAREY_SKIP_BMP",NULL,0))return;
    #endif
    if(!testing||!pixels||IsRectEmpty(&crop))return;
    int width=crop.right-crop.left,height=crop.bottom-crop.top;
    BITMAPINFOHEADER info={.biSize=sizeof(info),.biWidth=width,.biHeight=-height,.biBitCount=32,.biPlanes=1};
    BITMAPFILEHEADER head={0};head.bfType=0x4d42;head.bfOffBits=sizeof(head)+sizeof(info);
    head.bfSize=head.bfOffBits+4*width*height;
    char name[48];snprintf(name,48,"native-%d.bmp",n);FILE *f=fopen(name,"wb");
    if(f){
        fwrite(&head,sizeof(head),1,f);fwrite(&info,sizeof(info),1,f);
        for(int y=crop.top;y<crop.bottom;y++)fwrite(pixels+y*stride+crop.left,4,width,f);
        fclose(f);
    }
}
static void preview(int n){
    RECT r;GetClientRect(mainWnd,&r);int width=r.right,height=r.bottom;
    BITMAPINFO bi={0};BITMAPINFOHEADER *info=&bi.bmiHeader;info->biSize=sizeof(*info);info->biWidth=width;info->biHeight=-height;
    info->biBitCount=32;info->biPlanes=1;
    void *bits=NULL;HDC dc=CreateCompatibleDC(NULL);
    HBITMAP bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,NULL,0);
    HGDIOBJ old=SelectObject(dc,bmp);
    paintMain(mainWnd,dc);
    for(int i=0;i<ui.n;i++){
       Item a=ui.items[i];if(!(GetWindowLongPtrW(a.w,GWL_STYLE)&WS_VISIBLE))continue;
       RECT rr;GetWindowRect(a.w,&rr);MapWindowPoints(NULL,mainWnd,(POINT*)&rr,2);
       int saved=SaveDC(dc);SetViewportOrgEx(dc,rr.left,rr.top,NULL);
       IntersectClipRect(dc,0,0,rr.right-rr.left,rr.bottom-rr.top);
       WCHAR kind[24];GetClassNameW(a.w,kind,24);
       SendMessageW(a.w,!lstrcmpiW(kind,L"Edit")?WM_PRINTCLIENT:WM_PRINT,(WPARAM)dc,PRF_CLIENT|PRF_NONCLIENT|PRF_CHILDREN|PRF_ERASEBKGND);
       RestoreDC(dc,saved);
    }
    GdiFlush();
    previewPixels(n,bits,width,r);
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}
// Probe registers and immediately releases defaults, without a message loop or capture.
static int keyProbe(void){
    cfg.v[KEYS]=1;
    for(int i=0;i<KEY_COUNT;i++)setKeyValue(&cfg,i,keyDefault(i));
    testing=FALSE;
    syncKeys();
    unsigned busy=keyConflicts();
    releaseKeys();
    testing=TRUE;
    return (int)busy;
}
static int testSession(HWND w){
    if(!testing)return 50;
    FILE *log=fopen("session-bench.log","w");if(!log)return 51;
    cfg.v[QUICK]=1;cfg.v[FRAME_RATIO]=0;cfg.v[EXPORT_SCALE]=100;
    DWORD prior=0;
    for(testStep=1;testStep<=25;testStep++){
        testStart=testMicros();testReady=0;
        if(!beginSession(w,getItem(109),NULL))return 52;
        if(prior&&shot.pid!=prior)return 53;
        prior=shot.pid;
        while(shot.busy&&testMicros()-testStart<12000000){
            DWORD event=MsgWaitForMultipleObjectsEx(1,&worker,200,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            if(event==WAIT_OBJECT_0||event==WAIT_FAILED)return 54;
            MSG msg;while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        }
        Stats s={0};K32GetProcessMemoryInfo(worker,&s,sizeof(s));
        fprintf(log,"pass=%d frame_us=%llu done_us=%llu state=%ld private=%.1f\n",testStep,testReady,testMicros()-testStart,shot.ctl->phase,s.privatews/1048576.0);
        fflush(log);
        if(shot.busy||shot.pixels||shot.bgra||!testReady||errors)return 55;
        if(shot.ctl->phase!=(testStep==4?CANCELLED:CROPPED))return 56;
    }
    ULONGLONG idle=GetTickCount64();
    if(WaitForSingleObject(worker,600)==WAIT_TIMEOUT){
        Stats idleStats={0};K32GetProcessMemoryInfo(worker,&idleStats,sizeof(idleStats));
        fprintf(log,"retained=%.2f peakWS=%.2f\n",idleStats.privatews/1048576.,idleStats.peakws/1048576.);
        fflush(log);
    }
    if(WaitForSingleObject(worker,24000)!=WAIT_OBJECT_0)return 57;
    DWORD status=1;GetExitCodeProcess(worker,&status);
    fprintf(log,"idle exit=%lu after %llu ms\n",status,GetTickCount64()-idle);fclose(log);freeSession();
    return status?58:0;
}
static int testSimple(HWND w){
    if(!testing)return 111;
    FILE *log=fopen("simple-test.log","w");if(!log)return 112;
    cfg.v[QUICK]=1;
    cfg.v[FRAME_RATIO]=0;
    DWORD prior=0;
    measure(log,"native-start");
    fprintf(log,"frame size %d x %d\n",GetSystemMetrics(SM_CXVIRTUALSCREEN),GetSystemMetrics(SM_CYVIRTUALSCREEN));
    cfg.v[EXPORT_SCALE]=100;
    for(int k=1;k<=14;k++){
        cfg.fillOnly=k>=10;cfg.raised=k>=7;cfg.v[FRAME_BUTTONS]=3;cfg.v[RADIUS]=k==9?20:8;
        cfg.v[MODE]=k==8?1:2;pixelStep=cfg.v[PIXEL_STEP]=k==9?3:0;
        testFramePass=k;testStep=k>=6?1:k%2?3:4;
        testStart=testMicros();testReady=0;
        if(!beginSession(w,getItem(109),NULL)||!shot.decision)return 113;
        if(prior&&prior!=shot.pid)return 114;
        prior=shot.pid;
        while(shot.busy&&testMicros()-testStart<10000000){
            DWORD event=MsgWaitForMultipleObjectsEx(1,&worker,120,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            if(event==WAIT_OBJECT_0||event==WAIT_FAILED)return 115;
            MSG msg;while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        }
        if(shot.busy||shot.pixels||shot.bgra||!testReady||errors)return 116;
        if(shot.ctl->phase!=(testStep==1?CROPPED:testStep==3?CROPPED:CANCELLED))return 117;
        if(ed.scale||scaleVisible()||cfg.v[EXPORT_SCALE]!=100)return 118;
        if(k>8&&shot.ctl->percent!=scaleSteps[k-9])return 118;
        if(k>=6)fprintf(log,"UI active=%.2f MiB, render_us=%llu\n",testActiveWS,testRender);
        measure(log,"native-end");
        Stats stats={0};K32GetProcessMemoryInfo(worker,&stats,sizeof(stats));
        fprintf(log,"pass=%d test=%d frame_us=%llu private=%.2f MiB\n",k,testStep,testReady,stats.privatews/1048576.);
        fflush(log);
    }
    HANDLE proc=NULL;
    if(!DuplicateHandle(GetCurrentProcess(),worker,GetCurrentProcess(),&proc,0,FALSE,DUPLICATE_SAME_ACCESS))return 119;
    quitIdle();DWORD result=WaitForSingleObject(proc,5000),code=999;
    GetExitCodeProcess(proc,&code);CloseHandle(proc);
    fprintf(log,"Auto capture, Enter, extended Enter, cancel, frame reuse, native arrow, ellipse, lasso and all export sizes passed\n");
    fprintf(log,"idle exit=%lu\n",code);fclose(log);
    return result==WAIT_OBJECT_0&&!code?0:120;
}
static int testVisibleProfile(HWND w){
    // A fully transparent HWND gives us real Win32 visibility and lifetime
    // checks, without ever showing the user's desktop or application windows.
    if(!testing)return 71;
    showNative(7);if(!mainWnd)return 72;
    HWND same=mainWnd;
    ShowWindow(same,SW_SHOWNOACTIVATE);
    RECT before;GetWindowRect(same,&before);
    cfg.v[QUICK]=1;cfg.v[FRAME_RATIO]=0;cfg.v[EXPORT_SCALE]=100;
    FILE *log=fopen("profile-lifecycle.log","w");if(!log)return 73;
    for(testStep=1;testStep<=2;testStep++){
        if(!beginSession(w,getItem(109),same))return 74;
        testStart=testMicros();
        do{
            if(!IsWindowVisible(same)||mainWnd!=same||ui.tab!=7||IsIconic(same))return 75;
            DWORD event=MsgWaitForMultipleObjectsEx(1,&worker,70,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            if(event==WAIT_FAILED||event==WAIT_OBJECT_0)return 76;
            MSG msg;while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        }while(shot.busy&&testMicros()-testStart<9000000);
        RECT after;GetWindowRect(same,&after);
        fprintf(log,"busy=%d visible=%d unchanged=%d tab=%d errors=%d [%ld,%ld - %ld,%ld] -> [%ld,%ld - %ld,%ld]\n",
            !!shot.busy,!!IsWindowVisible(same),mainWnd==same,ui.tab,errors,
            before.left,before.top,before.right,before.bottom,after.left,after.top,after.right,after.bottom);
        fflush(log);
        if(shot.busy||!IsWindowVisible(same)||!EqualRect(&before,&after)||mainWnd!=same||ui.tab!=7||errors)return 77;
        fprintf(log,"step %d: visible and stable, tab=7, pid=%lu\n",testStep,shot.pid);fflush(log);
    }
    // Mirror CaptureSession.AutoWait for the two requests above. Explicit
    // values are seconds. Zero (including a missing setting) is automatic.
    DWORD seconds=GetPrivateProfileIntW(L"Lite",L"WarmSeconds",0,L".\\engine-test\\settings.ini");
    if(!seconds||seconds>20){
        MEMORYSTATUSEX memory={.dwLength=sizeof(memory)};
        seconds=!GlobalMemoryStatusEx(&memory)?3:memory.dwMemoryLoad>86?1:8;
    }
    ULONGLONG start=GetTickCount64();
    DWORD sample=seconds==1?500:1500;
    if(WaitForSingleObject(worker,sample)!=WAIT_TIMEOUT)return 78;
    Stats counts={0};
    if(!K32GetProcessMemoryInfo(worker,&counts,sizeof(counts)))return 79;
    fprintf(log,"%lums after capture: private=%.2f MiB\n",sample,counts.privatews/1048576.);
    if(WaitForSingleObject(worker,seconds*1000+1200)!=WAIT_OBJECT_0)return 80;
    DWORD status=1;GetExitCodeProcess(worker,&status);
    ULONGLONG elapsed=GetTickCount64()-start;
    fprintf(log,"expected %lu seconds, actual %llu ms, process exited with %lu\n",seconds,elapsed,status);
    fclose(log);freeSession();
    if(status||elapsed+300<seconds*1000||elapsed>seconds*1000+1200||mainWnd!=same||!IsWindowVisible(same)||ui.tab!=7)return 81;
    DestroyWindow(same);return 0;
}
static int runTest(HWND w,BOOL withTray,BOOL images){
    FILE *f=fopen("tray-test.log","w");if(!f)return 7;
    fprintf(f,"phase private-resident-MiB private-commit-MiB total-resident-MiB GDI USER\n");
    if(withTray){
        if(!addIcon())return 9;
        NOTIFYICONIDENTIFIER ii={0};ii.cbSize=sizeof(ii);ii.hWnd=w;ii.uID=1;RECT bounds={0};
        Sleep(750);if(FAILED(Shell_NotifyIconGetRect(&ii,&bounds)))return 11;
    }
    measure(f,"start");
    if(!keySelfTest())return 24;
    for(int j=0;j<KEY_COUNT;j++){
        setKeyValue(&cfg,j,keyDefault(j));
    }
    cfg.v[KEYS]=1;syncKeys();
    for(int j=0;j<KEY_COUNT;j++){int val=boundKeys[j];SendMessageW(w,WM_HOTKEY,KEY_ID+j,MAKELPARAM(val>>8,val&255));}
    if(rawActions!=KEY_COUNT)return 33;rawActions=0;
    fprintf(f,"keys=8 conflict=isolated reassignment=ok\n");
    POINT pt={0};setup(pt);HMENU m=makeMenu();
    if(!checkMenu(m))return 8;
    DestroyMenu(m);releaseStyle();
    SendMessageW(w,EVENT,0,WM_LBUTTONUP);
    SendMessageW(w,EVENT,0,NIN_SELECT);
    if(!pending||mainWnd)return 12;
    SendMessageW(w,EVENT,0,WM_LBUTTONDBLCLK);SendMessageW(w,EVENT,0,WM_LBUTTONUP);
    SendMessageW(w,EVENT,0,NIN_SELECT);SendMessageW(w,WM_TIMER,CLICK,0);
    if(pending||!mainWnd||rawActions||ui.tab!=0)return 13;
    HWND same=mainWnd;
    MSG esc={0};esc.hwnd=mainWnd;esc.message=WM_KEYDOWN;esc.wParam=VK_ESCAPE;
    if(!navMessage(&esc)||same!=mainWnd||!IsWindow(same))return 40;
    changePage(1);action(mainWnd,IDCANCEL);
    if(!navMessage(&esc)||same!=mainWnd||ui.tab!=1)return 41;
    ShowWindow(mainWnd,SW_SHOWNOACTIVATE);
    RECT initial,after;GetWindowRect(same,&initial);
    if(!isTarget(same))return 42;
    menuTarget=same;
    for(int cmd=109;cmd<=111;cmd++){
        runItem(w,(UINT)cmd);
        GetWindowRect(same,&after);
        if(captureTarget!=same||!IsWindowVisible(same)||ui.tab!=1||same!=mainWnd||!EqualRect(&initial,&after))return 43;
        endCapture();
        if(!IsWindowVisible(same)||same!=mainWnd||ui.tab!=1)return 44;
    }
    menuTarget=NULL;rawActions=0;
    ShowWindow(mainWnd,SW_HIDE);
    ui.count=0;changePage(0);
    fprintf(f,"escape=stay region+monitor+window=remain-visible tab+position=unchanged\n");
    measure(f,"main");
    if(images){ShowWindow(mainWnd,SW_SHOWNOACTIVATE);UpdateWindow(mainWnd);}
    action(mainWnd,PAGE+7);action(mainWnd,PAGE+4);
    if(ui.tab!=4||ui.pos!=2)return 25;
    SendMessageW(GetDlgItem(mainWnd,PAGE+2),WM_XBUTTONUP,MAKEWPARAM(0,XBUTTON1),0);
    if(ui.tab!=7)return 26;
    SendMessageW(mainWnd,WM_XBUTTONUP,MAKEWPARAM(0,XBUTTON2),0);
    if(ui.tab!=4)return 27;
    SendMessageW(mainWnd,WM_APPCOMMAND,0,MAKELPARAM(0,APPCOMMAND_BROWSER_BACKWARD));
    if(ui.tab!=7)return 28;
    action(mainWnd,PAGE+2);
    goHistory(1);
    if(ui.tab!=2||ui.count!=3)return 29;
    for(int i=0;i<70;i++)changePage(1+i%7);
    if(ui.pos!=47||ui.count!=48)return 30;
    fprintf(f,"mouse=back+forward branch=ok nav=48\n");
    changePage(10);videoAction(mainWnd,VIDEO_ADV_TAB);
    if(videoTab!=2||!GetDlgItem(mainWnd,VIDEO_RECOVER))return 240;
    int vx,vy,vw,vh;
    for(int k=VID_HEVC;k<VID_COUNT;k++)
        if(!videoPlace(VIDEO_ID+k,&vx,&vy,&vw,&vh)||!GetDlgItem(mainWnd,VIDEO_ID+k))return 241;
    if(videoPlace(VIDEO_ID+VID_MP4_FPS,&vx,&vy,&vw,&vh))return 242;
    videoAction(mainWnd,VIDEO_MP4_TAB);
    if(!videoPlace(VIDEO_ID+VID_MIC,&vx,&vy,&vw,&vh)||videoPlace(VIDEO_ID+VID_HEVC,&vx,&vy,&vw,&vh))return 243;
    fprintf(f,"MP4 codec, rate, audio and recovery controls OK\n");
    if(images){
        changePage(9);
        RECT mode[3],bounds;GetWindowRect(mainWnd,&bounds);
        for(int k=0;k<3;k++)GetWindowRect(GetDlgItem(mainWnd,MODEBTN+k),mode+k);
        const int targets[]={11,7,9};
        for(int k=0;k<3;k++){
            changePage(LOOK_THEMES);UpdateWindow(mainWnd);
            RECT now;GetWindowRect(mainWnd,&now);
            if(!IsWindowVisible(mainWnd)||!EqualRect(&bounds,&now)||ui.crumb.count!=3)return 192;
            GetWindowRect(GetDlgItem(mainWnd,MODEBTN+k),&now);
            if(!EqualRect(&mode[k],&now))return 193;
            RECT r=ui.crumb.area[k];LPARAM point=MAKELPARAM((r.left+r.right)/2,(r.top+r.bottom)/2);
            SendMessageW(mainWnd,WM_LBUTTONDOWN,MK_LBUTTON,point);
            SendMessageW(mainWnd,WM_LBUTTONUP,0,point);
            if(ui.tab!=targets[k]||(!k&&!atSettingsRoot()))return 194;
        }
        fprintf(f,"breadcrumbs=3 links, fixed window and mode selector OK\n");
    }
    for(int i=0;i<8;i++){
        changePage(i);
        if(images&&i==0&&al){
            for(int j=0;j<200&&!al->indexed;j++){Sleep(5);alAccept();}
            if(!al->indexed||al->w->prefs.damaged)return 213;
            UpdateWindow(mainWnd);preview(i);
            if(!al->months){
                BOOL capture=FALSE;
                for(int j=0;j<al->hitCount;j++)if(al->hits[j].id==AH_CAPTURE)capture=TRUE;
                if(!capture)return 214;
                fprintf(f,"clean profile, empty gallery and capture action OK\n");
            }
        }else if(images){UpdateWindow(mainWnd);preview(i);}
    }
    runItem(w,106);
    if(ui.tab!=7||!GetDlgItem(mainWnd,OPT+HDR))return 14;
    if(!applyPrefs(mainWnd))return 15;
    changePage(1);
    if(!regionAdvanced)action(mainWnd,REGION_ADVANCED);
    int initialWait=ui.edit.v[WARM_SECONDS],warm=ui.edit.v[KEEP_WARM];
    ui.edit.v[KEEP_WARM]=1;ui.edit.v[WARM_SECONDS]=5;requestSave();readPrefs();
    if(cfg.v[WARM_SECONDS]!=5)return 66;
    action(mainWnd,OPT+KEEP_WARM);
    if(cfg.v[KEEP_WARM]||(GetWindowLongPtrW(GetDlgItem(mainWnd,OPT+WARM_SECONDS),GWL_STYLE)&WS_VISIBLE))return 67;
    action(mainWnd,OPT+KEEP_WARM);
    if(!cfg.v[KEEP_WARM]||!(GetWindowLongPtrW(GetDlgItem(mainWnd,OPT+WARM_SECONDS),GWL_STYLE)&WS_VISIBLE))return 68;
    ui.edit.v[KEEP_WARM]=warm;ui.edit.v[WARM_SECONDS]=initialWait;requestSave();
    fprintf(f,"warm timeout persisted, disable + enable ok\n");
    if(images){
        if(!testing)return 160;
        action(mainWnd,PAGE+13);
        WCHAR version[96];aboutVersion(version);
        if(ui.tab!=13||ui.edit.rail.order[railIndex(ui.tab)]!=13||!wcsstr(version,ui.version+1)||
           lstrcmpW(aboutTelegram,L"https://t.me/bodr1ng"))return 181;
        if(!GetDlgItem(mainWnd,ABOUT_AUTHOR)||!GetDlgItem(mainWnd,ABOUT_LICENSES)||!GetDlgItem(mainWnd,ABOUT_FOLDER))return 182;
        preview(713);
        Settings priorStyle=ui.edit;
        changePage(LOOK_SHAPE);action(mainWnd,FLAT_BUTTON);preview(715);
        action(mainWnd,RAISED_BUTTON);preview(716);
        action(mainWnd,FILL_SELECTION);if(!ui.edit.fillOnly||!cfg.fillOnly)return 223;preview(719);
        action(mainWnd,FILL_SELECTION);if(ui.edit.fillOnly||cfg.fillOnly)return 224;
        action(mainWnd,ROUND_WINDOW);readPrefs();
        if(!cfg.raised||cfg.roundWindow==priorStyle.roundWindow||cornerPreference(TRUE,TRUE)!=1||cornerPreference(TRUE,FALSE)!=2||cornerPreference(FALSE,FALSE)!=1)return 219;
        action(mainWnd,ROUND_WINDOW);action(mainWnd,SHAPE+2);ui.edit.v[PIXEL_STEP]=3;styleUI();repaint();preview(717);
        if(ui.cornerPref!=cornerPreference(ui.edit.roundWindow,FALSE))return 220;
        SendMessageW(mainWnd,WM_SIZE,SIZE_MAXIMIZED,0);
        if(ui.cornerPref!=1)return 221;
        SendMessageW(mainWnd,WM_SIZE,SIZE_RESTORED,0);
        if(ui.cornerPref!=cornerPreference(ui.edit.roundWindow,FALSE))return 222;
        ui.edit.v[MODE]=1;ui.edit.v[PIXEL_STEP]=0;styleUI();repaint();preview(718);
        ui.edit=priorStyle;styleUI();requestSave();changePage(13);
        changePage(11);SetDlgItemTextW(mainWnd,FIND_EDIT,L"bodr1ng");
        if(!searchPage.n||searchPage.hits[0].page!=13)return 183;
        action(mainWnd,FIND_EDIT);if(ui.tab!=13)return 184;
        goHistory(-1);if(ui.tab!=11)return 185;
        goHistory(1);if(ui.tab!=13)return 186;
        changePage(7);action(mainWnd,PK_FONTS);
        if(ui.tab!=LOOK_FONTS||railPage(ui.tab)!=7)return 199;
        for(int role=0;role<2;role++){
            ZeroMemory(optionList,sizeof(optionList));
            if(!(GetWindowLongPtrW(GetDlgItem(mainWnd,OPT+fontRoles[role]),GWL_STYLE)&WS_VISIBLE))return 200;
            if(pickOption(OPT+fontRoles[role]))return 187;
            int n=0;while(n<UI_OPTIONS&&optionList[n].title[0])n++;
            if(n<2||optionList[n-1].face!=IMPORT_FACE||lstrcmpW(optionList[n-1].title,ST(33)))return 188;
        }
        fprintf(f,"about version, search and history, last entry of both font lists OK\n");
        changePage(11);SetDlgItemTextW(mainWnd,FIND_EDIT,L"autostart");
        if(!searchPage.n||searchPage.hits[0].id!=GENERAL_ENABLED)return 161;
        action(mainWnd,FIND_EDIT);
        if(ui.tab!=12||generalTest.changes||generalCurrent.status!=START_OFF)return 162;
        if(!GetDlgItem(mainWnd,GENERAL_TIPS))return 210;
        BOOL tipsBefore=ui.edit.hideTips;action(mainWnd,GENERAL_TIPS);
        if(ui.edit.hideTips==tipsBefore||!saveChanged()||cfg.hideTips==tipsBefore)return 211;
        readPrefs();if(cfg.hideTips==tipsBefore)return 215;
        action(mainWnd,GENERAL_TIPS);if(!saveChanged()||cfg.hideTips!=tipsBefore)return 212;
        preview(714);
        action(mainWnd,GENERAL_ENABLED);
        if(generalCurrent.status!=START_CURRENT||generalCurrent.window)return 163;
        action(mainWnd,GENERAL_WINDOW);
        if(!generalCurrent.window||!wcsstr(generalCurrent.command,L" --page=0"))return 164;
        action(mainWnd,GENERAL_TRAY);
        if(generalCurrent.window||!wcsstr(generalCurrent.command,L" --tray"))return 165;
        action(mainWnd,GENERAL_ENABLED);
        if(generalCurrent.status!=START_OFF||generalTest.changes!=4)return 166;
        fprintf(f,"autostart: isolated registry search / enable / window / tray / disable ok\n");
        changePage(9);
        LOGFONTW fLabel={0},fSection={0};
        if(!GetObjectW(ui.label,sizeof(fLabel),&fLabel)||!GetObjectW(ui.heading,sizeof(fSection),&fSection))return 170;
        if((cfg.v[HEAD_FACE]==0||(cfg.v[HEAD_FACE]<0&&cfg.v[FACE_OPT]==0)||displayOnly(cfg.v[HEAD_FACE]))&&
           (fLabel.lfHeight!=-u(14)||fSection.lfHeight!=-u(15)))return 171;
        int savedStep=cfg.v[PIXEL_STEP],savedTint=cfg.v[ACCENT_TITLES];
        HWND scaleStep=GetDlgItem(mainWnd,PSLIDER);
        action(mainWnd,OPT+ACCENT_TITLES);
        changePage(11);SetDlgItemTextW(mainWnd,FIND_EDIT,L"pixel step");
        action(mainWnd,FIND_EDIT);
        if(ui.tab!=LOOK_SHAPE||!(GetWindowLongPtrW(scaleStep,GWL_STYLE)&WS_VISIBLE))return 201;
        SendMessageW(scaleStep,WM_KEYDOWN,VK_END,0);readPrefs();
        if(pixelStep!=6||cfg.v[PIXEL_STEP]!=6||cfg.v[ACCENT_TITLES]==savedTint)return 167;
        SendMessageW(scaleStep,WM_KEYDOWN,VK_HOME,0);
        if(pixelStep||cfg.v[PIXEL_STEP])return 168;
        for(int i=0;i<savedStep;i++)SendMessageW(scaleStep,WM_KEYDOWN,VK_RIGHT,0);
        changePage(9);action(mainWnd,OPT+ACCENT_TITLES);
        if(cfg.v[PIXEL_STEP]!=savedStep||cfg.v[ACCENT_TITLES]!=savedTint)return 169;
        fprintf(f,"pixel step + accent toggle keyboard and persistence ok\n");
        runItem(w,117);if(ui.tab!=10)return 151;
        changePage(11);
        SetDlgItemTextW(mainWnd,FIND_EDIT,L"GIF fps");
        if(!searchPage.n||searchPage.hits[0].id!=VIDEO_ID+VID_GIF_FPS)return 152;
        action(mainWnd,FIND_EDIT);
        if(ui.tab!=10||!videoTab)return 153;
        changePage(2);
        if(!hdrPage.scene)return 154;
        HWND compare=GetDlgItem(mainWnd,HDR_COMPARE);
        SendMessageW(compare,WM_KEYDOWN,VK_END,0);
        if(splitAt[0]!=100)return 155;
        SendMessageW(compare,WM_KEYDOWN,VK_HOME,0);
        if(splitAt[0])return 156;
        SendMessageW(compare,WM_KEYDOWN,VK_SPACE,0);
        if(splitAt[0]!=50||ui.modified)return 157;
        changePage(7);
        if(hdrPage.scene)return 158;
        HDC probe=GetDC(mainWnd);
        for(unsigned i=0;i<ARRAYSIZE(privateFiles);i++){
            int id=privateFiles[i].id;if(!privateFiles[i].file&&!FindResourceW(NULL,MAKEINTRESOURCEW(103),RT_RCDATA))continue;
            if(offeredFace(id,currentLanguage)&&!faceAvailable(probe,id)){ReleaseDC(mainWnd,probe);return 159;}
        }
        ReleaseDC(mainWnd,probe);releaseUnusedFonts(cfg.v[FACE_OPT],cfg.v[HEAD_FACE]);
        fprintf(f,"video search, HDR photo comparison, private font families ok\n");
    }
    changePage(7);
    if(GetDlgItem(mainWnd,371)||GetDlgItem(mainWnd,372))return 82;
    if(!colorSelfTest())return 60;
    if(images&&!previewColorDialog(L"native-color.bmp"))return 61;
    action(mainWnd,PK_SHAPE);
    if(ui.tab!=LOOK_SHAPE||railPage(ui.tab)!=7)return 202;
    for(int i=0;i<3;i++)if(!(GetWindowLongPtrW(GetDlgItem(mainWnd,SHAPE+i),GWL_STYLE)&WS_VISIBLE))return 203;
    action(mainWnd,SHAPE+1);
    if(buttonRadius(&cfg)!=0||radiusFor(32)!=0)return 62;
    action(mainWnd,SHAPE+2);
    if(buttonRadius(&cfg)!=20||radiusFor(32)!=16)return 63;
    HWND slider=GetDlgItem(mainWnd,RSLIDER),pixelSlider=GetDlgItem(mainWnd,PSLIDER);
    int originalPixel=ui.edit.v[PIXEL_STEP];
    {
        RECT r;GetWindowRect(slider,&r);
        LPARAM pt=MAKELPARAM((r.left+r.right)/2,(r.top+r.bottom)/2);
        if(!sliderWheel(MAKEWPARAM(0,-60),pt)||buttonRadius(&cfg)!=20)return 215;
        if(!sliderWheel(MAKEWPARAM(0,-60),pt)||buttonRadius(&cfg)!=19)return 216;
        SetDlgItemInt(mainWnd,RAD_VALUE,65,FALSE);
        MSG typed={.hwnd=GetDlgItem(mainWnd,RAD_VALUE),.message=WM_KEYDOWN,.wParam=VK_RETURN};
        if(!navMessage(&typed)||buttonRadius(&cfg)!=13||shapeIndex(&cfg)!=SHAPE_CUSTOM)return 217;
        SetDlgItemInt(mainWnd,RAD_VALUE,30,FALSE);typed.wParam=VK_ESCAPE;
        if(!navMessage(&typed)||GetDlgItemInt(mainWnd,RAD_VALUE,NULL,FALSE)!=65)return 218;
        action(mainWnd,SHAPE+2);
        if(GetDlgItemInt(mainWnd,RAD_VALUE,NULL,FALSE)!=100)return 219;
        fprintf(f,"strokes: high resolution wheel, manual percentage, cancel and round preset OK\n");
    }
    SendMessageW(pixelSlider,WM_KEYDOWN,originalPixel?VK_HOME:VK_END,0);readPrefs();
    if(shapeIndex(&cfg)!=SHAPE_ROUND||cfg.v[RADIUS]!=20||cfg.v[PIXEL_STEP]==originalPixel)return 207;
    SendMessageW(slider,WM_KEYDOWN,VK_LEFT,0);readPrefs();
    if(shapeIndex(&cfg)!=SHAPE_CUSTOM||cfg.savedRadius!=19||cfg.v[RADIUS]!=19)return 208;
    SendMessageW(pixelSlider,WM_KEYDOWN,VK_HOME,0);
    for(int j=0;j<originalPixel;j++)SendMessageW(pixelSlider,WM_KEYDOWN,VK_RIGHT,0);
    if(shapeIndex(&cfg)!=SHAPE_CUSTOM||cfg.v[RADIUS]!=19||cfg.savedRadius!=19)return 209;
    action(mainWnd,SHAPE+SHAPE_RECT);readPrefs();
    if(shapeIndex(&cfg)!=SHAPE_RECT||cfg.savedRadius!=19)return 210;
    action(mainWnd,SHAPE);readPrefs();
    if(shapeIndex(&cfg)!=SHAPE_CUSTOM||cfg.v[RADIUS]!=19)return 211;
    SendMessageW(slider,WM_KEYDOWN,VK_END,0);readPrefs();
    if(shapeIndex(&cfg)!=SHAPE_CUSTOM||cfg.v[RADIUS]!=20)return 212;
    SendMessageW(slider,WM_KEYDOWN,VK_HOME,0);readPrefs();
    if(shapeIndex(&cfg)!=SHAPE_CUSTOM||cfg.v[RADIUS]!=0)return 213;
    fprintf(f,"manual radius: round to custom, pixel independent, custom recall, endpoints and persistence OK\n");
    for(int j=0;j<14;j++)SendMessageW(slider,WM_KEYDOWN,VK_RIGHT,0);
    ui.edit.v[THEME]=9;themeChanged();requestSave();readPrefs();
    if(cfg.v[RADIUS]!=14||radiusFor(40)!=14)return 64;
    if(images){UpdateWindow(mainWnd);preview(8);}
    {
        Settings before=cfg;
        changePage(9);
        for(int n=0;n<ui.n;n++)
            if(GetWindowLongPtrW(ui.items[n].w,GWLP_USERDATA)!=n+1)return 190;
        action(mainWnd,MODEBTN+2);
        ui.edit.v[PAPER]=RGB(26,28,40);ui.edit.v[INK]=RGB(235,238,250);
        ui.edit.v[ACCENT_TITLES]=1;
        for(int id=ACCENT_FIRST;id<ACCENT_AUTO;id++){
            HWND c=GetDlgItem(mainWnd,id);
            if(!c||!(GetWindowLongPtrW(c,GWL_STYLE)&WS_VISIBLE))return 191;
            SendMessageW(c,BM_CLICK,0,0);
            if(cfg.v[ACCENT]!=(int)accentChoices[id-ACCENT_FIRST].dark)return 192;
        }
        action(mainWnd,ACCENT_FIRST+4);
        readPrefs();int dark=cfg.v[ACCENT];
        if(dark!=(int)accentChoices[4].dark)return 193;
        if(images){SetFocus(NULL);preview(58);}
        action(mainWnd,MODEBTN+1);action(mainWnd,ACCENT_FIRST+6);
        readPrefs();
        if(cfg.v[ACCENT]!=(int)accentChoices[6].light)return 194;
        if(images)preview(59);
        Settings imported={0};char look[LOOK_CAP];int len=lookEncode(&cfg,look,sizeof(look));
        if(!len||!lookDecode(look,len,&imported)||imported.v[ACCENT]!=cfg.v[ACCENT]||
           !imported.hasOther||imported.other[3]!=dark)return 195;
        // A preset can refer to the retired ID on either side, with independent overrides.
        imported.v[THEME]=imported.other[0]=LEGACY_GITHUB;
        len=lookEncode(&imported,look,sizeof(look));
        if(!len||!lookDecode(look,len,&imported))return 230;
        syncPaletteSide(&imported);
        if(imported.v[THEME]!=THEME_PRISM||imported.other[0]!=THEME_PRISM||
           imported.v[ACCENT]!=cfg.v[ACCENT]||imported.other[3]!=dark)return 231;
        imported.v[MODE]=2;syncPaletteSide(&imported);
        if(imported.v[THEME]!=THEME_PRISM||imported.v[ACCENT]!=dark||
           imported.v[PAPER]!=RGB(26,28,40)||imported.v[INK]!=RGB(235,238,250))return 232;
        if(memcmp(themes[LEGACY_GITHUB].c,themes[THEME_PRISM].c,sizeof(themes[THEME_PRISM].c)))return 233;
        fprintf(f,"Legacy palette migration and independent overrides OK\n");
        action(mainWnd,MODEBTN+2);
        if(cfg.v[ACCENT]!=dark)return 196;
        action(mainWnd,ACCENT_AUTO);readPrefs();
        if(cfg.v[ACCENT]!=meta[ACCENT].def||cfg.v[PAPER]!=RGB(26,28,40)||cfg.v[INK]!=RGB(235,238,250)||
           cfg.v[RADIUS]!=14||cfg.other[3]!=(int)accentChoices[6].light)return 197;
        // Palettes are local and side-specific. An appearance export must
        // include the active colour roles, never the names of saved palettes.
        Settings priorColors=ui.edit;
        ZeroMemory(&ui.edit.colors,sizeof(ui.edit.colors));
        SetDlgItemTextW(mainWnd,COLOR_NAME,L"   Цвет 1  ");
        action(mainWnd,COLOR_SAVE);readPrefs();
        if(lstrcmpW(cfg.colors.slot[0][0].name,L"Цвет 1")||cfg.colors.slot[1][0].name[0]||
           cfg.colors.slot[0][0].c[0]!=ui.bg||matchingSlot()!=0)return 223;
        COLORREF oldAccent=ui.accent;
        action(mainWnd,ACCENT_FIRST+1);
        if(matchingSlot()!=-1)return 224;
        action(mainWnd,COLOR_USE);
        if(ui.accent!=oldAccent||matchingSlot()!=0||!customPalette())return 225;
        action(mainWnd,MODEBTN+1);
        if(myColors()[0].name[0]||(GetWindowLongPtrW(GetDlgItem(mainWnd,COLOR_USE),GWL_STYLE)&WS_VISIBLE))return 226;
        action(mainWnd,COLOR_SAVE);readPrefs();
        if(!cfg.colors.slot[1][0].name[0]||!cfg.colors.slot[0][0].name[0])return 227;
        action(mainWnd,MODEBTN+2);
        if(matchingSlot()!=0)return 228;
        action(mainWnd,COLOR_RESTORE);
        if(customPalette()||!myColors()[0].name[0])return 229;
        ui.edit=priorColors;styleUI();requestSave();moveItems();
        fprintf(f,"custom palettes: save, read, apply, restore, isolated light and dark slots OK\n");
        action(mainWnd,OPEN_THEMES);
        if(ui.tab!=LOOK_THEMES||railPage(ui.tab)!=7)return 214;
        Settings untouched=ui.edit;
        HWND swatch=GetDlgItem(mainWnd,THEME_TILE+11);
        SendMessageW(swatch,WM_MOUSEMOVE,0,MAKELPARAM(5,5));
        if(images)preview(70);
        if(ui.hover!=THEME_TILE+11||memcmp(&untouched,&ui.edit,sizeof(untouched))||cfg.v[THEME]!=untouched.v[THEME])return 215;
        SendMessageW(swatch,WM_MOUSELEAVE,0,0);
        for(int side=0;side<2;side++){
            action(mainWnd,MODEBTN+(side?1:2));
            for(int j=0;j<THEME_COUNT;j++){
                int theme=themeAt(j,side);
                HWND tile=GetDlgItem(mainWnd,THEME_TILE+j);
                if(!tile||!(GetWindowLongPtrW(tile,GWL_STYLE)&WS_VISIBLE))return 216;
                for(int k=0;k<j;k++)if(!memcmp(themes[theme].c[side],themes[themeAt(k,side)].c[side],3*sizeof(COLORREF)))return 217;
                SendMessageW(tile,BM_CLICK,0,0);readPrefs();
                if(cfg.v[THEME]!=theme||ui.bg!=themes[theme].c[side][0])return 218;
                int size=lookEncode(&cfg,look,sizeof(look));
                if(!size||!lookDecode(look,size,&imported)||imported.v[THEME]!=theme)return 219;
            }
        }
        action(mainWnd,MODEBTN+2);
        if(cfg.v[THEME]!=themeAt(THEME_COUNT-1,FALSE))return 220;
        goHistory(-1);if(ui.tab!=9)return 221;
        changePage(11);SetDlgItemTextW(mainWnd,FIND_EDIT,L"Kanagawa");action(mainWnd,FIND_EDIT);
        if(ui.tab!=LOOK_THEMES)return 222;
        fprintf(f,"%d themes x 2 modes: distinct palettes, mouse preview, persistence, export, search and history OK\n",THEME_COUNT);
        ui.edit=before;styleUI();requestSave();changePage(7);
        fprintf(f,"quick accents: 8 swatches, two modes, save/load, export and independent reset OK\n");
    }
    changePage(LOOK_SHAPE);action(mainWnd,THEME_SHAPE);
    if(cfg.v[RADIUS]!=-1||shapeIndex(&cfg)!=SHAPE_THEME)return 65;
    changePage(7);
    action(mainWnd,RESETLOOK);
    fprintf(f,"shape=auto,0,20,14 persist=ok palette=ok\n");
    int initialLanguage=cfg.v[LANG_OPT];
    for(int lang=0;lang<LANG_COUNT;lang++){
        ui.edit.v[LANG_OPT]=lang;ui.edit.v[FACE_OPT]=lang==1?5:0;
        requestSave();readPrefs();
        WCHAR title[128];GetDlgItemTextW(mainWnd,PAGE+7,title,128);
        if(currentLanguage!=(unsigned)lang||cfg.v[LANG_OPT]!=lang||lstrcmpW(title,T(78)))return 83;
        GetDlgItemTextW(mainWnd,PAGE+13,title,128);if(lstrcmpW(title,aboutText(0)))return 189;
        GetDlgItemTextW(mainWnd,ACCENT_FIRST,title,128);if(lstrcmpW(title,accentChoices[0].name[lang]))return 198;
        GetPrivateProfileStringW(L"Lite",L"Language",L"",title,128,ini);
        if(lstrcmpW(title,languageTags[lang]))return 84;
        if(cfg.v[FACE_OPT]!=(lang==1?5:0))return 86;
        GetPrivateProfileStringW(L"Lite",L"InterfaceFont",L"",title,128,ini);
        if(lstrcmpW(title,appFaces[cfg.v[FACE_OPT]]))return 87;
        for(int i=0;i<MSG_COUNT;i++)if(!T(i))return 88;
        action(mainWnd,CAPSTYLE+lang%3);
        action(mainWnd,SHAPE+2);readPrefs();
        if(cfg.v[CAPTION_OPT]!=lang%3||cfg.v[RADIUS]!=20)return 89;
        if(images){ui.hover=CLOSEBTN;preview(10+lang);ui.hover=0;}
    }
    ui.edit.v[LANG_OPT]=initialLanguage;
    action(mainWnd,RESETLOOK);
    if(cfg.v[FACE_OPT]!=0||cfg.v[CAPTION_OPT]!=0)return 90;
    fprintf(f,"languages=6 ui+ini=ok face=ok caption=independent\n");
    changePage(6);
    SetDlgItemInt(mainWnd,OPT+EXPORT_SCALE,325,FALSE);
    ui.edit.v[EXPORT_FILTER]=1;
    action(mainWnd,OPT+SCALE_ALL);readPrefs();
    if(cfg.v[EXPORT_SCALE]!=325||cfg.v[EXPORT_FILTER]!=1||!cfg.v[SCALE_ALL])return 91;
    SetDlgItemInt(mainWnd,OPT+EXPORT_SCALE,100,FALSE);
    ui.edit.v[EXPORT_FILTER]=0;
    action(mainWnd,OPT+SCALE_ALL);
    changePage(7);action(mainWnd,PK_MORE);
    if(ui.tab!=8)return 92;
    action(mainWnd,RESET_TITLE);
    for(int kind=0;kind<=8;kind++){
        HWND style=GetDlgItem(mainWnd,CAPSTYLE+kind);
        if(!style||!(GetWindowLongPtrW(style,GWL_STYLE)&WS_VISIBLE))return 204;
        int saved=cfg.v[CAPTION_OPT];
        SendMessageW(style,WM_MOUSEMOVE,0,MAKELPARAM(6,6));
        if(images&&kind==3)preview(60);
        if(ui.hover!=CAPSTYLE+kind||cfg.v[CAPTION_OPT]!=saved||ui.edit.v[CAPTION_OPT]!=saved)return 205;
        SendMessageW(style,WM_MOUSELEAVE,0,0);
        SendMessageW(style,BM_CLICK,0,0);
        if(cfg.v[CAPTION_OPT]!=kind||cfg.v[HEAD_SIDE]!=(kind==3||kind==4)||(kind==7&&cfg.v[HEAD_HEIGHT]!=28))return 206;
        ui.edit.v[HEAD_HEIGHT]=kind==3?36:kind%2?28:54;
        ui.edit.v[HEAD_SIZE]=kind==3?16:kind%2?12:24;
        ui.edit.v[HEAD_CENTER]=kind!=2;
        ui.edit.v[SHOW_LOGO]=kind!=3;moveItems();requestSave();readPrefs();
        if(cfg.v[CAPTION_OPT]!=kind)return 93;
        HeadLayout bar=measureHeader();
        // The former logo command must not become a menu/hover target again.
        if(GetDlgItem(mainWnd,370))return 139;
        WCHAR actualTitle[80];GetWindowTextW(mainWnd,actualTitle,ARRAYSIZE(actualTitle));
        if(!ui.version[0]||!wcsstr(actualTitle,ui.version))return 140;
        if(ui.edit.v[SHOW_LOGO]){
            POINT mark={u(bar.logo+15),u(bar.height/2)};
            ClientToScreen(mainWnd,&mark);
            if(SendMessageW(mainWnd,WM_NCHITTEST,0,MAKELPARAM(mark.x,mark.y))!=HTCAPTION)return 141;
        }
        RECT closeRect={0};GetWindowRect(GetDlgItem(mainWnd,CLOSEBTN),&closeRect);
        MapWindowPoints(NULL,mainWnd,(POINT*)&closeRect,2);
        if(closeRect.left!=u(bar.base+headIndex(CLOSEBTN)*bar.width))return 94;
        if(kind==3&&images){
            UpdateWindow(mainWnd);preview(20);
            action(mainWnd,SHAPE+2);changePage(0);UpdateWindow(mainWnd);preview(21);
            changePage(8);
        }
    }
    action(mainWnd,OPT+SHOW_TITLE);
    if(GetWindowLongPtrW(GetDlgItem(mainWnd,OPT+HEAD_CENTER),GWL_STYLE)&WS_VISIBLE)return 95;
    action(mainWnd,RESET_TITLE);goHistory(-1);
    if(cfg.v[HEAD_HEIGHT]!=40||cfg.v[HEAD_SIDE]||!cfg.v[SHOW_TITLE])return 96;
    changePage(7);action(mainWnd,RESETLOOK);
    fprintf(f,"export scale + filters persisted, 9 title styles + version + draggable logo + reset ok\n");
    if(!lookSelfTest())return 105;
    // R restores only coordinates; no prior bitmap survives. Exercise review
    // on a fake session without moving a real cursor or putting data on screen.
    Session example={.width=1920,.height=1080,.left=-1920,.top=-100,.phase=PRESENTED};
    shot.ctl=&example;shot.quick=shot.haveFrame=TRUE;
    lastDesktop=frameDesktop();lastRegion=(RECT){10,20,110,85};
    if(!reviewFrame(mainWnd,'R',0)||!shot.review||shot.start.x!=10||shot.last.y!=85)return 106;
    example.left=0;shot.review=shot.down=FALSE;
    if(reviewFrame(mainWnd,'R',0))return 107;
    shot.ctl=NULL;shot.quick=shot.haveFrame=FALSE;SetRectEmpty(&lastRegion);
    if(!memoryInfo(mainWnd))return 97;
    changePage(3);
    Settings beforeProfile=cfg;
    if(cfg.lensZoom!=8||!cfg.lensGrid||!cfg.after.compact||cfg.after.doubleClick)return 244;
    action(mainWnd,SPACE_TEXT);
    SendDlgItemMessageW(mainWnd,REGION_DIM,WM_KEYDOWN,VK_END,0);
    SendDlgItemMessageW(mainWnd,REGION_DIM,WM_KEYDOWN,VK_LEFT,0);
    action(mainWnd,LENS_ZOOM);action(mainWnd,LENS_GRID);
    action(mainWnd,AFTER_COMPACT);setAfterValue(&ui.edit.after,AFTER_DOUBLE,3);
    requestSave();readPrefs();
    if(cfg.dimPercent!=89||!cfg.spaceText||cfg.lensZoom!=10||cfg.lensGrid||cfg.after.compact||cfg.after.doubleClick!=3)return 245;
    ui.edit=beforeProfile;requestSave();
    fprintf(f,"Loupe, grid, hover and double-click preferences OK\n");
    if(cfg.after.clear||cfg.after.show||cfg.after.interval!=30||cfg.after.width!=300||cfg.after.seconds!=5)return 231;
    action(mainWnd,AFTER_SHOW);
    if(!cfg.after.show||!(GetWindowLongPtrW(GetDlgItem(mainWnd,AFTER_SECONDS),GWL_STYLE)&WS_VISIBLE))return 232;
    setAfterValue(&ui.edit.after,AFTER_CLEAR,60);
    requestSave();readPrefs();
    if(!cfg.after.clear||cfg.after.interval!=60)return 233;
    if(images){preview(731);action(mainWnd,FAST_PNG);preview(733);action(mainWnd,FAST_PNG);}
    for(int id=AFTER_CORNER;id<=AFTER_DOUBLE;id++){
        ZeroMemory(optionList,sizeof(optionList));
        if(pickOption(id))return 234;
        int n=0;while(n<UI_OPTIONS&&optionList[n].title[0])n++;
        if(n!=(id==AFTER_CORNER?4:id==AFTER_WIDTH?11:id==AFTER_SECONDS?29:id==AFTER_DOUBLE?5:6))return 235;
    }
    defaultsCommit(mainWnd,3,AFTER_CLEAR);
    if(cfg.after.clear||!cfg.after.show||cfg.after.interval!=30)return 236;
    action(mainWnd,AFTER_SHOW);
    if(cfg.after.show||(GetWindowLongPtrW(GetDlgItem(mainWnd,AFTER_CORNER),GWL_STYLE)&WS_VISIBLE))return 237;
    fprintf(f,"preview, timeout, five menus, persistence and reset OK\n");
    ZeroMemory(ui.edit.preset,sizeof(ui.edit.preset));requestSave();
    action(mainWnd,PROFILE_USE+1);if(cfg.v[SAVE]||!cfg.v[COPY])return 98;
    action(mainWnd,PROFILE_STORE);readPrefs();
    if(!cfg.preset[0].custom)return 99;
    action(mainWnd,PROFILE_USE+2);if(!cfg.v[SAVE]||cfg.v[COPY]||cfg.v[FMT])return 100;
    action(mainWnd,PROFILE_USE);if(cfg.v[SAVE]||!cfg.v[COPY])return 101;
    ui.edit=beforeProfile;requestSave();
    action(mainWnd,OPT+HISTORY_ON);changePage(0);
    if(al||cfg.v[HISTORY_ON])return 102;
    action(mainWnd,OPT+HISTORY_ON);changePage(1);
    ui.edit.v[FRAME_RATIO]=3;
    ui.edit.v[WARM_SECONDS]=0;requestSave();moveItems();
    if(images){UpdateWindow(mainWnd);preview(22);changePage(3);UpdateWindow(mainWnd);preview(23);}
    POINT q=fitRatio((POINT){800,500},(POINT){-1,10},3);
    if(q.x!=0||q.y!=50)return 103;
    q=fitRatio((POINT){30,20},(POINT){800,950},1);if(q.x!=800||q.y!=790)return 104;
    ui.edit=beforeProfile;requestSave();moveItems();
    fprintf(f,"private memory probe, capture presets, history off, aspect ratios ok\n");
    int original=cfg.v[CAPTURE_SOUND];
    action(mainWnd,OPT+CAPTURE_SOUND);readPrefs();
    if(cfg.v[CAPTURE_SOUND]==original)return 31;
    action(mainWnd,OPT+CAPTURE_SOUND);
    if(cfg.v[CAPTURE_SOUND]!=original)return 32;
    if(!images){
        action(mainWnd,MODEBTN+1);
        if(!lightMode(&ui.edit))return 21;
        zoomTo(117);
        if(ui.edit.v[SCALE]!=117)return 22;
        action(mainWnd,RESETLOOK);
        if(ui.edit.v[SCALE]!=100||ui.edit.v[MODE]!=2)return 23;
    }
    readPrefs();
    if(!cfg.folder[0])return 16;
    measure(f,"settings");
    DestroyWindow(mainWnd);
    SendMessageW(w,EVENT,0,WM_LBUTTONUP);SendMessageW(w,WM_TIMER,CLICK,0);
    if(rawActions!=1||mainWnd)return 17;
    measure(f,"closed");
    DWORD gdi=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS),user=GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS);
    for(int i=0;i<30;i++){
        showNative(i%8);
        if(!mainWnd)return 18;
        DestroyWindow(mainWnd);
        if(i%10==9)measure(f,i==9?"cycle10":i==19?"cycle20":"cycle30");
    }
    if(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)>gdi+2||GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS)>user+2)return 19;
    if(withTray&&!Shell_NotifyIconW(NIM_DELETE,&tray))return 10;
    registered=FALSE;
    fprintf(f,"single=1 double=main menu=ok errors=%d\n",errors);fclose(f);
    return errors?20:0;
}

