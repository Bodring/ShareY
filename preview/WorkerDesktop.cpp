#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ole2.h>
using Callback=int (WINAPI*)();
struct Test {HDESK desktop;Callback callback;};
static DWORD WINAPI execute(void *state){
    auto test=(Test*)state;
    if(!SetThreadDesktop(test->desktop)||FindWindowW(L"Shell_TrayWnd",nullptr))return 12;
    if(FAILED(OleInitialize(nullptr)))return 13;
    int code=test->callback();
    OleUninitialize();return code;
}
extern "C" __declspec(dllexport) int WINAPI PrivateDesktop(HDESK desktop,Callback callback){
    Test test{desktop,callback};
    HANDLE thread=CreateThread(nullptr,0,execute,&test,0,nullptr);
    if(!thread)return 11;
    DWORD code=1;
    if(WaitForSingleObject(thread,240000)!=WAIT_OBJECT_0)ExitProcess(14);
    GetExitCodeThread(thread,&code);CloseHandle(thread);
    return code;
}
