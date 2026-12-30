#pragma once
// Extension of the monochrome toolbar, independent of imported role numbers.
// Paths use the same 16-unit grid and coverage filter as the Mono resources.
enum { UM_QR,UM_REDACT,UM_MEASURE,UM_COMPARE,UM_COUNT };
typedef struct {float x,y,a,b;} UtilityStroke;
static int utilityMarkIndex(LPCWSTR key){
    static LPCWSTR names[]={L"utility/qr",L"utility/redact",L"utility/measure",L"utility/compare"};
    if(key)for(int i=0;i<UM_COUNT;i++)if(!wcscmp(names[i],key))return i;
    return -1;
}
static const BYTE *utilityCoverage(int index){
    static BYTE coverage[UM_COUNT][SYICON*SYICON];
    static BOOL ready[UM_COUNT];
    static const UtilityStroke marks[UM_COUNT][22]={
        { {2,2,6,2},{6,2,6,6},{6,6,2,6},{2,6,2,2},
          {10,2,14,2},{14,2,14,6},{14,6,10,6},{10,6,10,2},
          {2,10,6,10},{6,10,6,14},{6,14,2,14},{2,14,2,10},
          {9,11,9,9},{9,9,11,9},{14,9,14,10},{12,12,14,12},{12,12,12,14},{9,14,9,14},{14,14,14,14} },
        { {4,7,12,7},{12,7,13,8},{13,8,13,13},{13,13,12,14},
          {12,14,4,14},{4,14,3,13},{3,13,3,8},{3,8,4,7},
          {5,7,5,4},{5,4,5.7f,2.7f},{5.7f,2.7f,7,2},{7,2,9,2},{9,2,10.3f,2.7f},
          {10.3f,2.7f,11,4},{11,4,11,7},{8,10,8,11.5f} },
        { {1.5f,10.5f,10.5f,1.5f},{10.5f,1.5f,14.5f,5.5f},{14.5f,5.5f,5.5f,14.5f},
          {5.5f,14.5f,1.5f,10.5f},{4,8,5,9},{6,6,7.6f,7.6f},{8,4,9,5} },
        { {8,1.5f,8,14.5f},{5.5f,3,2,3},{2,3,2,13},{2,13,5.5f,13},
          {10.5f,3,14,3},{14,3,14,13},{14,13,10.5f,13},{2,8,5,8},{11,8,14,8} }
    };
    if(index<0||index>=UM_COUNT)return NULL;
    if(ready[index])return coverage[index];
    for(int j=0;j<SYICON;j++)for(int i=0;i<SYICON;i++){
        float x=(i+.5f)*16/SYICON,y=(j+.5f)*16/SYICON;
        float d2=9.f;
        for(const UtilityStroke *s=marks[index];s->x;s++){
            float dx=s->a-s->x,dy=s->b-s->y,n=dx*dx+dy*dy;
            float t=n?((x-s->x)*dx+(y-s->y)*dy)/n:0;
            if(t<0)t=0;if(t>1)t=1;
            float u=x-s->x-t*dx,v=y-s->y-t*dy,ds=u*u+v*v;
            d2=min(d2,ds);
        }
        coverage[index][j*SYICON+i]=(BYTE)(d2<.23f?255:d2>.68f?0:(.68f-d2)*560);
    }
    ready[index]=TRUE;return coverage[index];
}
