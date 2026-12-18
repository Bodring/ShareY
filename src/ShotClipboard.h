#pragma once
// All allocations are prepared before opening the clipboard. Acquire our
// final revision after CloseClipboard. Windows synthesizes CF_BITMAP and
// CF_DIBV5 on close, which increments the sequence number. Check the owner
// after sampling so a competing writer can never authorize our clear timer.
static DWORD shotRevision(HWND owner){
    DWORD sequence=GetClipboardSequenceNumber();
    return GetClipboardOwner()==owner?sequence:0;
}
static HGLOBAL shotBytes(const void *bytes,DWORD count){
    HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,count);
    void *dest=h?GlobalLock(h):NULL;
    if(!dest){if(h)GlobalFree(h);return NULL;}
    CopyMemory(dest,bytes,count);GlobalUnlock(h);return h;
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
    for(int y=0;y<h;y++)
        CopyMemory((BYTE*)(dest+1)+(size_t)(h-1-y)*dest->biWidth*4,src+(size_t)y*stride,dest->biWidth*4);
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
