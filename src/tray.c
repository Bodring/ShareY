// ShareY. The resident program is a native Win32 event loop.
#define COBJMACROS
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shellscalingapi.h>
#include <strsafe.h>
#include <wchar.h>

#define EVENT (WM_APP+22)
#define WINCLASS L"SXL_Tray_7_Native"
#define NAME L"ShareY"
#include "../shared/Commands.h"
#include "language.h"
#include "WorkspaceWords.h"
#include "CaptureLabels.h"
#include "StudioWords.h"
typedef struct Entry {
    UINT id; int image; int msg;LPCWSTR command;
} Entry;
enum { OPEN_PROJECT=1002, OCR_REGION, WINDOW_REGION, WINDOW_DENSE, ANNOTATE_REGION, QR_REGION };
static Entry entries[]={
    {101,0,58,NULL}, {102,4,59,NULL},
    {SY_PICKER,6,18,NULL}, {104,7,60,NULL},
    {105,8,61,NULL},
    {106,9,62,NULL}, {107,3,63,NULL},
    {108,10,64,NULL},
    {SY_REGION,1,65,L"region"}, {SY_MONITOR,2,14,L"monitor"},
    {SY_WINDOW,3,15,L"window"}, {SY_VIDEO,4,66,NULL},
    {SY_GIF,5,0,NULL}, {114,4,67,NULL},
    {OPEN_PROJECT,7,0,NULL}, {115,15,0,NULL}, {116,2,0,NULL}, {117,9,0,NULL},
    {ANNOTATE_REGION,1,0,NULL},{SY_REPEAT,1,0,NULL},{SY_OCR,2,0,NULL},{OCR_REGION,2,0,NULL},{QR_REGION,2,0,NULL},{WINDOW_REGION,3,0,NULL},{WINDOW_DENSE,3,0,NULL},{CHOOSE_MONITOR,3,0,NULL},
    {MULTI_REGION,1,0,NULL},{SCROLL_REGION,1,0,NULL},{SHOT_DELAY,4,0,NULL},{CANCEL_SHOT,5,0,NULL}
};
static LPCWSTR galleryLabel(int code);
static LPCWSTR menuTitle(const Entry *e){
    static const LPCWSTR sources[2][LANG_COUNT]={
      {L"Рендеринг PDF…",L"Render PDF…",L"PDF rendern…",L"Renderizar PDF…",L"Rendu PDF…",L"渲染 PDF…"},
      {L"Рендеринг в браузере…",L"Browser rendering…",L"Im Browser rendern…",L"Renderizar en el navegador…",L"Rendu dans le navigateur…",L"浏览器渲染…"}
    };
    if(e->id>=OCR_REGION&&e->id<=WINDOW_DENSE){
        static const LPCWSTR extra[][LANG_COUNT]={
            {L"Скопировать текст области",L"Copy text from region",L"Bereichstext kopieren",L"Copiar texto de región",L"Copier le texte d’une zone",L"复制区域文字"},
            {L"Область окна 1:1…",L"Window region 1:1…",L"Fensterbereich 1:1…",L"Región de ventana 1:1…",L"Zone de fenêtre 1:1…",L"窗口区域 1:1…"},
            {L"Область окна HiDPI · эксперимент",L"Window HiDPI · experimental",L"Fenster HiDPI · experimentell",L"Ventana HiDPI · experimental",L"Fenêtre HiDPI · expérimental",L"窗口 HiDPI · 实验性"}
        };
        return extra[e->id-OCR_REGION][currentLanguage];
    }
    if(e->id==SY_OCR||e->id==SY_REPEAT||(e->id>=CHOOSE_MONITOR&&e->id<=CANCEL_SHOT))return captureLabel(e->id);
    if(e->id>=4000||((e->id==112||e->id==301||e->id==302)&&e->msg==0&&e->command))return e->command;
    if(e->id==ANNOTATE_REGION)return workspaceWord(WS_ANNOTATE);
    if(e->id==QR_REGION)return workspaceWord(WS_QR);
    if(e->id==OPEN_PROJECT){
        static LPCWSTR const title[]={L"Открыть проект…",L"Open project…",L"Projekt öffnen…",L"Abrir proyecto…",L"Ouvrir un projet…",L"打开项目…"};
        return title[currentLanguage];
    }
    if(e->id==117)return ST(2);
    if(e->id==115||e->id==116)return sources[e->id-115][currentLanguage];
    if(e->msg>=300&&e->msg<=302)return galleryLabel(e->msg);return e->msg?T(e->msg):L"GIF";}
