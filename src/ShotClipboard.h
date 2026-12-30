#pragma once
// All allocations are prepared before opening the clipboard. Acquire our
// final revision after CloseClipboard. Windows synthesizes CF_BITMAP and
// CF_DIBV5 on close, which increments the sequence number. Check the owner
// after sampling so a competing writer can never authorize our clear timer.
static DWORD shotRevision(HWND owner){
    DWORD sequence=GetClipboardSequenceNumber();
    return GetClipboardOwner()==owner?sequence:0;
}
typedef struct {
    BYTE *dst;
    const BYTE *src;
    size_t count,row,stride;
    LONG parts;
    volatile LONG next;
} ShotCopy;
// A DIB is divided by scanline, a contiguous PNG by byte offset.
static void shotCopyBands(ShotCopy *job){
    for(;;){
        LONG n=InterlockedIncrement(&job->next);
        if(n>job->parts)return;
        size_t first=job->count*(n-1)/job->parts,end=job->count*n/job->parts;
        if(!job->row)CopyMemory(job->dst+first,job->src+first,end-first);
        else for(size_t y=first;y<end;y++)
            CopyMemory(job->dst+(job->count-1-y)*job->row,job->src+y*job->stride,job->row);
    }
}
static void CALLBACK shotCopyWork(PTP_CALLBACK_INSTANCE instance,void *context,PTP_WORK work){
    (void)instance;(void)work;
    shotCopyBands((ShotCopy*)context);
}
static void shotCopy(void *dst,const void *src,size_t count,size_t row,size_t stride){
    int lanes=1;
    size_t bytes=row?count*row:count;
    if((!row||count>=256)&&bytes>=8000000){
        SYSTEM_INFO system;GetSystemInfo(&system);
        lanes=system.dwNumberOfProcessors>=8&&bytes>=64*1024*1024?4:system.dwNumberOfProcessors>=4?2:1;
    }
    ShotCopy job={(BYTE*)dst,(const BYTE*)src,count,row,stride,1,0};
    PTP_WORK work=lanes>1?CreateThreadpoolWork(shotCopyWork,&job,NULL):NULL;
    if(work){
        job.parts=lanes*2;
        for(int i=1;i<lanes;i++)SubmitThreadpoolWork(work);
    }
    // A busy pool cannot strand a band: the caller claims pending work.
    // Join running copies before unlocking the DIB or releasing a mapping.
    shotCopyBands(&job);
    if(work){
        WaitForThreadpoolWorkCallbacks(work,TRUE);
        CloseThreadpoolWork(work);
    }
}
static HGLOBAL shotBytes(const void *bytes,DWORD count){
    HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,count);
    void *dest=h?GlobalLock(h):NULL;
    if(!dest){if(h)GlobalFree(h);return NULL;}
    shotCopy(dest,bytes,count,0,0);GlobalUnlock(h);return h;
}
static HGLOBAL shotDib(int width,int height){
    if(width<=0||height<=0||(UINT64)width*height>67108864)return NULL;
    DWORD bytes=width*height*4;
    HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,sizeof(BITMAPINFOHEADER)+bytes);
    BITMAPINFOHEADER *info=h?(BITMAPINFOHEADER*)GlobalLock(h):NULL;
    if(!info){if(h)GlobalFree(h);return NULL;}
    ZeroMemory(info,sizeof(*info));info->biSize=sizeof(*info);
    info->biWidth=width;info->biHeight=-height;info->biPlanes=1;
    info->biBitCount=32;info->biSizeImage=bytes;
    GlobalUnlock(h);return h;
}
// Win32 may refuse to synthesize CF_BITMAP for a top-down CF_DIB. Keep
// internal surfaces top-down and reverse the rows only at the OLE boundary.
static void fillClipboardDib(BITMAPINFOHEADER *dest,const BYTE *src,int stride){
    int h=-dest->biHeight;
    dest->biHeight=h;
    shotCopy(dest+1,src,h,dest->biWidth*4,stride);
}
// Takes ownership of dib. PNG carries transparency, CF_DIB supports older apps.
// Bit 32 denotes success even if the station does not expose a sequence number.
static UINT64 putShot(HWND owner,const void *bytes,DWORD size,HGLOBAL dib){
    UINT format=RegisterClipboardFormatW(L"PNG");
    HGLOBAL png=format&&bytes&&size?shotBytes(bytes,size):NULL;
    UINT64 result=0;
    if(png&&dib&&owner){
        for(int attempt=0;attempt<6;attempt++){
            if(!OpenClipboard(owner)){if(attempt<5)Sleep(10);continue;}
            if(EmptyClipboard()){
                if(SetClipboardData(format,png))png=NULL;
                if(SetClipboardData(CF_DIB,dib))dib=NULL;
                if(!png||!dib)result=0x100000000ull;
            }
            CloseClipboard();
            if(result)result|=shotRevision(owner);
            break;
        }
    }
    if(png)GlobalFree(png);
    if(dib)GlobalFree(dib);
    return result;
}
static inline UINT64 copyShotPixels(HWND owner,const void *png,DWORD size,const BYTE *pixels,int width,int height,int stride){
    if(!pixels||width<=0||width>67108864||stride<width*4)return 0;
    HGLOBAL dib=shotDib(width,height);
    if(!dib)return 0;
    BITMAPINFOHEADER *dest=(BITMAPINFOHEADER*)GlobalLock(dib);
    if(!dest){GlobalFree(dib);return 0;}
    fillClipboardDib(dest,pixels,stride);
    GlobalUnlock(dib);
    return putShot(owner,png,size,dib);
}
