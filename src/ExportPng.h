#pragma once
#include <array>
#include <exception>
#include <memory>
#include <queue>
#include "ExportPixels.h"

namespace output {
// A bounded DEFLATE encoder for PNG scanlines. No decoder or untrusted
// compressed input. One 65535-byte block fits a stored block if a photograph
// is incompressible. The last 32 KiB remain available for LZ77 matches.
struct Bits {
    std::vector<uint8_t> bytes;
    unsigned pending=0,used=0;
    void put(unsigned value,unsigned width){
        pending|=value<<used;used+=width;
        while(used>=8){bytes.push_back(uint8_t(pending));pending>>=8;used-=8;}
    }
    void align(){if(used)put(0,8-used);}
    // An independently encoded block can begin partway through a byte.
    void join(const Bits& part){
        if(!used)bytes.insert(bytes.end(),part.bytes.begin(),part.bytes.end());
        else if(!part.bytes.empty()){
            // An entire block has the same bit offset. Each destination
            // byte depends only on two consecutive input bytes.
            size_t at=bytes.size(),n=part.bytes.size();
            bytes.resize(at+n);
            const uint8_t *p=part.bytes.data();
            uint8_t *out=bytes.data()+at;
            out[0]=uint8_t(pending|(unsigned(p[0])<<used));
            for(size_t i=1;i<n;i++)out[i]=uint8_t((p[i-1]>>(8-used))|(p[i]<<used));
            pending=p[n-1]>>(8-used);
        }
        put(part.pending,part.used);
    }
};

struct Symbol {
    unsigned bits=0,length=0;
    void emit(Bits& out)const{out.put(bits,length);}
};

template<size_t N> struct Tree {
    std::array<unsigned,N> freq{};
    std::array<Symbol,N> codes{};
    // Scale the weights if needed to keep all lengths within RFC 1951's
    // limits. Never truncate a code. Insert a dummy leaf for a lone symbol.
    void build(unsigned limit){
        using Node=std::pair<unsigned,int>;
        for(;;){
            std::priority_queue<Node,std::vector<Node>,std::greater<Node>> queue;
            for(int i=0;i<int(N);i++)if(freq[i])queue.emplace(freq[i],i);
            if(queue.empty())queue.emplace(1,0);
            if(queue.size()==1)queue.emplace(1,queue.top().second==0?1:0);
            std::array<int,2*N> parent{};
            int next=N;
            while(queue.size()>1){
                auto a=queue.top();queue.pop();auto b=queue.top();queue.pop();
                parent[a.second]=parent[b.second]=next;
                queue.emplace(a.first+b.first,next++);
            }
            unsigned longest=0;
            for(int i=0;i<int(N);i++){
                unsigned n=0;
                for(int node=i;parent[node];node=parent[node])n++;
                codes[i].length=n;longest=std::max(longest,n);
            }
            if(longest<=limit)break;
            for(auto& f:freq)f=(f+1)/2;
        }
        unsigned code=0;
        for(unsigned depth=1;depth<=limit;depth++){
            code<<=1;
            for(auto& c:codes)if(c.length==depth){
                unsigned reversed=0;
                for(unsigned i=0;i<depth;i++)reversed=(reversed<<1)|((code>>i)&1);
                c.bits=reversed;code++;
            }
        }
    }
    int size(int minimum)const{
        int n=N;
        while(n>minimum&&!codes[n-1].length)n--;
        return n;
    }
};

struct Deflate {
    static constexpr int window=32768,block=65535;
    static constexpr int lengths[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    static constexpr int distances[]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    struct Token {uint16_t symbol,offset;uint8_t lengthExtra,distanceCode;};
    struct Run {int code,extra,bits;};
    std::vector<uint8_t> data;
    std::vector<int> head,previous;
    std::vector<Token> tokens;
    unsigned s1=1,s2=0;
    int level,start=0;
    bool quick=false;
    Bits bits;
    explicit Deflate(int compression):level(compression){
        data.reserve(window+block);
        if(level){head.resize(65536);if(level>1)previous.resize(window);tokens.reserve(block);}
        bits.put(0x78,8);bits.put(level<2?1:level<6?94:level<8?156:218,8);
    }
    static unsigned hash(const uint8_t *p){
        return ((p[0]|(unsigned(p[1])<<8)|(unsigned(p[2])<<16))*2654435761u)>>16;
    }
    void tokenize(Tree<286>& literals,Tree<30>& offsets){
        constexpr int depths[]={0,1,2,4,8,12,24,48,96,192};
        tokens.clear();std::fill(head.begin(),head.end(),-1);
        const int kind=level;
        const bool fast=quick;
        int n=int(data.size());
        auto insert=[&](int i){
            unsigned h=hash(data.data()+i);
            if(kind>1)previous[i%window]=head[h];
            head[h]=i;
        };
        // At level one only the last hash position is examined. In quick mode
        // reduce dictionary writes, without ever changing decoded pixels.
        for(int i=0;i<start&&i+2<n;i+=fast?4:1)insert(i);
        for(int i=start;i<n;){
            int best=2,distance=0,maxLen=std::min(258,n-i);
            if(maxLen>=3){
                int tries=depths[kind];
                unsigned h=hash(data.data()+i);int candidate=head[h];
                // Empty slots contain -1, so the third-byte probe is safe.
                // Reject collisions before testing the window on noisy input.
                if(kind==1){
                    // No chain at this level. Publish once on a fast miss.
                    head[h]=i;
                    if(data[candidate+2]!=data[i+2]){
                        tokens.push_back({data[i],0,0,0});literals.freq[data[i]]++;
                        ++i;continue;
                    }
                }
                for(int j=candidate;j>=0&&i-j<=window&&tries--;j=kind==1?-1:previous[j%window]){
                    if(kind!=1&&data[j+best]!=data[i+best])continue;
                    int len=0;
                    if(maxLen>=16){
                        while(len+16<=maxLen&&!std::memcmp(data.data()+j+len,data.data()+i+len,16))len+=16;
                    }
                    while(len<maxLen&&data[j+len]==data[i+len])len++;
                    if(len>best){best=len;distance=i-j;if(best==maxLen)break;}
                }
            }
            if(distance){
#if defined(__clang__) || defined(__GNUC__)
                // For lengths, four adjacent codes use k extra bits; for
                // distances two codes use r bits. OR keeps both scans nonzero.
                unsigned x=best-3,y=distance-1;
                int k=29-__builtin_clz(x|4u),r=30-__builtin_clz(y|2u);
                int a=best==258?28:4*k+(x>>k),b=2*r+(y>>r);
#else
                int a=int(std::upper_bound(std::begin(lengths),std::end(lengths),best)-lengths)-1;
                int b=int(std::upper_bound(std::begin(distances),std::end(distances),distance)-distances)-1;
#endif
                tokens.push_back({uint16_t(257+a),uint16_t(distance-distances[b]),uint8_t(best-lengths[a]),uint8_t(b)});
                literals.freq[257+a]++;offsets.freq[b]++;
            }else{
                best=1;tokens.push_back({data[i],0,0,0});literals.freq[data[i]]++;
            }
            int end=i+best;
            if(fast&&best>8){
                insert(i);insert(i+1);insert(i+2);
                if(end+1<n)insert(end-1);
            }else for(;i<end&&i+2<n;i++)insert(i);
            i=end;
        }
        literals.freq[256]=1;
    }
    void compress(bool final){
        Tree<286> literals;Tree<30> offsets;
        tokenize(literals,offsets);
        literals.build(15);offsets.build(15);
        int nl=literals.size(257),nd=offsets.size(1);
        Tree<19> runs;
        std::vector<Run> header;
        auto add=[&](int c,int value=0,int width=0){header.push_back({c,value,width});runs.freq[c]++;};
        auto at=[&](int i){return int(i<nl?literals.codes[i].length:offsets.codes[i-nl].length);};
        for(int i=0;i<nl+nd;){
            int code=at(i),len=1;
            while(i+len<nl+nd&&at(i+len)==code)len++;
            i+=len;
            if(!code){
                while(len>=11){int n=std::min(len,138);add(18,n-11,7);len-=n;}
                if(len>=3){add(17,len-3,3);len=0;}
            }else{
                add(code);len--;
                while(len>=3){int n=std::min(len,6);add(16,n-3,2);len-=n;}
            }
            while(len-->0)add(code);
        }
        runs.build(7);
        constexpr int order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
        int nr=19;
        while(nr>4&&!runs.codes[order[nr-1]].length)nr--;
        bits.put(final?5:4,3);bits.put(nl-257,5);bits.put(nd-1,5);bits.put(nr-4,4);
        for(int i=0;i<nr;i++)bits.put(runs.codes[order[i]].length,3);
        for(auto r:header){runs.codes[r.code].emit(bits);bits.put(r.extra,r.bits);}
        for(auto t:tokens){
            literals.codes[t.symbol].emit(bits);
            if(t.symbol<257)continue;
            int a=t.symbol-257,b=t.distanceCode;
            bits.put(t.lengthExtra,a==28?0:std::max(0,a/4-1));
            offsets.codes[b].emit(bits);bits.put(t.offset,std::max(0,b/2-1));
        }
        literals.codes[256].emit(bits);
    }
    void checksum(const uint8_t *p,size_t n){
        while(n){
            size_t step=std::min(n,size_t(5552));
            for(size_t i=0;i<step;i++){s1+=p[i];s2+=s1;}
            s1%=65521;s2%=65521;
            p+=step;n-=step;
        }
    }
    template<class Sink> void emit(bool final,Sink& sink,Deflate& part){
        const int n=int(part.data.size())-part.start;
        unsigned pending=bits.pending,used=bits.used;
        size_t mark=bits.bytes.size();
        bool stored=!level||n<32;
        if(!stored){
            if(&part==this)compress(final);
            else if(part.bits.bytes.size()>=size_t(n))stored=true;
            else bits.join(part.bits);
        }
        if(stored||bits.bytes.size()-mark>=size_t(n)){
            bits.pending=pending;bits.used=used;bits.bytes.resize(mark);
            bits.put(final?1:0,3);bits.align();
            bits.put(n,16);bits.put(n^65535,16);
            bits.bytes.insert(bits.bytes.end(),part.data.begin()+part.start,part.data.end());
        }
        if(final){
            bits.align();
            for(int shift:{8,0})bits.put((s2>>shift)&255,8);
            for(int shift:{8,0})bits.put((s1>>shift)&255,8);
        }
        sink(bits.bytes.data(),bits.bytes.size());bits.bytes.clear();
    }
    template<class Sink> void flush(bool final,Sink& sink){
        checksum(data.data()+start,data.size()-start);
        emit(final,sink,*this);
        if(!final){
            start=level?window:0;
            if(start)std::memmove(data.data(),data.data()+data.size()-window,window);
            data.resize(start);
        }
    }
    template<class Sink> void append(const uint8_t *p,size_t n,Sink& sink){
        while(n){
            if(data.size()==size_t(start+block))flush(false,sink);
            size_t step=std::min(n,size_t(start+block)-data.size());
            data.insert(data.end(),p,p+step);
            p+=step;n-=step;
        }
    }
};

// Each block already rebuilds its dictionary from the preceding 32 KiB.
// Compress those exact blocks on a bounded set of workers. Only the caller
// joins bits, decides stored blocks and writes IDAT chunks, in source order.
class PngBlocks {
    struct Job {
        Deflate part;
        PTP_WORK work=nullptr;
        std::exception_ptr error;
        bool final=false;
        static void CALLBACK run(PTP_CALLBACK_INSTANCE,void *context,PTP_WORK) noexcept {
            auto& job=*static_cast<Job*>(context);
            auto& d=job.part;
            try{
                size_t n=d.data.size()-d.start;
                d.checksum(d.data.data()+d.start,n);
                if(n>=32)d.compress(job.final);
            }catch(...){job.error=std::current_exception();}
        }
        explicit Job(int level):part(level){work=CreateThreadpoolWork(run,this,nullptr);}
        ~Job(){
            if(work){
                WaitForThreadpoolWorkCallbacks(work,TRUE);
                CloseThreadpoolWork(work);
            }
        }
    };
    std::array<std::unique_ptr<Job>,8> slots;
    int count=0,first=0,busy=0;
    Deflate& writer;
    template<class Sink> void collect(Sink& sink){
        auto& job=*slots[first];
        WaitForThreadpoolWorkCallbacks(job.work,FALSE);
        if(job.error)std::rethrow_exception(job.error);
        auto& d=job.part;
        // Concatenate Adler-32 values. Each part begins at (1,0).
        constexpr unsigned mod=65521;
        size_t n=d.data.size()-d.start;
        writer.s2=unsigned((writer.s2+d.s2+n*((writer.s1+mod-1)%mod))%mod);
        writer.s1=(writer.s1+d.s1+mod-1)%mod;
        writer.emit(job.final,sink,d);
        first=(first+1)%count;--busy;
    }
    template<class Sink> void submit(bool final,Sink& sink){
        if(busy==count)collect(sink);
        auto& job=*slots[(first+busy)%count];
        auto& d=job.part;
        d.bits.bytes.clear();d.bits.used=d.bits.pending=0;
        d.s1=1;d.s2=0;d.quick=writer.quick;
        d.start=writer.start;d.data.swap(writer.data);
        if(!final){
            writer.start=Deflate::window;
            writer.data.assign(d.data.end()-Deflate::window,d.data.end());
        }
        job.final=final;
        SubmitThreadpoolWork(job.work);
        ++busy;
    }
public:
    PngBlocks(Deflate& d,size_t bytes):writer(d){
        if(!d.level||bytes<512*1024)return;
        int jobs=std::min({int(slots.size()),int(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS))-1,
                           int(bytes/(256*1024))});
        if(jobs<2)return;
        try{
            for(;count<jobs;count++){
                slots[count]=std::make_unique<Job>(d.level);
                if(!slots[count]->work)break;
            }
        }catch(const std::bad_alloc&){/* A smaller pool or serial encoding is fine. */}
        if(count<2)count=0;
    }
    template<class Sink> void append(const uint8_t *p,size_t n,Sink& sink){
        if(!count){writer.append(p,n,sink);return;}
        while(n){
            if(writer.data.size()==size_t(writer.start+Deflate::block))submit(false,sink);
            size_t step=std::min(n,size_t(writer.start+Deflate::block)-writer.data.size());
            writer.data.insert(writer.data.end(),p,p+step);
            p+=step;n-=step;
        }
    }
    template<class Sink> void finish(Sink& sink){
        if(!count){writer.flush(true,sink);return;}
        submit(true,sink);
        while(busy)collect(sink);
    }
};

inline uint32_t crc(uint32_t value,const uint8_t *p,size_t n){
    // PNG's IEEE CRC-32, slicing by eight. Byte-wise indexing keeps
    // unaligned IDAT data safe and independent of host byte order.
    static const auto table=[]{
        std::array<std::array<uint32_t,256>,8> t{};
        for(unsigned i=0;i<256;i++){
            uint32_t c=i;
            for(auto& row:t){
                for(int j=0;j<8;j++)c=(c>>1)^((c&1)?0xedb88320u:0);
                row[i]=c;
            }
        }
        return t;
    }();
    while(n>=8){
        value=table[7][uint8_t(value^p[0])]^table[6][uint8_t((value>>8)^p[1])]^
              table[5][uint8_t((value>>16)^p[2])]^table[4][(value>>24)^p[3]]^
              table[3][p[4]]^table[2][p[5]]^table[1][p[6]]^table[0][p[7]];
        p+=8;n-=8;
    }
    for(size_t i=0;i<n;i++)value=table[0][(value^p[i])&255]^(value>>8);
    return value;
}
// Most screen captures are opaque BGRA. Pack 16 pixels into exactly
// 48 RGB bytes without reading row padding or the next scanline.
#if defined(__x86_64__) && (defined(__clang__) || defined(__GNUC__))
__attribute__((target("ssse3"))) inline int packScreenRGB(const uint32_t *src,int width,uint8_t *dst){
    const __m128i mask=_mm_setr_epi8(2,1,0,6,5,4,10,9,8,14,13,12,-1,-1,-1,-1);
    int x=0;
    for(;x+16<=width;x+=16,dst+=48){
        auto in=reinterpret_cast<const __m128i*>(src+x);
        auto a=_mm_shuffle_epi8(_mm_loadu_si128(in),mask);
        auto b=_mm_shuffle_epi8(_mm_loadu_si128(in+1),mask);
        auto c=_mm_shuffle_epi8(_mm_loadu_si128(in+2),mask);
        auto d=_mm_shuffle_epi8(_mm_loadu_si128(in+3),mask);
        auto out=reinterpret_cast<__m128i*>(dst);
        _mm_storeu_si128(out,_mm_or_si128(a,_mm_slli_si128(b,12)));
        _mm_storeu_si128(out+1,_mm_or_si128(_mm_srli_si128(b,4),_mm_slli_si128(c,8)));
        _mm_storeu_si128(out+2,_mm_or_si128(_mm_srli_si128(c,8),_mm_slli_si128(d,4)));
    }
    return x;
}
#endif
// Single-owner destination for screenshots and new project images. Keep
// the address stable while IDAT chunks arrive. Reserve the worst case but
// commit only the pages we need. Incompressible blocks are stored verbatim.
class PngPages {
    BYTE *data_;
    size_t limit_,page_,capacity_=0,size_=0;
public:
    PngPages(const PngPages&)=delete;
    PngPages& operator=(const PngPages&)=delete;
    explicit PngPages(size_t raw,size_t ceiling=INT_MAX){
        // Allow 64 bytes per block for alignment and IDAT framing.
        limit_=std::min(ceiling,raw+64*(raw/Deflate::block+1)+1024);
        SYSTEM_INFO info;GetSystemInfo(&info);page_=info.dwPageSize;
        data_=static_cast<BYTE*>(VirtualAlloc(nullptr,limit_+page_,MEM_RESERVE,PAGE_NOACCESS));
        if(!data_)throw TooLarge;
    }
    ~PngPages(){if(data_)VirtualFree(data_,0,MEM_RELEASE);}
    void operator()(const BYTE *chunk,size_t n){
        if(n>limit_-size_)throw TooLarge;
        if(size_+n>capacity_){
            size_t step=size_+n<=page_?page_:65536;
            size_t next=std::min(limit_,(size_+n+step-1)&~(step-1));
            if(!VirtualAlloc(data_+capacity_,next-capacity_,MEM_COMMIT,PAGE_READWRITE))throw TooLarge;
            capacity_=next;
        }
        std::memcpy(data_+size_,chunk,n);size_+=n;
    }
    size_t size()const{return size_;}
    const BYTE *data()const{return data_;}
    BYTE *releaseReadOnly(){
        if(!size_)throw CodecError;
        size_t used=(size_+page_-1)&~(page_-1);
        if(used<capacity_&&!VirtualFree(data_+used,capacity_-used,MEM_DECOMMIT))throw CodecError;
        DWORD old;
        if(!VirtualProtect(data_,size_,PAGE_READONLY,&old))throw CodecError;
        BYTE *result=data_;data_=nullptr;return result;
    }
};
// Projects and displayed images keep GDI+ colour and resolution metadata.
// Only the WinForms bitmap path requires premultiplied channel rounding.
struct DisplayPng { uint32_t ppmX,ppmY; };
// One PNG stream for normal exports and lossless project input. The
// caller supplies unfiltered rows with one leading byte for the filter.
template<class Sink,class Row>
void pngRows(SYOutputSize size,bool opaque,int compression,Sink&& write,bool simple,
             const DisplayPng *display,Row&& row){
    if(compression<0||compression>9||size.width<1||size.height<1||size.width>65535||size.height>65535)throw Invalid;
    auto number=[&](uint32_t v){
        uint8_t bytes[]={uint8_t(v>>24),uint8_t(v>>16),uint8_t(v>>8),uint8_t(v)};
        write(bytes,4);
    };
    auto chunk=[&](const char *type,const uint8_t *bytes,size_t length){
        number(uint32_t(length));
        auto header=reinterpret_cast<const uint8_t*>(type);
        write(header,4);if(length)write(bytes,length);
        number(~crc(crc(~0u,header,4),bytes,length));
    };
    number(0x89504e47);number(0x0d0a1a0a);
    uint8_t head[]={0,0,uint8_t(size.width>>8),uint8_t(size.width),0,0,uint8_t(size.height>>8),uint8_t(size.height),
                    8,uint8_t(opaque?2:6),0,0,0};
    chunk("IHDR",head,sizeof(head));chunk("sRGB",head,1);
    if(display){
        // Preserve GDI+ sRGB gamma (45455 / 100000) and pixels per metre.
        const uint8_t gamma[]={0,0,0xb1,0x8f};
        uint32_t x=display->ppmX,y=display->ppmY;
        const uint8_t density[]={uint8_t(x>>24),uint8_t(x>>16),uint8_t(x>>8),uint8_t(x),
            uint8_t(y>>24),uint8_t(y>>16),uint8_t(y>>8),uint8_t(y),1};
        chunk("gAMA",gamma,sizeof(gamma));chunk("pHYs",density,sizeof(density));
    }
    auto idat=[&](const uint8_t *buf,size_t length){chunk("IDAT",buf,length);};
    Deflate encoder(compression);encoder.quick=simple&&compression==1;
    const int channels=opaque?3:4;
    PngBlocks blocks(encoder,size_t(1+size.width*channels)*size.height);
    std::vector<uint8_t> raw(1+size.width*channels),prior(raw.size()),filtered(raw.size());
    for(int y=0;y<size.height;y++){
        row(y,raw);
        if(!compression){blocks.append(raw.data(),raw.size(),idat);continue;}
        if(simple){
            // Fixed Sub, no previous-row dependency. Preserve every channel.
            filtered[0]=1;
            for(int k=1;k<=channels;k++)filtered[k]=raw[k];
            for(size_t j=1+channels;j<raw.size();j++)filtered[j]=uint8_t(raw[j]-raw[j-channels]);
            blocks.append(filtered.data(),filtered.size(),idat);continue;
        }
        int up=0,sub=0;
        for(size_t j=1+channels;j<raw.size();j+=29){
            up+=std::abs(raw[j]-prior[j]);sub+=std::abs(raw[j]-raw[j-channels]);
        }
        bool vertical=up<sub;
        filtered[0]=vertical?2:1;
        const auto& other=vertical?prior:raw;
        int offset=vertical?0:channels;
        for(int k=1;k<=offset;k++)filtered[k]=raw[k];
        for(size_t j=1+offset;j<raw.size();j++)filtered[j]=uint8_t(raw[j]-other[j-offset]);
        blocks.append(filtered.data(),filtered.size(),idat);
        prior.swap(raw);
    }
    blocks.finish(idat);
    chunk("IEND",nullptr,0);
}

template<class Sink>
void png(Pixels src,int percent,int filter,int compression,Sink&& write,bool simple=false,const DisplayPng *display=nullptr){
    auto size=sizeFor(src,percent,filter,true);
    Rows rows(src,size,filter);
    std::vector<uint32_t> pixels(size.width);
    auto row=[&](int y,std::vector<uint8_t> &raw){
        const uint32_t *line=src.w==size.width&&src.h==size.height?src.row(y):nullptr;
        if(!line){rows.render(y,pixels.data());line=pixels.data();}
        int first=0;
#if defined(__x86_64__) && (defined(__clang__) || defined(__GNUC__))
        if(src.opaque&&__builtin_cpu_supports("ssse3"))first=packScreenRGB(line,size.width,raw.data()+1);
#endif
        size_t at=1+first*3;
        for(int x=first;x<size.width;x++){
            auto c=line[x];
            unsigned a=c>>24;
            for(int shift:{16,8,0}){
                unsigned v=(c>>shift)&255;
                if(!src.opaque&&a!=255){
                    // GDI+ truncates a fixed-point reciprocal. Ordinary
                    // captures retain the existing nearest-value conversion.
                    if(!a)v=0;
                    else if(display)v=std::min(255u,(v*((255u<<16)/a))>>16);
                    else v=std::min(255u,(255*v+a/2)/a);
                }
                raw[at++]=uint8_t(v);
            }
            if(!src.opaque)raw[at++]=uint8_t(a);
        }
    };
    pngRows(size,src.opaque,compression,write,simple,display,row);
}
}