static NOTIFYICONDATAW tray;
static UINT restarted;
static HINSTANCE inst;
static HBITMAP icons[16];
static HBRUSH back,hover;
static COLORREF fg,sel;
static HFONT font;
static int dpi=96;
static BOOL registered;
static int px(int n){return MulDiv(n,dpi,96);}
static BOOL fileExists(LPCWSTR path){DWORD a=GetFileAttributesW(path);return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_DIRECTORY);}
static Entry* getItem(UINT cmd){
    for(UINT k=0;k<ARRAYSIZE(entries);k++)if(entries[k].id==cmd)return entries+k;
    return NULL;
}
static void report(HWND w,LPCWSTR msg);
static void runItem(HWND w,UINT cmd);
static void rememberActive(HWND candidate);
static BOOL recordActive(void);
static BOOL recKeyEvent(const MSG *msg);
#include "keydefs.h"
#include "settings.h"
#include "Feedback.h"
#include "action.h"
#include "keys.h"
static HFONT appFontPx(int,int,LPCWSTR);
#include "picker.h"
#include <math.h>
static void quitIdle(void);
static BOOL nextMessage(MSG *msg);
#include "packs.h"
#include "VersionCheck.h"
#include "ui.h"
#include "Toast.h"
#define CLICK 71
#define CAPTURE 72
#define REOPEN (WM_APP+33)
static BOOL pending,suppress,quitAfterSave;
static UINT delayedAction,queuedShot;
enum { RUN_QUEUED=WM_APP+104 };
static HWND captureTarget,menuTarget;
typedef struct { HWND window;DWORD process,thread; } WindowRef;
static WindowRef priorWindow,captureWindow,queuedWindow;
static int errors;
static void report(HWND w,LPCWSTR msg){
    if(testing){errors++;return;}
    MessageBoxW(mainWnd?mainWnd:w,msg,NAME,MB_ICONWARNING|MB_OK);
}
#include "RecentMenu.h"
#include "quick.h"
#include "LatestOcr.h"
#include "ProjectEditor.h"
#include "record.h"
static void launch(HWND w,Entry* e){
    if(e->id==SY_OCR){startLatestOcr(w);return;}
    if(!fileExists(engine)||!beginSession(w,e,captureTarget)){
        report(w,T(68));
    }
}
static BOOL isTarget(HWND target){
    if(!target||target==trayWnd||target==GetShellWindow()||!IsWindowVisible(target)||IsIconic(target))return FALSE;
    WCHAR name[100]={0};GetClassNameW(target,name,100);
    return lstrcmpW(name,L"Shell_TrayWnd")&&lstrcmpW(name,L"Shell_SecondaryTrayWnd")&&lstrcmpW(name,L"NotifyIconOverflowWindow")&&
        lstrcmpW(name,L"TopLevelWindowForOverflowXamlIsland")&&lstrcmpW(name,L"Progman")&&lstrcmpW(name,L"WorkerW");
}
static BOOL windowCommand(UINT cmd){return cmd==SY_WINDOW||cmd==WINDOW_REGION||cmd==WINDOW_DENSE;}
static WindowRef windowRef(HWND w){
    WindowRef ref={0};
    if(!isTarget(w))return ref;
    ref.thread=GetWindowThreadProcessId(w,&ref.process);
    if(ref.thread&&ref.process)ref.window=w;
    return ref;
}
static HWND resolveWindow(WindowRef ref){
    if(!ref.window)return NULL;
    WindowRef current=windowRef(ref.window);
    return current.process==ref.process&&current.thread==ref.thread?current.window:NULL;
}
static void rememberActive(HWND candidate){
    DWORD pid=0;
    if(!candidate||!GetWindowThreadProcessId(candidate,&pid)||pid==GetCurrentProcessId())return;
    priorWindow=windowRef(candidate);
}
static void runWorkspaceAction(UINT cmd){
    HWND saved=menuTarget;
    if(windowCommand(cmd)){
        menuTarget=resolveWindow(priorWindow);
        if(!menuTarget){
            menuTarget=saved;
            if(!testing)feedback(T(70),NULL,5,TRUE);
            return;
        }
    }
    runItem(trayWnd,cmd);menuTarget=saved;
}
static BOOL openSource(BOOL setup){
    STARTUPINFOW si={.cb=sizeof(si)};PROCESS_INFORMATION pi={0};
    WCHAR line[MAX_PATH+50];
    if(FAILED(StringCchPrintfW(line,ARRAYSIZE(line),L"\"%s\" %s",engine,setup?L"--browser-setup":L"--pdf")))return FALSE;
    if(!CreateProcessW(engine,line,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi))return FALSE;
    AllowSetForegroundWindow(pi.dwProcessId);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    return TRUE;
}
static void setup(POINT pt);
static void releaseStyle(void);
#include "CaptureMenu.h"
static void runItemOnDisplay(HWND w,UINT cmd,const CaptureDisplay *frozen,const RECT *preset){
    CaptureDisplay requested={0};
    if(cmd==SY_MONITOR){
        if(frozen)requested=*frozen;
        else if(!displayAtPointer(&requested)){report(w,captureLabel(DISPLAY_CHANGED));return;}
    }
    if(quitAfterSave||openTrayExtra(w,cmd))return;
    closeFeedback();dismissCommands(TRUE);
    Entry *e=getItem(cmd);if(!e)return;
    if(cmd==CANCEL_SHOT){cancelShot(w);return;}
    if(mainWnd&&!saveChanged())return;
    if(cmd==117){showNative(10);return;}
    if(cmd==108){
        if(shot.busy&&shot.ctl&&shot.ctl->phase==CROPPED){quitAfterSave=TRUE;queuedShot=0;cancelShot(w);return;}
        DestroyWindow(w);return;
    }
    if(cmd==105||cmd==106||cmd==107){showNative(cmd==105?4:cmd==106?7:0);return;}
    if(testing&&(cmd<109||cmd>111)){rawActions++;return;}
    if(cmd==104){
        if(!dirExists(cfg.folder))SHCreateDirectoryExW(w,cfg.folder,NULL);
        if(!dirExists(cfg.folder)||(INT_PTR)ShellExecuteW(w,L"open",cfg.folder,NULL,NULL,SW_SHOWNORMAL)<=32)
            feedback(T(69),cfg.folder,5,TRUE);
        return;
    }
    if(cmd==OPEN_PROJECT){if(!launchProject())report(w,T(68));return;}
    if(cmd==115||cmd==116){if(!openSource(cmd==116))report(w,T(68));return;}
    if(cmd==103){pickColor(w);return;}
    if(cmd>=112&&cmd<=114){
        if(!shot.busy&&!delayedAction){
            quitIdle();
            if(preset)recordCommandAt(cmd,frozen,preset);
            else recordCommand(cmd);
        }
        return;
    }
    if(cmd==SHOT_DELAY){if(!delayedAction)captureChoice(w,FALSE);return;}
    if((cmd>=OCR_REGION&&cmd<=QR_REGION)||(cmd>=109&&cmd<=111)||cmd==SY_REPEAT||cmd==SY_OCR||cmd==CHOOSE_MONITOR||cmd==MULTI_REGION||cmd==SCROLL_REGION){
        if(shot.busy){
            if(!captureOverlay(cmd)&&!testing&&shot.ctl&&shot.ctl->phase==CROPPED&&
               shot.ctl->cmd==SY_REGION&&cmd>=109&&cmd<=111&&!queuedShot){
                queuedShot=cmd;
                if(cmd==SY_MONITOR)queuedDisplay=requested;
                if(cmd==SY_WINDOW)queuedWindow=windowRef(menuTarget?menuTarget:GetForegroundWindow());
            }
            return;
        }
        if(delayedAction||recordActive())return;
        if(cmd==SY_REPEAT&&!canRepeat()){report(w,captureLabel(NO_REGION));return;}
        if(cmd==CHOOSE_MONITOR&&!captureChoice(w,TRUE))return;
        if(cmd==SY_MONITOR){
            if(!displayMatches(&requested)){report(w,captureLabel(DISPLAY_CHANGED));return;}
            selectedDisplay=requested;
        }
        captureWindow=windowRef(menuTarget?menuTarget:GetForegroundWindow());
        captureTarget=resolveWindow(captureWindow);
        if(windowCommand(cmd)&&!captureTarget&&!testing){report(w,T(70));return;}
        // Screenshots must include the app itself, even when it is the active window.
        if(testing){rawActions++;return;}
        if(cmd==111&&captureTarget&&captureTarget!=GetForegroundWindow())SetForegroundWindow(captureTarget);
        if(cmd!=SY_OCR)dismissCards(FALSE);
        scheduleShot(w,cmd);
    }
}
#include "CommandPalette.h"
#include "WorkspacePages.h"
static void runItem(HWND w,UINT cmd){runItemOnDisplay(w,cmd,NULL,NULL);}
static BOOL loadIcons(void){
    HRSRC data=FindResourceW(inst,MAKEINTRESOURCEW(102),RT_RCDATA);
    if(!data||SizeofResource(inst,data)!=65536)return FALSE;
    const BYTE *p=LockResource(LoadResource(inst,data));if(!p)return FALSE;
    BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=32;
    info.bmiHeader.biHeight=-32;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    for(int i=0;i<16;i++){
        BYTE *v=NULL;icons[i]=CreateDIBSection(NULL,&info,DIB_RGB_COLORS,(void**)&v,NULL,0);
        if(!icons[i]||!v)return FALSE;
        for(int j=0;j<1024;j++,p+=4,v+=4){
            for(int k=0;k<3;k++)v[k]=(BYTE)((p[2-k]*p[3]+127)/255);
            v[3]=p[3];
        }
    }
    return TRUE;
}
static void setup(POINT pt){
    UINT dx=96,dy=96;GetDpiForMonitor(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),MDT_EFFECTIVE_DPI,&dx,&dy);
    dpi=MulDiv((int)dx,cfg.v[SCALE],100);
    COLORREF bg=tone(0);fg=tone(1);sel=fg;
    back=CreateSolidBrush(mix(bg,fg,2));hover=CreateSolidBrush(mix(bg,tone(2),18));
    int menuFace=cfg.v[HEAD_FACE]<0?cfg.v[FACE_OPT]:cfg.v[HEAD_FACE];
    font=settingFontPx(px(13),menuFace);
}
static void releaseStyle(void){DeleteObject(font);DeleteObject(back);DeleteObject(hover);}
static int menuGroup(UINT cmd){
    if(cmd<=108)return 0;
    return (cmd>=SY_VIDEO&&cmd<=114)||cmd==117?2:1;
}
static HMENU makeMenu(void){
    HMENU menus[]={CreatePopupMenu(),CreatePopupMenu(),CreatePopupMenu()};
    MENUINFO mi={0};mi.cbSize=sizeof(mi);mi.fMask=MIM_BACKGROUND;mi.hbrBack=back;
    for(int i=0;i<3;i++)SetMenuInfo(menus[i],&mi);
    for(int k=0;k<(int)ARRAYSIZE(entries);k++){
        HMENU m=menus[menuGroup(entries[k].id)];
        if(entries[k].id==CANCEL_SHOT&&!delayedAction)continue;
        if(k==3)trayExtras(m);
        if(k==3||k==6||k==13||k==14||entries[k].id==SY_REPEAT||entries[k].id==SHOT_DELAY)AppendMenuW(m,MF_SEPARATOR,0,NULL);
        MENUITEMINFOW item={0};item.cbSize=sizeof(item);item.fMask=MIIM_ID|MIIM_FTYPE|MIIM_DATA|MIIM_STRING;
        item.fType=MFT_OWNERDRAW;item.wID=entries[k].id;item.dwItemData=(ULONG_PTR)(entries+k);
        item.dwTypeData=(LPWSTR)menuTitle(&entries[k]);
        if(entries[k].id==114&&!recordActive()){item.fMask|=MIIM_STATE;item.fState=MFS_DISABLED;}
        if(k<2){item.fMask|=MIIM_SUBMENU;item.hSubMenu=menus[k+1];}
        InsertMenuItemW(m,(UINT)-1,TRUE,&item);
    }
    return menus[0];
}
static BOOL render(DRAWITEMSTRUCT* d){
    if(d->CtlType!=ODT_MENU||!d->itemData)return FALSE;
    Entry *e=(Entry*)d->itemData;RECT rc=d->rcItem;
    BOOL active=d->itemState&ODS_SELECTED;
    FillRect(d->hDC,&rc,back);
    if(active){
        LOGBRUSH info={0};
        if(!GetObjectW(hover,sizeof(info),&info)||
           !smoothBox(d->hDC,rc.left,rc.top,rc.right-rc.left,rc.bottom-rc.top,px(buttonRadius(&cfg)),info.lbColor,info.lbColor))
            FillRect(d->hDC,&rc,hover);
    }
    if(!packDraw(d->hDC,menuRole(e),rc.left+px(8),(rc.top+rc.bottom-px(16))/2,px(16),fg)){
    HDC src=CreateCompatibleDC(d->hDC);
    HGDIOBJ old=SelectObject(src,icons[e->image]);
    BLENDFUNCTION bl={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    AlphaBlend(d->hDC,rc.left+px(8),(rc.top+rc.bottom-px(16))/2,px(16),px(16),src,0,0,32,32,bl);
    SelectObject(src,old);DeleteDC(src);}
    int saved=SaveDC(d->hDC);SelectObject(d->hDC,font);SetBkMode(d->hDC,TRANSPARENT);
    SetTextColor(d->hDC,(d->itemState&ODS_DISABLED)?mix(tone(0),fg,43):active?sel:fg);
    rc.left+=px(36);rc.right-=px(15);
    DrawTextW(d->hDC,menuTitle(e),-1,&rc,DT_SINGLELINE|DT_VCENTER|DT_LEFT|DT_NOPREFIX);
    for(int i=0;i<KEY_COUNT;i++)if(keyCommand[i]==e->id&&boundKeys[i]&&e->id!=103){
        WCHAR hint[80];keyDescription(boundKeys[i],hint,80);
        SetTextColor(d->hDC,mix(tone(0),fg,74));
        DrawTextW(d->hDC,hint,-1,&rc,DT_RIGHT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
    }
    RestoreDC(d->hDC,saved);return TRUE;
}
static void popup(HWND w,POINT pt){
    setup(pt);HMENU m=makeMenu();
    menuTarget=GetForegroundWindow();SetForegroundWindow(w);
    UINT cmd=trackSheet(m,SHEET_TRAY,NULL,w,pt);
    PostMessageW(w,WM_NULL,0,0);DestroyMenu(m);releaseStyle();
    runItem(w,cmd);menuTarget=NULL;
}

static void extraMenu(int group,HWND source){
    // Only Capture and Record own a flyout in the main window.
    RECT r;
    if((group!=101&&group!=102)||!source||!GetWindowRect(source,&r))return;
    POINT pt={r.right,r.top};setup(pt);HMENU menus=makeMenu(),target=GetSubMenu(menus,group-101);
    UINT cmd=target?trackSheet(target,SHEET_NEXT,source,trayWnd,pt):0;
    DestroyMenu(menus);releaseStyle();runItem(trayWnd,cmd);
}
static BOOL addIcon(void){
    registered=Shell_NotifyIconW(NIM_ADD,&tray);
    if(registered){tray.uVersion=NOTIFYICON_VERSION_4;Shell_NotifyIconW(NIM_SETVERSION,&tray);}
    return registered;
}
static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){
    if(m==restarted&&m!=0){addIcon();return 0;}
    switch(m){
      case WM_MEASUREITEM:{
        MEASUREITEMSTRUCT *m1=(MEASUREITEMSTRUCT*)b;
        if(m1->CtlType==ODT_MENU){m1->itemHeight=px(28);Entry *entry=(Entry*)m1->itemData;m1->itemWidth=px(entry&&entry->id>=109?344:247);return TRUE;}break;
      }
      case WM_DRAWITEM: if(render((DRAWITEMSTRUCT*)b))return TRUE;break;
      case WM_SETTINGCHANGE:case WM_THEMECHANGED:
        if(!cfg.v[MODE])syncPaletteSide(&cfg);
        break;
      case REOPEN:showNative(0);return 0;
      case SHAREY_QUERY_VERSION:return (LRESULT)trayBuild(NULL);
      case WM_DISPLAYCHANGE:
        SetRectEmpty(&lastRegion);queuedDisplay=(CaptureDisplay){0};
        if(delayedAction)cancelShot(w);
        if(shot.busy&&shot.ctl)InterlockedExchange(&shot.ctl->layoutChanged,1);
        // End a session before a different desktop can fill its old rectangle.
        // Preserve encoded segments even when the display is disconnected.
        if(recordActive()&&rec.state<REC_SAVING){
            if(rec.state==REC_LIVE)recStop();else recCancel();
            if(!testing)feedback(captureLabel(DISPLAY_CHANGED),NULL,5,TRUE);
        }
        return 0;
      case WM_HOTKEY:
        if(a==COUNTDOWN_KEY){if(countdown.escape)cancelShot(w);return 0;}
        dispatchKey(w,a,b);return 0;
      case RUN_QUEUED:
        if(queuedShot){
            UINT next=queuedShot;queuedShot=0;
            HWND saved=menuTarget;
            if(next==SY_WINDOW&&!(menuTarget=resolveWindow(queuedWindow))){menuTarget=saved;report(w,T(70));return 0;}
            runItemOnDisplay(w,next,&queuedDisplay,NULL);menuTarget=saved;
        }
        return 0;
      case WM_RENDERFORMAT:if(a==earlyClip.format)renderEarlyClip(TRUE);return 0;
      case WM_RENDERALLFORMATS:renderEarlyClip(FALSE);return 0;
      case WM_DESTROYCLIPBOARD:forgetEarlyClip();return 0;
      case SHOT_PNG:case SHOT_COPIED:case SHOT_PREVIEW:
      case NEXT_REGION:case CHECK_LAYOUT:case SHOT_SAVED:
      case FRAME_READY:case FINISHED:return sessionEvent(m,a);
      case WM_APP+91:
        if(!testing&&worker&&GetProcessId(worker)==(DWORD)a)playCaptureSound();
        return 0;
      case EVENT:
        switch(LOWORD(b)){
        case WM_LBUTTONDOWN:suppress=FALSE;break;
        case WM_LBUTTONDBLCLK:
            pending=FALSE;suppress=TRUE;KillTimer(w,CLICK);showNative(0);break;
        case WM_LBUTTONUP:
            if(suppress){suppress=FALSE;break;}
            if(pending){
                pending=FALSE;KillTimer(w,CLICK);showNative(0);break;
            }
            pending=TRUE;SetTimer(w,CLICK,GetDoubleClickTime(),NULL);break;
        case NIN_KEYSELECT:showNative(0);break;
        case WM_CONTEXTMENU:{
            pending=FALSE;suppress=FALSE;KillTimer(w,CLICK);
            POINT p={(SHORT)LOWORD(a),(SHORT)HIWORD(a)};
            if(p.x==-1&&p.y==-1)GetCursorPos(&p);
            if(!testing)popup(w,p);break;
        }}
        return 0;
      case WM_TIMER:
        if(a==OCR_POLL){pollLatestOcr(w);return 0;}
        if(a==AL_VIEW_POLL){alPollImage(FALSE);return 0;}
        if(a==AL_EXPIRY){alExpiryTick();return 0;}
        if(a==SHOT_CLEAR_TIMER){tickShotClear(GetTickCount64());return 0;}
        if(a==PK_TIMER){finishImport();return 0;}
        if(a==CAPTURE&&delayedAction){
            if(menuAnchor){SetTimer(w,CAPTURE,100,NULL);return 0;}
            if(tickCountdown(w))return 0;
        }
        KillTimer(w,a);
        if(a==CLICK&&pending){pending=FALSE;runItem(w,109);}
        if(a==CAPTURE&&delayedAction&&!testing){
           UINT cmd=delayedAction;delayedAction=0;
           // Do not substitute an unrelated foreground window after a delay.
           if(windowCommand(cmd)){
               captureTarget=resolveWindow(captureWindow);
               if(!captureTarget){report(w,T(70));return 0;}
           }
           launch(w,getItem(cmd));
        }
        return 0;
      case WM_ENDSESSION: if(!a)break;DestroyWindow(w);return 0;
      case WM_DESTROY:
        closeFeedback();stopLatestOcr(w);alPollImage(TRUE);
        renderEarlyClip(FALSE);forgetEarlyClip();stopAfterActions();
        cancelShot(w);
        recordingOwner=NULL;recordShutdown();if(mainWnd)DestroyWindow(mainWnd);
        if(shot.ctl&&shot.busy)InterlockedExchange(&shot.ctl->phase,CANCELLED);
        stopEarly();quitIdle();freeSession();
        if(!testing&&guideUses!=guideLoaded){
            WCHAR n[8];StringCchPrintfW(n,8,L"%d",guideUses);
            if(CreateDirectoryW(dataDir,NULL)||GetLastError()==ERROR_ALREADY_EXISTS)
                WritePrivateProfileStringW(L"Lite",L"HoldHintUses",n,ini);
        }
        if(registered)Shell_NotifyIconW(NIM_DELETE,&tray);
        releaseKeys();
        PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,m,a,b);
}
// The settings color picker has its own modal loop. Both loops must reap the
// same worker, otherwise monitor/window shots can leave the next hotkey blocked.
static BOOL nextMessage(MSG *msg){
    for(;;){
        HANDLE waiting=worker;
        DWORD count=waiting?1:0;
        DWORD event=MsgWaitForMultipleObjectsEx(count,waiting?&waiting:NULL,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(event==WAIT_FAILED){
            if(waiting!=worker)continue;
            if(!count)return GetMessageW(msg,NULL,0,0)>=0;
            if(shot.busy)endCapture();
            freeSession();continue;
        }
        if(count&&event==WAIT_OBJECT_0){
            MSG done;
            while(PeekMessageW(&done,trayWnd,WM_APP+91,WM_APP+91,PM_REMOVE))DispatchMessageW(&done);
            if(waiting==worker){
                if(shot.busy)endCapture();
                freeSession();
            }
            continue;
        }
        if(PeekMessageW(msg,NULL,0,0,PM_REMOVE))return TRUE;
    }
}
static BOOL checkMenu(HMENU m){
    if(!m||GetMenuItemCount(m)!=10+!!keyConflicts()+!!recentMenuFiles.count||GetMenuItemCount(GetSubMenu(m,0))!=(delayedAction?21:20)||GetMenuItemCount(GetSubMenu(m,1))!=5)return FALSE;
    for(int i=0;i<(int)ARRAYSIZE(entries);i++){
        MENUITEMINFOW item={0};item.cbSize=sizeof(item);item.fMask=MIIM_DATA;
        if(entries[i].id==CANCEL_SHOT&&!delayedAction)continue;
        int group=menuGroup(entries[i].id);
        HMENU sub=group?GetSubMenu(m,group-1):m;
        if(!GetMenuItemInfoW(sub,entries[i].id,FALSE,&item)||item.dwItemData!=(ULONG_PTR)(entries+i))return FALSE;
    }
    return TRUE;
}
#include "test.h"
#ifdef GALLERY_CHECK
#include "test-gallery.h"
#endif
#include "test-icons.h"
#ifdef PARITY_CHECK
#include "tests/parity.h"
#endif
#include "SourceEditor.h"
int WINAPI wWinMain(HINSTANCE h,HINSTANCE prev,LPWSTR args,int show){
    (void)prev;(void)show;
    inst=h;SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(!wcsncmp(args,L"--edit-shot ",12)){
        if(!paths()||!loadIcons())return 2;
        if(!mapCardArgument(args)){MessageBoxW(NULL,T(207),NAME,MB_ICONWARNING);return 2;}
        readPack();return runProject(afterWord(AW_PREVIEW));
    }
    WCHAR projectPath[MAX_PATH];
    if(!lstrcmpW(args,L"--project")||(SUCCEEDED(StringCchCopyW(projectPath,MAX_PATH,args))&&projectArgument(projectPath))){
        if(!paths()||!loadIcons())return 2;
        readPack();return runProject(!lstrcmpW(args,L"--project")?NULL:projectPath);
    }
    if(!lstrcmpW(args,L"--render-tab")||!lstrcmpW(args,L"--render-page")||
       !lstrcmpW(args,L"--render-fixture")||!lstrcmpW(args,L"--render-cancel")||!lstrcmpW(args,L"--render-mark")){
        renderSource=!lstrcmpW(args,L"--render-page")?2:1;
        int simulate=!lstrcmpW(args,L"--render-fixture")?1:!lstrcmpW(args,L"--render-cancel")?2:!lstrcmpW(args,L"--render-mark")?3:0;
        testing=!!simulate;
        if(!paths()||!loadIcons())return 2;
        readPack();
        return runSourceEditor(simulate);
    }
    if(!lstrcmpW(args,L"--pdf")||!lstrcmpW(args,L"--browser-setup")){
        if(!paths()||!openSource(!lstrcmpW(args,L"--browser-setup")))return 2;
        return 0;
    }
    BOOL probe=!lstrcmpW(args,L"--key-check"),traytest=!lstrcmpW(args,L"--tray-test");
    BOOL liveTest=!lstrcmpW(args,L"--session-test");
    BOOL nativeTest=!lstrcmpW(args,L"--frame-test");
    BOOL profileTest=!lstrcmpW(args,L"--window-test");
    BOOL packTest=!lstrcmpW(args,L"--icon-test");
    testing=packTest||nativeTest||profileTest||liveTest||probe||traytest||!lstrcmpW(args,L"--self-test")||!lstrcmpW(args,L"--ui-test");
    HANDLE mutex=NULL;
    if(!testing){
      mutex=CreateMutexW(NULL,FALSE,L"Local\\ShareXLite_Menu_Windows_07");
      if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){
         HWND other=FindWindowW(WINCLASS,NAME);
         if(!other&&FindWindowW(WINCLASS,L"ShareX Lite")){
             currentLanguage=systemLanguage();
             LPCWSTR msg[]={L"Чтобы запустить ShareY, сначала завершите ShareX Lite через меню значка в трее.",
               L"Exit ShareX Lite from its tray menu before opening ShareY.",
               L"Beenden Sie ShareX Lite im Infobereich, bevor Sie ShareY öffnen.",
               L"Cierra ShareX Lite desde la bandeja antes de iniciar ShareY.",
               L"Quittez ShareX Lite depuis la zone de notification avant d’ouvrir ShareY.",
               L"请先在系统托盘退出 ShareX Lite，然后再打开 ShareY。"};
             MessageBoxW(NULL,msg[currentLanguage],NAME,MB_OK|MB_ICONINFORMATION);
         }
         if(other&&lstrcmpW(args,L"--tray")){
             currentLanguage=systemLanguage();
             DWORD pid=0;GetWindowThreadProcessId(other,&pid);
             if(pid&&canReopenTray(other,pid)){
                 AllowSetForegroundWindow(pid);PostMessageW(other,REOPEN,0,0);
             }
         }
         if(mutex)CloseHandle(mutex);return 0;
      }
    }
    if(!paths()||!loadIcons())return 2;
    restarted=RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc={0};wc.hInstance=inst;wc.lpszClassName=WINCLASS;wc.lpfnWndProc=proc;
    if(!RegisterClassW(&wc))return 3;
    HWND w=trayWnd=CreateWindowW(WINCLASS,NAME,WS_POPUP,0,0,0,0,NULL,NULL,inst,NULL);
    if(!w)return 4;
    tray.cbSize=sizeof(tray);tray.uID=1;tray.hWnd=w;tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP|NIF_SHOWTIP;
    tray.uCallbackMessage=EVENT;
    tray.hIcon=(HICON)LoadImageW(inst,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0);
    if(!tray.hIcon)return 5;
    readPack();syncTrayPack();
    wc.style=CS_DBLCLKS;wc.lpfnWndProc=mainProc;wc.lpszClassName=MAINCLASS;wc.hCursor=LoadCursorW(NULL,IDC_ARROW);
    wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(101));
    if(!RegisterClassW(&wc))return 6;
    setVersionTip();
    if(testing){
        #ifdef GALLERY_CHECK
        if(!lstrcmpW(args,L"--self-test"))return galleryCheck();
        #endif
        #ifdef PARITY_CHECK
        if(!lstrcmpW(args,L"--self-test"))return parityCheck(w);
        #endif
        int outcome=packTest?iconTest():nativeTest?testSimple(w):profileTest?testVisibleProfile(w):liveTest?testSession(w):probe?keyProbe():runTest(w,traytest,!lstrcmpW(args,L"--ui-test"));
        DestroyWindow(w);if(outcome)return outcome;
    }else{
        if(!addIcon()){report(w,T(72));return 9;}
        syncKeys();alScheduleExpiry();
        if(!lstrcmpW(args,L"--settings"))showNative(7);
        else if(!wcsncmp(args,L"--page=",7)&&args[7]>=L'0'&&args[7]<=L'9'&&!args[8])showNative(args[7]-L'0');
        else if(!lstrcmpW(args,L"--page=10"))showNative(10);
        else if(!lstrcmpW(args,L"--page=11"))showNative(11);
        else if(!lstrcmpW(args,L"--page=12"))showNative(12);
        else if(!lstrcmpW(args,L"--page=13"))showNative(13);
        else if(!lstrcmpW(args,L"--page=14"))showNative(LOOK_FONTS);
        else if(!lstrcmpW(args,L"--page=15"))showNative(LOOK_SHAPE);
        else if(!lstrcmpW(args,L"--page=16"))showNative(LOOK_ICONS);
        else if(!lstrcmpW(args,L"--capture"))showNative(CAPTURE_PAGE);
        else if(!lstrcmpW(args,L"--record"))showNative(RECORD_PAGE);
        else if(lstrcmpW(args,L"--tray")!=0)showNative(0);
        MSG msg;
        while(nextMessage(&msg)&&msg.message!=WM_QUIT){
            // Palette, text input and nested capture get first refusal on Escape.
            if(shot.early&&msg.hwnd==shot.early){TranslateMessage(&msg);DispatchMessageW(&msg);continue;}
            if(keyMessage(&msg))continue;
            if(mainWnd&&navMessage(&msg))continue;
            if(mainWnd&&IsChild(mainWnd,msg.hwnd)&&msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN){
                int id=GetDlgCtrlID(msg.hwnd);
                if(id==FLD||id==OPT+EXPORT_SCALE||(id>=OPT+QUALITY&&id<=OPT+SCALE)){applyPrefs(mainWnd);continue;}
                if(id){action(mainWnd,id);continue;}
            }
            if(mainWnd&&(msg.hwnd==mainWnd||IsChild(mainWnd,msg.hwnd))&&IsDialogMessageW(mainWnd,&msg))continue;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
    }
    if(importProcess)CloseHandle(importProcess);
    dropTiles();if(ip.customTray)DestroyIcon(ip.originalTray);
    DestroyIcon(tray.hIcon);for(int i=0;i<16;i++)DeleteObject(icons[i]);
    if(mutex)CloseHandle(mutex);return 0;
}

