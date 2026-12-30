#pragma once
#include "ShotClipboard.h"
// The tray owns the clipboard. Publish the final DIB synchronously before
// dismissing the overlay. The worker supplies PNG through a private section.
// WM_RENDERFORMAT can arrive before the worker's notification, so never wait
// for a message here. The worker sets pngReady before sending anything.
static struct {UINT format;DWORD revision;HGLOBAL pending;BOOL waiting;} earlyClip;
static void forgetEarlyClip(void){
    if(earlyClip.pending)GlobalFree(earlyClip.pending);
    ZeroMemory(&earlyClip,sizeof(earlyClip));
}
static BOOL armShotClear(DWORD revision);
static void refreshShotRevision(DWORD before,DWORD after);
typedef struct {const DWORD *pixels;int width,height,stride;BOOL mapped;} FinalPixels;
typedef struct {FinalPixels image;HBITMAP dib;HANDLE section;} StagedCrop;
static inline void releaseStaged(StagedCrop *p){
    if(p->dib)DeleteObject(p->dib);
    if(p->section)CloseHandle(p->section);
    *p=(StagedCrop){0};
}
// A missing flattened mapping must never fall back to the original desktop.
// That could leak pixels behind a mask, blur or cover.
static BOOL finalPixels(Session *s,FinalPixels *result){
    if(!shot.haveFrame||s->w<1||s->h<1||s->x<0||s->y<0||s->x>s->width-s->w||s->y>s->height-s->h)return FALSE;
    BOOL dense=(s->afterOptions&AF_LOGICAL)||((s->afterOptions&AF_DENSE_READY)&&s->percent>100);
    if(!dense&&s->percent!=100)return FALSE;
    if(s->output){
        HANDLE copy=NULL;
        int w=dense?s->denseWidth:s->w,h=dense?s->denseHeight:s->h;
        if(w<1||h<1||(UINT64)w*h>67108864||!worker||
           !DuplicateHandle(worker,(HANDLE)(INT_PTR)s->output,GetCurrentProcess(),&copy,FILE_MAP_READ,FALSE,0))return FALSE;
        *result=(FinalPixels){MapViewOfFile(copy,FILE_MAP_READ,0,0,(SIZE_T)w*h*4),w,h,w,TRUE};
        CloseHandle(copy);return result->pixels!=NULL;
    }
    if(dense||s->masked||(s->afterOptions&AF_COMPOSITED)||!shot.bgra)return FALSE;
    *result=(FinalPixels){(const DWORD*)shot.bgra+(size_t)s->y*s->width+s->x,s->w,s->h,s->width,FALSE};
    return TRUE;
}
static void releaseFinal(FinalPixels *p){if(p->mapped)UnmapViewOfFile(p->pixels);}
static void announcePrepared(Session *s,const FinalPixels *prepared){
    if(s->phase==CANCELLED||testing||!trayWnd||!cfg.v[COPY]||s->cmd!=SY_REGION||renderSource||inProject()||
       (s->afterOptions&AF_TEXT_ONLY))return;
    UINT format=RegisterClipboardFormatW(L"PNG");
    FinalPixels image;
    if(!format)return;
    if(prepared){
        // Borrow the completed DIB until the last reader joins. Never
        // consult the desktop if its geometry or publication changed.
        if(!s->output||!(s->afterOptions&AF_COMPOSITED)||s->percent!=100||
           !prepared->pixels||prepared->mapped||prepared->width!=s->w||
           prepared->height!=s->h||prepared->stride!=s->w)return;
        image=*prepared;
    }else if(!finalPixels(s,&image))return;
    HGLOBAL dib=shotDib(image.width,image.height);
    BITMAPINFOHEADER *dest=dib?GlobalLock(dib):NULL;
    if(!dest){releaseFinal(&image);if(dib)GlobalFree(dib);return;}
    if(shot.pngEvent&&ResetEvent(shot.pngEvent))s->pngEvent=(INT64)(INT_PTR)shot.pngEvent;
    // Both processes can read the immutable frame. Let the encoder start
    // while copying the DIB, but keep clipboard ownership on the tray.
    // A completed 1:1 edit has its own local view even if NativeResult
    // closes the worker handle. Keep visual cards and nested crops serial.
    BOOL ready=!s->output||(s->percent==100&&(s->afterOptions&AF_COMPOSITED)&&
        !(s->afterOptions&(AF_LOGICAL|AF_DENSE_READY|AF_DENSE_REQUEST)));
    BOOL card=(s->afterOptions&AF_DRAFT)||((s->afterOptions&AF_PREVIEW)&&!(s->afterOptions&AF_CLIP_PNG));
    if(s->canOverlap==1&&s->pngEvent&&shot.decision&&shot.dibReady&&
       ready&&!s->reserved&&!card&&
       (UINT64)image.width*image.height>=1000000&&ResetEvent(shot.dibReady)){
        s->dibSignal=(INT64)(INT_PTR)shot.dibReady;
        InterlockedExchange(&s->phase,CROPPED);
        SetEvent(shot.decision);
    }
    fillClipboardDib(dest,(const BYTE*)image.pixels,image.stride*4);
    releaseFinal(&image);
    GlobalUnlock(dib);
    if(OpenClipboard(trayWnd)){
        if(EmptyClipboard()&&SetClipboardData(CF_DIB,dib)){
            dib=NULL;
            forgetEarlyClip();
            SetClipboardData(format,NULL);
            earlyClip.format=format;earlyClip.waiting=TRUE;
            s->afterOptions|=AF_EARLY_DIB;
        }
        CloseClipboard();
        if(!dib){
            earlyClip.revision=shotRevision(trayWnd);
            if(earlyClip.revision)armShotClear(earlyClip.revision);
            else forgetEarlyClip();
        }
    }
    if(dib)GlobalFree(dib);
    if(s->dibSignal)SetEvent(shot.dibReady);
}
static inline void announceCrop(Session *s){announcePrepared(s,NULL);}
static void takeEarlyPng(BOOL wait){
    Session *s=shot.ctl;
    if(!earlyClip.waiting||!s||!worker||!(s->afterOptions&AF_EARLY_DIB))return;
    ULONGLONG until=GetTickCount64()+3000;
    while(!InterlockedCompareExchange(&s->pngReady,0,0)){
        if(!wait||GetTickCount64()>=until)return;
        // A browser may request PNG before the encoder has returned. Wake as
        // soon as the worker publishes the mapping, even while SendMessage
        // is blocked. Recheck the flag periodically for older workers.
        if(s->pngEvent&&shot.pngEvent){
            HANDLE handles[]={shot.pngEvent,worker};
            DWORD result=WaitForMultipleObjects(2,handles,FALSE,32);
            if(result!=WAIT_OBJECT_0&&result!=WAIT_TIMEOUT)return;
        }else if(WaitForSingleObject(worker,2)!=WAIT_TIMEOUT)return;
    }
    earlyClip.waiting=FALSE;
    DWORD bytes=s->earlyLength;
    HANDLE section=NULL;
    if(s->pngReady!=1||bytes<33||bytes>256u*1024*1024||
       !DuplicateHandle(worker,(HANDLE)(INT_PTR)s->earlySection,GetCurrentProcess(),&section,FILE_MAP_READ,FALSE,0))return;
    const BYTE *data=MapViewOfFile(section,FILE_MAP_READ,0,0,bytes);
    CloseHandle(section);
    if(data){
        if(!memcmp(data,"\x89PNG\r\n\x1a\n",8))earlyClip.pending=shotBytes(data,bytes);
        UnmapViewOfFile(data);
    }
}
static void renderEarlyClip(BOOL requested){
    if(!earlyClip.format)return;
    takeEarlyPng(requested);
    if(!earlyClip.pending)return;
    if(!requested&&!OpenClipboard(trayWnd))return;
    // A different copy, even from another ShareY card, wins.
    BOOL written=shotRevision(trayWnd)==earlyClip.revision&&earlyClip.revision&&
                 SetClipboardData(earlyClip.format,earlyClip.pending)!=NULL;
    if(written)earlyClip.pending=NULL;
    if(!requested)CloseClipboard();
    if(written)refreshShotRevision(earlyClip.revision,shotRevision(trayWnd));
    forgetEarlyClip();
}
