#pragma once
// Part of RecordingShadeTest.c. These checks also run with --resources
// without creating a desktop, connecting to a device or opening a user file.
static int verifyChildHandles(LPCWSTR ready,LPCWSTR release){
    HANDLE a=(HANDLE)(UINT_PTR)_wcstoui64(ready,NULL,10);
    HANDLE b=(HANDLE)(UINT_PTR)_wcstoui64(release,NULL,10);
    return SetEvent(a)&&WaitForSingleObject(b,5000)==WAIT_OBJECT_0?0:1;
}
static int checkInheritance(void){
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    HANDLE a=CreateEventW(&sa,TRUE,FALSE,NULL),b=CreateEventW(&sa,TRUE,FALSE,NULL);
    HANDLE reader=NULL,writer=NULL;
    CHECK(a&&b&&CreatePipe(&reader,&writer,&sa,0));
    WCHAR self[MAX_PATH],args[MAX_PATH+96];
    DWORD n=GetModuleFileNameW(NULL,self,MAX_PATH);CHECK(n&&n<MAX_PATH);
    CHECK(SUCCEEDED(StringCchPrintfW(args,ARRAYSIZE(args),L"\"%s\" --child %llu %llu",self,
        (UINT64)(UINT_PTR)a,(UINT64)(UINT_PTR)b)));
    HANDLE inherit[]={NULL,a,NULL,b};
    PROCESS_INFORMATION child={0};
    CHECK(startCaptureProcess(self,args,CREATE_NO_WINDOW,(STARTUPINFOW){0},inherit,ARRAYSIZE(inherit),&child));
    // With the child still alive, closing our writer must leave no other
    // open writer. An inherited copy would keep this pipe connected.
    CloseHandle(writer);
    CHECK(WaitForSingleObject(a,5000)==WAIT_OBJECT_0);
    DWORD code=1,available=0;
    BOOL disconnected=!PeekNamedPipe(reader,NULL,0,NULL,&available,NULL)&&GetLastError()==ERROR_BROKEN_PIPE;
    CHECK(SetEvent(b));
    CHECK(WaitForSingleObject(child.hProcess,5000)==WAIT_OBJECT_0);
    CHECK(GetExitCodeProcess(child.hProcess,&code));
    if(code)fwprintf(stderr,L"Handle probe exited %lu, %s\n",code,args);
    CHECK(!code);
    CHECK(disconnected);
    CloseHandle(reader);CloseHandle(child.hThread);CloseHandle(child.hProcess);CloseHandle(a);CloseHandle(b);
    return 0;
}
static int checkAudioShutdown(void){
    CHECK(raSamples(10000000)==RA_RATE&&raSamples(-5000000)==-RA_RATE/2);
    CHECK(raSamples(INT64_MAX)>0&&raSamples(INT64_MIN)<0);
    HANDLE reader=NULL,writer=NULL,workerHandle=NULL;
    driverGate=CreateEventW(NULL,TRUE,FALSE,NULL);
    CHECK(driverGate&&CreatePipe(&reader,&writer,NULL,0));
    CHECK(raPrepare(&writer,TRUE,TRUE)&&!writer&&recAudio);
    CHECK(DuplicateHandle(GetCurrentProcess(),recAudio->thread,GetCurrentProcess(),&workerHandle,SYNCHRONIZE,FALSE,0));
    ULONGLONG start=GetTickCount64();
    CHECK(!raClose()&&!recAudio&&GetTickCount64()-start<5500);
    CHECK(WaitForSingleObject(workerHandle,0)==WAIT_TIMEOUT);
    HANDLE otherReader=NULL;
    CHECK(CreatePipe(&otherReader,&writer,NULL,0));
    CHECK(!raPrepare(&writer,TRUE,TRUE)&&writer&&!recAudio);
    SetEvent(driverGate);
    CHECK(WaitForSingleObject(workerHandle,2500)==WAIT_OBJECT_0);
    recDrop(&reader);recDrop(&workerHandle);recDrop(&driverGate);
    CHECK(raPrepare(&writer,TRUE,TRUE)&&!writer&&raClose());
    recDrop(&otherReader);
    return 0;
}
static int checkMappings(void){
    const int width=256,height=128;
    Session frame={.width=width,.height=height};
    shot.ctl=&frame;
    HANDLE shortMap=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,4096,NULL);
    HANDLE exact=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,width*height*4,NULL);
    CHECK(shortMap&&exact);
    denyMappedDib=TRUE;
    CHECK(!mapFrame(shortMap)&&!shot.bgra&&!shot.dib&&!shot.source);
    CHECK(mapFrame(exact)&&shot.bgra&&!shot.source&&!shot.dib);
    CHECK(!mapFrame(exact));
    dropPixels();denyMappedDib=FALSE;
    CHECK(mapFrame(exact)&&shot.bgra&&shot.source&&shot.dib);
    dropPixels();frame.width=INT32_MAX;
    CHECK(!mapFrame(exact)&&!shot.bgra&&!shot.source);
    shot.ctl=NULL;CloseHandle(shortMap);CloseHandle(exact);
    RecSurface s={0};
    CHECK(!recMakeSurface(&s,65536,100)&&!recMakeSurface(&s,8193,8192)&&!s.dc&&!s.bitmap);
    CHECK(recMakeSurface(&s,70,49)&&!recMakeSurface(&s,73,48)&&s.size.cx==70);
    recDropSurface(&s);recDropSurface(&s);
    CHECK(!s.pixels&&!s.dc&&!s.bitmap);
    return 0;
}
static INT64 rectPixels(RECT r){
    return ((INT64)r.right-r.left)*((INT64)r.bottom-r.top);
}
static int checkScreens(void){
    const RECT screens[]={{-7680,-640,0,3680},{0,0,3840,2160},{3840,-1720,6000,2120},{1160,-3120,3720,-1680}};
    RECT huge={LONG_MIN,0,LONG_MAX,1080},normal={0,0,1920,1080},relative;
    CHECK(!recValidTarget(huge,huge,huge));
    CHECK(!singleDisplayBounds(huge,normal,2,&relative));
    CHECK(!validRegion(normal,(RECT){5,0,LONG_MIN,21}));
    rec.area=huge;WCHAR codec[480];CHECK(!recEncodeArgs(codec,ARRAYSIZE(codec),FALSE,&cfg.video));
    rec.area=(RECT){0};
    for(int i=0;i<1250;i++){
        LONG x=(i*619)%16000-9000,y=(i*719)%8100-3900;
        RECT area={x,y,x+8+(i*383)%9100,y+8+(i*263)%4200};
        for(size_t j=0;j<ARRAYSIZE(screens);j++)for(int style=0;style<4;style++){
            RECT display=screens[j],cut,outer=area,visible;
            RecBands plan={0};recPlanBands(&plan,display,area,style&1,style&2);
            if(!IntersectRect(&cut,&display,&area)){CHECK(plan.count==0);continue;}
            if(style&1)InflateRect(&outer,1,1);
            CHECK(IntersectRect(&visible,&display,&outer)&&plan.count<=8);
            INT64 expected=rectPixels((style&2)?display:visible)-rectPixels(cut),covered=0;
            for(int k=0;k<plan.count;k++){
                RECT r=plan.band[k].box,clip;
                CHECK(IntersectRect(&clip,&r,&display)&&EqualRect(&clip,&r));
                CHECK(!IntersectRect(&clip,&r,&area));
                for(int m=0;m<k;m++)CHECK(!IntersectRect(&clip,&r,&plan.band[m].box));
                if(plan.band[k].edge)CHECK(r.right-r.left==1||r.bottom-r.top==1);
                covered+=rectPixels(r);
            }
            CHECK(covered==expected);
        }
    }
    puts("20000 layouts: mixed portrait, landscape, gaps, negative origins, exact coverage and no overlap");
    return 0;
}
static int resourceChecks(void){
    CHECK(!checkScreens()&&!checkInheritance()&&!checkMappings());
    DWORD start=0,end=0,gdi=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    CHECK(GetProcessHandleCount(GetCurrentProcess(),&start));
    for(int i=0;i<128;i++)CHECK(!checkMappings());
    CHECK(!checkAudioShutdown());
    CHECK(GetProcessHandleCount(GetCurrentProcess(),&end)&&end<=start);
    CHECK(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=gdi);
    printf("128 mapping retries, bounded audio shutdown and child handle isolation OK. Handles %lu -> %lu\n",start,end);
    return 0;
}
