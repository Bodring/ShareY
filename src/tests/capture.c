// Hidden test host for real tray/worker IPC using generated pixels only.
#define wWinMain UnusedCaptureEntry
#include "../tray.c"
#undef wWinMain
#include <assert.h>

static DWORD WINAPI unlockPrefs(LPVOID file){
    Sleep(20);CloseHandle((HANDLE)file);return 0;
}
static void densityFixture(void){
    Session s={.width=120,.height=96,.afterOptions=AF_WINDOW_AREA|AF_DENSE_READY,.shortEdge=1080,.longEdge=1920};
    shot.ctl=&s;worker=GetCurrentProcess();
    assert(scaleCount()==3&&scaleOption(1)==133&&outputEdge(1920,133)==2560&&outputEdge(1080,133)==1440);
    s.shortEdge=1440;s.longEdge=2560;
    assert(scaleCount()==2&&scaleOption(1)==200);
    s.shortEdge=1080;s.longEdge=1920;
    HANDLE mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,120*96*16,NULL);
    assert(mapping);
    DWORD *bits=MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,0);assert(bits);
    for(int y=0;y<192;y++)for(int x=0;x<240;x++)bits[y*240+x]=0xff000000|(y<<8)|x;
    UnmapViewOfFile(bits);
    s.denseSection=(INT64)(INT_PTR)mapping;
    for(int pass=0;pass<3;pass++){
        s.percent=pass==1?133:200;ed.kind=pass==2?2:1;
        assert(stageDensity(&s,(RECT){12,15,102,75}));
        assert(s.denseWidth==(pass==1?120:180)&&s.denseHeight==(pass==1?80:120));
        HANDLE result=(HANDLE)(INT_PTR)s.output;
        const DWORD *image=MapViewOfFile(result,FILE_MAP_READ,0,0,0);assert(image);
        if(!pass)assert(image[0]==0xff001e18&&image[179+119*180]==0xff0095cb);
        if(pass==1)assert(abs((int)(image[0]&255)-24)<=1&&abs((int)(image[0]>>8&255)-30)<=1);
        if(pass==2)assert(!image[0]&&image[90+60*180]==0xff005a72);
        UnmapViewOfFile(image);CloseHandle(result);
    }
    CloseHandle(mapping);
    s=(Session){.cmd=SY_REGION,.width=120,.height=96,.nativeDpi=144,.afterOptions=AF_WINDOW_AREA};
    assert(scaleCount()==2&&scaleOption(0)==100&&scaleOption(1)==150);
    assert(outputEdge(735,100)==490&&outputEdge(638,100)==425&&outputEdge(735,150)==735);
    DWORD normal[120*96];
    for(int y=0;y<96;y++)for(int x=0;x<120;x++)normal[y*120+x]=0xff000000|(y<<8)|x;
    shot.bgra=normal;shot.haveFrame=TRUE;shot.decision=CreateEventW(NULL,FALSE,FALSE,NULL);
    ed.kind=1;ed.scale=150;
    RECT area={12,15,102,75};
    assert(stageResult(area)&&s.percent==100&&!s.output);
    ed.scale=100;
    assert(stageResult(area)&&s.percent==100&&s.output&&(s.afterOptions&AF_LOGICAL));
    assert(s.denseWidth==60&&s.denseHeight==40);
    s.w=90;s.h=60;FinalPixels final;
    assert(finalPixels(&s,&final)&&final.width==60&&final.height==40);
    assert(abs((int)(final.pixels[0]&255)-12)<=1&&abs((int)(final.pixels[0]>>8&255)-15)<=1);
    releaseFinal(&final);CloseHandle((HANDLE)(INT_PTR)s.output);s.output=0;
    s.left=-140;s.top=10;shot.haveFrame=FALSE;shot.bgra=NULL;
    int quick=cfg.v[QUICK];cfg.v[QUICK]=0;
    earlyWindowInput(WM_LBUTTONDOWN,(POINT){-155,25});assert(!shot.down);
    earlyWindowInput(WM_LBUTTONDOWN,(POINT){-42,80});
    earlyWindowInput(WM_LBUTTONUP,(POINT){-110,30});
    assert(s.phase==DRAGGING&&shot.windowRelease==WINDOW_REVIEW&&!s.output);
    finishWindowInput();
    assert(shot.review&&shot.start.x==30&&shot.start.y==20&&shot.last.x==98&&shot.last.y==70);
    shot.down=shot.review=FALSE;cfg.v[QUICK]=quick;CloseHandle(shot.decision);shot.decision=NULL;
    ed.kind=ed.scale=0;worker=NULL;shot.ctl=NULL;
    puts("150% native pixels, logical crop, early release and negative monitor origin OK");
    puts("Native density, 1920 to 2560 exact ratio, crop origin and ellipse mask OK");
}
static void redactionFixture(void){
    Session s={.cmd=SY_REGION,.width=112,.height=168,.x=23,.y=17,.w=64,.h=128};
    DWORD src[112*168];for(int i=0;i<112*168;i++)src[i]=0xffe33b87;
    shot.ctl=&s;shot.haveFrame=shot.quick=TRUE;shot.decision=GetCurrentProcess();shot.bgra=src;
    worker=GetCurrentProcess();ed.scale=100;
    lb.desktop=(RECT){0,0,112,168};RECT area={23,17,87,145};
    ScanReply *boxes=calloc(1,sizeof(*boxes));assert(boxes);
    boxes->count=1;boxes->masks[0]=(RECT){12,20,52,96};
    assert(scanMasks(NULL,area,boxes)==SCAN_DONE);free(boxes);
    assert(stageResult(area)&&s.output&&(s.afterOptions&AF_COMPOSITED));
    FinalPixels final;
    assert(finalPixels(&s,&final)&&final.mapped&&final.width==64&&final.stride==64&&final.height==128);
    FILE *out=_wfopen(L"masked.bgra",L"wb");assert(out);
    assert(fwrite(final.pixels,4,64*128,out)==64*128&&!fclose(out));
    HGLOBAL dib=shotDib(64,128);assert(dib);
    BITMAPINFOHEADER *h=GlobalLock(dib);assert(h);
    fillClipboardDib(h,(const BYTE*)final.pixels,final.stride*4);
    for(int y=0;y<128;y++)for(int x=0;x<64;x++){
        DWORD expected=x>=12&&x<52&&y>=20&&y<96?0xff000000:0xffe33b87;
        assert(final.pixels[y*64+x]==expected);
        assert(((((DWORD*)(h+1))[(127-y)*64+x])&0xffffff)==(expected&0xffffff));
    }
    GlobalUnlock(dib);GlobalFree(dib);releaseFinal(&final);CloseHandle((HANDLE)(INT_PTR)s.output);
    s.output=0;assert(!finalPixels(&s,&final));
    // If the annotation layer cannot paint, no original image can escape.
    ed.ready=FALSE;assert(!stageResult(area)&&!s.output&&!finalPixels(&s,&final));ed.ready=TRUE;
    s.nativeDpi=144;s.afterOptions=AF_WINDOW_AREA;
    assert(stageResult(area)&&s.output&&(s.afterOptions&AF_LOGICAL)&&(s.afterOptions&AF_COMPOSITED));
    assert(finalPixels(&s,&final)&&final.width==43&&final.height==85);
    for(int y=14;y<63;y++)for(int x=9;x<34;x++)assert(final.pixels[y*43+x]==0xff000000);
    releaseFinal(&final);CloseHandle((HANDLE)(INT_PTR)s.output);
    studioEnd();worker=NULL;shot.bgra=NULL;shot.decision=NULL;shot.ctl=NULL;shot.haveFrame=shot.quick=FALSE;
    puts("Opaque masks: final mapping, early DIB, native HiDPI, missing mapping and rendering failure OK");
}
static void recentFixture(void){
    int old=cfg.v[HISTORY_ON];cfg.v[HISTORY_ON]=1;
    WCHAR path[MAX_PATH];RecentFiles list;
    for(int i=0;i<12;i++){
        StringCchPrintfW(path,MAX_PATH,L"%s\\recent%02d.png",dataDir,i);
        HANDLE h=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        assert(h!=INVALID_HANDLE_VALUE);CloseHandle(h);rememberOutput(path);
    }
    rememberOutput(path);recentRead(&list,NULL);
    assert(list.count==10&&!lstrcmpW(list.path[0],path)&&!lstrcmpW(PathFindFileNameW(list.path[9]),L"recent02.png"));
    HMENU root=CreatePopupMenu();trayExtras(root);assert(GetMenuItemCount(GetSubMenu(root,GetMenuItemCount(root)-1))==10);
    WCHAR movie[MAX_PATH],image[MAX_PATH];
    StringCchPrintfW(movie,MAX_PATH,L"%s\\recent.mp4",dataDir);
    assert(CopyFileW(path,movie,TRUE));rememberOutput(movie);
    assert(ocrSource(image)&&!lstrcmpiW(image,path));
    DestroyMenu(root);cfg.v[HISTORY_ON]=0;recentRead(&list,NULL);assert(!list.count);cfg.v[HISTORY_ON]=old;
    puts("Recent files, menu, order, deduplication, limit and disabled history OK");
}
static void flatFileFixture(void){
    WIN32_FIND_DATAW found;
    HANDLE list=FindFirstFileW(L"engine-test\\delivery\\*.*",&found);
    assert(list!=INVALID_HANDLE_VALUE);
    unsigned formats=0;
    WCHAR sourcePath[MAX_PATH],base[MAX_PATH];
    assert(GetFullPathNameW(L"engine-test\\delivery",MAX_PATH,base,NULL));
    do{
        if(found.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;
        StringCchPrintfW(sourcePath,MAX_PATH,L"%s\\%s",base,found.cFileName);
        ShotData data={0};assert(mapFlatImage(sourcePath,&data));
        HANDLE copy=NULL;assert(DuplicateHandle(GetCurrentProcess(),data.section,GetCurrentProcess(),&copy,FILE_MAP_READ,FALSE,0));
        WCHAR command[128];
        StringCchPrintfW(command,128,L"--edit-shot %llu 0 %lu",(UINT64)(UINT_PTR)copy,data.size);
        UnmapViewOfFile(data.view);CloseHandle(data.section);
        assert(mapCardArgument(command)&&cardBase);
        BITMAPINFOHEADER *h=GlobalLock(cardBase);
        assert(h&&h->biWidth==64&&h->biHeight==-128);
        assert(((((DWORD*)(h+1))[50*64+32])&0x00fcfcfc)==0);
        GlobalUnlock(cardBase);GlobalFree(cardBase);cardBase=NULL;
        formats|=!lstrcmpiW(PathFindExtensionW(sourcePath),L".png")?1:2;
    }while(FindNextFileW(list,&found));
    FindClose(list);assert(formats==3);
    int saved=cfg.v[HISTORY_ON];cfg.v[HISTORY_ON]=0;
    StringCchCopyW(latestShot,MAX_PATH,sourcePath);WCHAR file[MAX_PATH];
    assert(ocrSource(file)&&!lstrcmpW(file,sourcePath));
    ShotData data={0};assert(!mapFlatImage(L"movie.mp4",&data));
    StringCchPrintfW(latestShot,MAX_PATH,L"%s\\missing.png",base);cfg.v[HISTORY_ON]=1;
    assert(!ocrSource(file));
    int before=rawActions;
    runLastAction(LAST_EDIT,sourcePath);runLastAction(LAST_EDIT,latestShot);
    assert(rawActions==before+1);
    latestShot[0]=0;cfg.v[HISTORY_ON]=saved;
    puts("Read-only last shot, PNG and JPEG, disabled history, no substitution after deletion OK");
}
int wmain(void){
    setbuf(stdout,NULL);
    testing=TRUE;
    inst=GetModuleHandleW(NULL);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    assert(paths()&&loadIcons());
    WNDCLASSW wc={.hInstance=inst,.lpfnWndProc=proc,.lpszClassName=L"ShareYCaptureFixture"};
    assert(RegisterClassW(&wc));
    restarted=RegisterWindowMessageW(L"TaskbarCreated");
    HWND w=trayWnd=CreateWindowW(wc.lpszClassName,NAME,WS_POPUP,0,0,0,0,NULL,NULL,inst,NULL);
    assert(w&&keySelfTest());
    // The legacy bindings stay in their six old slots. A collision disables
    // the new default only. The values following BIND_PICK must survive.
    assert(CreateDirectoryW(dataDir,NULL));
    int warm=cfg.v[KEEP_WARM];
    assert(WritePrivateProfileStringW(L"Lite",L"KeyPicker",L"1592",ini)); // Ctrl+Shift+8
    readPrefs();
    assert(cfg.v[BIND_PICK]==keyDefault(7)&&keyValue(&cfg,7)==0&&keyValue(&cfg,6)==keyDefault(6));
    assert(cfg.v[KEEP_WARM]==warm&&cfg.captureDelay==0);
    setKeyValue(&cfg,7,KEY_COMBO('R',MOD_CONTROL|MOD_ALT));
    setKeyValue(&cfg,6,0);cfg.captureDelay=10;
    assert(storePrefs(&cfg));readPrefs();
    assert(cfg.captureDelay==10&&keyValue(&cfg,6)==0&&keyValue(&cfg,7)==KEY_COMBO('R',MOD_CONTROL|MOD_ALT));
    assert(keyDuplicate(&cfg,7,cfg.v[BIND_PICK])==5);
    assert(WritePrivateProfileStringW(L"Lite",L"CaptureDelay",L"11",ini));
    readPrefs();assert(!cfg.captureDelay);
    // A reader such as a file indexer can briefly deny rename.
    HANDLE locked=CreateFileW(ini,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    assert(locked!=INVALID_HANDLE_VALUE);
    HANDLE unlock=CreateThread(NULL,0,unlockPrefs,locked,0,NULL);
    assert(unlock);cfg.after.show=1;assert(storePrefs(&cfg));
    assert(WaitForSingleObject(unlock,1000)==WAIT_OBJECT_0);CloseHandle(unlock);
    readPrefs();assert(cfg.after.show);
    puts("Transient settings lock during atomic replace OK");
    puts("Eight keys, profile migration, collision, unset, reset and delay persistence OK");

    densityFixture();redactionFixture();recentFixture();
    // Offset landscape + portrait: a Print Screen must never include the other
    // monitor, or the empty space outside both screens.
    RECT both={-1024,-378,1080,2182},game={-1024,0,0,768},tall={0,-378,1080,2182},relativeDisplay;
    assert(singleDisplayBounds(both,game,2,&relativeDisplay)&&EqualRect(&relativeDisplay,&(RECT){0,378,1024,1146}));
    assert(singleDisplayBounds(both,tall,2,&relativeDisplay)&&EqualRect(&relativeDisplay,&(RECT){1024,0,2104,2560}));
    assert(!singleDisplayBounds(both,both,2,&relativeDisplay)&&singleDisplayBounds(both,both,1,&relativeDisplay));
    assert(!singleDisplayBounds(both,(RECT){-1024,0,0,2700},2,&relativeDisplay));
    assert(!singleDisplayBounds(both,game,0,&relativeDisplay));
    assert(captureWorkerCommand(SY_MONITOR)==CHOOSE_MONITOR);
    assert(captureWorkerCommand(SY_WINDOW)==SY_WINDOW&&captureWorkerCommand(SY_REGION)==SY_REGION);
    puts("Print Screen: single monitor, offset landscape and portrait, no virtual desktop fallback OK");
    DisplayList displays={0};
    assert(EnumDisplayMonitors(NULL,NULL,collectDisplay,(LPARAM)&displays)&&displays.count);
    RECT desktop=virtualDesktop();
    Session example={.left=desktop.left,.top=desktop.top,.width=desktop.right-desktop.left,.height=desktop.bottom-desktop.top};
    shot.ctl=&example;
    for(int i=0;i<displays.count;i++){
        selectedDisplay=displays.items[i];
        assert(fillCaptureTarget(&example,CHOOSE_MONITOR));
        assert(fillCaptureTarget(&example,SY_MONITOR)&&monitorFrameMatches(&example,desktop));
        example.w++;assert(!monitorFrameMatches(&example,desktop));example.w--;
        assert(monitorFrameMatches(&example,desktop));
        RECT m=selectedDisplay.info.rcMonitor;
        assert(example.left+example.x==m.left&&example.top+example.y==m.top&&example.w==m.right-m.left);
        RECT r={example.x+2,example.y+3,example.x+62,example.y+33};
        rememberRegion(r,desktop);
        assert(fillCaptureTarget(&example,SY_REPEAT)&&example.w==60&&example.h==30&&example.x==r.left);
        regionDisplay.info.rcMonitor.top++;
        assert(!canRepeat());rememberRegion(r,desktop);
        lastDesktop.left++;assert(!canRepeat());lastDesktop=desktop;
        selectedDisplay.info.szDevice[0]='!';
        assert(!fillCaptureTarget(&example,CHOOSE_MONITOR)&&!fillCaptureTarget(&example,SY_MONITOR));
    }
    example.cmd=SCROLL_REGION;example.tool=2;
    beginLaunchBar();
    assert(lb.count==1&&lb.order[0]==1&&studioTool()==1);
    assert(!IsRectEmpty(&lb.key[1])&&IsRectEmpty(&lb.key[2]));
    endLaunchBar();
    int savedButtons=cfg.v[FRAME_BUTTONS],savedQuick=cfg.v[QUICK];
    cfg.v[FRAME_BUTTONS]=0;cfg.v[QUICK]=1;
    shot.decision=GetCurrentProcess();
    example.cmd=SY_REGION;example.tool=1;beginLaunchBar();
    assert(lb.visible&&IsRectEmpty(&lb.key[LB_OK]));
    shot.review=TRUE;redrawBarConfirm(NULL);
    assert(!IsRectEmpty(&lb.key[LB_CANCEL])&&!IsRectEmpty(&lb.key[LB_OK]));
    lb.hover=LB_SCALE;
    const int sequence[]={LB_SETTINGS,LB_UNDO,LB_REDO,LB_OK,LB_CANCEL};
    for(unsigned id=0;id<ARRAYSIZE(sequence);id++){
        assert(barKey(NULL,VK_TAB)&&lb.hover==sequence[id]);
    }
    shot.decision=NULL;
    POINT nearBar={lb.box.left,lb.box.top};
    barProximity(NULL,nearBar,TRUE);assert(lb.fade==255&&!barHit(nearBar));
    barProximity(NULL,nearBar,FALSE);assert(!lb.fade&&barHit(nearBar));
    shot.review=FALSE;redrawBarConfirm(NULL);assert(IsRectEmpty(&lb.key[LB_OK]));
    cfg.v[FRAME_BUTTONS]=savedButtons;cfg.v[QUICK]=savedQuick;
    endLaunchBar();shot.ctl=NULL;
    cfg.captureDelay=3;scheduleShot(w,SY_REGION);
    assert(delayedAction==SY_REGION&&tickCountdown(w)&&countdown.seconds>0);
    countdown.escape=TRUE; // simulate an Esc registration on our test window
    SendMessageW(w,WM_HOTKEY,COUNTDOWN_KEY,MAKELPARAM(0,VK_ESCAPE));
    assert(!delayedAction&&!countdown.deadline&&!worker);
    scheduleShot(w,SY_WINDOW);runItem(w,CANCEL_SHOT);assert(!delayedAction);
    scheduleShot(w,SY_REPEAT);SendMessageW(w,WM_DISPLAYCHANGE,0,0);
    assert(!canRepeat()&&!delayedAction&&IsRectEmpty(&lastRegion));
    printf("Monitor targets (%d), repeat, layout changes, Esc and menu cancellation OK\n",displays.count);

    cfg.after.show=cfg.after.clear=cfg.v[COPY]=TRUE;
    testStep=3;testStart=testMicros();
    assert(beginSession(w,getItem(MULTI_REGION),NULL));
    DWORD start=GetTickCount();
    for(;;){
        DWORD event=MsgWaitForMultipleObjectsEx(1,&worker,200,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(event==WAIT_OBJECT_0)break;
        assert(event!=WAIT_FAILED&&GetTickCount()-start<15000);
        MSG msg;while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    DWORD code=1;assert(GetExitCodeProcess(worker,&code));
    endCapture();freeSession();
    assert(!errors&&!shot.pixels&&!shot.bgra&&!shot.decision);
    if(!code){
        flatFileFixture();
        ShotCard *c=&cards[0];
        assert(c->w&&c->deadline&&c->data->width==64&&c->data->height==128);
        assert(!cards[1].w&&!worker);
        ShotData *data=c->data;
        assert(((const DWORD*)data->view)[50*64+32]==0xff000000);
        assert(SUCCEEDED(OleInitialize(NULL)));
        IEnumFORMATETC *formats=NULL;
        assert(SUCCEEDED(IDataObject_EnumFormatEtc(&data->object,DATADIR_GET,&formats)));
        FORMATETC offered[4];ULONG n;
        assert(IEnumFORMATETC_Next(formats,4,offered,&n)==S_OK&&n==4);
        IEnumFORMATETC_Release(formats);
        for(int i=0;i<4;i++){
            FORMATETC type=data->formats[i];STGMEDIUM out;
            assert(SUCCEEDED(IDataObject_GetData(&data->object,&type,&out)));
            if(i==1){
                BYTE sig[8];ULONG read=0;
                assert(out.tymed==TYMED_ISTREAM&&IStream_Read(out.pstm,sig,8,&read)==S_OK&&read==8);
                assert(!memcmp(sig,data->png,8));
            }else{
                void *ptr=GlobalLock(out.hGlobal);assert(ptr);
                if(i==0){
                    FILEGROUPDESCRIPTORW *g=ptr;
                    assert(g->cItems==1&&!lstrcmpW(g->fgd[0].cFileName,L"ShareY.png")&&g->fgd[0].nFileSizeLow==data->size);
                }else if(i==2)assert(!memcmp(data->png,ptr,data->size));
                else {BITMAPINFOHEADER *dib=ptr;assert(dib->biWidth==64&&dib->biHeight==128);
                    assert((((DWORD*)(dib+1))[(127-50)*64+32]&0xffffff)==0);}
                GlobalUnlock(out.hGlobal);
            }
            ReleaseStgMedium(&out);
        }
        OleUninitialize();
        cardAction(c,CARD_PIN);assert(c->pinned&&!c->deadline);
        dismissCards(FALSE);assert(c->w);
        RECT rect;GetClientRect(c->w,&rect);
        BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=rect.right,.biHeight=-rect.bottom,.biBitCount=32,.biPlanes=1}};
        HDC dc=CreateCompatibleDC(NULL);void *bits=NULL;
        HBITMAP bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,NULL,0);
        assert(bmp&&bits);HGDIOBJ old=SelectObject(dc,bmp);
        cardPaint(c,dc);GdiFlush();previewPixels(732,bits,rect.right,rect);
        SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
        cardAction(c,CARD_PIN);assert(!c->pinned&&c->deadline);
        c->deadline=GetTickCount64()+1100;
        c->over=TRUE;cardSchedule(c);assert(!c->deadline&&c->remaining<=1100&&c->remaining>0);
        SendMessageW(c->w,WM_MOUSELEAVE,0,0);assert(c->deadline);
        c->deadline=1;SendMessageW(c->w,WM_TIMER,CARD_DISMISS,0);assert(!c->w&&!c->data);
        puts("Preview survives worker exit, OLE virtual file, stream, PNG, DIB, pin, hover, timeout OK");
    }
    readPack();
    assert(sampleCard());
    ShotCard *sample=cards;
    assert(sample->w&&sample->data->section);
    cfg.after.doubleClick=4;
    RECT image=sample->box[CARD_IMAGE];
    SendMessageW(sample->w,WM_LBUTTONDBLCLK,0,MAKELPARAM((image.left+image.right)/2,(image.top+image.bottom)/2));
    assert(sample->pinned&&sampleCard()&&cards[1].w);
    ShotData *payload=sample->data;
    HANDLE local=NULL;
    assert(DuplicateHandle(GetCurrentProcess(),payload->section,GetCurrentProcess(),&local,FILE_MAP_READ,FALSE,0));
    WCHAR args[128];
    StringCchPrintfW(args,128,L"--edit-shot %llu %lu %lu",(UINT64)(UINT_PTR)local,
                     (DWORD)(payload->png-(const BYTE*)payload->view),payload->size);
    assert(mapCardArgument(args));
    BITMAPINFOHEADER *info=GlobalLock(cardBase);
    assert(info&&info->biWidth>0&&info->biHeight<0&&info->biBitCount==32);
    GlobalUnlock(cardBase);GlobalFree(cardBase);cardBase=NULL;
    dismissCards(TRUE);
    assert(!sample->w&&!cards[1].w);
    puts("Auto toolbar, sample, double-click action and read-only editor transfer OK");
    DestroyWindow(w);
    return (int)code;
}
