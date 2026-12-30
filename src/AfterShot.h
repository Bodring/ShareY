#pragma once
#include "ShotDrag.h"
static BOOL editShot(ShotData *p);
static BOOL recognizeShot(ShotData *p,DWORD sequence);

enum { SHOT_CLEAR_TIMER=4810, CARD_DISMISS=1,CARD_CLICK=2 };
static struct {DWORD revision; ULONGLONG deadline;} shotClear;
static void cancelShotClear(void){
    if(trayWnd&&shotClear.deadline)KillTimer(trayWnd,SHOT_CLEAR_TIMER);
    shotClear.revision=0;shotClear.deadline=0;
}
static BOOL armShotClear(DWORD revision){
    cancelShotClear();
    if(!cfg.after.clear||!cfg.v[COPY])return TRUE;
    int seconds=afterInterval(cfg.after.interval);
    if(!revision||!seconds)return FALSE;
    if(GetClipboardSequenceNumber()!=revision)return TRUE; // already replaced
    if(!SetTimer(trayWnd,SHOT_CLEAR_TIMER,seconds*1000,NULL))return FALSE;
    shotClear.revision=revision;shotClear.deadline=GetTickCount64()+seconds*1000;
    return TRUE;
}
// Resolving a delayed format is the same copy operation. Preserve the
// original deadline, even if the application requests PNG much later.
static void refreshShotRevision(DWORD before,DWORD after){
    if(after&&shotClear.deadline&&shotClear.revision==before)shotClear.revision=after;
}
static void tickShotClear(ULONGLONG now){
    if(!shotClear.deadline||now<shotClear.deadline)return; // stale queued timer
    if(cfg.after.clear&&cfg.v[COPY]&&GetClipboardSequenceNumber()==shotClear.revision){
        if(!OpenClipboard(trayWnd)){
            if(now-shotClear.deadline<2000&&SetTimer(trayWnd,SHOT_CLEAR_TIMER,100,NULL))return;
        }else{
            // Check again under the clipboard lock. Equal bytes are not equal writes.
            if(GetClipboardSequenceNumber()==shotClear.revision&&GetClipboardOwner()==trayWnd)EmptyClipboard();
            CloseClipboard();
        }
    }
    cancelShotClear();
}

