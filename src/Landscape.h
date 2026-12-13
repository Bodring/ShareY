#pragma once
#include <wincodec.h>
// Only the open HDR page owns this small pair of SDR buffers. Illustrate a
// loss of highlight detail without suggesting we measured the user's display.
enum { HC_WIDTH=896, HC_HEIGHT=312 };
static DWORD *landscape(void){
    WCHAR path[MAX_PATH];StringCchCopyW(path,MAX_PATH,engine);
    WCHAR *end=wcsrchr(path,L'\\');if(!end||FAILED(StringCchCopyW(end,MAX_PATH-(end-path),L"\\Sunrise.jpg")))return NULL;
    HRESULT apartment=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    if(FAILED(apartment)&&apartment!=RPC_E_CHANGED_MODE)return NULL;
    IWICImagingFactory *factory=NULL;IWICBitmapDecoder *source=NULL;IWICBitmapFrameDecode *frame=NULL;
    IWICBitmapScaler *scaler=NULL;IWICFormatConverter *pixels=NULL;
    DWORD *result=NULL;UINT width,height;
    const int count=HC_WIDTH*HC_HEIGHT;
    do{
        if(FAILED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
            &IID_IWICImagingFactory,(void**)&factory)))break;
        if(FAILED(IWICImagingFactory_CreateDecoderFromFilename(factory,path,NULL,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&source)))break;
        if(FAILED(IWICBitmapDecoder_GetFrame(source,0,&frame))||
           FAILED(IWICBitmapFrameDecode_GetSize(frame,&width,&height))||width!=1280||height!=853)break;
        if(FAILED(IWICImagingFactory_CreateBitmapScaler(factory,&scaler))||
           FAILED(IWICBitmapScaler_Initialize(scaler,(IWICBitmapSource*)frame,HC_WIDTH,597,WICBitmapInterpolationModeFant)))break;
        if(FAILED(IWICImagingFactory_CreateFormatConverter(factory,&pixels))||
           FAILED(IWICFormatConverter_Initialize(pixels,(IWICBitmapSource*)scaler,&GUID_WICPixelFormat32bppBGRA,
            WICBitmapDitherTypeNone,NULL,0,WICBitmapPaletteTypeCustom)))break;
        result=malloc(2*count*sizeof(DWORD));if(!result)break;
        WICRect part={0,40,HC_WIDTH,HC_HEIGHT};
        if(FAILED(IWICFormatConverter_CopyPixels(pixels,&part,HC_WIDTH*4,count*4,(BYTE*)(result+count)))){
            free(result);result=NULL;break;
        }
        BYTE lut[256];for(int i=0;i<256;i++)lut[i]=(BYTE)min(255,12+i*132/100+i*i/980);
        for(int i=0;i<count;i++){
            DWORD color=result[i+count];
            result[i]=0xff000000u|RGB(lut[GetRValue(color)],lut[GetGValue(color)],lut[GetBValue(color)]);
        }
    }while(0);
    if(pixels)IWICFormatConverter_Release(pixels);
    if(scaler)IWICBitmapScaler_Release(scaler);
    if(frame)IWICBitmapFrameDecode_Release(frame);
    if(source)IWICBitmapDecoder_Release(source);
    if(factory)IWICImagingFactory_Release(factory);
    if(SUCCEEDED(apartment))CoUninitialize();
    return result;
}
