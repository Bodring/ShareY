#pragma once
#include "InterfaceNative.h"
static PreviewMetrics pvStyle;
// The shell and tray live on distinct STA threads. No cross-process messages
// ever contain pointers or user-controlled command identifiers.
#define PV_DISPATCH (WM_APP+0x631)
#define PV_TIMER 0x47F1
enum {PV_READY=1,PV_SHOW,PV_CONFIG,PV_DONE,PV_SHOT,PV_COLOR,PV_RECORD,PV_ERROR,PV_CLOSED,PV_COPIED,PV_APPLIED,PV_CLIP_BYTES,PV_AGE_LIST,PV_COLORS_LIST,PV_STORAGE_RESULT,PV_PROFILE_RESULT,PV_SAMPLE_RESULT,PV_HDR_RESULT,PV_SYSTEM_RESULT,PV_TRANSFER_RESULT,PV_BAR_RESULT,PV_LOOK_RESULT,PV_EDIT_SAVED,PV_STATUS,PV_CLIP_EXPIRED};
enum {PV_ACTION=1,PV_APPLY,PV_EDITOR=4,PV_OCR,PV_PAUSE,PV_STOP,PV_DISCARD,
      PV_SETTINGS,PV_FOLDER,PV_EXIT,PV_STARTUP,PV_EXPIRY,PV_COLORS,PV_STORAGE,PV_PROFILE,PV_SAMPLE,PV_HDR,PV_SYSTEM,PV_TRANSFER,PV_BAR,PV_LOOK}; // 23 retired
typedef void (WINAPI *PVCallback)(int,int,int,LPCWSTR);
static PVCallback pvNotify;
static BOOL pvIsTest,pvOnceQuick,pvChooseInk;
static DWORD pvPrevious;
static void pvEmit(int type,int a,int b,LPCWSTR s){
    if(pvNotify)pvNotify(type,a,b,s?s:L"");
}
static void pvDispatch(void);
static void pvTick(void);
static void pvRefresh(void);
static void pvReady(HWND);
static void pvReopen(void);