enum { CARD_IMAGE=1,CARD_MOVE,CARD_COPY,CARD_SAVE,CARD_EDIT,CARD_TEXT,CARD_PIN,CARD_TRASH,CARD_CLOSE };
typedef struct {
    HWND w,tips;
    ShotData *data;
    AlRecord file;
    BOOL pinned,over,busy;
    int hot,down,dpi,queued;
    POINT start;
    RECT box[CARD_CLOSE+1];
    ULONGLONG deadline,remaining,duration;
    BOOL moving;
} ShotCard;
static ShotCard cards[6],*preparing,*published;
static int cardPx(const ShotCard *c,int v){return MulDiv(v,c->dpi,96);}
static void cardSchedule(ShotCard *c){
    ULONGLONG now=GetTickCount64();
    if(c->deadline)c->remaining=c->deadline>now?c->deadline-now:1;
    KillTimer(c->w,CARD_DISMISS);c->deadline=0;
    if(c->pinned||c->over||c->busy||c->down||c->moving||!c->data->size)return;
    if(!c->remaining)c->duration=c->remaining=max(2,cfg.after.seconds)*1000;
    c->deadline=now+c->remaining;
    if(!SetTimer(c->w,CARD_DISMISS,min(80,(UINT)c->remaining),NULL))PostMessageW(c->w,WM_CLOSE,0,0);
}
static LPCWSTR cardLabel(ShotCard *c,int i){
    const int names[]={0,AW_DRAG,AW_MOVE,AW_COPY,AW_SAVE,AW_EDIT,AW_TEXT,c->pinned?AW_UNPIN:AW_PIN,AW_TRASH,AW_CLOSE};
    return afterWord(names[i]);
}
static void cardLayout(ShotCard *c,BOOL create){
    RECT bounds;GetClientRect(c->w,&bounds);
    int pad=cardPx(c,8),step=cardPx(c,36),bottom=bounds.bottom-pad,top=bottom-step;
    c->box[CARD_IMAGE]=(RECT){pad,pad,bounds.right-pad,top-pad};
    int a=0,n=CARD_CLOSE-CARD_MOVE+!!c->file.path[0],span=bounds.right-2*pad;
    for(int i=CARD_MOVE;i<=CARD_CLOSE;i++){
        if(i==CARD_TRASH&&!c->file.path[0]){SetRectEmpty(&c->box[i]);continue;}
        c->box[i]=(RECT){pad+MulDiv(a,span,n),top,pad+MulDiv(a+1,span,n),bottom};a++;
    }
    if(create&&!testing)c->tips=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,NULL,
        WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,c->w,NULL,inst,NULL);
    if(c->tips)for(int i=1;i<=CARD_CLOSE;i++){
        TOOLINFOW tool={.cbSize=sizeof(tool),.uFlags=TTF_SUBCLASS,.hwnd=c->w,.uId=(UINT_PTR)i,
            .rect=c->box[i],.lpszText=(LPWSTR)cardLabel(c,i)};
        SendMessageW(c->tips,create?TTM_ADDTOOLW:TTM_SETTOOLINFOW,0,(LPARAM)&tool);
    }
}
static int cardHit(ShotCard *c,POINT p){
    for(int i=1;i<=CARD_CLOSE;i++)if(PtInRect(&c->box[i],p))return i;
    return 0;
}
static void cardFill(HDC dc,RECT r,COLORREF color){
    SetDCBrushColor(dc,color);FillRect(dc,&r,GetStockObject(DC_BRUSH));
}
static void cardPaint(ShotCard *c,HDC dc){
    RECT r;GetClientRect(c->w,&r);
    SurfaceStyle style=surfaceStyle(&cfg);
    COLORREF bg=style.fill,ink=style.ink,accent=style.accent;
    cardFill(dc,r,c->pinned?accent:mix(bg,ink,24));InflateRect(&r,-1,-1);cardFill(dc,r,bg);
    // Timer invalidations cover only the progress strip. Paint the strip
    // first so a tick never resamples a high-resolution screenshot.
    RECT track={r.left,r.bottom-max(2,cardPx(c,3)),r.right,r.bottom};
    if(c->duration&&!c->pinned){
        ULONGLONG now=GetTickCount64(),left=c->deadline?(c->deadline>now?c->deadline-now:0):c->remaining;
        RECT fill=track;cardFill(dc,track,mix(bg,accent,15));
        fill.right=fill.left+MulDiv(fill.right-fill.left,(int)min(left,c->duration),(int)c->duration);
        if(fill.right>fill.left)cardFill(dc,fill,accent);
        RECT content=r;content.bottom=track.top;
        if(!RectVisible(dc,&content))return;
    }
    RECT area=c->box[CARD_IMAGE];
    cardFill(dc,area,mix(bg,ink,8));
    BOOL compact=cfg.after.compact&&!c->over&&!c->pinned&&!c->down&&!c->busy;
    if(compact)area.bottom=r.bottom-cardPx(c,8);
    int w=area.right-area.left,h=area.bottom-area.top;
    ShotData *p=c->data;
    int dw=min(w,MulDiv(h,p->width,p->height)),dh=min(h,MulDiv(w,p->height,p->width));
    BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=p->width,.biHeight=-p->height,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,NULL);
    StretchDIBits(dc,area.left+(w-dw)/2,area.top+(h-dh)/2,max(1,dw),max(1,dh),0,0,p->width,p->height,p->view,&bi,DIB_RGB_COLORS,SRCCOPY);
    if(compact)return;
    SetBkMode(dc,TRANSPARENT);
    HFONT symbols=appFontPx(cardPx(c,15),FW_NORMAL,L"Segoe MDL2 Assets");
    int side=min(128,cardPx(c,18));
    HGDIOBJ old=SelectObject(dc,symbols);
    LPCWSTR glyphs[]={NULL,NULL,L"\xE7C2",L"\xE8C8",L"\xE74E",L"\xE70F",L"\xE8C1",c->pinned?L"\xE77A":L"\xE718",L"\xE74D",L"\xE711"};
    LPCWSTR keys[]={NULL,NULL,NULL,L"common/copy",L"common/save",L"sharey/tool-freehand",L"sharey/copy-text",
        c->pinned?L"sharey/pin-filled":L"sharey/pin",L"common/delete",L"common/close"};
    for(int i=CARD_MOVE;i<=CARD_CLOSE;i++){
        RECT b=c->box[i];if(IsRectEmpty(&b))continue;
        BOOL active=(i==CARD_PIN&&c->pinned),hot=i==c->hot;
        if(active||hot)cardFill(dc,b,mix(bg,accent,i==c->down?36:22));
        SetTextColor(dc,active?accent:ink);
        if(!keys[i]||!utilityIcon(dc,keys[i],(b.left+b.right-side)/2,(b.top+b.bottom-side)/2,side,active?accent:ink))
            DrawTextW(dc,glyphs[i],-1,&b,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    }
    SelectObject(dc,old);DeleteObject(symbols);
}
static void saveCard(HWND owner,ShotData *p){
    WCHAR name[MAX_PATH]=L"ShareY.png";
    OPENFILENAMEW save={.lStructSize=sizeof(save),.hwndOwner=owner,.lpstrFile=name,.nMaxFile=MAX_PATH,
        .lpstrFilter=L"PNG (*.png)\0*.png\0\0",.lpstrDefExt=L"png",.lpstrTitle=afterWord(AW_SAVE),
        .Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT};
    if(!GetSaveFileNameW(&save))return;
    WCHAR folder[MAX_PATH],temp[MAX_PATH];
    StringCchCopyW(folder,MAX_PATH,name);
    BOOL ok=FALSE;
    if(PathRemoveFileSpecW(folder)&&GetTempFileNameW(folder,L"sy",0,temp)){
        HANDLE f=CreateFileW(temp,GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
        if(f!=INVALID_HANDLE_VALUE){
            DWORD n=0;BOOL written=WriteFile(f,p->png,p->size,&n,NULL)&&n==p->size;
            CloseHandle(f);
            if(written)ok=MoveFileExW(temp,name,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
        }
        if(!ok)DeleteFileW(temp);
    }
    if(!ok)report(owner,afterWord(AW_SAVE_FAILED));else{playActionSound();feedback(noticeWord(NT_SAVE),NULL,0,FALSE);}
}
static void cardAction(ShotCard *c,int action){
    HWND w=c->w;
    if(action==CARD_CLOSE){DestroyWindow(w);return;}
    if(!c->data->size&&action!=CARD_PIN){if(action!=CARD_IMAGE)c->queued=action;return;}
    if(action==CARD_PIN){
        c->pinned=!c->pinned;cardSchedule(c);cardLayout(c,FALSE);InvalidateRect(w,NULL,FALSE);return;
    }
    ShotData *p=c->data;
    shotAddRef(&p->object);c->busy=TRUE;cardSchedule(c);
    // Both the Save dialog and OLE can run a nested message loop.
    if(action==CARD_IMAGE){
        if(SUCCEEDED(OleInitialize(NULL))){
            DWORD effect=0;
            SHDoDragDrop(w,&p->object,NULL,DROPEFFECT_COPY,&effect);
            OleUninitialize();
        }
    }else if(action==CARD_COPY){
        UINT64 copied=putShot(trayWnd,p->png,p->size,decodeShot(p,TRUE));
        if(!copied)report(w,afterWord(AW_BUSY));
        else if(!armShotClear((DWORD)copied))report(w,afterWord(AW_TIMER_FAILED));
        else{playActionSound();feedback(noticeWord(NT_COPY),NULL,-1,FALSE);}
    }else if(action==CARD_TRASH&&c->file.path[0]&&!testing){
        AlRecord original=c->file;
        WCHAR question[MAX_PATH+120];
        StringCchPrintfW(question,ARRAYSIZE(question),L"%s\n\n%s",afterWord(AW_TRASH_CONFIRM),original.path);
        if(MessageBoxW(w,question,NAME,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES&&c->w==w&&c->data==p){
            if(!alTrashChecked(&original,0,TRUE))report(w,afterWord(AW_CHANGED));
            else{
                if(mainWnd)PostMessageW(mainWnd,REFRESH_HISTORY,0,0);
                if(c->w==w&&c->data==p)DestroyWindow(w);
            }
        }
    }else if(action==CARD_EDIT){
        if(!editShot(p))report(w,T(68));
        else if(!c->pinned)DestroyWindow(w);
    }else if(action==CARD_TEXT){
        if(!recognizeShot(p,GetClipboardSequenceNumber()))report(w,afterWord(AW_BUSY));
    }else if(action==CARD_SAVE)saveCard(w,p);
    if(c->w==w&&c->data==p){
        c->busy=FALSE;
        POINT cursor;RECT r;GetWindowRect(w,&r);
        TRACKMOUSEEVENT track={sizeof(track),TME_LEAVE,w,0};
        c->over=GetCursorPos(&cursor)&&PtInRect(&r,cursor)&&TrackMouseEvent(&track);
        c->hot=c->over?c->hot:0;InvalidateRect(w,NULL,FALSE);cardSchedule(c);
    }
    shotRelease(&p->object);
}
static LRESULT CALLBACK cardProc(HWND w,UINT msg,WPARAM a,LPARAM b){
    ShotCard *c=(ShotCard*)GetWindowLongPtrW(w,GWLP_USERDATA);
    if(!c)return DefWindowProcW(w,msg,a,b);
    POINT pt={(short)LOWORD(b),(short)HIWORD(b)};
    switch(msg){
    case WM_APP+1:if(!c->busy&&c->queued){int id=c->queued;c->queued=0;cardAction(c,id);}return 0;
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);cardPaint(c,dc);EndPaint(w,&ps);return 0;
    }
    case WM_TIMER:
        if(a==CARD_CLICK){KillTimer(w,CARD_CLICK);if(!c->busy)cardAction(c,CARD_EDIT);return 0;}
        if(a==CARD_DISMISS&&c->deadline){
            if(GetTickCount64()>=c->deadline)DestroyWindow(w);
            else{
                RECT r;GetClientRect(w,&r);r.top=r.bottom-1-max(2,cardPx(c,3));
                InvalidateRect(w,&r,FALSE);
            }
        }
        return 0;
    case WM_ENTERSIZEMOVE:case WM_EXITSIZEMOVE:
        c->moving=msg==WM_ENTERSIZEMOVE;cardSchedule(c);return 0;
    case WM_LBUTTONDBLCLK:
        if(!c->busy&&cardHit(c,pt)==CARD_IMAGE){
            static const int commands[]={CARD_EDIT,CARD_COPY,CARD_SAVE,CARD_TEXT,CARD_PIN};
            KillTimer(w,CARD_CLICK);cardAction(c,commands[cfg.after.doubleClick]);return 0;
        }
        // Treat a rapid second button press like any other click.
        // fall through
    case WM_LBUTTONDOWN:
        if(c->busy)return 0;
        c->down=cardHit(c,pt);
        if(!c->down||c->down==CARD_MOVE){
            c->down=0;return DefWindowProcW(w,WM_NCLBUTTONDOWN,HTCAPTION,GetMessagePos());
        }
        c->start=pt;SetCapture(w);cardSchedule(c);InvalidateRect(w,NULL,FALSE);return 0;
    case WM_MOUSEMOVE:{
        if(c->busy)return 0;
        if(!c->over){
            TRACKMOUSEEVENT track={sizeof(track),TME_LEAVE,w,0};
            c->over=TrackMouseEvent(&track);cardSchedule(c);InvalidateRect(w,NULL,FALSE);
        }
        int id=cardHit(c,pt);
        if(c->hot!=id){c->hot=id;InvalidateRect(w,NULL,FALSE);}
        SetCursor(LoadCursorW(NULL,id<=0||id==CARD_MOVE?IDC_SIZEALL:IDC_HAND));
        if(c->down==CARD_IMAGE&&(a&MK_LBUTTON)&&
           (abs(pt.x-c->start.x)>=GetSystemMetrics(SM_CXDRAG)||abs(pt.y-c->start.y)>=GetSystemMetrics(SM_CYDRAG))){
            KillTimer(w,CARD_CLICK);c->down=0;ReleaseCapture();cardAction(c,CARD_IMAGE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:c->over=FALSE;c->hot=0;cardSchedule(c);InvalidateRect(w,NULL,FALSE);return 0;
    case WM_CAPTURECHANGED:c->down=0;cardSchedule(c);InvalidateRect(w,NULL,FALSE);return 0;
    case WM_LBUTTONUP:{
        int id=c->down;c->down=0;
        if(GetCapture()==w)ReleaseCapture();
        if(id==CARD_IMAGE&&cardHit(c,pt)==CARD_IMAGE&&!c->busy){
            if(!cfg.after.doubleClick||!SetTimer(w,CARD_CLICK,GetDoubleClickTime(),NULL))cardAction(c,CARD_EDIT);
            return 0;
        }
        if(id>=CARD_COPY&&id==cardHit(c,pt)&&!c->busy)cardAction(c,id);
        return 0;
    }
    case WM_DPICHANGED:{
        RECT r=*(RECT*)b;c->dpi=LOWORD(a);
        SetWindowPos(w,NULL,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
        cardLayout(c,FALSE);InvalidateRect(w,NULL,FALSE);return 0;
    }
    case WM_NCDESTROY:
        if(c==preparing)preparing=NULL;
        if(c==published)published=NULL;
        SetWindowLongPtrW(w,GWLP_USERDATA,0);
        shotRelease(&c->data->object);ZeroMemory(c,sizeof(*c));break;
    }
    return DefWindowProcW(w,msg,a,b);
}
static void refreshCards(void){
    for(unsigned i=0;i<ARRAYSIZE(cards);i++)if(cards[i].w)InvalidateRect(cards[i].w,NULL,FALSE);
}
static void dismissCards(BOOL all){
    for(int i=0;i<(int)ARRAYSIZE(cards);i++){
        ShotCard *c=cards+i;
        if(c->w&&(all||(!c->pinned&&!c->busy)))DestroyWindow(c->w);
    }
}
static void syncAfterActions(void){
    if(!cfg.after.clear||!cfg.v[COPY])cancelShotClear();
    if(!cfg.after.show)dismissCards(TRUE);
}
static void stopAfterActions(void){cancelShotClear();dismissCards(TRUE);}
static BOOL showCard(Session *s,HANDLE source,ShotData *draft){
    static const WCHAR name[]=L"ShareY_ShotCard";
    WNDCLASSW wc={.style=CS_DBLCLKS,.hInstance=inst,.lpszClassName=name,.lpfnWndProc=cardProc,.hCursor=LoadCursorW(NULL,IDC_ARROW)};
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){if(draft)free(draft);return FALSE;}
    ShotData *p=draft?draft:mapShotData(s,source);
    if(!p)return FALSE;
    if(!draft&&source==worker&&preparing){
        ShotCard *c=preparing;preparing=NULL;
        shotRelease(&c->data->object);
        c->data=p;published=c;
        if(s->file[0]&&!s->file[MAX_PATH-1]&&!testing)alIdentify(s->file,&c->file);
        cardLayout(c,FALSE);InvalidateRect(c->w,NULL,FALSE);cardSchedule(c);
        if(c->queued)PostMessageW(c->w,WM_APP+1,0,0);
        return TRUE;
    }
    dismissCards(FALSE);
    ShotCard *c=NULL;int pinned=0;
    for(int i=0;i<(int)ARRAYSIZE(cards);i++){
        if(!cards[i].w&&!c)c=&cards[i];
        if(cards[i].w)pinned++;
    }
    if(!c){shotRelease(&p->object);return TRUE;}
    POINT pt={0};if(!testing)GetCursorPos(&pt);
    HMONITOR mon=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
    MONITORINFO info={.cbSize=sizeof(info)};
    if(!GetMonitorInfoW(mon,&info)){shotRelease(&p->object);return FALSE;}
    UINT dx=96,dy=96;if(FAILED(GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&dx,&dy)))dx=96;
    c->dpi=dx;RECT r=info.rcWork;
    int pad=cardPx(c,16),width=min(cardPx(c,cfg.after.width),r.right-r.left-2*pad);
    int height=cardPx(c,60)+min(cardPx(c,280),max(cardPx(c,90),MulDiv(width-pad,p->height,p->width)));
    height=min(height,r.bottom-r.top-2*pad);
    int offset=cardPx(c,pinned*26);
    int x=(cfg.after.corner&1)?r.left+pad+offset:r.right-pad-width-offset;
    int y=(cfg.after.corner&2)?r.top+pad+offset:r.bottom-pad-height-offset;
    x=max(r.left,min(x,r.right-width));y=max(r.top,min(y,r.bottom-height));
    // Prefer a free spot along the chosen edge, then try the next column.
    BOOL found=FALSE;
    for(int col=0;col<=pinned&&!found;col++)for(int row=0;row<=pinned;row++){
        int dx=pad+col*(width+pad),dy=pad+row*(height+pad);
        int left=(cfg.after.corner&1)?r.left+dx:r.right-width-dx;
        int top=(cfg.after.corner&2)?r.top+dy:r.bottom-height-dy;
        RECT test={left,top,left+width,top+height},other,overlap;
        if(left<r.left||top<r.top||test.right>r.right||test.bottom>r.bottom)continue;
        BOOL freeSlot=TRUE;
        for(unsigned i=0;i<ARRAYSIZE(cards);i++)
            if(cards[i].w&&GetWindowRect(cards[i].w,&other)&&IntersectRect(&overlap,&test,&other)){freeSlot=FALSE;break;}
        if(freeSlot){x=left;y=top;found=TRUE;break;}
    }
    HWND w=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,name,afterWord(AW_PREVIEW),
        WS_POPUP,x,y,width,height,NULL,NULL,inst,NULL);
    if(!w){shotRelease(&p->object);return FALSE;}
    if(s->file[0]&&!s->file[MAX_PATH-1]&&!testing)alIdentify(s->file,&c->file);
    if(draft)preparing=c;
    else if(source==worker)published=c;
    c->data=p;c->w=w;SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)c);
    cardLayout(c,TRUE);cardSchedule(c);
    if(!testing){
        DWORD rounded=2;DwmSetWindowAttribute(w,33,&rounded,sizeof(rounded));
        ShowWindow(w,SW_SHOWNOACTIVATE);
    }
    return TRUE;
}
static BOOL receivePreview(Session *s){
    if(!cfg.after.show||((s->afterOptions&AF_DRAFT)&&!preparing))return TRUE;
    return showCard(s,worker,NULL);
}
static void prepareCard(Session *s){
    FinalPixels image;
    if(testing||renderSource||inProject()||s->cmd!=SY_REGION||
       !(s->afterOptions&AF_PREVIEW)||(s->afterOptions&AF_TEXT_ONLY)||!finalPixels(s,&image))return;
    int w=min(640,image.width),h=max(1,MulDiv(w,image.height,image.width));
    if(h>420){h=420;w=max(1,MulDiv(h,image.width,image.height));}
    ShotData *p=calloc(1,sizeof(*p)+w*h*4);if(!p){releaseFinal(&image);return;}
    p->refs=1;p->width=w;p->height=h;p->view=(BYTE*)(p+1);
    for(int y=0;y<h;y++){
        const DWORD *row=image.pixels+((size_t)y*image.height/h)*image.stride;
        for(int x=0;x<w;x++)((DWORD*)(p+1))[y*w+x]=row[(size_t)x*image.width/w];
    }
    releaseFinal(&image);
    if(showCard(s,NULL,p)&&preparing)s->afterOptions|=AF_DRAFT;
}
static void previewComplete(void){
    if(preparing)DestroyWindow(preparing->w);
    published=NULL;
}
static BOOL sampleCard(void){
    // The shipped theme specimen contains no user data. Never read the desktop.
    HRSRC res=FindResourceW(inst,MAKEINTRESOURCEW(104),RT_RCDATA);
    if(!res)return FALSE;
    ShotData p={.png=LockResource(LoadResource(inst,res)),.size=SizeofResource(inst,res)};
    if(!p.png)return FALSE;
    HGLOBAL dib=decodeShotDib(&p);
    BITMAPINFOHEADER *h=dib?GlobalLock(dib):NULL;
    if(!h){if(dib)GlobalFree(dib);return FALSE;}
    int width=h->biWidth,height=-h->biHeight;
    int w=min(640,width),rows=min(560,max(1,MulDiv(w,height,width)));
    DWORD bytes=w*rows*4;
    HANDLE section=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,bytes+p.size,NULL);
    DWORD *view=section?MapViewOfFile(section,FILE_MAP_WRITE,0,0,0):NULL;
    BOOL ok=FALSE;
    if(view){
        for(int y=0;y<rows;y++)for(int x=0;x<w;x++)
            view[y*w+x]=((DWORD*)(h+1))[(y*height/rows)*width+x*width/w];
        CopyMemory((BYTE*)view+bytes,p.png,p.size);
        UnmapViewOfFile(view);
        Session s={.previewSection=(INT64)(INT_PTR)section,.thumbWidth=w,.thumbHeight=rows,.pngBytes=p.size};
        ok=showCard(&s,GetCurrentProcess(),NULL);
    }
    if(section)CloseHandle(section);
    GlobalUnlock(dib);GlobalFree(dib);return ok;
}
