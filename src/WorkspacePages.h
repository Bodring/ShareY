#pragma once
// Action pages and recent items share the capture/recording dispatcher with
// the tray. Only local, supported files are offered. No scan on repaint.
enum {
    WP_OPTIONS=4300,WP_AREA,WP_WINDOW,WP_DISPLAY,
    WP_MODE,WP_DESTINATION,WP_FORMAT,WP_EDIT,WP_TEXT,WP_QR,WP_AGAIN,WP_MORE,WP_DELAY,
    WP_TOOLS,WP_LAST,WP_LAST_EDIT,WP_LAST_TEXT,WP_LAST_REVEAL,
    WP_RECENT,WP_RECENT1,WP_RECENT2,WP_GALLERY,
    WP_RECORD_OPTIONS,WP_MP4,WP_DISPLAY_MP4,WP_GIF,WP_DISPLAY_GIF,WP_TUNE,WP_STOP,WP_PAUSE,WP_CANCEL,WP_END
};
enum { WORKSPACE_LIVE_TIMER=7711 };
static struct {
    RecentFiles files;
    WCHAR last[MAX_PATH];
    BOOL live;
} workspace;
#include "WorkspacePreview.h"
static LPCWSTR workspaceTitle(int id){
    switch(id){
    case WP_OPTIONS:case WP_RECORD_OPTIONS:return workspaceWord(WS_OPTIONS);
    case WP_AREA:return workspaceWord(WS_REGION);
    case WP_WINDOW:return workspaceWord(WS_WINDOW);
    case WP_DISPLAY:return workspaceWord(WS_SCREEN);
    case WP_MODE:return workspaceWord(cfg.v[QUICK]?WS_TAKE:WS_ANNOTATE);
    case WP_DESTINATION:return deliveryLabel(&cfg);
    case WP_FORMAT:return cfg.v[FMT]==0?L"PNG":cfg.v[FMT]==1?L"JPEG":workspaceWord(WS_AUTO);
    case WP_EDIT:return workspaceWord(WS_EDIT);
    case WP_TEXT:return workspaceWord(WS_OCR);
    case WP_QR:return workspaceWord(WS_QR);
    case WP_AGAIN:return workspaceWord(WS_REPEAT);
    case WP_MORE:return workspaceWord(WS_MORE);
    case WP_DELAY:return workspaceWord(WS_DELAY);
    case WP_TOOLS:return workspaceWord(WS_TOOLBAR);
    case WP_LAST:return workspaceWord(WS_OPEN);
    case WP_LAST_EDIT:return workspaceWord(WS_FILEEDIT);
    case WP_LAST_TEXT:return workspaceWord(WS_TEXT);
    case WP_LAST_REVEAL:return commandWord(CW_REVEAL);
    case WP_GALLERY:return pages[0];
    case WP_MP4:return workspaceWord(WS_MP4ZONE);
    case WP_DISPLAY_MP4:return workspaceWord(WS_MP4SCREEN);
    case WP_GIF:return workspaceWord(WS_GIFZONE);
    case WP_DISPLAY_GIF:return workspaceWord(WS_GIFSCREEN);
    case WP_TUNE:return workspaceWord(WS_TUNE);
    case WP_STOP:return workspaceWord(WS_STOP);
    case WP_CANCEL:return recordWord(VW_DISCARD);
    case WP_PAUSE:return workspaceWord(rec.paused?WS_RESUME:WS_PAUSE);
    }
    if(id>=WP_RECENT&&id<=WP_RECENT2&&workspace.files.count>id-WP_RECENT)
        return PathFindFileNameW(workspace.files.path[id-WP_RECENT]);
    return L"";
}
static BOOL workspaceEnabled(int id){
    if(id==WP_AGAIN)return canRepeat()&&!commandBlocked(SY_REPEAT);
    if(id>=WP_AREA&&id<=WP_DISPLAY)return !commandBlocked(SY_REGION);
    if(id>=WP_EDIT&&id<=WP_AGAIN)return !commandBlocked(SY_REGION);
    if(id>=WP_MP4&&id<=WP_DISPLAY_GIF)return !commandBlocked(SY_VIDEO);
    if(id==WP_STOP||id==WP_PAUSE)return rec.panel&&rec.state==REC_LIVE&&!rec.pausing&&(id!=WP_PAUSE||!rec.gif);
    if(id==WP_CANCEL)return rec.panel&&rec.state!=REC_SAVING&&!rec.pausing;
    return TRUE;
}
static void workspaceRefreshNames(void){
    if(!mainWnd)return;
    for(int id=WP_OPTIONS;id<WP_END;id++){
        HWND w=GetDlgItem(mainWnd,id);
        if(!w)continue;
        WCHAR current[MAX_PATH+1];GetWindowTextW(w,current,ARRAYSIZE(current));
        LPCWSTR title=workspaceTitle(id);
        if(lstrcmpW(current,title))SetWindowTextW(w,title);
        BOOL enabled=workspaceEnabled(id);
        if(!!IsWindowEnabled(w)!=enabled)EnableWindow(w,enabled);
    }
}
static void workspaceEnter(int page){
    int start=page==CAPTURE_PAGE?WP_OPTIONS:WP_RECORD_OPTIONS;
    int stop=page==CAPTURE_PAGE?WP_RECORD_OPTIONS:WP_END;
    if(!GetDlgItem(mainWnd,start))for(int id=start;id<stop;id++)
        item(page,id,workspaceTitle(id),0,0,100,32,-1);
    if(page==CAPTURE_PAGE){
        barRead(&panel);
        workspace.files.count=0;workspace.last[0]=0;
        if(!testing){
            recentRead(&workspace.files,NULL);
            if(!ocrSource(workspace.last))workspace.last[0]=0;
            workspaceRequestThumbs();
        }
    }
    workspace.live=recordActive();
    workspaceRefreshNames();
    if(workspace.live&&page==RECORD_PAGE)SetTimer(mainWnd,WORKSPACE_LIVE_TIMER,500,NULL);
    else KillTimer(mainWnd,WORKSPACE_LIVE_TIMER);
}
static void workspaceUpdate(void){
    if(!mainWnd||!ui.ready||!workspacePage(ui.tab)||ui.switching)return;
    workspaceEnter(ui.tab);moveItems();repaint();
}
static void workspaceActivity(HWND w){
    if(ui.tab!=RECORD_PAGE||!ui.ready||!recordActive()){
        KillTimer(w,WORKSPACE_LIVE_TIMER);
        if(ui.ready&&ui.tab==RECORD_PAGE)workspaceUpdate();
        return;
    }
    workspaceRefreshNames();
    RECT r={u(ui.left-12),u(95),u(ui.right+12),u(321)};InvalidateRect(w,&r,FALSE);
}
static BOOL workspaceCompact(void){return ui.right-ui.left<700;}
static BOOL workspaceSplit(void){return workspace.last[0]&&ui.right-ui.left>=700&&cfg.v[HISTORY_ON];}
static int workspaceToolsY(void){return workspaceCompact()?444:395;}
static int workspaceFilesY(void){return workspaceToolsY()+80;}
static int workspaceRecentY(void){return workspaceFilesY()+(workspace.last[0]&&!workspaceSplit()?78:0);}
static int workspaceHalf(void){return ui.left+(ui.right-ui.left-24)*46/100;}
static void workspaceCell(int k,int count,int left,int right,int gap,int *x,int *width){
    *x=left+MulDiv(k,right-left+gap,count);
    *width=left+MulDiv(k+1,right-left+gap,count)-gap-*x;
}
static BOOL workspacePlace(int id,int *x,int *y,int *width,int *height){
    int l=ui.left,r=ui.right,span=r-l;
    *x=l;*width=span;*height=34;
    if(id==WP_OPTIONS||id==WP_RECORD_OPTIONS||id==WP_GALLERY){
        *x=r-146;*width=146;*height=32;*y=id==WP_GALLERY?workspaceRecentY()-4:65;
        return id!=WP_GALLERY||cfg.v[HISTORY_ON];
    }
    if(id>=WP_AREA&&id<=WP_DISPLAY){
        if(id==WP_AREA){*y=110;*height=76;}
        else if(workspaceCompact()){*y=193+(id-WP_WINDOW)*52;*height=52;}
        else{*y=196;*height=64;workspaceCell(id-WP_WINDOW,2,l,r,10,x,width);}
        return TRUE;
    }
    if(id>=WP_MODE&&id<=WP_FORMAT){
        int n=min(span,470),first=n*37/100,last=n*26/100;
        *x=id==WP_MODE?l:id==WP_DESTINATION?l+first:l+n-last;
        *width=id==WP_MODE?first-4:id==WP_DESTINATION?n-first-last-4:last;
        *height=29;*y=workspaceCompact()?302:270;return TRUE;
    }
    if(id>=WP_EDIT&&id<=WP_DELAY){
        int k=id-WP_EDIT,n=workspaceCompact()?3:6;
        workspaceCell(k%n,n,l,r,0,x,width);
        *y=workspaceCompact()?364+(k/3)*36:343;*height=36;return TRUE;
    }
    if(id==WP_TOOLS){*y=workspaceToolsY();*height=54;return TRUE;}
    if(id>=WP_LAST&&id<=WP_LAST_REVEAL){
        if(!workspace.last[0])return FALSE;
        *y=workspaceFilesY()+34;
        if(workspaceSplit()){
            int space=min(202,ui.ch-*y-54);
            if(id==WP_LAST){*height=space;*width=workspaceHalf()-l;}
            else{
                *height=34;*y+=space+6;workspaceCell(id-WP_LAST_EDIT,3,l,workspaceHalf(),1,x,width);
            }
        }else{
            *height=36;workspaceCell(id-WP_LAST,4,l,r,4,x,width);
        }
        return TRUE;
    }
    if(id>=WP_RECENT&&id<=WP_RECENT2){
        int k=id-WP_RECENT;
        if(workspaceSplit()){
            *x=workspaceHalf()+24;*width=r-*x;
            *height=min(76,(ui.ch-workspaceRecentY()-54)/3);
        }else *height=40;
        *y=workspaceRecentY()+34+k*(*height);
        return cfg.v[HISTORY_ON]&&k<workspace.files.count&&*height>0&&*y+*height<=ui.ch-10;
    }
    if(id>=WP_MP4&&id<=WP_DISPLAY_GIF){
        int k=id-WP_MP4;
        *y=158+k*68+(k/2)*66;*height=68;return !workspace.live;
    }
    if(id==WP_TUNE){*y=workspace.live?333:526;*height=60;return TRUE;}
    if(id>=WP_STOP&&id<=WP_CANCEL){
        if(!workspace.live||rec.state==REC_SAVING||(id==WP_PAUSE&&rec.gif))return FALSE;
        if(rec.state<REC_LIVE&&id!=WP_CANCEL)return FALSE;
        int count=rec.state<REC_LIVE?1:rec.gif?2:3;
        int index=id==WP_CANCEL?count-1:id-WP_STOP;
        *y=270;*height=39;workspaceCell(index,count,l,r,10,x,width);return TRUE;
    }
    return FALSE;
}
static int workspaceRole(int id){
    switch(id){
    case WP_AREA:return 4;case WP_WINDOW:return 26;case WP_DISPLAY:return 25;
    case WP_EDIT:case WP_LAST_EDIT:return 44;case WP_TEXT:case WP_LAST_TEXT:return 66;
    case WP_MORE:return 16;case WP_AGAIN:return 29;case WP_TOOLS:return 39;
    case WP_LAST:return 30;case WP_LAST_REVEAL:return 11;case WP_TUNE:return 22;
    case WP_MP4:return 2;case WP_GIF:return 27;case WP_DISPLAY_MP4:case WP_DISPLAY_GIF:return 25;
    case WP_STOP:return 28;default:return -1;
    }
}
static void workspaceIcon(HDC d,int id,int x,int y,COLORREF ink){
    int index=workspaceRole(id);
    LPCWSTR code=id==WP_QR?L"utility/qr":(id==WP_TEXT||id==WP_LAST_TEXT)?L"sharey/copy-text":
        index>=0&&index<NROLE?roles[index].key:NULL;
    if(index>=0&&packBlitRaw(d,index,-1,u(x),u(y),u(16),ink,workspaceEnabled(id)?255:115))return;
    if(code&&utilityIcon(d,code,u(x),u(y),u(16),ink))return;
    LPCWSTR symbol=id==WP_CANCEL?L"\xE711":id==WP_QR?L"\xED14":id==WP_DELAY?L"\xE916":id==WP_PAUSE?rec.paused?L"\xE768":L"\xE769":L"\xE8A5";
    textAt(d,x,y-1,16,18,symbol,ui.symbol,ink,DT_CENTER);
}
static void workspaceHeading(HDC d,int x,int y,int span,LPCWSTR label,LPCWSTR hint){
    int first=hint?min(span-125,alLabelWidth(d,ui.heading,label)+16):span;
    textAt(d,x,y,first,28,label,ui.heading,ui.fg,0);
    if(hint)textAt(d,x+first,y,span-first,28,hint,ui.small,ui.dim,DT_RIGHT);
}
static void workspaceRecordingLine(HDC d,int x,int y,int w,BOOL gif){
    VideoSummary state=nextRecording(&cfg,gif);
    WCHAR details[280],format[160],audio[192],profile[160];
    videoDescription(&state,format,audio,profile);
    StringCchPrintfW(details,ARRAYSIZE(details),L"%d %s   ·   %s",videoValue(&state.options,gif?VID_GIF_FPS:VID_MP4_FPS),workspaceWord(WS_FPS),audio);
    workspaceHeading(d,x,y,w,gif?L"GIF":L"MP4",details);
}
static void workspaceClock(HDC d,int right,int y){
    WCHAR clock[40];recordingClock(recTime()/1000,clock);
    int digit=alLabelWidth(d,ui.title,L"0")+1,colon=alLabelWidth(d,ui.title,L":")+1;
    for(int j=1;j<=9;j++){
        WCHAR value[2]={(WCHAR)(L'0'+j),0};digit=max(digit,alLabelWidth(d,ui.title,value)+1);
    }
    for(int i=lstrlenW(clock)-1;i>=0;i--){
        WCHAR value[2]={clock[i],0};
        int step=clock[i]==L':'?colon:digit;
        right-=step;textAt(d,right,y,step,39,value,ui.title,ui.fg,DT_CENTER);
    }
}
static void liveCard(HDC d,int l,int r){
    int w=r-l;
    formCard(d,111,147);
    LPCWSTR status=rec.state==REC_SAVING?recordWord(VW_SAVE):rec.state==REC_PICK?workspaceWord(WS_AREAKEY):
        rec.state==REC_WAIT?recordWord(VW_PREPARE):workspaceWord(rec.paused?WS_PAUSE:WS_RECORD);
    COLORREF ink=rec.state==REC_LIVE&&!rec.paused&&!ui.contrast?(ui.edit.side==1?RGB(193,32,46):RGB(255,97,108)):ui.activePage;
    box(d,l+5,134,9,9,5,ink,ink);
    textAt(d,l+25,119,w-204,39,status,ui.heading,ui.fg,0);
    if(rec.state==REC_WAIT&&rec.countdown){
        ULONGLONG now=GetTickCount64();
        WCHAR left[90];StringCchPrintfW(left,90,L"%s · %llu",recordWord(VW_WAIT),now>=rec.deadline?0:(rec.deadline-now+999)/1000);
        textAt(d,r-183,119,179,39,left,ui.body,ui.fg,DT_RIGHT);
    }else workspaceClock(d,r-4,119);
    formRule(d,163);
    VideoSummary state;
    if(!liveRecordingPrefs(&state))return;
    WCHAR format[160],audio[192],profile[160],dimensions[220];
    videoDescription(&state,format,audio,profile);
    StringCchPrintfW(dimensions,220,L"%s    ·    %ld × %ld",format,rec.area.right-rec.area.left,rec.area.bottom-rec.area.top);
    textAt(d,l+5,171,w-10,25,rec.state==REC_PICK?format:dimensions,ui.body,ui.fg,0);
    textAt(d,l+5,196,w-10,24,audio,ui.small,ui.dim,0);
    if(rec.state==REC_LIVE)textAt(d,l+5,221,w-10,24,rec.keyEnter&&rec.keyEsc?recordWord(VW_KEYS):workspaceWord(WS_REC_STOP),ui.small,ui.dim,0);
}
static void workspacePaint(HDC d){
    int l=ui.left,r=ui.right,span=r-l;
    if(!titleInBar())textAt(d,l,60,span-158,42,pages[ui.tab],ui.title,activeTitle(FALSE),0);
    if(ui.tab==RECORD_PAGE){
        if(workspace.live)liveCard(d,l,r);
        else{
            workspaceRecordingLine(d,l,120,span,FALSE);
            workspaceRecordingLine(d,l,322,span,TRUE);
        }
        return;
    }
    workspaceHeading(d,l,workspaceCompact()?333:310,span,workspaceWord(WS_ACTIONS),NULL);
    if(workspace.last[0])workspaceHeading(d,l,workspaceFilesY(),workspaceSplit()?workspaceHalf()-l:span,
        workspaceWord(WS_LAST),workspaceSplit()?NULL:PathFindFileNameW(workspace.last));
    int y=workspaceRecentY();
    if(workspaceSplit()){l=workspaceHalf()+24;span=r-l;}
    workspaceHeading(d,l,y,span-145,cfg.v[HISTORY_ON]?workspaceWord(WS_RECENT):T(252),NULL);
    if(!workspace.files.count){
        y+=34;
        int height=min(117,ui.ch-y-12);if(height<33)return;
        box(d,l,y,span,height,radiusFor(30),ui.fill,ui.contrast?ui.fg:ui.fill);
        WCHAR text[240],key[100];keyDescription(boundKeys[0],key,ARRAYSIZE(key));
        if(!cfg.v[HISTORY_ON])StringCchCopyW(text,240,T(253));
        else if(boundKeys[0])StringCchPrintfW(text,240,L"%s %s",workspaceWord(WS_START),key);
        else StringCchPrintfW(text,240,L"%s  ·  %s",commandWord(CW_START),keyStatus(keyState(0,keyConflicts())));
        textAt(d,l+12,y+(height>=62?height/2-26:(height-23)/2),span-24,23,text,ui.body,ui.fg,DT_CENTER);
        if(height>=62)textAt(d,l+12,y+height/2+1,span-24,24,workspaceWord(WS_CMD),ui.small,ui.dim,DT_CENTER);
    }
}


