// In-memory desktop geometry and a private message-only window. No screen
// reads, global shortcuts, real clipboard, user files or input synthesis.
#include <stddef.h>
static int mockDiscard(const wchar_t *question,unsigned style);
#define PV_ASK_DISCARD(owner,question,title,style) mockDiscard(question,style)
#define wWinMain UnusedPreviewMain
#include "tray.c"
#undef wWinMain
#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static int promptCalls,reply;
static int mockDiscard(const wchar_t *question,unsigned style){
    if(!question||!*question||!(style&MB_DEFBUTTON2))return -1;
    ++promptCalls;
    if(reply<0){rec.state=REC_SAVING;return IDYES;}
    if(promptCalls==1)pvDiscard(); // A second Esc must not open a nested prompt.
    return reply;
}
int wmain(void){
    testing=TRUE;
    HWND window=CreateWindowW(L"STATIC",L"",0,0,0,1,1,HWND_MESSAGE,NULL,GetModuleHandle(NULL),NULL);
    REQUIRE(window);
    REQUIRE(keySelfTest());
    Settings staged={0};videoLoad(&staged.video,NULL);
    WCHAR options[2048],line[4096]={0},temp[MAX_PATH];
    rec.area=(RECT){0,0,1920,1080};
    REQUIRE(pvNumber(&staged,L"Bitrate",10));
    REQUIRE(recEncodeArgs(options,ARRAYSIZE(options),FALSE,&staged.video));
    REQUIRE(wcsstr(options,L"-b:v 10M")&&!wcsstr(options,L"-crf"));
    REQUIRE(pvNumber(&staged,L"MP4Preset",VID_HIGH));
    REQUIRE(recEncodeArgs(options,ARRAYSIZE(options),FALSE,&staged.video));
    REQUIRE(!wcsstr(options,L"-b:v")&&wcsstr(options,L"-crf 16"));
    REQUIRE(videoStore(&staged.video,line,ARRAYSIZE(line)));
    REQUIRE(GetFullPathNameW(L"record-options-test.ini",MAX_PATH,temp,NULL));
    HANDLE iniTest=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY,NULL);
    REQUIRE(iniTest!=INVALID_HANDLE_VALUE);DWORD bytes=0;WCHAR head[]=L"\xFEFF[Lite]\r\n";
    REQUIRE(WriteFile(iniTest,head,sizeof(head)-2,&bytes,NULL)&&WriteFile(iniTest,line,lstrlenW(line)*2,&bytes,NULL));
    CloseHandle(iniTest);
    videoLoad(&staged.video,temp);DeleteFileW(temp);
    REQUIRE(pvNumber(&staged,L"MP4Preset",VID_CUSTOM));
    REQUIRE(videoValue(&staged.video,VID_BITRATE)==10);
    REQUIRE(pvNumber(&staged,L"MP4Crf",18));
    REQUIRE(recEncodeArgs(options,ARRAYSIZE(options),FALSE,&staged.video));
    REQUIRE(!wcsstr(options,L"-b:v")&&wcsstr(options,L"-crf 18"));
    REQUIRE(pvNumber(&staged,L"GIFColors",64));
    REQUIRE(recEncodeArgs(options,ARRAYSIZE(options),TRUE,&staged.video));
    REQUIRE(wcsstr(options,L"max_colors=64")&&!wcsstr(options,L"-crf")&&!wcsstr(options,L"-b:v"));
    rec.area=(RECT){0};
    puts("S23 ok | manual bitrate persisted through CRF preset and reload, CRF exclusive and GIF palette");
    cfg.v[KEYS]=1;boundKeys[1]=KEY_COMBO(VK_SNAPSHOT,0);
    REQUIRE(keyCommandFromEvent(KEY_ID+1,MAKELPARAM(0,VK_SNAPSHOT))==SY_MONITOR);
    REQUIRE(captureWorkerCommand(SY_MONITOR)==CHOOSE_MONITOR);
    cfg.v[KEYS]=0;boundKeys[1]=0;
    // Reproduce the landscape game at left next to a tall display from the
    // report. The black areas are gaps, not part of either physical monitor.
    RECT desktop={-1024,0,1080,2560},landscape={-1024,378,0,1146},portrait={0,0,1080,2560},out={0};
    REQUIRE(singleDisplayBounds(desktop,landscape,2,&out));
    REQUIRE(!out.left&&out.top==378&&out.right==1024&&out.bottom==1146);
    REQUIRE(singleDisplayBounds(desktop,portrait,2,&out));
    REQUIRE(out.left==1024&&!out.top&&out.right==2104&&out.bottom==2560);
    REQUIRE(!singleDisplayBounds(desktop,desktop,2,&out));
    REQUIRE(!singleDisplayBounds(desktop,(RECT){0,0,0,0},2,&out));
    REQUIRE(!singleDisplayBounds(desktop,(RECT){0,0,1081,2560},2,&out));
    REQUIRE(singleDisplayBounds(desktop,desktop,1,&out));
    CaptureDisplay chosen={0};
    if(displayAtPointer(&chosen)){
        RECT bounds=virtualDesktop();selectedDisplay=chosen;
        Session target={.left=bounds.left,.top=bounds.top,.width=bounds.right-bounds.left,.height=bounds.bottom-bounds.top};
        shot.ctl=&target;
        REQUIRE(fillCaptureTarget(&target,SY_MONITOR)&&monitorFrameMatches(&target,bounds));
        REQUIRE(target.w==chosen.info.rcMonitor.right-chosen.info.rcMonitor.left&&target.h==chosen.info.rcMonitor.bottom-chosen.info.rcMonitor.top);
        selectedDisplay.info.szDevice[0]=L'!';
        REQUIRE(!fillCaptureTarget(&target,SY_MONITOR)&&!monitorFrameMatches(&target,bounds));
        shot.ctl=NULL;
        puts("S07-01 actual monitor geometry and disconnected target rejected OK");
    }
    puts("S05 S07-01 simulated PrtScr, single-monitor crop, mixed 1024x768 + 1080x2560, invalid targets OK");
    cfg.captureDelay=9;
    DWORD clip=GetClipboardSequenceNumber();
    scheduleShot(window,SY_REGION);
    REQUIRE(delayedAction==SY_REGION&&tickCountdown(window)&&countdown.seconds>=8);
    countdown.escape=TRUE;
    proc(window,WM_HOTKEY,COUNTDOWN_KEY,MAKELPARAM(0,VK_ESCAPE));
    REQUIRE(!countdown.deadline&&!delayedAction&&!worker&&!shot.busy&&!shot.ctl);
    REQUIRE(GetClipboardSequenceNumber()==clip);
    scheduleShot(window,SY_MONITOR);runItem(window,CANCEL_SHOT);
    REQUIRE(!countdown.deadline&&!delayedAction&&!worker&&!shot.busy);
    puts("S07-07 ok | simulated Esc and menu cancel | no capture, no clipboard change");
    Session frame={0};frame.width=1920;frame.height=1080;frame.left=-1920;
    cfg.v[QUICK]=cfg.v[DETECT]=1;cfg.v[EXPORT_SCALE]=100;
    shot.ctl=&frame;shot.quick=TRUE;shot.haveFrame=TRUE;shot.decision=(HANDLE)1;
    assistReset();assistAdd((RECT){-1900,40,-1750,180});assist.ready=TRUE;
    REQUIRE(assistClick((POINT){30,55}));
    RECT r=selectionRect();
    REQUIRE(r.left==20&&r.top==40&&r.right==170&&r.bottom==180);
    assist.suspendSnap=TRUE;REQUIRE(!assistClick((POINT){30,55}));
    assist.suspendSnap=FALSE;REQUIRE(assistClick((POINT){30,55}));
    cfg.v[DETECT]=0;REQUIRE(!assistClick((POINT){30,55}));
    puts("S09-05 ok | negative coordinates, temporary bypass, normal detection, disabled");
    shot.source=CreateCompatibleDC(NULL);
    REQUIRE(shot.source);
    shot.down=TRUE;shot.tagScale=100;shot.monitor=(RECT){0,0,1920,1080};
    guideUses=0;cfg.hideTips=TRUE;REQUIRE(!selectionMark().holdCue);
    cfg.hideTips=FALSE;REQUIRE(selectionMark().holdCue);
    guideUses=1;REQUIRE(!selectionMark().holdCue);
    shot.review=TRUE;guideUses=0;REQUIRE(!selectionMark().holdCue);
    DeleteDC(shot.source);shot.source=NULL;
    puts("S03-07 ok | first selection cue visible once only");
    cfg.v[QUICK]=1;cfg.v[SAVE]=cfg.v[COPY]=1;cfg.v[CURSOR]=0;cfg.v[FMT]=0;
    for(int k=0;k<NSET;k++)cfg.v[k]=meta[k].def;
    cfg.v[FMT]=0;cfg.v[CURSOR]=0;
    capturePreset(&cfg.preset[0],&cfg);cfg.preset[0].fields=7;
    cfg.v[CURSOR]=1;cfg.v[FMT]=1;
    REQUIRE(restorePreset(&cfg,0)&&cfg.v[CURSOR]==1&&cfg.v[FMT]==0);
    cfg.preset[0].fields=0;REQUIRE(restorePreset(&cfg,0)&&!cfg.v[CURSOR]);
    puts("S08 ok | full classic and masked presets");
    // Real hidden preview made from the built-in sample.
    inst=GetModuleHandle(NULL);cfg.after=defaultAfter();cfg.after.seconds=12;cfg.after.doubleClick=4;
    REQUIRE(sampleCard());
    ShotCard *card=&cards[0];REQUIRE(card->w&&card->deadline&&card->data->size>33);
    card->over=TRUE;cardSchedule(card);REQUIRE(!card->deadline&&card->remaining>0);
    card->over=FALSE;cardSchedule(card);REQUIRE(card->deadline);
    SendMessageW(card->w,WM_SETFOCUS,0,0);
    REQUIRE(card->focused&&!card->deadline&&card->hot==CARD_COPY);
    SendMessageW(card->w,WM_KEYDOWN,VK_RIGHT,0);REQUIRE(card->hot==CARD_SAVE);
    SendMessageW(card->w,WM_KILLFOCUS,0,0);
    LPARAM xy=MAKELPARAM(card->box[CARD_IMAGE].left+2,card->box[CARD_IMAGE].top+2);
    card->down=CARD_IMAGE;
    SendMessageW(card->w,WM_LBUTTONUP,0,xy);REQUIRE(card->waiting&&!card->pinned);
    SendMessageW(card->w,WM_LBUTTONDBLCLK,0,xy);REQUIRE(!card->waiting&&card->pinned);
    SendMessageW(card->w,WM_TIMER,CARD_CLICK,0);REQUIRE(card->pinned&&card->w);
    dismissCards(TRUE);REQUIRE(!card->w);
    puts("S11 ok | hidden sample, hover, keyboard focus and double-click suppressing single");
    REQUIRE(getItem(SY_REGION)&&getItem(SY_WINDOW)&&getItem(SY_MONITOR)&&getItem(SY_VIDEO)&&getItem(SY_GIF)&&getItem(108));
    puts("S07-12 ok | capture, recording, exit in tray");
    shot.busy=TRUE;shot.ctl=&frame;frame.phase=CROPPED;
    queuedShot=SY_REGION;runItem(window,108);
    REQUIRE(quitAfterSave&&!queuedShot&&IsWindow(window)&&shot.ctl==&frame&&frame.phase==CROPPED);
    shot.busy=quitAfterSave=FALSE;shot.ctl=NULL;shot.decision=NULL;
    puts("S11-14 ok | wait on exit until a pending file is saved");
    rec.panel=CreateWindowW(L"STATIC",L"",0,0,0,1,1,HWND_MESSAGE,NULL,inst,NULL);
    REQUIRE(rec.panel);rec.state=REC_WAIT;pvDiscard();
    REQUIRE(!IsWindow(rec.panel)&&!promptCalls);
    rec.panel=window;rec.state=REC_LIVE;rec.keyEsc=TRUE;reply=IDNO;
    recProc(window,WM_KEYDOWN,VK_ESCAPE,0);
    REQUIRE(promptCalls==1&&rec.state==REC_LIVE&&!rec.cancelled);
    recProc(window,WM_HOTKEY,REC_KEY_ESC,MAKELPARAM(0,VK_ESCAPE));
    REQUIRE(promptCalls==2&&rec.state==REC_LIVE&&!rec.cancelled);
    reply=-1;pvDiscard();REQUIRE(promptCalls==3&&!rec.cancelled&&rec.state==REC_SAVING);
    pvDiscard();REQUIRE(promptCalls==3);
    reply=IDYES;rec.state=REC_LIVE;pvDiscard();
    REQUIRE(promptCalls==4&&rec.state==REC_SAVING&&rec.cancelled);
    rec.panel=NULL;
    puts("S22-04 ok | countdown, local and global Esc, reentry, save in progress, explicit discard");
    DestroyWindow(window);return 0;
}
