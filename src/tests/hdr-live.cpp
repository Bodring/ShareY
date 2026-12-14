// Explicit live test only. Read the mixed desktop into a fresh anonymous
// section on each pass. Do not log pixels, save images or use the clipboard.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <psapi.h>
#include <cstdio>
#include <cassert>
#include "../../shared/ScreenFrame.h"

struct Box { int x,y,w,h; };
struct Frame { void *pixels; HBITMAP bitmap; };
struct Stats { int outputs,fp16,pq,failed; HRESULT error; };
int wmain(int argc,WCHAR **argv){
    if(argc!=3||wcscmp(argv[1],L"--live-hdr"))return 2;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HMODULE dll=LoadLibraryExW(argv[2],nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    assert(dll);
    auto bounds=reinterpret_cast<int(*)(int,Box*)>(GetProcAddress(dll,"screenBounds"));
    auto capture=reinterpret_cast<int(*)(const Box*,int,int,HANDLE,Frame*,Stats*)>(GetProcAddress(dll,"screenGrabHdr"));
    Box area{};
    assert(bounds&&capture&&!bounds(0,&area));
    DWORD size=syScreenFrameBytes(area.w,area.h);
    assert(size);
    printf("Pass,Width,Height,FP16,PQ,Handles,GDI,PrivateBytes,WorkingSetBytes\n");
    for(int pass=0;pass<=10;pass++){
        HANDLE section=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,size,nullptr);
        assert(section);
        Stats stats{};Frame frame{};
        int status=capture(&area,1,0,section,&frame,&stats);
        CloseHandle(section);
        if(status||!frame.pixels||frame.bitmap)return 3;
        assert(UnmapViewOfFile(frame.pixels));
        if(stats.failed||!stats.outputs||stats.outputs!=stats.fp16+stats.pq)return 4;
        Sleep(100);
        auto process=GetCurrentProcess();
        DWORD handles=0;
        PROCESS_MEMORY_COUNTERS_EX mem{};
        assert(GetProcessHandleCount(process,&handles));
        assert(GetProcessMemoryInfo(process,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof(mem)));
        printf("%d,%d,%d,%d,%d,%lu,%lu,%zu,%zu\n",pass,area.w,area.h,stats.fp16,stats.pq,
               handles,GetGuiResources(process,GR_GDIOBJECTS),mem.PrivateUsage,mem.WorkingSetSize);
    }
    FreeLibrary(dll);
    return 0;
}
