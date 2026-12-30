#pragma once
// These operations are confined to private child processes, with one message per
// anonymous pipe. A successful ReadFile can still return part of the header.
static bool readPipeExact(HANDLE input,void *data,DWORD count){
    auto out=static_cast<BYTE*>(data);
    while(count){
        DWORD n=0;
        if(!ReadFile(input,out,count,&n,nullptr)||!n)return false;
        out+=n;count-=n;
    }
    return true;
}
struct PipeScratch {
    DWORD words[16384];
    ~PipeScratch(){SecureZeroMemory(words,sizeof(words));}
};

// Keep a no-access page after the raster and commit only while bytes arrive.
// The size is validated before construction (at most SCAN_LIMIT * 4).
class ScanPlane {
    BYTE *base;
    DWORD size,capacity=0;
public:
    explicit ScanPlane(DWORD bytes):size(bytes){
        SYSTEM_INFO info;GetSystemInfo(&info);
        base=static_cast<BYTE*>(VirtualAlloc(nullptr,size_t(bytes)+info.dwPageSize,MEM_RESERVE,PAGE_NOACCESS));
    }
    ScanPlane(const ScanPlane&)=delete;
    ScanPlane& operator=(const ScanPlane&)=delete;
    ~ScanPlane(){if(base)VirtualFree(base,0,MEM_RELEASE);}
    BYTE *append(DWORD at,DWORD length){
        if(!base||at>size||length>size-at)return nullptr;
        if(at+length>capacity){
            constexpr DWORD chunk=256*1024;
            DWORD next=std::min(size,((at+length+chunk-1)/chunk)*chunk);
            if(!VirtualAlloc(base+capacity,next-capacity,MEM_COMMIT,PAGE_READWRITE))return nullptr;
            capacity=next;
        }
        return base+at;
    }
    const BYTE *seal() const{
        DWORD old=0;
        return base&&capacity==size&&VirtualProtect(base,size,PAGE_READONLY,&old)?base:nullptr;
    }
};

// Receive BGRA in fixed-size blocks. The QR decoder needs only luminance at
// sampled positions, including for its inverted pass. Never hold the full BGRA
// frame or assume that a row fits a block.
static bool readQrSamples(HANDLE input,const QrGrid &grid,ScanPlane &plane){
    PipeScratch block;
    const DWORD pixels=DWORD(grid.w)*grid.h,samples=DWORD(grid.width)*grid.height;
    DWORD written=0;
    int x=0,y=0;
    for(DWORD start=0;start<pixels;){
        const DWORD take=std::min<DWORD>(pixels-start,ARRAYSIZE(block.words));
        if(!readPipeExact(input,block.words,take*4))return false;
        BYTE *out=plane.append(written,std::min(take,samples-written));
        if(!out)return false;
        if(grid.stride==1){
            for(DWORD i=0;i<take;i++)out[i]=qrLuma(block.words[i]);
            written+=take;
        }else{
            // Continue the same sample row after a partial block. Coordinates
            // are measured in the original frame, independent of pipe chunks.
            while(y<grid.h){
                const DWORD src=DWORD(y)*grid.w+x;
                if(src>=start+take)break;
                if(src<start||written>=samples)return false;
                *out++=qrLuma(block.words[src-start]);
                ++written;
                x+=grid.stride;
                if(x>=grid.w){x=0;y+=grid.stride;}
            }
        }
        start+=take;
    }
    return written==samples;
}

