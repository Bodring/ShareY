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
// Stdin is a private pipe for FFmpeg's normal 'q' shutdown. The job object
// guarantees that a crashed tray can't leave a capture process running.
#pragma once
#define REC_CLASS L"ShareXLite_RegionRecord_01"
#define REC_CLEAR RGB(1,2,3)
enum { REC_PICK, REC_WAIT, REC_LIVE, REC_SAVING };
typedef struct {
    SurfaceStyle style;
    int cx,cy,radius,pad,gap,unit;
    HFONT body;
    int baseline,digit,colon;
    RECT button[2],format,time,dimensions;
    int hint[2],label[2];
    WCHAR size[72];
    HDC dc;HBITMAP image;HGDIOBJ old;DWORD *pixels;
    ULONGLONG elapsed;
} RecLayout;
static struct {
    RecLayout layout;
    HWND panel;
    HANDLE process, input, job;
    RECT area, desktop, hint;
    POINT start;
    BOOL gif, dragging, cancelled, keyEsc, keyEnter, ownsStage;
    int pressed, hot;
    BOOL whole,refreshing;
    SurfaceStyle pick;
    WCHAR stage[MAX_PATH], stagingDir[MAX_PATH];
    int state, scale, countdown;
    ULONGLONG began, stopAt, deadline;
    WCHAR output[MAX_PATH], oldTip[128];
    HICON oldIcon, liveIcon;
    HFONT font;
} rec;
static void recFreePanel(void);
static LPCWSTR recWord(int n);
static BOOL recordActive(void){return rec.panel!=NULL;}
static int recPx(int n){return MulDiv(n,rec.scale,96);}
static RECT recBounds(POINT p,POINT q){
    return (RECT){min(p.x,q.x),min(p.y,q.y),max(p.x,q.x),max(p.y,q.y)};
}
#include "RecBounds.h"
enum { REC_KEY_ESC=731,REC_KEY_ENTER=732,REC_SAVE_ACTION=1,REC_DISCARD_ACTION=2 };
static BOOL recKeyEvent(const MSG *msg){
    if(msg->message!=WM_HOTKEY||!rec.panel||msg->hwnd!=rec.panel)return FALSE;
    return (msg->wParam==REC_KEY_ESC&&HIWORD(msg->lParam)==VK_ESCAPE)||
           (msg->wParam==REC_KEY_ENTER&&HIWORD(msg->lParam)==VK_RETURN);
}
static void recUnbindKeys(void){
    if(rec.keyEsc&&!testing)UnregisterHotKey(rec.panel,REC_KEY_ESC);
    if(rec.keyEnter&&!testing)UnregisterHotKey(rec.panel,REC_KEY_ENTER);
    rec.keyEsc=rec.keyEnter=FALSE;
}
static void recDrop(HANDLE *h){
    if(*h&&*h!=INVALID_HANDLE_VALUE)CloseHandle(*h);
    *h=NULL;
}
static void recSendStop(void){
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
    if(!DeleteFileW(rec.stage)&&GetLastError()!=ERROR_FILE_NOT_FOUND)return FALSE;
    rec.ownsStage=FALSE;
    RemoveDirectoryW(rec.stagingDir);
    return TRUE;
}
static void recRelease(void){
    recUnbindKeys();recHideBounds();recFreePanel();
    recDrop(&rec.input);recDrop(&rec.job);
    if(rec.process)WaitForSingleObject(rec.process,1500);
    recDrop(&rec.process);
    if(rec.ownsStage)recCleanStage();
    recStatus(FALSE);
    if(rec.liveIcon)DestroyIcon(rec.liveIcon);
    if(rec.font)DeleteObject(rec.font);
    ZeroMemory(&rec,sizeof(rec));restoreAfterRecording();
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
    return TRUE;
}
static BOOL recEncodeArgs(WCHAR *codec,size_t cap,BOOL gif,const VideoPrefs *options){
    // Keep gdigrab and the red border in the original selection's coordinates.
    // Downsample before palette generation. Only pad odd H.264 dimensions,
    // never enlarge a small source or cut off its last pixel.
    int width=rec.area.right-rec.area.left,height=rec.area.bottom-rec.area.top;
    if(width<=0||height<=0)return FALSE;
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
    return SUCCEEDED(StringCchPrintfW(codec,cap,
        L"-vf \"%spad=ceil(iw/2)*2:ceil(ih/2)*2:0:0\" -c:v libx264 -preset veryfast -tune zerolatency -threads 4 -crf %d -pix_fmt yuv420p -f mp4",
        scale,videoValue(options,VID_MP4_CRF)));
}
static BOOL recLaunch(void){
    WCHAR exe[MAX_PATH],args[1600],source[320],codec[300];
    if(FAILED(StringCchCopyW(exe,MAX_PATH,engine))||!PathRemoveFileSpecW(exe)||
        !PathAppendW(exe,L"ffmpeg.exe")||!fileExists(exe))return FALSE;
    if(!recFilePath())return FALSE;
    int width=rec.area.right-rec.area.left,height=rec.area.bottom-rec.area.top;
    int rate=videoValue(&cfg.video,rec.gif?VID_GIF_FPS:VID_MP4_FPS);
#ifdef LITE_RECORD_SYNTHETIC
    if(FAILED(StringCchPrintfW(source,ARRAYSIZE(source),
        L"-re -f lavfi -i testsrc=size=%dx%d:rate=%d:duration=4",width,height,rate)))return FALSE;
#else
    if(testing)return FALSE;
    if(FAILED(StringCchPrintfW(source,ARRAYSIZE(source),
        L"-f gdigrab -draw_mouse %d -framerate %d -offset_x %ld -offset_y %ld -video_size %dx%d -i desktop",
        videoPointer(&cfg.video,cfg.v[CURSOR]),rate,rec.area.left,rec.area.top,width,height)))return FALSE;
#endif
    if(!recEncodeArgs(codec,ARRAYSIZE(codec),rec.gif,&cfg.video))return FALSE;
    if(FAILED(StringCchPrintfW(args,ARRAYSIZE(args),
        L"\"%s\" -hide_banner -loglevel error -n -stdin -filter_threads 2 %s -an %s \"%s\"",
        exe,source,codec,rec.stage)))return FALSE;
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    HANDLE childInput=NULL,sink=NULL;
    BOOL ok=FALSE;
    STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits={0};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    rec.job=CreateJobObjectW(NULL,NULL);
    if(!rec.job||!SetInformationJobObject(rec.job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))goto done;
    if(!CreatePipe(&childInput,&rec.input,&sa,0)||!SetHandleInformation(rec.input,HANDLE_FLAG_INHERIT,0))goto done;
    sink=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);
    if(sink==INVALID_HANDLE_VALUE)goto done;
    si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES|STARTF_USESHOWWINDOW;
    si.wShowWindow=SW_HIDE;si.hStdInput=childInput;si.hStdOutput=si.hStdError=sink;
    if(!CreateProcessW(exe,args,NULL,NULL,TRUE,CREATE_NO_WINDOW|CREATE_SUSPENDED,NULL,NULL,&si,&pi))goto done;
    if(!AssignProcessToJobObject(rec.job,pi.hProcess)||ResumeThread(pi.hThread)==(DWORD)-1){
        // This process belongs to us and has not started executing.
        TerminateProcess(pi.hProcess,1);CloseHandle(pi.hProcess);
    }else{
        rec.process=pi.hProcess;rec.began=GetTickCount64();ok=TRUE;
    }
    CloseHandle(pi.hThread);
