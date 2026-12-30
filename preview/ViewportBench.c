#include <stddef.h>
#define wWinMain unusedMain
#include "tray.c"
#undef wWinMain
#define PSAPI_VERSION 1
#include <psapi.h>
#include <wincrypt.h>
#define REQUIRE(b) do{if(!(b)){fprintf(stderr,"failed %d: %s\n",__LINE__,#b);return 2;}}while(0)
static double cpu(void){
    FILETIME a,b,k,u;ULARGE_INTEGER x,y;
    GetProcessTimes(GetCurrentProcess(),&a,&b,&k,&u);
    x.LowPart=k.dwLowDateTime;x.HighPart=k.dwHighDateTime;
    y.LowPart=u.dwLowDateTime;y.HighPart=u.dwHighDateTime;
    return (x.QuadPart+y.QuadPart)/10000.;
}
int wmain(int argc,wchar_t**argv){
    REQUIRE(argc==5);
    int w=_wtoi(argv[1]),h=_wtoi(argv[2]),mode=_wtoi(argv[3]),n=_wtoi(argv[4]);
    DWORD bytes=syScreenFrameBytes(w,h);REQUIRE(bytes&&n>0&&n<=1000);
    testing=TRUE;lb.hidden=TRUE;cfg.dimPercent=47;
    Session s={.width=w,.height=h,.cmd=SY_REGION};
    shot.ctl=&s;shot.haveFrame=TRUE;shot.paper=RGB(32,29,55);
    RECT area={0,0,w,h};lb.desktop=area;
    BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=w,.biHeight=-h,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    HDC dst=CreateCompatibleDC(NULL);DWORD *out=NULL;
    HBITMAP bmp=CreateDIBSection(dst,&bi,DIB_RGB_COLORS,(void**)&out,NULL,0);REQUIRE(dst&&bmp&&out);
    HGDIOBJ prior=SelectObject(dst,bmp);
    if(mode==0||mode==4){
        shot.pixels=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,bytes,NULL);
        REQUIRE(shot.pixels&&mapFrame(shot.pixels)&&shot.source);
    }else{
        projectView=area;shot.bgra=malloc(bytes);shot.header=bi;REQUIRE(shot.bgra);
        if(mode==2||mode==3)ed.pan=(POINT){-17,39};
        if(mode==3)ed.zoom=2;
    }
    POINT corners[]={{0,0},{w/2-4,68},{w/5,h/5},{w/2-4,h/2-20},{3,h/2-20}};
    if(mode>=2){
        shot.mark=(SelectionMark){.area={37,49,w/2+33,h/2+29},.active=TRUE,.review=TRUE};
        ed.kind=2;
        if(mode==5){ed.kind=3;ed.shape=corners;ed.shapeN=ARRAYSIZE(corners);}
        if(mode==6){ed.kind=1;ed.pan=(POINT){37,-9};}
        if(mode==7){ed.pan=(POINT){19,-17};area=(RECT){13,24,w-37,h-51};}
    }
    for(DWORD i=0;i<bytes/4;i++)((DWORD*)shot.bgra)[i]=0xff000000|(i*2654435761u>>8);
    memset(out,0,bytes);
    presentStudio(dst,area);GdiFlush();REQUIRE(shot.drawn);
    LARGE_INTEGER freq,t0,t1;QueryPerformanceFrequency(&freq);
    DWORD gdi=GetGuiResources(GetCurrentProcess(),0);
    ULONG64 c0,c1;double start=cpu();
    QueryProcessCycleTime(GetCurrentProcess(),&c0);QueryPerformanceCounter(&t0);
    for(int i=0;i<n;i++){presentStudio(dst,area);GdiFlush();}
    QueryPerformanceCounter(&t1);QueryProcessCycleTime(GetCurrentProcess(),&c1);
    double used=cpu()-start;
    REQUIRE(GetGuiResources(GetCurrentProcess(),0)==gdi);
    PROCESS_MEMORY_COUNTERS_EX mem={.cb=sizeof(mem)};
    REQUIRE(GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&mem,sizeof(mem)));
    HCRYPTPROV prov;HCRYPTHASH hash;BYTE sum[32];DWORD len=sizeof(sum);
    REQUIRE(CryptAcquireContextW(&prov,NULL,NULL,PROV_RSA_AES,CRYPT_VERIFYCONTEXT));
    REQUIRE(CryptCreateHash(prov,CALG_SHA_256,0,0,&hash));
    REQUIRE(CryptHashData(hash,(BYTE*)out,bytes,0)&&CryptGetHashParam(hash,HP_HASHVAL,sum,&len,0));
    printf("%d,%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f,",w,h,mode,n,
        (t1.QuadPart-t0.QuadPart)*1000./freq.QuadPart/n,used/n,(c1-c0)/1e6/n,mem.PeakWorkingSetSize/1048576.,mem.PeakPagefileUsage/1048576.);
    for(int i=0;i<32;i++)printf("%02x",sum[i]);puts("");
    CryptDestroyHash(hash);CryptReleaseContext(prov,0);
    SelectObject(dst,prior);DeleteObject(bmp);DeleteDC(dst);
    if(inProject())free(shot.bgra);
    dropPixels();
    return 0;
}