static int previewScan(HANDLE input,HANDLE output,LPCWSTR tag){
    DWORD bytes=0,n=0,header[3]={};
    if(!readPipeExact(input,&bytes,sizeof(bytes))||bytes<=sizeof(header)||
       !readPipeExact(input,header,sizeof(header)))return OCR_FAILED;
    ScanRequest request={};
    request.width=header[0];request.height=header[1];request.kind=header[2];
    auto pixels=UINT64(request.width)*request.height;
    // QR1 is already composited and sampled 1:1 by the desktop shell.
    // The original BGRA format still supports larger, subsampled sources.
    const bool luma=request.kind==0x315251;
    const bool qr=luma||request.kind==SCAN_QR;
    if(luma&&(request.width>4096||request.height>4096||pixels>4194304))return OCR_FAILED;
    if((!qr&&request.kind!=SCAN_REDACT)||!pixels||pixels>SCAN_LIMIT||
       request.width>32768||request.height>32768||bytes!=pixels*(luma?1:4)+sizeof(header))return OCR_FAILED;
    const QrGrid grid(int(request.width),int(request.height));
    const DWORD raster=bytes-DWORD(sizeof(header));
    ScanPlane plane(qr?DWORD(grid.width)*grid.height:raster);
    if(qr&&!luma){
        if(!readQrSamples(input,grid,plane))return OCR_FAILED;
    }else{
        for(DWORD at=0;at<raster;){
            const DWORD count=std::min<DWORD>(raster-at,256*1024);
            BYTE *out=plane.append(at,count);
            if(!out||!readPipeExact(input,out,count))return OCR_FAILED;
            at+=count;
        }
    }
    const BYTE *data=plane.seal();
    if(!data)return OCR_FAILED;
    auto reply=std::make_unique<ScanReply>();
    try{
        if(qr)decodeGrid(grid,*reply,[&](int x,int y){return data[size_t(y)*grid.width+x];});
        else analyzeCrop(request,reinterpret_cast<const DWORD*>(data),*reply,tag);
    }catch(decltype(OCR_EMPTY) code){reply->status=code==OCR_EMPTY?SCAN_NONE:code==OCR_UNAVAILABLE?SCAN_LANGUAGE:SCAN_FAILED;}
    catch(...){reply->status=SCAN_FAILED;}
    if(reply->status!=SCAN_DONE)reply->count=0;
    if(reply->count>DWORD(qr?SCAN_CODES:SCAN_MASKS))return OCR_FAILED;
    DWORD size=8+reply->count*DWORD(qr?sizeof(ScanCode):sizeof(RECT));
    bool ok=size<=sizeof(ScanReply)&&WriteFile(output,reply.get(),size,&n,nullptr)&&n==size;
    SecureZeroMemory(reply.get(),sizeof(ScanReply));
    return ok?0:OCR_FAILED;
}

static int previewRead(HANDLE input,HANDLE output,LPCWSTR tag){
    DWORD bytes=0,n=0;
    if(!readPipeExact(input,&bytes,sizeof(bytes))||bytes<33||bytes>256u*1024*1024)return OCR_FAILED;
    // Replace the full-size staging vector with one bounded transfer block.
    PipeScratch buffer;
    auto &block=buffer.words;
    const DWORD first=std::min<DWORD>(bytes,sizeof(block));
    if(!readPipeExact(input,block,first)||memcmp(block,"\x89PNG\r\n\x1a\n",8))return OCR_FAILED;
    ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(nullptr,0));
    ULARGE_INTEGER length{};length.QuadPart=bytes;
    if(!stream||stream->SetSize(length)!=S_OK)return OCR_FAILED;
    for(DWORD left=bytes;left;){
        const DWORD take=std::min<DWORD>(left,sizeof(block));
        if(left!=bytes&&!readPipeExact(input,block,take))return OCR_FAILED;
        ULONG wrote=0;
        if(stream->Write(block,take,&wrote)!=S_OK||wrote!=take)return OCR_FAILED;
        left-=take;
    }
    if(stream->Seek({},STREAM_SEEK_SET,nullptr)!=S_OK)return OCR_FAILED;
    std::wstring text;
    try{
        deadline=GetTickCount64()+60000;Recognizer ocr;
        if(process(AlRequest{},ocr,tag,&text,stream.Get())!=AL_MATCH)return OCR_FAILED;
    }catch(decltype(OCR_EMPTY) e){return e;}catch(...){return OCR_FAILED;}
    DWORD size=DWORD(text.size()*sizeof(WCHAR));
    return size&&size<=2097152&&WriteFile(output,text.data(),size,&n,nullptr)&&n==size?0:OCR_FAILED;
}

static int previewEncode(HANDLE in,HANDLE out,WCHAR **argv){
    constexpr DWORD plane=672*288*4,bytes=16+2*plane;
    HANDLE section=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,bytes,nullptr);
    if(!section)return 2;
    auto data=static_cast<BYTE*>(MapViewOfFile(section,FILE_MAP_WRITE,0,0,bytes));
    if(!data){CloseHandle(section);return 2;}
    const bool complete=readPipeExact(in,data+16,plane);
    UnmapViewOfFile(data);
    if(!complete){CloseHandle(section);return 2;}
    WCHAR name[40];swprintf_s(name,40,L"%llu",static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(section)));
    WCHAR *request[]={argv[0],argv[1],name,argv[2],argv[3],argv[4],argv[5],argv[6],argv[7],argv[8]};
    int result=formatPreview(request,true);
    if(!result){
        auto mapped=static_cast<const BYTE*>(MapViewOfFile(section,FILE_MAP_READ,0,0,bytes));
        DWORD written=0;
        // The host already owns the source. Only return metadata and the decoded image.
        if(!mapped||!WriteFile(out,mapped,16,&written,nullptr)||written!=16||
           !WriteFile(out,mapped+16+plane,plane,&written,nullptr)||written!=plane)result=3;
        if(mapped)UnmapViewOfFile(mapped);
    }
    CloseHandle(section);return result;
}
