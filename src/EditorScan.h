#pragma once
#include "OcrWords.h"
#include "ScanWords.h"
// A selection owns a single worker. Input is a flattened BGRA section of just
// this rectangle. No command line contains text, image bytes or a file name.
enum { SCAN_TIMER=6881, SCN_PREV=1, SCN_NEXT, SCN_COPY, SCN_LINK, SCN_CLOSE, SCN_BUTTONS };
static struct {
    AlJob job;
    HWND owner;
    ScanReply *reply;
    HANDLE alpha;
    RECT area,box,button[SCN_BUTTONS];
    DWORD kind,sequence,index;
    ULONGLONG started;
    int count,down,hot,focus;
    BOOL ready,link,modal;
    LPCWSTR message;
} scan;
static BOOL scanActive(void){return scan.kind!=0;}
static void scanReset(void){
    if(scan.owner)KillTimer(scan.owner,SCAN_TIMER);
    alShutdownJob(&scan.job);
    if(scan.reply){
        SecureZeroMemory(scan.reply,sizeof(*scan.reply));
        UnmapViewOfFile(scan.reply);
    }
    if(scan.alpha)CloseHandle(scan.alpha);
    ZeroMemory(&scan,sizeof(scan));
}
static void scanDismiss(HWND w,BOOL leave){
    BOOL resume=scan.modal;
    RECT box=scan.box;scanReset();
    if(w!=shot.early||!w)return;
    if(resume){
        if(!testing){SetForegroundWindow(w);SetFocus(w);SetCapture(w);}
        ed.modal=FALSE;
    }
    if(leave&&shot.scanQr){cancelEarly();return;}
    editorBarUpdate(w);barRedraw(w,box);
}
static BOOL scanFrame(RECT area,HANDLE frame){
    Scratch z={0};
    BOOL ok=composite(&z,area,frame);
    if(ok){
        int width=z.c.w,height=z.c.h;
        for(int i=0;i<width*height;i++){
            DWORD c=z.c.pixels[i];
            // Desktop DIBs use BGRX. Documents can contain invisible RGB in
            // fully transparent pixels. Do not expose it to the decoder.
            z.c.pixels[i]=inProject()&&(c>>24)!=255?0u:(c|0xff000000u);
        }
        if(shot.review&&ed.kind>1){
            fitLasso(area);
            ok=(ed.kind!=3||(ed.shape&&ed.shapeN>=3))&&
                assistMask(z.c.pixels,width,(RECT){0,0,width,height},
                    ed.kind==3?ed.shape:NULL,ed.kind==3?ed.shapeN:0);
        }
    }
    dropScratch(&z);return ok;
}
#ifdef SY_M1_METRICS
// Resolve the snapshot here while the current side and explicit surface are
// known. File-based OCR still receives the raw colours from its own caller.
static void ebOcrPalette(OcrRequest *style){
    BOOL light=captureLightSide();
    DWORD custom=cfg.theme.side[light].surface;
    COLORREF fill=shot.contrastFrame?shot.paper:custom?custom-1:automaticSurface(shot.paper,shot.ink,light);
    PvPanelColors colors=pvPanelTheme(shot.paper,shot.ink,fill,style->accent,
        pvStyle.values[pvUI_text]?pvStyle.values[pvUI_lift]:pvRules[pvUI_lift].initial,light,custom!=0);
    style->background=colors.paper;style->foreground=colors.ink;style->field=colors.card;
    if(light&&colors.resolved)style->accent=readableAccent(shot.accent,colors.paper);
}
#endif
static BOOL scanDispatch(HWND w,DWORD kind,RECT area){
    int width=area.right-area.left,height=area.bottom-area.top;
    if(!w||scan.kind||width<1||height<1||width>32768||height>32768||
       (UINT64)width*height>SCAN_LIMIT)return FALSE;
    scan.owner=w;scan.kind=kind;scan.area=area;scan.sequence=GetClipboardSequenceNumber();
    ScanRequest request={.width=width,.height=height,.kind=kind,
        .style={.language=currentLanguage,.background=shot.paper,.foreground=shot.ink,
            .field=ebSurface(),.accent=readableAccent(shot.accent,shot.paper),.sequence=scan.sequence}};
#ifdef SY_M1_METRICS
    if(kind==SCAN_REVIEW)ebOcrPalette(&request.style);
#endif
    request.style.onAccent=textLuminance(request.style.accent)>.17913?RGB(0,0,0):RGB(255,255,255);
    HANDLE frame=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,width*height*4,NULL);
    HANDLE reply=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,sizeof(ScanReply),NULL);
    DWORD n=0;BOOL ok=FALSE;
    if(!frame||!reply||!scanFrame(area,frame))goto done;
    scan.reply=MapViewOfFile(reply,FILE_MAP_WRITE,0,0,sizeof(ScanReply));
    if(!scan.reply||!alStartJob(&scan.job,L"--scan-area"))goto done;
    if(!DuplicateHandle(GetCurrentProcess(),frame,scan.job.process,&request.frame,FILE_MAP_READ,FALSE,0)||
       !DuplicateHandle(GetCurrentProcess(),reply,scan.job.process,&request.reply,FILE_MAP_WRITE,FALSE,0))goto done;
    if(kind==SCAN_REVIEW&&!testing)AllowSetForegroundWindow(GetProcessId(scan.job.process));
    if(!SetTimer(w,SCAN_TIMER,40,NULL)||
       !WriteFile(scan.job.send,&request,sizeof(request),&n,NULL)||n!=sizeof(request))goto done;
    scan.started=GetTickCount64();
    if(kind==SCAN_QR&&(inProject()||(shot.review&&ed.kind>1))){scan.alpha=frame;frame=NULL;}
    if(kind==SCAN_REVIEW){
        ed.modal=scan.modal=TRUE;
        if(GetCapture()==w)ReleaseCapture();
    }
    ok=TRUE;
