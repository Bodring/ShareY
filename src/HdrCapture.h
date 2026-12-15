#pragma once
#include <d3d11.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include "HdrPixels.h"

namespace hdr {
using Microsoft::WRL::ComPtr;
using sdr::Box;

// Load the graphics stack only for an HDR probe. Never search the working
// directory for system DLLs. All COM objects die before their module.
struct Library {
    HMODULE module;
    explicit Library(LPCWSTR name):module(LoadLibraryExW(name,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){}
    ~Library(){if(module)FreeLibrary(module);}
    template<typename T> T get(const char *name)const{
        return module?reinterpret_cast<T>(GetProcAddress(module,name)):nullptr;
    }
};
struct Stats {
    int outputs,fp16,pq,failed;
    HRESULT error;
    void failure(HRESULT hr){failed++;if(!error)error=hr;}
};
static_assert(sizeof(Stats)==20);

static float whiteScale(LPCWSTR device){
    DISPLAYCONFIG_PATH_INFO paths[64];
    DISPLAYCONFIG_MODE_INFO modes[256];
    UINT32 n=64,m=256;
    if(QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&n,paths,&m,modes,nullptr)||n>64)return 1;
    for(UINT i=0;i<n;i++){
        const auto& p=paths[i];
        DISPLAYCONFIG_SOURCE_DEVICE_NAME name{};
        name.header={DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME,sizeof(name),p.sourceInfo.adapterId,p.sourceInfo.id};
        if(DisplayConfigGetDeviceInfo(&name.header)||lstrcmpiW(name.viewGdiDeviceName,device))continue;
        DISPLAYCONFIG_SDR_WHITE_LEVEL level{};
        level.header={DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL,sizeof(level),p.targetInfo.adapterId,p.targetInfo.id};
        if(!DisplayConfigGetDeviceInfo(&level.header)&&level.SDRWhiteLevel>=1000&&level.SDRWhiteLevel<=125000)
            return level.SDRWhiteLevel/1000.f;
    }
    return 1;
}

struct Acquired {
    IDXGIOutputDuplication *dup;
    bool held=false;
    ~Acquired(){if(held)dup->ReleaseFrame();}
    HRESULT next(ID3D11Texture2D **texture){
        // A pointer-only event is not a new desktop image.
        for(int attempt=0;attempt<3;attempt++){
            DXGI_OUTDUPL_FRAME_INFO info{};
            ComPtr<IDXGIResource> resource;
            HRESULT hr=dup->AcquireNextFrame(160,&info,&resource);
            if(hr==DXGI_ERROR_WAIT_TIMEOUT)continue;
            if(FAILED(hr))return hr;
            held=true;
            if(info.LastPresentTime.QuadPart&&resource)return resource->QueryInterface(IID_PPV_ARGS(texture));
            resource.Reset();
            hr=dup->ReleaseFrame();held=false;
            if(FAILED(hr))return hr;
        }
        return DXGI_ERROR_WAIT_TIMEOUT;
    }
};
struct Unmap {
    ID3D11DeviceContext *context;
    ID3D11Texture2D *texture;
    ~Unmap(){context->Unmap(texture,0);}
};

constexpr DXGI_FORMAT formats[]={DXGI_FORMAT_R16G16B16A16_FLOAT,DXGI_FORMAT_R10G10B10A2_UNORM,
                                 DXGI_FORMAT_B8G8R8A8_UNORM};
static HRESULT correct(ID3D11Device *device,ID3D11DeviceContext *context,ID3D11Texture2D *surface,
                       const DXGI_OUTPUT_DESC1& desc,Box area,RECT clip,uint32_t *dst,Stats& stats){
    HRESULT hr;
    D3D11_TEXTURE2D_DESC texture{};
    surface->GetDesc(&texture);
    int bpp=texture.Format==formats[0]?8:texture.Format==formats[1]?4:0;
    // Never interpret an already-clipped 8-bit surface as a corrected HDR frame.
    if(!bpp||texture.SampleDesc.Count!=1)return DXGI_ERROR_UNSUPPORTED;
    const RECT& screen=desc.DesktopCoordinates;
    int width=int(int64_t(screen.right)-screen.left),height=int(int64_t(screen.bottom)-screen.top);
    int turn=int(desc.Rotation)-int(DXGI_MODE_ROTATION_IDENTITY);
    if(turn<0||turn>3||!syScreenSurfaceBytes(width,height,bpp)||
       texture.Width!=UINT(turn%2?height:width)||texture.Height!=UINT(turn%2?width:height))
        return DXGI_ERROR_ACCESS_LOST;
    Region target{clip.left-area.x,clip.top-area.y,clip.right-clip.left,clip.bottom-clip.top};
    Region crop=textureCrop({clip.left-screen.left,clip.top-screen.top,target.w,target.h},width,height,turn);
    if(!fits(crop,int(texture.Width),int(texture.Height))||!fits(target,area.w,area.h))return E_INVALIDARG;
    // Only read back the requested intersection. The mapped rows go straight
    // into the final DIB, without allocating another pair of desktop images.
    D3D11_TEXTURE2D_DESC staging{};
    staging.Width=crop.w;staging.Height=crop.h;
    staging.MipLevels=staging.ArraySize=staging.SampleDesc.Count=1;
    staging.Format=texture.Format;staging.Usage=D3D11_USAGE_STAGING;
    staging.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> copy;
    hr=device->CreateTexture2D(&staging,nullptr,&copy);
    if(FAILED(hr))return hr;
    D3D11_BOX rect{UINT(crop.x),UINT(crop.y),0,UINT(crop.x+crop.w),UINT(crop.y+crop.h),1};
    context->CopySubresourceRegion(copy.Get(),0,0,0,0,surface,0,&rect);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    hr=context->Map(copy.Get(),0,D3D11_MAP_READ,0,&mapped);
    if(FAILED(hr))return hr;
    Unmap lock{context,copy.Get()};
    Source src{static_cast<const uint8_t*>(mapped.pData),uint64_t(mapped.RowPitch)*crop.h,
               mapped.RowPitch,crop.w,crop.h,bpp,turn};
    if(!convert(src,dst,area.w,area.h,target,whiteScale(desc.DeviceName),desc.MaxLuminance))return E_INVALIDARG;
    if(bpp==8)stats.fp16++;else stats.pq++;
    return S_OK;
}

// Prepare DXGI before sampling the GDI desktop. Acquire every intersecting
// output before doing any CPU conversion so a slow first monitor does not
// delay sampling the next. Only one staging texture exists at a time.
class Session {
    Library dxgi{L"dxgi.dll"},d3d{L"d3d11.dll"};
    struct Output {
        DXGI_OUTPUT_DESC1 desc{};
        RECT clip{};
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        ComPtr<IDXGIOutputDuplication> dup;
        Acquired lease{};
        ComPtr<ID3D11Texture2D> surface;
    } outputs[64];
    unsigned count=0;
    Stats& stats;
public:
    Session(Box area,Stats& report):stats(report){
        auto factoryFn=dxgi.get<decltype(&CreateDXGIFactory1)>("CreateDXGIFactory1");
        auto deviceFn=d3d.get<decltype(&D3D11CreateDevice)>("D3D11CreateDevice");
        if(!factoryFn||!deviceFn){stats.failure(E_NOINTERFACE);return;}
        ComPtr<IDXGIFactory1> factory;
        HRESULT hr=factoryFn(IID_PPV_ARGS(&factory));
        if(FAILED(hr)){stats.failure(hr);return;}
        RECT requested{area.x,area.y,area.x+area.w,area.y+area.h};
        for(UINT i=0;i<64;i++){
            ComPtr<IDXGIAdapter1> adapter;
            hr=factory->EnumAdapters1(i,&adapter);
            if(hr==DXGI_ERROR_NOT_FOUND)break;
            if(FAILED(hr)){stats.failure(hr);break;}
            ComPtr<ID3D11Device> device;
            ComPtr<ID3D11DeviceContext> context;
            for(UINT j=0;j<64;j++){
                ComPtr<IDXGIOutput> output;
                hr=adapter->EnumOutputs(j,&output);
                if(hr==DXGI_ERROR_NOT_FOUND)break;
                if(FAILED(hr)){stats.failure(hr);break;}
                ComPtr<IDXGIOutput6> advanced;
                hr=output.As(&advanced);
                if(FAILED(hr)){stats.failure(hr);continue;}
                DXGI_OUTPUT_DESC1 desc{};
                hr=advanced->GetDesc1(&desc);
                if(FAILED(hr)){stats.failure(hr);continue;}
                RECT clip;
                if(!desc.AttachedToDesktop||desc.ColorSpace!=DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020||
                   !IntersectRect(&clip,&requested,&desc.DesktopCoordinates))continue;
                stats.outputs++;
                if(!device){
                    hr=deviceFn(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context);
                    if(FAILED(hr)){stats.failure(hr);break;}
                }
                if(count>=ARRAYSIZE(outputs)){stats.failure(E_BOUNDS);return;}
                auto& slot=outputs[count];
                hr=advanced->DuplicateOutput1(device.Get(),0,ARRAYSIZE(formats),formats,&slot.dup);
                if(FAILED(hr)){stats.failure(hr);continue;}
                slot.lease.dup=slot.dup.Get();
                slot.device=device;slot.context=context;
                slot.desc=desc;slot.clip=clip;
                count++;
            }
        }
    }
    void apply(Box area,uint32_t *dst){
        for(unsigned i=0;i<count;i++){
            auto& slot=outputs[i];
            HRESULT hr=slot.lease.next(slot.surface.GetAddressOf());
            if(FAILED(hr))stats.failure(hr);
        }
        for(unsigned i=0;i<count;i++){
            auto& slot=outputs[i];
            if(!slot.surface)continue;
            HRESULT hr=correct(slot.device.Get(),slot.context.Get(),slot.surface.Get(),
                               slot.desc,area,slot.clip,dst,stats);
            if(FAILED(hr))stats.failure(hr);
        }
    }
};
}
