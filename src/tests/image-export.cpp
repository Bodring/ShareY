// Run in an empty test folder. Clipboard calls use an in-memory substitute.
#define NOMINMAX
#include "PrivateClipboard.h"
#include "../ImageExport.cpp"
#include <random>
#include <cstdio>

int main(){
    std::mt19937 random(11);
    for(int w:{1,2,3,63,320,1023}){
        int h=35;
        std::vector<uint32_t> raw((w+1)*h-1);
        for(auto& p:raw)p=random();
        Pixels src{raw.data(),raw.size()*4,w,h,(w+1)*4,1};
        for(int filter=0;filter<4;filter++){
            Settings s{0,90,filter*3,2048,175,filter};
            auto size=syOutputSize(w,h,s.percent,0);
            Bitmap dst(size.width,size.height);
            auto view=dst.view();
            assert(imageResize(&src,&view,s.percent,filter)==Ok);
            view.bytes--;
            assert(imageResize(&src,&view,s.percent,filter)==Invalid);
            BYTE *bytes=nullptr;int count=0;
            assert(imageBuffer(&src,&s,&bytes,&count)==Ok);
            CoTaskMemFree(bytes);
        }
    }
    Bitmap image(128,80);
    for(auto& p:image.pixels)p=random()|0xff000000u;
    auto src=image.view();
    Settings s{0,88,1,2048,100,0};
    BYTE *bytes=nullptr;int count=0;
    assert(imageBuffer(&src,&s,&bytes,&count)==Ok);
    assert(imageClipboard(nullptr,bytes,count,&src));
    assert(testGet(CF_DIB)&&testGet(RegisterClipboardFormatW(L"PNG")));
    assert(board.owner&&!IsWindow(board.owner));
    board.busy=TRUE;
    assert(!imageClipboard(nullptr,bytes,count,&src));
    board.busy=FALSE;
    assert(testOpen(board.owner)&&testEmpty()&&testClose());

    WCHAR path[MAX_PATH];
    auto save=[&](LPCWSTR name,int capacity=MAX_PATH){
        return imagePublish(&src,&s,L".",name,path,capacity,bytes,count);
    };
    assert(save(L"../bad")==Invalid);
    assert(save(L"short",2)==WriteError);
    assert(save(L"image")==Ok&&!wcscmp(path,L".\\image.png"));
    assert(save(L"image")==Ok&&!wcscmp(path,L".\\image (2).png"));
    s.format=2;s.threshold=1;
    assert(save(L"image")==Ok&&!wcscmp(path,L".\\image.jpg"));
    CoTaskMemFree(bytes);
    assert(imagePublish(&src,&s,L".",L"auto",path,MAX_PATH,nullptr,0)==Ok&&!wcscmp(path,L".\\auto.jpg"));
    // The threshold can abort the output sink while other blocks are running.
    // The pool must join all callbacks before the JPEG retry or DLL unload.
    Bitmap large(1024,768);
    for(auto& p:large.pixels)p=random()|0xff000000u;
    auto view=large.view();
    assert(imagePublish(&view,&s,L".",L"parallel",path,MAX_PATH,nullptr,0)==Ok&&!wcscmp(path,L".\\parallel.jpg"));
    s.format=0;
    assert(imageBuffer(&view,&s,&bytes,&count)==Ok&&count>1000000);
    CoTaskMemFree(bytes);
    WIN32_FIND_DATAW found;
    assert(FindFirstFileW(L".sy-*.tmp",&found)==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_FILE_NOT_FOUND);
    puts("Bounds, PNG, clipboard substitute, failed writes, name collisions and automatic JPEG OK");
}
