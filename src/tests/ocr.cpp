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
    assert(recognizeFile(L"missing-image.invalid",L"en",true,text)==OCR_NO_FILE&&text.empty());
    assert(ocrSingleLine(L"\tнабор\r\n\n строк\t и\x00a0слов   ")==L"набор строк и слов");
    OcrStats marks=ocrStats(L"е\x0301 👩‍💻",L"ru");
    assert(marks.characters==3&&marks.words==1);
    assert(ocrStats(L"\r\n",L"en").characters==1);
    OcrStats chinese=ocrStats(L"你好世界",L"zh-Hans");
    assert(chinese.characters==4&&chinese.words>0&&chinese.words<=4);
    OcrStats big=ocrStats(std::wstring(200000,L'Ж'),L"ru");
    assert(big.characters==200000&&big.words==1);
    OcrRequest options{};OcrDialog dialog(options);
    dialog.window=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,620,460,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(dialog.window);dialog.create(0);
    assert(!IsWindowEnabled(dialog.copy)&&!IsWindowEnabled(dialog.flat));
    dialog.text=L"Первая\r\n\tСтрока";dialog.error=0;dialog.display();
    assert(IsWindowEnabled(dialog.copy)&&dialog.visible==dialog.text);
    dialog.message(WM_COMMAND,13,0);
    assert(dialog.visible==L"Первая Строка"&&GetWindowTextLengthW(dialog.counts)>0);
    assert(!copyText(nullptr,dialog.visible,nullptr,board)&&saved==L"Первая Строка");
    dialog.message(WM_COMMAND,13,0);assert(dialog.visible==L"Первая\r\n\tСтрока");
    dialog.error=OCR_EMPTY;dialog.display();assert(!GetWindowTextLengthW(dialog.counts)&&!IsWindowEnabled(dialog.copy)&&dialog.visible.empty());
    DestroyWindow(dialog.window);
    puts("Counts, graphemes, single line, restored CRLF, unavailable and empty state OK");
    RoUninitialize();
    puts("Native OCR, unsupported language, fallback, file errors, clipboard revisions and UTF-16 OK");
}
