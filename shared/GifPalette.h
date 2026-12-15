#pragma once
#include <stdlib.h>
#include <stdint.h>
// Adaptive median cut over 5-bit RGB bins. Memory is bounded independently
// of frame dimensions. Alpha is opaque for the decoded recording.
typedef struct { uint64_t r,g,b; uint32_t count; uint8_t index; } SyGifBin;
typedef struct { int lo,hi,axis,score; } SyGifBox;
static inline int syGifChannel(int key,int axis){return (key>>(axis*5))&31;}
static inline SyGifBox syGifBox(int lo,int hi,const uint16_t *keys){
    SyGifBox box={lo,hi,0,0};
    for(int c=0;c<3;c++){
        int low=31,high=0;
        for(int i=lo;i<hi;i++){
            int v=syGifChannel(keys[i],c);
            if(low>v)low=v;
            if(high<v)high=v;
        }
        int score=(high-low)*(c==1?3:c==2?2:1);
        if(score>box.score){box.axis=c;box.score=score;}
    }
    return box;
}
static inline int syGifKey(const uint8_t *p){return ((p[0]>>3)<<10)|((p[1]>>3)<<5)|(p[2]>>3);}
static inline int syGifPalette(const uint8_t *rgba,size_t pixels,int limit,uint8_t *indices,uint8_t *rgb){
    if(!rgba||!indices||!rgb||!pixels||pixels>128000000||(limit!=64&&limit!=128&&limit!=256))return 0;
    SyGifBin *bins=(SyGifBin*)calloc(32768,sizeof(SyGifBin));
    uint16_t *keys=(uint16_t*)malloc(32768*sizeof(uint16_t));
    if(!bins||!keys){free(bins);free(keys);return 0;}
    int used=0;
    for(size_t i=0;i<pixels;i++){
        const uint8_t *p=rgba+4*i;int k=syGifKey(p);
        SyGifBin *b=bins+k;
        if(!b->count)keys[used++]=(uint16_t)k;
        b->count++;b->r+=p[0];b->g+=p[1];b->b+=p[2];
    }
    SyGifBox boxes[256];boxes[0]=syGifBox(0,used,keys);
    int n=1;
    while(n<limit&&n<used){
        int pick=0;
        for(int i=1;i<n;i++)if(boxes[i].score>boxes[pick].score)pick=i;
        SyGifBox b=boxes[pick];
        uint32_t weight[32]={0},sum=0;
        for(int i=b.lo;i<b.hi;i++){
            uint32_t w=bins[keys[i]].count;
            weight[syGifChannel(keys[i],b.axis)]+=w;sum+=w;
        }
        int split=0;uint32_t left=0;
        while(split<31&&left+weight[split]<(sum+1)/2){left+=weight[split];split++;}
        if(left+weight[split]==sum)split--;
        int mid=b.lo;
        for(int i=b.lo;i<b.hi;i++)if(syGifChannel(keys[i],b.axis)<=split){
            uint16_t tmp=keys[mid];keys[mid++]=keys[i];keys[i]=tmp;
        }
        boxes[pick]=syGifBox(b.lo,mid,keys);
        boxes[n++]=syGifBox(mid,b.hi,keys);
    }
    for(int j=0;j<n;j++){
        uint64_t r=0,g=0,b=0,count=0;
        for(int i=boxes[j].lo;i<boxes[j].hi;i++){
            SyGifBin *p=bins+keys[i];p->index=(uint8_t)j;
            r+=p->r;g+=p->g;b+=p->b;count+=p->count;
        }
        rgb[3*j]=(uint8_t)(r/count);rgb[3*j+1]=(uint8_t)(g/count);rgb[3*j+2]=(uint8_t)(b/count);
    }
    for(size_t i=0;i<pixels;i++)indices[i]=bins[syGifKey(rgba+4*i)].index;
    free(keys);free(bins);return n;
}
