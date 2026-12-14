// Run in a clean temporary directory. No visible windows or live tray.
#define wWinMain UnusedWorkspaceEntry
#include "../tray.c"
#undef wWinMain
#include <assert.h>
int wmain(void){
    testing=TRUE;inst=GetModuleHandleW(NULL);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    assert(paths()&&loadIcons()&&lookSelfTest());
    WNDCLASSW wc={.hInstance=inst,.lpfnWndProc=mainProc,.lpszClassName=MAINCLASS};
    assert(RegisterClassW(&wc));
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
    DestroyWindow(mainWnd);
    printf("20 layouts, %d out-of-bounds controls\n",issues);
    return issues!=0;
}