done:
    if(frame)CloseHandle(frame);
    if(reply)CloseHandle(reply);
    if(!ok)scanReset();
    return ok;
}
static BOOL maskAllowed(RECT area,RECT relative){
    return !IsRectEmpty(&relative)&&relative.left>=0&&relative.top>=0&&
        relative.right<=area.right-area.left&&relative.bottom<=area.bottom-area.top;
}
// One history entry for the entire operation. Nothing is mutated unless the
// set fits and every rectangle can be applied in document coordinates.
static DWORD scanMasks(HWND w,RECT area,const ScanReply *reply){
    if(!reply->count)return SCAN_NONE;
    if(reply->count>SCAN_MASKS||reply->count>(unsigned)(MAX_MARKS-ed.n))return SCAN_MANY;
    BYTE selected[MAX_MARKS]={0};
    for(unsigned i=0;i<reply->count;i++){
        if(!maskAllowed(area,reply->masks[i]))return SCAN_FAILED;
        selected[ed.n+i]=1;
    }
    if(!studioPrepare()||!startPaint()||!recordBatch(selected,TRUE,FALSE))return SCAN_FAILED;
    for(unsigned i=0;i<reply->count;i++){
        RECT r=reply->masks[i];OffsetRect(&r,area.left,area.top);
        Mark m={.tool=5,.style=ed.style[5],.a={r.left,r.top},.b={r.right,r.bottom}};
        m.style.width=m.style.dash=m.style.radius=0;
        m.style.stroke=m.style.fill=RGB(0,0,0);m.style.alpha=m.style.fillAlpha=255;
        ed.list[ed.n++]=m;
    }
    setPick(w,makePick(selected));finishChange();barRedraw(w,lb.desktop);
    return SCAN_DONE;
}
static BOOL codeVisible(RECT area,RECT r,const DWORD *alpha){
    if(!maskAllowed(area,r))return FALSE;
    if(alpha)for(int y=r.top;y<r.bottom;y++)for(int x=r.left;x<r.right;x++)
        if((alpha[y*(area.right-area.left)+x]>>24)!=255)return FALSE;
    // Error correction can reconstruct a partially covered code. Never
    // return a code overlapping a redaction, even when decoding succeeded.
    OffsetRect(&r,area.left,area.top);
    for(int i=0;i<ed.n;i++){
        Mark *m=ed.list+i;
        if(((m->tool==5||m->tool==6)&&m->style.fillAlpha>0)||(m->tool>=18&&m->tool<=20)){
            RECT cover=visualBox(m),overlap;
            if(IntersectRect(&overlap,&cover,&r))return FALSE;
        }
    }
    return TRUE;
}
static DWORD visibleCodes(void){
    ScanReply *reply=scan.reply;
    if(!reply->count||reply->count>SCAN_CODES)return SCAN_FAILED;
    const DWORD *alpha=scan.alpha?MapViewOfFile(scan.alpha,FILE_MAP_READ,0,0,0):NULL;
    if(scan.alpha&&!alpha)return SCAN_FAILED;
    int count=0;
    for(unsigned i=0;i<reply->count;i++){
        ScanCode *code=reply->codes+i;
        if(code->text[0]&&!code->text[SCAN_PAYLOAD-1]&&codeVisible(scan.area,code->bounds,alpha)){
            if((unsigned)count!=i)reply->codes[count]=*code;
            count++;
        }
    }
    if(alpha){UnmapViewOfFile(alpha);CloseHandle(scan.alpha);scan.alpha=NULL;}
    for(unsigned i=count;i<reply->count;i++)SecureZeroMemory(reply->codes+i,sizeof(ScanCode));
    scan.count=count;
    return count?SCAN_DONE:SCAN_BLOCKED;
}
static LPCWSTR scanFailure(DWORD kind,DWORD status){
    if(status==SCAN_NONE){
        if(kind==SCAN_QR)return scanWord(SW_QR_NONE);
        if(kind==SCAN_REDACT)return scanWord(SW_MASK_NONE);
        return ocrLabel(currentLanguage,OCR_EMPTY);
    }
    if(status==SCAN_MANY)return scanWord(SW_LIMIT);
    if(status==SCAN_LANGUAGE)return ocrLabel(currentLanguage,OCR_UNAVAILABLE);
    if(status==SCAN_UNSUPPORTED)return scanWord(SW_UNSUPPORTED);
    if(status==SCAN_BLOCKED)return scanWord(SW_MASKED);
    return scanWord(SW_FAILED);
}
#include "ScanPanel.h"
static void scanStart(HWND w,DWORD kind){
    if(scan.kind||!inStudio()||!w||footer.help||measuring||ed.modal||ed.text||ed.action)return;
    if(!scanReady()&&!(shot.scanQr&&kind==SCAN_QR&&shot.review)){
        studioNotice(scanWord(SW_SELECT));return;
    }
    RECT area=shot.review?selectionRect():lb.desktop;
    if(!scanDispatch(w,kind,area)){studioNotice(scanWord(SW_FAILED));return;}
    footer.focus=footer.hot=footer.down=0;
    assistMove(w,ed.mouse,FALSE,FALSE);hoverBar(w,0);
    editorBarUpdate(w);scanLayout(w);
}
static void scanPoll(HWND w){
    if(!scan.job.process||scan.owner!=w)return;
    DWORD exitCode=OCR_FAILED;
    DWORD state=WaitForSingleObject(scan.job.process,0);
    if(state==WAIT_TIMEOUT&&(scan.modal||GetTickCount64()-scan.started<65000))return;
    KillTimer(w,SCAN_TIMER);
    if(state==WAIT_OBJECT_0&&!GetExitCodeProcess(scan.job.process,&exitCode))exitCode=OCR_FAILED;
    alShutdownJob(&scan.job);
    RECT area=shot.review?selectionRect():lb.desktop;
    if(w!=shot.early||!inStudio()||!EqualRect(&area,&scan.area)){
        scanDismiss(w,FALSE);return;
    }
    ScanReply *reply=scan.reply;
    DWORD kind=scan.kind,status=exitCode?SCAN_FAILED:reply->status;
    LPCWSTR note=NULL;
    WCHAR line[176];
    if(kind==SCAN_QR){
        if(status==SCAN_DONE)status=visibleCodes();
        scan.ready=TRUE;
        if(status!=SCAN_DONE)scan.message=scanFailure(kind,status);
        else if(scan.count>1||reply->count>1)scan.message=scanWord(SW_PICK);
        else if(GetClipboardSequenceNumber()!=scan.sequence)scan.message=scanWord(SW_CHANGED);
        else scan.message=scanWord(copyNativeTextAt(w,reply->codes[0].text,TRUE,scan.sequence)?SW_QR_DONE:SW_CLIP);
        scanLayout(w);return;
    }
    if(status==SCAN_DONE&&kind==SCAN_REDACT){
        status=scanMasks(w,area,reply);
        if(status==SCAN_DONE){
            StringCchPrintfW(line,ARRAYSIZE(line),L"%s  %u  ·  %s",scanWord(SW_MASK_COUNT),reply->count,scanWord(SW_SAFETY));
            note=line;
        }
    }else if(status==SCAN_DONE&&kind==SCAN_TEXT){
        if(!*reply->text||reply->text[ARRAYSIZE(reply->text)-1])status=SCAN_NONE;
        else if(GetClipboardSequenceNumber()!=scan.sequence)note=scanWord(SW_CHANGED);
        else note=copyNativeTextAt(w,reply->text,TRUE,scan.sequence)?ocrLabel(currentLanguage,OCR_COPIED):scanWord(SW_CLIP);
    }
    if(status!=SCAN_DONE)note=scanFailure(kind,status);
    scanDismiss(w,FALSE);if(note)studioNotice(note);
}

