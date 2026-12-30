#include "GifClipboard.h"
#ifdef LITE_RECORD_SYNTHETIC
static int recordTestSounds;
#endif
static HWND recordingOwner;
static BOOL recordingWasFront;
static void hideForRecording(void){
    if(mainWnd&&IsWindowVisible(mainWnd)&&!IsIconic(mainWnd)){
        recordingOwner=mainWnd;recordingWasFront=GetForegroundWindow()==mainWnd;
        ShowWindow(mainWnd,SW_HIDE);
    }
}
static void restoreAfterRecording(void){
    HWND w=recordingOwner;recordingOwner=NULL;
    if(w&&w==mainWnd&&IsWindow(w)&&!IsWindowVisible(w)){
        ShowWindow(w,SW_SHOWNOACTIVATE);
        if(recordingWasFront&&!testing)SetForegroundWindow(w);
    }
    recordingWasFront=FALSE;
}
// Native interactive area selector and a short-lived local FFmpeg process.
// Stdin carries either FFmpeg's 'q' command or PCM with EOF on stop. The job object
// guarantees that a crashed tray can't leave a capture process running.
#pragma once
#define REC_CLASS L"ShareXLite_RegionRecord_01"
#define REC_CLEAR RGB(1,2,3)
#include "RecSurface.h"
#include "CaptureProcess.h"
enum { REC_PICK, REC_WAIT, REC_LIVE, REC_SAVING };
typedef struct {
    SurfaceStyle style;
    int cx,cy,radius,pad,gap,unit;
    HFONT body;
    int baseline,digit,colon;
    RECT button[3],format,time,dimensions;
    int hint[3],label[3];
    WCHAR size[72];
    HDC dc;HBITMAP image;HGDIOBJ old;DWORD *pixels;
    ULONGLONG elapsed;
} RecLayout;
static struct {
    RecLayout layout;
    HWND panel;
    HANDLE process, input, job, lock;
    RECT area, desktop, hint, pickScreen;
    CaptureDisplay target;
    RecSurface picker;
    RECT priorHole,priorFrame,priorTag;
    POINT start;
    BOOL gif, dragging, cancelled, keyEsc, keyEnter, ownsStage;
    DWORD copySequence;
    int pressed, hot;
    BOOL whole,refreshing,paused,pausing,joining,keyPause;
    int parts,failure;
    ULONGLONG elapsed;
    VideoPrefs options;
    BOOL cursor,clickRings,hasOptions;
    SurfaceStyle pick;
    WCHAR stage[MAX_PATH], stagingDir[MAX_PATH];
    int state, scale, countdown;
    ULONGLONG began, stopAt, deadline;
    WCHAR output[MAX_PATH], oldTip[128];
    HICON oldIcon, liveIcon;
    HFONT font;
} rec;
static void recFreePanel(void);
static BOOL recPresentPicker(HWND panel);
static LPCWSTR recWord(int n);
static BOOL recordActive(void){return rec.panel!=NULL;}
static int recPx(int n){return MulDiv(n,rec.scale,96);}
static RECT recBounds(POINT p,POINT q){
    return (RECT){min(p.x,q.x),min(p.y,q.y),max(p.x,q.x),max(p.y,q.y)};
}
#include "RecBounds.h"
#include "RecClicks.h"
enum { REC_KEY_ESC=731,REC_KEY_ENTER=732,REC_KEY_PAUSE=733,REC_SAVE_ACTION=1,REC_DISCARD_ACTION=2,REC_PAUSE_ACTION=3 };
static BOOL recKeyEvent(const MSG *msg){
    if(msg->message!=WM_HOTKEY||!rec.panel||msg->hwnd!=rec.panel)return FALSE;
    return (msg->wParam==REC_KEY_ESC&&HIWORD(msg->lParam)==VK_ESCAPE)||
           (msg->wParam==REC_KEY_ENTER&&HIWORD(msg->lParam)==VK_RETURN);
}
static void recUnbindKeys(void){
    if(rec.keyEsc&&!testing)UnregisterHotKey(rec.panel,REC_KEY_ESC);
    if(rec.keyEnter&&!testing)UnregisterHotKey(rec.panel,REC_KEY_ENTER);
    if(rec.keyPause&&!testing)UnregisterHotKey(rec.panel,REC_KEY_PAUSE);
    rec.keyEsc=rec.keyEnter=rec.keyPause=FALSE;
}
static void recDrop(HANDLE *h){
    if(*h&&*h!=INVALID_HANDLE_VALUE)CloseHandle(*h);
    *h=NULL;
}
#include "RecAudio.h"
static void recSendStop(void){
    if(recAudio)raStop(recAudio);
    if(rec.input){
        DWORD written;
        WriteFile(rec.input,"q\n",2,&written,NULL);
        recDrop(&rec.input);
    }
}
static void recStatus(BOOL on){
    if(!registered)return;
    if(on){
        StringCchCopyW(rec.oldTip,ARRAYSIZE(rec.oldTip),tray.szTip);
        rec.oldIcon=tray.hIcon;
        // Red recording dot gets its own icon handle. Preserve the tray's normal handle.
        int cx=GetSystemMetrics(SM_CXSMICON),cy=GetSystemMetrics(SM_CYSMICON);
        HDC dc=GetDC(NULL),mem=CreateCompatibleDC(dc);
        HBITMAP color=CreateCompatibleBitmap(dc,cx,cy),mask=CreateBitmap(cx,cy,1,1,NULL);
        HGDIOBJ old=SelectObject(mem,mask);
        PatBlt(mem,0,0,cx,cy,WHITENESS);
        SelectObject(mem,GetStockObject(BLACK_PEN));SelectObject(mem,GetStockObject(BLACK_BRUSH));
        Ellipse(mem,1,1,cx-1,cy-1);
        SelectObject(mem,color);PatBlt(mem,0,0,cx,cy,BLACKNESS);
        SelectObject(mem,GetStockObject(WHITE_PEN));SelectObject(mem,GetStockObject(DC_BRUSH));
        SetDCBrushColor(mem,RGB(231,51,54));Ellipse(mem,1,1,cx-1,cy-1);
        SelectObject(mem,old);DeleteDC(mem);ReleaseDC(NULL,dc);
        ICONINFO info={TRUE,0,0,mask,color};rec.liveIcon=CreateIconIndirect(&info);
        DeleteObject(mask);DeleteObject(color);
        if(rec.liveIcon)tray.hIcon=rec.liveIcon;
        StringCchPrintfW(tray.szTip,ARRAYSIZE(tray.szTip),T(45),rec.gif?L"GIF":L"MP4");
    }else if(rec.oldIcon){
        tray.hIcon=rec.oldIcon;
        StringCchCopyW(tray.szTip,ARRAYSIZE(tray.szTip),rec.oldTip);
    }else return;
    Shell_NotifyIconW(NIM_MODIFY,&tray);
}
// Only the temporary file inside the directory we created for this
// session may be discarded. No wildcard, recursive cleanup or final-path delete.
static BOOL recOwnsFile(void){
    if(!rec.ownsStage||!rec.stagingDir[0])return FALSE;
    DWORD a=GetFileAttributesW(rec.stagingDir);
    WCHAR exact[MAX_PATH];
    return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT)&&
        SUCCEEDED(StringCchPrintfW(exact,MAX_PATH,L"%s\\record.tmp",rec.stagingDir))&&!lstrcmpW(exact,rec.stage);
}
static BOOL recCleanStage(void){
    if(!rec.ownsStage)return TRUE;
    if(!recOwnsFile())return FALSE;
    recDrop(&rec.lock);
    for(int i=0;i<rec.parts;i++){
        WCHAR part[MAX_PATH];
        if(FAILED(StringCchPrintfW(part,MAX_PATH,L"%s\\take%04d.mp4",rec.stagingDir,i)))return FALSE;
        if(!DeleteFileW(part)&&GetLastError()!=ERROR_FILE_NOT_FOUND)return FALSE;
    }
    if(rec.joining){
        WCHAR list[MAX_PATH];
        if(FAILED(StringCchPrintfW(list,MAX_PATH,L"%s\\parts.txt",rec.stagingDir)))return FALSE;
        if(!DeleteFileW(list)&&GetLastError()!=ERROR_FILE_NOT_FOUND)return FALSE;
    }
    if(!DeleteFileW(rec.stage)&&GetLastError()!=ERROR_FILE_NOT_FOUND)return FALSE;
    rec.ownsStage=FALSE;
    RemoveDirectoryW(rec.stagingDir);
    return TRUE;
}
static void recNotify(void){
    if(mainWnd)PostMessageW(mainWnd,WM_APP+136,0,0);
}
static void recSnapshot(void){
    rec.options=cfg.video;rec.cursor=videoPointer(&rec.options,cfg.v[CURSOR]);
    rec.clickRings=cfg.clickRings;rec.hasOptions=TRUE;
}
static BOOL liveRecordingPrefs(VideoSummary *session){
    if(!rec.hasOptions||!recordActive())return FALSE;
    *session=(VideoSummary){rec.options,rec.gif,rec.cursor,rec.clickRings};
    return TRUE;
}
static void recRelease(void){
    recClicksStop();recUnbindKeys();recHideBounds();recFreePanel();
    recDropSurface(&rec.picker);
    recDrop(&rec.input);recDrop(&rec.job);
    if(rec.process)WaitForSingleObject(rec.process,1500);
    recDrop(&rec.process);raClose();recDrop(&rec.lock);
    if(rec.ownsStage&&(rec.cancelled||rec.gif||!rec.parts))recCleanStage();
    recStatus(FALSE);
    if(rec.liveIcon)DestroyIcon(rec.liveIcon);
    if(rec.font)DeleteObject(rec.font);
    ZeroMemory(&rec,sizeof(rec));restoreAfterRecording();recNotify();
}
static BOOL recFilePath(void){
    SYSTEMTIME now;GetLocalTime(&now);
    WCHAR dir[MAX_PATH];
    if(wcspbrk(cfg.folder,L"\"<>|?*\r\n")||PathIsRelativeW(cfg.folder))return FALSE;
    if(FAILED(StringCchPrintfW(dir,MAX_PATH,L"%s\\%04d-%02d",cfg.folder,now.wYear,now.wMonth)))return FALSE;
    if(!dirExists(dir))SHCreateDirectoryExW(NULL,dir,NULL);
    if(!dirExists(dir))return FALSE;
    GUID id;
    if(FAILED(CoCreateGuid(&id)))return FALSE;
    if(FAILED(StringCchPrintfW(rec.output,MAX_PATH,L"%s\\%08lX%02X.%s",dir,id.Data1,(unsigned)id.Data4[2],rec.gif?L"gif":L"mp4")))return FALSE;
    // Allocate an exclusive staging directory on the destination volume.
    // The final file only appears after successful muxing on stop.
    if(fileExists(rec.output)||FAILED(StringCchPrintfW(rec.stagingDir,MAX_PATH,L"%s\\.ShareY-%08lX%04X%04X",dir,id.Data1,id.Data2,id.Data3))||
       FAILED(StringCchPrintfW(rec.stage,MAX_PATH,L"%s\\record.tmp",rec.stagingDir))||
       !CreateDirectoryW(rec.stagingDir,NULL))return FALSE;
    rec.ownsStage=TRUE;
    if(!rec.gif){
        WCHAR lock[MAX_PATH];
        if(FAILED(StringCchPrintfW(lock,MAX_PATH,L"%s\\active.lock",rec.stagingDir)))return FALSE;
        rec.lock=CreateFileW(lock,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_FLAG_DELETE_ON_CLOSE,NULL);
        if(rec.lock==INVALID_HANDLE_VALUE)return FALSE;
    }
    return TRUE;
}
static BOOL recEncodeArgs(WCHAR *codec,size_t cap,BOOL gif,const VideoPrefs *options){
    // Keep gdigrab and the red border in the original selection's coordinates.
    // Downsample before palette generation. Only pad odd H.264 dimensions,
    // never enlarge a small source or cut off its last pixel.
    if(!syScreenRectBytes(rec.area.left,rec.area.top,rec.area.right,rec.area.bottom))return FALSE;
    int width=rec.area.right-rec.area.left,height=rec.area.bottom-rec.area.top;
    int limit=videoValue(options,gif?VID_GIF_WIDTH:VID_MP4_WIDTH);
    WCHAR scale[96]=L"";
    if(limit&&width>limit){
        int h=max(1,MulDiv(height,limit,width));
        if(FAILED(StringCchPrintfW(scale,ARRAYSIZE(scale),L"scale=%d:%d:flags=lanczos,setsar=1,",limit,h)))return FALSE;
    }
    // An independent GIF palette per frame keeps buffering bounded.
    if(gif)return SUCCEEDED(StringCchPrintfW(codec,cap,
        L"-vf \"%ssplit[a][b];[a]palettegen=stats_mode=single:max_colors=%d[p];[b][p]paletteuse=new=1:dither=bayer:bayer_scale=3\" -loop 0 -f gif",
        scale,videoValue(options,VID_GIF_COLORS)));
    WCHAR quality[48];
    int mbps=videoValue(options,VID_BITRATE);
    if(mbps)StringCchPrintfW(quality,48,L"-b:v %dM",mbps);
    else StringCchPrintfW(quality,48,L"-crf %d",videoValue(options,VID_MP4_CRF));
    return SUCCEEDED(StringCchPrintfW(codec,cap,
        L"-vf \"%spad=ceil(iw/2)*2:ceil(ih/2)*2\" -c:v %s -preset veryfast -tune zerolatency -threads 4 %s -pix_fmt yuv420p -g %d "
        L"-movflags +frag_keyframe+empty_moov+default_base_moof -flush_packets 1 -f mp4",
        scale,videoValue(options,VID_HEVC)?L"libx265 -tag:v hvc1 -x265-params pools=2:log-level=error":L"libx264",
        quality,videoValue(options,VID_MP4_FPS)));
}
#ifdef LITE_RECORD_SYNTHETIC
static int recTestDuration=4;
static BOOL recTestDiskFull,recTestDenied;
#endif
static BOOL recSpace(void){
    ULARGE_INTEGER freeBytes;
#ifdef LITE_RECORD_SYNTHETIC
    if(recTestDiskFull)return FALSE;
#endif
    return GetDiskFreeSpaceExW(rec.stagingDir,&freeBytes,NULL,NULL)&&freeBytes.QuadPart>=16*1024*1024;
}
static BOOL recPartPath(WCHAR path[MAX_PATH],int n){
    return SUCCEEDED(StringCchPrintfW(path,MAX_PATH,L"%s\\take%04d.mp4",rec.stagingDir,n));
}
static BOOL recListPath(WCHAR path[MAX_PATH]){
    return SUCCEEDED(StringCchPrintfW(path,MAX_PATH,L"%s\\parts.txt",rec.stagingDir));
}
// Only filenames generated here may enter the concat demuxer.
static BOOL recMakeList(WCHAR path[MAX_PATH]){
    if(!recListPath(path))return FALSE;
    FILE *f=_wfopen(path,L"wbx");if(!f)return FALSE;
    BOOL ok=TRUE;
    for(int i=0;i<rec.parts;i++)if(fprintf(f,"file take%04d.mp4\n",i)<0)ok=FALSE;
    if(fclose(f))ok=FALSE;
    return ok;
}
static LPCWSTR recIssue(int issue,int fallback){
    if(issue==DISPLAY_CHANGED)return captureLabel(DISPLAY_CHANGED);
    return issue?videoLabel(issue):T(fallback);
}
static BOOL recLaunch(void){
    WCHAR exe[MAX_PATH],args[2100],source[320],codec[480],part[MAX_PATH];
    // A monitor can vanish during the countdown or while a recording is paused.
    // Never start another take over the same coordinates on a different display.
    if(!rec.joining&&(!syScreenRectBytes(rec.area.left,rec.area.top,rec.area.right,rec.area.bottom)||
       (rec.target.handle&&!displayMatches(&rec.target)))){
        rec.failure=DISPLAY_CHANGED;return FALSE;
    }
    if(FAILED(StringCchCopyW(exe,MAX_PATH,engine))||!PathRemoveFileSpecW(exe)||
        !PathAppendW(exe,L"ffmpeg.exe")||!fileExists(exe))return FALSE;
    if(!rec.ownsStage){
        if(!recFilePath())return FALSE;
        if(!rec.hasOptions)recSnapshot();
    }
    if(!recOwnsFile()||(!rec.joining&&rec.parts>=10000))return FALSE;
    if(!recSpace()){rec.failure=44;return FALSE;}
    BOOL mic=!rec.gif&&!rec.joining&&videoValue(&rec.options,VID_MIC);
    BOOL sound=!rec.gif&&!rec.joining&&videoValue(&rec.options,VID_SOUND);
    if(rec.joining){
        if(!recMakeList(part)||FAILED(StringCchPrintfW(args,ARRAYSIZE(args),
            L"\"%s\" -hide_banner -loglevel error -n -nostdin -f concat -safe 1 -i \"%s\" -map 0:v:0 -map 0:a? -c copy -f mp4 \"%s\"",
            exe,part,rec.stage)))return FALSE;
    }else{
        int width=rec.area.right-rec.area.left,height=rec.area.bottom-rec.area.top;
        int rate=videoValue(&rec.options,rec.gif?VID_GIF_FPS:VID_MP4_FPS);
#ifdef LITE_RECORD_SYNTHETIC
        if((mic||sound)&&recTestDenied){rec.failure=43;return FALSE;}
        if(FAILED(StringCchPrintfW(source,ARRAYSIZE(source),
            L"-re -readrate_initial_burst 0.001 -f lavfi -i testsrc=size=%dx%d:rate=%d:duration=%d",width,height,rate,recTestDuration)))return FALSE;
#else
        if(testing)return FALSE;
        if(FAILED(StringCchPrintfW(source,ARRAYSIZE(source),
            L"-f gdigrab -draw_mouse %d -framerate %d -offset_x %ld -offset_y %ld -video_size %dx%d -i desktop",
            rec.cursor,rate,rec.area.left,rec.area.top,width,height)))return FALSE;
#endif
        if(!recEncodeArgs(codec,ARRAYSIZE(codec),rec.gif,&rec.options)||!recPartPath(part,rec.parts))return FALSE;
        // Keep PCM input options valid on both bundled FFmpeg generations.
        // 9.1 only accepts thread_queue_size as an output option.
        LPCWSTR audio=mic||sound?
            L"-f s16le -ar 48000 -ac 2 -probesize 32 -analyzeduration 0 -i pipe:0 -map 0:v -map 1:a -c:a aac -b:a 160k -shortest":L"-an";
        if(FAILED(StringCchPrintfW(args,ARRAYSIZE(args),
            L"\"%s\" -hide_banner -loglevel error -n %s -filter_threads 2 %s %s %s \"%s\"",
            exe,mic||sound?L"-nostdin":L"-stdin",source,audio,codec,rec.gif?rec.stage:part)))return FALSE;
    }
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    HANDLE childInput=NULL,sink=NULL;
    BOOL ok=FALSE;
    STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits={0};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    rec.job=CreateJobObjectW(NULL,NULL);
    if(!rec.job||!SetInformationJobObject(rec.job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))goto done;
    if(!CreatePipe(&childInput,&rec.input,&sa,0)||!SetHandleInformation(rec.input,HANDLE_FLAG_INHERIT,0))goto done;
    if((mic||sound)&&!raPrepare(&rec.input,mic,sound)){rec.failure=43;goto done;}
    sink=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);
    if(sink==INVALID_HANDLE_VALUE)goto done;
    si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;
    si.wShowWindow=SW_HIDE;si.hStdInput=childInput;si.hStdOutput=si.hStdError=sink;
    HANDLE inherit[]={childInput,sink};
    if(!startCaptureProcess(exe,args,CREATE_NO_WINDOW|CREATE_SUSPENDED,si,inherit,ARRAYSIZE(inherit),&pi))goto done;
    if(!AssignProcessToJobObject(rec.job,pi.hProcess)||ResumeThread(pi.hThread)==(DWORD)-1){
        // This process belongs to us and has not started executing.
        TerminateProcess(pi.hProcess,1);CloseHandle(pi.hProcess);
    }else{
        rec.process=pi.hProcess;rec.began=GetTickCount64();ok=TRUE;
        if(!rec.gif&&!rec.joining)rec.parts++;
        if(recAudio)SetEvent(recAudio->start);
    }
    CloseHandle(pi.hThread);
