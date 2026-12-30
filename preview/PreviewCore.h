#pragma once
typedef struct PVRequest {
    struct PVRequest *next;
    int op,a,b;
    INT_PTR handle;
    size_t textLength;
    WCHAR text[1];
} PVRequest;
static SRWLOCK pvLock=SRWLOCK_INIT;
static PVRequest *pvHead,*pvTail;
static HWND pvHost;
static int pvCount;
static BOOL pvPending,pvRecLive;

// Cold --tray only. Watch the lifetime of our own capture while there
// is no managed window. No format enumeration or clipboard access.
static DWORD pvClipVersion;
static void pvUnwatchClip(HWND w,BOOL changed){
    DWORD prior=pvClipVersion;
    if(!prior||(changed&&GetClipboardSequenceNumber()==prior))return;
    pvClipVersion=0;
    RemoveClipboardFormatListener(w);
    if(changed)pvEmit(PV_CLIP_EXPIRED,0,(int)prior,L"");
}
__declspec(dllexport) BOOL WINAPI PV_WatchClip(DWORD sequence){
    HWND w=pvHost;
    if(!w||!sequence||GetWindowThreadProcessId(w,NULL)!=GetCurrentThreadId())return FALSE;
    if(!pvClipVersion&&!AddClipboardFormatListener(w))return FALSE;
    pvClipVersion=sequence;
    if(GetClipboardSequenceNumber()==sequence)return TRUE;
    pvUnwatchClip(w,FALSE);
    return FALSE;
}

