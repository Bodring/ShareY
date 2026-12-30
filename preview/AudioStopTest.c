// Local synthetic PCM written through an anonymous pipe. No activation of audio devices.
#define LITE_RECORD_SYNTHETIC 1
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "RecAudio.h"
#define EXPECT(x) do {if(!(x)){printf("Failed line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static int sample(int delay,BOOL repeat){
    HANDLE readEnd=NULL,writeEnd=NULL;
    EXPECT(CreatePipe(&readEnd,&writeEnd,NULL,delay?2048:65536));
    EXPECT(raPrepare(&writeEnd,TRUE,TRUE)&&recAudio&&!writeEnd);
    RecAudio *a=recAudio;
    EXPECT(SetEvent(a->start));
    DWORD pending=0;
    ULONGLONG start=GetTickCount64();
    while(!pending&&GetTickCount64()-start<2000){
        EXPECT(PeekNamedPipe(readEnd,NULL,0,NULL,&pending,NULL));
        Sleep(1);
    }
    EXPECT(pending>0);
    Sleep(72);
    raStop(a);
    LONGLONG requested=raTime(a,InterlockedCompareExchange64(&a->stopTick,0,0))-a->origin;
    if(delay){
        Sleep(delay/2);
        if(repeat)raStop(a);
        Sleep(delay-delay/2);
    }
    DWORD total=0;
    ULONGLONG cutoff=GetTickCount64()+3000;
    while(GetTickCount64()<cutoff){
        if(!PeekNamedPipe(readEnd,NULL,0,NULL,&pending,NULL)){
            EXPECT(GetLastError()==ERROR_BROKEN_PIPE);break;
        }
        if(!pending){Sleep(1);continue;}
        unsigned char data[4096];
        DWORD n=0;
        EXPECT(ReadFile(readEnd,data,min((DWORD)sizeof(data),pending),&n,NULL)&&n>0);
        total+=n;
    }
    EXPECT(WaitForSingleObject(a->thread,1000)==WAIT_OBJECT_0);
    EXPECT(!a->error&&a->delivered);
    EXPECT(raClose()&&!recAudio&&raOccupied==0);
    CloseHandle(readEnd);
    double requestMs=requested/10000.0,sentMs=total*1000.0/(RA_RATE*4.0);
    printf("consumer delay %d ms, repeat %d, stop %.2f ms, sent %.2f ms, delta %.2f ms\n",
        delay,repeat,requestMs,sentMs,sentMs-requestMs);
    EXPECT(total>0&&(total%(RA_STEP*4))==0);
    EXPECT(sentMs<=requestMs&&requestMs-sentMs<10.01);
    return 0;
}
int main(void){
    if(sample(0,FALSE)||sample(280,FALSE)||sample(380,TRUE))return 1;
    HANDLE reader=NULL,writer=NULL;
    EXPECT(CreatePipe(&reader,&writer,NULL,0));
    EXPECT(raPrepare(&writer,TRUE,FALSE)&&raClose()&&!recAudio&&raOccupied==0);
    CloseHandle(reader);
    puts("early close OK");
    return 0;
}
