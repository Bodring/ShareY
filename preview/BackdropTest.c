// Native checks for the renderer. The reference is deliberately scalar and
// uses double precision instead of the integer kernel in the shipping DLL.
#define _WIN32_WINNT 0x0a00
#include "PreviewBlur.h"
#include <assert.h>
#include <stdio.h>

static unsigned edge(int p,int size){
    if(size==1)return 0;
    while(p<0||p>=size)p=p<0?-p:2*size-2-p;
    return (unsigned)p;
}
static void reference(const DWORD *src,DWORD *dst,int w,int h,int r,int vertical){
    double coeff[129],sum=0;
    for(int n=-r;n<=r;n++)sum+=coeff[n+r]=exp(-2.0*n*n/(r*r));
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        double rgba[4]={0};
        for(int n=-r;n<=r;n++){
            int at=vertical?(int)edge(y+n,h)*w+x:y*w+(int)edge(x+n,w);
            for(int i=0;i<4;i++)rgba[i]+=coeff[n+r]*((src[at]>>(8*i))&255);
        }
        DWORD value=0;
        for(int i=0;i<4;i++)value|=(DWORD)(rgba[i]/sum+.5)<<(8*i);
        dst[y*w+x]=value;
    }
}
static unsigned rng=1248,frames,peak;
static DWORD sample(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void compare(int w,int h,int r,int atEnd,int detailed){
    size_t bytes=(size_t)w*h*4,block=(bytes+4095)&~(size_t)4095;
    BYTE *pages=VirtualAlloc(NULL,block+8192,MEM_RESERVE,PAGE_NOACCESS);
    assert(pages&&VirtualAlloc(pages+4096,block,MEM_COMMIT,PAGE_READWRITE));
    DWORD *area=(DWORD*)(pages+4096+(atEnd?block-bytes:0));
    DWORD *first=malloc(bytes),*tmp=malloc(bytes),*second=malloc(bytes);
    assert(first&&tmp&&second);
    for(int i=0;i<w*h;i++)area[i]=first[i]=sample();
    memcpy(second,first,bytes);
    assert(pvFilterSurface(area,w,h,r,64));
    assert(pvFilterSurface(second,w,h,r,1)&&!memcmp(area,second,bytes));
    if(detailed){
        reference(first,tmp,w,h,r,0);
        reference(tmp,second,w,h,r,1);
        for(size_t i=0;i<bytes;i++){
            unsigned delta=abs((int)((BYTE*)area)[i]-(int)((BYTE*)second)[i]);
            peak=max(peak,delta);
            assert(delta<=2);
        }
    }
    assert(VirtualFree(pages,0,MEM_RELEASE));
    free(first);free(tmp);free(second);frames++;
}
int main(void){
    DWORD test=0x34567890;
    assert(!pvFilterSurface(&test,1,1,0,1)&&!pvFilterSurface(&test,1,1,65,1));
    assert(!pvFilterSurface(NULL,1,1,1,1)&&!pvFilterSurface(&test,UINT_MAX,UINT_MAX,4,4));
    assert(!PV_ModalSurface(-1,1)&&!PV_ModalSurface(0,9)&&!PV_ModalSurface(32768,32768));
    assert(!PV_BlurBackdrop(NULL,6)&&test==0x34567890);
    for(int i=0;i<64;i++){
        int w=i%8+1,h=(i*3)%11+1;
        compare(w,h,i+1,0,1);
        compare(h,w,i+1,1,1);
        compare(70+(int)(sample()%70),11+(int)(sample()%12),i+1,i&1,1);
    }
    for(int i=0;i<12;i++)compare(756+i*3,590+i,(i%4)*3+3,i&1,0);
    compare(543,221,9,1,1);
    compare(803,585,34,1,0);
    printf("Native Gaussian: %u guarded frames, 1..64 px, scalar peak error %u, serial and parallel exact\n",frames,peak);
    HBITMAP wrong=CreateBitmap(5,5,1,1,NULL);
    assert(wrong&&!PV_BlurBackdrop(wrong,6));
    DeleteObject(wrong);
    DWORD before=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    for(int i=0;i<128;i++){
        HBITMAP bmp=PV_ModalSurface(261+i,214);
        DIBSECTION d={0};
        assert(bmp&&GetObjectW(bmp,sizeof(d),&d)==sizeof(d));
        size_t n=(261+i)*214;
        DWORD *pixels=d.dsBm.bmBits;
        for(size_t k=0;k<n;k++)pixels[k]=test;
        assert(PV_BlurBackdrop(bmp,6+i%4));
        for(size_t k=0;k<n;k++)assert(pixels[k]==test);
        assert(DeleteObject(bmp));
    }
    DWORD after=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    printf("128 modal surfaces, flat colours unchanged, GDI %lu -> %lu\n",before,after);
    assert(before==after);
    puts("DONE");
    return 0;
}