// pvApply splits the contents at '='. Do not use wcslen after dispatch
// or the rest of the command would be left in the heap.
static void pvFreeRequest(PVRequest *item){
    SecureZeroMemory(item,sizeof(*item)+item->textLength*sizeof(WCHAR));
    HeapFree(GetProcessHeap(),0,item);
}
static void pvEnd(void){
    AcquireSRWLockExclusive(&pvLock);pvHost=NULL;
    while(pvHead){PVRequest *item=pvHead;pvHead=item->next;pvFreeRequest(item);}
    pvCount=0;pvTail=NULL;
    ReleaseSRWLockExclusive(&pvLock);
}
static int pvFlags(void){
    int flags=canRepeat()?1:0;
    if(pvIsTest)return flags;
    if(!generalPath[0]){
        DWORD n=GetModuleFileNameW(NULL,generalPath,MAX_PATH);
        if(!n||n>=MAX_PATH){generalPath[0]=0;return flags|16;}
    }
    GeneralEntry entry=generalRead(NULL);
    if(entry.status==START_CURRENT)flags|=4|(entry.window?8:0);
    else if(entry.status!=START_OFF)flags|=16;
    return flags;
}
static void pvConfig(int id){
    pvEmit(PV_CONFIG,(int)keyConflicts(),pvFlags(),ini);
    if(id)pvEmit(PV_APPLIED,id,1,L"");
}
static void pvReady(HWND w){
    if(!pvNotify)return;
    pvStyle=pvReadMetrics(ini);
    AcquireSRWLockExclusive(&pvLock);pvHost=w;ReleaseSRWLockExclusive(&pvLock);
    pvEmit(PV_READY,(int)keyConflicts(),pvFlags(),ini);
}
static void pvReopen(void){
    pvEmit(PV_SHOW,0,0,L"");
}
static void pvError(LPCWSTR message){pvEmit(PV_ERROR,0,0,message);}
static void pvRefresh(void){
    if(pvNotify&&trayWnd)SetTimer(trayWnd,PV_TIMER,180,NULL);
}
static int pvBusy(void){return shot.busy||queuedShot||delayedAction||colorPick.hwnd||recordActive();}
static void pvTick(void){
    if(!pvNotify)return;
    if(recordActive()){
        // The 180 ms poll also tracks pending captures. Notify the desktop
        // only when its visible recording state changes, including seconds.
        static int lastState,lastTime,lastGif,lastCountdown;
        static LONG lastWidth,lastHeight;
        int state=rec.state|(rec.paused?8:0)|(rec.pausing?16:0);
        int seconds=rec.state>=REC_LIVE?(int)(recTime()/1000):0;
        LONG width=rec.area.right-rec.area.left,height=rec.area.bottom-rec.area.top;
        if(!pvRecLive||state!=lastState||seconds!=lastTime||rec.gif!=lastGif||
           width!=lastWidth||height!=lastHeight||rec.countdown!=lastCountdown){
            WCHAR details[100];
            StringCchPrintfW(details,ARRAYSIZE(details),L"%d,%ld,%ld,%d",rec.gif,width,height,rec.countdown);
            lastState=state;lastTime=seconds;lastGif=rec.gif;lastCountdown=rec.countdown;
            lastWidth=width;lastHeight=height;pvRecLive=TRUE;
            pvEmit(PV_RECORD,state,seconds,details);
        }
    }else if(pvRecLive){
        pvRecLive=FALSE;pvEmit(PV_RECORD,-1,0,L"");
    }
    if(pvPending&&!pvBusy()){
        pvChooseInk=FALSE;pvOnceQuick=FALSE;pvPending=FALSE;pvEmit(PV_DONE,canRepeat(),0,L"");
    }
    if(!pvPending&&!recordActive()&&!pvRecLive)KillTimer(trayWnd,PV_TIMER);
}
static BOOL pvNumber(Settings *p,LPCWSTR name,int v){
    // Restrict writes to application options. In particular no command line,
    // executable path, startup registration or arbitrary INI sections.
    static const int allow[]={HDR,CURSOR,SHADOW,QUICK,DETECT,MAGNIFIER,COMPACT,
        SAVE,COPY,KEYS,FMT,QUALITY,COMPRESSION,THRESHOLD,TOOLBAR,SCALE,THEME,MODE,
        STYLE,ACCENT,PAPER,INK,LANG_OPT,FRAME_BUTTONS,CAPTURE_SOUND,ACTION_SOUND,KEEP_WARM,TOOLBAR_LINKED,RADIUS,
        WARM_SECONDS,FACE_OPT,HEAD_FACE,EXPORT_SCALE,EXPORT_FILTER,SCALE_ALL,
        HISTORY_ON,FRAME_RATIO,SIDEBAR_SLIM,ACCENT_TITLES,PIXEL_STEP};
    for(size_t i=0;i<ARRAYSIZE(otherKeys);i++){
        if(lstrcmpW(name,otherKeys[i]))continue;
        int key=paletteKeys[i];if(v<meta[key].min||v>meta[key].max)return FALSE;
        if(!p->hasOther){
            p->other[0]=themeForSide(p,!lightMode(p));
            p->other[1]=p->other[2]=p->other[3]=16777216;
        }
        p->hasOther=TRUE;p->other[i]=v;return TRUE;
    }
    for(size_t i=0;i<ARRAYSIZE(allow);i++){
        int k=allow[i];
        if(lstrcmpW(meta[k].key,name))continue;
        if(v<meta[k].min||v>meta[k].max)return FALSE;
        if(k==KEYS&&v&&pvIsTest)return FALSE;
        if(k==MODE){p->v[MODE]=v;syncPaletteSide(p);}
        else p->v[k]=v;
        if(k==RADIUS)syncRadiusChoice(p,TRUE);
        return TRUE;
    }
    for(int i=0;i<KEY_COUNT;i++){
        LPCWSTR key=i<LEGACY_KEYS?meta[BIND_REGION+i].key:i==LEGACY_KEYS?L"KeyOCR":L"KeyRepeat";
        if(lstrcmpW(name,key))continue;
        if(v<0||v>4095||(v&&!keyValid(v)))return FALSE;
        setKeyValue(p,i,v);return TRUE;
    }
    for(int i=0;i<FP_COUNT;i++)if(!lstrcmpW(name,fileKeys[i])){
        if((unsigned)v>=fileLimits[i])return FALSE;
        p->file.part[i]=v;return TRUE;
    }
    for(int i=0;i<VID_COUNT;i++)if(!lstrcmpW(name,videoMeta[i].key)){
        if(!videoAllowed(i,v))return FALSE;
        if(i==VID_MP4_PRESET)p->video.value[VID_BITRATE]=v==VID_CUSTOM?p->video.customBitrate:0;
        if(i==VID_MP4_CRF)p->video.customBitrate=p->video.value[VID_BITRATE]=0;
        if(i==VID_BITRATE){
            p->video.customBitrate=v;
            p->video.value[VID_MP4_PRESET]=VID_CUSTOM;videoRemember(&p->video,0);
        }
        if(i==VID_MP4_PRESET||i==VID_GIF_PRESET)videoSelect(&p->video,i-VID_MP4_PRESET,v);
        else{
            p->video.value[i]=v;
            for(int f=0;f<2;f++)for(int j=0;j<3;j++)if(i==videoFields[f][j]){
                p->video.value[VID_MP4_PRESET+f]=VID_CUSTOM;videoRemember(&p->video,f);
            }
        }
        return TRUE;
    }
#define PV_OPT(k,field,lo,hi) if(!lstrcmpW(name,L##k)){if(v<(lo)||v>(hi))return FALSE;p->field=v;return TRUE;}
    PV_OPT("SpaceText",spaceText,0,1)
    PV_OPT("PreviewCorner",after.corner,0,3)
    PV_OPT("PreviewSeconds",after.seconds,2,30)
    PV_OPT("PreviewCompact",after.compact,0,1)
    PV_OPT("PreviewDoubleClick",after.doubleClick,0,4)
    if(!lstrcmpW(name,L"PreviewWidth")&&v>=280&&v<=480){p->after.width=v;return TRUE;}
    PV_OPT("ClickRings",clickRings,0,1)
    PV_OPT("RegionDim",dimPercent,0,90)
    PV_OPT("LoupeGrid",lensGrid,0,1)
    PV_OPT("CaptureDelay",captureDelay,0,10)
    PV_OPT("PickerFormat",hdr.format,0,2)
    PV_OPT("HDRForce",hdr.force,0,1)
    PV_OPT("ShowPreview",after.show,0,1)
    PV_OPT("ClearClipboard",after.clear,0,1)
    PV_OPT("AutoMoveToolbar",autoBar,0,1)
    PV_OPT("HideCaptureTips",hideTips,0,1)
    PV_OPT("FastCopyPng",fastPng,0,1)
#undef PV_OPT
    if(!lstrcmpW(name,L"ClipboardSeconds")&&afterInterval(v)){p->after.interval=v;return TRUE;}
    if(!lstrcmpW(name,L"LoupeZoom")&&loupeSteps[loupeIndex(v)]==v){p->lensZoom=v;return TRUE;}
    return FALSE;
}
static BOOL pvConfirmExpiry(int days);
static void pvForgetExpiry(void);
static BOOL pvApply(PVRequest *cmd){
    Settings next=cfg;int days=expireDays,pack=-1;
    if(cmd->op==PV_PROFILE){
        if((unsigned)cmd->a>=3||cmd->b < -2||cmd->b>511)return FALSE;
        CapturePreset *p=&next.preset[cmd->a];
        if(cmd->b==-2){
            if(!p->custom||!restorePreset(&next,cmd->a))return FALSE;
        }else if(cmd->b==0){
            ZeroMemory(p,sizeof(*p));
        }else{
            if(cmd->b==-1&&!p->custom)return FALSE;
            if(FAILED(StringCchCopyW(p->name,ARRAYSIZE(p->name),cmd->text)))return FALSE;
            cleanProfileName(p->name);if(!p->name[0])return FALSE;
            if(cmd->b>0){capturePreset(p,&next);p->fields=cmd->b;}
        }
    }else if(cmd->op==PV_FOLDER){
        if(!dirExists(cmd->text)||PathIsRelativeW(cmd->text)||wcspbrk(cmd->text,L"\"<>|?*\r\n")||
           FAILED(StringCchCopyW(next.folder,MAX_PATH,cmd->text)))return FALSE;
    }else{
        WCHAR *line=cmd->text;
        while(*line){
            WCHAR *sep=wcschr(line,L'='),*end=NULL;
            if(!sep)return FALSE;
            *sep++=0;
            long v=wcstol(sep,&end,10);
            if(sep==end||(*end&&*end!=L'\n'))return FALSE;
            if(!lstrcmpW(line,L"IconPack")){
                if(packBuiltinIndex(v)<0)return FALSE;
                pack=(int)v;
            }else if(!lstrcmpW(line,L"ExpireDays")){
                if(v!=0&&v!=7&&v!=30&&v!=90)return FALSE;
                if(v)return line==cmd->text&&(!*end||!end[1])&&pvConfirmExpiry((int)v);
                pvForgetExpiry();days=0;
            }else if(!pvNumber(&next,line,(int)v))return FALSE;
            line=*end?end+1:end;
        }
    }
    for(int i=0;i<KEY_COUNT;i++)if(keyDuplicate(&next,i,keyValue(&next,i))>=0)return FALSE;
    if(!next.v[COPY]&&!next.v[SAVE])return FALSE;
    syncPaletteSide(&next);
    int oldDays=expireDays;expireDays=days;
    if(!storePrefs(&next)){expireDays=oldDays;return FALSE;}
    if(pack>=0&&pack!=ip.mode){
        WCHAR value[12];StringCchPrintfW(value,ARRAYSIZE(value),L"%d",pack);
        if(!savePackValue(L"UI",L"Mode",value)){
            expireDays=oldDays;storePrefs(&cfg);return FALSE;
        }
        refreshIcons();
    }
    if(cmd->op==PV_FOLDER||cfg.v[HISTORY_ON]!=next.v[HISTORY_ON])pvForgetExpiry();
    cfg=next;currentLanguage=cfg.v[LANG_OPT];syncKeys();syncAfterActions();alScheduleExpiry();
    if(!shot.busy)quitIdle();
    return TRUE;
}

