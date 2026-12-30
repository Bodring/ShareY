#pragma once
#include "ViewerFiles.h"
namespace view {
// Preserve straight alpha in the source for PNG / DIBV5. Only the display
// surface and the comparison of visible colors use premultiplied channels.
struct Image {
    int w=0,h=0;
    DWORD size=0;
    HBITMAP bitmap=nullptr;
    std::vector<BYTE> pixels;
    Image(int width,int height):w(width),h(height),pixels(size_t(w)*h*4){}
    ~Image(){if(bitmap)DeleteObject(bitmap);}
    Image(const Image&)=delete;
    Image& operator=(const Image&)=delete;
    void prepare(const std::atomic_bool *cancel=nullptr){
        BITMAPINFO info{};
        info.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB,0,0,0,0,0};
        void *raw=nullptr;
        bitmap=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&raw,nullptr,0);
        if(!bitmap||!raw)throw VIEW_FAILED;
        for(int y=0;y<h;y++){
            if(cancel&&cancel->load())throw VIEW_CHANGED;
            BYTE *out=static_cast<BYTE*>(raw)+y*w*4;
            const BYTE *src=pixels.data()+y*w*4;
            for(int x=0;x<w;x++,src+=4,out+=4){
                unsigned a=out[3]=src[3];
                for(int c=0;c<3;c++)out[c]=(src[c]*a+127)/255;
            }
        }
    }
};
using Photo=std::shared_ptr<Image>;
static Photo load(LPCWSTR path,bool compare,bool display=true){
    File file(path);
    deadline=GetTickCount64()+45000;
    // Read the pinned handle once. A second open by the WinRT filename
    // decoder can require exclusive sharing and race file replacement.
    ComPtr<IStream> source;
    check(CreateStreamOnHGlobal(nullptr,TRUE,&source));
    ULARGE_INTEGER size{};size.LowPart=file.size;
    check(source->SetSize(size));
    HGLOBAL memory=nullptr;check(GetHGlobalFromStream(source.Get(),&memory));
    void *dst=GlobalLock(memory);if(!dst)throw VIEW_FAILED;
    DWORD count=0;BOOL read=ReadFile(file.h,dst,file.size,&count,nullptr);
    GlobalUnlock(memory);
    if(!read||count!=file.size)throw VIEW_FAILED;
    ComPtr<IInspectable> stream;
    check(CreateRandomAccessStreamOverStream(source.Get(),BSOS_DEFAULT,iidRandomStream,
        reinterpret_cast<void**>(stream.GetAddressOf())));
    auto decoders=factory<Decoders>(L"Windows.Graphics.Imaging.BitmapDecoder",iidDecoders);
    ComPtr<Operation<IInspectable>> decoding;
    check(decoders->create(stream.Get(),&decoding));
    auto frame=query<Frame>(wait(decoding).Get(),iidFrame);
    UINT32 w=0,h=0,oriented=0;
    check(frame->width(&w));check(frame->height(&h));check(frame->orientedWidth(&oriented));
    if(!w||!h||UINT64(w)*h>(compare?128000000ull:64000000ull)||w>131072||h>131072)throw VIEW_FAILED;
    const double scale=compare?std::min(1.,2560./std::max(w,h)):1.;
    UINT32 width=std::max(1u,UINT32(std::lround(w*scale)));
    UINT32 height=std::max(1u,UINT32(std::lround(h*scale)));
    ComPtr<IInspectable> transform;
    check(RoActivateInstance(String(L"Windows.Graphics.Imaging.BitmapTransform").value,&transform));
    auto resize=query<Transform>(transform.Get(),iidTransform);
    check(resize->setWidth(width));check(resize->setHeight(height));
    check(resize->setInterpolation(3));
    ComPtr<Operation<Pixels>> data;
    // Frame zero, BGRA8, straight alpha, respect EXIF orientation, sRGB.
    check(frame->pixels(87,1,resize.Get(),1,1,&data));
    UINT32 bytes=0;BYTE *raw=nullptr;
    check(wait(data)->detach(&bytes,&raw));
    std::unique_ptr<BYTE,decltype(&CoTaskMemFree)> decoded(raw,CoTaskMemFree);
    if(!raw||bytes!=UINT64(width)*height*4)throw VIEW_FAILED;
    if(oriented!=w)std::swap(width,height);
    if(stop&&stop->load())throw VIEW_CHANGED;
    auto picture=std::make_shared<Image>(width,height);
    picture->size=file.size;
    CopyMemory(picture->pixels.data(),raw,bytes);decoded.reset();
    if(display)picture->prepare(stop);
    return picture;
}
struct Diff {
    Photo map;
    unsigned changed=0;
    unsigned tenths()const{
        if(!map)return 0;
        unsigned count=map->w*map->h;
        return unsigned((UINT64(changed)*1000+count/2)/count);
    }
};
static Diff difference(const Image& a,const Image& b,int threshold,const std::atomic_bool *cancel=nullptr){
    int w=std::max(a.w,b.w),h=std::max(a.h,b.h);
    if(threshold<0||threshold>64||w>2560||h>2560||w<=0||h<=0)throw VIEW_FAILED;
    auto output=std::make_shared<Image>(w,h);
    unsigned changed=0;
    int ax=(w-a.w)/2,ay=(h-a.h)/2,bx=(w-b.w)/2,by=(h-b.h)/2;
    const BYTE blank[4]={};
    // Outside a centered image is transparent. Ignore unobservable RGB
    // behind transparent pixels. A change of opacity still counts.
    for(int y=0;y<h;y++){
        if(cancel&&cancel->load())throw VIEW_CHANGED;
        const BYTE *rowA=y>=ay&&y<ay+a.h?a.pixels.data()+(y-ay)*a.w*4:nullptr;
        const BYTE *rowB=y>=by&&y<by+b.h?b.pixels.data()+(y-by)*b.w*4:nullptr;
        BYTE *out=output->pixels.data()+y*w*4;
        for(int x=0;x<w;x++,out+=4){
            const BYTE *p=rowA&&x>=ax&&x<ax+a.w?rowA+(x-ax)*4:blank;
            const BYTE *q=rowB&&x>=bx&&x<bx+b.w?rowB+(x-bx)*4:blank;
            int delta=std::abs(int(p[3])-q[3]),sum=0;
            for(int k=0;k<3;k++){
                int one=(p[k]*p[3]+127)/255,two=(q[k]*q[3]+127)/255;
                delta=std::max(delta,std::abs(one-two));sum+=one;
            }
            if(delta>threshold){
                out[0]=104;out[1]=66;out[2]=255;changed++;
            }else{
                BYTE level=BYTE(26+sum/7);
                out[0]=level+9;out[1]=level+2;out[2]=level;
            }
            out[3]=255;
        }
    }
    output->prepare(cancel);
    return {std::move(output),changed};
}
static std::vector<BYTE> png(const Image& image){
    ComPtr<IStream> stream;
    check(CreateStreamOnHGlobal(nullptr,TRUE,&stream));
    encode(stream.Get(),const_cast<BYTE*>(image.pixels.data()),image.w,image.h,false);
    STATSTG info{};check(stream->Stat(&info,STATFLAG_NONAME));
    if(info.cbSize.HighPart||info.cbSize.LowPart<33||info.cbSize.LowPart>256u*1024*1024)throw VIEW_FAILED;
    std::vector<BYTE> bytes(info.cbSize.LowPart);
    check(stream->Seek({},STREAM_SEEK_SET,nullptr));
    ULONG n=0;check(stream->Read(bytes.data(),ULONG(bytes.size()),&n));
    if(n!=bytes.size())throw VIEW_FAILED;
    return bytes;
}
static void edit(const Image& image){
    WCHAR app[MAX_PATH];DWORD n=GetModuleFileNameW(nullptr,app,MAX_PATH);
    if(!n||n>=MAX_PATH||!PathRemoveFileSpecW(app)||!PathRemoveFileSpecW(app)||
       !PathAppendW(app,L"ShareY.exe"))throw VIEW_FAILED;
    auto bytes=png(image);
    if(stop&&stop->load())throw VIEW_CHANGED;
    HANDLE section=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,DWORD(bytes.size()),nullptr);
    if(!section)throw VIEW_FAILED;
    void *data=MapViewOfFile(section,FILE_MAP_WRITE,0,0,bytes.size());
    if(data){CopyMemory(data,bytes.data(),bytes.size());UnmapViewOfFile(data);}
    BOOL done=data&&editMappedShot(app,section,0,DWORD(bytes.size()));
    CloseHandle(section);
    if(!done)throw VIEW_FAILED;
}
struct Block {
    HGLOBAL h=nullptr;
    void *p=nullptr;
    explicit Block(size_t size){
        h=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,size);
        if(h)p=GlobalLock(h);
        if(!p){if(h)GlobalFree(h);throw VIEW_FAILED;}
    }
    Block(const Block&)=delete;
    Block& operator=(const Block&)=delete;
    void unlock(){if(p){GlobalUnlock(h);p=nullptr;}}
    ~Block(){unlock();if(h)GlobalFree(h);}
};
struct SystemImages {
    bool open(HWND owner){return OpenClipboard(owner);}
    bool reset(){return EmptyClipboard();}
    bool put(UINT format,HGLOBAL data){return SetClipboardData(format,data)!=nullptr;}
    DWORD sequence(){return GetClipboardSequenceNumber();}
    void close(){CloseClipboard();}
};
template<class Clipboard=SystemImages>
static int copyImage(HWND owner,const Image& image,DWORD sequence,Clipboard clipboard={}){
    auto bytes=png(image);
    UINT format=RegisterClipboardFormatW(L"PNG");
    if(!format)throw VIEW_BUSY;
    Block encoded(bytes.size()),dib(sizeof(BITMAPV5HEADER)+image.pixels.size());
    CopyMemory(encoded.p,bytes.data(),bytes.size());encoded.unlock();
    auto *header=static_cast<BITMAPV5HEADER*>(dib.p);
    header->bV5Size=sizeof(*header);header->bV5Width=image.w;header->bV5Height=-image.h;
    header->bV5Planes=1;header->bV5BitCount=32;header->bV5Compression=BI_BITFIELDS;
    header->bV5RedMask=0xff0000;header->bV5GreenMask=0xff00;
    header->bV5BlueMask=0xff;header->bV5AlphaMask=0xff000000;header->bV5CSType=LCS_sRGB;
    header->bV5SizeImage=DWORD(image.pixels.size());header->bV5Intent=LCS_GM_IMAGES;
    CopyMemory(header+1,image.pixels.data(),image.pixels.size());dib.unlock();
    for(int i=0;i<6;i++){
        if(!clipboard.open(owner)){Sleep(10);continue;}
        int result=VIEW_BUSY;
        if((stop&&stop->load())||clipboard.sequence()!=sequence)result=VIEW_CHANGED;
        else if(clipboard.reset()){
            if(clipboard.put(format,encoded.h)){encoded.h=nullptr;result=0;}
            if(clipboard.put(CF_DIBV5,dib.h)){dib.h=nullptr;result=0;}
        }
        clipboard.close();return result;
    }
    return VIEW_BUSY;
}
} // namespace view
