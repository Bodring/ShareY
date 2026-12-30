// Hidden windows and generated colors. Never samples a desktop pixel, moves
// the pointer, takes mouse capture or writes to the Windows clipboard.
#define PREVIEW_PICK_TEST
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#define COBJMACROS
#include <windows.h>
#include <stdio.h>
static POINT testCursorPoint;
static volatile LONG calls;
static HANDLE firstStarted,releaseRead,firstFinished;
static COLORREF expectedPixel(POINT pt){return RGB(pt.x&255,pt.y&255,(pt.y+pt.x)&255);}
static COLORREF testReadPixel(POINT pt){
    if(InterlockedIncrement(&calls)==1){
        SetEvent(firstStarted);
        if(WaitForSingleObject(releaseRead,4000)!=WAIT_OBJECT_0)return CLR_INVALID;
        SetEvent(firstFinished);
    }
    return expectedPixel(pt);
}
#define wWinMain UnusedPreviewMain
#include "tray.c"
#undef wWinMain
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAILED line %d: %s (win32=%lu)\n",__LINE__,#x,GetLastError());return 1;}}while(0)
static void pump(int ms){
    MSG msg;ULONGLONG until=GetTickCount64()+ms;
    do{
        while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE))DispatchMessageW(&msg);
        Sleep(1);
    }while(GetTickCount64()<until);
}
static int checkPickerText(HWND w){
    // Load only the bundled fonts in this test process. QA binaries and the
    // staged runtime are siblings, regardless of the caller's working folder.
    WCHAR path[MAX_PATH];DWORD n=GetModuleFileNameW(NULL,path,ARRAYSIZE(path));
    CHECK(n&&n<ARRAYSIZE(path));
    WCHAR *tail=wcsrchr(path,L'\\');CHECK(tail);
    static const LPCWSTR files[]={L"Inter-Regular.ttf",L"Inter-SemiBold.ttf",L"IBMPlexSans-Regular.ttf",
        L"IBMPlexSans-SemiBold.ttf",L"JetBrainsMono-Regular.ttf",L"JetBrainsMono-SemiBold.ttf"};
    for(unsigned i=0;i<ARRAYSIZE(files);i++){
        CHECK(SUCCEEDED(StringCchPrintfW(tail,ARRAYSIZE(path)-(tail-path),L"\\..\\run\\Fonts\\%s",files[i])));
        CHECK(AddFontResourceExW(path,FR_PRIVATE|FR_NOT_ENUM,NULL));
    }
    int faces[]={11,16,19,5,10,24};
    int count=0;
    privateFont(24,TRUE);
    for(int preset=0;preset<3;preset++){
        pvStyle=pvInitialMetrics();
        if(preset){
            pvStyle.values[pvUI_body]=2000;pvStyle.values[pvUI_caption]=1900;
            pvStyle.values[pvUI_text]=12500;pvStyle.values[pvUI_tracking]=80;
            pvStyle.values[pvUI_lineSpace]=preset==1?100:1000;
            pvStyle.values[pvUI_density]=preset==1?8000:12000;
            pvStyle.values[pvUI_captionWeight]=preset==1?60000:40000;
        }
        for(unsigned f=0;f<ARRAYSIZE(faces);f++)for(unsigned lang=0;lang<LANG_COUNT;lang++){
            cfg.v[FACE_OPT]=faces[f];currentLanguage=lang;
            for(UINT scale=96;scale<=240;scale+=24){
                RECT screen=preset==2?(RECT){-600,-1024,0,0}:(RECT){0,0,1920,1080};
                colorPick.dpi=scale;pvChooseInk=preset==2;
                cfg.hdr.format=preset==0?1:2;
                pvPickMeasure(w,scale,screen);
                SIZE size=pvPick.size;RECT a=pvPick.value,b=pvPick.hint;
                CHECK(pvPick.buffer&&colorPick.font&&pvPick.caption&&a.left==b.left&&a.right==b.right);
                CHECK(size.cx<=screen.right-screen.left&&size.cy<(screen.bottom-screen.top)/2);
                CHECK(pvPick.swatch.right<a.left&&a.top>0&&a.bottom<b.top&&b.bottom<size.cy&&b.right<size.cx);
                CHECK(abs(a.top+a.bottom+b.top+b.bottom-2*size.cy)<=2);
                CHECK((lstrcmpW(pvPickHelp(),T(41))!=0)==pvChooseInk);
                SIZE help=pvPickLine(pvPick.buffer,pvPick.caption,pvPickHelp(),NULL,0);
                CHECK(help.cx<=b.right-b.left&&help.cy<=b.bottom-b.top);
                COLORREF samples[]={CLR_INVALID,RGB(8,20,77),RGB(255,244,248),RGB(201,250,184),RGB(254,254,254)};
                for(unsigned i=0;i<ARRAYSIZE(samples);i++){
                    WCHAR text[PICKED_TEXT];pickedString(samples[i],pvPickFormat(),text);
                    if(pvChooseInk)CHECK(text[0]==L'#');
                    SIZE t=pvPickLine(pvPick.buffer,colorPick.font,i?text:T(40),NULL,0);
                    CHECK(t.cx<=a.right-a.left&&t.cy<=a.bottom-a.top);
                }
                BOOL above=FALSE;
                for(int k=0;k<20;k++){
                    POINT p={screen.right-1,screen.top+MulDiv(k,screen.bottom-screen.top-1,19)};
                    RECT r=pvPickPlacement(p,screen,size,scale,&above);
                    CHECK(!PtInRect(&r,p)&&r.left>=screen.left&&r.bottom<=screen.bottom);
                }
                count++;
            }
        }
    }
    pvPickRelease();privateFont(24,FALSE);pvChooseInk=FALSE;
    CHECK(!pvPick.buffer&&!pvPick.page&&!pvPick.caption&&!colorPick.font);
    for(unsigned i=0;i<ARRAYSIZE(files);i++){
        CHECK(SUCCEEDED(StringCchPrintfW(tail,ARRAYSIZE(path)-(tail-path),L"\\..\\run\\Fonts\\%s",files[i])));
        CHECK(RemoveFontResourceExW(path,FR_PRIVATE|FR_NOT_ENUM,NULL));
    }
    printf("%d font, locale, DPI and density combinations, both lines fit and no overlap OK\n",count);
    return 0;
}
int wmain(void){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    inst=GetModuleHandleW(NULL);testing=FALSE;
    cfg.v[THEME]=14;cfg.v[MODE]=2;
    cfg.v[PAPER]=cfg.v[INK]=cfg.v[ACCENT]=16777216;
    firstStarted=CreateEventW(NULL,TRUE,FALSE,NULL);
    releaseRead=CreateEventW(NULL,TRUE,FALSE,NULL);
    firstFinished=CreateEventW(NULL,TRUE,FALSE,NULL);
    WNDCLASSW wc={.hInstance=inst,.lpfnWndProc=pickerProc,.lpszClassName=L"ShareY_Preview_Picker_Test"};
    CHECK(RegisterClassW(&wc));
    HWND w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"",WS_POPUP,0,0,1,1,NULL,NULL,inst,NULL);
    CHECK(w&&!IsWindowVisible(w));
    testCursorPoint=(POINT){14,14};pvPickStart(w);
    CHECK(WaitForSingleObject(firstStarted,1000)==WAIT_OBJECT_0);
    LONG firstToken=pvPick.token;
    int lagged=0;
    ULONGLONG then=GetTickCount64();
    for(int i=0;i<120;i++){
        testCursorPoint=(POINT){10+i*11,20+i*5};
        updatePicker(w);
        RECT actual;CHECK(GetWindowRect(w,&actual));
        if(actual.left!=testCursorPoint.x+24||actual.top!=testCursorPoint.y+24)lagged++;
        if(i%4==0)Sleep(3);
    }
    CHECK(!lagged&&calls==1&&WaitForSingleObject(firstFinished,0)==WAIT_TIMEOUT);
    printf("120/120 moves while first sample blocked, elapsed %llu ms, one pending sample OK\n",GetTickCount64()-then);
    testCursorPoint=(POINT){699,322};
    pump(75);
    RECT card;CHECK(GetWindowRect(w,&card));CHECK(card.left==723&&card.top==346);
    CHECK(calls==1);puts("timer follows latest position without a mouse message OK");
    CHECK(pvPickConfirm(w)==expectedPixel(testCursorPoint)&&calls==2);
    puts("confirmation reads current pointer even while cached preview is stale OK");
    SetEvent(releaseRead);
    CHECK(WaitForSingleObject(firstFinished,1000)==WAIT_OBJECT_0);
    pump(180);
    CHECK(colorPick.color==expectedPixel(testCursorPoint));
    CHECK(calls>=3&&calls<10);
    PostMessageW(w,PV_PICK_READY,(WPARAM)(DWORD)firstToken,RGB(0,0,0));pump(35);
    CHECK(colorPick.color==expectedPixel(testCursorPoint));
    puts("latest-point resampling, coalescing, late completion rejected OK");
    int total=0;
    for(UINT scale=96;scale<=240;scale+=24){
        RECT screens[]={{0,0,1920,1080},{-1080,-1360,0,1200},{-2560,0,0,1440},{50,-768,1074,0}};
        for(int m=0;m<4;m++){
            RECT s=screens[m];BOOL above=FALSE;
            for(int i=0;i<800;i++){
                POINT p={s.left+MulDiv(i,s.right-s.left-1,799),s.top+MulDiv(i,s.bottom-s.top-1,799)};
                SIZE size={MulDiv(251,scale,96),MulDiv(64,scale,96)};
                RECT r=pvPickPlacement(p,s,size,scale,&above);
                CHECK(r.left>=s.left&&r.top>=s.top&&r.right<=s.right&&r.bottom<=s.bottom&&!PtInRect(&r,p));
                CHECK(r.right-r.left==MulDiv(251,scale,96)&&r.bottom-r.top==MulDiv(64,scale,96));total++;
            }
        }
    }
    printf("%d edge placements at 100..250%% DPI across four landscape/portrait layouts OK\n",total);
    BOOL above=FALSE;RECT screen={0,0,1920,1080};
    SIZE base={251,64};
    pvPickPlacement((POINT){150,993},screen,base,96,&above);CHECK(above);
    pvPickPlacement((POINT){150,991},screen,base,96,&above);CHECK(above);
    pvPickPlacement((POINT){150,971},screen,base,96,&above);CHECK(!above);
    KillTimer(w,PV_PICK_TIMER);
    CHECK(checkPickerText(w)==0);
    SendMessageW(w,WM_KEYDOWN,VK_ESCAPE,0);
    CHECK(!colorPick.hwnd&&!IsWindow(w)&&!pvPick.placed&&recentColorCount==0);
    CloseHandle(firstStarted);CloseHandle(releaseRead);CloseHandle(firstFinished);
    puts("hysteresis, Escape, teardown, no clipboard/history on cancel OK");return 0;
}
