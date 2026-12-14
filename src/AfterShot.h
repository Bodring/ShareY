#pragma once
#include "ShotDrag.h"

enum { SHOT_CLEAR_TIMER=4810, CARD_DISMISS=1 };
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

enum { CARD_IMAGE=1,CARD_MOVE,CARD_COPY,CARD_SAVE,CARD_PIN,CARD_CLOSE };
typedef struct {
    HWND w,tips;
    ShotData *data;
    BOOL pinned,over,busy;
    int hot,down,dpi;
    POINT start;
    RECT box[CARD_CLOSE+1];
    ULONGLONG deadline;
} ShotCard;
static ShotCard cards[6];
static int cardPx(const ShotCard *c,int v){return MulDiv(v,c->dpi,96);}
static void cardSchedule(ShotCard *c){
    KillTimer(c->w,CARD_DISMISS);c->deadline=0;
    if(c->pinned||c->over||c->busy||c->down)return;
    c->deadline=GetTickCount64()+cfg.after.seconds*1000;
    if(!SetTimer(c->w,CARD_DISMISS,cfg.after.seconds*1000,NULL))PostMessageW(c->w,WM_CLOSE,0,0);
}
static LPCWSTR cardLabel(ShotCard *c,int i){
    const int names[]={0,AW_DRAG,AW_MOVE,AW_COPY,AW_SAVE,c->pinned?AW_UNPIN:AW_PIN,AW_CLOSE};
    return afterWord(names[i]);
}
static void cardLayout(ShotCard *c,BOOL create){
    RECT bounds;GetClientRect(c->w,&bounds);
    int pad=cardPx(c,8),step=cardPx(c,36),bottom=bounds.bottom-pad,top=bottom-step;
    c->box[CARD_IMAGE]=(RECT){pad,pad,bounds.right-pad,top-pad};
    int x=bounds.right-pad;
    for(int i=CARD_CLOSE;i>=CARD_SAVE;i--){c->box[i]=(RECT){x-step,top,x,bottom};x-=step;}
    c->box[CARD_COPY]=(RECT){pad+step,top,x,bottom};
    c->box[CARD_MOVE]=(RECT){pad,top,pad+step,bottom};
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
    COLORREF bg=tone(0),ink=tone(1),accent=tone(2);
    cardFill(dc,r,c->pinned?accent:mix(bg,ink,24));InflateRect(&r,-1,-1);cardFill(dc,r,bg);
    RECT area=c->box[CARD_IMAGE];
    cardFill(dc,area,mix(bg,ink,8));
    int w=area.right-area.left,h=area.bottom-area.top;
    ShotData *p=c->data;
    int dw=min(w,MulDiv(h,p->width,p->height)),dh=min(h,MulDiv(w,p->height,p->width));
    BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=p->width,.biHeight=-p->height,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,NULL);
    StretchDIBits(dc,area.left+(w-dw)/2,area.top+(h-dh)/2,max(1,dw),max(1,dh),0,0,p->width,p->height,p->view,&bi,DIB_RGB_COLORS,SRCCOPY);
    SetBkMode(dc,TRANSPARENT);
    HFONT symbols=appFontPx(cardPx(c,15),FW_NORMAL,L"Segoe MDL2 Assets");
    HFONT body=settingFontPx(cardPx(c,13),cfg.v[FACE_OPT]);
    HGDIOBJ old=SelectObject(dc,symbols);
    LPCWSTR glyphs[]={NULL,NULL,L"\xE7C2",L"\xE8C8",L"\xE74E",c->pinned?L"\xE77A":L"\xE718",L"\xE711"};
    for(int i=CARD_MOVE;i<=CARD_CLOSE;i++){
        RECT b=c->box[i];
        BOOL active=(i==CARD_PIN&&c->pinned),hot=i==c->hot;
        if(active||hot)cardFill(dc,b,mix(bg,accent,i==c->down?36:22));
        SetTextColor(dc,active?accent:ink);
        SelectObject(dc,symbols);
        if(i==CARD_COPY){
            RECT icon=b;icon.right=b.left+cardPx(c,28);
            DrawTextW(dc,glyphs[i],-1,&icon,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            SelectObject(dc,body);b.left=icon.right;
            DrawTextW(dc,cardLabel(c,i),-1,&b,DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
        }else DrawTextW(dc,glyphs[i],-1,&b,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    }
    SelectObject(dc,old);DeleteObject(body);DeleteObject(symbols);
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
    if(!ok)report(owner,afterWord(AW_SAVE_FAILED));else playActionSound();
}
static void cardAction(ShotCard *c,int action){
    HWND w=c->w;
    if(action==CARD_CLOSE){DestroyWindow(w);return;}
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
        UINT64 copied=putShot(trayWnd,p->png,p->size,decodeShotDib(p));
        if(!copied)report(w,afterWord(AW_BUSY));
        else if(!armShotClear((DWORD)copied))report(w,afterWord(AW_TIMER_FAILED));
        else playActionSound();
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
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);cardPaint(c,dc);EndPaint(w,&ps);return 0;
    }
    case WM_TIMER:
        if(a==CARD_DISMISS&&c->deadline&&GetTickCount64()>=c->deadline)DestroyWindow(w);
        return 0;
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
            c->over=TrackMouseEvent(&track);cardSchedule(c);
        }
        int id=cardHit(c,pt);
        if(c->hot!=id){c->hot=id;InvalidateRect(w,NULL,FALSE);}
        SetCursor(LoadCursorW(NULL,id<=0||id==CARD_MOVE?IDC_SIZEALL:IDC_HAND));
        if(c->down==CARD_IMAGE&&(a&MK_LBUTTON)&&
           (abs(pt.x-c->start.x)>=GetSystemMetrics(SM_CXDRAG)||abs(pt.y-c->start.y)>=GetSystemMetrics(SM_CYDRAG))){
            c->down=0;ReleaseCapture();cardAction(c,CARD_IMAGE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:c->over=FALSE;c->hot=0;cardSchedule(c);InvalidateRect(w,NULL,FALSE);return 0;
    case WM_CAPTURECHANGED:c->down=0;cardSchedule(c);InvalidateRect(w,NULL,FALSE);return 0;
    case WM_LBUTTONUP:{
        int id=c->down;c->down=0;
        if(GetCapture()==w)ReleaseCapture();
        if(id>=CARD_COPY&&id==cardHit(c,pt)&&!c->busy)cardAction(c,id);
        return 0;
    }
    case WM_DPICHANGED:{
        RECT r=*(RECT*)b;c->dpi=LOWORD(a);
        SetWindowPos(w,NULL,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
        cardLayout(c,FALSE);InvalidateRect(w,NULL,FALSE);return 0;
    }
    case WM_NCDESTROY:
        SetWindowLongPtrW(w,GWLP_USERDATA,0);
        shotRelease(&c->data->object);ZeroMemory(c,sizeof(*c));break;
    }
    return DefWindowProcW(w,msg,a,b);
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
static BOOL receivePreview(Session *s){
    if(!cfg.after.show)return TRUE;
    static const WCHAR name[]=L"ShareY_ShotCard";
    WNDCLASSW wc={.hInstance=inst,.lpszClassName=name,.lpfnWndProc=cardProc,.hCursor=LoadCursorW(NULL,IDC_ARROW)};
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return FALSE;
    ShotData *p=openShotData(s);
    if(!p)return FALSE;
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
    HWND w=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,name,afterWord(AW_PREVIEW),
        WS_POPUP,x,y,width,height,NULL,NULL,inst,NULL);
    if(!w){shotRelease(&p->object);return FALSE;}
    c->data=p;c->w=w;SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)c);
    cardLayout(c,TRUE);cardSchedule(c);
    if(!testing){
        DWORD rounded=2;DwmSetWindowAttribute(w,33,&rounded,sizeof(rounded));
        ShowWindow(w,SW_SHOWNOACTIVATE);
    }
    return TRUE;
}
