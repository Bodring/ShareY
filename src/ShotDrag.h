#pragma once
#include <wincodec.h>
#include <shlwapi.h>
#include "ShotClipboard.h"

// The card owns a read-only mapping containing a small BGRA thumbnail followed
// by the final PNG. Drag clients may retain the data object beyond the window.
typedef struct {
    IDataObject object;
    LONG refs;
    HANDLE section;
    const BYTE *view,*png;
    DWORD size;
    int width,height;
    FORMATETC formats[4];
} ShotData;

static HGLOBAL decodeShot(const ShotData *p,BOOL forClipboard){
    HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    if(FAILED(init)&&init!=RPC_E_CHANGED_MODE)return NULL;
    IWICImagingFactory *factory=NULL;IWICStream *input=NULL;IWICBitmapDecoder *decoder=NULL;
    IWICBitmapFrameDecode *frame=NULL;IWICFormatConverter *convert=NULL;
    HGLOBAL result=NULL;
    do{
        if(FAILED(CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,&IID_IWICImagingFactory,(void**)&factory)))break;
        if(FAILED(IWICImagingFactory_CreateStream(factory,&input))||
           FAILED(IWICStream_InitializeFromMemory(input,(BYTE*)p->png,p->size))||
           FAILED(IWICImagingFactory_CreateDecoderFromStream(factory,(IStream*)input,NULL,WICDecodeMetadataCacheOnDemand,&decoder))||
           FAILED(IWICBitmapDecoder_GetFrame(decoder,0,&frame)))break;
        UINT w,h;
        if(FAILED(IWICBitmapFrameDecode_GetSize(frame,&w,&h))||!w||!h||(UINT64)w*h>67108864)break;
        if(FAILED(IWICImagingFactory_CreateFormatConverter(factory,&convert))||
           FAILED(IWICFormatConverter_Initialize(convert,(IWICBitmapSource*)frame,&GUID_WICPixelFormat32bppBGRA,
                WICBitmapDitherTypeNone,NULL,0,WICBitmapPaletteTypeCustom)))break;
        HGLOBAL dib=shotDib(w,h);
        BITMAPINFOHEADER *header=dib?GlobalLock(dib):NULL;
        if(header){
            if(SUCCEEDED(IWICFormatConverter_CopyPixels(convert,NULL,w*4,w*h*4,(BYTE*)(header+1)))){
                if(forClipboard){
                    DWORD *pixels=(DWORD*)(header+1);
                    for(UINT y=0;y<h/2;y++){
                        DWORD *top=pixels+y*w,*bottom=pixels+(h-y-1)*w;
                        for(UINT x=0;x<w;x++){DWORD v=top[x];top[x]=bottom[x];bottom[x]=v;}
                    }
                    header->biHeight=(LONG)h;
                }
                result=dib;
            }
            GlobalUnlock(dib);
        }
        if(dib&&!result)GlobalFree(dib);
    }while(0);
    if(convert)IWICFormatConverter_Release(convert);
    if(frame)IWICBitmapFrameDecode_Release(frame);
    if(decoder)IWICBitmapDecoder_Release(decoder);
    if(input)IWICStream_Release(input);
    if(factory)IWICImagingFactory_Release(factory);
    if(SUCCEEDED(init))CoUninitialize();
    return result;
}

static HGLOBAL decodeShotDib(const ShotData *p){return decodeShot(p,FALSE);}

