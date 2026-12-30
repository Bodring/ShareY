// Modal backdrop only. Filter the opaque 32-bit surface that ShareY just
// painted, in place. There is no screen DC, second frame or resampling.
#pragma once
#include <windows.h>
#include <math.h>
#include <emmintrin.h>

enum { PV_BLUR_MAX=64, PV_BLUR_LANES=6, PV_BLUR_TILE=128, PV_BLUR_ONE=16384 };
typedef struct {
    DWORD *pixels;
    unsigned width,height,radius;
    // The coefficient of the centre is stored halved, for symmetric pairs.
    int weight[PV_BLUR_MAX+1];
    __m128i vector[PV_BLUR_MAX+1];
} PVBlur;
typedef struct {
    const PVBlur *image;
    DWORD *scratch;
    unsigned first,end;
    BOOL vertical;
} PVBlurPart;

static BOOL pvSurfaceSize(unsigned w,unsigned h){
    return w && h && w<=32768 && h<=32768 && (UINT64)w*h<=64u*1024*1024;
}
__declspec(dllexport) HBITMAP WINAPI PV_ModalSurface(int width,int height){
    if(!pvSurfaceSize(width,height))return NULL;
    BITMAPINFO info={0};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=width;
    info.bmiHeader.biHeight=-height;
    info.bmiHeader.biPlanes=1;
    info.bmiHeader.biBitCount=32;
    info.bmiHeader.biCompression=BI_RGB;
    void *bits=NULL;
    HBITMAP bitmap=CreateDIBSection(NULL,&info,DIB_RGB_COLORS,&bits,NULL,0);
    if(bitmap&&!bits){DeleteObject(bitmap);return NULL;}
    return bitmap;
}

static void pvBlurKernel(PVBlur *image){
    // The previous Windows blur had sigma approximately radius/2.
    // Normalise to an exact integer sum so flat colours stay unchanged.
    double table[PV_BLUR_MAX+1],total=1;
    unsigned r=image->radius;
    for(unsigned i=1;i<=r;i++){
        table[i]=exp(-2.0*i*i/(r*r));
        total+=2*table[i];
    }
    int middle=PV_BLUR_ONE/2;
    for(unsigned i=1;i<=r;i++){
        int k=(int)(table[i]*(PV_BLUR_ONE/total)+.5);
        image->weight[i]=k;
        middle-=k;
    }
    image->weight[0]=middle;
    for(unsigned i=0;i<=r;i++)image->vector[i]=_mm_set1_epi16((short)image->weight[i]);
}

