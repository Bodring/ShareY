// No reads or writes to the desktop clipboard.
#define wmain unusedWorkerEntry
#include "../GalleryWorker.cpp"
#undef wmain
#include <cassert>

struct ClipboardMock {
    bool available;
    std::wstring& contents;
    bool open(HWND){return available;}
    DWORD sequence(){return 42;}
    bool put(HGLOBAL data){
        auto p=static_cast<LPCWSTR>(GlobalLock(data));
        assert(p);contents=p;
        GlobalUnlock(data);GlobalFree(data);
        return true;
    }
    void close(){}
};

int wmain(int argc,WCHAR **argv){
    assert(argc==2);
    assert(SUCCEEDED(RoInitialize(RO_INIT_MULTITHREADED)));
    std::wstring text;
    assert(recognizeFile(argv[1],L"en",false,text)==0&&alWords(text.c_str(),L"capture"));
    {
        Recognizer ocr;
        SearchCache cache;
        AlRequest request{};
        wcscpy_s(request.path,MAX_PATH,argv[1]);
        wcscpy_s(request.value,MAX_PATH,L"capture");
        assert(cache.lookup(request,ocr,L"en")==AL_MATCH);
        wcscpy_s(request.value,MAX_PATH,L"xyzunrelated");
        assert(cache.lookup(request,ocr,L"en")==AL_MISS&&cache.entries.size()==1);
        HANDLE f=CreateFileW(argv[1],GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        assert(f!=INVALID_HANDLE_VALUE);
        DWORD n=GetFileSize(f,nullptr),got=0;
        assert(n>0&&n<32*1024*1024);
        std::vector<BYTE> png(n);
        assert(ReadFile(f,png.data(),n,&got,nullptr)&&got==n);
        CloseHandle(f);
        ComPtr<IStream> stream;
        stream.Attach(SHCreateMemStream(png.data(),n));
        text.clear();
        assert(stream&&process(AlRequest{},ocr,L"en",&text,stream.Get())==AL_MATCH&&alWords(text.c_str(),L"capture"));
    }
    std::wstring saved=L"new content";
    ClipboardMock board{true,saved};
    DWORD expected=41;
    assert(copyText(nullptr,text,&expected,board)==OCR_CHANGED&&saved==L"new content");
    expected=42;board.available=false;
    assert(copyText(nullptr,text,&expected,board)==OCR_BUSY&&saved==L"new content");
    board.available=true;
    assert(copyText(nullptr,L"",&expected,board)==OCR_EMPTY&&saved==L"new content");
    assert(!copyText(nullptr,text,&expected,board)&&saved==text);
    assert(!copyText(nullptr,L"Первая\r\nSecond",nullptr,board)&&saved==L"Первая\r\nSecond");
    assert(recognizeFile(argv[1],L"zxx",false,text)==OCR_UNAVAILABLE);
    assert(recognizeFile(argv[1],L"zxx",true,text)==0);
    assert(recognizeFile(L"missing-image.invalid",L"en",true,text)==OCR_FAILED);
    RoUninitialize();
    puts("Native OCR, unsupported language, fallback, file errors, clipboard revisions and UTF-16 OK");
}
