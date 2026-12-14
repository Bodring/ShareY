// Run in a clean temporary directory. No visible windows or live tray.
#define wWinMain UnusedWorkspaceEntry
#include "../tray.c"
#undef wWinMain
#include <assert.h>
static void settingsChecks(void){
    changePage(12);
    assert(GetWindowLongW(GetDlgItem(mainWnd,GENERAL_IMPORT),GWL_STYLE)&WS_VISIBLE);
    Settings initial=cfg;
    BarPrefs bar;barRead(&bar);
    char bytes[SY_INI_BUFFER];
    int fields[SY_INI_COUNT];
    int n=encodeSettings(&initial,&bar,bytes,sizeof(bytes));
    assert(n>0&&!strstr(bytes,"Folder=")&&!strstr(bytes,"Language")&&!strstr(bytes,"ProfileName"));
    WCHAR path[MAX_PATH];assert(GetFullPathNameW(L"roundtrip.ini",MAX_PATH,path,NULL));
    assert(lookWriteFile(path,bytes,n)&&readSettingsFile(path,fields));
    assert(!readSettingsFile(ini,fields));
    const WCHAR legacy[]=L"\xfeff[Lite]\r\nFolder=X\r\nLanguageId=3\r\nKeyRegion=2\r\nQuality=83\r\n"
        L"Save=0\r\nCopy=1\r\nExportScale=200\r\nToolbarRadius=17\r\nToolbarIconsContrast=0\r\n"
        L"CaptureDelay=7\r\nShowPreview=1\r\nPreviewWidth=360\r\nClipboardSeconds=60\r\nFileDate=2\r\n";
    DWORD length=sizeof(legacy)-2;
    BYTE swapped[sizeof(legacy)];
    for(DWORD i=0;i<length;i++)swapped[i]=((const BYTE*)legacy)[i^1];
    assert(!decodeSettings(swapped,length-1,fields)&&decodeSettings(swapped,length,fields));
    assert(fields[QUALITY]==83&&fields[SY_INI_BAR_RADIUS]==17);
    assert(decodeSettings((const BYTE*)legacy,length,fields));
    // Deny replacement of settings.ini after the toolbar has been staged.
    assert(barWrite(dataDir,&bar));
    HANDLE locked=CreateFileW(ini,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    assert(locked!=INVALID_HANDLE_VALUE);
    assert(!importSettings(mainWnd,fields));
    CloseHandle(locked);
    BarPrefs rollback;barRead(&rollback);
    assert(rollback.link==bar.link&&rollback.contrast==bar.contrast&&!memcmp(&initial,&cfg,sizeof(cfg)));
    assert(importSettings(mainWnd,fields));
    assert(GetDlgItemInt(mainWnd,OPT+QUALITY,NULL,FALSE)==83&&GetDlgItemInt(mainWnd,OPT+EXPORT_SCALE,NULL,FALSE)==200);
    assert(saveChanged());readPrefs();barRead(&bar);
    assert(cfg.v[QUALITY]==83&&cfg.v[SAVE]==0&&cfg.v[COPY]==1&&cfg.v[EXPORT_SCALE]==200);
    assert(cfg.after.show&&cfg.after.width==360&&cfg.after.interval==60&&cfg.captureDelay==7&&cfg.file.part[FP_DATE]==2);
    assert(!bar.link&&!bar.contrast&&bar.radius==17);
    assert(!wcscmp(initial.folder,cfg.folder)&&cfg.v[LANG_OPT]==initial.v[LANG_OPT]&&
           cfg.v[BIND_REGION]==initial.v[BIND_REGION]&&!memcmp(&cfg.rail,&initial.rail,sizeof(cfg.rail)));
    assert(readSettingsFile(path,fields)&&importSettings(mainWnd,fields));
    readPrefs();barRead(&bar);
    char roundtrip[SY_INI_BUFFER];
    assert(encodeSettings(&cfg,&bar,roundtrip,sizeof(roundtrip))==n&&!memcmp(bytes,roundtrip,n));
    puts("Settings UTF-8, UTF-16LE/BE, local exclusions and persisted round trip passed");
}
int wmain(void){
    testing=TRUE;inst=GetModuleHandleW(NULL);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    assert(paths()&&loadIcons()&&lookSelfTest());
    WNDCLASSW wc={.hInstance=inst,.lpfnWndProc=mainProc,.lpszClassName=MAINCLASS};
    assert(RegisterClassW(&wc));
    for(unsigned i=0;i<LANG_COUNT;i++){
        currentLanguage=i;
        for(int t=0;t<LB_TOOLS;t++)assert(!wcscmp(roleText(36+t),syToolTitle(t+1,i)));
    }
    currentLanguage=cfg.v[LANG_OPT];
    showNative(7);
    assert(mainWnd&&ui.ready);
    RailPrefs malformed=railParse(L"-appearance,-info,info,invalid,,region",5);
    assert(malformed.order[1]==7&&malformed.order[2]==13&&malformed.hidden==(1<<13)&&!malformed.density);
    assert(railCommand(7,6)&&railCommand(7,1)&&railCommand(7,5));
    assert(!railCommand(7,10+railIndex(7)));
    int widths[]={700,710,860,1240},issues=0;
    for(int dpi=96;dpi<=192;dpi+=24){
        ui.unit=dpi*100;
        for(int wi=0;wi<4;wi++){
            int width=widths[wi];
            SetWindowPos(mainWnd,NULL,0,0,u(width),u(728),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
            moveItems();
            assert(abs(ui.cw-width)<=1&&ui.rail==(width<832?78:240));
            assert(ui.workspace.stackFilters==(width!=1240));
            for(int i=1;i<RAIL_COUNT;i++){
                int page=ui.edit.rail.order[i];changePage(page);
                assert(markerFor(page)>=railStart()&&markerFor(page)+railHeight()<=ui.ch-60);
                assert(GetWindowLongW(railFocus(page),GWL_STYLE)&WS_VISIBLE);
                for(int j=0;j<ui.n;j++){
                    Item a=ui.items[j];
                    if(a.tab!=page||!(GetWindowLongW(a.w,GWL_STYLE)&WS_VISIBLE))continue;
                    RECT r;GetWindowRect(a.w,&r);MapWindowPoints(NULL,mainWnd,(POINT*)&r,2);
                    if(r.left<u(ui.rail)-1||r.right>u(ui.cw)+1||r.left>=r.right||r.bottom>u(ui.ch)+1){
                        if(++issues<15)printf("width %d page %d id %d x=%ld..%ld y=%ld..%ld\n",width,page,a.id,r.left,r.right,r.top,r.bottom);
                    }
                }
            }
        }
    }
    assert(ui.railScroll>0);
    POINT pt={u(30),u(300)};ClientToScreen(mainWnd,&pt);
    while(ui.railScroll){
        int prior=ui.railScroll;
        assert(railWheel(MAKEWPARAM(0,WHEEL_DELTA),MAKELPARAM(pt.x,pt.y))&&ui.railScroll==prior-1);
    }
    for(int i=1;i<RAIL_COUNT;i++)if(ui.edit.rail.order[i]!=7)assert(railCommand(7,10+i));
    readPrefs();
    assert(!memcmp(&cfg.rail,&ui.edit.rail,sizeof(cfg.rail)));
    assert(railNext(0,1)==7&&railNext(7,-1)==0&&railFocus(3)==GetDlgItem(mainWnd,SIDEBAR_FOLD));
    assert(railCommand(7,6));
    settingsChecks();
    DestroyWindow(mainWnd);
    printf("20 layouts, %d out-of-bounds controls\n",issues);
    return issues!=0;
}
