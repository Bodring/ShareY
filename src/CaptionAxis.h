#pragma once
#include <string.h>
#include <wchar.h>
// Match DesktopText.InkCentre for single-line controls. Measure only a
// synthetic white-on-black sample, never the capture or the destination DC.
typedef struct { HFONT font; unsigned hash; int line,centre; } CaptionMetric;
static inline int captionSample(HDC dc,HFONT font,LPCWSTR text,int len,int line){
    SIZE extent={0};
    if(len<1||len>64||!GetTextExtentPoint32W(dc,text,len,&extent)||extent.cx<1||extent.cx>2044)return -1;
    int width=extent.cx+4;
    BITMAPINFO info={0};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-line;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    HDC tmp=CreateCompatibleDC(NULL);
    if(!tmp)return -1;
    DWORD *pixels=NULL;
    HBITMAP image=CreateDIBSection(tmp,&info,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
    int centre=-1;
    if(image&&pixels&&SelectObject(tmp,image)&&SelectObject(tmp,font)){
        SetBkMode(tmp,TRANSPARENT);SetTextColor(tmp,RGB(255,255,255));
        ZeroMemory(pixels,(size_t)width*line*sizeof(DWORD));
        RECT area={2,0,width,line};
        WCHAR sample[65];
        memcpy(sample,text,len*sizeof(WCHAR));sample[len]=0;
        if(DrawTextExW(tmp,sample,len,&area,DT_SINGLELINE|DT_NOPREFIX,NULL)&&GdiFlush()){
            double sum=0,total=0;
            for(int y=0;y<line;y++){
                int row=0;
                for(int x=0;x<width;x++){
                    DWORD v=pixels[y*width+x];
                    row+=GetRValue(v)+GetGValue(v)+GetBValue(v);
                }
                total+=row;sum+=(y+.5)*row;
            }
            if(total>0)centre=(int)(sum*64/total+.5);
        }
    }
    DeleteDC(tmp);if(image)DeleteObject(image);
    return centre;
}
static inline RECT captionAxis(HDC dc,RECT box,LPCWSTR text){
    int height=box.bottom-box.top;
    if(!text||!*text||height<2||(*text>=0xe000&&*text<=0xf8ff))return box;
    // Live values share the same baseline for every frame of a drag.
    if((*text>=L'0'&&*text<=L'9')||((*text==L'-'||*text==0x2212)&&text[1]>=L'0'&&text[1]<=L'9')){
        if(wcsstr(text,L" px"))text=L"12 px";
        else if(wcsstr(text,L" – "))text=L"0 – 100     ·     ←   →";
        else if(wcsstr(text,L" / "))text=L"22 / 22";
        else if(!wcschr(text,L'×')||wcschr(text,L' '))text=L"0123456789";
        else text=L"1×";
    }else if(*text==L'#')text=L"#ABC012";
    else if(*text==L'◜')text=L"◜ 0";
    int len=0;unsigned hash=2166136261u;
    for(;text[len];len++){
        if(len>=64||text[len]<32)return box;
        hash=(hash^text[len])*16777619u;
    }
    HFONT font=(HFONT)GetCurrentObject(dc,OBJ_FONT);
    if(!font)return box;
    // Bounded, per-thread cache. Keep no text, bitmaps or owned GDI handles.
#ifdef __cplusplus
    static thread_local CaptionMetric cache[128];
#else
    static _Thread_local CaptionMetric cache[128];
#endif
    unsigned start=(hash^(unsigned)(UINT_PTR)font)&127;
    CaptionMetric *m=cache+start;
    for(unsigned j=0;j<4;j++){
        CaptionMetric *item=cache+((start+j)&127);
        if(!item->font||(item->font==font&&item->hash==hash)){m=item;break;}
    }
    if(m->font!=font||m->hash!=hash){
        TEXTMETRICW tm;
        if(!GetTextMetricsW(dc,&tm)||tm.tmHeight<1||tm.tmHeight>128||tm.tmHeight>=height)return box;
        m->font=font;m->hash=hash;m->line=tm.tmHeight;
        m->centre=captionSample(dc,font,text,len,m->line);
    }
    if(m->centre<0||height<=m->line)return box;
    int y=(height*32-m->centre+32)/64;
    if(y<0)y=0;
    if(y>height-m->line)y=height-m->line;
    // Inset only, so clipping and hit rectangles never extend into a neighbour.
    int delta=2*y+m->line-height;
    if(delta>0)box.top+=delta;else box.bottom+=delta;
    return box;
}
