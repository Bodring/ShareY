// Pure simulation, no window, real timer, process, file capture or recording.
#define UNICODE
#include <windows.h>
#include <strsafe.h>
#include <assert.h>
#include <stdio.h>
enum { PV_TIMER=0x47F1, REC_LIVE=2, PV_RECORD=7, PV_DONE=4 };
static int pvNotify=1,pvRecLive,pvPending,pvChooseInk,pvOnceQuick,queuedShot,delayedAction;
static struct { int busy; } shot;
static struct { HWND hwnd; } colorPick;
static struct { int panel,state,paused,pausing,gif,countdown; RECT area; } rec;
static HWND trayWnd=(HWND)1;
static int timers,kills,armed,events,done,updates;
static unsigned long long now;
static BOOL recordActive(void){return rec.panel;}
static int canRepeat(void){return 1;}
static unsigned long long recTime(void){return now;}
static void arm(HWND w,int id,int wait,void *unused){
    assert(w==trayWnd && id==PV_TIMER && wait==180 && !unused);timers++; armed=1;
}
static void kill(HWND w,int id){assert(w==trayWnd && id==PV_TIMER);kills++; armed=0;}
#define SetTimer arm
#define KillTimer kill
static int previous=-2,second=-1;
static WCHAR last[100];
static void pvEmit(int kind,int a,int b,LPCWSTR text){
    if(kind==PV_DONE){done++;assert(a==1&&!b&&!*text);return;}
    assert(kind==PV_RECORD);
    events++;
    if(a!=previous || b!=second || wcscmp(last,text)){
        printf("state %d %d %ls\n",a,b,text);updates++;
        previous=a;second=b;wcscpy_s(last,100,text);
    }
}
#include "tick.inc"
int main(void){
    for(int i=0;i<1000;i++)commandTail();
    assert(!armed && !events && !done && !timers && !kills);
    fprintf(stderr,"idle commands=1000 timer starts=%d kills=%d\n",timers,kills);
    shot.busy=1;pvPending=pvOnceQuick=1;commandTail();assert(armed&&!done);
    for(int i=0;i<10;i++)pvTick();
    shot.busy=0;queuedShot=1;pvTick();assert(armed&&!done);
    queuedShot=0;delayedAction=1;pvTick();assert(armed&&!done);
    delayedAction=0;colorPick.hwnd=trayWnd;pvTick();assert(armed&&!done);
    colorPick.hwnd=NULL;pvTick();assert(!armed&&done==1&&!pvOnceQuick&&!pvChooseInk);
    rec.panel=1;rec.state=2;rec.area=(RECT){10,20,1930,1100};pvPending=1;
    commandTail();assert(armed && previous==2);
    for(int i=1;i<=333;i++){now=i*180;pvTick();}
    fprintf(stderr,"live 60s events=%d distinct=%d\n",events,updates);
    assert(updates==60 && events==60);
    rec.pausing=rec.paused=1;commandTail();assert(previous==26);
    rec.pausing=0;pvTick();assert(previous==10);
    int n=events;
    for(int i=0;i<333;i++)pvTick();
    fprintf(stderr,"paused 60s additional events=%d\n",events-n);
    assert(events==n);
    rec.paused=0;commandTail();assert(previous==2);
    rec.state=3;pvTick();assert(previous==3);
    rec.panel=0;pvTick();assert(previous==-1&&!armed&&done==2);
    rec.panel=1;rec.state=0;pvRefresh();pvTick();assert(previous==0);
    rec.area.right+=1;pvTick();assert(!wcscmp(last,L"0,1921,1080,0"));
    rec.area.bottom+=1;pvTick();assert(!wcscmp(last,L"0,1921,1081,0"));
    rec.gif=1;pvTick();assert(!wcscmp(last,L"1,1921,1081,0"));
    rec.state=1;rec.countdown=3;pvTick();assert(previous==1);
    rec.countdown=2;pvTick();assert(!wcscmp(last,L"1,1921,1081,2"));
    rec.panel=0;pvTick();assert(previous==-1&&!armed&&done==2);
    rec.panel=1;pvRefresh();pvTick();assert(previous==1);
    rec.panel=0;pvTick();assert(previous==-1&&!armed);
    return 0;
}
