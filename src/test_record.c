// Build separately, with the same libraries as tray.c and -municode.
#define LITE_RECORD_SYNTHETIC
#define wWinMain TestTrayEntry
#include "tray.c"
#undef wWinMain
// Test real FFmpeg on generated frames. These windows can only receive messages,
// no real hotkeys are registered, and the user's screen and files are untouched.
int wmain(int argc,wchar_t **argv){
    testing=TRUE;
    inst=GetModuleHandleW(NULL);
    videoLoad(&cfg.video,NULL);
    if(videoValue(&cfg.video,VID_MP4_FPS)!=30||videoValue(&cfg.video,VID_GIF_FPS)!=12||
       videoValue(&cfg.video,VID_MP4_CRF)!=23||videoValue(&cfg.video,VID_GIF_COLORS)!=128||
       videoValue(&cfg.video,VID_MP4_WIDTH)!=1600||videoValue(&cfg.video,VID_GIF_WIDTH)!=800||
       !videoValue(&cfg.video,VID_FRAME)||!videoValue(&cfg.video,VID_SHADE)||
       videoPointer(&cfg.video,FALSE)||!videoPointer(&cfg.video,TRUE))return 17;
    for(int gif=0;gif<=1;gif++){
        VideoPrefs v=cfg.video;
        videoSelect(&v,gif,VID_SMALL);
        RECT original={-1600,-900,320,180};rec.area=original;
        WCHAR codec[300];
        if(!recEncodeArgs(codec,ARRAYSIZE(codec),gif,&v)||!EqualRect(&rec.area,&original)||
           !wcsstr(codec,gif?L"scale=480:270:flags=lanczos":L"scale=960:540:flags=lanczos"))return 24;
        videoChange(&v,videoFields[gif][0],25);
        if(v.value[VID_MP4_PRESET+gif]!=VID_CUSTOM||v.value[VID_GIF_PRESET-gif]!=VID_BALANCED)return 25;
        videoSelect(&v,gif,VID_HIGH);videoSelect(&v,gif,VID_CUSTOM);
        if(v.value[videoFields[gif][0]]!=25)return 26;
    }
    recordCommand(112);
    if(recordActive())return 11;
    if(!GetFullPathNameW(argc>1?argv[1]:L"engine\\LiteCapture.exe",MAX_PATH,engine,NULL))return 10;
    if(!GetFullPathNameW(L"Снимки с пробелом",MAX_PATH,cfg.folder,NULL))return 9;
    WNDCLASSW wc={0};wc.hInstance=inst;wc.lpfnWndProc=recProc;wc.lpszClassName=REC_CLASS;
    if(!RegisterClassW(&wc))return 12;
    cfg.video.value[VID_DELAY]=3;
    rec.panel=CreateWindowExW(0,REC_CLASS,L"",0,0,0,208,70,HWND_MESSAGE,NULL,inst,NULL);
    if(!rec.panel)return 18;
    rec.desktop=(RECT){0,0,800,600};rec.scale=96;
    recSelect((RECT){18,20,512,368});
    if(!rec.panel||rec.state!=REC_WAIT||rec.countdown!=3||rec.process||rec.ownsStage)return 19;
    recDelayTick(rec.deadline-1001);if(rec.countdown!=2)return 20;
    recDelayTick(rec.deadline-1000);if(rec.countdown!=1)return 21;
    SendMessageW(rec.panel,WM_KEYDOWN,VK_ESCAPE,0);
    if(recordActive()||rec.ownsStage||recordTestSounds||errors)return 22;
    puts("Countdown 3,2,1 and Esc before encoding OK");
    cfg.video.value[VID_DELAY]=0;
    for(int i=0;i<6;i++){
        rec.panel=CreateWindowExW(0,REC_CLASS,L"",0,0,0,422,36,HWND_MESSAGE,NULL,inst,NULL);
        if(!rec.panel)return 13;
        rec.area=(RECT){-200,-100,121,81};
        rec.gif=i%2;rec.scale=96;
        int quality=rec.gif?VID_GIF_COLORS:VID_MP4_CRF,rate=rec.gif?VID_GIF_FPS:VID_MP4_FPS;
        videoSelect(&cfg.video,rec.gif,i/2);
        WCHAR codec[300],needle[48];
        StringCchPrintfW(needle,ARRAYSIZE(needle),rec.gif?L"max_colors=%d[":L"-crf %d ",cfg.video.value[quality]);
        if(!recEncodeArgs(codec,ARRAYSIZE(codec),rec.gif,&cfg.video)||!wcsstr(codec,needle)||
           wcsstr(codec,L"flags=lanczos"))return 23;
        if(!recLaunch()){printf("Launch failed, win32 %lu\n",GetLastError());return 3;}
        rec.state=REC_LIVE;rec.keyEsc=rec.keyEnter=TRUE;
        WCHAR target[MAX_PATH],directory[MAX_PATH],temporary[MAX_PATH];
        StringCchCopyW(target,MAX_PATH,rec.output);StringCchCopyW(directory,MAX_PATH,rec.stagingDir);
        StringCchCopyW(temporary,MAX_PATH,rec.stage);
        if(WaitForSingleObject(rec.process,850)!=WAIT_TIMEOUT){puts("Exited too soon");return 4;}
        if(fileExists(target)||!dirExists(directory))return 14;
        BOOL cancel=i==2||i==3||i==5;
        int expected=recordTestSounds+!cancel;
        if(i<4)SendMessageW(rec.panel,WM_HOTKEY,cancel?REC_KEY_ESC:REC_KEY_ENTER,MAKELPARAM(0,cancel?VK_ESCAPE:VK_RETURN));
        else SendMessageW(rec.panel,WM_KEYDOWN,cancel?VK_ESCAPE:VK_RETURN,i==4?1L<<24:0);
        if(rec.state!=REC_SAVING||rec.cancelled!=cancel||rec.keyEsc||rec.keyEnter)return 15;
        // The first decision is final, even if the opposite key was queued.
        SendMessageW(rec.panel,WM_KEYDOWN,cancel?VK_RETURN:VK_ESCAPE,0);
        if(rec.cancelled!=cancel)return 16;
        if(WaitForSingleObject(rec.process,3500)!=WAIT_OBJECT_0){puts("Did not stop after q");recRelease();return 5;}
        DWORD code;GetExitCodeProcess(rec.process,&code);
        SendMessageW(rec.panel,WM_TIMER,2,0);
        if(code||recordActive()||errors||recordTestSounds!=expected)return 6;
        if(!!fileExists(target)==!!cancel||dirExists(directory)||fileExists(temporary))return 7;
        printf("%s %d fps quality %d %s %s OK; no staging artifacts\n",i%2?"GIF":"MP4",cfg.video.value[rate],
            cfg.video.value[quality],i<4?"WM_HOTKEY":"WM_KEYDOWN",cancel?"Esc discarded":"Enter saved");
    }
    recordShutdown();return 0;
}
