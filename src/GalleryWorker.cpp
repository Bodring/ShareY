// On-demand Windows OCR and gallery export. No network or persistent text cache.
#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include <windows.h>
#include <winstring.h>
#include <shcore.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <atomic>
#include <thread>
#include <vector>
#include "OcrWords.h"
#include "ImageOptions.h"
#include "GalleryWinRT.h"
#include "GalleryProtocol.h"

using Microsoft::WRL::ComPtr;
static_assert(sizeof(AlRequest)==1044);
static void check(HRESULT hr){if(FAILED(hr))throw hr;}
struct String {
    HSTRING value=nullptr;
    String()=default;
    explicit String(LPCWSTR s){check(WindowsCreateString(s,lstrlenW(s),&value));}
    String(const String&)=delete;
    String& operator=(const String&)=delete;
    ~String(){WindowsDeleteString(value);}
};
template<class T> static ComPtr<T> factory(LPCWSTR name,REFIID id){
    ComPtr<T> result;
    check(RoGetActivationFactory(String(name).value,id,reinterpret_cast<void**>(result.GetAddressOf())));
    return result;
}
template<class T> static ComPtr<T> query(IInspectable *object,REFIID id){
    ComPtr<T> result;
    check(object->QueryInterface(id,reinterpret_cast<void**>(result.GetAddressOf())));
    return result;
}
static thread_local ULONGLONG deadline;
static thread_local const std::atomic_bool *stop;
template<class T> static ComPtr<T> wait(const ComPtr<Operation<T>>& op){
    ComPtr<IAsyncInfo> info;
    check(op.As(&info));
    for(;;){
        AsyncStatus status;
        check(info->get_Status(&status));
        if(status!=AsyncStatus::Started)break;
        if((stop&&stop->load())||(deadline&&GetTickCount64()>=deadline)){
            info->Cancel();throw OCR_TIMEOUT;
        }
        Sleep(2);
    }
    ComPtr<T> result;
    check(op->results(&result));
    if(!result)throw E_FAIL;
    return result;
}

struct Recognizer {
    ComPtr<OcrEngine> engine;
    UINT32 maximum=0;
    void prepare(LPCWSTR tag,bool fallback=true){
        if(engine)return;
        auto ocr=factory<OcrStatics>(L"Windows.Media.Ocr.OcrEngine",iidOcrStatics);
        check(ocr->maxDimension(&maximum));
        auto languages=factory<LanguageFactory>(L"Windows.Globalization.Language",iidLanguageFactory);
        ComPtr<IInspectable> language;
        check(languages->create(String(tag).value,&language));
        check(ocr->create(language.Get(),&engine));
        if(!engine){
            if(!fallback)throw OCR_UNAVAILABLE;
            ComPtr<Languages> available;
            check(ocr->languages(&available));
            UINT32 count=0;
            check(available->size(&count));
            if(!count)throw OCR_UNAVAILABLE;
            check(available->at(0,language.ReleaseAndGetAddressOf()));
            check(ocr->create(language.Get(),&engine));
            if(!engine)throw OCR_UNAVAILABLE;
        }
    }
    ComPtr<OcrResult> read(Frame *frame,Transform *size){
        auto source=query<SoftwareFrame>(frame,iidSoftwareFrame);
        ComPtr<Operation<IInspectable>> bitmap;
        // BGRA8, ignore alpha, respect EXIF, no color conversion.
        check(source->bitmap(87,2,size,1,0,&bitmap));
        auto image=wait(bitmap);
        ComPtr<Operation<OcrResult>> recognition;
        check(engine->recognize(image.Get(),&recognition));
        return wait(recognition);
    }
};

