#pragma once
// A short-lived editor for browser/PDF content. Only the ShareY worker owns
// the browser connection. This child sees two anonymous pixel sections and
// integers over inherited pipes, never URLs, DOM access or arbitrary paths.
typedef struct {LONG w,h; INT64 section;} SourceFrame;
typedef struct {LONG state,x,y,w,h,percent,mask;} SourceSelection;
static BOOL sourceRead(SourceFrame *frame){
    BYTE *p=(BYTE*)frame;
    for(DWORD left=sizeof(*frame);left;){
        DWORD done=0;
        if(!ReadFile(GetStdHandle(STD_INPUT_HANDLE),p,left,&done,NULL)||!done)return FALSE;
        p+=done;left-=done;
    }
    return frame->section&&renderFits(frame->w,frame->h);
}
static BOOL sourceWrite(const void *buf,DWORD bytes){
    DWORD sent=0;
    return WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),buf,bytes,&sent,NULL)&&sent==bytes;
}
static BOOL sourceSelect(Session *s,int simulate){
    // A deterministic selection for end-to-end tests, never an actual desktop capture.
    if(testing){
        shot.haveFrame=TRUE;s->phase=PRESENTED;beginLaunchBar();
        if(simulate==2){cancelEarly();return TRUE;}
        int w=min(s->width,160),h=min(s->height,90);
        LONG x=min(s->width-w,140),y=min(s->height-h,120);
        shot.start=(POINT){x,y};shot.last=(POINT){x+w,y+h};
        shot.down=shot.review=TRUE;s->phase=DRAGGING;
        if(simulate==3){
            if(!studioPrepare()||!startPaint())return FALSE;
            ed.list[0]=(Mark){.tool=8,.style=ed.style[8],.a={x+22,y+80},.b={x+123,y+40}};
            ed.n=1;
        }
        dragDone();return s->phase==CROPPED;
    }
    POINT pointer={0};GetCursorPos(&pointer);
    MONITORINFO mon={.cbSize=sizeof(mon)};
    if(!GetMonitorInfoW(MonitorFromPoint(pointer,MONITOR_DEFAULTTONEAREST),&mon))return FALSE;
    RECT m=mon.rcMonitor;
    if(s->width>m.right-m.left||s->height>m.bottom-m.top||s->width<240||s->height<200)return FALSE;
    s->left=m.left+(m.right-m.left-s->width)/2;
    s->top=m.top+(m.bottom-m.top-s->height)/2;
    beginEarly();
    if(!shot.early)return FALSE;
    displayFrame();
    while(shot.early){
        DWORD wait=MsgWaitForMultipleObjectsEx(0,NULL,300,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(wait==WAIT_FAILED)return FALSE;
        if(wait==WAIT_TIMEOUT){
            DWORD ready;
            if(!PeekNamedPipe(GetStdHandle(STD_INPUT_HANDLE),NULL,0,NULL,&ready,NULL))return FALSE;
        }
        MSG msg;
        while(shot.early&&PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)return FALSE;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
    }
    return s->phase==CROPPED||s->phase==CANCELLED;
}
static int runSourceEditor(int simulate){
    HANDLE in=GetStdHandle(STD_INPUT_HANDLE),out=GetStdHandle(STD_OUTPUT_HANDLE);
    if(GetFileType(in)!=FILE_TYPE_PIPE||GetFileType(out)!=FILE_TYPE_PIPE)return 10;
    SourceFrame preview={0},result={0};
    if(!sourceRead(&preview))return 11;
    Session s={.cmd=109,.width=preview.w,.height=preview.h};
    shot.ctl=&s;shot.busy=shot.quick=TRUE;
    shot.pixels=(HANDLE)(INT_PTR)preview.section;
    shot.decision=CreateEventW(NULL,FALSE,FALSE,NULL);
    cfg.v[DETECT]=0; // underlying desktop windows have no relationship with the preview
    // Independent of the desktop resize preference. Only this shot changes.
    ed.scale=testing?400:200;
    SourceSelection selected={.state=-1};
    int status=12;
    if(shot.decision&&mapFrame(shot.pixels)&&shot.source&&sourceSelect(&s,simulate)){
        selected=(SourceSelection){s.phase==CROPPED?1:0,s.x,s.y,s.w,s.h,s.percent,s.masked};
    }
    if(sourceWrite(&selected,sizeof(selected))&&selected.state==0)status=0;
    else if(selected.state==1&&sourceRead(&result)){
        Scratch z={0};
        RECT area={s.x,s.y,s.x+s.w,s.y+s.h};
        LONG success=0;
        HANDLE mapping=(HANDLE)(INT_PTR)result.section;
        if((s.w*s.percent+50)/100==result.w&&(s.h*s.percent+50)/100==result.h&&
            makeScratch(&z,(RECT){0,0,result.w,result.h},mapping)){
            success=renderAnnotations(&z,area);
            GdiFlush();
        }
        dropScratch(&z);CloseHandle(mapping);
        if(sourceWrite(&success,sizeof(success))&&success)status=0;
    }
    stopEarly();
    if(shot.decision)CloseHandle(shot.decision);
    shot.decision=NULL;shot.ctl=NULL;
    return status;
}
