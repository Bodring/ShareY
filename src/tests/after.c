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
static void checkGif(HWND w){
    static const BYTE gif[]={
        71,73,70,56,57,97,1,0,1,0,128,0,0,255,0,0,0,0,255,
        33,249,4,0,12,0,0,0,44,0,0,0,0,1,0,1,0,0,2,2,68,1,0,
        33,249,4,0,12,0,0,0,44,0,0,0,0,1,0,1,0,0,2,2,76,1,0,59
    };
    WCHAR name[80],path[MAX_PATH];
    assert(SUCCEEDED(StringCchPrintfW(name,ARRAYSIZE(name),L"ShareY \x6d4b\x8bd5 %lu-%llu.gif",GetCurrentProcessId(),GetTickCount64())));
    DWORD length=GetFullPathNameW(name,MAX_PATH,path,NULL),written;
    assert(length&&length<MAX_PATH);
    HANDLE file=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY,NULL);
    assert(file!=INVALID_HANDLE_VALUE&&WriteFile(file,gif,sizeof(gif),&written,NULL)&&written==sizeof(gif));
    CloseHandle(file);
    UINT64 revision=copyRecordedGif(w,path,GetClipboardSequenceNumber());
    assert(revision&&(DWORD)revision==shotRevision(w));
    UINT native=RegisterClipboardFormatW(L"GIF"),mime=RegisterClipboardFormatW(L"image/gif");
    checkContents(w,native,gif,sizeof(gif));checkContents(w,mime,gif,sizeof(gif));
    assert(OpenClipboard(w));
    HGLOBAL files=GetClipboardData(CF_HDROP);
    assert(files&&GlobalSize(files)>=sizeof(DROPFILES)+(length+2)*sizeof(WCHAR));
    DROPFILES *drop=(DROPFILES*)GlobalLock(files);
    assert(drop&&drop->fWide&&drop->pFiles==sizeof(*drop));
    WCHAR *p=(WCHAR*)(drop+1);
    assert(!lstrcmpW(p,path)&&!p[length+1]);
    GlobalUnlock(files);CloseClipboard();
    assert(!IsClipboardFormatAvailable(CF_DIB));
    DWORD before=GetClipboardSequenceNumber();
    assert(!copyRecordedGif(w,path,before-1)&&GetClipboardSequenceNumber()==before);
#ifndef TEST_STATION
    board.busy=TRUE;assert(!copyRecordedGif(w,path,before));board.busy=FALSE;
    board.replaceBeforeLock=TRUE;assert(!copyRecordedGif(w,path,before));
    checkContents(w,native,gif,sizeof(gif));
