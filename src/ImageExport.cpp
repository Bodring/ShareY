// Shared by the capture bridge and the settings preview. The DLL never
// initializes a managed runtime, reads preferences or holds source pixels.
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <string>
#include "ExportPng.h"
#include "ImageOptions.h"
#include "ShotClipboard.h"

#define API extern "C" __declspec(dllexport)
namespace output {
using Microsoft::WRL::ComPtr;
static void check(HRESULT hr){if(FAILED(hr))throw CodecError;}
struct Apartment {
    HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    Apartment(){if(hr!=RPC_E_CHANGED_MODE)check(hr);}
    ~Apartment(){if(SUCCEEDED(hr))CoUninitialize();}
};
static ComPtr<IWICImagingFactory> factory(){
    ComPtr<IWICImagingFactory> f;
    check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)));
    return f;
}
static void jpeg(IStream *stream,Pixels src,int quality){
    auto wic=factory();
    ComPtr<IWICBitmapEncoder> encoder;
    check(wic->CreateEncoder(GUID_ContainerFormatJpeg,nullptr,&encoder));
    check(encoder->Initialize(stream,WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    ComPtr<IPropertyBag2> options;
    check(encoder->CreateNewFrame(&frame,&options));
    WCHAR name[]=L"ImageQuality";
    PROPBAG2 prop{};prop.pstrName=name;
    VARIANT q{};q.vt=VT_R4;q.fltVal=quality/100.f;
    check(options->Write(1,&prop,&q));
    check(frame->Initialize(options.Get()));
    check(frame->SetSize(src.w,src.h));
    auto format=GUID_WICPixelFormat24bppBGR;
    check(frame->SetPixelFormat(&format));
    if(format!=GUID_WICPixelFormat24bppBGR)throw CodecError;
    std::vector<BYTE> row(src.w*3);
    for(int y=0;y<src.h;y++){
        auto p=reinterpret_cast<const BYTE*>(src.row(y));
        for(int x=0;x<src.w;x++){
            unsigned white=src.opaque?0:255-p[x*4+3];
            for(int k=0;k<3;k++)row[3*x+k]=BYTE(std::min(255u,p[x*4+k]+white));
        }
        check(frame->WritePixels(1,UINT(row.size()),UINT(row.size()),row.data()));
    }
    check(frame->Commit());check(encoder->Commit());
}
static uint64_t length(IStream *stream){
    STATSTG stat{};
    check(stream->Stat(&stat,STATFLAG_NONAME));
    return stat.cbSize.QuadPart;
}
struct OverThreshold {};
// Stop the PNG trial as soon as the encoded length exceeds the decimal
// KB threshold. Restart at byte zero in the same private staging stream.
static void validate(Pixels src,Settings opt){
    if(opt.format<0||opt.format>2||opt.threshold<1||opt.threshold>100000||
       opt.quality<1||opt.quality>100||opt.compression<0||opt.compression>9)throw Invalid;
    sizeFor(src,opt.percent,opt.filter,true);
    if(opt.percent!=100&&opt.format!=0)throw Invalid;
}
// cached is the immutable PNG encoded for the same capture's clipboard/preview.
static bool encode(IStream *stream,Pixels src,Settings opt,const BYTE *cached=nullptr,int bytes=0){
    validate(src,opt);
    if(cached){
        if(bytes<50||opt.percent!=100||opt.format==1)throw Invalid;
        if(!syUseJpeg(opt.format,bytes,opt.threshold)){
            ULONG n=0;
            if(FAILED(stream->Write(cached,ULONG(bytes),&n))||n!=ULONG(bytes))throw WriteError;
            return false;
        }
    }else if(opt.format!=1){
        uint64_t total=0;
        try{
            png(src,opt.percent,opt.filter,opt.compression,[&](const BYTE *bytes,size_t count){
                total+=count;
                if(syUseJpeg(opt.format,total,opt.threshold))throw OverThreshold{};
                ULONG n=0;
                if(FAILED(stream->Write(bytes,ULONG(count),&n))||n!=count)throw WriteError;
            });
            return false;
        }catch(const OverThreshold&){
            check(stream->Seek({},STREAM_SEEK_SET,nullptr));check(stream->SetSize({}));
        }
    }
    jpeg(stream,src,opt.quality);
    return true;
}
template<class Action> static int guarded(Action action)noexcept{
    try{action();return Ok;}
    catch(Status error){return error;}
    catch(const std::bad_alloc&){return TooLarge;}
    catch(...){return CodecError;}
}
static void resize(Pixels src,Pixels dst,int percent,int filter){
    auto size=sizeFor(src,percent,filter,false);
    if(!dst.valid()||dst.w!=size.width||dst.h!=size.height||src.opaque!=dst.opaque)throw Invalid;
    Rows rows(src,size,filter);
    for(int y=0;y<dst.h;y++)rows.render(y,dst.row(y));
}
static void publish(Pixels src,Settings opt,LPCWSTR directory,LPCWSTR stem,LPWSTR path,int capacity,const BYTE *cached,int bytes){
    if(!directory||!*directory||!stem||!*stem||wcspbrk(stem,L"\\/:*?\"<>|")||!path||capacity<2)throw Invalid;
    Apartment apartment;
    std::wstring folder=directory;
    if(folder.back()!=L'\\')folder+=L'\\';
    GUID id;WCHAR guid[40];check(CoCreateGuid(&id));
    if(!StringFromGUID2(id,guid,40))throw WriteError;
    auto temporary=folder+L".sy-"+guid+L".tmp";
    ComPtr<IStream> stream;
    if(FAILED(SHCreateStreamOnFileEx(temporary.c_str(),STGM_WRITE|STGM_SHARE_EXCLUSIVE|STGM_FAILIFTHERE,
                                    FILE_ATTRIBUTE_NORMAL,TRUE,nullptr,&stream)))throw WriteError;
    try{
        bool jpg=encode(stream.Get(),src,opt,cached,bytes);
        if(FAILED(stream->Commit(STGC_DEFAULT))||length(stream.Get())<50)throw WriteError;
        stream.Reset();
        for(int i=1;i<=9999;i++){
            std::wstring target=folder+stem;
            if(i>1)target+=L" ("+std::to_wstring(i)+L")";
            target+=jpg?L".jpg":L".png";
            if(target.size()>=size_t(capacity))throw WriteError;
            if(MoveFileW(temporary.c_str(),target.c_str())){
                std::memcpy(path,target.c_str(),(target.size()+1)*sizeof(WCHAR));
                return;
            }
            DWORD error=GetLastError();
            if(error!=ERROR_ALREADY_EXISTS&&error!=ERROR_FILE_EXISTS)throw WriteError;
        }
        throw Collision;
    }catch(...){stream.Reset();DeleteFileW(temporary.c_str());throw;}
}
} // namespace output

using namespace output;
API int imageSize(int w,int h,int percent,int stream,SYOutputSize *out){
    if(!out||w<1||h<1||percent<100||percent>800)return Invalid;
    *out=syOutputSize(w,h,percent,stream);
    return out->width?Ok:syOutputSize(w,h,percent,1).width?BufferLimit:TooLarge;
}
API int imageResize(const Pixels *src,const Pixels *dst,int percent,int filter){
    if(!src||!dst)return Invalid;
    return guarded([&]{resize(*src,*dst,percent,filter);});
}
API int imageThumbnail(const Pixels *src,const Pixels *dst){
    if(!src||!dst)return Invalid;
    return guarded([&]{thumbnail(*src,*dst);});
}
API int imagePublish(const Pixels *src,const Settings *opt,LPCWSTR folder,LPCWSTR name,LPWSTR path,int capacity,const BYTE *cached,int bytes){
    if(!src||!opt)return Invalid;
    return guarded([&]{publish(*src,*opt,folder,name,path,capacity,cached,bytes);});
}
API UINT64 imageClipboard(HWND owner,const BYTE *png,DWORD size,const Pixels *src){
    if(!src||!src->valid()||!png||!size)return 0;
    // Standalone capture commands have no tray window to own the clipboard.
    HWND temporary=nullptr;
    if(!IsWindow(owner)){
        temporary=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(!temporary)return 0;
        owner=temporary;
    }
    auto revision=copyShotPixels(owner,png,size,reinterpret_cast<const BYTE*>(src->data),src->w,src->h,src->stride);
    if(temporary)DestroyWindow(temporary);
    return revision;
}
// Return a single immutable buffer to the caller. The caller releases it
// with CoTaskMemFree for the original exports. imagePngBuffer owns
// a page reservation instead, released with VirtualFree(MEM_RELEASE).
static int encodedBuffer(const Pixels *src,const Settings *opt,BYTE **data,int *bytes,bool simple,bool pages=false){
    if(!src||!opt||!data||!bytes)return Invalid;
    *data=nullptr;*bytes=0;
    if(pages&&opt->format!=0)return Invalid;
    return guarded([&]{
        if(opt->format==0){
            validate(*src,*opt);
            size_t capacity=0,length=0,limit=INT_MAX,page=0;
            BYTE *buffer=nullptr;
            if(pages){
                auto size=sizeFor(*src,opt->percent,opt->filter,true);
                auto raw=size_t(1+size.width*(src->opaque?3:4))*size.height;
                // Incompressible DEFLATE blocks are stored verbatim. Allow
                // 64 extra bytes per block for alignment and IDAT framing.
                limit=std::min(limit,raw+64*(raw/Deflate::block+1)+1024);
                SYSTEM_INFO info;GetSystemInfo(&info);page=info.dwPageSize;
                // Even a full buffer ends at an uncommitted page. Reserving
                // this address range does not commit the potentially large PNG.
                buffer=static_cast<BYTE*>(VirtualAlloc(nullptr,limit+page,MEM_RESERVE,PAGE_NOACCESS));
                if(!buffer)throw TooLarge;
            }
            try{
                png(*src,opt->percent,opt->filter,opt->compression,[&](const BYTE *chunk,size_t n){
                    if(n>limit-length)throw TooLarge;
                    if(pages&&length+n>capacity){
                        size_t step=length+n<=page?page:65536;
                        auto next=std::min(limit,(length+n+step-1)&~(step-1));
                        if(!VirtualAlloc(buffer+capacity,next-capacity,MEM_COMMIT,PAGE_READWRITE))throw TooLarge;
                        capacity=next;
                    }else if(length+n>capacity){
                        capacity=std::min<size_t>(INT_MAX,std::max({length+n,capacity+capacity/2,size_t(4096)}));
                        auto next=static_cast<BYTE*>(CoTaskMemRealloc(buffer,capacity));
                        if(!next)throw TooLarge;
                        buffer=next;
                    }
                    std::memcpy(buffer+length,chunk,n);
                    length+=n;
                },simple);
                if(pages){
                    if(!length)throw CodecError;
                    // Return unused capacity, then make the shared PNG immutable.
                    // SKData, the file writer and the clipboard all read this copy.
                    size_t used=(length+page-1)&~(page-1);
                    if(used<capacity&&!VirtualFree(buffer+used,capacity-used,MEM_DECOMMIT))throw CodecError;
                    DWORD old;
                    if(!VirtualProtect(buffer,length,PAGE_READONLY,&old))throw CodecError;
                }
            }catch(...){
                if(pages)VirtualFree(buffer,0,MEM_RELEASE);else CoTaskMemFree(buffer);
                throw;
            }
            *data=buffer;*bytes=int(length);
            return;
        }
        Apartment apartment;
        ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(nullptr,0));
        if(!stream)throw TooLarge;
        encode(stream.Get(),*src,*opt);
        auto n=length(stream.Get());
        if(!n||n>INT_MAX)throw TooLarge;
        check(stream->Seek({},STREAM_SEEK_SET,nullptr));
        auto buffer=static_cast<BYTE*>(CoTaskMemAlloc(size_t(n)));
        if(!buffer)throw TooLarge;
        ULONG read=0;
        if(FAILED(stream->Read(buffer,ULONG(n),&read))||read!=n){CoTaskMemFree(buffer);throw CodecError;}
        *data=buffer;*bytes=int(n);
    });
}
API int imagePngBuffer(const Pixels *src,const Settings *opt,BYTE **data,int *bytes,int quick){
    return encodedBuffer(src,opt,data,bytes,quick!=0,true);
}
API int imageBuffer(const Pixels *src,const Settings *opt,BYTE **data,int *bytes){
    return encodedBuffer(src,opt,data,bytes,false);
}
API int imageBufferFast(const Pixels *src,const Settings *opt,BYTE **data,int *bytes){
    return encodedBuffer(src,opt,data,bytes,true);
}