done:
    recDrop(&childInput);recDrop(&sink);
    if(!ok){recDrop(&rec.input);recDrop(&rec.job);raClose();}
    return ok;
}
static BOOL recCompletePart(void){
    if(!rec.process)return rec.paused&&!rec.pausing;
    DWORD code=1;
    if(WaitForSingleObject(rec.process,0)!=WAIT_OBJECT_0)return FALSE;
    BOOL ok=GetExitCodeProcess(rec.process,&code)&&!code;
    recDrop(&rec.input);recDrop(&rec.process);recDrop(&rec.job);
    if(!raClose()&&!rec.cancelled){rec.failure=43;ok=FALSE;}
    if(!ok&&!rec.failure&&!rec.gif&&!rec.joining&&videoValue(&rec.options,VID_HEVC))rec.failure=45;
    WCHAR part[MAX_PATH];WIN32_FILE_ATTRIBUTE_DATA data;
    if(!recPartPath(part,rec.parts-1))return FALSE;
    return ok&&recOwnsFile()&&GetFileAttributesExW(rec.gif||rec.joining?rec.stage:part,GetFileExInfoStandard,&data)&&
        !(data.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&(data.nFileSizeHigh||data.nFileSizeLow>128);
}
static ULONGLONG recTimeAt(ULONGLONG now){
    return rec.elapsed+(rec.paused||rec.state!=REC_LIVE||now<=rec.began?0:now-rec.began);
}
static ULONGLONG recTime(void){return recTimeAt(GetTickCount64());}
static void recordingClock(ULONGLONG seconds,WCHAR text[40]){
    StringCchPrintfW(text,40,L"%02llu:%02llu:%02llu",seconds/3600,seconds/60%60,seconds%60);
}
static void recFinish(BOOL shutdown){
    recUnbindKeys();recHideBounds();
    BOOL ok=FALSE;
    if(shutdown&&rec.process&&!rec.joining)recSendStop();
    for(;;){
        if(rec.process&&WaitForSingleObject(rec.process,shutdown?5000:0)==WAIT_TIMEOUT){
            recDrop(&rec.job);WaitForSingleObject(rec.process,2000);
        }
        BOOL complete=recCompletePart();
        if(rec.cancelled){ok=recCleanStage();break;}
        if(!complete)break;
        if(rec.parts>1&&!rec.joining){
            rec.joining=TRUE;rec.state=REC_SAVING;rec.stopAt=GetTickCount64();
            if(!recLaunch())break;
            if(!shutdown){InvalidateRect(rec.panel,NULL,FALSE);return;}
            continue;
        }
        WCHAR part[MAX_PATH];
        if(!recPartPath(part,0))break;
        // Single takes need no second copy. Publish only after successful close.
        if(!MoveFileExW(rec.gif||rec.joining?rec.stage:part,rec.output,MOVEFILE_WRITE_THROUGH)){
            rec.ownsStage=FALSE;break;
        }
        if(!testing)rememberOutput(rec.output);
        if(!testing&&!shutdown&&rec.gif&&!rec.failure&&cfg.v[COPY]){
            // Do not replace something copied while FFmpeg was finishing.
            DWORD sequence=rec.state==REC_SAVING?rec.copySequence:GetClipboardSequenceNumber();
            UINT64 copied=copyRecordedGif(trayWnd,rec.output,sequence);
            if(!copied){
                if(GetClipboardSequenceNumber()==sequence)feedback(noticeWord(NT_BUSY),NULL,-1,FALSE);
            }else if(!armShotClear((DWORD)copied))feedback(afterWord(AW_TIMER_FAILED),NULL,-1,FALSE);
        }
        recCleanStage();ok=TRUE;break;
    }
    BOOL discarded=rec.cancelled;int issue=rec.failure;
    // Preserve interrupted MP4 parts for the recovery command.
    if(!ok&&!rec.gif&&!rec.cancelled&&rec.parts){
        WCHAR part[MAX_PATH];WIN32_FILE_ATTRIBUTE_DATA data;
        if(rec.parts==1&&rec.ownsStage&&recPartPath(part,0)){
            BOOL found=GetFileAttributesExW(part,GetFileExInfoStandard,&data);
            if((!found&&GetLastError()==ERROR_FILE_NOT_FOUND)||(found&&!data.nFileSizeHigh&&!data.nFileSizeLow))
                recCleanStage();
        }
        rec.ownsStage=FALSE;
    }
    DestroyWindow(rec.panel);
    if(!shutdown){
        if(!ok||issue)report(trayWnd,recIssue(issue,46));
        else if(!discarded){
#ifdef LITE_RECORD_SYNTHETIC
            recordTestSounds++;
#else
            playActionSound();
#endif
        }
    }
}
static void recPause(void){
    if(rec.state!=REC_LIVE||rec.gif||rec.pausing)return;
    if(rec.paused){
        rec.failure=0;
        if(!recLaunch()){
            report(trayWnd,recIssue(rec.failure,47));rec.failure=0;return;
        }
        rec.paused=FALSE;recClicksStart();
    }else{
        recClicksStop();
        rec.elapsed=recTime();rec.paused=rec.pausing=TRUE;
        rec.stopAt=GetTickCount64();recSendStop();
    }
    InvalidateRect(rec.panel,NULL,FALSE);recNotify();
}
static void recordShutdown(void){
    if(recordActive())recFinish(TRUE);
}
static void recEnd(BOOL discard){
    if(!recordActive())return;
    if(rec.state<=REC_WAIT){DestroyWindow(rec.panel);return;}
    if(rec.state==REC_LIVE){
        rec.elapsed=recTime();rec.cancelled=discard;
        if(!testing&&!discard&&rec.gif)rec.copySequence=GetClipboardSequenceNumber();
        rec.state=REC_SAVING;rec.stopAt=GetTickCount64();recNotify();
        recClicksStop();recUnbindKeys();recHideBounds();recSendStop();
        InvalidateRect(rec.panel,NULL,FALSE);
    }
}
static void recStop(void){recEnd(FALSE);}
static void recCancel(void){recEnd(TRUE);}
// Keep the label on the display where the drag started. The virtual desktop
// can contain large gaps next to a rotated or vertically offset monitor.
static void recPickDisplay(RECT screen,RECT work,UINT dpi){
    if(!rec.font||rec.scale!=(int)dpi){
        if(rec.font)DeleteObject(rec.font);
        rec.scale=(int)dpi;
        rec.font=appFontPx(recPx(13),FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);
    }
    rec.pickScreen=screen;
    int width=min(work.right-work.left,recPx(600));
    int left=work.left+(work.right-work.left-width)/2-rec.desktop.left;
    int top=work.top-rec.desktop.top+recPx(24);
    rec.hint=(RECT){left,top,left+width,top+recPx(60)};
}
static UINT recMonitorDpi(HMONITOR monitor){
    UINT dx=96,dy=96;
    return SUCCEEDED(GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&dx,&dy))&&dx?dx:96;
}
static BOOL recUseMonitor(HMONITOR monitor,MONITORINFO *mi){
    if(!GetMonitorInfoW(monitor,mi))return FALSE;
    recPickDisplay(mi->rcMonitor,mi->rcWork,recMonitorDpi(monitor));
    return TRUE;
}
// Reuse the selection window during the countdown. The final hidden interval
// lets DWM remove it before the first frame, also for a full-screen recording.
static BOOL recPrepareDelay(void){
    if(testing)return TRUE;
    MONITORINFO mi={.cbSize=sizeof(mi)};
    if(!recUseMonitor(MonitorFromRect(&rec.area,MONITOR_DEFAULTTONEAREST),&mi))return FALSE;
    RECT r=mi.rcWork;
    int width=recPx(208),height=recPx(70);
    int x=max(r.left,min(r.right-width,(rec.area.left+rec.area.right-width)/2));
    int y=max(r.top,min(r.bottom-height,(rec.area.top+rec.area.bottom-height)/2));
    if(!SetWindowPos(rec.panel,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE)||
       !recPresentPicker(rec.panel))return FALSE;
    if(!recShowBounds())return FALSE;
    return SetWindowPos(rec.panel,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
}
static void recDelayTick(ULONGLONG now){
    UINT wait=125;
    if(now<rec.deadline){
        ULONGLONG left=rec.deadline-now;
        rec.countdown=(int)((left+999)/1000);
        wait=(UINT)((left-1)%1000+1);
        InvalidateRect(rec.panel,NULL,FALSE);
    }else{
        rec.countdown=0;
        ShowWindow(rec.panel,SW_HIDE);
        recDropSurface(&rec.picker);
    }
    if(!SetTimer(rec.panel,1,wait,NULL)){DestroyWindow(rec.panel);report(trayWnd,T(47));}
}
static void recSelect(RECT area){
    area.left=max(area.left,rec.desktop.left);area.top=max(area.top,rec.desktop.top);
    area.right=min(area.right,rec.desktop.right);area.bottom=min(area.bottom,rec.desktop.bottom);
    if(!syScreenRectBytes(area.left,area.top,area.right,area.bottom)||area.right-area.left<8||area.bottom-area.top<8){
        rec.dragging=FALSE;InvalidateRect(rec.panel,NULL,FALSE);return;
    }
    rec.area=area;rec.state=REC_WAIT;rec.dragging=FALSE;recNotify();
    ShowWindow(rec.panel,SW_HIDE);
    recDropSurface(&rec.picker);
    if(!testing)rec.keyEsc=RegisterHotKey(rec.panel,REC_KEY_ESC,MOD_NOREPEAT,VK_ESCAPE);
    rec.countdown=videoValue(rec.hasOptions?&rec.options:&cfg.video,VID_DELAY);
    // The click indicator also uses recPx when both picker and countdown are skipped.
    if(!rec.countdown)rec.scale=(int)recMonitorDpi(MonitorFromRect(&area,MONITOR_DEFAULTTONEAREST));
    if(!(rec.countdown?recPrepareDelay():recShowBounds())){
        DestroyWindow(rec.panel);report(trayWnd,T(47));return;
    }
    ULONGLONG now=GetTickCount64();
    rec.deadline=now+1000u*rec.countdown;
    recDelayTick(now);
}
#include "RecPanel.h"
static void recStart(void){
    HWND panel=rec.panel;
    if(!testing&&!rec.gif)rec.keyPause=RegisterHotKey(panel,REC_KEY_PAUSE,MOD_CONTROL|MOD_SHIFT|MOD_NOREPEAT,VK_F9);
    if(!testing)rec.keyEnter=RegisterHotKey(panel,REC_KEY_ENTER,MOD_NOREPEAT,VK_RETURN);
    BOOL visible=recPlacePanel(TRUE);
    if((!recIndicators&&!recShowBounds())||(!visible&&(!rec.keyEsc||!rec.keyEnter))||!recLaunch()){
        int issue=rec.failure;DestroyWindow(panel);report(trayWnd,recIssue(issue,47));return;
    }
    rec.state=REC_LIVE;recClicksStart();recStatus(TRUE);recNotify();
    if(!SetTimer(panel,2,250,NULL)){recordShutdown();return;}
    if(visible&&!recReveal()&&(!rec.keyEsc||!rec.keyEnter)){recCancel();report(trayWnd,T(47));}
}
static void recText(HDC dc,RECT r,LPCWSTR title,COLORREF ink){
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,ink);
    DrawTextW(dc,title,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
}
static void recFill(HDC dc,RECT r,COLORREF color){
    SetDCBrushColor(dc,color);FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
static LPCWSTR recWord(int n){
    static const LPCWSTR words[][LANG_COUNT]={
        {L"Стоп",L"Stop",L"Stopp",L"Parar",L"Arrêter",L"停止"},
        {L"Отмена",L"Cancel",L"Abbruch",L"Cancelar",L"Annuler",L"取消"},
        {L"Весь экран",L"Full screen",L"Vollbild",L"Pantalla",L"Plein écran",L"全屏"},
        {L"Отмена…",L"Cancelling…",L"Abbruch…",L"Cancelando…",L"Annulation…",L"取消中…"},
        {L"Enter — сохранить запись       Esc — отменить без сохранения",
         L"Enter to save       Esc to discard",L"Enter zum Speichern       Esc zum Verwerfen",
         L"Enter para guardar       Esc para descartar",L"Entrée pour enregistrer       Échap pour annuler",
         L"Enter 保存       Esc 放弃录制"},
        {L"Старт через %d с",L"Starts in %d s",L"Start in %d s",L"Inicio en %d s",L"Début dans %d s",L"%d 秒后开始"}
    };
    return words[n][currentLanguage];
}
#include "RecPicker.h"
static LRESULT CALLBACK recProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    switch(msg){
    case WM_ERASEBKGND:return 1;
    case WM_SETCURSOR:{
        POINT p={0};
        BOOL known=GetCursorPos(&p)&&ScreenToClient(w,&p);
        SetCursor(LoadCursorW(NULL,rec.state==REC_PICK?IDC_CROSS:
            ((known&&rec.state==REC_LIVE&&recHit(w,p))||(rec.state==REC_WAIT&&rec.countdown))?IDC_HAND:IDC_ARROW));return TRUE;
    }
    case WM_HOTKEY:
        if(a==REC_KEY_PAUSE&&rec.keyPause&&HIWORD(b)==VK_F9){recPause();return 0;}
        if(a==REC_KEY_ESC&&rec.keyEsc&&HIWORD(b)==VK_ESCAPE)recCancel();
        else if(a==REC_KEY_ENTER&&rec.keyEnter&&rec.state==REC_LIVE&&HIWORD(b)==VK_RETURN)recStop();
        return 0;
    case WM_DISPLAYCHANGE:
        if(rec.state!=REC_SAVING)recStop();
        return 0;
    case WM_SETTINGCHANGE:case WM_THEMECHANGED:
        if(rec.state==REC_LIVE)refreshRecordStyle();
        return 0;
    case WM_PAINT:{
        ValidateRect(w,NULL);
        if(!IsWindowVisible(w))return 0;
        if(rec.state==REC_PICK||(rec.state==REC_WAIT&&rec.countdown)){
            if(!recPresentPicker(w)){DestroyWindow(w);report(trayWnd,T(55));}
        }else if(rec.state>=REC_LIVE)recPresentPanel();
        return 0;
    }
    case WM_KEYDOWN:
        if(b&(1L<<30))return 0;
        if(a==VK_ESCAPE)recCancel();
        else if(a==VK_RETURN&&rec.state==REC_LIVE)recStop();
        else if(a==VK_RETURN&&rec.state==REC_PICK&&rec.dragging){
            RECT area=rec.area;rec.dragging=FALSE;ReleaseCapture();recSelect(area);
        }
        else if(a==VK_SPACE&&rec.state==REC_PICK&&!rec.dragging){
            POINT pt;if(!GetCursorPos(&pt))return 0;
            MONITORINFO mi={0};mi.cbSize=sizeof(mi);
            if(GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi))recSelect(mi.rcMonitor);
        }
        return 0;
    case WM_RBUTTONDOWN:if(rec.state==REC_PICK)recCancel();return 0;
    case WM_MOUSELEAVE:rec.hot=0;InvalidateRect(w,NULL,FALSE);return 0;
    case WM_LBUTTONDOWN:
        if(rec.state==REC_WAIT&&rec.countdown){recCancel();return 0;}
        if(rec.state==REC_LIVE){
            rec.pressed=recHit(w,(POINT){(short)LOWORD(b),(short)HIWORD(b)});
            if(rec.pressed){
                SetCapture(w);
                if(GetCapture()!=w)rec.pressed=0;
                InvalidateRect(w,NULL,FALSE);
            }
        }
        else if(rec.state==REC_PICK){
            if(!GetCursorPos(&rec.start))return 0;
            SetCapture(w);
            // The transparent hole cannot deliver mouse-up without capture.
            if(GetCapture()!=w)return 0;
            if(!PtInRect(&rec.pickScreen,rec.start)){
                MONITORINFO mi={.cbSize=sizeof(mi)};
                recUseMonitor(MonitorFromPoint(rec.start,MONITOR_DEFAULTTONEAREST),&mi);
            }
            rec.area=recBounds(rec.start,rec.start);
            rec.dragging=TRUE;InvalidateRect(w,NULL,FALSE);
        }
        return 0;
    case WM_MOUSEMOVE:
        if(rec.state==REC_LIVE){
            int hit=recHit(w,(POINT){(short)LOWORD(b),(short)HIWORD(b)});
            if(hit!=rec.hot){
                TRACKMOUSEEVENT event={sizeof(event),TME_LEAVE,w,0};TrackMouseEvent(&event);
                rec.hot=hit;InvalidateRect(w,NULL,FALSE);
            }
        }else if(rec.state==REC_PICK&&rec.dragging){
            POINT p;if(!GetCursorPos(&p))return 0;
            RECT next=recBounds(rec.start,p);
            if(!EqualRect(&next,&rec.area)){rec.area=next;InvalidateRect(w,NULL,FALSE);}
        }
        return 0;
    case WM_LBUTTONUP:
        if(rec.pressed){
            int down=rec.pressed;rec.pressed=0;ReleaseCapture();
            if(rec.state==REC_LIVE&&recHit(w,(POINT){(short)LOWORD(b),(short)HIWORD(b)})==down){
                if(down==REC_PAUSE_ACTION)recPause();else if(down==REC_DISCARD_ACTION)recCancel();else recStop();
            }
        }else if(rec.dragging){
            POINT p;
            BOOL known=GetCursorPos(&p);
            rec.dragging=FALSE;ReleaseCapture();
            if(known)recSelect(recBounds(rec.start,p));
            else InvalidateRect(w,NULL,FALSE);
        }
        return 0;
    case WM_CAPTURECHANGED:
        rec.dragging=FALSE;rec.pressed=0;InvalidateRect(w,NULL,FALSE);return 0;
    case WM_TIMER:
        if(a==REC_CLICK_TIMER){recClickTick();return 0;}
        if(a==1&&rec.state==REC_WAIT){
            KillTimer(w,1);
            if(rec.countdown)recDelayTick(GetTickCount64());else recStart();
        }
        else if(a==2&&rec.state>=REC_LIVE){
            ULONGLONG now=GetTickCount64();
            BOOL done=!rec.process||WaitForSingleObject(rec.process,0)==WAIT_OBJECT_0;
            if(rec.state==REC_SAVING){
                if(done||now-rec.stopAt>(rec.joining?300000u:10000u))recFinish(FALSE);
            }else if(rec.pausing){
                if(done){
                    if(!recCompletePart()){rec.pausing=FALSE;rec.paused=FALSE;recFinish(FALSE);return 0;}
                    rec.pausing=FALSE;recNotify();InvalidateRect(w,NULL,FALSE);
                }else if(now-rec.stopAt>10000)recFinish(FALSE);
            }else if(!rec.paused){
                if(done){recFinish(FALSE);return 0;}
                if(!recSpace()){rec.failure=44;recStop();}
                else if(IsWindowVisible(w)&&recTime()/1000!=rec.layout.elapsed)recPresentPanel();
            }
        }
        return 0;
    case WM_CLOSE:recStop();return 0;
    case WM_DESTROY:if(w==rec.panel){recUnbindKeys();recHideBounds();}break;
    case WM_NCDESTROY:if(w==rec.panel)recRelease();break;
    }
    return DefWindowProcW(w,msg,a,b);
}
static BOOL recValidTarget(RECT desktop,RECT screen,RECT area){
    RECT inDesktop,inScreen;
    return syScreenRectBytes(area.left,area.top,area.right,area.bottom)&&
        IntersectRect(&inDesktop,&desktop,&screen)&&EqualRect(&inDesktop,&screen)&&
        IntersectRect(&inScreen,&screen,&area)&&EqualRect(&inScreen,&area)&&
        area.right-area.left>=8&&area.bottom-area.top>=8;
}
// A preset needs only a hidden timer host. Do not allocate, display or focus
// the full virtual-desktop picker while starting a known recording rectangle.
static void recOpenWindow(RECT desktop,const RECT *preset){
    rec.desktop=desktop;
    RECT host=desktop;
    if(!preset&&!syScreenRectBytes(host.left,host.top,host.right,host.bottom)){
        static const LPCWSTR large[LANG_COUNT]={
            L"Рабочий стол слишком велик для выделения области. Выберите один монитор для записи.",
            L"The desktop is too large for area selection. Choose a single monitor to record.",
            L"Der Desktop ist für die Bereichsauswahl zu groß. Wählen Sie einen Monitor für die Aufnahme.",
            L"El escritorio es demasiado grande para seleccionar un área. Elija un solo monitor para grabar.",
            L"Le bureau est trop grand pour sélectionner une zone. Choisissez un seul écran à enregistrer.",
            L"桌面太大，无法选择区域。请选择单个显示器进行录制。"};
        BOOL valid=!IsRectEmpty(&host);
        recRelease();report(trayWnd,valid?large[currentLanguage]:captureLabel(DISPLAY_CHANGED));return;
    }
    if(preset)host=(RECT){preset->left,preset->top,preset->left+1,preset->top+1};
    else{
        POINT p={0};GetCursorPos(&p);
        MONITORINFO mi={.cbSize=sizeof(mi)};
        if(!recUseMonitor(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi)){
            recRelease();report(trayWnd,T(55));return;
        }
    }
    rec.panel=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED,REC_CLASS,T(54),
        WS_POPUP,host.left,host.top,host.right-host.left,host.bottom-host.top,NULL,NULL,inst,NULL);
    if(!rec.panel||(!preset&&!recPresentPicker(rec.panel))){
        if(rec.panel)DestroyWindow(rec.panel);else recRelease();
        report(trayWnd,T(55));return;
    }
    if(preset){recSelect(*preset);return;}
    ShowWindow(rec.panel,SW_SHOW);SetForegroundWindow(rec.panel);SetFocus(rec.panel);recNotify();
}
static void recordCommandAt(UINT cmd,const CaptureDisplay *display,const RECT *preset){
    if(testing)return;
    if(recordActive()){if(!preset)recStop();return;}
    if(cmd!=112&&cmd!=113)return;
    RECT desktop=virtualDesktop();
    if(preset&&(!display||!displayMatches(display)||!recValidTarget(desktop,display->info.rcMonitor,*preset))){
        report(trayWnd,captureLabel(DISPLAY_CHANGED));return;
    }
    WNDCLASSW wc={0};wc.hInstance=inst;wc.lpfnWndProc=recProc;wc.lpszClassName=REC_CLASS;
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){
        report(trayWnd,T(53));return;
    }
    hideForRecording();
    rec.gif=cmd==113;
    if(preset)rec.target=*display;
    recSnapshot();rec.pick=detachedSurfaceStyle(&cfg);
    recOpenWindow(desktop,preset);
}
static void recordCommand(UINT cmd){recordCommandAt(cmd,NULL,NULL);}