done:
    recDrop(&childInput);recDrop(&sink);
    if(!ok){recDrop(&rec.input);recDrop(&rec.job);}
    return ok;
}
static BOOL recCommit(void){
    DWORD code=1;WIN32_FILE_ATTRIBUTE_DATA data={0};
    if(!rec.process||!recOwnsFile()||WaitForSingleObject(rec.process,0)!=WAIT_OBJECT_0)return FALSE;
    if(rec.cancelled)return recCleanStage();
    BOOL complete=GetExitCodeProcess(rec.process,&code)&&code==0&&
        GetFileAttributesExW(rec.stage,GetFileExInfoStandard,&data)&&(data.nFileSizeHigh>0||data.nFileSizeLow>128);
    if(!complete)return FALSE;
    // Publish without replacing existing files. If the rename fails, preserve
    // the finished recording in its unique directory for manual recovery.
    rec.ownsStage=FALSE;
    if(!MoveFileExW(rec.stage,rec.output,MOVEFILE_WRITE_THROUGH))return FALSE;
    RemoveDirectoryW(rec.stagingDir);
    return TRUE;
}
static void recFinish(BOOL shutdown){
    recUnbindKeys();recHideBounds();
    if(rec.process&&shutdown){
        recSendStop();WaitForSingleObject(rec.process,5000);
    }
    if(rec.process&&WaitForSingleObject(rec.process,0)==WAIT_TIMEOUT){
        recDrop(&rec.job);WaitForSingleObject(rec.process,2000);
    }
    BOOL discarded=rec.cancelled;
    BOOL ok=recCommit();
    DestroyWindow(rec.panel);
    if(!shutdown){
        if(!ok)report(trayWnd,T(46));
        else if(!discarded){
#ifdef LITE_RECORD_SYNTHETIC
            recordTestSounds++;
#else
            playActionSound();
#endif
        }
    }
}
static void recordShutdown(void){
    if(recordActive())recFinish(TRUE);
}
static void recEnd(BOOL discard){
    if(!recordActive())return;
    if(rec.state<=REC_WAIT){DestroyWindow(rec.panel);return;}
    if(rec.state==REC_LIVE){
        rec.cancelled=discard;
        rec.state=REC_SAVING;rec.stopAt=GetTickCount64();
        recUnbindKeys();recHideBounds();recSendStop();
        InvalidateRect(rec.panel,NULL,FALSE);
    }
}
static void recStop(void){recEnd(FALSE);}
static void recCancel(void){recEnd(TRUE);}
// Reuse the selection window during the countdown. The final hidden interval
// lets DWM remove it before the first frame, also for a full-screen recording.
static BOOL recPrepareDelay(void){
    if(testing)return TRUE;
    MONITORINFO mi={.cbSize=sizeof(mi)};
    if(!GetMonitorInfoW(MonitorFromRect(&rec.area,MONITOR_DEFAULTTONEAREST),&mi))return FALSE;
    RECT r=mi.rcWork;
    int width=recPx(208),height=recPx(70);
    int x=max(r.left,min(r.right-width,(rec.area.left+rec.area.right-width)/2));
    int y=max(r.top,min(r.bottom-height,(rec.area.top+rec.area.bottom-height)/2));
    if(!SetWindowPos(rec.panel,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE)||
       !SetLayeredWindowAttributes(rec.panel,REC_CLEAR,255,LWA_COLORKEY))return FALSE;
    if(!recShowBounds())return FALSE;
    return SetWindowPos(rec.panel,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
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
    }
    if(!SetTimer(rec.panel,1,wait,NULL)){DestroyWindow(rec.panel);report(trayWnd,T(47));}
}
static void recSelect(RECT area){
    area.left=max(area.left,rec.desktop.left);area.top=max(area.top,rec.desktop.top);
    area.right=min(area.right,rec.desktop.right);area.bottom=min(area.bottom,rec.desktop.bottom);
    if(area.right-area.left<8||area.bottom-area.top<8){
        rec.dragging=FALSE;InvalidateRect(rec.panel,NULL,FALSE);return;
    }
    rec.area=area;rec.state=REC_WAIT;rec.dragging=FALSE;
    if(!testing)rec.keyEsc=RegisterHotKey(rec.panel,REC_KEY_ESC,MOD_NOREPEAT,VK_ESCAPE);
    rec.countdown=videoValue(&cfg.video,VID_DELAY);
    if(rec.countdown&&!recPrepareDelay()){
        DestroyWindow(rec.panel);report(trayWnd,T(47));return;
    }
    ULONGLONG now=GetTickCount64();
    rec.deadline=now+1000u*rec.countdown;
    recDelayTick(now);
}
#include "RecPanel.h"
static void recStart(void){
    HWND panel=rec.panel;
    if(!testing)rec.keyEnter=RegisterHotKey(panel,REC_KEY_ENTER,MOD_NOREPEAT,VK_RETURN);
    BOOL visible=recPlacePanel(TRUE);
    if((!recIndicators&&!recShowBounds())||(!visible&&(!rec.keyEsc||!rec.keyEnter))||!recLaunch()){
        DestroyWindow(panel);report(trayWnd,T(47));return;
    }
    rec.state=REC_LIVE;recStatus(TRUE);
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
static void recPaint(HWND panel,HDC dc){
    RECT client;GetClientRect(panel,&client);
    int saved=SaveDC(dc);
    SelectObject(dc,rec.font);
    if(rec.state==REC_WAIT&&rec.countdown){
        WCHAR line[96];
        recFill(dc,client,REC_CLEAR);
        smoothBoxStep(dc,0,0,client.right,client.bottom,recPx(min(rec.pick.radius,20)),rec.pick.bg,rec.pick.edge,recPx(pixelStep));
        RECT top=client;top.top+=recPx(7);top.bottom=recPx(37);
        RECT lower=client;lower.top=top.bottom;lower.bottom-=recPx(7);
        StringCchPrintfW(line,ARRAYSIZE(line),recWord(5),rec.countdown);
        recText(dc,top,line,rec.pick.fg);
        StringCchPrintfW(line,ARRAYSIZE(line),L"%s%s",recWord(1),rec.keyEsc?L"   Esc":L"");
        recText(dc,lower,line,rec.pick.accent);
    }else if(rec.state==REC_PICK){
        recFill(dc,client,RGB(29,30,33));
        if(rec.dragging){
            RECT r=rec.area;
            OffsetRect(&r,-rec.desktop.left,-rec.desktop.top);
            recFill(dc,r,REC_CLEAR);
            RECT outline=r;InflateRect(&outline,1,1);
            recPickEdges(dc,outline);
            WCHAR sz[72];StringCchPrintfW(sz,72,L"%ld × %ld",r.right-r.left,r.bottom-r.top);
            LONG x=max(0,min(client.right-recPx(136),r.left)),y=r.top-recPx(30);
            if(y<0)y=min(client.bottom-recPx(26),r.bottom+recPx(4));
            RECT size={x,y,x+recPx(136),y+recPx(26)};
            smoothBoxStep(dc,size.left,size.top,size.right-size.left,size.bottom-size.top,
                recPx(min(13,rec.pick.radius)),rec.pick.bg,rec.pick.edge,recPx(pixelStep));
            recText(dc,size,sz,rec.pick.fg);
        }else{
            RECT box=rec.hint;
            smoothBoxStep(dc,box.left,box.top,box.right-box.left,box.bottom-box.top,
                recPx(rec.pick.radius),rec.pick.bg,rec.pick.edge,recPx(pixelStep));
            RECT top=box;top.bottom-=recPx(26);
            recText(dc,top,rec.gif?T(48):
                T(49),rec.pick.fg);
            box.top+=recPx(25);
            recText(dc,box,recWord(4),rec.pick.fg);
        }
    }
    RestoreDC(dc,saved);
}
static LRESULT CALLBACK recProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    switch(msg){
    case WM_ERASEBKGND:return 1;
    case WM_SETCURSOR:{
        POINT p;GetCursorPos(&p);ScreenToClient(w,&p);
        SetCursor(LoadCursorW(NULL,rec.state==REC_PICK?IDC_CROSS:
            ((rec.state==REC_LIVE&&recHit(w,p))||(rec.state==REC_WAIT&&rec.countdown))?IDC_HAND:IDC_ARROW));return TRUE;
    }
    case WM_HOTKEY:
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
        PAINTSTRUCT ps;HDC d=BeginPaint(w,&ps);
        if(rec.state==REC_PICK||(rec.state==REC_WAIT&&rec.countdown))recPaint(w,d);
        EndPaint(w,&ps);
        if(rec.state>=REC_LIVE&&IsWindowVisible(w))recPresentPanel();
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
            POINT pt;GetCursorPos(&pt);MONITORINFO mi={0};mi.cbSize=sizeof(mi);
            if(GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mi))recSelect(mi.rcMonitor);
        }
        return 0;
    case WM_RBUTTONDOWN:if(rec.state==REC_PICK)recCancel();return 0;
    case WM_MOUSELEAVE:rec.hot=0;InvalidateRect(w,NULL,FALSE);return 0;
    case WM_LBUTTONDOWN:
        if(rec.state==REC_WAIT&&rec.countdown){recCancel();return 0;}
        if(rec.state==REC_LIVE){
            rec.pressed=recHit(w,(POINT){(short)LOWORD(b),(short)HIWORD(b)});
            if(rec.pressed){SetCapture(w);InvalidateRect(w,NULL,FALSE);}
        }
        else if(rec.state==REC_PICK){
            GetCursorPos(&rec.start);rec.area=recBounds(rec.start,rec.start);
            rec.dragging=TRUE;SetCapture(w);InvalidateRect(w,NULL,FALSE);
        }
        return 0;
    case WM_MOUSEMOVE:
        if(rec.state==REC_LIVE){
            int hit=recHit(w,(POINT){(short)LOWORD(b),(short)HIWORD(b)});
            if(hit!=rec.hot){
                TRACKMOUSEEVENT event={sizeof(event),TME_LEAVE,w,0};TrackMouseEvent(&event);
                rec.hot=hit;InvalidateRect(w,NULL,FALSE);
            }
        }else if(rec.dragging){
            POINT p;GetCursorPos(&p);rec.area=recBounds(rec.start,p);
            InvalidateRect(w,NULL,FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if(rec.pressed){
            int down=rec.pressed;rec.pressed=0;ReleaseCapture();
            if(rec.state==REC_LIVE&&recHit(w,(POINT){(short)LOWORD(b),(short)HIWORD(b)})==down){
                if(down==REC_DISCARD_ACTION)recCancel();else recStop();
            }
        }else if(rec.dragging){
            POINT p;GetCursorPos(&p);rec.dragging=FALSE;ReleaseCapture();
            recSelect(recBounds(rec.start,p));
        }
        return 0;
    case WM_CAPTURECHANGED:
        rec.dragging=FALSE;rec.pressed=0;InvalidateRect(w,NULL,FALSE);return 0;
    case WM_TIMER:
        if(a==1&&rec.state==REC_WAIT){
            KillTimer(w,1);
            if(rec.countdown)recDelayTick(GetTickCount64());else recStart();
        }
        else if(a==2&&rec.process){
            if(WaitForSingleObject(rec.process,0)==WAIT_OBJECT_0||
                (rec.state==REC_SAVING&&GetTickCount64()-rec.stopAt>10000))recFinish(FALSE);
            else if(rec.state==REC_LIVE&&IsWindowVisible(w)&&
                    (GetTickCount64()-rec.began)/1000!=rec.layout.elapsed)recPresentPanel();
        }
        return 0;
    case WM_CLOSE:recStop();return 0;
    case WM_DESTROY:if(w==rec.panel){recUnbindKeys();recHideBounds();}break;
    case WM_NCDESTROY:if(w==rec.panel)recRelease();break;
    }
    return DefWindowProcW(w,msg,a,b);
}
static void recordCommand(UINT cmd){
    if(testing)return;
    if(recordActive()){recStop();return;}
    if(cmd!=112&&cmd!=113)return;
    WNDCLASSW wc={0};wc.hInstance=inst;wc.lpfnWndProc=recProc;wc.lpszClassName=REC_CLASS;
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){
        report(trayWnd,T(53));return;
    }
    hideForRecording();
    int x=GetSystemMetrics(SM_XVIRTUALSCREEN),y=GetSystemMetrics(SM_YVIRTUALSCREEN);
    int width=GetSystemMetrics(SM_CXVIRTUALSCREEN),height=GetSystemMetrics(SM_CYVIRTUALSCREEN);
    rec.desktop=(RECT){x,y,x+width,y+height};rec.gif=cmd==113;
    POINT p;GetCursorPos(&p);HMONITOR monitor=MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi={0};mi.cbSize=sizeof(mi);GetMonitorInfoW(monitor,&mi);
    UINT dx=96,dy=96;GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&dx,&dy);rec.scale=(int)dx;
    rec.pick=surfaceStyle(&cfg);
    rec.font=appFontPx(recPx(13),FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);
    int middle=(mi.rcWork.left+mi.rcWork.right)/2-x,top=mi.rcWork.top-y+recPx(24);
    rec.hint=(RECT){middle-recPx(300),top,middle+recPx(300),top+recPx(60)};
    rec.panel=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED,REC_CLASS,T(54),
        WS_POPUP,x,y,width,height,NULL,NULL,inst,NULL);
    if(!rec.panel||!SetLayeredWindowAttributes(rec.panel,REC_CLEAR,167,LWA_COLORKEY|LWA_ALPHA)){
        if(rec.panel)DestroyWindow(rec.panel);else recRelease();
        report(trayWnd,T(55));return;
    }
    ShowWindow(rec.panel,SW_SHOW);SetForegroundWindow(rec.panel);SetFocus(rec.panel);
}