// Each pointer is valid for 'count' pixels. SSE2 handles four complete
// pixels per iteration. No read runs into padding or into the next row.
static void pvBlurLine(const PVBlur *image,DWORD *out,unsigned count,const DWORD *const *a,const DWORD *const *b){
    const __m128i zero=_mm_setzero_si128();
    const __m128i bias=_mm_set1_epi32(PV_BLUR_ONE/2);
    unsigned x=0;
    for(;x+4<=count;x+=4){
        __m128i t0=bias,t1=bias,t2=bias,t3=bias;
        for(unsigned k=0;k<=image->radius;k++){
            __m128i left=_mm_loadu_si128((const __m128i*)(a[k]+x));
            __m128i right=_mm_loadu_si128((const __m128i*)(b[k]+x));
            __m128i lo=_mm_unpacklo_epi8(left,right),hi=_mm_unpackhi_epi8(left,right);
            __m128i w=image->vector[k];
            t0=_mm_add_epi32(t0,_mm_madd_epi16(_mm_unpacklo_epi8(lo,zero),w));
            t1=_mm_add_epi32(t1,_mm_madd_epi16(_mm_unpackhi_epi8(lo,zero),w));
            t2=_mm_add_epi32(t2,_mm_madd_epi16(_mm_unpacklo_epi8(hi,zero),w));
            t3=_mm_add_epi32(t3,_mm_madd_epi16(_mm_unpackhi_epi8(hi,zero),w));
        }
        __m128i lo=_mm_packs_epi32(_mm_srli_epi32(t0,14),_mm_srli_epi32(t1,14));
        __m128i hi=_mm_packs_epi32(_mm_srli_epi32(t2,14),_mm_srli_epi32(t3,14));
        _mm_storeu_si128((__m128i*)(out+x),_mm_packus_epi16(lo,hi));
    }
    for(;x<count;x++){
        DWORD pixel=0;
        for(int shift=0;shift<32;shift+=8){
            unsigned sum=PV_BLUR_ONE/2;
            for(unsigned k=0;k<=image->radius;k++)
                sum+=image->weight[k]*(((a[k][x]>>shift)&255)+((b[k][x]>>shift)&255));
            pixel|=(sum>>14)<<shift;
        }
        out[x]=pixel;
    }
}
// Reflect about the centre of the last pixel, without repeating that pixel.
// A window can become narrower than the radius during a DPI transition.
static unsigned pvReflect(int x,unsigned length){
    if(length==1)return 0;
    unsigned period=2*(length-1),at=(unsigned)abs(x)%period;
    return at<length?at:period-at;
}
static void pvBlurPass(PVBlurPart *part){
    const PVBlur *image=part->image;
    unsigned w=image->width,h=image->height,r=image->radius;
    const DWORD *a[PV_BLUR_MAX+1],*b[PV_BLUR_MAX+1];
    if(!part->vertical){
        DWORD *line=part->scratch+r;
        for(unsigned k=0;k<=r;k++){a[k]=line-k;b[k]=line+k;}
        for(unsigned y=part->first;y<part->end;y++){
            DWORD *row=image->pixels+(size_t)y*w;
            memcpy(line,row,w*sizeof(DWORD));
            for(unsigned k=0;k<r;k++){
                part->scratch[k]=row[pvReflect((int)k-(int)r,w)];
                line[w+k]=row[pvReflect(w+k,w)];
            }
            pvBlurLine(image,row,w,a,b);
        }
        return;
    }
    // Workers own disjoint strips of columns. Only the current and
    // preceding r rows have to be retained, never the full second image.
    for(unsigned x=part->first;x<part->end;x+=PV_BLUR_TILE){
        unsigned n=min(PV_BLUR_TILE,part->end-x);
        DWORD *rows[PV_BLUR_MAX+1];
        for(unsigned k=0;k<=r;k++)rows[k]=part->scratch+k*PV_BLUR_TILE;
        for(unsigned y=0;y<h;y++){
            DWORD *row=image->pixels+(size_t)y*w+x;
            DWORD *slot=rows[r];
            memmove(rows+1,rows,r*sizeof(*rows));
            rows[0]=slot;
            memcpy(slot,row,n*sizeof(DWORD));
            a[0]=b[0]=slot;
            if(y>=r&&y+r<h){
                for(unsigned k=1;k<=r;k++){
                    a[k]=rows[k];
                    b[k]=row+(size_t)k*w;
                }
            }else for(unsigned k=1;k<=r;k++){
                unsigned before=pvReflect((int)y-(int)k,h),after=pvReflect(y+k,h);
                a[k]=before<=y?rows[y-before]:image->pixels+(size_t)before*w+x;
                b[k]=after<=y?rows[y-after]:image->pixels+(size_t)after*w+x;
            }
            pvBlurLine(image,row,n,a,b);
        }
    }
}
static void CALLBACK pvBlurTask(PTP_CALLBACK_INSTANCE instance,PVOID context,PTP_WORK work){
    (void)instance;(void)work;
    pvBlurPass((PVBlurPart*)context);
}
static BOOL pvFilterSurface(DWORD *pixels,unsigned w,unsigned h,unsigned radius,unsigned parallel){
    if(!pixels||!pvSurfaceSize(w,h)||!radius||radius>PV_BLUR_MAX)return FALSE;
    PVBlur image={.pixels=pixels,.width=w,.height=h,.radius=radius};
    pvBlurKernel(&image);
    unsigned lanes=max(1u,min((unsigned)PV_BLUR_LANES,min(parallel,min(w/PV_BLUR_TILE,h/96))));
    size_t capacity=max(w+2*radius,(radius+1)*PV_BLUR_TILE);
    // At most 6 x (32768 + 128) pixels. Commit before the first write.
    DWORD *memory=VirtualAlloc(NULL,lanes*capacity*sizeof(DWORD),MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!memory)return FALSE;
    PVBlurPart parts[PV_BLUR_LANES];
    PTP_WORK work[PV_BLUR_LANES]={0};
    for(unsigned i=0;i<lanes;i++){
        parts[i].image=&image;
        parts[i].scratch=memory+i*capacity;
        if(i)work[i]=CreateThreadpoolWork(pvBlurTask,parts+i,NULL);
    }
    for(unsigned pass=0;pass<2;pass++){
        unsigned span=pass?w:h;
        for(unsigned i=0;i<lanes;i++){
            parts[i].first=span*i/lanes;
            parts[i].end=span*(i+1)/lanes;
            parts[i].vertical=pass;
            if(work[i])SubmitThreadpoolWork(work[i]);
        }
        for(unsigned i=0;i<lanes;i++)if(!work[i])pvBlurPass(parts+i);
        for(unsigned i=1;i<lanes;i++)if(work[i])WaitForThreadpoolWorkCallbacks(work[i],FALSE);
    }
    for(unsigned i=1;i<lanes;i++)if(work[i])CloseThreadpoolWork(work[i]);
    VirtualFree(memory,0,MEM_RELEASE);
    return TRUE;
}
// The caller retains this DIB for the entire synchronous call. No HWND,
// shared mapping or untrusted pointer crosses the managed/native boundary.
__declspec(dllexport) BOOL WINAPI PV_BlurBackdrop(HBITMAP bitmap,int radius){
    DIBSECTION section={0};
    if(!bitmap||GetObjectW(bitmap,sizeof(section),&section)!=sizeof(section)||section.dshSection)return FALSE;
    BITMAP d=section.dsBm;
    if(d.bmPlanes!=1||d.bmBitsPixel!=32||!pvSurfaceSize(d.bmWidth,d.bmHeight)||
       d.bmWidthBytes!=d.bmWidth*4||section.dsBmih.biCompression!=BI_RGB||!GdiFlush())return FALSE;
    return pvFilterSurface(d.bmBits,d.bmWidth,d.bmHeight,radius,GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)/2);
}
