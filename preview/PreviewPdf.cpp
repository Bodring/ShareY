// Windows.Data.Pdf using the same WinRT ABI as GalleryWorker. All COM objects
// stay on one MTA thread, including the stream pinning the selected file.
#define _WIN32_WINNT 0x0A00
#define NOMINMAX
#include <windows.h>
#include <winstring.h>
#include <shcore.h>
#include <cmath>
#include <memory>
#include "GalleryWinRT.h"
#include "PdfInput.h"
namespace pdf {
using Microsoft::WRL::ComPtr;
struct Rect {float x,y,width,height;};
struct Size {float width,height;};
static_assert(sizeof(Rect)==16&&sizeof(Size)==8);
// Interface order and identifiers from Windows.Data, Foundation and Graphics.winmd.
struct Signal:IUnknown {
    virtual HRESULT STDMETHODCALLTYPE done(IInspectable*,AsyncStatus)=0;
};
struct Pending:IInspectable {
    virtual HRESULT STDMETHODCALLTYPE putCompleted(Signal*)=0;
    virtual void STDMETHODCALLTYPE getCompleted()=0;
};
struct Action:Pending {
    virtual HRESULT STDMETHODCALLTYPE results()=0;
};
struct Closable:IInspectable { virtual HRESULT STDMETHODCALLTYPE close()=0; };
struct Options:IInspectable {
    virtual void STDMETHODCALLTYPE source()=0;
    virtual HRESULT STDMETHODCALLTYPE setSource(Rect)=0;
    virtual void STDMETHODCALLTYPE width()=0;
    virtual HRESULT STDMETHODCALLTYPE setWidth(UINT32)=0;
    virtual void STDMETHODCALLTYPE height()=0;
    virtual HRESULT STDMETHODCALLTYPE setHeight(UINT32)=0;
    virtual void STDMETHODCALLTYPE background()=0;
    virtual void STDMETHODCALLTYPE setBackground()=0;
    virtual void STDMETHODCALLTYPE contrast()=0;
    virtual void STDMETHODCALLTYPE setContrast()=0;
    virtual void STDMETHODCALLTYPE encoder()=0;
    virtual HRESULT STDMETHODCALLTYPE setEncoder(GUID)=0;
};
struct Page:IInspectable {
    virtual void STDMETHODCALLTYPE renderDefault()=0;
    virtual HRESULT STDMETHODCALLTYPE render(IInspectable*,Options*,Action**)=0;
    virtual void STDMETHODCALLTYPE prepare()=0;
    virtual void STDMETHODCALLTYPE index()=0;
    virtual HRESULT STDMETHODCALLTYPE size(Size*)=0;
};
struct Document:IInspectable {
    virtual HRESULT STDMETHODCALLTYPE page(UINT32,Page**)=0;
    virtual HRESULT STDMETHODCALLTYPE count(UINT32*)=0;
};
struct Load:Pending {virtual HRESULT STDMETHODCALLTYPE results(Document**)=0;};
struct Documents:IInspectable {
    virtual void STDMETHODCALLTYPE loadFile()=0;
    virtual void STDMETHODCALLTYPE loadProtectedFile()=0;
    virtual HRESULT STDMETHODCALLTYPE load(IInspectable*,Load**)=0;
};
struct Encoders:IInspectable {virtual HRESULT STDMETHODCALLTYPE bmp(GUID*)=0;};
constexpr GUID iidOptions={0x3c98056f,0xb7cf,0x4c29,{0x9a,0x04,0x52,0xd9,0x02,0x67,0xf4,0x25}};
constexpr GUID iidDocuments={0x433a0b5f,0xc007,0x4788,{0x90,0xf2,0x08,0x14,0x3d,0x92,0x25,0x99}};
constexpr GUID iidEncoders={0xa74356a7,0xa4e4,0x4eb9,{0x8e,0x40,0x56,0x4d,0xe7,0xe1,0xcc,0xb2}};
constexpr GUID iidClosable={0x30d5a829,0x7fa4,0x4026,{0x83,0xbb,0xd7,0x5b,0xae,0x4e,0xa9,0x9e}};
constexpr GUID iidActionCompleted={0xa4ed5c81,0x76c9,0x40bd,{0x8b,0xe6,0xb1,0xd9,0x0f,0xb2,0x0a,0xe7}};
constexpr GUID iidDocumentCompleted={0x8d4950b3,0x629d,0x5d7d,{0x84,0xcc,0x04,0xc0,0xdc,0xf7,0x94,0x2b}};
#define PDF_TRY(call) do { HRESULT status=(call); if(FAILED(status))return status; } while(false)
template<size_t N> struct Name {
    HSTRING_HEADER header{};
    HSTRING value=nullptr;
    Name(const wchar_t (&name)[N]){WindowsCreateStringReference(name,UINT(N-1),&header,&value);}
};
template<class T> static void close(ComPtr<T>& target){
    ComPtr<Closable> closer;
    if(target&&SUCCEEDED(target->QueryInterface(iidClosable,&closer)))closer->close();
    target.Reset();
}
class Completion final:public Signal,public PdfHeap {
    LONG references=1;
    GUID contract;
    ~Completion(){if(event)CloseHandle(event);}
public:
    explicit Completion(REFIID id):contract(id){}
    HANDLE event=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void **out) override {
        if(!out)return E_POINTER;
        *out=nullptr;
        if(id!=IID_IUnknown&&id!=contract&&id!=__uuidof(IAgileObject))return E_NOINTERFACE;
        *out=static_cast<Signal*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return InterlockedIncrement(&references);}
    ULONG STDMETHODCALLTYPE Release() override {
        LONG count=InterlockedDecrement(&references);if(!count)delete this;return count;
    }
    HRESULT STDMETHODCALLTYPE done(IInspectable*,AsyncStatus) override {SetEvent(event);return S_OK;}
};
template<class T,class... Args> static HRESULT finish(const ComPtr<T>& op,REFIID iid,Args... args){
    if(!op)return E_FAIL;
    ComPtr<Completion> signal;
    signal.Attach(new Completion(iid));
    if(!signal||!signal->event)return E_OUTOFMEMORY;
    ComPtr<IAsyncInfo> info;
    PDF_TRY(op.As(&info));
    PDF_TRY(op->putCompleted(signal.Get()));
    if(WaitForSingleObject(signal->event,60000)!=WAIT_OBJECT_0){
        info->Cancel();
        return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
    }
    HRESULT hr=op->results(args...);
    info->Close();
    return hr;
}
// The decoder reads the BMP while the stream is locked, with no unmanaged
// pointer retained by the caller after the callback returns.
using Decode=void (WINAPI*)(const BYTE*,UINT32);
struct Frame {const BYTE *pixels=nullptr;UINT32 bytes=0;};
struct Session {
    ComPtr<IStream> file;
    ComPtr<IInspectable> source;
    ComPtr<Document> document;
    ComPtr<Page> current;
    GUID bmp{};
    UINT32 count=0;
    ComPtr<IStream> memory;
    HGLOBAL bitmap=nullptr;
    void release(){
        if(bitmap){GlobalUnlock(bitmap);bitmap=nullptr;}
        memory.Reset();
    }
    ~Session(){release();close(current);close(document);close(source);}
    HRESULT open(HANDLE handle){
        PDF_TRY(PdfInput::open(handle,&file));
        PDF_TRY(CreateRandomAccessStreamOverStream(file.Get(),BSOS_DEFAULT,iidRandomStream,&source));
        ComPtr<Documents> documents;
        PDF_TRY(RoGetActivationFactory(Name(L"Windows.Data.Pdf.PdfDocument").value,iidDocuments,&documents));
        ComPtr<Load> op;
        PDF_TRY(documents->load(source.Get(),&op));
        PDF_TRY(finish(op,iidDocumentCompleted,document.GetAddressOf()));
        if(!document)return E_FAIL;
        PDF_TRY(document->count(&count));
        ComPtr<Encoders> encoders;
        PDF_TRY(RoGetActivationFactory(Name(L"Windows.Graphics.Imaging.BitmapEncoder").value,iidEncoders,&encoders));
        return encoders->bmp(&bmp);
    }
    HRESULT select(UINT32 number,Size& size){
        if(!number||number>count)return E_INVALIDARG;
        ComPtr<Page> page;
        PDF_TRY(document->page(number-1,&page));
        if(!page)return E_FAIL;
        PDF_TRY(page->size(&size));
        if(!(size.width>0&&size.height>0&&std::isfinite(size.width)&&std::isfinite(size.height)))return E_FAIL;
        close(current);current=page;return S_OK;
    }
    HRESULT render(Rect r,UINT32 w,UINT32 h,Frame& frame){
        if(!current||!w||!h||w>16392||h>16392||UINT64(w)*h>24200000||
           !(r.x>=0&&r.y>=0&&r.width>0&&r.height>0&&std::isfinite(r.x+r.width)&&std::isfinite(r.y+r.height)))return E_INVALIDARG;
        release();
        PDF_TRY(CreateStreamOnHGlobal(nullptr,TRUE,&memory));
        ComPtr<IInspectable> output,object;
        PDF_TRY(CreateRandomAccessStreamOverStream(memory.Get(),BSOS_DEFAULT,iidRandomStream,&output));
        PDF_TRY(RoActivateInstance(Name(L"Windows.Data.Pdf.PdfPageRenderOptions").value,&object));
        ComPtr<Options> options;
        PDF_TRY(object->QueryInterface(iidOptions,&options));
        PDF_TRY(options->setSource(r));PDF_TRY(options->setWidth(w));PDF_TRY(options->setHeight(h));PDF_TRY(options->setEncoder(bmp));
        ComPtr<Action> action;
        PDF_TRY(current->render(output.Get(),options.Get(),&action));
        PDF_TRY(finish(action,iidActionCompleted));
        close(output);
        STATSTG stat{};
        PDF_TRY(memory->Stat(&stat,STATFLAG_NONAME));
        if(!stat.cbSize.QuadPart||stat.cbSize.QuadPart>24200000*4+65536)return E_FAIL;
        HGLOBAL data=nullptr;PDF_TRY(GetHGlobalFromStream(memory.Get(),&data));
        auto bytes=static_cast<BYTE*>(GlobalLock(data));
        if(!bytes)return E_OUTOFMEMORY;
        bitmap=data;frame={bytes,stat.cbSize.LowPart};return S_OK;
    }
};
struct Worker:PdfHeap {
    HANDLE start=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    HANDLE done=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    PTP_WORK thread=nullptr;
    enum Command { Open, Select, Render, Release, Exit } op=Open;
    HANDLE handle=nullptr;
    HRESULT result=E_FAIL;
    Size size{};
    Rect rect{};
    UINT32 width=0,height=0,pages=0,number=0;
    Frame frame{};
    SRWLOCK guard=SRWLOCK_INIT;
    struct Lock {
        SRWLOCK *p;
        explicit Lock(Worker *w):p(&w->guard){AcquireSRWLockExclusive(p);}
        ~Lock(){ReleaseSRWLockExclusive(p);}
    };
    ~Worker(){
        if(thread){op=Exit;SetEvent(start);WaitForThreadpoolWorkCallbacks(thread,FALSE);CloseThreadpoolWork(thread);}
        if(start)CloseHandle(start);
        if(done)CloseHandle(done);
    }
    HRESULT submit(Command method){
        op=method;
        if(!SetEvent(start)||WaitForSingleObject(done,INFINITE)!=WAIT_OBJECT_0)return E_FAIL;
        return result;
    }
    static void CALLBACK run(PTP_CALLBACK_INSTANCE instance,void *ptr,PTP_WORK){
        CallbackMayRunLong(instance);
        auto& self=*static_cast<Worker*>(ptr);
        HRESULT initialized=RoInitialize(RO_INIT_MULTITHREADED);
        {
            Session page;
            while(WaitForSingleObject(self.start,INFINITE)==WAIT_OBJECT_0&&self.op!=Exit){
                self.result=initialized;
                if(SUCCEEDED(initialized)){
                    switch(self.op){
                    case Open:self.result=page.open(self.handle);self.pages=page.count;break;
                    case Select:self.result=page.select(self.number,self.size);break;
                    case Render:self.result=page.render(self.rect,self.width,self.height,self.frame);break;
                    case Release:page.release();self.frame={};break;
                    case Exit:break;
                    }
                }
                SetEvent(self.done);
            }
        }
        if(SUCCEEDED(initialized))RoUninitialize();
    }
};
}
#define PDF_API extern "C" __declspec(dllexport)
using namespace pdf;
PDF_API HRESULT pdfOpen(HANDLE handle,Worker **out,UINT32 *pages){
    if(!handle||handle==INVALID_HANDLE_VALUE||!out||!pages)return E_INVALIDARG;
    *out=nullptr;*pages=0;
    auto worker=std::unique_ptr<Worker>(new Worker());
    if(!worker||!worker->start||!worker->done)return E_OUTOFMEMORY;
    worker->handle=handle;
    worker->thread=CreateThreadpoolWork(Worker::run,worker.get(),nullptr);
    if(!worker->thread)return HRESULT_FROM_WIN32(GetLastError());
    SubmitThreadpoolWork(worker->thread);
    auto hr=worker->submit(Worker::Open);
    worker->handle=nullptr;
    if(FAILED(hr))return hr;
    *pages=worker->pages;*out=worker.release();return S_OK;
}
PDF_API HRESULT pdfSelect(Worker *worker,UINT32 number,Size *out){
    if(!worker||!out)return E_INVALIDARG;
    Worker::Lock lock(worker);
    worker->number=number;
    HRESULT hr=worker->submit(Worker::Select);
    if(SUCCEEDED(hr))*out=worker->size;
    return hr;
}
PDF_API HRESULT pdfRender(Worker *worker,const Rect *source,UINT32 w,UINT32 h,Decode callback){
    if(!worker||!source||!callback)return E_INVALIDARG;
    Worker::Lock lock(worker);
    worker->rect=*source;worker->width=w;worker->height=h;
    HRESULT hr=worker->submit(Worker::Render);
    if(SUCCEEDED(hr))callback(worker->frame.pixels,worker->frame.bytes);
    worker->submit(Worker::Release);
    return hr;
}
PDF_API void pdfClose(Worker *worker){delete worker;}
