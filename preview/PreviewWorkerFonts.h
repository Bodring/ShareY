#pragma once
#include "FontFile.h"
#include "InterfaceNative.h"

// OCR and the native preview live in a process separate from the shell.
// Read the same local profile once per window, and release the private
// registrations only after its HFONTs have been destroyed.
struct PreviewWorkerFonts {
    enum class Usage { Standard, Ocr };
    PreviewMetrics metrics=pvInitialMetrics();
    struct Face {
        HANDLE memory=nullptr;
        std::wstring name=L"Segoe UI";
        int weight=FW_NORMAL;
        BOOL italic=FALSE;
        ~Face(){if(memory)RemoveFontMemResourceEx(memory);}
        bool load(const std::wstring& file,LPCWSTR expected=nullptr){
            WCHAR family[LF_FACESIZE],actual[65];int w;BOOL slant;
            HANDLE mem=shareyOpenFontFileEx(file.c_str(),family,actual,&w,&slant);
            if(!mem)return false;
            if(expected&&lstrcmpiW(expected,actual)){RemoveFontMemResourceEx(mem);return false;}
            memory=mem;name=family;weight=w;italic=slant;
            return true;
        }
    } body,heading,alternate;
    bool alternateReady=false;
    PreviewWorkerFonts(const PreviewWorkerFonts&)=delete;
    PreviewWorkerFonts& operator=(const PreviewWorkerFonts&)=delete;
    static bool local(const std::wstring& path,bool directory){
        DWORD flags=GetFileAttributesW(path.c_str());
        return flags!=INVALID_FILE_ATTRIBUTES&&!(flags&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))&&
            !!(flags&FILE_ATTRIBUTE_DIRECTORY)==directory;
    }
    explicit PreviewWorkerFonts(bool withTitle=false,Usage usage=Usage::Standard){
        WCHAR path[MAX_PATH];auto count=GetModuleFileNameW(nullptr,path,MAX_PATH);
        if(!count||count>=MAX_PATH||!PathRemoveFileSpecW(path)||!PathRemoveFileSpecW(path)||path[1]!=L':')return;
        WCHAR drive[]={path[0],L':',L'\\',0};
        UINT kind=GetDriveTypeW(drive);
        if(kind!=DRIVE_FIXED&&kind!=DRIVE_REMOVABLE&&kind!=DRIVE_RAMDISK)return;
        std::wstring root=path,profile=root+L"\\Data",ini=profile+L"\\settings.ini";
        if(!local(root,true)||!local(profile,true)||!local(ini,false))return;
        metrics=pvReadMetrics(ini.c_str());
        bool variableBody=true;
        auto read=[&](Face& face,bool title,bool strong){
            int id=(int)GetPrivateProfileIntW(L"Lite",title?L"HeadingFontIndex":L"FontIndex",title?-1:11,ini.c_str());
            WCHAR hash[66]={};
            GetPrivateProfileStringW(L"Lite",title?L"HeadingFontSHA256":L"BodyFontSHA256",L"",hash,66,ini.c_str());
            if(title&&!*hash&&id<0){
                id=(int)GetPrivateProfileIntW(L"Lite",L"FontIndex",11,ini.c_str());
                GetPrivateProfileStringW(L"Lite",L"BodyFontSHA256",L"",hash,66,ini.c_str());
            }
            if(*hash){
                // A user-supplied file is one exact face. Never synthesize a
                // heavier version or substitute an unrelated system family.
                if(!title)variableBody=false;
                auto dir=profile+L"\\Fonts";
                if(wcslen(hash)!=64||wcsspn(hash,L"0123456789abcdefABCDEF")!=64||!local(dir,true))return;
                WIN32_FIND_DATAW row{};
                HANDLE scan=FindFirstFileW((dir+L"\\"+hash+L"_*").c_str(),&row);
                if(scan==INVALID_HANDLE_VALUE)return;
                for(int i=0;i<8;i++){
                    auto ext=PathFindExtensionW(row.cFileName);
                    if((!lstrcmpiW(ext,L".ttf")||!lstrcmpiW(ext,L".otf"))&&face.load(dir+L"\\"+row.cFileName,hash))break;
                    if(!FindNextFileW(scan,&row))break;
                }
                FindClose(scan);return;
            }
            auto fonts=root+L"\\Fonts";
            if(id==11||id==16||id==18||id==19||id==25){
                if(!title&&(id==18||id==25))variableBody=false;
                if(!local(fonts,true))return;
                LPCWSTR stem=id==11?L"Inter":id==16?L"IBMPlexSans":id==18?L"UbuntuMono":id==19?L"JetBrainsMono":L"IBMPlexMono";
                auto base=fonts+L"\\"+stem;
                if(strong&&(id==11||id==16||id==19)&&face.load(base+L"-SemiBold.ttf"))return;
                face.load(base+L"-Regular.ttf");return;
            }
            face.name=id==5?L"Tahoma":id==10?L"Microsoft YaHei UI":id==22?L"Comic Sans MS":strong?L"Segoe UI Semibold":L"Segoe UI";
            if(strong)face.weight=id==5||id==10||id==22?FW_BOLD:FW_SEMIBOLD;
        };
        const bool ocr=usage==Usage::Ocr;
        bool strong=metrics.values[pvUI_bodyWeight]==60000;
        read(body,false,strong);
        if(withTitle)read(heading,true,metrics.values[ocr?pvUI_sectionWeight:pvUI_labelWeight]==60000);
        if(ocr&&variableBody){
            for(int role:{pvUI_captionWeight,pvUI_actionWeight,pvUI_popupWeight}){
                if(metrics.values[role]==metrics.values[pvUI_bodyWeight])continue;
                read(alternate,false,!strong);alternateReady=true;break;
            }
        }
    }
    HFONT make(int pixels,bool title=false,int role=-1)const{
        int weight=role==pvUI_caption?pvUI_captionWeight:role==pvUI_action?pvUI_actionWeight:
            role==pvUI_popup?pvUI_popupWeight:pvUI_bodyWeight;
        bool other=alternateReady&&metrics.values[weight]!=metrics.values[pvUI_bodyWeight];
        const auto& f=title?heading:other?alternate:body;
        pixels=pvFontPixels(&metrics,pixels,role>=0?role:title?pvUI_label:pvUI_body);
        return CreateFontW(-pixels,0,0,0,f.weight,f.italic,0,0,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,f.name.c_str());
    }
};