#endif
    cfg.after.clear=1;cfg.after.interval=syClipboardInterval(0);cfg.v[COPY]=1;
    assert(armShotClear(shotRevision(w))&&shotClear.deadline);
    tickShotClear(shotClear.deadline);assert(!IsClipboardFormatAvailable(CF_HDROP));
    file=CreateFileW(path,GENERIC_WRITE,0,NULL,OPEN_EXISTING,0,NULL);
    assert(file!=INVALID_HANDLE_VALUE&&SetFilePointer(file,16*1024*1024+1,NULL,FILE_BEGIN)!=INVALID_SET_FILE_POINTER&&SetEndOfFile(file));
    CloseHandle(file);
    assert(copyRecordedGif(w,path,GetClipboardSequenceNumber())&&IsClipboardFormatAvailable(CF_HDROP));
    assert(!IsClipboardFormatAvailable(native)&&!IsClipboardFormatAvailable(mime));
    assert(OpenClipboard(w)&&EmptyClipboard()&&CloseClipboard());
    assert(DeleteFileW(path)&&!copyRecordedGif(w,path,GetClipboardSequenceNumber()));
    puts("GIF path, exact animation bytes, busy/replaced clipboard, timer, large file and missing file OK");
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
    static const WCHAR *values[]={L"#3B82F6",L"rgb(59, 130, 246)",L"hsl(217, 91%, 60%)"};
    for(int k=0;k<3;k++){
        testing=FALSE;
        assert(copyFormattedColor(w,RGB(59,130,246),k));
        testing=TRUE;checkContents(w,CF_UNICODETEXT,values[k],(wcslen(values[k])+1)*sizeof(WCHAR));
    }
    assert(OpenClipboard(w)&&EmptyClipboard()&&CloseClipboard());
    WCHAR length[180];rulerValue((POINT){10,20},(POINT){40,60},length);
    testing=FALSE;assert(copyNativeText(w,length));testing=TRUE;
    checkContents(w,CF_UNICODETEXT,length,(wcslen(length)+1)*sizeof(WCHAR));
    assert(OpenClipboard(w)&&EmptyClipboard()&&CloseClipboard());
    puts("Measurement copied as Unicode text OK");
    puts("Picker HEX, RGB, HSL copied to isolated Unicode clipboard");
    UINT format=RegisterClipboardFormatW(L"PNG");
    DWORD pixel=0xff000000;
    cfg.after=defaultAfter();cfg.v[COPY]=1;
    // Pausing the thumbnail must not extend its original lifetime or disturb the clipboard.
    ShotData mock={0};mock.size=1;
    ShotCard card={.w=w,.data=&mock};
    cardSchedule(&card);
    assert(card.duration>=2000&&card.deadline);
    for(int mode=0;mode<5;mode++){
        card.deadline=GetTickCount64()+1200;
        card.pinned=mode==0;card.over=mode==1;card.busy=mode==2;card.down=mode==3;card.moving=mode==4;
        cardSchedule(&card);
        assert(!card.deadline&&card.remaining>0&&card.remaining<=1200&&!shotClear.deadline);
        ULONGLONG left=card.remaining;
        cardSchedule(&card);assert(card.remaining==left);
        card.pinned=card.over=card.busy=card.moving=FALSE;card.down=0;
        ULONGLONG t=GetTickCount64();cardSchedule(&card);
        assert(card.deadline>=t+left&&card.deadline<=GetTickCount64()+left);
    }
    KillTimer(w,CARD_DISMISS);puts("Thumbnail pause/resume, move, hover, drag, modal and pin OK");
    assert(armShotClear(1)&&!shotClear.deadline);
    cfg.after.clear=1;
    for(int i=0;i<5;i++){
        cfg.after.interval=syClipboardInterval(i);
        UINT64 result=copy(w,png,sizeof(png),(BYTE*)&pixel,1,1,4);
        assert(result&&GetClipboardOwner()==w&&GetClipboardSequenceNumber()==(DWORD)result);
        assert(IsClipboardFormatAvailable(CF_DIB));
        checkContents(w,format,png,sizeof(png));
#ifdef TEST_STATION
        assert(OpenClipboard(w));
        HBITMAP system=GetClipboardData(CF_BITMAP);BITMAP bm={0};
        assert(system&&GetObjectW(system,sizeof(bm),&bm)&&bm.bmWidth==1&&bm.bmHeight==1);
        CloseClipboard();
#endif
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
    Session s={.cmd=SY_REGION,.width=3,.height=1,.x=1,.w=1,.h=1,.percent=100};
    DWORD frame[]={0xff123456,0xff000000,0xff654321};
    shot.ctl=&s;shot.bgra=frame;shot.haveFrame=TRUE;worker=GetCurrentProcess();
    HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,sizeof(png),NULL);assert(map);
    BYTE *view=MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(png));assert(view);
    CopyMemory(view,png,sizeof(png));UnmapViewOfFile(view);
    s.earlySection=(INT64)(INT_PTR)map;s.earlyLength=sizeof(png);
    for(int i=0;i<3;i++){
        s.afterOptions=0;s.pngReady=0;
        testing=FALSE;announceCrop(&s);testing=TRUE;
        assert((s.afterOptions&AF_EARLY_DIB)&&earlyClip.waiting&&!testGet(format));
        HGLOBAL dib=testGet(CF_DIB);assert(dib);
        BITMAPINFOHEADER *h=GlobalLock(dib);assert(h&&h->biWidth==1&&h->biHeight==1&&*(DWORD*)(h+1)==frame[1]);GlobalUnlock(dib);
        ULONGLONG originalDeadline=shotClear.deadline;
        assert(originalDeadline&&shotClear.revision==board.sequence);
        Sleep(2);s.pngReady=1;
        if(!i){assert(OpenClipboard(w));renderEarlyClip(TRUE);CloseClipboard();}
        else if(i==1){board.busy=TRUE;renderEarlyClip(FALSE);board.busy=FALSE;assert(earlyClip.pending);renderEarlyClip(FALSE);}
        else{
            assert(OpenClipboard(w)&&EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,shotBytes(text,sizeof(text)))&&CloseClipboard());
            renderEarlyClip(FALSE);
        }
        if(i==2)checkContents(w,CF_UNICODETEXT,text,sizeof(text));else checkContents(w,format,png,sizeof(png));
        if(i!=2)assert(shotClear.deadline==originalDeadline&&shotClear.revision==board.sequence);
        assert(!earlyClip.pending&&!earlyClip.waiting);
    }
    DWORD rows[]={0xff113355,0xff000000,0xff557799,0xff000000};
    UINT64 write=copy(w,png,sizeof(png),(BYTE*)rows,1,2,8);
    assert(write&&(DWORD)write==board.sequence);
    HGLOBAL mixed=testGet(CF_DIB);
    BITMAPINFOHEADER *header=GlobalLock(mixed);
    assert(header&&header->biHeight==2&&((DWORD*)(header+1))[0]==rows[2]&&((DWORD*)(header+1))[1]==rows[0]);
    GlobalUnlock(mixed);
    assert(paths()&&startPaint()&&ed.pngStream);
    int w1=0,h1=0;
    void *image=pasteImage(w,&w1,&h1);assert(image&&w1==1&&h1==1);
    ed.freeImage(image);studioEnd();
    puts("PNG preferred over differently sized DIB, delayed PNG keeps initial deadline OK");
    // The edited crop is already in a different worker-owned mapping.
    s.masked=1;s.output=0;
    FinalPixels pixels;
    assert(!finalPixels(&s,&pixels));
    DWORD edited=0xff223344;
    BYTE *change=MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(edited));assert(change);
    CopyMemory(change,&edited,sizeof(edited));UnmapViewOfFile(change);
    s.output=(INT64)(INT_PTR)map;
    assert(finalPixels(&s,&pixels)&&pixels.pixels[0]==edited&&pixels.pixels[0]!=frame[1]);
    releaseFinal(&pixels);
    CloseHandle(map);
    // The encoder may start on the immutable frame before the DIB is
    // published. Both success and a busy clipboard must release the gate.
    shot.decision=CreateEventW(NULL,FALSE,FALSE,NULL);
    shot.pngEvent=CreateEventW(NULL,FALSE,FALSE,NULL);
    shot.dibReady=CreateEventW(NULL,TRUE,FALSE,NULL);
    shot.bgra=calloc(1024*1024,4);
    assert(shot.decision&&shot.pngEvent&&shot.dibReady&&shot.bgra);
    for(int i=0;i<4;i++){
        s=(Session){.cmd=SY_REGION,.width=1024,.height=1024,.w=1024,.h=1024,
                    .percent=100,.canOverlap=i!=2,.afterOptions=i==3?AF_PREVIEW:0};
        board.busy=i==1;
        testing=FALSE;announceCrop(&s);testing=TRUE;
        board.busy=FALSE;
        assert(!!(s.afterOptions&AF_EARLY_DIB)==(i!=1));
        assert(!!s.dibSignal==(i<2));
        assert(WaitForSingleObject(shot.decision,0)==(i<2?WAIT_OBJECT_0:WAIT_TIMEOUT));
        if(i<2)assert(s.phase==CROPPED&&WaitForSingleObject(shot.dibReady,0)==WAIT_OBJECT_0);
        forgetEarlyClip();
    }
    // Confirm that an annotated DIB survives hand-off independently of
    // the worker mapping and that no pixel of the desktop can leak.
    ed.scale=100;lb.desktop=(RECT){0,0,1024,1024};
    assert(studioPrepare()&&startPaint());
    ed.list[ed.n++]=(Mark){.tool=5,.b={1024,1024},.style={.fill=RGB(9,11,17),.fillAlpha=255}};
    for(int i=0;i<5;i++){
        DWORD extra[]={0,AF_PREVIEW|AF_CLIP_PNG,AF_PREVIEW,AF_PREVIEW|AF_CLIP_PNG|AF_DRAFT,0};
        s=(Session){.cmd=SY_REGION,.width=1024,.height=1024,.w=1024,.h=1024,
                    .percent=100,.canOverlap=1,.afterOptions=extra[i]};
        StagedCrop crop={0};
        assert(stageCrop(lb.desktop,&crop)&&s.output&&crop.dib&&crop.section);
        assert(crop.image.pixels&&crop.image.pixels[0]==0xff090b11);
        if(i==4)crop.image.width--;
        DWORD sequence=board.sequence;
        testing=FALSE;announcePrepared(&s,&crop.image);testing=TRUE;
        CloseHandle((HANDLE)(INT_PTR)s.output);s.output=0;
        releaseStaged(&crop);assert(!crop.dib&&!crop.section);
        assert(!!s.dibSignal==(i<2));
        assert(WaitForSingleObject(shot.decision,0)==(i<2?WAIT_OBJECT_0:WAIT_TIMEOUT));
        if(i==4){assert(sequence==board.sequence&&!(s.afterOptions&AF_EARLY_DIB));continue;}
        assert((s.afterOptions&AF_EARLY_DIB)&&board.sequence!=sequence);
        HGLOBAL data=testGet(CF_DIB);assert(data);
        BITMAPINFOHEADER *info=GlobalLock(data);assert(info&&info->biHeight==1024);
        for(int j=0;j<1024*1024;j++)assert(((DWORD*)(info+1))[j]==0xff090b11);
        GlobalUnlock(data);forgetEarlyClip();
    }
    studioEnd();
    free(shot.bgra);
    CloseHandle(shot.decision);CloseHandle(shot.pngEvent);CloseHandle(shot.dibReady);
    shot.decision=shot.pngEvent=shot.dibReady=NULL;
    worker=NULL;shot.ctl=NULL;shot.bgra=NULL;
    assert(OpenClipboard(w)&&EmptyClipboard()&&CloseClipboard());
    puts("Early DIB cropped, delayed PNG on request, busy clipboard and later text preserved OK");
#endif
    checkGif(w);
    DestroyWindow(w);return 0;
}