static void pvAction(PVRequest *cmd){
    UINT action=(UINT)cmd->a;
    if(action==104||action==OPEN_PROJECT||action==115||action==116){runItem(trayWnd,action);return;}
    pvPending=TRUE;
    if(pvBusy()){pvError(L"Сначала завершите текущий захват.");return;}
    pvChooseInk=action==2002;if(pvChooseInk)action=103;
    pvOnceQuick=action==2001;if(pvOnceQuick)action=SY_REGION;
    if(!(action==103||(action>=109&&action<=113)||action==SY_OCR||action==SY_REPEAT||
        (action>=OCR_REGION&&action<=QR_REGION)||action==MULTI_REGION||action==SCROLL_REGION)){
        pvError(L"Команда недоступна.");return;
    }
    if(windowCommand(action)){
        HWND w=(HWND)cmd->handle;
        WindowRef ref=windowRef(w);
        if(!ref.window||ref.process!=(DWORD)cmd->b||ref.process==GetCurrentProcessId()||IsIconic(w)){
            pvError(L"Окно закрыто или свёрнуто. Выберите другое окно.");return;
        }
        priorWindow=ref;runWorkspaceAction(action);return;
    }
    if(action==SY_MONITOR||((action==SY_VIDEO||action==SY_GIF)&&cmd->handle)){
        CaptureDisplay d;
        WCHAR *coords=wcschr(cmd->text,L'\n');
        if(coords)*coords++=0;
        if(!displayInfo((HMONITOR)cmd->handle,&d)||!displayMatches(&d)||lstrcmpiW(d.info.szDevice,cmd->text)){
            pvError(L"Расположение экранов изменилось. Выберите монитор ещё раз.");return;
        }
        if(action==SY_MONITOR)runItemOnDisplay(trayWnd,action,&d,NULL);
        else{
            RECT bounds=d.info.rcMonitor,dest=bounds;
            if(coords){
                int v[4]={0};
                for(int i=0;i<4;i++){
                    WCHAR *end=NULL;long val=wcstol(coords,&end,10);
                    if(end==coords||val<0||val>100000||*end!=(i<3?L',':0)){
                        pvError(L"Проверьте границы выбранной области.");return;
                    }
                    v[i]=(int)val;coords=end+1;
                }
                if(v[2]<8||v[3]<8||v[0]+v[2]>bounds.right-bounds.left||v[1]+v[3]>bounds.bottom-bounds.top){
                    pvError(L"Границы монитора изменились. Выберите область ещё раз.");return;
                }
                dest.left+=v[0];dest.top+=v[1];dest.right=dest.left+v[2];dest.bottom=dest.top+v[3];
            }
            runItemOnDisplay(trayWnd,action,&d,&dest);
        }
        return;
    }
    runWorkspaceAction(action);
    if(!colorPick.hwnd)pvChooseInk=FALSE;
}
#include "PreviewOperations.h"
#include "PreviewHdr.h"
#include "PreviewSystem.h"
#include "PreviewBar.h"
#include "PreviewAppearance.h"
static void pvProcess(PVRequest *cmd){
    switch(cmd->op){
    case PV_ACTION:pvAction(cmd);break;
    case PV_FOLDER:case PV_APPLY:
        if(!pvApply(cmd)){
            BOOL expiry=!lstrcmpW(cmd->text,L"ExpireDays");
            pvError(expiry?L"Не удалось изменить срок хранения. Проверьте список ещё раз.":
                L"Не удалось сохранить изменения. Проверьте значения и доступ к папке Preview.");
            pvEmit(PV_APPLIED,cmd->a,0,L"");pvConfig(0);
            if(expiry)pvExpiryStatus();
        }else pvConfig(cmd->a);
        break;
    case PV_PROFILE:
        if(pvApply(cmd)){
            pvConfig(0);pvEmit(PV_PROFILE_RESULT,cmd->a,cmd->b,L"");
        }else pvError(L"Не удалось применить изменения профиля. Проверьте данные и повторите.");
        break;
    case PV_EDITOR:
        if(!editFlatImage(cmd->text))pvError(L"Не удалось открыть файл в редакторе.");
        break;
    case PV_OCR:startFileOcr(trayWnd,cmd->text);break;
    case PV_PAUSE:if(recordActive()&&rec.state==REC_LIVE&&!rec.gif)recPause();break;
    case PV_STOP:if(recordActive()&&rec.state!=REC_SAVING)recStop();break;
    case PV_DISCARD:if(recordActive()&&rec.state!=REC_SAVING)pvDiscard();break;
    case PV_SETTINGS:
        pvUnwatchClip(trayWnd,FALSE);
        if(cmd->a==1)pvStyle=pvReadMetrics(ini);
        pvConfig(0);break;
    case PV_HDR:pvHdr(cmd);break;
    case PV_EXPIRY:
        if(!cmd->a&&!cmd->b)pvExpiryStatus();
        else if(cmd->a==7||cmd->a==30||cmd->a==90){
            if(!cmd->b)pvExpiryList(cmd->a);
            else if(cmd->b==1){
                int previous=expireDays,status=alRestartExpiry(cmd->a);
                if(!status||previous!=expireDays)alScheduleExpiry();
                pvConfig(0);
                pvEmit(PV_AGE_LIST,cmd->a,status?-1:-3,L"");
            }
        }
        break;
    case PV_COLORS:pvColorList(cmd);break;
    case PV_SAMPLE:{
        HWND focus=NULL;
        if(cmd->a==1){
            for(int i=0;i<(int)ARRAYSIZE(cards);i++)if(cards[i].w){focus=cards[i].w;break;}
            if(focus&&!pvIsTest){SetForegroundWindow(focus);SetFocus(focus);}
            if(!focus)pvError(L"Миниатюра уже закрыта.");
        }else{
            BOOL ok=sampleCard();
            pvEmit(PV_SAMPLE_RESULT,ok,0,L"");
            if(!ok)pvError(L"Не удалось открыть пример миниатюры.");
        }
        break;
    }
    case PV_STARTUP:case PV_SYSTEM:pvSystemInfo(cmd);break;
    case PV_TRANSFER:pvTransfer(cmd);break;
    case PV_BAR:pvBar(cmd);break;
    case PV_LOOK:pvLook(cmd);break;
    case PV_EXIT:
        if(recordActive()){pvError(L"Сначала завершите запись.");pvReopen();break;}
        runItem(trayWnd,108);return;
    }
    if(pvPending||recordActive()||pvRecLive){pvRefresh();pvTick();}
}
static void pvDispatch(void){
    AcquireSRWLockExclusive(&pvLock);
    PVRequest *item=pvHead;
    if(item){pvHead=item->next;pvCount--;if(!pvHead)pvTail=NULL;}
    ReleaseSRWLockExclusive(&pvLock);
    if(item){pvProcess(item);pvFreeRequest(item);}
}
