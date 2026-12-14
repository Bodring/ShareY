#pragma once
#include <stdint.h>

// Each frame is reduced by the platform renderer to 32 gray samples per row.
// Ignore the outside columns and require a unique alignment. Sums are measured
// over 960 samples, so a 0.1 mean error difference corresponds to 96 units.
static inline int syOverlapRows(const uint8_t *a,const uint8_t *b,int height){
    if(!a||!b||height<48||height>16384)return 0;
    int best=4800,second=4800,match=0;
    for(int count=height/8>24?height/8:24;count<=height;count++){
        int sum=0;
        for(int i=0;i<32 && sum<=4800;i++){
            int base=((count-1)*i/31)*32;
            for(int x=1;x<31;x++){
                int delta=a[(height-count)*32+base+x]-b[base+x];
                sum+=delta<0?-delta:delta;
            }
        }
        if(sum<best){second=best;best=sum;match=count;}
        else if(sum<second)second=sum;
    }
    if(!match||match==height||best>=2880||second-best<=96)return 0;
    // Recheck all rows. Near-periodic gradients can be off by exactly one
    // gray level in almost every column and still win the coarse search.
    int exact=0,total=match*30;
    int64_t error=0;
    for(int y=0;y<match;y++)for(int x=1;x<31;x++){
        int delta=a[(height-match+y)*32+x]-b[y*32+x];
        exact+=delta==0;
        error+=delta<0?-delta:delta;
    }
    return exact*2>=total && error<3*total?match:0;
}
enum { SY_SERIES_PARTS=24 };
static inline int sySeriesFits(int count,int width,int height){
    return count>=1 && count<=SY_SERIES_PARTS && width>0 && height>0 &&
        height<=32768 && (int64_t)width*height<=48000000;
}
