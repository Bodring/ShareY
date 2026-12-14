// No desktop capture. Exercise the same GDI and mapping path with a memory DC.
#include "../ScreenCapture.cpp"
#include <cassert>
#include <cstdio>

static void policy(){
    DISPLAYCONFIG_PATH_INFO p[2]{};
    DISPLAYCONFIG_MODE_INFO m[2]{};
    for(int i=0;i<2;i++){
        m[i].infoType=DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE;
        m[i].sourceMode.width=1920;m[i].sourceMode.height=1080;
        m[i].sourceMode.position.x=(i-1)*1920;
        p[i].sourceInfo.modeInfoIdx=i;p[i].targetInfo.id=i;
    }
    DisplayColor colors[]={ColorSDR,ColorHDR};
    auto hdr=[&](Box box,Mode mode=Auto,const WCHAR *rule=L""){
        return needsHdr(box,mode,rule,lstrlenW(rule),p,2,m,2,
            [&](auto t){return colors[t.id];},[](auto t){return t.id+1ull;});
    };
    Box left{-1920,0,1920,1080},right{0,0,1920,1080},both{-100,50,200,800};
    assert(!hdr(left)&&hdr(right)&&hdr(both));
    assert(hdr(left,AlwaysCheck));
    assert(!hdr(right,Auto,L"0000000000000002:2,"));
    assert(hdr(both,Auto,L"0000000000000002:2,"));
    assert(hdr(right,Auto,L"0000000000000002:2"));
    assert(hdr(left,Auto,L"0000000000000001:1,"));
    colors[1]=ColorUnknown;assert(hdr(right));
    colors[1]=ColorAdvanced;assert(hdr(right));
    colors[1]=ColorSDR;assert(!hdr(both));
    assert(hdr({0,1080,1,1}));
    p[0].sourceInfo.modeInfoIdx=10;assert(hdr(left));
    assert(inside({-50,0,100,100},{-1920,-70,3840,1200}));
    assert(!inside({INT32_MAX,0,1,1},right));
    assert(!valid({0,INT32_MAX,32,32}));
    assert(!valid({0,0,0,1}));
    assert(!syScreenFrameBytes(8193,8192));
    Frame out{};
    Box bad{0,0,-1,42};
    assert(screenGrab(&bad,0,0,nullptr,&out)==Invalid&&!out.pixels&&!out.bitmap);
}

struct Section {
    HANDLE owned;
    ~Section(){if(owned)CloseHandle(owned);}
};

int main(){
    policy();
    Surface source(nullptr);
    constexpr Box full{0,0,161,85},crop{3,6,131,67};
    auto raw=source.select(full,nullptr);
    assert(raw&&GdiFlush());
    for(int y=0;y<full.h;y++)for(int x=0;x<full.w;x++)
        raw[y*full.w+x]=uint32_t((x<<16)|(y<<8)|0x3a);
    DWORD size=syScreenFrameBytes(crop.w,crop.h);
    Section section{CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,size,nullptr)};
    assert(section.owned);
    View reader{MapViewOfFile(section.owned,FILE_MAP_READ,0,0,size)};
    assert(reader.ptr);
    auto empty=[](HDC,Box){};
    Frame out{};
    Section small{CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,4096,nullptr)};
    assert(small.owned&&readFrame(source.dc,crop,small.owned,SRCCOPY,empty,&out)==Unavailable&&!out.pixels&&!out.bitmap);
    assert(readFrame(source.dc,crop,nullptr,SRCCOPY,empty,&out)==Ok);
    out.release();
    // Monochrome white cursor with an off-centre hotspot, clipped at the top.
    BYTE mask[128]{},paint[128];memset(paint,255,sizeof(paint));
    HCURSOR cursor=CreateCursor(GetModuleHandleW(nullptr),4,7,32,32,mask,paint);
    assert(cursor);
    DWORD objects=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS),handles=0;
    assert(GetProcessHandleCount(GetCurrentProcess(),&handles));
    for(int pass=0;pass<128;pass++){
        bool visible=pass%2!=0;
        auto overlay=[&](HDC dc,Box rect){
            if(visible)drawPointer(dc,rect,cursor,{rect.x+10,rect.y+3});
        };
        assert(readFrame(source.dc,crop,pass%4<2?section.owned:nullptr,SRCCOPY,overlay,&out)==Ok);
        assert(bool(out.bitmap)==(pass%4>=2));
        auto pixels=static_cast<const uint32_t*>(out.pixels);
        for(int y=0;y<crop.h;y++)for(int x=0;x<crop.w;x++){
            auto expected=raw[(crop.y+y)*full.w+crop.x+x]|0xff000000u;
            if(visible&&x>=6&&x<38&&y<28)expected=0xffffffffu;
            assert(pixels[y*crop.w+x]==expected);
        }
        if(pass%4<2)assert(!memcmp(out.pixels,reader.ptr,size));
        out.release();
    }
    DWORD now=0;assert(GetProcessHandleCount(GetCurrentProcess(),&now));
    assert(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)==objects&&now==handles);
    DestroyCursor(cursor);
    puts("128 frames, all pixels, opaque BGRA, clipped cursor, private/shared sections, bounds, HDR policy and stable handles OK");
}
