// Desktop-level logic tested without dispatching any real input. A private
// desktop is never displayed or made interactive. The Run entry and the
// clipboard are in-memory test implementations.
#include "tests/PrivateClipboard.h"
#define wWinMain PlatformApplication
#include "tray.c"
#undef wWinMain
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"FAILED line %d: %s (%lu)\n",__LINE__,#x,GetLastError());return 1;}}while(0)

static DWORD WINAPI keysOnPrivateDesktop(void *arg){
    HDESK desk=(HDESK)arg;
    REQUIRE(SetThreadDesktop(desk));
    WCHAR name[96]={0};DWORD bytes=0;
    REQUIRE(GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()),UOI_NAME,name,sizeof(name),&bytes));
    REQUIRE(wcsstr(name,L"ShareY_Keys_")==name);
    trayWnd=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,NULL,inst,NULL);
    HWND other=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,NULL,inst,NULL);
    REQUIRE(trayWnd&&other);
    unsigned mods=MOD_CONTROL|MOD_ALT|MOD_SHIFT;
    for(int i=0;i<KEY_COUNT;i++)setKeyValue(&cfg,i,KEY_COMBO(VK_F13+i,mods));
    cfg.v[KEYS]=1;
    REQUIRE(RegisterHotKey(other,1,mods|MOD_NOREPEAT,VK_F14));
    testing=FALSE;
    syncKeys();
    REQUIRE(keyConflicts()==2&&!keyCommandFromEvent(KEY_ID+1,MAKELPARAM(mods,VK_F14)));
    REQUIRE(UnregisterHotKey(other,1));syncKeys();
    REQUIRE(keyConflicts()==0);
    for(int i=0;i<KEY_COUNT;i++){
        REQUIRE(boundKeys[i]&&keyCommandFromEvent(KEY_ID+i,MAKELPARAM(mods,VK_F13+i))==keyCommand[i]);
        REQUIRE(!keyCommandFromEvent(KEY_ID+i,MAKELPARAM(0,VK_F13+i)));
    }
    setKeyValue(&cfg,0,KEY_COMBO(VK_F14,mods));
    setKeyValue(&cfg,1,KEY_COMBO(VK_F13,mods));syncKeys();
    REQUIRE(!keyConflicts()&&!keyCommandFromEvent(KEY_ID+1,MAKELPARAM(mods,VK_F14)));
    cfg.v[KEYS]=0;syncKeys();
    for(int i=0;i<KEY_COUNT;i++){
        REQUIRE(RegisterHotKey(other,1,mods|MOD_NOREPEAT,VK_F13+i));
        REQUIRE(UnregisterHotKey(other,1));
    }
    testing=TRUE;
    DestroyWindow(trayWnd);DestroyWindow(other);trayWnd=NULL;
    return 0;
}
static int bindings(void){
    WCHAR name[96];
    StringCchPrintfW(name,ARRAYSIZE(name),L"ShareY_Keys_%lu_%llu",GetCurrentProcessId(),GetTickCount64());
    HDESK desk=CreateDesktopW(name,NULL,NULL,0,DESKTOP_READOBJECTS|DESKTOP_WRITEOBJECTS|DESKTOP_CREATEWINDOW,NULL);
    REQUIRE(desk);
    HANDLE thread=CreateThread(NULL,0,keysOnPrivateDesktop,desk,0,NULL);
    REQUIRE(thread&&WaitForSingleObject(thread,12000)==WAIT_OBJECT_0);
    DWORD code=1;REQUIRE(GetExitCodeThread(thread,&code));CloseHandle(thread);CloseDesktop(desk);
    REQUIRE(code==0&&testing);
    puts("S05-01 S05-02 S05-06 eight Windows registrations on isolated desktop, occupied slot, retry, swap, stale message and release OK");
    return 0;
}
static int startup(void){
    REQUIRE(testing);
    StringCchCopyW(generalPath,MAX_PATH,L"C:\\Programs with spaces\\ShareY.exe");
    generalCurrent=generalRead(NULL);REQUIRE(generalCurrent.status==START_OFF);
    REQUIRE(generalWrite(TRUE,FALSE,FALSE)==ERROR_SUCCESS);
    generalCurrent=generalRead(NULL);REQUIRE(generalCurrent.status==START_CURRENT&&!generalCurrent.window);
    REQUIRE(!wcscmp(generalCurrent.command,L"\"C:\\Programs with spaces\\ShareY.exe\" --tray"));
    REQUIRE(generalWrite(TRUE,TRUE,FALSE)==ERROR_SUCCESS);
    generalCurrent=generalRead(NULL);REQUIRE(generalCurrent.window&&wcsstr(generalCurrent.command,L" --capture"));
    int changes=generalTest.changes;
    StringCchCopyW(generalTest.command,MAX_PATH,L"\"C:\\New\\ShareY.exe\" --tray");
    REQUIRE(generalWrite(FALSE,FALSE,FALSE)==ERROR_RETRY&&generalTest.changes==changes);
    generalCurrent=generalRead(NULL);REQUIRE(generalCurrent.status==START_OTHER);
    REQUIRE(generalWrite(TRUE,FALSE,FALSE)==ERROR_RETRY);
    generalTest.deny=TRUE;REQUIRE(generalWrite(TRUE,FALSE,TRUE)==ERROR_ACCESS_DENIED);
    generalTest.deny=FALSE;REQUIRE(generalWrite(TRUE,FALSE,TRUE)==ERROR_SUCCESS);
    // An upgrade in place still needs explicit consent to change the Run target.
    changes=generalTest.changes;
    StringCchCopyW(generalTest.command,MAX_PATH,L"\"C:\\Programs with spaces\\ShareY Preview.exe\" --capture");
    generalCurrent=generalRead(NULL);REQUIRE(generalCurrent.status==START_OTHER&&generalCurrent.window);
    REQUIRE(generalWrite(TRUE,TRUE,FALSE)==ERROR_RETRY&&generalTest.changes==changes);
    REQUIRE(generalWrite(FALSE,FALSE,FALSE)==ERROR_RETRY&&generalTest.changes==changes);
    REQUIRE(generalWrite(TRUE,TRUE,TRUE)==ERROR_SUCCESS&&generalTest.changes==changes+1);
    REQUIRE(!wcscmp(generalTest.command,L"\"C:\\Programs with spaces\\ShareY.exe\" --capture"));
    generalCurrent=generalRead(NULL);REQUIRE(generalWrite(FALSE,FALSE,FALSE)==ERROR_SUCCESS);
    REQUIRE(generalRead(NULL).status==START_OFF);
    StringCchCopyW(generalTest.command,MAX_PATH,L"\"C:\\Windows\\Other.exe\" --tray");
    generalCurrent=generalRead(NULL);REQUIRE(generalCurrent.status==START_FOREIGN);
    REQUIRE(generalWrite(TRUE,FALSE,TRUE)==ERROR_RETRY);
    puts("S04-01 S04-04 in-memory Run entry, capture and tray modes, stale/foreign/denied updates and repair OK");
    return 0;
}
static int recording(void){
    RECT screens[]={{-1080,-388,0,2172},{0,0,3840,2160}};
    RECT areas[]={{-100,50,700,800},{0,0,3840,2160},{-1080,-388,-1079,-387},{3,3,6,6},{-850,-300,-2,2050},{5000,0,5400,500}};
    int passes=0;
    for(unsigned i=0;i<ARRAYSIZE(screens);i++)for(unsigned j=0;j<ARRAYSIZE(areas);j++)
      for(int mode=0;mode<4;mode++){
        RecBands bands={0};RECT overlap;
        recPlanBands(&bands,screens[i],areas[j],mode&1,mode&2);
        REQUIRE(bands.count<=8);
        int total=0;
        for(int k=0;k<bands.count;k++){
            RECT r=bands.band[k].box;
            REQUIRE(!IntersectRect(&overlap,&r,&areas[j]));
            REQUIRE(IntersectRect(&overlap,&r,&screens[i])&&EqualRect(&overlap,&r));
            for(int l=0;l<k;l++)REQUIRE(!IntersectRect(&overlap,&r,&bands.band[l].box));
            total+=(r.right-r.left)*(r.bottom-r.top);
        }
        if(!IntersectRect(&overlap,&screens[i],&areas[j])||!mode)REQUIRE(!bands.count);
        else if(mode&2)REQUIRE(total==(screens[i].right-screens[i].left)*(screens[i].bottom-screens[i].top)-
                              (overlap.right-overlap.left)*(overlap.bottom-overlap.top));
        passes++;
    }
    printf("S23-03 %d frame and shade combinations, negative coordinates, no recorded pixels overlapped OK\n",passes);
    rec.panel=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,NULL,inst,NULL);REQUIRE(rec.panel);
    rec.state=REC_LIVE;rec.scale=144;rec.area=areas[0];
    REQUIRE(!recClicksAllowed());rec.clickRings=TRUE;
    REQUIRE(recPress(1)&&!recPress(1)&&!recPress(0)&&recPress(2)&&recPress(6));
    rec.paused=TRUE;REQUIRE(!recClicksAllowed());rec.paused=FALSE;
    rec.state=REC_SAVING;REQUIRE(!recClicksAllowed());rec.state=REC_LIVE;
    RECT clip;REQUIRE(recClickClip(&clip,72,(POINT){-100,50})&&EqualRect(&clip,&(RECT){-100,50,-64,86}));
    REQUIRE(!recClickClip(&clip,72,(POINT){-101,52}));
    DWORD data[72*72];
    for(int time=0;time<=REC_CLICK_MS;time+=20){
        recRingPixels(data,72,RGB(97,174,248),time);
        int count=0;
        for(unsigned j=0;j<ARRAYSIZE(data);j++){
            DWORD p=data[j],a=p>>24;
            REQUIRE((p&255)<=a&&((p>>8)&255)<=a&&((p>>16)&255)<=a);
            if(a)count++;
        }
        REQUIRE(!data[36*72+36]&&!data[0]&&(time==REC_CLICK_MS?count==0:count>0));
    }
    REQUIRE(recClickSurface()&&recClick.size==72&&!IsWindowVisible(recClick.window));
    REQUIRE((GetWindowLongW(recClick.window,GWL_EXSTYLE)&(WS_EX_TRANSPARENT|WS_EX_NOACTIVATE))==(WS_EX_TRANSPARENT|WS_EX_NOACTIVATE));
    recClicksStop();REQUIRE(!recClick.window&&!recClick.dc&&!recClick.bitmap&&!recClick.running);
    DestroyWindow(rec.panel);ZeroMemory(&rec,sizeof(rec));
    puts("S30-04 actual 150% ring surface, 22 animation frames, transparent center, clipped edge, pause, stop, no repeated press, resource cleanup OK");
    return 0;
}
int wmain(void){
    testing=TRUE;pvIsTest=TRUE;inst=GetModuleHandleW(NULL);
    REQUIRE(!bindings());REQUIRE(!startup());REQUIRE(!recording());
    return 0;
}
