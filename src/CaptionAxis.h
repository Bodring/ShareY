#pragma once
#include <stddef.h>
#include <string.h>
#include <wchar.h>
// Match DesktopText.InkCentre for single-line controls. Measure only a
// synthetic white-on-black sample, never the capture or the destination DC.
typedef struct { ULONGLONG face; unsigned hash; int line,centre,blank; } CaptionMetric;
static inline int captionSample(HDC dc,HFONT font,LPCWSTR text,int len,int line,int *blank){
    SIZE extent;
    if(line<1||line>128||len<1||len>64||!GetTextExtentPoint32W(dc,text,len,&extent)||extent.cx<1||extent.cx>2044)return -1;
    int width=extent.cx+4;
    BITMAPINFO info;ZeroMemory(&info,sizeof(info));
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
            int first=line;
            for(int y=0;y<line;y++){
                int row=0;
                for(int x=0;x<width;x++){
                    DWORD v=pixels[y*width+x];
                    row+=GetRValue(v)+GetGValue(v)+GetBValue(v);
                }
                if(row&&first==line)first=y;
                total+=row;sum+=(y+.5)*row;
            }
            if(total>0){
                centre=(int)(sum*64/total+.5);
                if(blank)*blank=first;
            }
        }
    }
    DeleteDC(tmp);if(image)DeleteObject(image);
    return centre;
}
static inline const CaptionMetric* captionMeasure(HDC dc,LPCWSTR text){
    int len=0;unsigned hash=2166136261u;
    for(;text[len];len++){
        if(len>=64||text[len]<32)return NULL;
        hash=(hash^text[len])*16777619u;
    }
    HFONT font=(HFONT)GetCurrentObject(dc,OBJ_FONT);
    // GDI can recycle the same HFONT for a different face or size after
    // repeated layout changes. Key the cache by the font, not its handle.
    LOGFONTW lf;TEXTMETRICW tm;
    if(!font||GetObjectW(font,sizeof(lf),&lf)!=sizeof(lf)||
       !GetTextMetricsW(dc,&tm)||tm.tmHeight<1||tm.tmHeight>128)return NULL;
    ULONGLONG face=14695981039346656037ull;
    for(size_t i=0;i<offsetof(LOGFONTW,lfFaceName);i++)
        face=(face^((const BYTE*)&lf)[i])*1099511628211ull;
    for(int i=0;i<LF_FACESIZE&&lf.lfFaceName[i];i++)
        face=(face^lf.lfFaceName[i])*1099511628211ull;
    // Bounded, per-thread cache. Keep no text, bitmaps or owned GDI handles.
#ifdef __cplusplus
    static thread_local CaptionMetric cache[128];
#else
    static _Thread_local CaptionMetric cache[128];
#endif
    unsigned start=(hash^(unsigned)face)&127;
    CaptionMetric *m=cache+start;
    for(unsigned j=0;j<4;j++){
        CaptionMetric *item=cache+((start+j)&127);
        if(!item->line||(item->face==face&&item->hash==hash)){m=item;break;}
    }
    if(m->line!=tm.tmHeight||m->face!=face||m->hash!=hash){
        m->face=face;m->hash=hash;m->line=tm.tmHeight;m->blank=0;
        m->centre=captionSample(dc,font,text,len,m->line,&m->blank);
    }
    return m->centre<0?NULL:m;
}
// A fitted label can use the blank ascent above its actual glyphs. Keep one
// blank pixel, and never borrow this space for a different reference string.
static inline RECT captionInkRect(HDC dc,RECT box,LPCWSTR text,BOOL fitted,int baseline){
    int height=box.bottom-box.top;
    if(!text||!*text||height<2||(*text>=0xe000&&*text<=0xf8ff))return box;
    LPCWSTR original=text;
    TEXTMETRICW tm;
    if(baseline>0){
        if(!GetTextMetricsW(dc,&tm))return box;
        int top=baseline-tm.tmAscent;
        if(top>=0&&top+tm.tmHeight<=height){
            box.top+=top;box.bottom=box.top+tm.tmHeight;
            return box;
        }
    }
    // Live values share the same baseline for every frame of a drag.
    if(baseline<=0&&((*text>=L'0'&&*text<=L'9')||((*text==L'-'||*text==0x2212)&&text[1]>=L'0'&&text[1]<=L'9'))){
        if(wcsstr(text,L" px"))text=L"12 px";
        else if(wcsstr(text,L" – "))text=L"0 – 100     ·     ←   →";
        else if(wcsstr(text,L" / "))text=L"22 / 22";
        else if(!wcschr(text,L'×')||wcschr(text,L' '))text=L"0123456789";
        else text=L"1×";
    }else if(*text==L'#')text=L"#ABC012";
    else if(*text==L'◜')text=L"◜ 0";
    const CaptionMetric *m=captionMeasure(dc,text);
    if(!m||height+1<m->line)return box;
    int shift=height*32-m->centre;
    int y=shift<0?-((-shift+32)/64):(shift+32)/64;
    if(baseline>0)y=baseline-tm.tmAscent;
    if(fitted&&original==text&&y<0&&m->blank>1){
        if(y<1-m->blank)y=1-m->blank;
        box.top+=y;box.bottom=box.top+m->line;
        return box;
    }
    if(height<=m->line)return box;
    if(y<0)y=0;
    if(y>height-m->line)y=height-m->line;
    // Inset only, so clipping and hit rectangles never extend into a neighbour.
    int delta=2*y+m->line-height;
    if(delta>0)box.top+=delta;else box.bottom+=delta;
    return box;
}
static inline RECT captionAxis(HDC dc,RECT box,LPCWSTR text){
    return captionInkRect(dc,box,text,FALSE,0);
}
// Twice the distance between a glyph's centre and its baseline.
static inline int captionMid(HDC dc,WCHAR ch){
    MAT2 identity;ZeroMemory(&identity,sizeof(identity));
    identity.eM11.value=1;identity.eM22.value=1;
    GLYPHMETRICS g;
    if(GetGlyphOutlineW(dc,ch,GGO_METRICS,&g,0,NULL,&identity)==GDI_ERROR||
       !g.gmBlackBoxY||g.gmBlackBoxY>128)return 0;
    return 2*g.gmptGlyphOrigin.y-(int)g.gmBlackBoxY;
}
// For a known group, minimise the worst optical error across actual labels.
// Use the original row font even if one translation needs a smaller size.
static inline int captionGroup(HDC dc,int height,LPCWSTR const *words,int count){
    TEXTMETRICW tm;
    if(!GetTextMetricsW(dc,&tm))return 0;
    int first=128*64,last=0;
    for(int i=0;i<count;i++){
        const CaptionMetric *m=captionMeasure(dc,words[i]);
        if(!m)continue;
        if(first>m->centre)first=m->centre;
        if(last<m->centre)last=m->centre;
    }
    if(!last)return 0;
    int offset=height*64-first-last;
    int top=offset<0?-((-offset+63)/128):(offset+64)/128;
    // Prefer a lower baseline when every label is above centre and we
    // can keep each within a pixel, or a short word would sit >1 px high.
    if((top*64+last<height*32&&top*64+first<height*32-32)||
       top*64+first<height*32-64)top++;
    return tm.tmAscent+top;
}
// Keep the original vertical clip even when an empty part of the font
// extends past it. The one-pixel side bearing comes out of label padding.
static inline void captionDraw(HDC dc,RECT box,LPCWSTR text,UINT align,int baseline){
    RECT r=captionInkRect(dc,box,text,TRUE,baseline);
    BOOL side=(align&DT_CENTER)==0;
    if(side){
        if(align&DT_RIGHT)box.right++;
        else box.left--;
    }
    int saved=side||r.top<box.top?SaveDC(dc):0;
    if(saved&&IntersectClipRect(dc,box.left,box.top,box.right,box.bottom)!=ERROR){
        if(side)align|=DT_NOCLIP;
    }else if(r.top<box.top)r.top=box.top;
    DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|align);
    if(saved)RestoreDC(dc,saved);
}
