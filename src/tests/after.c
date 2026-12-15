// Tests never use the desktop clipboard. The optional live API test requires
// a new, noninteractive station and fails closed if Windows denies creation.
#ifndef TEST_STATION
#include "PrivateClipboard.h"
#endif
#define wWinMain UnusedAfterEntry
#include "../tray.c"
#undef wWinMain
#include <assert.h>
typedef UINT64 (*CopyShotFn)(HWND,const void*,DWORD,const BYTE*,int,int,int);
static const BYTE png[]={
    137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,1,0,0,0,1,8,4,0,0,0,181,28,12,2,
    0,0,0,11,73,68,65,84,120,218,99,100,248,15,0,1,5,1,1,39,24,227,102,0,0,0,0,73,69,78,68,174,66,96,130
};
static void checkContents(HWND w,UINT format,const void *bytes,size_t n){
    assert(OpenClipboard(w));
    HGLOBAL data=GetClipboardData(format);
    assert(data&&GlobalSize(data)>=n);
    void *address=GlobalLock(data);
    assert(address&&!memcmp(address,bytes,n));
    GlobalUnlock(data);CloseClipboard();
}
int wmain(void){
#ifdef TEST_STATION
    WCHAR name[96];StringCchPrintfW(name,96,L"ShareYTest%lu_%llu",GetCurrentProcessId(),GetTickCount64());
    HWINSTA station=CreateWindowStationW(name,0,WINSTA_ACCESSCLIPBOARD|WINSTA_CREATEDESKTOP|WINSTA_ACCESSGLOBALATOMS|WINSTA_ENUMDESKTOPS|WINSTA_READATTRIBUTES,NULL);
    USEROBJECTFLAGS flags={0};
    DWORD needed=0;
    if(!station){printf("create station %lu\n",GetLastError());return 81;}
    if(!SetProcessWindowStation(station)){printf("assign station %lu\n",GetLastError());return 81;}
    if(!GetUserObjectInformationW(GetProcessWindowStation(),UOI_FLAGS,&flags,sizeof(flags),&needed)||
       (flags.dwFlags&WSF_VISIBLE)){printf("station flags %lu error %lu\n",flags.dwFlags,GetLastError());return 81;}
    HDESK desktop=CreateDesktopW(L"ShareYTests",NULL,NULL,0,GENERIC_ALL,NULL);
    if(!desktop||!SetThreadDesktop(desktop))return 82;
    WCHAR assigned[96];
    if(!GetUserObjectInformationW(GetProcessWindowStation(),UOI_NAME,assigned,sizeof(assigned),&needed)||lstrcmpiW(assigned,name))return 83;
    testing=TRUE;inst=GetModuleHandleW(NULL);
    WCHAR path[MAX_PATH];
    assert(GetModuleFileNameW(NULL,path,MAX_PATH)&&PathRemoveFileSpecW(path)&&PathAppendW(path,L"engine\\MarkPaint.dll"));
    HMODULE lib=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    assert(lib);
    CopyShotFn copy=(CopyShotFn)(void*)GetProcAddress(lib,"markCopyShot");assert(copy);
#else
    testing=TRUE;inst=GetModuleHandleW(NULL);
    CopyShotFn copy=copyShotPixels;
    puts("In-memory Win32 clipboard substitute");
#endif
    HWND w=trayWnd=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,1,1,NULL,NULL,inst,NULL);
    assert(w);
    UINT format=RegisterClipboardFormatW(L"PNG");
    DWORD pixel=0xff000000;
    cfg.after=defaultAfter();cfg.v[COPY]=1;
    assert(armShotClear(1)&&!shotClear.deadline);
    cfg.after.clear=1;
    for(int i=0;i<5;i++){
        cfg.after.interval=syClipboardInterval(i);
        UINT64 result=copy(w,png,sizeof(png),(BYTE*)&pixel,1,1,4);
        assert(result&&GetClipboardOwner()==w&&GetClipboardSequenceNumber()==(DWORD)result);
        assert(IsClipboardFormatAvailable(CF_DIB));
        checkContents(w,format,png,sizeof(png));
        ULONGLONG now=GetTickCount64();
        assert(armShotClear((DWORD)result)&&shotClear.deadline>=now+cfg.after.interval*1000);
        tickShotClear(shotClear.deadline-1);assert(IsClipboardFormatAvailable(format));
        tickShotClear(shotClear.deadline);assert(!shotClear.deadline&&!IsClipboardFormatAvailable(format));
    }
    puts("Isolated clipboard: PNG and DIB, off / 15 / 30 / 60 / 120 / 300 s, no early clear OK");
    const WCHAR text[]=L"New content";
    for(int i=0;i<2;i++){
        UINT64 write=copy(w,png,sizeof(png),(BYTE*)&pixel,1,1,4);
        assert(write&&armShotClear((DWORD)write)&&shotClear.deadline);
        if(i==0){
            assert(OpenClipboard(w)&&EmptyClipboard());
            assert(SetClipboardData(CF_UNICODETEXT,shotBytes(text,sizeof(text)))&&CloseClipboard());
        }else assert(copy(w,png,sizeof(png),(BYTE*)&pixel,1,1,4));
        assert(GetClipboardSequenceNumber()!=(DWORD)write);
        tickShotClear(shotClear.deadline);
        if(!i)checkContents(w,CF_UNICODETEXT,text,sizeof(text));
        else checkContents(w,format,png,sizeof(png));
    }
    assert(!copy(w,NULL,0,(BYTE*)&pixel,1,1,4));
    checkContents(w,format,png,sizeof(png));
    assert(!armShotClear(0)&&!shotClear.deadline);
    assert(armShotClear(GetClipboardSequenceNumber())&&shotClear.deadline);
    cfg.after.clear=0;syncAfterActions();assert(!shotClear.deadline);
    cfg.after.clear=1;assert(armShotClear(GetClipboardSequenceNumber())&&shotClear.deadline);
    stopAfterActions();assert(!shotClear.deadline);
    checkContents(w,format,png,sizeof(png));
    puts("Replacement with text and identical PNG, write error, disabling and exit leave the clipboard intact");
#ifdef TEST_STATION
    FreeLibrary(lib);
#else
    assert(armShotClear(board.sequence));
    board.busy=TRUE;ULONGLONG due=shotClear.deadline;
    tickShotClear(due);assert(shotClear.deadline==due);
    board.busy=FALSE;board.replaceBeforeLock=TRUE;
    tickShotClear(due+100);assert(!shotClear.deadline);
    checkContents(w,format,png,sizeof(png));
    assert(armShotClear(board.sequence));due=shotClear.deadline;
    board.busy=TRUE;tickShotClear(due+2100);
    assert(!shotClear.deadline);board.busy=FALSE;
    checkContents(w,format,png,sizeof(png));
    assert(OpenClipboard(w)&&EmptyClipboard()&&CloseClipboard());
    puts("Lock contention, change during acquisition and bounded retry OK");
#endif
    DestroyWindow(w);return 0;
}
