#pragma once
// Binary property lists, restricted to the data types in MarkProject.swift.
// References are followed only by schema-specific accessors, never recursively.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace plist {
using Bytes=std::vector<unsigned char>;
using Id=uint32_t;
using Dict=std::map<std::wstring,Id>;
constexpr size_t limit=PROJECT_BYTES;
struct Invalid {};
inline void check(bool ok){if(!ok)throw Invalid{};}
struct Span {const unsigned char *data=nullptr;size_t size=0;};
inline uint64_t be(const unsigned char *p,size_t n){
    uint64_t v=0;while(n--)v=(v<<8)|*p++;return v;
}
inline void validString(const std::wstring &s){
    for(size_t i=0;i<s.size();i++){
        wchar_t c=s[i];check(c&&!IS_LOW_SURROGATE(c));
        if(IS_HIGH_SURROGATE(c)){++i;check(i<s.size()&&IS_LOW_SURROGATE(s[i]));}
    }
}
struct Reader {
    const Bytes &buf;
    size_t table,offsetSize,refSize,count;
    Id root;
    explicit Reader(const Bytes &data):buf(data){
        check(buf.size()>=41&&buf.size()<=limit&&!memcmp(buf.data(),"bplist00",8));
        const auto t=buf.data()+buf.size()-32;
        offsetSize=t[6];refSize=t[7];count=be(t+8,8);table=be(t+24,8);
        check(offsetSize&&offsetSize<=8&&refSize&&refSize<=8&&table>8&&table<=buf.size()-32);
        check(count>0&&count<=(buf.size()-32-table)/offsetSize&&be(t+16,8)<count);
        root=Id(be(t+16,8));
    }
    size_t at(Id id)const{
        check(id<count);size_t pos=be(buf.data()+table+id*offsetSize,offsetSize);
        check(pos>=8&&pos<table);return pos;
    }
    unsigned tag(Id id)const{return buf[at(id)];}
    uint64_t number(size_t pos,size_t width)const{
        check(pos<=table&&width<=table-pos);return be(buf.data()+pos,width);
    }
    Span block(Id id,int type,size_t unit,size_t maxCount)const{
        size_t pos=at(id);int head=buf[pos++];check((head>>4)==type);
        size_t len=head&15;
        if(len==15){
            int marker=int(number(pos++,1));check(marker>=16&&marker<=19);
            size_t width=1u<<(marker&3);len=number(pos,width);pos+=width;
        }
        check(len<=maxCount&&len<=(table-pos)/unit);
        return {buf.data()+pos,len};
    }
    Id ref(Span s,size_t i)const{
        auto v=be(s.data+i*refSize,refSize);check(v<count);return Id(v);
    }
    std::vector<Id> array(Id id,size_t maxCount)const{
        auto b=block(id,10,refSize,maxCount);std::vector<Id> result;
        result.reserve(b.size);
        for(size_t i=0;i<b.size;i++)result.push_back(ref(b,i));
        return result;
    }
    std::wstring string(Id id,size_t maxLen)const{
        bool ascii=(tag(id)>>4)==5;auto b=block(id,ascii?5:6,ascii?1:2,maxLen);
        std::wstring s;s.reserve(b.size);
        for(size_t i=0;i<b.size;i++){
            if(ascii)check(b.data[i]<128);
            s+=wchar_t(ascii?b.data[i]:be(b.data+i*2,2));
        }
        validString(s);return s;
    }
    Dict dict(Id id)const{
        auto b=block(id,13,2*refSize,40);Dict d;
        for(size_t i=0;i<b.size;i++)
            check(d.emplace(string(ref(b,i),64),ref(b,i+b.size)).second);
        return d;
    }
    double real(Id id,double low,double high)const{
        size_t pos=at(id);int t=buf[pos++];double v;
        if(t==0x23){uint64_t n=number(pos,8);memcpy(&v,&n,8);}
        else if(t==0x22){uint32_t n=uint32_t(number(pos,4));float f;memcpy(&f,&n,4);v=f;}
        else{check(t>=16&&t<=19);v=double(int64_t(number(pos,1u<<(t&3))));}
        check(std::isfinite(v)&&v>=low&&v<=high);return v;
    }
    bool flag(Id id)const{int t=tag(id);check(t==8||t==9);return t==9;}
};
struct Writer {
    Bytes buf;
    size_t external=0;
    size_t size()const{return buf.size()+external;}
    struct NoRoom : Invalid {};
    void require(size_t n)const{if(n>limit-size())throw NoRoom{};}
    // Reserve one logical gap for the base PNG. All later offsets and
    // size checks include its bytes even though they are written separately.
    Id externalData(size_t n){
        check(!external&&n&&n<=limit);
        Id id=start(0x40,n);
        require(n);external=n;
        return id;
    }
    std::vector<Id> offsets;
    std::map<std::wstring,Id> keys;
    Writer(){append("bplist00",8);}
    void append(const void *p,size_t n){
        require(n);const auto *s=(const unsigned char*)p;
        buf.insert(buf.end(),s,s+n);
    }
    void put(uint64_t n,int width){
        require(width);
        for(int i=width-1;i>=0;i--)buf.push_back((unsigned char)(n>>(8*i)));
    }
    Id start(int tag){
        Id id=Id(offsets.size());offsets.push_back(Id(size()));put(tag,1);return id;
    }
    Id start(int type,size_t n){
        Id id=start(type+int(std::min<size_t>(15,n)));
        if(n>=15){put(0x12,1);put(n,4);}return id;
    }
    Id flag(bool v){return start(v?9:8);}
    Id integer(uint32_t v){Id id=start(0x12);put(v,4);return id;}
    Id real(double v){
        check(std::isfinite(v));uint64_t n;memcpy(&n,&v,8);Id id=start(0x23);put(n,8);return id;
    }
    Id data(Span s){Id id=start(0x40,s.size);append(s.data,s.size);return id;}
    Id string(const std::wstring &s){
        validString(s);Id id=start(0x60,s.size());for(auto c:s)put(c,2);return id;
    }
    Id array(const std::vector<Id> &a){
        Id id=start(0xa0,a.size());for(auto item:a)put(item,4);return id;
    }
    Id dict(const Dict &d){
        for(auto &entry:d)if(!keys.count(entry.first))keys.emplace(entry.first,string(entry.first));
        Id id=start(0xd0,d.size());
        for(auto &entry:d)put(keys.at(entry.first),4);
        for(auto &entry:d)put(entry.second,4);
        return id;
    }
    void finish(Id root){
        size_t table=size();
        for(auto off:offsets)put(off,4);
        put(0x0404,8);put(offsets.size(),8);put(root,8);put(table,8);
    }
};
}
