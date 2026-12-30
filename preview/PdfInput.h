#pragma once
// The file is opened once by .NET. Neither WinRT nor a clone needs a path.
// Each stream has an independent cursor. ReadFile uses an explicit offset.
struct PdfHeap {
    static void *operator new(size_t n) noexcept {return HeapAlloc(GetProcessHeap(),0,n);}
    static void operator delete(void *p) noexcept {HeapFree(GetProcessHeap(),0,p);}
};
class PdfInput final:public IStream,public PdfHeap {
    LONG references=1;
    HANDLE file=nullptr;
    LONGLONG length=0,position=0;
    SRWLOCK guard=SRWLOCK_INIT;
    struct Lock {
        SRWLOCK *lock;
        explicit Lock(SRWLOCK& flag):lock(&flag){AcquireSRWLockExclusive(lock);}
        ~Lock(){ReleaseSRWLockExclusive(lock);}
    };
    ~PdfInput(){if(file)CloseHandle(file);}
public:
    static HRESULT open(HANDLE original,IStream **out,LONGLONG at=0){
        if(!out)return E_POINTER;
        *out=nullptr;
        LARGE_INTEGER bytes;
        if(!GetFileSizeEx(original,&bytes))return HRESULT_FROM_WIN32(GetLastError());
        if(bytes.QuadPart<=0)return STG_E_READFAULT;
        auto stream=new PdfInput;
        if(!stream)return E_OUTOFMEMORY;
        if(!DuplicateHandle(GetCurrentProcess(),original,GetCurrentProcess(),&stream->file,0,FALSE,DUPLICATE_SAME_ACCESS)){
            auto hr=HRESULT_FROM_WIN32(GetLastError());delete stream;return hr;
        }
        stream->position=at;stream->length=bytes.QuadPart;
        *out=stream;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void **out) override {
        if(!out)return E_POINTER;
        *out=nullptr;
        if(id!=IID_IUnknown&&id!=IID_IStream&&id!=IID_ISequentialStream&&id!=__uuidof(IAgileObject))return E_NOINTERFACE;
        *out=static_cast<IStream*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return InterlockedIncrement(&references);}
    ULONG STDMETHODCALLTYPE Release() override {
        LONG count=InterlockedDecrement(&references);
        if(!count)delete this;
        return count;
    }
    HRESULT STDMETHODCALLTYPE Read(void *target,ULONG bytes,ULONG *copied) override {
        if(copied)*copied=0;
        if(!bytes)return S_OK;
        if(!target)return STG_E_INVALIDPOINTER;
        Lock lock(guard);
        if(position>=length)return S_FALSE;
        OVERLAPPED at{};
        at.Offset=DWORD(position);at.OffsetHigh=DWORD(position>>32);
        DWORD got=0,request=bytes;
        if(length-position<request)request=DWORD(length-position);
        if(!ReadFile(file,target,request,&got,&at))return HRESULT_FROM_WIN32(GetLastError());
        position+=got;if(copied)*copied=got;
        return got==bytes?S_OK:S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER delta,DWORD origin,ULARGE_INTEGER *now) override {
        Lock lock(guard);
        if(origin>STREAM_SEEK_END)return STG_E_INVALIDFUNCTION;
        auto base=origin==STREAM_SEEK_CUR?position:origin==STREAM_SEEK_END?length:0;
        if(delta.QuadPart < -base||delta.QuadPart>INT64_MAX-base)return STG_E_INVALIDFUNCTION;
        position=base+delta.QuadPart;
        if(now)now->QuadPart=position;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Stat(STATSTG *data,DWORD) override {
        if(!data)return E_POINTER;
        *data={};data->type=STGTY_STREAM;data->cbSize.QuadPart=length;
        data->grfMode=STGM_READ|STGM_SHARE_DENY_WRITE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Clone(IStream **other) override {
        Lock lock(guard);return open(file,other,position);
    }
    HRESULT STDMETHODCALLTYPE Write(const void*,ULONG,ULONG*) override {return STG_E_ACCESSDENIED;}
    HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER) override {return STG_E_ACCESSDENIED;}
    HRESULT STDMETHODCALLTYPE CopyTo(IStream *target,ULARGE_INTEGER count,ULARGE_INTEGER *read,ULARGE_INTEGER *written) override {
        if(read)read->QuadPart=0;
        if(written)written->QuadPart=0;
        if(!target)return E_POINTER;
        BYTE buffer[16384];
        while(count.QuadPart){
            ULONG got=0,sent=0;
            ULONG request=count.QuadPart<sizeof(buffer)?ULONG(count.QuadPart):ULONG(sizeof(buffer));
            HRESULT hr=Read(buffer,request,&got);
            if(FAILED(hr))return hr;
            if(!got)return S_FALSE;
            if(read)read->QuadPart+=got;
            hr=target->Write(buffer,got,&sent);
            if(written)written->QuadPart+=sent;
            if(FAILED(hr))return hr;
            if(sent!=got)return STG_E_MEDIUMFULL;
            count.QuadPart-=got;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Commit(DWORD) override {return S_OK;}
    HRESULT STDMETHODCALLTYPE Revert() override {return STG_E_REVERTED;}
    HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER,ULARGE_INTEGER,DWORD) override {return STG_E_INVALIDFUNCTION;}
    HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER,ULARGE_INTEGER,DWORD) override {return STG_E_INVALIDFUNCTION;}
};
