// Generated input only. No clipboard, user files, screen capture or network.
#define wmain unusedScanHost
#include "../GalleryWorker.cpp"
#undef wmain
#include "QRPatterns.h"
#include <cassert>
constexpr int W=1024,H=820;
static DWORD image[W*H];
static ScanReply response;
template<size_t N> static void place(const char* const (&matrix)[N],int left,int top,int scale,bool turned=false,bool negative=false){
    assert(left>=0&&top>=0&&left+N*scale<=W&&top+N*scale<=H);
    for(size_t y=0;y<N;y++)for(size_t x=0;x<N;x++){
        bool ink=turned?matrix[N-1-x][y]=='#':matrix[y][x]=='#';
        DWORD value=ink!=negative?0xff000000:0xffffffff;
        for(int a=0;a<scale;a++)for(int b=0;b<scale;b++)image[(top+y*scale+a)*W+left+x*scale+b]=value;
    }
}
static void clearBoard(){std::fill_n(image,W*H,0xffffffffu);}
static void readCode(){decodeCodes(image,W,H,response);}
static void patterns(){
    clearBoard();readCode();assert(response.status==SCAN_NONE&&!response.count);
    place(qrTest0,100,100,9,true);readCode();
    assert(response.count==1&&!wcscmp(response.codes[0].text,L"Привет, ShareY!\nLine 2 🙂"));
    place(qrTest1,540,360,8);readCode();assert(response.count==2);
    assert((wcsstr(response.codes[0].text,L"example.org")||wcsstr(response.codes[1].text,L"example.org")));
    clearBoard();place(qrTest1,0,0,8);place(qrTest1,580,100,7,true);readCode();
    assert(response.count==2&&!wcscmp(response.codes[0].text,response.codes[1].text));
    clearBoard();place(qrTest0,66,66,9,false,true);readCode();assert(response.count==1);
    clearBoard();place(qrTest2,80,240,9);readCode();assert(response.count==1&&!wcsncmp(response.codes[0].text,L"javascript:",11));
    for(int y=200;y<640;y++)for(int x=110;x<280;x++)image[y*W+x]=0xffffffff;
    readCode();assert(!response.count);
    clearBoard();place(qrTest3,90,10,5);readCode();assert(response.count==1&&wcslen(response.codes[0].text)==1542);
    puts("QR Unicode/newline, multiple, duplicate, rotated, inverted, incomplete, plain text and long payload OK");
}
static void rules(){
    ScanLines lines={
        {{L"Password:",{2,20,83,44}},{L"Example42",{95,20,166,44}},{L"token",{240,20,290,44}},{L"=",{300,20,312,44}},{L"Sample",{320,20,388,44}}},
        {{L"API key:",{5,60,85,86}}},
        {{L"not_a_real_key",{24,90,167,114}}},
        {{L"an",{10,144,37,168}},{L"ordinary",{40,144,122,168}},{L"sentence",{130,144,200,168}}},
        {{L"ghp_demonstration_only",{72,210,305,234}}},
        {{L"пароль:пример",{100,302,241,328}}}};
    secretBoxes(lines,W,H,response);
    assert(response.status==SCAN_DONE&&response.count==5);
    assert(response.masks[0].left<95&&response.masks[0].right>166&&response.masks[0].right<240);
    assert(response.masks[2].top<90&&response.masks[2].bottom>=114);
    secretBoxes({{{L"Please reset your password today.",{1,1,66,29}}}},W,H,response);
    assert(!response.count&&response.status==SCAN_NONE);
    secretBoxes({{{L"Update your password",{1,1,150,29}}},{{L"to keep your account safe.",{1,32,200,61}}}},W,H,response);
    assert(!response.count&&response.status==SCAN_NONE);
    ScanLines many;
    for(int i=0;i<260;i++)many.push_back({{L"password:example",{20,i*40+10,220,i*40+30}}});
    secretBoxes(many,500,11000,response);assert(response.status==SCAN_MANY&&!response.count);
    puts("Field/label, spaced key, wrapped line, prefixes, ordinary text and no partial results at limit OK");
}
static void nativeReading(){
    HDC d=CreateCompatibleDC(nullptr);assert(d);
    BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),W,-H,1,32,BI_RGB,0,0,0,0,0};
    DWORD* bits=nullptr;
    HBITMAP b=CreateDIBSection(d,&bi,DIB_RGB_COLORS,reinterpret_cast<void**>(&bits),nullptr,0);
    assert(b&&bits);auto old=SelectObject(d,b);
    HFONT f=CreateFontW(-52,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Arial");
    auto before=SelectObject(d,f);
    std::fill_n(bits,W*H,0xffffffffu);SetTextColor(d,0);SetBkMode(d,TRANSPARENT);
    LPCWSTR phrase=L"Password: Example42";
    TextOutW(d,80,180,phrase,int(wcslen(phrase)));GdiFlush();
    for(int i=0;i<W*H;i++)bits[i]|=0xff000000;
    ScanRequest job{};job.kind=SCAN_REDACT;job.width=W;job.height=H;
    analyzeCrop(job,bits,response,L"en");
    assert(response.status==SCAN_DONE&&response.count&&PtInRect(&response.masks[0],POINT{420,210}));
    job.kind=SCAN_TEXT;analyzeCrop(job,bits,response,L"en");
    assert(response.status==SCAN_DONE&&wcsstr(response.text,L"Password"));
    SelectObject(d,before);SelectObject(d,old);DeleteObject(b);DeleteObject(f);DeleteDC(d);
    puts("Local Windows OCR returned matching word bounds and text from a generated image");
}
int wmain(){
    assert(SUCCEEDED(RoInitialize(RO_INIT_MULTITHREADED)));
    patterns();rules();nativeReading();RoUninitialize();return 0;
}
