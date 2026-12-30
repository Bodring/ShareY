#pragma once
extern "C" {
#include "third_party/quirc/quirc.h"
}
static bool qrPayload(const quirc_data& data,WCHAR (&out)[SCAN_PAYLOAD]){
    if(data.payload_len<1||data.payload_len>=SCAN_PAYLOAD||memchr(data.payload,0,data.payload_len))return false;
    UINT page=data.data_type==QUIRC_DATA_TYPE_KANJI||data.eci==20?932:CP_UTF8;
    if(data.eci&&data.eci!=26&&data.eci!=20){
        switch(data.eci){
            case 1:case 3:page=28591;break;
            case 4:page=28592;break;
            case 7:page=28595;break;
            case 22:page=1251;break;
            case 23:page=1252;break;
            case 29:page=54936;break;
            default:return false;
        }
    }
    auto convert=[&](UINT cp){
        return MultiByteToWideChar(cp,cp==CP_UTF8?MB_ERR_INVALID_CHARS:0,
            reinterpret_cast<const char*>(data.payload),data.payload_len,out,SCAN_PAYLOAD-1);
    };
    int length=convert(page);
    if(!length&&!data.eci&&page==CP_UTF8)length=convert(28591);
    if(length<1)return false;
    out[length]=0;return true;
}
// Mapped editor selections and streamed gallery images use the same sampling
// grid. Coordinates returned by quirc always map back to the original frame.
struct QrGrid {
    const int w,h,stride,width,height;
    QrGrid(int x,int y):w(x),h(y),stride(std::max(1,(std::max(x,y)+4095)/4096)),
        width((x+stride-1)/stride),height((y+stride-1)/stride){}
};
static BYTE qrLuma(DWORD c){
    return static_cast<BYTE>((77*((c>>16)&255)+150*((c>>8)&255)+29*(c&255)+128)>>8);
}
template<typename PixelAt>
static void decodeGrid(const QrGrid &grid,ScanReply &reply,PixelAt sample){
    reply.count=0;reply.status=SCAN_NONE;
    const auto &[w,h,stride,width,height]=grid;
    constexpr int pad=16;
    std::unique_ptr<quirc,decltype(&quirc_destroy)> decoder(quirc_new(),quirc_destroy);
    if(!decoder||quirc_resize(decoder.get(),width+2*pad,height+2*pad))throw E_OUTOFMEMORY;
    for(int pass=0;pass<2&&!reply.count;pass++){
        BYTE *gray=quirc_begin(decoder.get(),nullptr,nullptr);
        memset(gray,255,size_t(width+2*pad)*(height+2*pad));
        for(int y=0;y<height;y++){
            BYTE *out=gray+(y+pad)*(width+2*pad)+pad;
            for(int x=0;x<width;x++){
                BYTE luma=sample(x,y);
                out[x]=static_cast<BYTE>(pass?255-luma:luma);
            }
        }
        quirc_end(decoder.get());
        for(int i=0;i<quirc_count(decoder.get());i++){
            quirc_code code{};quirc_data data{};
            quirc_extract(decoder.get(),i,&code);
            if(quirc_decode(&code,&data)){
                quirc_flip(&code);
                if(quirc_decode(&code,&data))continue;
            }
            if(reply.count==SCAN_CODES){reply.count=0;reply.status=SCAN_MANY;return;}
            auto& result=reply.codes[reply.count];
            RECT box={w,h,0,0};
            bool clipped=false;
            for(auto p:code.corners){
                LONG x=(p.x-pad)*stride,y=(p.y-pad)*stride;
                if(x< -stride||y< -stride||x>w+stride||y>h+stride)clipped=true;
                box.left=std::min(box.left,x);box.top=std::min(box.top,y);
                box.right=std::max(box.right,x);box.bottom=std::max(box.bottom,y);
            }
            RECT frame={0,0,w,h};
            if(clipped||!IntersectRect(&result.bounds,&box,&frame))continue;
            if(!qrPayload(data,result.text)){reply.status=SCAN_UNSUPPORTED;continue;}
            reply.count++;
        }
    }
    if(reply.count)reply.status=SCAN_DONE;
}
static void decodeCodes(const DWORD *src,int w,int h,ScanReply& reply){
    QrGrid grid(w,h);
    decodeGrid(grid,reply,[&](int x,int y){
        return qrLuma(src[size_t(y*grid.stride)*w+x*grid.stride]);
    });
}
static void analyzeCrop(const ScanRequest &request,const DWORD *frame,ScanReply &reply,LPCWSTR tag){
    if(request.kind==SCAN_QR){decodeCodes(frame,int(request.width),int(request.height),reply);return;}
    ComPtr<IStream> image;check(CreateStreamOnHGlobal(nullptr,TRUE,&image));
    // The WIC PNG path only reads the provided memory. Never create a file.
    encode(image.Get(),reinterpret_cast<BYTE*>(const_cast<DWORD*>(frame)),request.width,request.height,false);
    check(image->Seek({},STREAM_SEEK_SET,nullptr));
    if(request.kind==SCAN_REVIEW){
        STATSTG stat{};check(image->Stat(&stat,STATFLAG_NONAME));
        if(!stat.cbSize.QuadPart||stat.cbSize.QuadPart>320ull*1024*1024)throw E_INVALIDARG;
        std::vector<BYTE> bytes(stat.cbSize.LowPart);ULONG read=0;
        check(image->Read(bytes.data(),stat.cbSize.LowPart,&read));if(read!=stat.cbSize.LowPart)throw E_FAIL;
        reply.status=showOcr(request.style,tag,&bytes)?SCAN_FAILED:SCAN_DONE;return;
    }
    deadline=GetTickCount64()+60000;Recognizer ocr;
    if(request.kind==SCAN_REDACT){
        if(process(AlRequest{},ocr,tag,nullptr,image.Get(),&reply)!=AL_MATCH)throw E_FAIL;
    }else{
        std::wstring text;
        if(process(AlRequest{},ocr,tag,&text,image.Get())!=AL_MATCH)throw E_FAIL;
        if(text.size()>=ARRAYSIZE(reply.text)){reply.status=SCAN_MANY;return;}
        wcscpy_s(reply.text,ARRAYSIZE(reply.text),text.c_str());reply.status=SCAN_DONE;
    }
}
static int runScan(HANDLE input,LPCWSTR tag){
    ScanRequest request{};DWORD n=0;
    if(!ReadFile(input,&request,sizeof(request),&n,nullptr)||n!=sizeof(request)||
       !request.frame||!request.reply||request.kind<SCAN_REDACT||request.kind>SCAN_TEXT||
       !request.width||!request.height||request.width>32768||request.height>32768||
       UINT64(request.width)*request.height>SCAN_LIMIT||request.style.language>=6)return OCR_FAILED;
    auto frame=static_cast<const DWORD*>(MapViewOfFile(request.frame,FILE_MAP_READ,0,0,size_t(request.width)*request.height*4));
    auto reply=frame?static_cast<ScanReply*>(MapViewOfFile(request.reply,FILE_MAP_WRITE,0,0,sizeof(ScanReply))):nullptr;
    CloseHandle(request.frame);CloseHandle(request.reply);
    if(!reply){
        if(frame)UnmapViewOfFile(frame);
        return OCR_FAILED;
    }
    reply->count=0;reply->status=SCAN_FAILED;
    try{analyzeCrop(request,frame,*reply,tag);}
    catch(decltype(OCR_EMPTY) code){
        reply->status=code==OCR_EMPTY?SCAN_NONE:code==OCR_UNAVAILABLE?SCAN_LANGUAGE:SCAN_FAILED;
    }catch(...){reply->status=SCAN_FAILED;}
    UnmapViewOfFile(frame);UnmapViewOfFile(reply);return 0;
}