static ULONG STDMETHODCALLTYPE shotAddRef(IDataObject *self){return InterlockedIncrement(&((ShotData*)self)->refs);}
static ULONG STDMETHODCALLTYPE shotRelease(IDataObject *self){
    ShotData *p=(ShotData*)self;
    LONG left=InterlockedDecrement(&p->refs);
    if(!left){if(p->section){CloseHandle(p->section);UnmapViewOfFile(p->view);}free(p);}
    return left;
}
static HRESULT STDMETHODCALLTYPE shotInterface(IDataObject *self,REFIID iid,void **obj){
    if(!obj)return E_POINTER;
    *obj=NULL;
    if(!IsEqualIID(iid,&IID_IUnknown)&&!IsEqualIID(iid,&IID_IDataObject))return E_NOINTERFACE;
    *obj=self;shotAddRef(self);return S_OK;
}
static HRESULT STDMETHODCALLTYPE shotQueryData(IDataObject *self,FORMATETC *f){
    if(!f)return E_INVALIDARG;
    if(f->dwAspect!=DVASPECT_CONTENT)return DV_E_DVASPECT;
    ShotData *p=(ShotData*)self;
    for(int i=0;i<4;i++){
        FORMATETC *v=&p->formats[i];
        if(f->cfFormat!=v->cfFormat)continue;
        if(f->lindex!=v->lindex&&!(i==1&&f->lindex==-1))return DV_E_LINDEX;
        return (f->tymed&v->tymed)?S_OK:DV_E_TYMED;
    }
    return DV_E_FORMATETC;
}
static HRESULT STDMETHODCALLTYPE shotGetData(IDataObject *self,FORMATETC *f,STGMEDIUM *out){
    if(!out)return E_POINTER;
    ZeroMemory(out,sizeof(*out));
    HRESULT hr=shotQueryData(self,f);
    if(FAILED(hr))return hr;
    ShotData *p=(ShotData*)self;
    if(f->cfFormat==p->formats[1].cfFormat&&(f->tymed&TYMED_ISTREAM)){
        out->pstm=SHCreateMemStream(p->png,p->size);
        if(!out->pstm)return E_OUTOFMEMORY;
        out->tymed=TYMED_ISTREAM;return S_OK;
    }
    if(f->cfFormat==p->formats[0].cfFormat){
        FILEGROUPDESCRIPTORW group={0};
        group.cItems=1;
        FILEDESCRIPTORW *file=&group.fgd[0];
        file->dwFlags=FD_ATTRIBUTES|FD_FILESIZE|FD_UNICODE;
        file->dwFileAttributes=FILE_ATTRIBUTE_NORMAL;
        file->nFileSizeLow=p->size;
        StringCchCopyW(file->cFileName,MAX_PATH,L"ShareY.png");
        out->hGlobal=shotBytes(&group,sizeof(group));
    }else if(f->cfFormat==CF_DIB)out->hGlobal=decodeShot(p,TRUE);
    else out->hGlobal=shotBytes(p->png,p->size);
    if(!out->hGlobal)return E_OUTOFMEMORY;
    out->tymed=TYMED_HGLOBAL;return S_OK;
}
static HRESULT STDMETHODCALLTYPE shotHere(IDataObject *s,FORMATETC *f,STGMEDIUM *m){
    (void)s;(void)f;(void)m;return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE shotCanonical(IDataObject *s,FORMATETC *f,FORMATETC *out){
    (void)s;(void)f;if(out)out->ptd=NULL;return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE shotSetData(IDataObject *s,FORMATETC *f,STGMEDIUM *m,BOOL own){
    (void)s;(void)f;(void)m;(void)own;return E_NOTIMPL;
}
static HRESULT STDMETHODCALLTYPE shotEnum(IDataObject *s,DWORD direction,IEnumFORMATETC **list){
    if(direction!=DATADIR_GET)return E_NOTIMPL;
    return SHCreateStdEnumFmtEtc(4,((ShotData*)s)->formats,list);
}
static HRESULT STDMETHODCALLTYPE shotAdvise(IDataObject *s,FORMATETC *f,DWORD type,IAdviseSink *sink,DWORD *id){
    (void)s;(void)f;(void)type;(void)sink;(void)id;return OLE_E_ADVISENOTSUPPORTED;
}
static HRESULT STDMETHODCALLTYPE shotUnadvise(IDataObject *s,DWORD id){(void)s;(void)id;return OLE_E_ADVISENOTSUPPORTED;}
static HRESULT STDMETHODCALLTYPE shotEnumAdvise(IDataObject *s,IEnumSTATDATA **list){(void)s;(void)list;return OLE_E_ADVISENOTSUPPORTED;}
static ShotData *mapShotData(Session *s,HANDLE source){
    static IDataObjectVtbl methods={shotInterface,shotAddRef,shotRelease,shotGetData,shotHere,shotQueryData,shotCanonical,
        shotSetData,shotEnum,shotAdvise,shotUnadvise,shotEnumAdvise};
    DWORD w=s->thumbWidth,h=s->thumbHeight,n=s->pngBytes;
    if(!w||!h||w>960||h>560||n<33||n>256u*1024*1024||!s->previewSection)return NULL;
    HANDLE mapping=NULL;
    if(!DuplicateHandle(source,(HANDLE)(INT_PTR)s->previewSection,GetCurrentProcess(),&mapping,FILE_MAP_READ,FALSE,0))return NULL;
    const BYTE *view=MapViewOfFile(mapping,FILE_MAP_READ,0,0,w*h*4+n);
    if(!view){CloseHandle(mapping);return NULL;}
    const BYTE *png=view+w*h*4;
    if(memcmp(png,"\x89PNG\r\n\x1a\n",8)){CloseHandle(mapping);UnmapViewOfFile(view);return NULL;}
    ShotData *p=calloc(1,sizeof(*p));
    if(!p){CloseHandle(mapping);UnmapViewOfFile(view);return NULL;}
    p->section=mapping;
    p->object.lpVtbl=&methods;p->refs=1;p->width=w;p->height=h;
    p->view=view;p->png=png;p->size=n;
    UINT ids[]={RegisterClipboardFormatW(CFSTR_FILEDESCRIPTORW),RegisterClipboardFormatW(CFSTR_FILECONTENTS),
                RegisterClipboardFormatW(L"PNG"),CF_DIB};
    for(int i=0;i<4;i++)p->formats[i]=(FORMATETC){(CLIPFORMAT)ids[i],NULL,DVASPECT_CONTENT,i==1?0:-1,
        i==1?(TYMED_HGLOBAL|TYMED_ISTREAM):TYMED_HGLOBAL};
    return p;
}
static ShotData *openShotData(Session *s){return mapShotData(s,worker);}
