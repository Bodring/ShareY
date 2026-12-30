#pragma once
// Private, fixed-size UTF-16 messages. Only the two pipe handles and the
// preferred OCR language appear on the command line.
typedef struct { int limit; WCHAR path[MAX_PATH],value[MAX_PATH]; } AlRequest;
typedef struct {
    WCHAR path[MAX_PATH];
    DWORD language,sequence;
    COLORREF background,foreground,field,accent,onAccent;
} OcrRequest;
enum { VIEW_LIGHTBOX=1, VIEW_COMPARE, VIEW_PIN, VIEW_COPY, VIEW_EDIT, VIEW_BASE64, VIEW_URI, VIEW_MARKDOWN };
enum { VIEW_LIMIT=20, VIEW_FAILED, VIEW_CHANGED, VIEW_BUSY };
enum { VIEW_MAX_BYTES=32*1024*1024 };
typedef struct {
    HANDLE paths;
    DWORD bytes,count,index,mode;
    OcrRequest style;
    WCHAR face[LF_FACESIZE];
    RECT host;
} ViewerRequest;
#include "ScanProtocol.h"
// A duplicated read-only mapping in the child. Only the PNG subrange is decoded.
typedef struct {HANDLE section;DWORD offset,bytes,sequence;} OcrPixels;
enum { AL_MISS=0, AL_MATCH=1, AL_ERROR=2 };
static inline BOOL alValidRequest(const AlRequest *r){
    if(!r->path[0]||r->path[MAX_PATH-1]||!r->value[0]||r->value[MAX_PATH-1])return FALSE;
    switch(r->limit){
        case 0:case 720:case 1080:case 1920:case 2560:case 3840:
        case -720:case -1080:case -1920:case -2560:case -3840:return TRUE;
        default:return FALSE;
    }
}
static inline BOOL alWords(LPCWSTR text,LPCWSTR query){
    const WCHAR spaces[]=L" \t\r\n";
    for(;;){
        query+=wcsspn(query,spaces);
        if(!*query)return TRUE;
        int n=(int)wcscspn(query,spaces);
        if(FindStringOrdinal(FIND_FROMSTART,text,-1,query,n,TRUE)<0)return FALSE;
        query+=n;
    }
}