// One-shot format preview runs in the native worker with an inherited
// section, and uses the exact same encoder and threshold as file output.
namespace output {
struct Bitmap {
    int w,h;
    std::vector<uint32_t> pixels;
    Bitmap(int width,int height):w(width),h(height),pixels(size_t(w)*h){}
    Pixels view(){return {pixels.data(),pixels.size()*4,w,h,w*4,1};}
};
static void decode(IWICImagingFactory *wic,IWICBitmapDecoder *decoder,Pixels target,bool crop){
    ComPtr<IWICBitmapFrameDecode> frame;check(decoder->GetFrame(0,&frame));
    UINT w,h;check(frame->GetSize(&w,&h));
    if(!w||!h||uint64_t(w)*h>64000000)throw Invalid;
    ComPtr<IWICBitmapSource> source=frame;
    if(crop){
        double scale=std::min(double(w)/target.w,double(h)/target.h);
        int cw=std::max(1,int(target.w*scale+.5)),ch=std::max(1,int(target.h*scale+.5));
        WICRect box={(int(w)-cw)/2,(int(h)-ch)/2,cw,ch};
        ComPtr<IWICBitmapClipper> clip;check(wic->CreateBitmapClipper(&clip));
        check(clip->Initialize(frame.Get(),&box));source=clip;
    }
    ComPtr<IWICBitmapScaler> scaler;check(wic->CreateBitmapScaler(&scaler));
    check(scaler->Initialize(source.Get(),target.w,target.h,WICBitmapInterpolationModeLinear));
    ComPtr<IWICFormatConverter> convert;check(wic->CreateFormatConverter(&convert));
    check(convert->Initialize(scaler.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
    check(convert->CopyPixels(nullptr,target.stride,UINT(target.bytes),reinterpret_cast<BYTE*>(target.data)));
}
static void preview(IWICImagingFactory *wic,void *mapping,LPCWSTR example,Settings opt,int w,int h){
    auto header=static_cast<uint32_t*>(mapping);
    Pixels src={header+4,size_t(w)*h*4,w,h,w*4,1},dst=src;dst.data+=w*h;
    if(example){
        ComPtr<IWICBitmapDecoder> photo;
        check(wic->CreateDecoderFromFilename(example,nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&photo));
        decode(wic,photo.Get(),src,true);
    }else{
        // The desktop preview supplies an opaque, fixed-size test pattern
        // in the first plane. Windows text rendering can clear the high byte.
        for(int i=0;i<w*h;i++)src.data[i]|=0xff000000u;
    }
    auto size=sizeFor(src,opt.percent,opt.filter,true);
    ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(nullptr,0));
    if(!stream)throw TooLarge;
    bool jpg;
    if(opt.percent!=100&&opt.format!=0){
        Bitmap scaled(size.width,size.height);
        resize(src,scaled.view(),opt.percent,opt.filter);
        opt.percent=100;
        jpg=encode(stream.Get(),scaled.view(),opt);
    }else jpg=encode(stream.Get(),src,opt);
    auto n=length(stream.Get());
    check(stream->Seek({},STREAM_SEEK_SET,nullptr));
    ComPtr<IWICBitmapDecoder> decoded;
    check(wic->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoded));
    decode(wic,decoded.Get(),dst,false);
    header[0]=uint32_t(n);header[1]=jpg;header[2]=size.width;header[3]=size.height;
}
}
static int previewSection(HANDLE section,LPCWSTR example,const Settings *opt){
    if(!section||!opt)return Invalid;
    const int width=example?336:672,height=example?144:288;
    void *mapping=MapViewOfFile(section,FILE_MAP_WRITE,0,0,16+2*width*height*4);
    if(!mapping)return Invalid;
    int status=guarded([&]{
        Apartment apartment;
        auto wic=factory();
        preview(wic.Get(),mapping,example,*opt,width,height);
    });
    UnmapViewOfFile(mapping);
    return status;
}
API int imagePreview(HANDLE section,LPCWSTR example,const Settings *opt){
    return example?previewSection(section,example,opt):Invalid;
}
API int imagePreviewPixels(HANDLE section,const Settings *opt){
    return previewSection(section,nullptr,opt);
}
