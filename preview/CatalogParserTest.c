// In-memory test of the release header reader. No user files or codecs.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
typedef struct { const BYTE *data; unsigned int size,pos; } Input;
static BOOL WINAPI sampleSeek(HANDLE raw,LARGE_INTEGER at,PLARGE_INTEGER ignored,DWORD mode){
    Input *f=(Input*)raw;
    CHECK(!ignored && mode==FILE_BEGIN && at.QuadPart>=0 && at.QuadPart<=f->size);
    f->pos=(unsigned)at.QuadPart;
    return TRUE;
}
static BOOL WINAPI sampleRead(HANDLE raw,LPVOID dest,DWORD bytes,LPDWORD read,LPOVERLAPPED over){
    Input *f=(Input*)raw;
    CHECK(!over && f->pos<=f->size && bytes<=1024);
    *read=min(bytes,f->size-f->pos);
    memcpy(dest,f->data+f->pos,*read);
    f->pos+=*read;
    return TRUE;
}
#define SetFilePointerEx sampleSeek
#define ReadFile sampleRead
#include "PreviewCatalog.h"
#undef ReadFile
#undef SetFilePointerEx

static BOOL parse(const BYTE *image,unsigned n,BOOL png,unsigned *w,unsigned *h,unsigned *angle){
    Input file={image,n,0};
    PVHeader header={.file=(HANDLE)&file,.size=n};
    *w=*h=*angle=0;
    BOOL ok=pvStillSize(&header,png,w,h,angle);
    if(ok)CHECK(*w && *h && *w<=INT_MAX && *h<=INT_MAX && *angle>=1 && *angle<=8);
    return ok;
}
static void put(BYTE *out,unsigned value,unsigned count,BOOL le){
    for(unsigned i=0;i<count;i++)out[le?i:count-1-i]=(BYTE)(value>>(8*i));
}
static unsigned sample(BYTE *dst,BOOL little,unsigned orient,unsigned skip,unsigned offset){
    unsigned at=0;
    dst[at++]=0xff; dst[at++]=0xd8;
    if(skip){
        dst[at++]=0xff;dst[at++]=0xe2;
        put(dst+at,skip+2,2,FALSE);at+=2+skip;
    }
    dst[at++]=0xff;dst[at++]=0xe1;
    put(dst+at,offset+22,2,FALSE);at+=2;
    memcpy(dst+at,"Exif\0\0",6);at+=6;
    dst[at]=dst[at+1]=little?'I':'M';
    put(dst+at+2,42,2,little);put(dst+at+4,offset,4,little);
    at+=offset;
    put(dst+at,1,2,little);put(dst+at+2,274,2,little);
    put(dst+at+4,3,2,little);put(dst+at+6,1,4,little);
    put(dst+at+10,orient,2,little);at+=14;
    // A later XMP segment must not erase a valid orientation.
    dst[at++]=0xff;dst[at++]=0xe1;put(dst+at,24,2,FALSE);at+=24;
    dst[at++]=0xff;dst[at++]=0xff;dst[at++]=0xc2;
    put(dst+at,7,2,FALSE);at+=2;
    dst[at++]=8;put(dst+at,600,2,FALSE);put(dst+at+2,1234,2,FALSE);return at+4;
}
static unsigned seed=7371;
static unsigned vary(void){seed=seed*1664525u+1013904223u;return seed;}
int main(void){
    BYTE png[24]="\x89PNG\r\n\x1a\n\0\0\0\rIHDR";
    put(png+16,510,4,FALSE);put(png+20,730,4,FALSE);
    unsigned w,h,orientation;
    for(unsigned n=0;n<24;n++)CHECK(!parse(png,n,TRUE,&w,&h,&orientation));
    CHECK(parse(png,24,TRUE,&w,&h,&orientation)&&w==510&&h==730&&orientation==1);
    CHECK(!parse(png,24,FALSE,&w,&h,&orientation));
    memset(png+16,0xff,4);
    CHECK(!parse(png,24,TRUE,&w,&h,&orientation));
    static BYTE image[140000];
    const unsigned skips[]={0,999,1013,1018,1019,1023,1024,3501,65533};
    const unsigned deltas[]={8,9,1014,1025,65513};
    unsigned tests=0;
    for(unsigned k=0;k<ARRAYSIZE(skips);k++)for(unsigned m=0;m<ARRAYSIZE(deltas);m++)
    for(int le=0;le<=1;le++)for(unsigned a=0;a<=9;a++){
        memset(image,0,sizeof(image));
        unsigned n=sample(image,le,a,skips[k],deltas[m]);
        CHECK(parse(image,n,FALSE,&w,&h,&orientation)&&w==1234&&h==600&&orientation==(a>=1&&a<=8?a:1));
        CHECK(!parse(image,n-1,FALSE,&w,&h,&orientation));
        CHECK(!parse(image,n,TRUE,&w,&h,&orientation));
        tests++;
    }
    memset(image,0,sizeof(image));
    unsigned n=sample(image,TRUE,7,0,8);
    for(unsigned i=0;i<n;i++)CHECK(!parse(image,i,FALSE,&w,&h,&orientation));
    put(image+16,0xfffffff0,4,TRUE);
    CHECK(parse(image,n,FALSE,&w,&h,&orientation)&&orientation==1);
    // Exercise corruption, truncation, byte stuffing and metadata crossing
    // a 1 KiB buffer boundary. Verify every successful parse is bounded.
    for(unsigned i=0;i<75000;i++){
        unsigned length=sample(image,i&1,1+i%8,vary()%3000,8+vary()%1900);
        for(unsigned j=0;j<7;j++)image[vary()%length]=(BYTE)(vary()>>24);
        parse(image,i%2?length:vary()%length,FALSE,&w,&h,&orientation);
    }
    WCHAR path[260]=L"A:\\";
    PVEntry entry;
    HANDLE search=INVALID_HANDLE_VALUE;
    CHECK(PV_CatalogNext(&search,path,259,3,&entry)==-1 && search==INVALID_HANDLE_VALUE);
    CHECK(PV_CatalogNext(&search,path,260,259,&entry)==-1 && search==INVALID_HANDLE_VALUE);
    CHECK(PV_CatalogNext(&search,path,260,0,&entry)==-1 && search==INVALID_HANDLE_VALUE);
    CHECK(pvKind(L"файл.pNg",8)==1 && pvKind(L"x.jpEG",6)==1 && pvKind(L"x.GIF",5)==2 && pvKind(L"x.mP4",5)==2);
    CHECK(pvKind(L"file.png.txt",12)==0 && pvKind(L".jpg",4)==0 && pvKind(L"假Bjpeg",6)==0);
    printf("PASS %u JPEG variants, 75000 mutations, PNG, extension and path limits\n",tests);
    return 0;
}
