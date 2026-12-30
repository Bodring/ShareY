// Decode directly into the final bitmap. The worker owns a validated read
// handle for the lifetime of this call. Never reopen the file by its name.
#define _WIN32_WINNT 0x0A00
#define COBJMACROS
#include <windows.h>
#include <wincodec.h>
#include "PreviewBlur.h"
#include "PreviewCatalog.h"

// One bounded block from a locked PArgb bitmap. Composite each channel on
// white before applying the same integer BT.601 weights as ScanWorker.h.
__declspec(dllexport) BOOL WINAPI PV_QrLuma(const BYTE *src,UINT count,BYTE *out,UINT capacity){
    if(!src||!out||!count||count>65536||count>capacity)return FALSE;
    // SSE2 is part of the x64 baseline. The largest weighted sum with
    // rounding bias is 65408, so the green product fits unsigned 16 bits.
    const __m128i mask=_mm_set1_epi32(255),rb=_mm_set1_epi32(0x00ff00ff);
    const __m128i weights=_mm_set1_epi32((77<<16)|29);
    UINT i=0;
    for(;i+4<=count;i+=4,src+=16){
        __m128i p=_mm_loadu_si128((const __m128i*)src);
        __m128i white=_mm_xor_si128(_mm_srli_epi32(p,24),mask);
        white=_mm_mullo_epi16(white,_mm_set1_epi16(257));
        p=_mm_adds_epu8(p,_mm_or_si128(white,_mm_slli_epi32(white,16)));
        __m128i g=_mm_and_si128(_mm_srli_epi32(p,8),mask);
        __m128i sum=_mm_add_epi32(_mm_madd_epi16(_mm_and_si128(p,rb),weights),
                                   _mm_mullo_epi16(g,_mm_set1_epi16(150)));
        __m128i gray=_mm_srli_epi32(_mm_add_epi32(sum,_mm_set1_epi32(128)),8);
        gray=_mm_packs_epi32(gray,gray);
        int bytes=_mm_cvtsi128_si32(_mm_packus_epi16(gray,gray));
        memcpy(out+i,&bytes,sizeof(bytes));
    }
    for(;i<count;i++,src+=4){
        unsigned white=255u-src[3];
        unsigned b=min(255u,src[0]+white),g=min(255u,src[1]+white),r=min(255u,src[2]+white);
        out[i]=(BYTE)((77*r+150*g+29*b+128)>>8);
    }
    return TRUE;
}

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
    // Four BGRA pixels at a time on x64, including the alpha difference.
    // Saturating subtraction leaves zero exactly when all four deltas are <= threshold.
    const __m128i zero=_mm_setzero_si128(),limit=_mm_set1_epi8((char)threshold);
    const __m128i redBlue=_mm_set1_epi32(0x00ff00ff),green=_mm_set1_epi32(255);
    const __m128i mark=_mm_set1_epi32((int)0xffff4268u),base=_mm_set1_epi32((int)0xff181820u);
    __m128i sameCount=zero;
    int n=width*height;
    for(;n>=4;n-=4,a+=16,b+=16,dst+=16){
        __m128i x=_mm_loadu_si128((const __m128i*)a),y=_mm_loadu_si128((const __m128i*)b);
        __m128i delta=_mm_sub_epi8(_mm_max_epu8(x,y),_mm_min_epu8(x,y));
        __m128i same=_mm_cmpeq_epi32(_mm_subs_epu8(delta,limit),zero);
        sameCount=_mm_sub_epi32(sameCount,same);
        __m128i rb=_mm_madd_epi16(_mm_and_si128(x,redBlue),_mm_set1_epi16(1));
        __m128i sum=_mm_add_epi32(rb,_mm_and_si128(_mm_srli_epi32(x,8),green));
        // floor(sum * ceil(65536/12) / 65536) == sum/12 for every sum in [0,765].
        __m128i gray=_mm_mulhi_epu16(sum,_mm_set1_epi16(5462));
        __m128i rgb=_mm_or_si128(_mm_mullo_epi16(gray,_mm_set1_epi16(257)),_mm_slli_epi32(gray,16));
        __m128i dim=_mm_add_epi8(rgb,base);
        _mm_storeu_si128((__m128i*)dst,_mm_or_si128(_mm_and_si128(same,dim),_mm_andnot_si128(same,mark)));
    }
    sameCount=_mm_add_epi32(sameCount,_mm_srli_si128(sameCount,8));
    sameCount=_mm_add_epi32(sameCount,_mm_srli_si128(sameCount,4));
    changed=width*height-n-_mm_cvtsi128_si32(sameCount);
    for(;n;n--,a+=4,b+=4,dst+=4){
        int peak=0;
        for(int k=0;k<4;k++){int d=abs((int)a[k]-b[k]);if(d>peak)peak=d;}
        if(peak>threshold){dst[0]=104;dst[1]=66;dst[2]=255;changed++;}
        else{int gray=24+(a[0]+a[1]+a[2])/12;dst[0]=(BYTE)(gray+8);dst[1]=(BYTE)gray;dst[2]=(BYTE)gray;}
        dst[3]=255;
    }
    return changed;
}