static void workspaceGroup(HDC d,int w,int h,BOOL top,BOOL bottom,COLORREF fill){
    int curve=radiusFor(28);
    box(d,0,0,w,h,curve,fill,ui.contrast?ui.fg:fill);
    if(!top)drawRect(d,0,0,w,h/2,fill);
    if(!bottom){
        drawRect(d,0,h/2,w,h-h/2,fill);
        drawRect(d,58,h-1,w-74,1,ui.line);
    }
}
static void workspaceDraw(HDC d,int id,int w,int h,BOOL hover,double heat){
    BOOL enabled=IsWindowEnabled(GetDlgItem(mainWnd,id));
    if(!enabled){heat=0;hover=FALSE;}
    LPCWSTR title=workspaceTitle(id);
    COLORREF fg=enabled?ui.fg:ui.dim,highlight=enabled?ui.activePage:ui.dim;
    COLORREF ink=enabled?hover?ui.activePage:ui.ink:mix(ui.bg,ui.fg,38);
    COLORREF fill=slideMix(ui.fill,mix(ui.fill,ui.activePage,ui.pressed?20:10),heat);
    if(id==WP_OPTIONS||id==WP_RECORD_OPTIONS||id==WP_GALLERY){
        if(hover)box(d,0,0,w,h,radiusFor(h),ui.hi,ui.hi);
        int left=max(8,w-11-alLabelWidth(d,ui.body,title)-25);
        packBlitRaw(d,id==WP_GALLERY?0:22,-1,u(left),u((h-16)/2),u(16),ink,255);
        textAt(d,left+24,0,w-left-33,h,title,ui.body,hover?highlight:fg,DT_RIGHT);return;
    }
    if(id>=WP_AREA&&id<=WP_DISPLAY){
        BOOL main=id==WP_AREA;
        int key=main?0:id==WP_WINDOW?2:1;
        COLORREF face=main?mix(fill,highlight,hover?18:9):fill;
        COLORREF border=ui.contrast?ui.fg:main?mix(face,highlight,hover?75:36):hover?highlight:face;
        box(d,0,0,w,h,radiusFor(h),face,border);
        workspaceIcon(d,id,main?21:16,(h-16)/2,ink);
        int left=main?54:45,end=w-16;
        if(boundKeys[key]){
            WCHAR value[96];keyDescription(boundKeys[key],value,ARRAYSIZE(value));
            int n=min(w*45/100,alLabelWidth(d,ui.small,value)+18);
            int top=main?(h-27)/2:h/2-24;
            COLORREF plate=main?highlight:mix(face,fg,6);
            box(d,end-n,top,n,main?27:23,radiusFor(12),plate,plate);
            textAt(d,end-n+4,top,n-8,main?27:23,value,ui.small,main?ui.onAccent:ui.dim,DT_CENTER);
            end-=n+8;
        }
        LPCWSTR detail=main?workspaceWord(cfg.v[QUICK]?cfg.spaceText?WS_AREAKEY:WS_AREAFAST:WS_AREAEDIT):
            workspaceWord(id==WP_WINDOW?WS_FOREGROUND:WS_POINTER);
        textAt(d,left,h/2-(main?27:24),end-left,main?29:24,title,main?ui.title:ui.heading,hover?highlight:fg,0);
        textAt(d,left,h/2+2,(main?end:w-14)-left,22,detail,ui.small,ui.dim,0);return;
    }
    if(id>=WP_MP4&&id<=WP_DISPLAY_GIF){
        BOOL primary=id==WP_MP4||id==WP_GIF;
        int key=primary?(id==WP_MP4?3:4):-1;
        workspaceGroup(d,w,h,primary,!primary,fill);
        COLORREF chip=mix(fill,primary?highlight:ui.fg,primary?15:6);
        box(d,13,(h-34)/2,34,34,radiusFor(24),chip,chip);
        workspaceIcon(d,id,22,(h-16)/2,primary?highlight:ink);
        int end=w-42;
        if(key>=0&&boundKeys[key]){
            WCHAR keyText[96];keyDescription(boundKeys[key],keyText,ARRAYSIZE(keyText));
            int kw=min(w/3,alLabelWidth(d,ui.number,keyText)+18);
            COLORREF plate=mix(fill,ui.fg,6);
            box(d,end-kw,(h-25)/2,kw,25,radiusFor(12),plate,plate);
            textAt(d,end-kw+3,0,kw-6,h,keyText,ui.number,ui.dim,DT_CENTER);end-=kw+12;
        }
        LPCWSTR detail=id==WP_AREA?workspaceWord(cfg.v[QUICK]?cfg.spaceText?WS_AREAKEY:WS_AREAFAST:WS_AREAEDIT):
            id==WP_WINDOW?workspaceWord(WS_FOREGROUND):id==WP_DISPLAY?workspaceWord(WS_POINTER):
            primary?workspaceWord(WS_REC_STOP):workspaceWord(WS_WHOLE);
        textAt(d,61,h/2-22,end-61,23,title,ui.heading,hover?highlight:fg,0);
        textAt(d,61,h/2+2,end-61,20,detail,ui.small,ui.dim,0);
        textAt(d,w-32,0,24,h,L"\xE76C",ui.symbol,hover?highlight:ui.dim,DT_CENTER);return;
    }
    if(id>=WP_MODE&&id<=WP_FORMAT){
        if(hover)box(d,0,0,w,h,radiusFor(h),ui.fill,ui.fill);
        else if(id!=WP_FORMAT)drawRect(d,w-1,8,1,h-16,ui.edge);
        WCHAR label[118];StringCchCopyW(label,118,title);
        if(id==WP_FORMAT&&cfg.v[FMT]==1)StringCchPrintfW(label,118,L"JPEG %d%%",cfg.v[QUALITY]);
        if(id==WP_FORMAT&&cfg.v[EXPORT_SCALE]!=100){
            WCHAR size[32];StringCchPrintfW(size,32,L"  ·  %d%%",cfg.v[EXPORT_SCALE]);StringCchCatW(label,118,size);
        }
        textAt(d,4,0,w-24,h,label,ui.small,hover?highlight:ui.dim,DT_CENTER);
        textAt(d,w-23,0,20,h,L"\xE70D",ui.symbol,ui.dim,DT_CENTER);return;
    }
    if(id==WP_TOOLS||id==WP_TUNE){
        box(d,0,0,w,h,radiusFor(h),fill,ui.contrast?ui.fg:fill);
        int end=w-36;
        if(id==WP_TOOLS){
            int count=0;for(int i=0;i<LB_TOOLS;i++)if(panel.on[panel.order[i]])count++;
            int area=max(92,min(w/2,end-266)),step=26;
            int n=min(count,area/step);int start=end-step*n;
            for(int i=0,j=0;i<LB_TOOLS&&j<n;i++)if(panel.on[panel.order[i]]){
                barIcon(d,panel.order[i],start+j*step,(h-16)/2,16,TRUE);j++;
            }
            end=start-10;
        }
        workspaceIcon(d,id,17,(h-16)/2,ink);
        textAt(d,46,h/2-22,end-46,22,title,ui.heading,hover?highlight:fg,0);
        textAt(d,46,h/2,end-46,20,id==WP_TOOLS?workspaceWord(WS_CUSTOM):ST(0),ui.small,ui.dim,0);
        textAt(d,w-31,0,24,h,L"\xE76C",ui.symbol,ui.dim,DT_CENTER);return;
    }
    if(workspaceSplit()&&id==WP_LAST){
        box(d,0,0,w,h,radiusFor(h),fill,hover?highlight:ui.edge);
        if(!workspaceThumbnail(d,0,8,8,w-16,h-44))workspaceIcon(d,id,w/2-8,(h-38)/2,ink);
        textAt(d,13,h-32,w-44,26,PathFindFileNameW(workspace.last),ui.body,fg,DT_PATH_ELLIPSIS);
        textAt(d,w-31,h-32,25,26,L"\xE8A7",ui.symbol,ui.dim,DT_CENTER);return;
    }
    if(id>=WP_RECENT&&id<=WP_RECENT2){
        int k=id-WP_RECENT;
        if(hover)box(d,0,0,w,h,radiusFor(h),fill,fill);
        int start=39;
        if(workspaceSplit()&&workspaceThumbnail(d,k+1,6,8,76,h-16))start=98;
        else if(k<workspace.files.count)packBlitRaw(d,alKind(workspace.files.path[k])==1?0:2,-1,u(9),u((h-16)/2),u(16),ink,255);
        textAt(d,start,0,w-start-36,h,title,ui.body,hover?highlight:fg,DT_PATH_ELLIPSIS);
        if(k+1<workspace.files.count)drawRect(d,start,h-1,w-start,1,ui.line);
        if(hover)textAt(d,w-32,0,26,h,L"\xE8A7",ui.symbol,ui.dim,DT_CENTER);return;
    }
    WCHAR delay[56];
    if(id==WP_DELAY&&cfg.captureDelay){StringCchPrintfW(delay,56,L"%d s",cfg.captureDelay);title=delay;}
    if(hover||ui.contrast||id>=WP_STOP)buttonBox(d,0,0,w,h,radiusFor(h),fill,ui.contrast?ui.fg:fill,FALSE);
    if(alLabelWidth(d,ui.body,title)>w-34){
        int shortId=id==WP_DELAY?WS_DELAY_SHORT:id==WP_LAST_REVEAL?WS_REVEAL_SHORT:
            id==WP_LAST_TEXT?WS_COPY_SHORT:id==WP_MORE?WS_MORE_SHORT:-1;
        if(shortId>=0)title=workspaceWord(shortId);
    }
    int left=max(6,(w-24-alLabelWidth(d,ui.body,title))/2);
    workspaceIcon(d,id,left,(h-16)/2,ink);
    textAt(d,left+23,0,w-left-27,h,title,alLabelWidth(d,ui.body,title)>w-left-27?ui.small:ui.body,hover?highlight:fg,0);
}
static void workspaceAction(int id){
    if(!mainWnd||!workspaceEnabled(id)||!saveChanged())return;
    if(id>=WP_RECENT&&id<=WP_RECENT2){
        int index=id-WP_RECENT;
        if(index<workspace.files.count&&cfg.v[HISTORY_ON]){
            alOpenPath(workspace.files.path[index],FALSE);
        }
        return;
    }
    if(id>=WP_LAST&&id<=WP_LAST_REVEAL){
        static const int actions[]={LAST_OPEN,LAST_EDIT,SY_OCR,LAST_REVEAL};
        runLastAction(actions[id-WP_LAST],workspace.last);
        return;
    }
    switch(id){
    case WP_OPTIONS:case WP_MODE:changePage(1);return;
    case WP_DESTINATION:changePage(3);return;
    case WP_FORMAT:changePage(6);return;
    case WP_TOOLS:changePage(BAR_PAGE);return;
    case WP_GALLERY:changePage(0);return;
    case WP_RECORD_OPTIONS:case WP_TUNE:changePage(10);return;
    case WP_MORE:openCommands(TRUE);return;
    case WP_STOP:if(!testing)recStop();return;
    case WP_PAUSE:if(!testing)recPause();return;
    case WP_CANCEL:{
        HWND session=rec.panel;
        if(!testing&&(rec.state<REC_LIVE||MessageBoxW(mainWnd,recordWord(VW_DISCARD_PROMPT),NAME,
             MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)==IDYES)&&session==rec.panel&&workspaceEnabled(id))recCancel();
        return;
    }
    case WP_DISPLAY_MP4:case WP_DISPLAY_GIF:{
        if(testing){rawActions++;return;}
        CaptureDisplay display;
        if(!displayAtPointer(&display)){report(mainWnd,captureLabel(DISPLAY_CHANGED));return;}
        recordCommandAt(id==WP_DISPLAY_MP4?SY_VIDEO:SY_GIF,&display,&display.info.rcMonitor);
        return;
    }
    default:break;
    }
    static const int actions[WP_END-4300]={
        [WP_AREA-4300]=SY_REGION,[WP_WINDOW-4300]=SY_WINDOW,[WP_DISPLAY-4300]=SY_MONITOR,
        [WP_EDIT-4300]=ANNOTATE_REGION,[WP_TEXT-4300]=OCR_REGION,[WP_QR-4300]=QR_REGION,
        [WP_AGAIN-4300]=SY_REPEAT,[WP_DELAY-4300]=SHOT_DELAY,
        [WP_MP4-4300]=SY_VIDEO,[WP_GIF-4300]=SY_GIF};
    if(id>=4300&&id<WP_END&&actions[id-4300])runWorkspaceAction(actions[id-4300]);
}
