#include <windows.h>
#include <shlwapi.h>
#include <string>
#include <vector>
#include <cstdio>
#include "PreviewWorkerFonts.h"

static std::wstring fontHash(LPCWSTR file) {
    FILE *fp=_wfopen(file,L"rb");
    if(!fp)return L"";
    fseek(fp,0,SEEK_END);
    long length=ftell(fp);rewind(fp);
    std::vector<BYTE> data(length);
    auto got=fread(data.data(),1,length,fp);fclose(fp);
    WCHAR digest[65]{};
    if(got!=data.size()||!syFontDigest(data.data(),(DWORD)got,digest))return L"";
    return digest;
}
static bool verify(const PreviewWorkerFonts& faces, bool strong,LPCWSTR expected,LPCWSTR hash,int px,int expectedPx=0){
    if(!expectedPx)expectedPx=MulDiv(px,95,100);
    HDC dc=CreateCompatibleDC(nullptr);
    HFONT font=faces.make(px,strong);
    if(!font||!dc)return false;
    auto old=SelectObject(dc,font);
    WCHAR actual[LF_FACESIZE]{},digest[65]{};
    TEXTMETRICW tm{};
    bool ok=old&&GetTextFaceW(dc,LF_FACESIZE,actual)&&GetTextMetricsW(dc,&tm)&&
        (tm.tmHeight-tm.tmInternalLeading==expectedPx);
    if(hash&&*hash){
        auto n=GetFontData(dc,0,0,nullptr,0);
        if(n>16*1024*1024||!n)ok=false;
        else{
            std::vector<BYTE> data(n);
            ok=ok&&GetFontData(dc,0,0,data.data(),n)==n&&syFontDigest(data.data(),n,digest)&&!lstrcmpiW(hash,digest);
        }
    }else ok=ok&&!lstrcmpiW(actual,expected);
    wprintf(L"  %ls %ls %dpx %ls %ld/%ld %ls\n",ok?L"OK":L"FAIL",strong?L"heading":L"body",expectedPx,actual,tm.tmWeight,tm.tmHeight,hash&&*hash?L"by file":L"by name");
    SelectObject(dc,old);DeleteObject(font);DeleteDC(dc);
    return ok;
}
int wmain(){
    // This test binary is copied into its own empty engine directory.
    WCHAR ini[MAX_PATH];
    if(!GetFullPathNameW(L"Data\\settings.ini",MAX_PATH,ini,nullptr)||PathFileExistsW(ini))return 2;
    auto set=[&](LPCWSTR key,LPCWSTR value){
        if(!WritePrivateProfileStringW(L"Lite",key,value,ini))exit(3);
    };
    struct Sample{int id;LPCWSTR body,heading;};
    int errors=0;
    for(auto m:{Sample{11,L"Inter",L"Inter"},Sample{16,L"IBMPlexSans",L"IBMPlexSans"},Sample{18,L"UbuntuMono",L"UbuntuMono"},
        Sample{19,L"JetBrainsMono",L"JetBrainsMono"},Sample{25,L"IBMPlexMono",L"IBMPlexMono"},Sample{0,L"Segoe UI",L"Segoe UI Semibold"},
        Sample{5,L"Tahoma",L"Tahoma"},Sample{22,L"Comic Sans MS",L"Comic Sans MS"},Sample{10,L"Microsoft YaHei UI",L"Microsoft YaHei UI"}}){
        set(L"FontIndex",std::to_wstring(m.id).c_str());set(L"HeadingFontIndex",L"-1");
        PreviewWorkerFonts faces(true);
        bool bundled=m.id==11||m.id==16||m.id==18||m.id==19||m.id==25;
        std::wstring path=std::wstring(L"Fonts\\")+m.body;
        auto regular=bundled?fontHash((path+L"-Regular.ttf").c_str()):L"";
        auto strong=m.id==11||m.id==16||m.id==19?fontHash((path+L"-SemiBold.ttf").c_str()):regular;
        if(bundled&&(regular.empty()||strong.empty()))return 4;
        for(int px:{14,21}){
            if(!verify(faces,false,m.body,regular.c_str(),px))errors++;
            if(!verify(faces,true,m.heading,strong.c_str(),px))errors++;
        }
    }
    set(L"FontIndex",L"11");set(L"HeadingFontIndex",L"-1");
    auto sample=[&](const char *values,int normal,int title,LPCWSTR textFile,LPCWSTR titleFile){
        FILE *out=_wfopen(L"Data\\interface-m1.txt",L"wb");
        if(!out)exit(6);
        fprintf(out,"\xef\xbb\xbf%s\r\n%s%s",pvTitle,pvPrefix,values);fclose(out);
        PreviewWorkerFonts faces(true);
        if(!verify(faces,false,nullptr,fontHash(textFile).c_str(),20,normal)||
           !verify(faces,true,nullptr,fontHash(titleFile).c_str(),20,title))errors++;
    };
    LPCWSTR normal=L"Fonts\\Inter-Regular.ttf",bold=L"Fonts\\Inter-SemiBold.ttf";
    sample("default",20,20,normal,bold);
    sample("text=100 body=17.5 label=12 bodyWeight=600 labelWeight=400",25,16,bold,normal);
    sample("body=1000",19,19,normal,bold);
    sample("text=90 text=110",19,19,normal,bold);
    sample("bodyWeight=500",19,19,normal,bold);
    sample("garbage",19,19,normal,bold);
    sample("text=95",19,19,normal,bold);
    auto custom=fontHash(L"Fonts\\Inter-Regular.ttf");
    if(!CopyFileW(L"Fonts\\Inter-Regular.ttf",(L"Data\\Fonts\\"+custom+L"_Inter.ttf").c_str(),TRUE))return 5;
    set(L"BodyFontSHA256",custom.c_str());set(L"HeadingFontIndex",L"16");
    {
        PreviewWorkerFonts faces(true);
        if(!verify(faces,false,nullptr,custom.c_str(),14)||
            !verify(faces,true,nullptr,fontHash(L"Fonts\\IBMPlexSans-SemiBold.ttf").c_str(),14))errors++;
    }
    set(L"HeadingFontIndex",L"-1");
    {
        PreviewWorkerFonts faces(true);
        if(!verify(faces,true,nullptr,custom.c_str(),14))errors++;
    }
    set(L"BodyFontSHA256",std::wstring(64,L'a').c_str());
    {
        PreviewWorkerFonts faces(true);
        if(!verify(faces,false,L"Segoe UI",nullptr,14))errors++;
    }
    wprintf(L"Worker fonts %d errors\n",errors);
    return errors>0;
}
