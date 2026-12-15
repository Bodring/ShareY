#pragma once
#include <array>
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
    Bits bits;
    explicit Deflate(int compression):level(compression){
        data.reserve(window+block);
        if(level){head.resize(65536);previous.resize(window);tokens.reserve(block);}
        bits.put(0x78,8);bits.put(level<2?1:level<6?94:level<8?156:218,8);
    }
    static unsigned hash(const uint8_t *p){
        return ((p[0]|(unsigned(p[1])<<8)|(unsigned(p[2])<<16))*2654435761u)>>16;
    }
    void tokenize(Tree<286>& literals,Tree<30>& offsets){
        constexpr int depths[]={0,1,2,4,8,12,24,48,96,192};
        tokens.clear();std::fill(head.begin(),head.end(),-1);
        int n=int(data.size());
        auto insert=[&](int i){
            unsigned h=hash(data.data()+i);
            int prior=head[h];previous[i%window]=prior;head[h]=i;
        };
        for(int i=0;i<start&&i+2<n;i++)insert(i);
        for(int i=start;i<n;){
            int best=2,distance=0,maxLen=std::min(258,n-i);
            if(maxLen>=3){
                int tries=depths[level];
                for(int j=head[hash(data.data()+i)];j>=0&&i-j<=window&&tries--;j=previous[j%window]){
                    if(data[j+best]!=data[i+best])continue;
                    int len=0;
                    while(len<maxLen&&data[j+len]==data[i+len])len++;
                    if(len>best){best=len;distance=i-j;if(best==maxLen)break;}
                }
            }
            if(distance){
                int a=int(std::upper_bound(std::begin(lengths),std::end(lengths),best)-lengths)-1;
                int b=int(std::upper_bound(std::begin(distances),std::end(distances),distance)-distances)-1;
                tokens.push_back({uint16_t(257+a),uint16_t(distance-distances[b]),uint8_t(best-lengths[a]),uint8_t(b)});
                literals.freq[257+a]++;offsets.freq[b]++;
            }else{
                best=1;tokens.push_back({data[i],0,0,0});literals.freq[data[i]]++;
            }
            int end=i+best;
            for(;i<end&&i+2<n;i++)insert(i);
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
    template<class Sink> void flush(bool final,Sink& sink){
        const int n=int(data.size())-start;
        unsigned pending=bits.pending,used=bits.used;
        size_t mark=bits.bytes.size();
        if(level&&n>=32)compress(final);
        if(!level||n<32||bits.bytes.size()-mark>=size_t(n)){
            bits.pending=pending;bits.used=used;bits.bytes.resize(mark);
            bits.put(final?1:0,3);bits.align();
            bits.put(n,16);bits.put(n^65535,16);
            bits.bytes.insert(bits.bytes.end(),data.begin()+start,data.end());
        }
        if(final){
            bits.align();
            for(int shift:{8,0})bits.put((s2>>shift)&255,8);
            for(int shift:{8,0})bits.put((s1>>shift)&255,8);
        }
        sink(bits.bytes.data(),bits.bytes.size());bits.bytes.clear();
        if(!final){
            start=level?window:0;
            if(start)std::memmove(data.data(),data.data()+data.size()-window,window);
            data.resize(start);
        }
    }
    template<class Sink> void append(const uint8_t *p,size_t n,Sink& sink){
        while(n){
            if(data.size()==size_t(start+block))flush(false,sink);
            size_t step=std::min({n,size_t(5552),size_t(start+block)-data.size()});
            for(size_t i=0;i<step;i++){s1+=p[i];s2+=s1;}
            s1%=65521;s2%=65521;
            data.insert(data.end(),p,p+step);
            p+=step;n-=step;
        }
    }
};

inline uint32_t crc(uint32_t value,const uint8_t *p,size_t n){
    static const auto table=[]{
        std::array<uint32_t,256> t{};
        for(unsigned i=0;i<256;i++){
            uint32_t c=i;
            for(int j=0;j<8;j++)c=(c>>1)^((c&1)?0xedb88320u:0);
            t[i]=c;
        }
        return t;
    }();
    for(size_t i=0;i<n;i++)value=table[(value^p[i])&255]^(value>>8);
    return value;
}
template<class Sink>
void png(Pixels src,int percent,int filter,int compression,Sink&& write){
    if(compression<0||compression>9)throw Invalid;
    auto size=sizeFor(src,percent,filter,true);
    Rows rows(src,size,filter);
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
                    8,uint8_t(src.opaque?2:6),0,0,0};
    chunk("IHDR",head,sizeof(head));chunk("sRGB",head,1);
    auto idat=[&](const uint8_t *buf,size_t length){chunk("IDAT",buf,length);};
    Deflate encoder(compression);
    const int channels=src.opaque?3:4;
    std::vector<uint32_t> pixels(size.width);
    std::vector<uint8_t> raw(1+size.width*channels),prior(raw.size()),filtered(raw.size());
    for(int y=0;y<size.height;y++){
        rows.render(y,pixels.data());
        size_t at=1;
        for(auto c:pixels){
            unsigned a=c>>24;
            for(int shift:{16,8,0}){
                unsigned v=(c>>shift)&255;
                if(!src.opaque&&a!=255)v=a?std::min(255u,(255*v+a/2)/a):0;
                raw[at++]=uint8_t(v);
            }
            if(!src.opaque)raw[at++]=uint8_t(a);
        }
        if(!compression){encoder.append(raw.data(),raw.size(),idat);continue;}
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
        encoder.append(filtered.data(),filtered.size(),idat);
        prior.swap(raw);
    }
    encoder.flush(true,idat);
    chunk("IEND",nullptr,0);
}
}
