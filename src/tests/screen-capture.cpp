// No desktop capture. Exercise the same GDI and mapping path with a memory DC.
#include "../ScreenCapture.cpp"
#include <cassert>
#include <cstdio>
#include <vector>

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
    assert(syScreenRectBytes(-8192,-2048,0,6144)==256u*1024*1024);
    assert(!syScreenRectBytes(INT32_MIN,-1,INT32_MAX,1));
    assert(!syScreenRectBytes(INT32_MAX,0,INT32_MIN,2));
    assert(!syScreenRectBytes(0,-30000,1,40000));
    Frame out{};
    Box bad{0,0,-1,42};
    assert(screenGrab(&bad,0,0,nullptr,&out)==Invalid&&!out.pixels&&!out.bitmap);
    out.pixels=&bad;
    assert(windowRedraw(nullptr,&bad,1,nullptr,&out)==Invalid&&!out.pixels&&!out.bitmap);
    out.pixels=&bad;
    assert(screenGrabHdr(&right,0,0,nullptr,&out,nullptr)==Invalid&&!out.pixels&&!out.bitmap);
}

struct Section {
    HANDLE owned;
    ~Section(){if(owned)CloseHandle(owned);}
};

static void hdrPixels(){
    using namespace hdr;
    assert(halfValue(0x3c00)==1&&halfValue(0xbc00)==-1&&halfValue(0x3800)==.5f);
    assert(halfValue(1)>0&&halfValue(0x7bff)==65504);
    Mapper colors(2,800,true);
    assert(colors.peak==5&&colors.pq[0]==0&&std::abs(colors.pq[1023]-62.5f)<.001f);
    for(int i=1;i<1024;i++)assert(colors.pq[i]>colors.pq[i-1]);
    for(int i=0;i<=16384;i++){
        float x=i/16384.f;
        double srgb=x<=.0031308f?12.92*x:1.055*std::pow(x,1./2.4)-.055;
        assert(std::abs(int(colors.code(x))-int(std::round(255*srgb)))<=1);
    }
    assert(colors.map(1,0,0,0x00fb0404)==0xfffb0404); // within four codes
    assert(colors.map(1,0,0,0x00fa0404)==0xffff0000);
    assert(colors.map(.5f,.5f,.5f,0)==0xffbcbcbc);
    assert(colors.map(5,5,5,0)==0xffffffff);
    assert(colors.map(2,2,2,0)!=0xffffffff);
    assert(colors.map(-1,0,1,0)==0xff0000ff);
    uint16_t sample[]={0x4000,0,0,0x3c00};
    assert(colors.fp16(reinterpret_cast<uint8_t*>(sample),0)==0xffff0000);
    for(uint16_t bad:{0x7c00,0xfc00,0x7e00}){
        sample[0]=bad;
        assert(colors.fp16(reinterpret_cast<uint8_t*>(sample),0x123456)==0xff123456);
    }
    uint32_t pq[]={0,0xffffffff,520u|(520u<<10)|(520u<<20),520};
    uint32_t out[4]{};
    Source ten{reinterpret_cast<uint8_t*>(pq),sizeof(pq),16,4,1,4,0};
    assert(convert(ten,out,4,1,{0,0,4,1},2,800));
    assert(out[0]==0xff000000&&out[1]==0xffffffff);
    // ST 2084 code 520 is approximately 100 nits, relative to 160 nit SDR white.
    assert(std::abs(int(out[2]&255)-207)<=2&&((out[2]>>16)&255)==(out[2]&255));
    assert(((out[3]>>16)&255)>(out[3]&255));

    // 3x2 asymmetric source with padding and known colors. Each rotation
    // must write only the selected pixels and leave the surrounding SDR intact.
    uint16_t pixels[2][14]{};
    for(int i=0;i<6;i++)for(int k=0;k<3;k++)if((i+1)&(1<<k))pixels[i/3][(i%3)*4+k]=0x3c00;
    const int expected[4][6]={{1,2,3,4,5,6},{4,1,5,2,6,3},{6,5,4,3,2,1},{3,6,2,5,1,4}};
    Source src{reinterpret_cast<uint8_t*>(pixels),52,28,3,2,8,0};
    uint32_t dst[30]{};
    for(int turn=0;turn<4;turn++){
        src.turn=turn;
        int w=turn%2?2:3,h=turn%2?3:2;
        std::fill_n(dst,30,0x11223344u);
        assert(convert(src,dst,6,5,{1,1,w,h},1,1000));
        for(int y=0;y<5;y++)for(int x=0;x<6;x++){
            if(x<1||x>w||y<1||y>h){assert(dst[y*6+x]==0x11223344u);continue;}
            int v=expected[turn][(y-1)*w+x-1];
            assert(dst[y*6+x]==(0xff000000u|(v&1?0xff0000:0)|(v&2?0xff00:0)|(v&4?255:0)));
        }
    }
    Region a=textureCrop({1,2,3,4},10,8,1),b=textureCrop({1,2,3,4},10,8,3);
    assert(a.x==2&&a.y==6&&a.w==4&&a.h==3&&b.x==2&&b.y==1);
    src.turn=0;src.bytes--;
    assert(!convert(src,dst,6,5,{1,1,3,2},1,1000));
    src.bytes++;src.pitch=23;
    assert(!convert(src,dst,6,5,{1,1,3,2},1,1000));
    src.pitch=28;
    assert(!convert(src,dst,6,5,{INT32_MAX,1,3,2},1,1000));
    assert(!convert(src,dst,6,5,{1,4,3,2},1,1000));
    src.turn=4;
    assert(!convert(src,dst,6,5,{1,1,3,2},1,1000));
    puts("FP16, PQ, white level, SDR preservation, rotation, crop and short rows OK");
}

