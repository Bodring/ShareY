// Synthetic fixtures, memory-only clipboard and offscreen windows.
#define wmain unusedViewerHost
#include "../GalleryWorker.cpp"
#undef wmain
#include <cassert>
namespace view {
static wstring folder;
static wstring sample(LPCWSTR name){return folder+L"\\"+name;}
static void saveBytes(LPCWSTR name,const std::vector<BYTE>& data){
    HANDLE file=CreateFileW(sample(name).c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(file!=INVALID_HANDLE_VALUE);
    DWORD n=0;assert(WriteFile(file,data.data(),DWORD(data.size()),&n,nullptr)&&n==data.size());
    CloseHandle(file);
}
static void make(LPCWSTR name,int width,int height,int mod=0){
    Image img(width,height);
    for(int y=0;y<height;y++)for(int x=0;x<width;x++){
        BYTE *p=img.pixels.data()+(y*width+x)*4;
        p[0]=BYTE(140+(x*70/width));p[1]=BYTE(20+(y*180/height));p[2]=BYTE(x*190/width);p[3]=255;
    }
    img.pixels[2]+=mod;
    saveBytes(name,png(img));
}
static std::vector<BYTE> rotated(){
    Image img(90,40);
    for(int i=0;i<90*40;i++){
        auto p=&img.pixels[i*4];p[i%90<45?0:2]=255;p[3]=255;
    }
    ComPtr<IStream> stream;
    check(CreateStreamOnHGlobal(nullptr,TRUE,&stream));
    encode(stream.Get(),img.pixels.data(),90,40,true);
    STATSTG stat{};check(stream->Stat(&stat,STATFLAG_NONAME));
    std::vector<BYTE> jpeg(stat.cbSize.LowPart);
    check(stream->Seek({},STREAM_SEEK_SET,nullptr));
    ULONG n=0;check(stream->Read(jpeg.data(),DWORD(jpeg.size()),&n));assert(n==jpeg.size());
    const BYTE tag[]={0xff,0xe1,0,34,'E','x','i','f',0,0,'I','I',42,0,8,0,0,0,1,0,0x12,1,3,0,1,0,0,0,6,0,0,0,0,0,0,0};
    jpeg.insert(jpeg.begin()+2,std::begin(tag),std::end(tag));return jpeg;
}
struct Fake {
    DWORD revision=123;
    int changes=0,formats=0;
    std::vector<BYTE> pngBytes,pixels;
    int w=0,h=0;
    bool open(HWND){return true;}
    bool reset(){changes++;return true;}
    bool put(UINT type,HGLOBAL block){
        auto *data=static_cast<BYTE*>(GlobalLock(block));assert(data);formats++;
        if(type==CF_DIBV5){
            auto *header=reinterpret_cast<BITMAPV5HEADER*>(data);
            assert(header->bV5AlphaMask==0xff000000&&header->bV5Height<0);
            w=header->bV5Width;h=-header->bV5Height;
            pixels.assign(data+sizeof(*header),data+sizeof(*header)+w*h*4);
        }else{
            assert(type==RegisterClipboardFormatW(L"PNG"));
            pngBytes.assign(data,data+GlobalSize(block));
        }
        GlobalUnlock(block);GlobalFree(block);return true;
    }
    DWORD sequence(){return revision;}
    void close(){}
};
static void copyCheck(const Image& image,LPCWSTR name){
    Fake clipboard;
    assert(copyImage<Fake&>(nullptr,image,122,clipboard)==VIEW_CHANGED&&!clipboard.changes);
    assert(!copyImage<Fake&>(nullptr,image,123,clipboard));
    assert(clipboard.formats==2&&clipboard.changes==1);
    assert(clipboard.w==image.w&&clipboard.h==image.h&&clipboard.pixels==image.pixels);
    saveBytes(name,clipboard.pngBytes);
    auto result=load(sample(name).c_str(),false);
    assert(result->w==image.w&&result->h==image.h&&result->pixels==image.pixels);
}
static Result waitFor(Jobs& jobs,ULONGLONG token){
    Result value;auto t=GetTickCount64();
    while(!jobs.take(token,value)){assert(GetTickCount64()-t<12000);Sleep(2);}
    return value;
}
static void maps(){
    make(L"small.png",10,10);make(L"delta.png",10,10,12);
    auto a=load(sample(L"small.png").c_str(),true),b=load(sample(L"delta.png").c_str(),true);
    Diff changed=difference(*a,*b,11),same=difference(*a,*b,12);
    assert(changed.changed==1&&changed.tenths()==10&&!same.changed&&!same.tenths());
    copyCheck(*changed.map,L"map.png");
    Image alpha(2,1),hidden(2,1);
    alpha.pixels[0]=220;hidden.pixels[1]=140;assert(!difference(alpha,hidden,0).changed);
    alpha.pixels[7]=128;alpha.pixels[6]=255;
    assert(difference(alpha,hidden,64).changed==1);
    alpha.pixels[0]=0;copyCheck(alpha,L"alpha.png");
    puts("single pixel: threshold 11 = 1.0%, threshold 12 = 0.0%, transparent colors, clipboard PNG and DIBV5 OK");
    make(L"wide.png",4000,1000);make(L"tall.png",600,3000);
    auto wide=load(sample(L"wide.png").c_str(),true),tall=load(sample(L"tall.png").c_str(),true);
    assert(wide->w==2560&&wide->h==640&&tall->w==512&&tall->h==2560);
    auto frame=difference(*wide,*tall,0);
    assert(frame.map->w==2560&&frame.map->h==2560&&frame.changed>2000000);
    assert(frame.map->pixels[2]==26&&frame.map->pixels[4*1024+2]==255);
    assert(frame.map->pixels[4*2560*960+2]==255&&frame.map->pixels[4*2560*959+2]==26);
    saveBytes(L"rotate.jpg",rotated());
    auto vertical=load(sample(L"rotate.jpg").c_str(),true);
    assert(vertical->w==40&&vertical->h==90&&vertical->pixels[0]>210&&vertical->pixels[4*40*85+2]>210);
    puts("4000 x 1000 and 600 x 3000: centered 2560 x 2560, EXIF 6 upright, no stretch OK");
    Jobs jobs;jobs.open(nullptr);
    Request big;big.first=sample(L"wide.png");big.second=sample(L"tall.png");
    auto old=jobs.submit(big);Sleep(1);
    Request pair;pair.first=sample(L"small.png");pair.second=sample(L"delta.png");
    auto fresh=jobs.submit(pair);auto decoded=waitFor(jobs,fresh);
    Result discarded;assert(!jobs.take(old,discarded)&&decoded.a&&decoded.a->w==10&&decoded.b&&decoded.b->w==10);
    Request diff;diff.task=Task::Compare;diff.a=wide;diff.b=tall;
    for(int i=0;i<30;i++){
        diff.threshold=i;old=jobs.submit(diff);Sleep(1);
    }
    diff.a=a;diff.b=b;diff.threshold=12;
    auto latest=jobs.submit(diff);
    assert(!jobs.take(old,discarded));
    auto done=waitFor(jobs,latest);
    assert(done.diff.map&&done.diff.map->w==10&&!done.diff.changed);
    Request bad;bad.first=sample(L"missing.png");
    auto fail=waitFor(jobs,jobs.submit(bad));assert(fail.error&&!fail.a&&!fail.diff.map);
    old=jobs.submit(big);jobs.quit();assert(!jobs.take(old,discarded));
    puts("cancel load, change pair, 30 thresholds, unavailable result, cancel at close OK");
}
static void rawText(){
    auto test=[&](LPCWSTR name,const std::vector<BYTE>& bytes,LPCWSTR mime){
        saveBytes(name,bytes);
        auto plain=asText(sample(name).c_str(),VIEW_BASE64);
        auto uri=asText(sample(name).c_str(),VIEW_URI);
        assert(uri==wstring(L"data:")+mime+L";base64,"+plain&&plain.find_first_of(L"\r\n")==wstring::npos);
        DWORD n=DWORD(bytes.size());std::vector<BYTE> raw(n);
        assert(CryptStringToBinaryW(plain.data(),DWORD(plain.size()),CRYPT_STRING_BASE64,raw.data(),&n,nullptr,nullptr));
        assert(n==bytes.size()&&raw==bytes);
    };
    test(L"фото (v#2) [a].png",png(Image(10,4)),L"image/png");
    test(L"jpeg.jpg",rotated(),L"image/jpeg");
    test(L"bytes.webp",{'R','I','F','F',4,0,0,0,'W','E','B','P'},L"image/webp");
    auto md=asText(sample(L"фото (v#2) [a].png").c_str(),VIEW_MARKDOWN);
    assert(md.find(L"![фото (v#2) \\[a\\].png](file:///")==0&&md.find(L"%D1%84%D0%BE%D1%82%D0%BE%20%28v%232%29%20%5Ba%5D.png)")!=wstring::npos);
    auto bytes=png(Image(1,1));bytes.resize(24u*1024*1024,0);
    saveBytes(L"limit.png",bytes);
    assert(asText(sample(L"limit.png").c_str(),VIEW_BASE64).size()==32u*1024*1024);
    bytes.push_back(0);saveBytes(L"over.png",bytes);saveBytes(L"empty.png",{});
    for(auto name:{L"over.png",L"empty.png",L"missing.png"}){
        try{asText(sample(name).c_str(),VIEW_URI);assert(false);}
        catch(decltype(VIEW_FAILED) reason){assert(reason==(!wcscmp(name,L"missing.png")?VIEW_FAILED:VIEW_LIMIT));}
    }
    puts("Base64 and Data URI original bytes PNG JPEG WebP, 24 MiB +/- 1, missing and empty, local Markdown UTF-8 escaping OK");
}
static int test(){
    WCHAR dir[MAX_PATH]={};assert(GetCurrentDirectoryW(MAX_PATH,dir)>0);
    folder=dir;
    maps();rawText();
    return 0;
}
}
int wmain(){
    setbuf(stdout,nullptr);
    assert(SUCCEEDED(RoInitialize(RO_INIT_MULTITHREADED)));
    int code=1;
    try{code=view::test();}
    catch(HRESULT hr){fprintf(stderr,"viewer HRESULT %08lx\n",hr);}
    catch(decltype(VIEW_FAILED) why){fprintf(stderr,"viewer error %u\n",why);}
    catch(...){fprintf(stderr,"viewer failed\n");}
    RoUninitialize();return code;
}
