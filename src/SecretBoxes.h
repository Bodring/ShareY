#pragma once
// A local best-effort detector. Keep the words in this process only.
// Only rectangles, never the recognized credentials, cross the reply boundary.
struct ScanToken {std::wstring value;RECT box;};
using ScanLines=std::vector<std::vector<ScanToken>>;
static bool tokenSeparator(wchar_t c){
    return c==L'='||c==L':'||c==0xff1a||c==0xff1d;
}
static bool tokenBoundary(wchar_t c){
    return ocrSpace(c)||c==L';'||c==L'|'||c==L','||c=='"'||c==L'\''||c==L'{'||c==L'}';
}
static std::wstring lowerToken(std::wstring value){
    if(!value.empty())CharLowerBuffW(value.data(),static_cast<DWORD>(value.size()));
    return value;
}
static bool fieldName(std::wstring key){
    key.erase(std::remove_if(key.begin(),key.end(),[](wchar_t c){return c=='_'||c=='-'||c=='.'||c==' ';}),key.end());
    for(auto name:{L"password",L"passwd",L"passphrase",L"pwd",L"пароль",L"token",L"токен",
            L"key",L"ключ",L"apikey",L"апиключ",L"secret",L"clientsecret",L"apisecret",L"секрет",
            L"accesstoken",L"refreshtoken",L"authtoken",L"apitoken",L"secretkey",L"privatekey",
            L"authorization",L"passwort",L"motdepasse",L"contraseña",L"密码",L"密钥",L"令牌"})
        if(key==name)return true;
    return false;
}
static bool knownToken(const std::wstring& token){
    if(token.size()<12)return false;
    for(auto prefix:{L"ghp_",L"gho_",L"ghs_",L"github_pat_",L"glpat-",L"sk-",L"sk_live_",L"rk_live_",
           L"xoxb-",L"xoxp-",L"xoxa-",L"akia",L"asia",L"aiza",L"eyj"}){
        if(token.compare(0,wcslen(prefix),prefix))continue;
        if((!wcscmp(prefix,L"akia")||!wcscmp(prefix,L"asia"))&&token.size()!=20)continue;
        if(!wcscmp(prefix,L"eyj")&&std::count(token.begin(),token.end(),L'.')!=2)continue;
        return true;
    }
    return false;
}
static bool collectMask(ScanReply& reply,RECT box,int width,int height){
    if(IsRectEmpty(&box))return true;
    // Extra coverage for ascenders, punctuation and rounding in scaled OCR.
    int pad=std::max(3L,(box.bottom-box.top+5)/6);
    InflateRect(&box,pad,pad);
    RECT bounds{0,0,width,height};
    if(!IntersectRect(&box,&bounds,&box))return true;
    for(unsigned i=0;i<reply.count;i++){
        RECT overlap{};
        if(IntersectRect(&overlap,&box,reply.masks+i)&&EqualRect(&overlap,&box))return true;
    }
    if(reply.count>=SCAN_MASKS){reply.status=SCAN_MANY;reply.count=0;return false;}
    reply.masks[reply.count++]=box;return true;
}
static void secretBoxes(const ScanLines& lines,int width,int height,ScanReply& reply){
    reply.count=0;bool pending=false;RECT last{};
    for(const auto& row:lines){
        struct Piece{std::wstring word;RECT box;bool sep,stop;};
        std::vector<Piece> parts;
        for(const auto& token:row){
            std::wstring word;
            auto flush=[&](){if(!word.empty()){parts.push_back({lowerToken(word),token.box,false,false});word.clear();}};
            for(wchar_t c:token.value){
                if(tokenSeparator(c)||tokenBoundary(c)){
                    flush();
                    if(tokenSeparator(c))parts.push_back({{},token.box,true,false});
                    if(c==L'|'||c==L';'||c==L','||c==L'}')parts.push_back({{},token.box,false,true});
                }else word+=c;
            }
            flush();
        }
        if(parts.empty())continue;
        auto fieldEnd=[&](size_t j){
            if(parts[j].sep||parts[j].stop)return j;
            std::wstring key;
            for(size_t k=j;k<std::min(j+3,parts.size());k++){
                if(parts[k].sep||parts[k].stop||parts[k].word.size()>24)break;
                key+=parts[k].word;
                if(fieldName(key)&&k+1<parts.size()&&parts[k+1].sep)return k+2;
            }
            if(parts[j].word==L"bearer")return j+1;
            return j;
        };
        bool looking=pending&&parts[0].box.top>=last.top&&parts[0].box.top-last.bottom<=std::max(15L,2*(last.bottom-last.top));
        pending=false;
        RECT hit{};
        auto emit=[&](){bool ok=collectMask(reply,hit,width,height);hit={};return ok;};
        for(size_t i=0;i<parts.size();){
            const auto& p=parts[i];
            size_t next=fieldEnd(i);
            if(next>i){
                if(!emit())return;
                last=p.box;looking=true;i=next;continue;
            }
            if(p.stop){if(!emit())return;looking=false;i++;continue;}
            if(!p.sep){
                if(looking)UnionRect(&hit,&hit,&p.box);
                else if(knownToken(p.word)&&!collectMask(reply,p.box,width,height))return;
            }
            i++;
        }
        pending=looking&&IsRectEmpty(&hit);
        if(!emit())return;
    }
    reply.status=reply.count?SCAN_DONE:SCAN_NONE;
}
static void detectSecrets(OcrResult *result,ScanReply& reply,UINT width,UINT height,UINT sw,UINT sh){
    ComPtr<OcrLines> lines;check(result->lines(&lines));
    UINT32 n=0;check(lines->size(&n));
    if(n>65536)throw E_INVALIDARG;
    ScanLines all;
    for(UINT32 i=0;i<n;i++){
        ComPtr<OcrLine> line;check(lines->at(i,&line));
        ComPtr<OcrWords> words;check(line->words(&words));
        UINT32 count=0;check(words->size(&count));
        if(count>65536)throw E_INVALIDARG;
        all.emplace_back();
        for(UINT32 j=0;j<count;j++){
            ComPtr<OcrWord> word;check(words->at(j,&word));
            String raw;WordBounds bounds{};
            check(word->bounds(&bounds));check(word->text(&raw.value));
            auto map=[](double x,UINT n,UINT scaled,bool up){
                double p=std::clamp(x*n/scaled,0.,double(n));
                return LONG(up?std::ceil(p):std::floor(p));
            };
            RECT b={map(bounds.x,width,sw,false),map(bounds.y,height,sh,false),
                    map(bounds.x+bounds.width,width,sw,true),map(bounds.y+bounds.height,height,sh,true)};
            if(!IsRectEmpty(&b))all.back().push_back({WindowsGetStringRawBuffer(raw.value,nullptr),b});
        }
    }
    secretBoxes(all,width,height,reply);
}
