#pragma once
#include "OcrWords.h"
enum { OCR_POLL=6870 };
static struct { HANDLE process; ULONGLONG started; } latestOcr;

// Prefer this session, even with history disabled. A deleted session file
// must never silently select a different image from the persisted list.
static BOOL ocrSource(WCHAR path[MAX_PATH]){
    if(*latestShot){
        if(FAILED(StringCchCopyW(path,MAX_PATH,latestShot)))return FALSE;
    }else{
        WCHAR index[MAX_PATH],lines[4096];
        if(!cfg.v[HISTORY_ON]||FAILED(StringCchPrintfW(index,MAX_PATH,L"%s\\recent-files.txt",dataDir)))return FALSE;
        HANDLE file=CreateFileW(index,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,
                                FILE_FLAG_OPEN_REPARSE_POINT,NULL);
        if(file==INVALID_HANDLE_VALUE)return FALSE;
        LARGE_INTEGER size;DWORD read=0;
        BOOL ok=GetFileSizeEx(file,&size)&&size.QuadPart>0&&size.QuadPart<=(LONGLONG)sizeof(lines)&&
            !(size.LowPart&1)&&ReadFile(file,lines,size.LowPart,&read,NULL)&&read==size.LowPart;
        CloseHandle(file);
        if(!ok)return FALSE;
        DWORD first=lines[0]==0xfeff,end=first;
        // Recordings share the gallery index, but are never OCR inputs.
        while(first<read/sizeof(WCHAR)){
            end=first;
            while(end<read/sizeof(WCHAR)&&lines[end]!=L'\r'&&lines[end]!=L'\n'){
                if(!lines[end]||end-first>=MAX_PATH-1)return FALSE;
                end++;
            }
            if(end==first)return FALSE;
            CopyMemory(path,lines+first,(end-first)*sizeof(WCHAR));path[end-first]=0;
            if(alKind(path)==1)break;
            first=end;
            while(first<read/sizeof(WCHAR)&&(lines[first]==L'\r'||lines[first]==L'\n'))first++;
        }
        if(first>=read/sizeof(WCHAR))return FALSE;
    }
    LPCWSTR ext=PathFindExtensionW(path);
    return (!lstrcmpiW(ext,L".png")||!lstrcmpiW(ext,L".jpg")||!lstrcmpiW(ext,L".jpeg"))&&alSafeFile(path);
}
static void stopLatestOcr(HWND w){
    if(!latestOcr.process)return;
    KillTimer(w,OCR_POLL);
    if(WaitForSingleObject(latestOcr.process,0)==WAIT_TIMEOUT)TerminateProcess(latestOcr.process,OCR_TIMEOUT);
    CloseHandle(latestOcr.process);latestOcr.process=NULL;
}
static void pollLatestOcr(HWND w){
    if(!latestOcr.process)return;
    DWORD code=OCR_TIMEOUT;
    if(WaitForSingleObject(latestOcr.process,0)==WAIT_TIMEOUT){
        if(GetTickCount64()-latestOcr.started<65000)return;
    }else if(!GetExitCodeProcess(latestOcr.process,&code))code=OCR_FAILED;
    stopLatestOcr(w);
    if(!code){playCaptureSound();feedback(noticeWord(NT_TEXT),NULL,-1,FALSE);}
    else report(w,ocrLabel(currentLanguage,code>=OCR_EMPTY&&code<=OCR_CHANGED?code:OCR_FAILED));
}
static BOOL recognizeShot(ShotData *p,DWORD sequence){
    if(latestOcr.process)return FALSE;
    AlJob job={0};
    if(!alStartJob(&job,L"--ocr-pixels"))return FALSE;
    OcrPixels request={.offset=(DWORD)(p->png-p->view),.bytes=p->size,.sequence=sequence};
    DWORD n=0;
    if(!DuplicateHandle(GetCurrentProcess(),p->section,job.process,&request.section,FILE_MAP_READ,FALSE,0)||
       !WriteFile(job.send,&request,sizeof(request),&n,NULL)||n!=sizeof(request)||
       !SetTimer(trayWnd,OCR_POLL,40,NULL)){
        alShutdownJob(&job);return FALSE;
    }
    latestOcr.started=GetTickCount64();latestOcr.process=job.process;
    job.process=NULL;alShutdownJob(&job);return TRUE;
}
static void startFileOcr(HWND w,LPCWSTR path){
    if(latestOcr.process){report(w,ocrLabel(currentLanguage,OCR_BUSY));return;}
    OcrRequest request={.language=currentLanguage,.sequence=GetClipboardSequenceNumber()};
    if(!path||alKind(path)!=1||!alSafeFile(path)||FAILED(StringCchCopyW(request.path,MAX_PATH,path))){
        report(w,ocrLabel(currentLanguage,OCR_NO_FILE));return;
    }
    latestOcr.started=GetTickCount64();
    latestOcr.process=alStartOcr(&request,FALSE);
    if(!latestOcr.process||!SetTimer(w,OCR_POLL,40,NULL)){
        stopLatestOcr(w);report(w,ocrLabel(currentLanguage,OCR_FAILED));
    }
}
static void startLatestOcr(HWND w){
    WCHAR path[MAX_PATH];
    if(!ocrSource(path)){report(w,ocrLabel(currentLanguage,OCR_NO_FILE));return;}
    startFileOcr(w,path);
}
