// A local, input-only stand-in for the optional rclone process. This fixture
// is built in a disposable directory and never installed or bundled.
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <io.h>
#include <fcntl.h>
int wmain(int argc,wchar_t **arg){
    if(argc!=10||wcscmp(arg[1],L"rcat")||wcscmp(arg[3],L"--size")||
       wcscmp(arg[5],L"--buffer-size")||wcscmp(arg[6],L"1M")||wcscmp(arg[7],L"--ask-password=false")||
       wcscmp(arg[8],L"--retries")||wcscmp(arg[9],L"1"))return 2;
    if(!wcsncmp(arg[2],L"hold:",5)){Sleep(10000);return 9;}
    if(wcsncmp(arg[2],L"demo:Test space/",16))return 3;
    _setmode(_fileno(stdin),_O_BINARY);
    FILE *file=_wfopen(L"received.bin",L"wb");if(!file)return 4;
    unsigned char bytes[4096];size_t total=0,n;
    while((n=fread(bytes,1,sizeof(bytes),stdin))>0){
        if(total>100000||fwrite(bytes,1,n,file)!=n){fclose(file);return 5;}
        total+=n;
    }
    if(fclose(file)!=0||total!=(size_t)_wtoi(arg[4]))return 6;
    file=_wfopen(L"remote.bin",L"wb");if(!file)return 7;
    fwrite(arg[2],sizeof(wchar_t),wcslen(arg[2]),file);
    return fclose(file)!=0;
}
