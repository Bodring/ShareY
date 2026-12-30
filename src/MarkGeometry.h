#pragma once
#include "MarkApi.h"
#include <limits.h>
#include <math.h>
#define MARK_PI 3.14159265358979323846
static inline BOOL markAreaValid(RECT b){
    return b.right>b.left&&b.bottom>b.top&&
        (INT64)b.right-b.left<=INT_MAX&&(INT64)b.bottom-b.top<=INT_MAX;
}
// Local geometry remains unrotated. Preview, hit tests, handles and export
// all use the same pivot, including the bounds of a freehand path.
static inline RECT markLocalBox(const Mark *m){
    RECT b={m->a.x,m->a.y,m->b.x,m->b.y};
    if(b.right<b.left){LONG t=b.left;b.left=b.right;b.right=t;}
    if(b.bottom<b.top){LONG t=b.top;b.top=b.bottom;b.bottom=t;}
    if(m->tool==9&&m->points&&m->count){
        b.left=b.right=m->points[0].x;b.top=b.bottom=m->points[0].y;
        for(int i=1;i<m->count;i++){
            POINT p=m->points[i];
            if(p.x<b.left)b.left=p.x;
            if(p.x>b.right)b.right=p.x;
            if(p.y<b.top)b.top=p.y;
            if(p.y>b.bottom)b.bottom=p.y;
        }
    }
    if(b.left==b.right)b.right++;
    if(b.top==b.bottom)b.bottom++;
    return b;
}
static inline double midX(RECT b){return .5*((double)b.left+b.right);}
static inline double midY(RECT b){return .5*((double)b.top+b.bottom);}
static inline POINT markTurn(POINT p,RECT r,double angle){
    if(!angle)return p;
    double x=p.x-midX(r),y=p.y-midY(r),c=cos(angle),s=sin(angle);
    POINT result={lround(midX(r)+x*c-y*s),lround(midY(r)+x*s+y*c)};
    return result;
}
static inline RECT turnedBox(RECT b,double angle){
    if(!angle)return b;
    double x=midX(b),y=midY(b),w=b.right-x,h=b.bottom-y;
    double c=fabs(cos(angle)),s=fabs(sin(angle)),dx=w*c+h*s,dy=w*s+h*c;
    RECT r={(LONG)floor(x-dx+1e-8),(LONG)floor(y-dy+1e-8),(LONG)ceil(x+dx-1e-8),(LONG)ceil(y+dy-1e-8)};
    return r;
}
static inline RECT visualBox(const Mark *m){return turnedBox(markLocalBox(m),m->angle);}
static inline HCURSOR markPointer(int index){
    const LPCWSTR names[]={IDC_ARROW,IDC_ARROW,IDC_HAND,IDC_IBEAM,IDC_CROSS,IDC_SIZEALL,
        IDC_SIZEWE,IDC_SIZENS,IDC_SIZENWSE,IDC_SIZENESW,IDC_NO,IDC_HELP};
    return LoadCursorW(NULL,names[(unsigned)index<ARRAYSIZE(names)?index:0]);
}
