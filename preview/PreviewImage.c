// Decode directly into the final bitmap. The worker owns a validated read
// handle for the lifetime of this call. Never reopen the file by its name.
#define _WIN32_WINNT 0x0A00
#define COBJMACROS
#include <windows.h>
#include <wincodec.h>
#include "PreviewBlur.h"
#include "PreviewCatalog.h"

#define PV_TRY(expr) do { if(FAILED(expr))goto done; } while(0)
static BOOL decodePixels(HANDLE file,BYTE *memory,UINT length,UINT format,UINT srcWidth,UINT srcHeight,
    UINT x,UINT y,UINT cropWidth,UINT cropHeight,UINT width,UINT height,UINT stride,UINT capacity,BYTE *pixels){
    LARGE_INTEGER bytes;bytes.QuadPart=length;
    if((file&&!GetFileSizeEx(file,&bytes))||(!file&&(!memory||length>64u*1024u*1024u))||!pixels||!width||!height||!srcWidth||!srcHeight||
        srcWidth>100000||srcHeight>100000||(UINT64)srcWidth*srcHeight>100000000||
        x>=srcWidth||y>=srcHeight||cropWidth>srcWidth-x||cropHeight>srcHeight-y||
        width>cropWidth||height>cropHeight||stride<width*4u||
        (UINT64)stride*height!=capacity||
        bytes.QuadPart<16||bytes.QuadPart>256ll*1024*1024)return FALSE;
    const CLSID *codec=format==1?&CLSID_WICJpegDecoder:format==2?&CLSID_WICPngDecoder:
                       format==3?&CLSID_WICGifDecoder:NULL;
    if(!codec)return FALSE;
    HRESULT init=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    if(FAILED(init)&&init!=RPC_E_CHANGED_MODE)return FALSE;
    BOOL ok=FALSE;
    IWICImagingFactory *factory=NULL;
    IWICStream *input=NULL;
    IWICBitmapDecoder *decoder=NULL;
    IWICBitmapFrameDecode *frame=NULL;
    IWICBitmapClipper *clipper=NULL;
    IWICBitmapScaler *scaler=NULL;
    IWICFormatConverter *converter=NULL;
    HANDLE map=file?CreateFileMappingW(file,NULL,PAGE_READONLY,0,0,NULL):NULL;
    BYTE *raw=map?MapViewOfFile(map,FILE_MAP_READ,0,0,0):memory;
    if(!raw)goto done;
    PV_TRY(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory,(void**)&factory));
    PV_TRY(IWICImagingFactory_CreateStream(factory,&input));
    PV_TRY(IWICStream_InitializeFromMemory(input,raw,(DWORD)bytes.QuadPart));
    PV_TRY(CoCreateInstance(codec,NULL,CLSCTX_INPROC_SERVER,&IID_IWICBitmapDecoder,(void**)&decoder));
    PV_TRY(IWICBitmapDecoder_Initialize(decoder,(IStream*)input,WICDecodeMetadataCacheOnDemand));
    PV_TRY(IWICBitmapDecoder_GetFrame(decoder,0,&frame));
    UINT w=0,h=0;
    PV_TRY(IWICBitmapFrameDecode_GetSize(frame,&w,&h));
    if(w!=srcWidth||h!=srcHeight)goto done;
    IWICBitmapSource *source=(IWICBitmapSource*)frame;
    if(x||y||cropWidth!=w||cropHeight!=h){
        WICRect crop={(INT)x,(INT)y,(INT)cropWidth,(INT)cropHeight};
        PV_TRY(IWICImagingFactory_CreateBitmapClipper(factory,&clipper));
        PV_TRY(IWICBitmapClipper_Initialize(clipper,source,&crop));
        source=(IWICBitmapSource*)clipper;
    }
    if(cropWidth!=width||cropHeight!=height){
        PV_TRY(IWICImagingFactory_CreateBitmapScaler(factory,&scaler));
        PV_TRY(IWICBitmapScaler_Initialize(scaler,source,width,height,WICBitmapInterpolationModeFant));
        source=(IWICBitmapSource*)scaler;
    }
    PV_TRY(IWICImagingFactory_CreateFormatConverter(factory,&converter));
    PV_TRY(IWICFormatConverter_Initialize(converter,source,&GUID_WICPixelFormat32bppPBGRA,
        WICBitmapDitherTypeNone,NULL,0,WICBitmapPaletteTypeCustom));
    PV_TRY(IWICFormatConverter_CopyPixels(converter,NULL,stride,capacity,pixels));
    ok=TRUE;
done:
    if(converter)IWICFormatConverter_Release(converter);
    if(scaler)IWICBitmapScaler_Release(scaler);
    if(clipper)IWICBitmapClipper_Release(clipper);
    if(frame)IWICBitmapFrameDecode_Release(frame);
    if(decoder)IWICBitmapDecoder_Release(decoder);
    if(input)IWICStream_Release(input);
    if(factory)IWICImagingFactory_Release(factory);
    if(map&&raw)UnmapViewOfFile(raw);
    if(map)CloseHandle(map);
    if(SUCCEEDED(init))CoUninitialize();
    return ok;
}


__declspec(dllexport) BOOL WINAPI PV_DecodeRegion(HANDLE file,UINT format,UINT srcWidth,UINT srcHeight,
    UINT x,UINT y,UINT cropWidth,UINT cropHeight,UINT width,UINT height,UINT stride,UINT capacity,BYTE *pixels){
    return file&&decodePixels(file,NULL,0,format,srcWidth,srcHeight,x,y,cropWidth,cropHeight,width,height,stride,capacity,pixels);
}

// The same crop / scale limits for the anonymous, pinned PNG as for disk images.
__declspec(dllexport) BOOL WINAPI PV_DecodePng(BYTE *memory,UINT length,UINT srcWidth,UINT srcHeight,
    UINT x,UINT y,UINT cropWidth,UINT cropHeight,UINT width,UINT height,UINT stride,UINT capacity,BYTE *pixels){
    return decodePixels(NULL,memory,length,2,srcWidth,srcHeight,x,y,cropWidth,cropHeight,width,height,stride,capacity,pixels);
}

// Compare premultiplied BGRA, including alpha. A fully transparent RGB
// difference is invisible. Input buffers are tightly bounded by their owners.
__declspec(dllexport) int WINAPI PV_Difference(const BYTE *a,const BYTE *b,BYTE *dst,
    int width,int height,int stride,int threshold){
    if(!a||!b||!dst||width<=0||height<=0||width>100000||height>100000||
       (UINT64)width*height>6000000||stride!=width*4||threshold<0||threshold>64)return -1;
    int changed=0;
    for(int n=width*height;n;n--,a+=4,b+=4,dst+=4){
        int peak=0;
        for(int k=0;k<4;k++){int d=abs((int)a[k]-b[k]);if(d>peak)peak=d;}
        if(peak>threshold){dst[0]=104;dst[1]=66;dst[2]=255;changed++;}
        else{int gray=24+(a[0]+a[1]+a[2])/12;dst[0]=(BYTE)(gray+8);dst[1]=(BYTE)gray;dst[2]=(BYTE)gray;}
        dst[3]=255;
    }
    return changed;
}
