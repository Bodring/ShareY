// ShareY project v1. Loaded only on demand, while the editor owns GDI+.
#define NOMINMAX
#define UNICODE
#include <windows.h>
#include <gdiplus.h>
#include <memory>
#include <wincodec.h>
#include <wrl/client.h>
#include "ProjectApi.h"
#include "ProjectPlist.h"
#include "ExportPng.h"

namespace {
using namespace plist;
using namespace Gdiplus;
using std::wstring;
using std::vector;

struct File {
    HANDLE h;
    ~File(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
struct SaveTarget {
    LPCWSTR path;
    BY_HANDLE_FILE_INFORMATION prior{};
    bool replace=false;
    File open()const{
        return {CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                            nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr)};
    }
    explicit SaveTarget(LPCWSTR name):path(name){
        check(path&&*path);
        // Snapshot the destination before the potentially long encode.
        File file=open();
        if(file.h==INVALID_HANDLE_VALUE){check(GetLastError()==ERROR_FILE_NOT_FOUND);return;}
        check(GetFileInformationByHandle(file.h,&prior)&&
              !(prior.dwFileAttributes&(FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_REPARSE_POINT)));
        replace=true;
    }
    bool publish(LPCWSTR temp)const{
        DWORD flags=MOVEFILE_WRITE_THROUGH;
        if(replace){
            File file=open();
            BY_HANDLE_FILE_INFORMATION now{};
            if(file.h==INVALID_HANDLE_VALUE||!GetFileInformationByHandle(file.h,&now)||
               (now.dwFileAttributes&(FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_REPARSE_POINT))||
               prior.dwVolumeSerialNumber!=now.dwVolumeSerialNumber||
               prior.nFileIndexHigh!=now.nFileIndexHigh||prior.nFileIndexLow!=now.nFileIndexLow||
               prior.nFileSizeHigh!=now.nFileSizeHigh||prior.nFileSizeLow!=now.nFileSizeLow||
               CompareFileTime(&prior.ftLastWriteTime,&now.ftLastWriteTime))return false;
            flags|=MOVEFILE_REPLACE_EXISTING;
        }
        return MoveFileExW(temp,path,flags);
    }
};

static void replaceFile(const SaveTarget &target,const Bytes &bytes,Span image={},size_t split=0){
    LPCWSTR path=target.path;
    check(!bytes.empty()&&bytes.size()<=limit&&image.size<=limit-bytes.size()&&split<=bytes.size());
    wstring tmp=wstring(path)+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    DWORD done=0;bool ok;
    {
        File f{CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)};
        check(f.h!=INVALID_HANDLE_VALUE);
        auto write=[&](const BYTE *data,size_t size){
            return !size||(WriteFile(f.h,data,DWORD(size),&done,nullptr)&&done==size);
        };
        ok=write(bytes.data(),split)&&write(image.data,image.size)&&
           write(bytes.data()+split,bytes.size()-split)&&FlushFileBuffers(f.h);
    }
    if(!ok||!target.publish(tmp.c_str())){
        DeleteFileW(tmp.c_str());throw Invalid{};
    }
}
struct Stream {
    IStream *s=nullptr;
    Stream(){check(CreateStreamOnHGlobal(nullptr,TRUE,&s)==S_OK);}
    ~Stream(){s->Release();}
};
static Bytes png(Bitmap &image){
    const CLSID encoder={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    Stream io;check(image.Save(io.s,&encoder,nullptr)==Ok);
    STATSTG info{};check(io.s->Stat(&info,STATFLAG_NONAME)==S_OK&&info.cbSize.QuadPart<=limit);
    Bytes bytes(info.cbSize.LowPart);ULONG n=0;
    check(io.s->Seek({},STREAM_SEEK_SET,nullptr)==S_OK&&io.s->Read(bytes.data(),ULONG(bytes.size()),&n)==S_OK&&n==bytes.size());
    return bytes;
}
static void budget(uint64_t w,uint64_t h,uint64_t &remaining){
    check(w&&h&&w<=32768&&h<=32768&&w*h<=remaining);remaining-=w*h;
}
struct Picture {
    Span raw;
    UINT w=0,h=0;
    std::unique_ptr<Bitmap> image;
    void inspect(Span data,uint64_t &remaining){
        raw=data;
        check(raw.size>=45&&!memcmp(raw.data,"\x89PNG\r\n\x1a\n\0\0\0\rIHDR",16));
        w=UINT(be(raw.data+16,4));h=UINT(be(raw.data+20,4));budget(w,h,remaining);
        check(!memcmp(raw.data+raw.size-12,"\0\0\0\0IEND\xae\x42\x60\x82",12));
    }
    void decode(){
        Stream io;ULONG n=0;
        check(io.s->Write(raw.data,ULONG(raw.size),&n)==S_OK&&n==raw.size&&io.s->Seek({},STREAM_SEEK_SET,nullptr)==S_OK);
        Bitmap src(io.s,FALSE);
        check(src.GetLastStatus()==Ok&&src.GetWidth()==w&&src.GetHeight()==h);
        image.reset(src.Clone(0,0,int(w),int(h),PixelFormat32bppARGB));
        check(image&&image->GetLastStatus()==Ok);
    }
};
struct Pair {double x,y;};
struct Layer {
    wstring text,face,cursor,ink,styleInk;
    double width=0,thickness=0,opacity=1,size=0,strength=0,radius=0;
    vector<Pair> points;
    vector<POINT> local;
    Pair source{};
    bool hasSource=false;
    Picture picture;
};
struct Document {
    Bytes bytes;
    Picture base;
    vector<Layer> layers;
    vector<Mark> marks;
    vector<DWORD> pixels;
};
// The base PNG produced by this editor is 8-bit RGBA. Use the system
// PNG decoder only when its native output is already straight BGRA.
// The stream borrows the validated document span until CopyPixels returns.
static bool decodeBgra(Document &doc){
    const auto &base=doc.base;
    if(base.raw.data[24]!=8||base.raw.data[25]!=6)return false;
    using Microsoft::WRL::ComPtr;
    struct Apartment {
        HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        ~Apartment(){if(SUCCEEDED(hr))CoUninitialize();}
    } apartment;
    if(FAILED(apartment.hr)&&apartment.hr!=RPC_E_CHANGED_MODE)return false;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||
       FAILED(factory->CreateStream(&stream))||
       FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(base.raw.data),DWORD(base.raw.size)))||
       FAILED(CoCreateInstance(CLSID_WICPngDecoder,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&decoder))))return false;
    UINT w=0,h=0;
    WICPixelFormatGUID format{};
    check(SUCCEEDED(decoder->Initialize(stream.Get(),WICDecodeMetadataCacheOnDemand))&&
          SUCCEEDED(decoder->GetFrame(0,&frame))&&SUCCEEDED(frame->GetSize(&w,&h))&&w==base.w&&h==base.h);
    if(FAILED(frame->GetPixelFormat(&format))||format!=GUID_WICPixelFormat32bppBGRA)return false;
    doc.pixels.resize(size_t(w)*h);
    check(SUCCEEDED(frame->CopyPixels(nullptr,w*4,w*h*4,(BYTE*)doc.pixels.data())));
    return true;
}
static const wchar_t *const cursors[]={L"custom",L"arrow",L"pointing",L"text",L"cross",L"open",
    L"columns",L"rows",L"closed",L"copy",L"prohibited",L"zoom"};
