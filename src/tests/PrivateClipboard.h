#pragma once
// Replace only the Win32 clipboard calls in this single test translation unit.
// Real HGLOBAL ownership, the PNG/DIB writer and the tray timer stay in use.
#define COBJMACROS
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <assert.h>
static struct {
    HWND owner,lock;
    DWORD sequence;
    BOOL busy,replaceBeforeLock;
    struct {UINT type;HANDLE data;} value[3];
} board;
static BOOL testOpen(HWND w){
    if(board.busy||board.lock)return FALSE;
    if(board.replaceBeforeLock){board.sequence++;board.replaceBeforeLock=FALSE;}
    board.lock=w;return TRUE;
}
static BOOL testEmpty(void){
    assert(board.lock);
    for(int i=0;i<3;i++){
        if(board.value[i].data)GlobalFree(board.value[i].data);
        board.value[i].data=NULL;board.value[i].type=0;
    }
    board.owner=board.lock;board.sequence++;return TRUE;
}
static HANDLE testSet(UINT type,HANDLE data){
    assert(board.lock&&board.lock==board.owner);
    for(int i=0;i<3;i++)if(!board.value[i].type||(!board.value[i].data&&board.value[i].type==type)){
        board.value[i].type=type;board.value[i].data=data;board.sequence++;return data;
    }
    return NULL;
}
static HANDLE testGet(UINT type){
    for(int i=0;i<3;i++)if(board.value[i].type==type)return board.value[i].data;
    return NULL;
}
static BOOL testClose(void){
    assert(board.lock);
    // Win32 adds CF_BITMAP and CF_DIBV5 when the publishing lock closes.
    if(testGet(CF_DIB)&&board.value[2].type==0){
        board.value[2].type=CF_DIBV5;
        board.sequence+=2;
    }
    board.lock=NULL;return TRUE;
}
#define OpenClipboard testOpen
#define CloseClipboard testClose
#define EmptyClipboard testEmpty
#define GetClipboardData testGet
#define SetClipboardData testSet
#define GetClipboardOwner() board.owner
#define GetClipboardSequenceNumber() board.sequence
#define IsClipboardFormatAvailable(t) (testGet(t)!=NULL)
