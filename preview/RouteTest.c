// Standalone fixture only. No second application window or system hotkeys.
#include "PrivateClipboard.h"
static int clipWatches;
static BOOL clipDeny;
static BOOL fakeWatch(HWND w){if(!w||clipDeny)return FALSE;clipWatches++;return TRUE;}
static BOOL fakeUnwatch(HWND w){if(!w)return FALSE;clipWatches--;return TRUE;}
#define AddClipboardFormatListener fakeWatch
#define RemoveClipboardFormatListener fakeUnwatch
#define wWinMain UnusedRoutes
#include "../tray.c"
#undef wWinMain
#include <assert.h>
static int target,seen,errors,statuses,timings;
static DWORD expired;
static void WINAPI observe(int type,int a,int b,LPCWSTR text){
    (void)b;(void)text;
    if(type==PV_ERROR)errors++;
    if(type==PV_CLIP_EXPIRED)expired=(DWORD)b;
    if(type==PV_STATUS){assert(text&&!wcscmp(text,noticeWord(NT_TEXT)));statuses++;}
    if(type==PV_SHOW){target=a;seen++;}
    if(type==PV_SYSTEM_RESULT){
        assert(text&&!wcscmp(text,L"\n10000,2000,3000,4000,5000"));timings++;
    }
}
int wmain(void){
    testing=TRUE;pvIsTest=TRUE;inst=GetModuleHandleW(NULL);
    assert(paths()&&loadIcons()&&lookSelfTest());
    pvNotify=observe;
    assert(PV_ACTION==1&&PV_APPLY==2&&PV_EDITOR==4&&PV_BAR==21);
    assert(PV_READY==1&&PV_CLIP_BYTES==12&&PV_BAR_RESULT==21);
    HWND w=trayWnd=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,NULL,inst,NULL);
    assert(w);
    pvHost=w;board.sequence=42;
    assert(!PV_WatchClip(0)&&!PV_WatchClip(43)&&!clipWatches);
    clipDeny=TRUE;assert(!PV_WatchClip(42));clipDeny=FALSE;
    assert(PV_WatchClip(42)&&PV_WatchClip(42)&&clipWatches==1);
    proc(w,WM_CLIPBOARDUPDATE,0,0);assert(!expired&&clipWatches==1);
    board.sequence=0xf1234567u;assert(PV_WatchClip(board.sequence)&&clipWatches==1);
    board.sequence++;proc(w,WM_CLIPBOARDUPDATE,0,0);
    assert(expired==0xf1234567u&&!clipWatches&&!pvClipVersion);
    assert(PV_WatchClip(board.sequence)&&clipWatches==1);
    pvUnwatchClip(w,FALSE);assert(expired==0xf1234567u&&!clipWatches);
    pvHost=NULL;board.sequence=0;
    for(UINT id=105;id<=107;id++){runItem(w,id);assert(target==(int)id&&!mainWnd);}
    runItem(w,117);assert(target==117&&!mainWnd);
    runItem(w,RECENT_KEYS);assert(target==105&&!mainWnd);
    proc(w,REOPEN,108,0);assert(target==108&&!mainWnd);
    proc(w,REOPEN,109,0);assert(target==109&&!mainWnd);
    proc(w,REOPEN,0,0);assert(target==0&&!mainWnd&&seen==8);
    PVRequest removed={.op=3};
    pvProcess(&removed);assert(!mainWnd&&seen==8);
    PVRequest obsolete={.op=23,.a=1};
    pvProcess(&obsolete);assert(!toast.w);
    feedback(noticeWord(NT_TEXT),NULL,-1,FALSE);
    assert(!toast.w&&statuses==1);
    feedback(noticeWord(NT_COLOR),L"#112233",2,FALSE);
    assert(!toast.w&&statuses==1);
    puts("S01-03/04 S10-03 no success or tray toast, OCR routed to inline status OK");
    feedback(L"QA",L"Preview",10,TRUE);
    assert(toast.w&&!IsWindowVisible(toast.w));
    toast.action=(RECT){0,0,20,20};
    SendMessageW(toast.w,WM_LBUTTONUP,0,MAKELPARAM(4,4));
    assert(!toast.w&&!mainWnd&&target==210&&seen==9);
    runItem(w,116);assert(target==116&&!mainWnd&&seen==10);
    proc(w,REOPEN,116,0);assert(target==116&&!mainWnd&&seen==11);
    puts("S13 browser commands and single instance reopen route to General OK");
    recentTimes.frame=10000;recentTimes.clipboard=2000;recentTimes.png=3000;recentTimes.preview=4000;recentTimes.saved=5000;
    PVRequest reportRequest={.op=PV_SYSTEM};pvProcess(&reportRequest);assert(timings==1);
    puts("S04-07 frame, clipboard, PNG, preview and save timings sent in UI order OK");
    CaptureDisplay d;assert(displayAtPointer(&d)&&displayMatches(&d));
    int prior=rawActions;
    PVRequest *shotRequest=calloc(1,sizeof(PVRequest)+sizeof(d.info.szDevice));
    assert(shotRequest);
    shotRequest->op=PV_ACTION;shotRequest->a=SY_MONITOR;shotRequest->handle=(INT_PTR)d.handle;
    StringCchCopyW(shotRequest->text,ARRAYSIZE(d.info.szDevice),d.info.szDevice);
    pvProcess(shotRequest);
    assert(!errors&&rawActions==prior+1&&selectedDisplay.handle==d.handle&&displayMatches(&selectedDisplay));
    shotRequest->text[0]=0;pvProcess(shotRequest);
    assert(errors==1&&rawActions==prior+1);
    shotRequest->handle=0;shotRequest->a=SY_WINDOW;pvProcess(shotRequest);
    assert(errors==2&&rawActions==prior+1);
    shotRequest->a=SY_REGION;pvProcess(shotRequest);
    assert(errors==2&&rawActions==prior+2&&!shot.busy);
    free(shotRequest);
    puts("S07-01/02/03 synthetic dispatch to one display and region, stale display/window rejected, toast 210 OK");
    Settings local=cfg;
    assert(!pvNumber(&local,L"Keys",1)&&!pvNumber(&local,L"Scale",900));
    assert(!pvNumber(&local,L"Folder",1)&&!pvNumber(&local,L"CaptureDelay",11));
    assert(pvNumber(&local,L"Cursor",1)&&local.v[CURSOR]);
    assert(pvNumber(&local,L"WarmSeconds",10)&&local.v[WARM_SECONDS]==10);
    assert(CreateDirectoryW(dataDir,NULL)||GetLastError()==ERROR_ALREADY_EXISTS);
    const LANGID ids[]={0x0419,0x0409,0x0809,0x0407,0x0807,0x0c0a,0x080a,0x040c,0x0c0c,0x0804,0x0404,0x0411,0x0410};
    const int mapped[]={0,1,1,2,2,3,3,4,4,5,5,1,1};
    for(unsigned k=0;k<ARRAYSIZE(ids);k++)assert(languageForWindowsUI(ids[k])==mapped[k]);
    assert(systemLanguage()==languageForWindowsUI(GetUserDefaultUILanguage()));
    puts("Windows display language: 13 locale IDs, regional variants and English fallback OK");
    int faces[]={11,0,16,5,25,18,19,22,10};
    for(int lang=0;lang<6;lang++)for(unsigned j=0;j<ARRAYSIZE(faces);j++){
        int body=faces[j],head=faces[(j+1)%ARRAYSIZE(faces)];
        WCHAR section[128];
        StringCchPrintfW(section,ARRAYSIZE(section),L"LanguageId=%d\nFontIndex=%d\nHeadingFontIndex=%d\n",lang,body,head);
        int n=lstrlenW(section);for(int k=0;k<n;k++)if(section[k]=='\n')section[k]=0;
        assert(WritePrivateProfileSectionW(L"Lite",section,ini));
        readPrefs();
        assert(cfg.v[LANG_OPT]==lang&&cfg.v[FACE_OPT]==body&&cfg.v[HEAD_FACE]==head);
    }
    puts("54 font reloads, independent body and heading, six languages OK");
    WCHAR sound[MAX_PATH];
    for(int bits=0;bits<4;bits++){
        cfg.v[ACTION_SOUND]=bits&1;cfg.v[CAPTURE_SOUND]=bits>>1;
        assert(!!liteSoundPath(TRUE,sound)==(bits>>1));
        if(bits&2)assert(!wcscmp(PathFindFileNameW(sound),L"CaptureSound.wav"));
        assert(!!liteSoundPath(FALSE,sound)==(bits&1));
        if(bits&1)assert(!wcscmp(PathFindFileNameW(sound),L"ActionCompletedSound.wav"));
    }
    puts("S11-03 independent capture and action sound settings, actual bundled paths OK");
    pvNotify=NULL;DestroyWindow(w);
    puts("S01-10 tray 105/106/107/117, recent keys, reopen, reserved opcode, settings limits OK");
    return 0;
}