static wstring hex(COLORREF c,int alpha){
    wchar_t buf[10];swprintf_s(buf,10,L"#%02X%02X%02X%02X",GetRValue(c),GetGValue(c),GetBValue(c),alpha);
    return buf;
}
static COLORREF color(wstring s,int &alpha){
    if(!s.empty()&&s[0]=='#')s.erase(0,1);
    if(s.size()==3){wstring t;for(auto c:s){t+=c;t+=c;}s=t;}
    if(s.size()==6)s+=L"FF";
    check(s.size()==8);unsigned v=0;
    for(auto c:s){
        check(iswxdigit(c));v=v*16+(c>='0'&&c<='9'?c-'0':towupper(c)-'A'+10);
    }
    alpha=v&255;return RGB(v>>24,v>>16,v>>8);
}
static bool useLayerInk(int tool){return (tool>=5&&tool<=9)||tool==17;}
static bool useOpacity(int tool){return tool>=13&&tool<=15;}
static Pair point(const Reader &r,Id id){
    auto p=r.array(id,2);check(p.size()==2);
    return {r.real(p[0],-65536,65536),r.real(p[1],-65536,65536)};
}
static void style(const Reader &r,const Dict &item,Mark &m,Layer &layer){
    auto d=r.dict(item.at(L"style"));auto &s=m.style;
    auto num=[&](LPCWSTR key,double low,double high,double fallback){
        return d.count(key)?r.real(d.at(key),low,high):fallback;
    };
    auto str=[&](LPCWSTR key,size_t maxLen,LPCWSTR fallback){
        return d.count(key)?r.string(d.at(key),maxLen):wstring(fallback);
    };
    layer.ink=r.string(item.at(L"ink"),9);layer.width=r.real(item.at(L"width"),0,4096);
    layer.styleInk=str(L"ink",9,L"#FF383CFF");
    layer.thickness=num(L"width",0,40,2);
    layer.size=num(L"size",8,384,36);layer.radius=num(L"radius",0,200,0);
    layer.strength=num(L"strength",1,50,12);layer.opacity=num(L"opacity",0,1,1);
    layer.face=str(L"face",256,L"Системный");layer.cursor=str(L"cursor",32,L"custom");
    for(int i=0;i<12;i++)if(layer.cursor==cursors[i])s.pointer=i;
    wcscpy_s(s.font,LF_FACESIZE,layer.face==L"Системный"||layer.face.size()>=LF_FACESIZE?L"Segoe UI":layer.face.c_str());
    wcscpy_s(s.emoji,16,str(L"symbol",15,L"🙂").c_str());
    s.stroke=color(layer.styleInk,s.alpha);int alpha;auto ink=color(layer.ink,alpha);
    if(useLayerInk(m.tool)){s.stroke=ink;s.alpha=alpha;}
    if(useOpacity(m.tool))s.alpha=lround(layer.opacity*255);
    s.fill=color(str(L"fill",9,L"#00000000"),s.fillAlpha);
    s.outline=color(str(L"outline",9,L"#00000000"),s.outlineAlpha);
    s.size=lround(layer.size);s.radius=lround(layer.radius);s.amount=lround(layer.strength);
    s.width=std::min(40L,lround((m.tool>=5&&m.tool<=9)||m.tool==12||m.tool==16||m.tool==21?layer.width:layer.thickness));
    s.dash=int(num(L"dash",0,2,0));s.bold=d.count(L"bold")?r.flag(d.at(L"bold")):TRUE;
}
static void readProject(Document &doc,LPCWSTR path){
    {
        File f{CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)};
        LARGE_INTEGER size{};DWORD n=0;
        check(f.h!=INVALID_HANDLE_VALUE&&GetFileSizeEx(f.h,&size)&&size.QuadPart>0&&size.QuadPart<=LONGLONG(limit));
        doc.bytes.resize(size.LowPart);
        check(ReadFile(f.h,doc.bytes.data(),size.LowPart,&n,nullptr)&&n==size.LowPart);
    }
    Reader r(doc.bytes);auto root=r.dict(r.root);
    check((r.tag(root.at(L"version"))>>4)==1);r.real(root.at(L"version"),1,1);
    auto ids=r.array(root.at(L"layers"),MAX_MARKS);
    uint64_t remaining=PROJECT_PIXELS;
    doc.base.inspect(r.block(root.at(L"image"),4,1,limit),remaining);
    int h=doc.base.h;bool crop=false;
    doc.layers.resize(ids.size());doc.marks.resize(ids.size());
    auto local=[&](Pair p){return POINT{lround(p.x),lround(h-p.y)};};
    size_t paths=0;
    for(size_t i=0;i<ids.size();i++){
        auto d=r.dict(ids[i]);auto &m=doc.marks[i];auto &layer=doc.layers[i];
        auto tool=r.string(d.at(L"tool"),40);
        for(int j=1;j<=22;j++)if(tool==barIds[j-1])m.tool=j;
        check(m.tool&&m.tool!=4);m.origin=int(i)+1;
        m.angle=-r.real(d.at(L"rotation"),-100,100);
        m.locked=m.tool>=5&&m.tool!=22&&d.count(L"locked")&&r.flag(d.at(L"locked"));
        layer.text=r.string(d.at(L"text"),PROJECT_TEXT);m.text=layer.text.c_str();
        if(m.tool==12)m.number=std::clamp(_wtoi(m.text),0,99999999);
        style(r,d,m,layer);
        auto pairs=r.array(d.at(L"points"),MARK_PATH);
        check(pairs.size()>=2);paths+=pairs.size();check(paths<=size_t(MAX_MARKS)*MARK_PATH);
        double x0=65536,y0=65536,x1=-65536,y1=-65536;
        for(auto id:pairs){
            auto p=point(r,id);layer.points.push_back(p);layer.local.push_back(local(p));
            x0=std::min(x0,p.x);x1=std::max(x1,p.x);y0=std::min(y0,p.y);y1=std::max(y1,p.y);
        }
        if(m.tool<4){
            check(!crop&&x1>0&&y1>0&&x0<doc.base.w&&y0<h);crop=true;
        }
        if(m.tool==7||m.tool==8||m.tool==9){
            m.a=layer.local.front();m.b=layer.local.back();
        }else{
            check(x1>x0&&y1>y0&&(x1-x0)*(y1-y0)<=PROJECT_PIXELS);
            m.a=local({x0,y1});m.b=local({x1,y0});
            m.b.x=std::max(m.b.x,m.a.x+1);m.b.y=std::max(m.b.y,m.a.y+1);
        }
        if(m.tool==9||m.tool==3){m.points=layer.local.data();m.count=int(pairs.size());}
        if(d.count(L"source")){layer.source=point(r,d.at(L"source"));layer.hasSource=true;m.src=local(layer.source);}
        if(d.count(L"picture"))layer.picture.inspect(r.block(d.at(L"picture"),4,1,limit),remaining);
        if(m.tool==14&&!layer.hasSource)m.src={-262144,-262144};
    }
    // No decoding until all metadata, PNG dimensions and the aggregate budget pass.
    if(!decodeBgra(doc)){
        auto &base=doc.base;base.decode();
        doc.pixels.resize(size_t(base.w)*base.h);
        Rect rect(0,0,base.w,base.h);BitmapData data{};
        check(base.image->LockBits(&rect,ImageLockModeRead,PixelFormat32bppARGB,&data)==Ok);
        for(UINT y=0;y<base.h;y++)memcpy(doc.pixels.data()+y*base.w,(BYTE*)data.Scan0+ptrdiff_t(y)*data.Stride,base.w*4);
        base.image->UnlockBits(&data);base.image.reset();
    }
    for(size_t i=0;i<ids.size();i++){
        auto &p=doc.layers[i].picture;
        if(p.raw.size){p.decode();doc.marks[i].image=p.image.get();}
    }
}
static Bytes encodePixels(const DWORD *pixels,int w,int h,bool opaque,int percent){
    check(pixels&&w>0&&h>0&&percent>=100&&percent<=800);
    int tw=MulDiv(w,percent,100),th=MulDiv(h,percent,100);
    uint64_t cap=PROJECT_PIXELS;budget(tw,th,cap);
    vector<DWORD> normalized;
    // ScreenCapture already makes most frames opaque. Borrow these pixels
    // exactly as for PNG export. Never modify or trust undefined alpha.
    if(opaque&&!std::all_of(pixels,pixels+size_t(w)*h,[](DWORD p){return (p>>24)==255;})){
        normalized.assign(pixels,pixels+size_t(w)*h);
        for(auto &p:normalized)p|=0xff000000;
        pixels=normalized.data();
    }
    Bitmap src(w,h,w*4,PixelFormat32bppARGB,(BYTE*)pixels);
    if(percent==100)return png(src);
    Bitmap out(tw,th,PixelFormat32bppARGB);
    {
        Graphics g(&out);g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        check(g.DrawImage(&src,Rect(0,0,tw,th),0,0,w,h,UnitPixel)==Ok);
    }
    return png(out);
}
// Only newly created projects pass straight ARGB. Keep hidden RGB even
// at zero opacity, and retain the alpha channel for desktop captures.
static std::unique_ptr<output::PngPages> projectImage(const ProjectFrame &f,bool opaque){
    Bitmap source(f.width,f.height,f.width*4,PixelFormat32bppARGB,(BYTE*)f.pixels);
    check(source.GetLastStatus()==Ok);
    output::DisplayPng dpi{uint32_t(source.GetHorizontalResolution()*100./2.54),
                           uint32_t(source.GetVerticalResolution()*100./2.54)};
    check(dpi.ppmX&&dpi.ppmY);
    auto encoded=std::make_unique<output::PngPages>(size_t(1+f.width*4)*f.height,limit);
    auto row=[&](int y,Bytes &raw){
        const DWORD *line=f.pixels+size_t(y)*f.width;
        const DWORD mask=opaque?0xff000000u:0;
        for(int x=0;x<f.width;x++){
            DWORD pixel=line[x]|mask;
            raw[4*x+1]=uint8_t(pixel>>16);
            raw[4*x+2]=uint8_t(pixel>>8);
            raw[4*x+3]=uint8_t(pixel);
            raw[4*x+4]=uint8_t(pixel>>24);
        }
    };
    output::pngRows({f.width,f.height},false,1,*encoded,true,&dpi,row);
    return encoded;
}

