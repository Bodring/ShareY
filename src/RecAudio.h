#pragma once
// The encoder reads one stereo PCM stream. The two capture clients run on
// the same MTA thread and share a clock, including silent loopback intervals.
#include <mmdeviceapi.h>
#include <audioclient.h>
enum { RA_RATE=48000, RA_STEP=480, RA_RING=24000 };
typedef struct {
    IAudioClient *client;
    IAudioCaptureClient *capture;
    WAVEFORMATEX *format;
    BOOL floating;
} RecDevice;
typedef struct {
    HANDLE thread,ready,start,stop,pipe;
    HMODULE module;
    BOOL mic,sound;
    LONG error,owners,delivered;
    LONGLONG origin,frequency,stopTick;
    float samples[RA_RING][2];
} RecAudio;
static RecAudio *recAudio;
// One slot per process, including a driver still unwinding after a timeout.
// The UI and the worker each keep a reference until their last use.
static volatile LONG raOccupied;
static void raRelease(RecAudio *a){
    if(InterlockedDecrement(&a->owners))return;
    if(a->thread)CloseHandle(a->thread);
    if(a->pipe)CloseHandle(a->pipe);
    if(a->ready)CloseHandle(a->ready);
    if(a->start)CloseHandle(a->start);
    if(a->stop)CloseHandle(a->stop);
    // The last owner may outlive the window after a driver timeout.
    SecureZeroMemory(a->samples,sizeof(a->samples));
    free(a);
    InterlockedExchange(&raOccupied,0);
}
static LONGLONG raTime(RecAudio *a,LONGLONG ticks){
    return ticks/a->frequency*10000000+(ticks%a->frequency)*10000000/a->frequency;
}
static LONGLONG raClock(RecAudio *a){
    LARGE_INTEGER t;QueryPerformanceCounter(&t);
    return raTime(a,t.QuadPart);
}
static void raStop(RecAudio *a){
    // A congested encoder can hold the worker inside WriteFile. Keep the first
    // requested stop time, rather than extending PCM to when the pipe drains.
    LARGE_INTEGER t;QueryPerformanceCounter(&t);
    InterlockedCompareExchange64(&a->stopTick,t.QuadPart,0);
    SetEvent(a->stop);
}
static LONGLONG raSamples(LONGLONG ticks){
    return ticks/10000000*RA_RATE+ticks%10000000*RA_RATE/10000000;
}
#ifndef LITE_RECORD_SYNTHETIC
static BOOL raOpen(IMMDeviceEnumerator *devices,RecDevice *d,BOOL output){
    static const GUID client={0x1cb9ad4c,0xdbfa,0x4c32,{0xb1,0x78,0xc2,0xf5,0x68,0xa7,0x03,0xb2}};
    static const GUID capture={0xc8adbd64,0xe71e,0x48a0,{0xa4,0xde,0x18,0x5c,0x39,0x5c,0xd3,0x17}};
    IMMDevice *endpoint=NULL;
    if(FAILED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(devices,output?eRender:eCapture,eConsole,&endpoint)))return FALSE;
    HRESULT hr=IMMDevice_Activate(endpoint,&client,CLSCTX_INPROC_SERVER,NULL,(void**)&d->client);
    IMMDevice_Release(endpoint);
    if(FAILED(hr)||FAILED(IAudioClient_GetMixFormat(d->client,&d->format)))return FALSE;
    WAVEFORMATEX *f=d->format;
    DWORD type=f->wFormatTag;
    if(type==WAVE_FORMAT_EXTENSIBLE&&f->cbSize>=22)type=((WAVEFORMATEXTENSIBLE*)f)->SubFormat.Data1;
    d->floating=type==WAVE_FORMAT_IEEE_FLOAT&&f->wBitsPerSample==32;
    if((!d->floating&&(type!=WAVE_FORMAT_PCM||f->wBitsPerSample!=16))||!f->nChannels||
       f->nBlockAlign!=f->nChannels*(d->floating?4:2)||f->nSamplesPerSec<8000||f->nSamplesPerSec>384000)return FALSE;
    return SUCCEEDED(IAudioClient_Initialize(d->client,AUDCLNT_SHAREMODE_SHARED,output?AUDCLNT_STREAMFLAGS_LOOPBACK:0,
        2000000,0,f,NULL))&&SUCCEEDED(IAudioClient_GetService(d->client,&capture,(void**)&d->capture));
}
static BOOL raRead(RecAudio *a,RecDevice *d,LONGLONG sent){
    WAVEFORMATEX *f=d->format;
    for(int packet=0;packet<64;packet++){
        UINT32 frames=0;DWORD flags=0;UINT64 time=0;BYTE *data=NULL;
        HRESULT hr=IAudioCaptureClient_GetBuffer(d->capture,&data,&frames,&flags,NULL,&time);
        if(hr==AUDCLNT_S_BUFFER_EMPTY)return TRUE;
        if(FAILED(hr))return FALSE;
        if(frames>f->nSamplesPerSec||(!data&&frames&&!(flags&AUDCLNT_BUFFERFLAGS_SILENT))){
            IAudioCaptureClient_ReleaseBuffer(d->capture,frames);
            return FALSE;
        }
        if(!(flags&AUDCLNT_BUFFERFLAGS_SILENT)){
            int n=MulDiv(frames,RA_RATE,f->nSamplesPerSec);
            LONGLONG first=(flags&AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR)||time>INT64_MAX?
                raSamples(raClock(a)-a->origin)-n:raSamples((LONGLONG)time-a->origin);
            for(int i=0;i<n;i++){
                LONGLONG index=first+i;if(index<sent||index>=sent+RA_RING)continue;
                BYTE *sample=data+(size_t)((UINT64)i*frames/n)*f->nBlockAlign;
                for(int c=0;c<2;c++){
                    int ch=f->nChannels==1?0:c;
                    a->samples[index%RA_RING][c]+=d->floating?((float*)sample)[ch]:((short*)sample)[ch]/32768.f;
                }
            }
        }
        if(FAILED(IAudioCaptureClient_ReleaseBuffer(d->capture,frames)))return FALSE;
    }
    return TRUE;
}
#endif
static DWORD WINAPI raRun(void *value){
    RecAudio *a=value;LARGE_INTEGER hz;QueryPerformanceFrequency(&hz);a->frequency=hz.QuadPart;
    short pcm[RA_STEP*2];
    HMODULE module=a->module;
#ifndef LITE_RECORD_SYNTHETIC
    static const GUID cls={0xbcde0395,0xe52f,0x467c,{0x8e,0x3d,0xc4,0x57,0x92,0x91,0x69,0x2e}};
    static const GUID iid={0xa95664d2,0x9614,0x4f35,{0xa7,0x46,0xde,0x8d,0xb6,0x36,0x17,0xe6}};
    IMMDeviceEnumerator *devices=NULL;RecDevice inputs[2]={0};
    HRESULT init=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    if(FAILED(init)||FAILED(CoCreateInstance(&cls,NULL,CLSCTX_INPROC_SERVER,&iid,(void**)&devices))||
       (a->mic&&!raOpen(devices,inputs,FALSE))||(a->sound&&!raOpen(devices,inputs+1,TRUE))){
        InterlockedExchange(&a->error,1);SetEvent(a->ready);goto finish;
    }
#endif
    SetEvent(a->ready);
    HANDLE events[]={a->stop,a->start};
    DWORD signal=WaitForMultipleObjects(2,events,FALSE,10000);
    if(signal==WAIT_OBJECT_0)goto finish;
    if(signal!=WAIT_OBJECT_0+1)goto failed;
    a->origin=raClock(a);
#ifndef LITE_RECORD_SYNTHETIC
    for(int i=0;i<2;i++)if(inputs[i].client&&FAILED(IAudioClient_Start(inputs[i].client)))goto failed;
#endif
    LONGLONG sent=0;
    for(;;){
        BOOL stopping=WaitForSingleObject(a->stop,4)==WAIT_OBJECT_0;
#ifndef LITE_RECORD_SYNTHETIC
        for(int i=0;i<2;i++)if(inputs[i].client&&!raRead(a,inputs+i,sent))goto failed;
#endif
        LONGLONG now=raClock(a);
        LONGLONG cutoff=InterlockedCompareExchange64(&a->stopTick,0,0);
        if(cutoff){now=raTime(a,cutoff);stopping=TRUE;}
        LONGLONG target=raSamples(now-a->origin)-(stopping?0:RA_STEP*6);
        while(sent+RA_STEP<=target){
            for(int i=0;i<RA_STEP;i++){
                float *pair=a->samples[(sent+i)%RA_RING];
#ifdef LITE_RECORD_SYNTHETIC
                double t=(sent+i)*6.283185307179586/RA_RATE;
                pair[0]=pair[1]=(float)((a->mic?sin(440*t)*.5:0)+(a->sound?sin(880*t)*.5:0));
#endif
                for(int c=0;c<2;c++){
                    float v=pair[c]*(a->mic&&a->sound?.5f:1.f);
                    pcm[2*i+c]=isfinite(v)?(short)(max(-1.f,min(1.f,v))*32767):0;pair[c]=0;
                }
            }
            DWORD wrote;
            if(!WriteFile(a->pipe,pcm,sizeof(pcm),&wrote,NULL)||wrote!=sizeof(pcm))goto failed;
            sent+=RA_STEP;
        }
        if(stopping){InterlockedExchange(&a->delivered,1);break;}
    }
    goto finish;
failed:
    InterlockedExchange(&a->error,1);
finish:
    SecureZeroMemory(pcm,sizeof(pcm));
    // Send EOF before waiting for the audio clients to close.
    CloseHandle(a->pipe);a->pipe=NULL;
#ifndef LITE_RECORD_SYNTHETIC
    for(int i=0;i<2;i++){
        RecDevice *d=inputs+i;
        if(d->client)IAudioClient_Stop(d->client);
        if(d->capture)IAudioCaptureClient_Release(d->capture);
        if(d->client)IAudioClient_Release(d->client);
        CoTaskMemFree(d->format);
    }
    if(devices)IMMDeviceEnumerator_Release(devices);
    if(SUCCEEDED(init))CoUninitialize();
#endif
    raRelease(a);
    if(module)FreeLibraryAndExitThread(module,0);
    return 0;
}
static BOOL raClose(void){
    RecAudio *a=recAudio;if(!a)return TRUE;
    recAudio=NULL;
    if(a->stop)raStop(a);
    BOOL finished=TRUE;
    if(a->thread){
        DWORD result=WaitForSingleObject(a->thread,1500);
        if(result==WAIT_TIMEOUT){
            CancelSynchronousIo(a->thread);
            result=WaitForSingleObject(a->thread,250);
        }
        finished=result==WAIT_OBJECT_0;
    }
    // A slow device release after the last successful PCM write must not
    // invalidate a video that the encoder has already closed successfully.
    BOOL ok=finished?!a->error:InterlockedCompareExchange(&a->delivered,0,0)!=0;
    raRelease(a);return ok;
}
static BOOL raPrepare(HANDLE *pipe,BOOL mic,BOOL sound){
    if(InterlockedCompareExchange(&raOccupied,1,0))return FALSE;
    RecAudio *a=recAudio=calloc(1,sizeof(*a));
    if(!a){InterlockedExchange(&raOccupied,0);return FALSE;}
    a->owners=1;
    a->pipe=*pipe;*pipe=NULL;a->mic=mic;a->sound=sound;
    a->start=CreateEventW(NULL,TRUE,FALSE,NULL);a->stop=CreateEventW(NULL,TRUE,FALSE,NULL);
    a->ready=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(a->ready&&a->start&&a->stop){
        // Keep the Preview DLL loaded even when a timed-out worker outlives
        // the UI. The classic executable does not require a module reference.
        LPCWSTR address=(LPCWSTR)(UINT_PTR)raRun;
        HMODULE owner=NULL;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               address,&owner))return FALSE;
        if(owner!=GetModuleHandleW(NULL)&&!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,address,&a->module))
            return FALSE;
        InterlockedIncrement(&a->owners);
        a->thread=CreateThread(NULL,0,raRun,a,0,NULL);
        if(!a->thread){
            if(a->module)FreeLibrary(a->module);
            raRelease(a);
        }
    }
    return a->thread&&WaitForSingleObject(a->ready,5000)==WAIT_OBJECT_0&&!a->error;
}
