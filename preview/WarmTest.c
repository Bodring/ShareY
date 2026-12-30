// Test the production IPC layout with a synthetic 3840 x 2160 frame. No
// desktop capture, input simulation, clipboard or access to the user profile.
#include <stddef.h>
#define wWinMain UnusedPreviewMain
#include "tray.c"
#undef wWinMain
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s (win32 %lu)\n",__LINE__,#x,GetLastError());return 1;}}while(0)
static int frames,finished,bad;
static ULONGLONG startedAt,readyAt,doneAt;
static void sampleMemory(const char *event){
    Stats app={0},child={0};
    if(!K32GetProcessMemoryInfo(GetCurrentProcess(),&app,sizeof(app))||
       (worker&&!K32GetProcessMemoryInfo(worker,&child,sizeof(child))))bad++;
    printf("%s worker.PWS=%.3f worker.commit=%.3f testHost.PWS=%.3f testHost.commit=%.3f MiB\n",
        event,child.privatews/1048576.,child.commit/1048576.,app.privatews/1048576.,app.commit/1048576.);
}
static LRESULT CALLBACK warmWnd(HWND w,UINT m,WPARAM a,LPARAM b){
    if((m==FRAME_READY||m==FINISHED)&&worker&&GetProcessId(worker)==(DWORD)a){
        Session *s=shot.ctl;
        if(m==FRAME_READY){
            readyAt=testMicros();
            frames++;
            if(!shot.bgra||(*(DWORD*)shot.bgra&0xFFFFFF)!=0x0c82c8)bad++;
            s->x=128;s->y=32;s->w=90;s->h=45;
            s->phase=CROPPED;sampleMemory("frame");
            return CROPPED;
        }
        if(s->state!=1||s->phase!=CROPPED)bad++;
        finished++;doneAt=testMicros();
        return 1;
    }
    return DefWindowProcW(w,m,a,b);
}
static void pump(void){
    MSG m;
    while(PeekMessageW(&m,NULL,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
}
static int runCase(HWND host,LPCWSTR exe,int keep,int seconds,int count){
    WCHAR path[MAX_PATH],args[MAX_PATH+200],num[16];
    REQUIRE(GetFullPathNameW(L"engine-test\\settings.ini",MAX_PATH,path,NULL));
    StringCchPrintfW(num,ARRAYSIZE(num),L"%d",seconds);
    REQUIRE(WritePrivateProfileStringW(L"Lite",L"KeepWarm",keep?L"1":L"0",path));
    REQUIRE(WritePrivateProfileStringW(L"Lite",L"WarmSeconds",num,path));
    frames=finished=bad=0;doneAt=readyAt=0;
    REQUIRE(makeSession());
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    shot.decision=CreateEventW(&sa,FALSE,FALSE,NULL);REQUIRE(shot.decision);
    DWORD pid=0;
    printf("KeepWarm=%d WarmSeconds=%d captures=%d\n",keep,seconds,count);sampleMemory("before");
    for(int i=0;i<count;i++){
        Session *s=shot.ctl;
        if(i)REQUIRE(InterlockedCompareExchange(&s->state,0,1)==1);
        *s=(Session){.width=3840,.height=2160,.cmd=109,.decision=(INT64)(INT_PTR)shot.decision};
        allocateCaptureFrame(s,i>0);REQUIRE(s->frame&&shot.bgra);
        startedAt=testMicros();
        if(i==0){
            STARTUPINFOW si={.cb=sizeof(si),.dwFlags=STARTF_USESHOWWINDOW,.wShowWindow=SW_HIDE};
            PROCESS_INFORMATION pi={0};
            REQUIRE(SUCCEEDED(StringCchPrintfW(args,ARRAYSIZE(args),L"\"%s\" --session-test %llu %llu %llu",exe,
                (UINT64)(UINT_PTR)host,(UINT64)(UINT_PTR)shot.section,(UINT64)(UINT_PTR)shot.wake)));
            REQUIRE(CreateProcessW(exe,args,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi));
            CloseHandle(pi.hThread);worker=pi.hProcess;pid=pi.dwProcessId;
        }else{
            REQUIRE(GetProcessId(worker)==pid&&WaitForSingleObject(worker,0)==WAIT_TIMEOUT);
            REQUIRE(SetEvent(shot.wake));
        }
        while((keep?finished:frames)<i+1&&testMicros()-startedAt<10000000){
            DWORD state=MsgWaitForMultipleObjectsEx(1,&worker,80,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            pump();if(state==WAIT_OBJECT_0||state==WAIT_FAILED)break;
        }
        REQUIRE(!bad&&frames==i+1&&readyAt>startedAt);
        REQUIRE(finished==(keep?i+1:0));
        printf("pass=%d pid=%lu frame_us=%llu\n",i+1,pid,readyAt-startedAt);
        dropPixels();REQUIRE(!shot.bgra&&!shot.pixels);
        if(keep){
            REQUIRE(WaitForSingleObject(worker,320)==WAIT_TIMEOUT);sampleMemory("idle_320ms");
        }else doneAt=readyAt;
    }
    DWORD code=99;
    REQUIRE(WaitForSingleObject(worker,seconds*1000+7000)==WAIT_OBJECT_0);
    ULONGLONG elapsed=(testMicros()-doneAt)/1000;
    REQUIRE(GetExitCodeProcess(worker,&code)&&code==0);
    printf("exit_ms=%llu exit_code=%lu captures=%d\n",elapsed,code,frames);
    if(!keep)REQUIRE(elapsed<1600);
    else if(seconds)REQUIRE(elapsed+60>=seconds*1000u&&elapsed<seconds*1000u+1600);
    else REQUIRE(elapsed>=940&&elapsed<4750);
    freeSession();sampleMemory("after_exit");
    REQUIRE(!bad&&!worker&&!shot.ctl&&!shot.decision);
    fflush(stdout);return 0;
}
int wmain(int argc,wchar_t **argv){
    REQUIRE(argc==2);
    testing=TRUE;
    WNDCLASSW cls={.lpfnWndProc=warmWnd,.hInstance=GetModuleHandleW(NULL),.lpszClassName=L"ShareY.Private.WarmTest"};
    REQUIRE(RegisterClassW(&cls));
    HWND host=CreateWindowW(cls.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,NULL,cls.hInstance,NULL);
    REQUIRE(host);
    for(int i=0;i<3;i++){
        printf("Run=%d\n",i+1);
        REQUIRE(!runCase(host,argv[1],0,2,1));
        REQUIRE(!runCase(host,argv[1],1,2,2));
        REQUIRE(!runCase(host,argv[1],1,0,1));
    }
    DestroyWindow(host);
    puts("PASS Synthetic native capture, reuse, disabled, fixed and automatic expiry");
    return 0;
}