static bool same(POINT a,POINT b){return a.x==b.x&&a.y==b.y;}
static Id writeLayer(Writer &w,const Mark &m,const Mark *old,const Layer *layer,int h,uint64_t &remaining){
    const auto &s=m.style;const auto &o=old?old->style:s;
    check(m.tool>=1&&m.tool<=22&&m.tool!=4&&std::abs(m.angle)<=100);
    check((unsigned)s.pointer<12);
    bool keepInk=old&&s.stroke==o.stroke&&s.alpha==o.alpha;
    bool keepWidth=old&&s.width==o.width;
    wstring ink=hex(s.stroke,useOpacity(m.tool)?255:s.alpha);
    wstring content=m.text?m.text:L"";
    if(m.tool==12&&(!old||m.number!=old->number))content=std::to_wstring(m.number);
    if(m.tool==15&&(!old||wcscmp(s.emoji,o.emoji)))content=s.emoji;
    check(content.size()<=PROJECT_TEXT);
    Dict style={
        {L"face",w.string(old&&!wcscmp(s.font,o.font)?layer->face:wstring(s.font))},
        {L"cursor",w.string(old&&s.pointer==o.pointer?layer->cursor:wstring(cursors[s.pointer]))},
        {L"symbol",w.string(s.emoji)},{L"bold",w.flag(s.bold)},
        {L"ink",w.string(keepInk|| (old&&useOpacity(m.tool))?layer->styleInk:ink)},
        {L"fill",w.string(hex(s.fill,s.fillAlpha))},{L"outline",w.string(hex(s.outline,s.outlineAlpha))},
        {L"width",w.real(keepWidth?layer->thickness:s.width)},
        {L"size",w.real(old&&s.size==o.size?layer->size:s.size)},
        {L"strength",w.real(old&&s.amount==o.amount?layer->strength:s.amount)},
        {L"radius",w.real(old&&s.radius==o.radius?layer->radius:s.radius)},
        {L"opacity",w.real(old&&(!useOpacity(m.tool)||s.alpha==o.alpha)?layer->opacity:useOpacity(m.tool)?s.alpha/255.:1.)},
        {L"dash",w.integer(s.dash)}
    };
    Dict item={
        {L"style",w.dict(style)},{L"tool",w.string(barIds[m.tool-1])},{L"text",w.string(content)},
        {L"width",w.real(keepWidth?layer->width:s.width)},{L"ink",w.string(keepInk?layer->ink:ink)},
        {L"rotation",w.real(-m.angle)},{L"locked",w.flag(m.locked)}
    };
    auto pointId=[&](Pair p){
        check(std::abs(p.x)<=65536&&std::abs(p.y)<=65536);
        return w.array({w.real(p.x),w.real(p.y)});
    };
    auto pointFrom=[&](POINT p){return Pair{double(p.x),double(h-p.y)};};
    vector<Id> points;
    bool unchanged=old&&same(m.a,old->a)&&same(m.b,old->b)&&m.count==old->count&&
        (!m.count||!memcmp(m.points,old->points,sizeof(POINT)*m.count));
    if(unchanged){
        for(auto p:layer->points)points.push_back(pointId(p));
    }else if(m.tool==9||m.tool==3){
        check(m.points&&m.count>=1&&m.count<=MARK_PATH);
        for(int i=0;i<m.count;i++)points.push_back(pointId(pointFrom(m.points[i])));
        if(points.size()==1)points.push_back(points.front());
    }else{
        if(m.tool!=7&&m.tool!=8){
            double area=std::abs(double(m.b.x-m.a.x)*(m.b.y-m.a.y));check(area>0&&area<=PROJECT_PIXELS);
        }
        points={pointId(pointFrom(m.a)),pointId(pointFrom(m.b))};
    }
    item[L"points"]=w.array(points);
    if((m.tool==14&&!old)||(layer&&layer->hasSource))
        item[L"source"]=pointId(old&&same(m.src,old->src)?layer->source:pointFrom(m.src));
    if(m.image){
        auto &bmp=*(Bitmap*)m.image;budget(bmp.GetWidth(),bmp.GetHeight(),remaining);
        if(old&&old->image==m.image)item[L"picture"]=w.data(layer->picture.raw);
        else{Bytes bytes=png(bmp);item[L"picture"]=w.data({bytes.data(),bytes.size()});}
    }else check(m.tool!=13||old);
    return w.dict(item);
}
static void writeProject(LPCWSTR path,const ProjectFrame &frame,bool opaque){
    SaveTarget target(path);
    check(frame.count>=0&&frame.count<=MAX_MARKS&&frame.pixels);
    uint64_t remaining=PROJECT_PIXELS;budget(frame.width,frame.height,remaining);
    auto *doc=(Document*)frame.owner;
    // Keep the PNG separate until publication. The document owns loaded
    // images and the local buffer owns newly encoded ones.
    Bytes encoded;
    Span raw;
    std::unique_ptr<output::PngPages> pages;
    auto legacy=[&]{
        pages.reset();
        encoded=encodePixels(frame.pixels,frame.width,frame.height,opaque,100);
        raw={encoded.data(),encoded.size()};
    };
    if(doc)raw=doc->base.raw;
    else{
        try{
            pages=projectImage(frame,opaque);
            raw={pages->data(),pages->size()};
        }catch(...){legacy();}
    }
    size_t split=0;
    auto pack=[&](uint64_t remaining){
        Writer w;
        Id image=w.externalData(raw.size);
        split=w.buf.size();
        vector<Id> layers;bool crop=false;
        for(int i=0;i<frame.count;i++){
            auto &m=frame.marks[i];int index=m.origin-1;
            if(m.tool<=3){check(!crop);crop=true;}
            bool original=doc&&index>=0&&size_t(index)<doc->layers.size()&&doc->marks[index].tool==m.tool;
            layers.push_back(writeLayer(w,m,original?&doc->marks[index]:nullptr,
                original?&doc->layers[index]:nullptr,frame.height,remaining));
        }
        w.finish(w.dict({{L"version",w.integer(1)},{L"image",image},{L"layers",w.array(layers)}}));
        return std::move(w.buf);
    };
    Bytes metadata;
    try{metadata=pack(remaining);}
    catch(const Writer::NoRoom&){
        // Different compression can leave too little space for the layers.
        // Retry with the original PNG before a file is created.
        if(!pages)throw;
        legacy();
        metadata=pack(remaining);
    }
    replaceFile(target,metadata,raw,split);
}
} // namespace

extern "C" BOOL projectRead(LPCWSTR path,ProjectFrame *out){
    try{
        auto doc=std::make_unique<Document>();readProject(*doc,path);
        *out={int(doc->base.w),int(doc->base.h),int(doc->marks.size()),doc->pixels.data(),doc->marks.data(),doc.get()};
        doc.release();return TRUE;
    }catch(...){return FALSE;}
}
extern "C" void projectClose(ProjectFrame *frame){
    delete (Document*)frame->owner;*frame={};
}
extern "C" BOOL projectWrite(LPCWSTR path,const ProjectFrame *frame){
    // Screen captures can have an undefined fourth byte. Keep them opaque.
    try{writeProject(path,*frame,true);return TRUE;}catch(...){return FALSE;}
}
extern "C" BOOL projectWritePng(LPCWSTR path,const ProjectFrame *frame){
    try{writeProject(path,*frame,false);return TRUE;}catch(...){return FALSE;}
}
extern "C" BOOL projectExport(LPCWSTR path,const DWORD *pixels,int width,int height,int scale){
    try{
        SaveTarget target(path);
        replaceFile(target,encodePixels(pixels,width,height,false,scale));return TRUE;
    }catch(...){return FALSE;}
}