static void encode(IStream *stream,BYTE *pixels,UINT width,UINT height,bool jpeg){
    ComPtr<IWICImagingFactory> wic;
    check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
    ComPtr<IWICBitmapEncoder> encoder;
    check(wic->CreateEncoder(jpeg?GUID_ContainerFormatJpeg:GUID_ContainerFormatPng,nullptr,&encoder));
    check(encoder->Initialize(stream,WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> options;
    check(encoder->CreateNewFrame(&frame,&options));
    if(jpeg){
        WCHAR name[]=L"ImageQuality";
        PROPBAG2 property{};property.pstrName=name;
        VARIANT quality{};quality.vt=VT_R4;quality.fltVal=0.92f;
        check(options->Write(1,&property,&quality));
        // Compact premultiplied BGRA onto white, in place. Destination never
        // overtakes the source. The entire buffer length was checked first.
        for(UINT i=0;i<width*height;i++){
            const UINT white=255-pixels[4*i+3];
            for(UINT c=0;c<3;c++)pixels[3*i+c]=static_cast<BYTE>(std::min(255u,white+pixels[4*i+c]));
        }
    }
    check(frame->Initialize(options.Get()));
    check(frame->SetSize(width,height));
    const auto expected=jpeg?GUID_WICPixelFormat24bppBGR:GUID_WICPixelFormat32bppBGRA;
    auto format=expected;
    check(frame->SetPixelFormat(&format));
    if(format!=expected)throw E_FAIL;
    UINT stride=(jpeg?3:4)*width;
    check(frame->WritePixels(height,stride,stride*height,pixels));
    check(frame->Commit());
    check(encoder->Commit());
    check(stream->Commit(STGC_DEFAULT));
}

static void saveCopy(const AlRequest& request,BYTE *data,UINT width,UINT height){
    const bool jpeg=request.limit<0;
    GUID id;
    check(CoCreateGuid(&id));
    WCHAR guid[40];
    if(!StringFromGUID2(id,guid,40))throw E_FAIL;
    std::wstring folder=request.value;
    if(folder.back()!=L'\\')folder+=L'\\';
    auto temp=folder+L"."+guid+L".tmp";
    std::wstring stem=PathFindFileNameW(request.path);
    stem=folder+stem.substr(0,stem.rfind(L'.'))+L"-"+std::to_wstring(std::abs(request.limit));
    ComPtr<IStream> stream;
    check(SHCreateStreamOnFileEx(temp.c_str(),STGM_WRITE|STGM_SHARE_EXCLUSIVE|STGM_FAILIFTHERE,
                                 FILE_ATTRIBUTE_NORMAL,TRUE,nullptr,&stream));
    try{
        encode(stream.Get(),data,width,height,jpeg);
        stream.Reset();
        for(int i=1;i<=10000;i++){
            auto target=stem+(i==1?L"":L" ("+std::to_wstring(i)+L")")+(jpeg?L".jpg":L".png");
            if(MoveFileW(temp.c_str(),target.c_str()))return;
            DWORD error=GetLastError();
            if(error!=ERROR_ALREADY_EXISTS&&error!=ERROR_FILE_EXISTS)break;
        }
        throw E_FAIL;
    }catch(...){stream.Reset();DeleteFileW(temp.c_str());throw;}
}

static std::wstring lineText(OcrResult *result){
    ComPtr<OcrLines> lines;
    check(result->lines(&lines));
    UINT32 count=0;check(lines->size(&count));
    std::wstring text;
    for(UINT32 i=0;i<count;i++){
        ComPtr<OcrLine> line;check(lines->at(i,&line));
        String value;check(line->text(&value.value));
        if(i)text+=L"\r\n";
        text+=WindowsGetStringRawBuffer(value.value,nullptr);
    }
    auto end=text.find_last_not_of(L" \t\r\n");
    if(end==std::wstring::npos)throw OCR_EMPTY;
    text.resize(end+1);
    return text;
}

#include "OcrStats.h"
#include "SecretBoxes.h"
static BYTE process(const AlRequest& request,Recognizer& ocr,LPCWSTR tag,std::wstring *fullText=nullptr,IStream *memory=nullptr,ScanReply *masks=nullptr){
    if(!fullText&&!masks&&!alValidRequest(&request))return AL_ERROR;
    ComPtr<IInspectable> input;
    if(memory)check(CreateRandomAccessStreamOverStream(memory,BSOS_DEFAULT,iidRandomStream,
                                          reinterpret_cast<void**>(input.GetAddressOf())));
    else check(CreateRandomAccessStreamOnFile(request.path,GENERIC_READ,iidRandomStream,
                                         reinterpret_cast<void**>(input.GetAddressOf())));
    auto decoders=factory<Decoders>(L"Windows.Graphics.Imaging.BitmapDecoder",iidDecoders);
    ComPtr<Operation<IInspectable>> decoding;
    check(decoders->create(input.Get(),&decoding));
    auto frame=query<Frame>(wait(decoding).Get(),iidFrame);
    UINT32 w,h,oriented;
    check(frame->width(&w));check(frame->height(&h));check(frame->orientedWidth(&oriented));
    if(!w||!h||UINT64(w)*h>128000000)return AL_ERROR;
    if(!request.limit)ocr.prepare(tag);
    const double limit=request.limit?std::abs(request.limit):ocr.maximum;
    double scale=std::min(1.,limit/std::max(w,h));
    if(!request.limit)scale=std::min(scale,std::sqrt(8000000./(double(w)*h)));
    auto scaled=[&](UINT32 n){
        return std::max(1u,static_cast<UINT32>(request.limit?std::nearbyint(n*scale):n*scale));
    };
    UINT32 width=scaled(w),height=scaled(h);
    ComPtr<IInspectable> object;
    check(RoActivateInstance(String(L"Windows.Graphics.Imaging.BitmapTransform").value,&object));
    auto size=query<Transform>(object.Get(),iidTransform);
    check(size->setWidth(width));check(size->setHeight(height));
    if(!request.limit){
        auto result=ocr.read(frame.Get(),size.Get());
        if(masks){detectSecrets(result.Get(),*masks,w,h,width,height);return AL_MATCH;}
        if(fullText){*fullText=lineText(result.Get());return AL_MATCH;}
        String value;check(result->text(&value.value));
        return alWords(WindowsGetStringRawBuffer(value.value,nullptr),request.value)?AL_MATCH:AL_MISS;
    }
    check(size->setInterpolation(3)); // Fant
    ComPtr<Operation<Pixels>> pixels;
    // BGRA8, premultiplied for JPEG or straight for PNG, EXIF and sRGB.
    check(frame->pixels(87,request.limit<0?0:1,size.Get(),1,1,&pixels));
    UINT32 count=0;
    BYTE *raw=nullptr;
    check(wait(pixels)->detach(&count,&raw));
    std::unique_ptr<BYTE,decltype(&CoTaskMemFree)> data(raw,CoTaskMemFree);
    if(!data||UINT64(width)*height*4!=count)return AL_ERROR;
    if(oriented!=w)std::swap(width,height);
    saveCopy(request,data.get(),width,height);
    return AL_MATCH;
}

static int recognizeFile(LPCWSTR path,LPCWSTR tag,bool fallback,std::wstring& text){
    try{
        deadline=GetTickCount64()+60000;
        AlRequest request{};
        text.clear();
        if(!path||wcslen(path)>=MAX_PATH||GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES)return OCR_NO_FILE;
        wcscpy_s(request.path,MAX_PATH,path);
        Recognizer ocr;ocr.prepare(tag,fallback);
        return process(request,ocr,tag,&text)==AL_MATCH?0:OCR_FAILED;
    }catch(decltype(OCR_EMPTY) error){return error;}
    catch(...){return OCR_FAILED;}
}

#include "OcrWindow.h"
#ifdef SHAREY_SCAN
#include "ScanWorker.h"
#endif

// Keep at most 96 results in this gallery worker, never on disk. A changed
// file cannot reuse text from a prior path, even after an atomic replacement.
struct SearchCache {
    struct Item {std::wstring path,text;BY_HANDLE_FILE_INFORMATION info;};
    std::vector<Item> entries;
    size_t next=0;
    static bool statFile(LPCWSTR path,BY_HANDLE_FILE_INFORMATION &info){
        HANDLE file=CreateFileW(path,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                                nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
        if(file==INVALID_HANDLE_VALUE)return false;
        bool ok=GetFileInformationByHandle(file,&info)&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY));
        CloseHandle(file);return ok;
    }
    static bool sameFile(const BY_HANDLE_FILE_INFORMATION &a,const BY_HANDLE_FILE_INFORMATION &b){
        return a.dwVolumeSerialNumber==b.dwVolumeSerialNumber&&a.nFileIndexHigh==b.nFileIndexHigh&&a.nFileIndexLow==b.nFileIndexLow&&
            a.nFileSizeHigh==b.nFileSizeHigh&&a.nFileSizeLow==b.nFileSizeLow&&CompareFileTime(&a.ftLastWriteTime,&b.ftLastWriteTime)==0;
    }
    BYTE lookup(const AlRequest &request,Recognizer &ocr,LPCWSTR tag){
        BY_HANDLE_FILE_INFORMATION before{},after{};
        if(!alValidRequest(&request)||!statFile(request.path,before))return AL_ERROR;
        for(auto &item:entries)if(item.path==request.path&&sameFile(item.info,before))
            return alWords(item.text.c_str(),request.value)?AL_MATCH:AL_MISS;
        std::wstring text;
        if(process(request,ocr,tag,&text)!=AL_MATCH||!statFile(request.path,after)||!sameFile(before,after))return AL_ERROR;
        bool match=alWords(text.c_str(),request.value);
        if(text.size()<=32768){
            Item item{request.path,std::move(text),after};
            if(entries.size()<96)entries.push_back(std::move(item));
            else{entries[next]=std::move(item);next=(next+1)%entries.size();}
        }
        return match?AL_MATCH:AL_MISS;
    }
};
static int run(HANDLE in,HANDLE out,LPCWSTR tag){
    SearchCache cache;
    Recognizer ocr;
    for(;;){
        AlRequest request{};
        DWORD offset=0,n=0;
        while(offset<sizeof(request)){
            if(!ReadFile(in,reinterpret_cast<BYTE*>(&request)+offset,sizeof(request)-offset,&n,nullptr))
                return !offset&&GetLastError()==ERROR_BROKEN_PIPE?0:1;
            if(!n)return offset?1:0;
            offset+=n;
        }
        BYTE result=AL_ERROR;
        try{result=request.limit?process(request,ocr,tag):cache.lookup(request,ocr,tag);}catch(...){}
        if(!WriteFile(out,&result,1,&n,nullptr)||n!=1)return 1;
    }
}
static int formatPreview(WCHAR **args,bool suppliedPixels=false){
    WCHAR *end=nullptr;
    auto section=wcstoull(args[2],&end,10);
    if(!section||end==args[2]||*end)return 2;
    const int low[]={0,1,0,1,100,0,0},high[]={2,100,9,100000,800,3,1};
    int p[7];
    for(int i=0;i<7;i++){
        long value=wcstol(args[3+i],&end,10);
        if(end==args[3+i]||*end||value<low[i]||value>high[i])return 2;
        p[i]=int(value);
    }
    output::Settings opt{p[0],p[1],p[2],p[3],p[4],p[5]};
    WCHAR photo[MAX_PATH];
    if(!suppliedPixels){
        DWORD n=GetModuleFileNameW(nullptr,photo,MAX_PATH);
        if(!n||n>=MAX_PATH||!PathRemoveFileSpecW(photo)||!PathAppendW(photo,L"Example.jpg"))return 3;
    }
    HMODULE dll=LoadLibraryExW(L"ImageExport.dll",nullptr,LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!dll)return 4;
    int result=5;
    if(suppliedPixels){
        using Preview=int (*)(HANDLE,const output::Settings*);
        auto run=reinterpret_cast<Preview>(GetProcAddress(dll,"imagePreviewPixels"));
        if(run)result=run(reinterpret_cast<HANDLE>(section),&opt);
    }else{
        using Preview=int (*)(HANDLE,LPCWSTR,const output::Settings*);
        auto run=reinterpret_cast<Preview>(GetProcAddress(dll,"imagePreview"));
        if(run)result=run(reinterpret_cast<HANDLE>(section),photo,&opt);
    }
    FreeLibrary(dll);
    return result;
}
static int copyMappedText(HANDLE pipe,LPCWSTR tag){
    OcrPixels data{};DWORD n=0;
    if(!ReadFile(pipe,&data,sizeof(data),&n,nullptr)||n!=sizeof(data)||!data.section||
       data.offset>960*560*4||data.bytes<33||data.bytes>256u*1024*1024)return OCR_FAILED;
    auto view=static_cast<const BYTE*>(MapViewOfFile(data.section,FILE_MAP_READ,0,0,data.offset+data.bytes));
    CloseHandle(data.section);
    if(!view)return OCR_FAILED;
    ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(view+data.offset,data.bytes));
    UnmapViewOfFile(view);
    if(!stream)return OCR_FAILED;
    std::wstring text;
    try{
        deadline=GetTickCount64()+60000;
        Recognizer ocr;
        if(process(AlRequest{},ocr,tag,&text,stream.Get())!=AL_MATCH)return OCR_FAILED;
    }catch(decltype(OCR_EMPTY) error){return error;}
    catch(...){return OCR_FAILED;}
    HWND owner=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,nullptr,nullptr);
    if(!owner)return OCR_BUSY;
    int status=copyText(owner,text,&data.sequence);
    DestroyWindow(owner);return status;
}
#ifdef SHAREY_VIEW
#include "Viewer.h"
#endif
static int dispatch(int argc,WCHAR **argv){
    if(argc==10&&!wcscmp(argv[1],L"--format-preview"))return formatPreview(argv);
    if(argc!=5)return 1;
#ifndef PREVIEW_SHIPPING
    if(!wcscmp(argv[1],L"--ocr-test")){
        std::wstring text;
        int error=recognizeFile(argv[2],argv[3],true,text);
        if(error)return 3;
        return FindStringOrdinal(FIND_FROMSTART,text.c_str(),-1,argv[4],-1,TRUE)<0?4:0;
    }
#endif
    HANDLE input=reinterpret_cast<HANDLE>(wcstoull(argv[2],nullptr,10));
    HANDLE output=reinterpret_cast<HANDLE>(wcstoull(argv[3],nullptr,10));
    if(GetFileType(input)!=FILE_TYPE_PIPE||GetFileType(output)!=FILE_TYPE_PIPE)return 1;
#ifdef SHAREY_SCAN
    if(!wcscmp(argv[1],L"--scan-area"))return runScan(input,argv[4]);
#endif
#ifdef SHAREY_VIEW
    if(!wcscmp(argv[1],L"--view"))return view::runViewer(input,output,argv[4]);
#endif
    if(!wcscmp(argv[1],L"--gallery-job"))return run(input,output,argv[4]);
    if(!wcscmp(argv[1],L"--ocr-pixels"))return copyMappedText(input,argv[4]);
    bool preview=!wcscmp(argv[1],L"--ocr");
    if(!preview&&wcscmp(argv[1],L"--ocr-copy"))return 1;
    OcrRequest request{};DWORD n=0;
    if(!ReadFile(input,&request,sizeof(request),&n,nullptr)||n!=sizeof(request)||
       !request.path[0]||request.path[MAX_PATH-1]||request.language>=6)return OCR_FAILED;
    CloseHandle(input);CloseHandle(output);
    if(preview)return showOcr(request,argv[4]);
    std::wstring text;
    int error=recognizeFile(request.path,argv[4],true,text);
    if(error)return error;
    HWND owner=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,nullptr,nullptr);
    if(!owner)return OCR_BUSY;
    int status=copyText(owner,text,&request.sequence);
    DestroyWindow(owner);
    return status;
}
int wmain(int argc,WCHAR **argv){
    if(FAILED(RoInitialize(RO_INIT_MULTITHREADED)))return OCR_FAILED;
    int code=OCR_FAILED;
    try{code=dispatch(argc,argv);}catch(...){}
    RoUninitialize();
    return code;
}
