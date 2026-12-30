// Use the real recorder, its snapshot and its encoder command on generated
// frames. All windows are message-only. No capture device or microphone.
#define wmain originalMovieCheck
#include "tests/movie.c"
#undef wmain
int wmain(int argc,WCHAR **argv){
    testing=TRUE;inst=GetModuleHandleW(NULL);
    CHECK(argc==2&&GetFullPathNameW(argv[1],MAX_PATH,engine,NULL));
    CHECK(GetFullPathNameW(L"movies",MAX_PATH,cfg.folder,NULL));
    WNDCLASSW wc={.hInstance=inst,.lpfnWndProc=recProc,.lpszClassName=REC_CLASS};
    CHECK(RegisterClassW(&wc));recTestDuration=8;
    int levels[]={16,18,20,23,25,27,30,2,5,10,20,40},colors[]={64,128,256};
    int total=0;
    for(int kind=0;kind<3;kind++){
        BOOL gif=kind==2;
        for(int row=0;row<(gif?3:12);row++){
            int value=gif?colors[row]:levels[row],key=gif?VID_GIF_COLORS:row<7?VID_MP4_CRF:VID_BITRATE;
            videoLoad(&cfg.video,NULL);
            videoChange(&cfg.video,VID_HEVC,kind==1);
            videoChange(&cfg.video,gif?VID_GIF_FPS:VID_MP4_FPS,25);
            videoChange(&cfg.video,key,value);
            videoChange(&cfg.video,VID_FRAME,row%2);
            videoChange(&cfg.video,VID_SHADE,(row/2)%2);
            videoChange(&cfg.video,VID_POINTER,row%3);
            cfg.v[CURSOR]=row%2;
            fixture();rec.gif=gif;
            CHECK(rec.panel&&recLaunch());rec.state=REC_LIVE;
            CHECK(videoValue(&rec.options,key)==value&&videoValue(&rec.options,gif?VID_GIF_FPS:VID_MP4_FPS)==25);
            CHECK(rec.cursor==videoPointer(&rec.options,cfg.v[CURSOR]));
            WCHAR args[480],needle[60],output[MAX_PATH],result[96],stage[MAX_PATH];
            CHECK(recEncodeArgs(args,ARRAYSIZE(args),gif,&rec.options));
            StringCchPrintfW(needle,ARRAYSIZE(needle),gif?L"max_colors=%d[":row<7?L"-crf %d ":L"-b:v %dM ",value);
            CHECK(wcsstr(args,needle)&&(!gif||!wcsstr(args,L"-c:v")));
            if(!gif)CHECK(wcsstr(args,kind==1?L"libx265":L"libx264")&&!wcsstr(args,row<7?L"-b:v ":L"-crf "));
            StringCchCopyW(output,MAX_PATH,rec.output);StringCchCopyW(stage,MAX_PATH,rec.stagingDir);
            StringCchPrintfW(result,ARRAYSIZE(result),L"%s-%02d.%s",gif?L"gif":kind==1?L"hevc":L"h264",row,gif?L"gif":L"mp4");
            CHECK(WaitForSingleObject(rec.process,620)==WAIT_TIMEOUT);
            recStop();CHECK(waitState(FALSE));
            CHECK(!errors&&fileExists(output)&&!dirExists(stage)&&MoveFileW(output,result));
            total++;
            CHECK(recordTestSounds==total);
            printf("%s at 25 fps %s %d saved, single completion event, staging removed OK\n",
                gif?"GIF":kind?"HEVC":"H.264",gif?"colors":row<7?"CRF":"Mbps",value);
            fflush(stdout);
        }
    }
    recordShutdown();
    CHECK(total==27);
    return 0;
}
