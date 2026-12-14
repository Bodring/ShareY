// On-demand gallery worker. No CLR, GUI, network or persistent text cache.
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
template<class T> static ComPtr<T> wait(const ComPtr<Operation<T>>& op){
    ComPtr<IAsyncInfo> info;
    check(op.As(&info));
    for(;;){
        AsyncStatus status;
        check(info->get_Status(&status));
        if(status!=AsyncStatus::Started)break;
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
    void prepare(LPCWSTR tag){
        if(engine)return;
        auto ocr=factory<OcrStatics>(L"Windows.Media.Ocr.OcrEngine",iidOcrStatics);
        check(ocr->maxDimension(&maximum));
        auto languages=factory<LanguageFactory>(L"Windows.Globalization.Language",iidLanguageFactory);
        ComPtr<IInspectable> language;
        check(languages->create(String(tag).value,&language));
        check(ocr->create(language.Get(),&engine));
        if(!engine){
            ComPtr<Languages> available;
            check(ocr->languages(&available));
            UINT32 count=0;
            check(available->size(&count));
            if(!count)throw E_FAIL;
            check(available->at(0,language.ReleaseAndGetAddressOf()));
            check(ocr->create(language.Get(),&engine));
            if(!engine)throw E_FAIL;
        }
    }
    BYTE match(Frame *frame,Transform *size,LPCWSTR words){
        auto source=query<SoftwareFrame>(frame,iidSoftwareFrame);
        ComPtr<Operation<IInspectable>> bitmap;
        // BGRA8, ignore alpha, respect EXIF, no color conversion.
        check(source->bitmap(87,2,size,1,0,&bitmap));
        auto image=wait(bitmap);
        ComPtr<Operation<OcrResult>> recognition;
        check(engine->recognize(image.Get(),&recognition));
        String result;
        check(wait(recognition)->text(&result.value));
        return alWords(WindowsGetStringRawBuffer(result.value,nullptr),words)?AL_MATCH:AL_MISS;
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

static BYTE process(const AlRequest& request,Recognizer& ocr,LPCWSTR tag){
    if(!alValidRequest(&request))return AL_ERROR;
    ComPtr<IInspectable> input;
    check(CreateRandomAccessStreamOnFile(request.path,GENERIC_READ,iidRandomStream,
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
    if(!request.limit)return ocr.match(frame.Get(),size.Get(),request.value);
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

static int run(HANDLE in,HANDLE out,LPCWSTR tag){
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
        try{result=process(request,ocr,tag);}catch(...){}
        if(!WriteFile(out,&result,1,&n,nullptr)||n!=1)return 1;
    }
}
int wmain(int argc,WCHAR **argv){
    if(argc!=5||wcscmp(argv[1],L"--gallery-job"))return 1;
    HANDLE input=reinterpret_cast<HANDLE>(wcstoull(argv[2],nullptr,10));
    HANDLE output=reinterpret_cast<HANDLE>(wcstoull(argv[3],nullptr,10));
    if(GetFileType(input)!=FILE_TYPE_PIPE||GetFileType(output)!=FILE_TYPE_PIPE)return 1;
    if(FAILED(RoInitialize(RO_INIT_MULTITHREADED)))return 1;
    int code=run(input,output,argv[4]);
    RoUninitialize();
    return code;
}