static BOOL scanMessage(HWND w,UINT m,WPARAM key,LPARAM b){
    if(m==WM_TIMER&&key==SCAN_TIMER){scanPoll(w);return TRUE;}
    if(m==WM_CLOSE||m==WM_DISPLAYCHANGE||(m==WM_SYSKEYDOWN&&key==VK_F4)){
        if(scan.modal)return TRUE;
        scanDismiss(w,FALSE);return FALSE;
    }
    if(!scan.modal&&(m==WM_KILLFOCUS||m==WM_CANCELMODE||m==WM_CAPTURECHANGED)&&!ed.modal){
        scanDismiss(w,FALSE);return FALSE;
    }
    if(m==WM_SETCURSOR){SetCursor(LoadCursorW(NULL,scan.hot?IDC_HAND:IDC_ARROW));return TRUE;}
    if(m>=WM_KEYFIRST&&m<=WM_KEYLAST){
        if(m!=WM_KEYDOWN||scan.modal||b&(1L<<30))return TRUE;
        if(key==VK_ESCAPE)scanAction(w,SCN_CLOSE);
        else if(scan.ready){
            if(key==VK_LEFT||key==VK_RIGHT)scanAction(w,key==VK_LEFT?SCN_PREV:SCN_NEXT);
            if(key==VK_TAB){
                int d=GetKeyState(VK_SHIFT)<0?-1:1;
                for(int i=0;i<SCN_BUTTONS;i++){
                    scan.focus=(scan.focus+d+SCN_BUTTONS)%SCN_BUTTONS;
                    if(!IsRectEmpty(&scan.button[scan.focus]))break;
                }
                barRedraw(w,scan.box);
            }
            if(key=='C'&&GetKeyState(VK_CONTROL)<0)scanAction(w,SCN_COPY);
            if(key==VK_RETURN||key==VK_SPACE)
                scanAction(w,scan.focus?scan.focus:scan.count?SCN_COPY:SCN_CLOSE);
        }
        return TRUE;
    }
    if(m<WM_MOUSEFIRST||m>WM_MOUSELAST)return FALSE;
    if(scan.modal)return TRUE;
    int hit=scanHit((POINT){GET_X_LPARAM(b),GET_Y_LPARAM(b)});
    if(m==WM_RBUTTONDOWN){scanAction(w,SCN_CLOSE);return TRUE;}
    if(scan.hot!=hit){scan.hot=hit;barRedraw(w,scan.box);}
    if(m==WM_LBUTTONDOWN){scan.down=hit;scan.focus=0;barRedraw(w,scan.box);}
    if(m==WM_LBUTTONUP){
        int prior=scan.down;scan.down=0;barRedraw(w,scan.box);
        if(prior&&prior==hit)scanAction(w,hit);
    }
    return TRUE;
}
