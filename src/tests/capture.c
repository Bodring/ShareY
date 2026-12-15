// Hidden test host for real tray/worker IPC using generated pixels only.
#define wWinMain UnusedCaptureEntry
#include "../tray.c"
#undef wWinMain
#include <assert.h>

int wmain(void){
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
    puts("Eight keys, profile migration, collision, unset, reset and delay persistence OK");

    DisplayList displays={0};
    assert(EnumDisplayMonitors(NULL,NULL,collectDisplay,(LPARAM)&displays)&&displays.count);
    RECT desktop=virtualDesktop();
    Session example={.left=desktop.left,.top=desktop.top,.width=desktop.right-desktop.left,.height=desktop.bottom-desktop.top};
    shot.ctl=&example;
    for(int i=0;i<displays.count;i++){
        selectedDisplay=displays.items[i];
        assert(fillCaptureTarget(&example,CHOOSE_MONITOR));
        RECT m=selectedDisplay.info.rcMonitor;
        assert(example.left+example.x==m.left&&example.top+example.y==m.top&&example.w==m.right-m.left);
        RECT r={example.x+2,example.y+3,example.x+62,example.y+33};
        rememberRegion(r,desktop);
        assert(fillCaptureTarget(&example,SY_REPEAT)&&example.w==60&&example.h==30&&example.x==r.left);
        regionDisplay.info.rcMonitor.top++;
        assert(!canRepeat());rememberRegion(r,desktop);
        lastDesktop.left++;assert(!canRepeat());lastDesktop=desktop;
        selectedDisplay.info.szDevice[0]='!';
        assert(!fillCaptureTarget(&example,CHOOSE_MONITOR));
    }
    example.cmd=SCROLL_REGION;example.tool=2;
    beginLaunchBar();
    assert(lb.count==1&&lb.order[0]==1&&studioTool()==1);
    assert(!IsRectEmpty(&lb.key[1])&&IsRectEmpty(&lb.key[2]));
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
        ShotCard *c=&cards[0];
        assert(c->w&&c->deadline&&c->data->width==64&&c->data->height==128);
        assert(!cards[1].w&&!worker);
        ShotData *data=c->data;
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
                else {BITMAPINFOHEADER *dib=ptr;assert(dib->biWidth==64&&dib->biHeight==-128);}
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
        c->over=TRUE;cardSchedule(c);assert(!c->deadline);
        SendMessageW(c->w,WM_MOUSELEAVE,0,0);assert(c->deadline);
        c->deadline=1;SendMessageW(c->w,WM_TIMER,CARD_DISMISS,0);assert(!c->w&&!c->data);
        puts("Preview survives worker exit, OLE virtual file, stream, PNG, DIB, pin, hover, timeout OK");
    }
    DestroyWindow(w);
    return (int)code;
}
