#pragma once
#include "ShotClipboard.h"

// CF_HDROP retains the original, even for long recordings. Small animations
// additionally support clients that only accept an encoded GIF. Each format
// transferred to Windows needs its own independently owned HGLOBAL.
static UINT64 copyRecordedGif(HWND owner,LPCWSTR path,DWORD expected){
    if(!owner||!path||!*path||GetClipboardSequenceNumber()!=expected)return 0;
    size_t count=wcsnlen(path,MAX_PATH);
    if(count>=MAX_PATH)return 0;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,NULL);
    if(file==INVALID_HANDLE_VALUE)return 0;
    BY_HANDLE_FILE_INFORMATION info;
    HGLOBAL drop=NULL,gif=NULL,mime=NULL;
    UINT gifFormat=0,mimeFormat=0;
    UINT64 result=0;
    if(GetFileType(file)!=FILE_TYPE_DISK||!GetFileInformationByHandle(file,&info)||
        (info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||
        (!info.nFileSizeHigh&&info.nFileSizeLow<26))goto done;

    drop=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(DROPFILES)+(count+2)*sizeof(WCHAR));
    DROPFILES *list=drop?(DROPFILES*)GlobalLock(drop):NULL;
    if(!list)goto done;
    list->pFiles=sizeof(*list);list->fWide=TRUE;
    CopyMemory(list+1,path,count*sizeof(WCHAR));
    GlobalUnlock(drop);

    DWORD size=info.nFileSizeLow;
    if(!info.nFileSizeHigh&&size<=16*1024*1024){
        gifFormat=RegisterClipboardFormatW(L"GIF");
        mimeFormat=RegisterClipboardFormatW(L"image/gif");
        gif=gifFormat?GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,size):NULL;
        BYTE *p=gif?(BYTE*)GlobalLock(gif):NULL;
        if(p){
            DWORD got=0;
            BOOL valid=ReadFile(file,p,size,&got,NULL)&&got==size&&
                (!memcmp(p,"GIF89a",6)||!memcmp(p,"GIF87a",6))&&p[size-1]==0x3b;
            if(valid&&mimeFormat)mime=shotBytes(p,size);
            GlobalUnlock(gif);
            if(!valid){GlobalFree(gif);gif=NULL;}
        }else if(gif){GlobalFree(gif);gif=NULL;}
    }
    for(int attempt=0;attempt<6;attempt++){
        if(!OpenClipboard(owner)){if(attempt<5)Sleep(10);continue;}
        if(GetClipboardSequenceNumber()==expected&&EmptyClipboard()&&SetClipboardData(CF_HDROP,drop)){
            drop=NULL;result=0x100000000ull;
            if(gif&&SetClipboardData(gifFormat,gif))gif=NULL;
            if(mime&&SetClipboardData(mimeFormat,mime))mime=NULL;
        }
        CloseClipboard();
        if(result)result|=shotRevision(owner);
        break;
    }
done:
    if(drop)GlobalFree(drop);
    if(gif)GlobalFree(gif);
    if(mime)GlobalFree(mime);
    CloseHandle(file);
    return result;
}
