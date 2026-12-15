// Synthetic-only capture host. No desktop, microphone, speakers or global keys.
#define LITE_RECORD_SYNTHETIC
#define wWinMain UnusedMovieMain
#include "../tray.c"
#undef wWinMain
#define CHECK(expr) do{if(!(expr)){fprintf(stderr,"FAILED %d: %s (error %lu)\n",__LINE__,#expr,GetLastError());recRelease();return 1;}}while(0)
static void fixture(void){
    rec.panel=CreateWindowExW(0,REC_CLASS,L"",0,0,0,600,40,HWND_MESSAGE,NULL,inst,NULL);
    rec.area=(RECT){0,0,192,108};rec.scale=96;
}
static BOOL waitState(BOOL pause){
    ULONGLONG deadline=GetTickCount64()+12000;
    while(rec.panel&&GetTickCount64()<deadline){
        SendMessageW(rec.panel,WM_TIMER,2,0);
        if(pause&&rec.paused&&!rec.pausing)return TRUE;
        Sleep(10);
    }
    return !pause&&!rec.panel;
}
int wmain(int argc,WCHAR **argv){
    testing=TRUE;inst=GetModuleHandleW(NULL);
    CHECK(argc==4&&GetFullPathNameW(argv[1],MAX_PATH,engine,NULL));
    int mask=_wtoi(argv[2]),seconds=_wtoi(argv[3]);
    CHECK(mask>=0&&mask<=4&&seconds>=1&&seconds<=60);
    CHECK(GetFullPathNameW(L"movies",MAX_PATH,cfg.folder,NULL));
    WNDCLASSW wc={.hInstance=inst,.lpfnWndProc=recProc,.lpszClassName=REC_CLASS};
    CHECK(RegisterClassW(&wc));videoLoad(&cfg.video,NULL);
    videoSelect(&cfg.video,0,VID_SMALL);
    videoChange(&cfg.video,VID_MIC,mask&1);
    videoChange(&cfg.video,VID_SOUND,(mask>>1)&1);
    if(mask==4){
        videoChange(&cfg.video,VID_HEVC,1);videoChange(&cfg.video,VID_BITRATE,2);
        fixture();recTestDiskFull=TRUE;
        CHECK(!recLaunch()&&rec.failure==44&&!rec.process);
        DestroyWindow(rec.panel);recTestDiskFull=FALSE;
        fixture();recTestDenied=TRUE;videoChange(&cfg.video,VID_MIC,1);
        CHECK(!recLaunch()&&rec.failure==43&&!rec.process);
        DestroyWindow(rec.panel);recTestDenied=FALSE;videoChange(&cfg.video,VID_MIC,0);
        puts("Low storage and denied audio refused before capture OK");
    }
    recTestDuration=seconds+10;
    fixture();CHECK(rec.panel&&recLaunch());rec.state=REC_LIVE;
    CHECK(WaitForSingleObject(rec.process,seconds*1000)==WAIT_TIMEOUT);
    recPause();CHECK(waitState(TRUE)&&!rec.process&&!recAudio);
    ULONGLONG frozen=recTime();Sleep(900);CHECK(recTime()==frozen);
    recPause();CHECK(!rec.paused&&rec.process);
    CHECK(WaitForSingleObject(rec.process,seconds*1000)==WAIT_TIMEOUT);
    WCHAR target[MAX_PATH],folder[MAX_PATH];wcscpy(target,rec.output);wcscpy(folder,rec.stagingDir);
    ULONGLONG stop=GetTickCount64();recStop();CHECK(waitState(FALSE));
    CHECK(!errors&&fileExists(target)&&!dirExists(folder)&&MoveFileW(target,L"result.mp4"));
    printf("sources=%d active=%d s stop=%llu ms pause/resume and join OK\n",mask,seconds*2,GetTickCount64()-stop);
    if(mask==4){
        fixture();CHECK(recLaunch());rec.state=REC_LIVE;Sleep(800);recPause();CHECK(waitState(TRUE));
        wcscpy(folder,rec.stagingDir);recCancel();CHECK(waitState(FALSE)&&!dirExists(folder));
        videoChange(&cfg.video,VID_HEVC,0);videoChange(&cfg.video,VID_BITRATE,0);
        fixture();CHECK(recLaunch());rec.state=REC_LIVE;Sleep(2400);
        // Close the kill-on-close job as on an abrupt tray exit.
        wcscpy(folder,rec.stagingDir);DestroyWindow(rec.panel);
        CHECK(dirExists(folder));puts("Cancel while paused and interrupted fragmented MP4 OK");
    }
    return 0;
}
