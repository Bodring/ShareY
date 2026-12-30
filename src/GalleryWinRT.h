#pragma once
// Minimal Windows Runtime ABI for interfaces missing from LLVM-MinGW.
// Method order and IIDs follow Windows.{Graphics,Media,Globalization}.winmd.
// Unused slots are never called. Only reference-type async results are used.
#include <roapi.h>
#include <asyncinfo.h>
#include <wrl/client.h>

#define SLOT(name) virtual void STDMETHODCALLTYPE name() = 0
#define CALL(name,...) virtual HRESULT STDMETHODCALLTYPE name(__VA_ARGS__) = 0
template<class T> struct Operation : IInspectable {
    SLOT(setCompleted); SLOT(getCompleted); CALL(results,T**);
};
struct SystemLanguage : IInspectable {
    CALL(tag,HSTRING*); SLOT(displayName); CALL(nativeName,HSTRING*);
};
struct Languages : IInspectable {
    CALL(at,UINT32,IInspectable**); CALL(size,UINT32*);
};
struct LanguageFactory : IInspectable {
    CALL(create,HSTRING,IInspectable**);
};
struct WordBounds { float x,y,width,height; };
struct OcrWord : IInspectable {
    CALL(bounds,WordBounds*); CALL(text,HSTRING*);
};
struct OcrWords : IInspectable {
    CALL(at,UINT32,OcrWord**); CALL(size,UINT32*);
};
struct OcrLine : IInspectable {
    CALL(words,OcrWords**); CALL(text,HSTRING*);
};
struct OcrLines : IInspectable {
    CALL(at,UINT32,OcrLine**); CALL(size,UINT32*);
};
struct OcrResult : IInspectable {
    CALL(lines,OcrLines**); SLOT(angle); CALL(text,HSTRING*);
};
struct OcrEngine : IInspectable {
    CALL(recognize,IInspectable*,Operation<OcrResult>**);
};
struct OcrStatics : IInspectable {
    CALL(maxDimension,UINT32*); CALL(languages,Languages**); SLOT(supported);
    CALL(create,IInspectable*,OcrEngine**);
};
struct Decoders : IInspectable {
    SLOT(bmp); SLOT(jpeg); SLOT(png); SLOT(tiff); SLOT(gif); SLOT(jpegXR); SLOT(ico); SLOT(enumerate);
    CALL(create,IInspectable*,Operation<IInspectable>**);
};
struct Transform : IInspectable {
    SLOT(width); CALL(setWidth,UINT32); SLOT(height); CALL(setHeight,UINT32);
    SLOT(interpolation); CALL(setInterpolation,int);
};
struct Pixels : IInspectable {
    CALL(detach,UINT32*,BYTE**);
};
struct Frame : IInspectable {
    SLOT(thumbnail); SLOT(properties); SLOT(format); SLOT(alpha); SLOT(dpiX); SLOT(dpiY);
    CALL(width,UINT32*); CALL(height,UINT32*); CALL(orientedWidth,UINT32*); SLOT(orientedHeight);
    SLOT(rawPixels); CALL(pixels,int,int,Transform*,int,int,Operation<Pixels>**);
};
struct SoftwareFrame : IInspectable {
    SLOT(defaultBitmap); SLOT(formattedBitmap);
    CALL(bitmap,int,int,Transform*,int,int,Operation<IInspectable>**);
};
#undef SLOT
#undef CALL
constexpr GUID iidSystemLanguage={0xea79a752,0xf7c2,0x4265,{0xb1,0xbd,0xc4,0xde,0xc4,0xe4,0xf0,0x80}};
constexpr GUID iidLanguageFactory={0x9b0252ac,0x0c27,0x44f8,{0xb7,0x92,0x97,0x93,0xfb,0x66,0xc6,0x3e}};
constexpr GUID iidOcrStatics={0x5bffa85a,0x3384,0x3540,{0x99,0x40,0x69,0x91,0x20,0xd4,0x28,0xa8}};
constexpr GUID iidDecoders={0x438ccb26,0xbcef,0x4e95,{0xba,0xd6,0x23,0xa8,0x22,0xe5,0x8d,0x01}};
constexpr GUID iidTransform={0xae755344,0xe268,0x4d35,{0xad,0xcf,0xe9,0x95,0xd3,0x1a,0x8d,0x34}};
constexpr GUID iidFrame={0x72a49a1c,0x8081,0x438d,{0x91,0xbc,0x94,0xec,0xfc,0x81,0x85,0xc6}};
constexpr GUID iidSoftwareFrame={0xfe287c9a,0x420c,0x4963,{0x87,0xad,0x69,0x14,0x36,0xe0,0x83,0x83}};
constexpr GUID iidRandomStream={0x905a0fe1,0xbc53,0x11df,{0x8c,0x49,0x00,0x1e,0x4f,0xc6,0x86,0xda}};