// Exercise all half encodings, padded rows and a non-zero destination origin.
// The scalar path is also the fallback for rotated and very small captures.
static void checkFastPixels(){
    constexpr int w=257,h=256,stride=w+2;
    constexpr unsigned pitch=w*8+11;
    std::vector<uint8_t> raw(size_t(h-1)*pitch+w*8);
    std::vector<uint32_t> image(stride*(h+2));
    hdr::Source src{raw.data(),raw.size(),pitch,w,h,8,0};
    auto base=[](unsigned i){return 0x684a71cu*i+0x12345678u;};
    for(int channel=0;channel<3;channel++){
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            uint16_t v[]={0x2800,0x3800,0x3c00,0};
            v[channel]=uint16_t(y*w+x);
            std::memcpy(raw.data()+size_t(y)*pitch+8*x,v,sizeof(v));
        }
        for(float white:{1.f,1.001f,2.f,5.25f,125.f}){
            hdr::Mapper scalar(white,800,false);
            for(unsigned i=0;i<image.size();i++)image[i]=base(i);
            assert(hdr::convert(src,image.data(),stride,h+2,{1,1,w,h},white,800));
            for(int y=0;y<h+2;y++)for(int x=0;x<stride;x++){
                unsigned i=y*stride+x;
                auto expected=base(i);
                if(x>=1&&x<=w&&y>=1&&y<=h)
                    expected=scalar.fp16(raw.data()+size_t(y-1)*pitch+8*(x-1),expected);
                assert(image[i]==expected);
            }
        }
    }
    // Same RGB with different upper bytes is still a flat window.
    for(int n=1;n<=69;n++){
        uint32_t window[70];
        for(int i=0;i<n;i++)window[i]=uint32_t(i)<<24|0x112233;
        window[n]=0x87654321;
        assert(!opaqueWindow(window,n));
        for(int i=0;i<n;i++)assert(window[i]==0xff112233);
        if(n>1){
            window[n-1]=0x00223344;
            assert(opaqueWindow(window,n)&&window[n-1]==0xff223344);
        }
        assert(window[n]==0x87654321);
    }
    puts("FP16 table, all channel encodings, SDR fallback, padded rows and opaque windows OK");
}


int main(){
    checkFastPixels();
    uint32_t base[64],hi[256];
    for(auto &p:base)p=0xff808080;
    for(auto &p:hi)p=0xff808080;
    assert(!matchesRedraw(base,hi,8,8)); // ordinary nearest resize
    for(int i=0;i<256;i++)hi[i]=i%2?0xff909090:0xff707070;
    assert(matchesRedraw(base,hi,8,8));
    for(int i=0;i<128;i++)hi[i]=0xff000000;
    assert(!matchesRedraw(base,hi,8,8));
    policy();
    hdrPixels();
    Surface source(nullptr);
    constexpr Box full{0,0,161,85},crop{3,6,131,67};
    auto raw=source.select(full,nullptr);
    assert(raw&&GdiFlush());
    assert(!source.select(full,nullptr)); // No stale selected DIB on accidental reuse.
    for(int y=0;y<full.h;y++)for(int x=0;x<full.w;x++)
        raw[y*full.w+x]=uint32_t((x<<16)|(y<<8)|0x3a);
    DWORD size=syScreenFrameBytes(crop.w,crop.h);
    Section section{CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,size,nullptr)};
    assert(section.owned);
    View reader{MapViewOfFile(section.owned,FILE_MAP_READ,0,0,size)};
    assert(reader.ptr);
    auto empty=[](HDC,Box,uint32_t*){};
    assert(readFrame(source.dc,crop,nullptr,SRCCOPY,empty,nullptr)==Invalid);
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
        auto overlay=[&](HDC dc,Box rect,uint32_t*){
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
