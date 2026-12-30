#pragma once
#include "OcrInfo.h"
#include <climits>
// Text stays within the OCR dialog. The original paragraph breaks survive
// any number of single-line toggles and the clipboard gets the visible variant.
static bool ocrSpace(wchar_t c){
    return (c>=9&&c<=13)||c==32||c==0x85||c==0xa0||c==0x1680||
        (c>=0x2000&&c<=0x200a)||c==0x2028||c==0x2029||c==0x202f||c==0x205f||c==0x3000;
}
static std::wstring ocrSingleLine(const std::wstring& input){
    bool pending=false;
    std::wstring result;result.reserve(input.size());
    for(auto c:input){
        if(ocrSpace(c)){pending=!result.empty();continue;}
        if(pending)result+=L' ';
        pending=false;result+=c;
    }
    return result;
}
struct OcrStats {unsigned characters=0,words=0;};
// OS ICU uses extended grapheme boundaries (CRLF is one) and a language-
// aware word iterator. Spaces, punctuation and emoji do not count as words.
struct OcrBreaks {
    using Open=void*(__cdecl*)(int,const char*,const wchar_t*,int,int*);
    using Step=int(__cdecl*)(void*);
    using Close=void(__cdecl*)(void*);
    HMODULE dll=nullptr;
    Open open=nullptr;Step next=nullptr,status=nullptr;Close close=nullptr;
    OcrBreaks(){
        dll=LoadLibraryExW(L"icu.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!dll)return;
        open=reinterpret_cast<Open>(GetProcAddress(dll,"ubrk_open"));
        next=reinterpret_cast<Step>(GetProcAddress(dll,"ubrk_next"));
        status=reinterpret_cast<Step>(GetProcAddress(dll,"ubrk_getRuleStatus"));
        close=reinterpret_cast<Close>(GetProcAddress(dll,"ubrk_close"));
    }
    ~OcrBreaks(){if(dll)FreeLibrary(dll);}
    bool count(const std::wstring& text,const std::wstring& tag,OcrStats& result)const{
        if(!open||!next||!status||!close||text.size()>INT_MAX)return false;
        std::string lang(tag.begin(),tag.end());
        for(int kind=0;kind<=1;kind++){
            int error=0;
            void *iter=open(kind,lang.empty()?nullptr:lang.c_str(),text.data(),int(text.size()),&error);
            if(!iter)return false;
            if(error>0){close(iter);return false;}
            while(next(iter)>=0){
                if(!kind)++result.characters;
                else if(status(iter)>=100)++result.words;
            }
            close(iter);
        }
        return true;
    }
};
static OcrStats ocrStats(const std::wstring& text,const std::wstring& tag){
    if(text.empty())return {};
    static const OcrBreaks icu;
    OcrStats result;
    if(icu.count(text,tag,result))return result;
    // Older machines may lack system ICU. Count Han characters individually
    // there, and join combining marks, flags and common emoji sequences.
    result={};bool word=false,regional=false;unsigned prior=0;
    for(size_t i=0;i<text.size();i++){
        unsigned cp=text[i];
        if(cp>=0xd800&&cp<=0xdbff&&i+1<text.size()&&text[i+1]>=0xdc00&&text[i+1]<=0xdfff){
            cp=0x10000+(cp-0xd800)*1024+text[++i]-0xdc00;
        }
        WORD category=0,combining=0;
        if(cp<=0xffff){
            WCHAR c=static_cast<WCHAR>(cp);
            GetStringTypeW(CT_CTYPE1,&c,1,&category);
            GetStringTypeW(CT_CTYPE3,&c,1,&combining);
        }
        bool joined=(combining&C3_NONSPACING)||(cp>=0xfe00&&cp<=0xfe0f)||(cp>=0x1f3fb&&cp<=0x1f3ff);
        bool flag=cp>=0x1f1e6&&cp<=0x1f1ff;
        if(!joined&&cp!=0x200d&&prior!=0x200d&&!(prior==13&&cp==10)&&!(regional&&flag))++result.characters;
        regional=flag&&!regional;prior=cp;
        if(joined)continue;
        if((cp>=0x3400&&cp<=0x9fff)||(cp>=0x20000&&cp<0x30000)){++result.words;word=false;}
        else{
            bool letter=(category&(C1_ALPHA|C1_DIGIT))!=0;
            if(letter&&!word)++result.words;
            word=letter;
        }
    }
    return result;
}
