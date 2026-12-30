/* ShareY: annotation compositor for the native capture canvas.
   Destination coordinates are tile-relative. Sampling tools use immutable
   capture pixels to make the same result independent of damage or export tiles. */
#define NOMINMAX
#define UNICODE
#include <windows.h>
#include <gdiplus.h>
#include <dwrite.h>
#include <d2d1.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <wchar.h>
#include "MarkGeometry.h"
#include "../shared/CaptureSeries.h"
#include "ShotClipboard.h"

extern "C" UINT64 markCopyShot(HWND owner,const void *png,DWORD size,const BYTE *pixels,int width,int height,int stride){
    return copyShotPixels(owner,png,size,pixels,width,height,stride);
}

extern "C" int markOverlapRows(const uint8_t *a,const uint8_t *b,int height){
    return syOverlapRows(a,b,height);
}
extern "C" int markSeriesFits(int count,int width,int height){
    return sySeriesFits(count,width,height);
}

namespace {
using namespace Gdiplus;
static ULONG_PTR gdipToken;
static int lo(int a,int b){return a<b?a:b;}
static int hi(int a,int b){return a>b?a:b;}
static int clamp(int x,int a,int b){return hi(a,lo(x,b));}
static int alpha(int x){return clamp(x,0,255);}
static Color color(COLORREF c,int a){
    return Color((BYTE)alpha(a),GetRValue(c),GetGValue(c),GetBValue(c));
}
static DWORD rgb(unsigned r,unsigned g,unsigned b){
    return 0xff000000u | (r<<16) | (g<<8) | b;
}
static DWORD mixPixels(DWORD d,DWORD s,int a){
    if(a>=255)return s|0xff000000u;
    if(a<=0)return d;
    unsigned t=255-a;
    return rgb((t*((d>>16)&255)+a*((s>>16)&255)+127)/255,
               (t*((d>>8)&255)+a*((s>>8)&255)+127)/255,
               (t*(d&255)+a*(s&255)+127)/255);
}
static RECT markBox(const Mark &m){
    return markLocalBox(&m);
}
static DWORD *pixel(const MarkCanvas &s,int x,int y){
    return s.pixels+(size_t)(y-s.y)*s.w+(x-s.x);
}
static const DWORD *sample(const MarkCanvas &s,int x,int y){
    return s.source+(size_t)y*s.sourceW+x;
}
static DWORD mean(const MarkCanvas &s,RECT r){
    uint64_t red=0,green=0,blue=0;
    for(int y=r.top;y<r.bottom;++y){
        const DWORD *p=sample(s,r.left,y);
        for(int x=r.left;x<r.right;++x){
            DWORD c=*p++;
            red+=(c>>16)&255;green+=(c>>8)&255;blue+=c&255;
        }
    }
    uint64_t n=uint64_t(r.right-r.left)*(r.bottom-r.top);
    if(!n)return 0xff000000;
    return rgb((unsigned)((red+n/2)/n),(unsigned)((green+n/2)/n),(unsigned)((blue+n/2)/n));
}
// Reconstruct from opposing borders of the immutable frame. Perpendicular
// changes that line up on both borders are likely a stroke or divider. They
// should cross the entire patch rather than fading at its centre.
static int channelDistance(DWORD a,DWORD b){
    int d=0;
    for(int shift=0;shift<=16;shift+=8)d=hi(d,abs(int((a>>shift)&255)-int((b>>shift)&255)));
    return d;
}
struct RepairSpan {
    DWORD a,b;
    int confidence;
    bool through;
};
static RepairSpan repairSpan(const MarkCanvas &s,RECT b,int index,bool horizontal){
    int nearSide=(horizontal?b.left:b.top)-1,farSide=horizontal?b.right:b.bottom;
    int limit=horizontal?s.sourceW:s.sourceH;
    int start=horizontal?b.top:b.left,end=horizontal?b.bottom:b.right;
    auto read=[&](int pos,int step){
        return horizontal?*sample(s,pos,step):*sample(s,step,pos);
    };
    if(nearSide<0&&farSide>=limit)return {0,0,0,false};
    if(nearSide<0||farSide>=limit){
        DWORD edge=read(nearSide<0?farSide:nearSide,index);
        return {edge,edge,3,false};
    }
    DWORD first=read(nearSide,index),last=read(farSide,index);
    int error=channelDistance(first,last);
    bool through=false;
    for(int k=-1;k<=1;k+=2){
        int next=index+k;
        if(next<start||next>=end)continue;
        DWORD n1=read(nearSide,next),n2=read(farSide,next);
        if(error<32&&channelDistance(n1,n2)<32&&channelDistance(first,n1)>40&&channelDistance(last,n2)>40)
            through=true;
    }
    return {first,last,4+1536/(8+error),through};
}
static DWORD repairColor(RepairSpan span,int position,int length){
    if(span.a==span.b)return span.a|0xff000000u;
    unsigned t=unsigned((int64_t(position+1)*255+length/2)/(length+1));
    return mixPixels(span.a,span.b,t);
}
static bool repair(const MarkCanvas &s,RECT box,RECT dst){
    const int width=box.right-box.left,height=box.bottom-box.top;
    const int columns=dst.right-dst.left;
    // A full-image selection has no context. Use one flat background from
    // the outer corners. Erasing is cosmetic, never a privacy operation.
    if(width==s.sourceW&&height==s.sourceH){
        DWORD a=mixPixels(*sample(s,0,0),*sample(s,width-1,0),128);
        DWORD b=mixPixels(*sample(s,0,height-1),*sample(s,width-1,height-1),128);
        DWORD bg=mixPixels(a,b,128);
        for(int y=dst.top;y<dst.bottom;y++)for(int x=dst.left;x<dst.right;x++)*pixel(s,x,y)=bg;
        return true;
    }
    RepairSpan *vertical=(RepairSpan*)malloc(sizeof(RepairSpan)*size_t(columns));
    if(!vertical)return false;
    for(int i=0;i<columns;i++)vertical[i]=repairSpan(s,box,dst.left+i,false);
    for(int y=dst.top;y<dst.bottom;y++){
        DWORD *dest=pixel(s,dst.left,y);
        RepairSpan across=repairSpan(s,box,y,true);
        int dy=lo(24,lo(y-box.top+1,box.bottom-y));
        for(int i=0;i<columns;i++){
            int x=i+dst.left;
            RepairSpan down=vertical[i];
            if(across.through&&!down.through)dest[i]=repairColor(across,x-box.left,width);
            else if(down.through&&!across.through)dest[i]=repairColor(down,y-box.top,height);
            else{
                int dx=lo(24,lo(x-box.left+1,box.right-x));
                int wh=across.confidence*dy,wv=down.confidence*dx;
                // A continuous cross-axis slope is more reliable than
                // extrapolation from one side when clipped by a screen edge.
                if(wh&&wv){
                    if(across.confidence==3)wh=0;
                    else if(down.confidence==3)wv=0;
                }
                DWORD h=repairColor(across,x-box.left,width),v=repairColor(down,y-box.top,height);
                dest[i]=mixPixels(h,v,(wv*255+(wh+wv)/2)/(wh+wv));
            }
        }
    }
    free(vertical);return true;
}
static void fillBlock(const MarkCanvas &s,RECT b,DWORD shade){
    for(int y=b.top;y<b.bottom;++y){
        DWORD *p=pixel(s,b.left,y);
        for(int x=b.left;x<b.right;++x)*p++=shade;
    }
}
// One 64-bit column holds B, G and R in 18-bit lanes (801*255 each at most).
// The horizontal sum needs 28 bits per channel (801*801*255). Separating
// green leaves enough space for both blue and red in the other word.
// A row or column is removed only while present, so no lane borrows.
struct BlurSum {
    static constexpr int shift=18;
    static constexpr uint64_t greenMask=((uint64_t(1)<<shift)-1)<<shift;
    static uint64_t lanes(DWORD c){
        return (c&255u)|(uint64_t(c&0xff00u)<<(shift-8))|(uint64_t(c&0xff0000u)<<(2*shift-16));
    }
    uint64_t rb,g;
    void gain(uint64_t col){
        rb+=col&~greenMask;g+=col&greenMask;
    }
    void lose(uint64_t col){
        rb-=col&~greenMask;g-=col&greenMask;
    }
    unsigned red() const{return unsigned(rb>>(2*shift));}
    unsigned green() const{return unsigned(g>>shift);}
    unsigned blue() const{return unsigned(rb);}
    // Rounded-up reciprocal as in the original inner loop. 256*n*n < 2^48
    // for n<=801^2, so the excess is smaller than 1/n for all channels.
    static uint64_t reciprocal(unsigned n){return ((uint64_t(1)<<48)-1)/n+1;}
    DWORD average(unsigned n,uint64_t scale) const{
        auto channel=[&](unsigned v){return unsigned(((v+n/2)*scale)>>48);};
        return rgb(channel(red()),channel(green()),channel(blue()));
    }
};
static void blur(const MarkCanvas &s,RECT box,RECT dst,int radius,bool inPlace){
    // An in-place blur only needs original rows until they leave the sum.
    const int left=hi(box.left,dst.left-radius),right=lo(box.right,dst.right+radius);
    auto *col=(uint64_t*)calloc(size_t(right-left),sizeof(uint64_t));
    // If resources run out, redact with a solid colour instead of leaking content.
    if(!col){fillBlock(s,dst,mean(s,box));return;}
    const int rows=radius+1;
    const size_t stride=right-left;
    DWORD *history=nullptr;
    if(inPlace&&dst.bottom-dst.top>rows){
        history=(DWORD*)malloc(stride*rows*sizeof(DWORD));
        if(!history){free(col);fillBlock(s,dst,mean(s,box));return;}
    }
    int start=hi(box.top,dst.top-radius),end=start;
    for(int y=dst.top;y<dst.bottom;++y){
        const DWORD *old=nullptr;
        if(start<y-radius){
            old=history&&start>=dst.top?history+(start%rows)*stride:sample(s,left,start);
            ++start;
        }
        if(old&&end<=y+radius&&end<box.bottom){
            const DWORD *p=sample(s,left,end++);
            for(size_t i=0;i<stride;++i){col[i]-=BlurSum::lanes(old[i]);col[i]+=BlurSum::lanes(p[i]);}
        }else{
            if(old)for(size_t i=0;i<stride;++i)col[i]-=BlurSum::lanes(old[i]);
            while(end<=y+radius&&end<box.bottom){
                const DWORD *p=sample(s,left,end++);
                for(size_t i=0;i<stride;++i)col[i]+=BlurSum::lanes(p[i]);
            }
        }
        if(history&&y+rows<dst.bottom)
            memcpy(history+(y%rows)*stride,sample(s,left,y),stride*sizeof(DWORD));
        BlurSum sum={};
        int l=left,r=left;
        DWORD *d=pixel(s,dst.left,y);
        int x=dst.left;
        auto edge=[&](int stop){
            for(;x<stop;++x){
                while(l<x-radius)sum.lose(col[(l++)-left]);
                while(r<=x+radius&&r<right)sum.gain(col[(r++)-left]);
                unsigned n=(end-start)*(r-l);
                *d++=sum.average(n,BlurSum::reciprocal(n));
            }
        };
        edge(lo(dst.right,left+radius+1));
        // The inner columns share a divisor.
        int stop=lo(dst.right,right-radius);
        if(x<stop){
            const unsigned n=(end-start)*(2*radius+1);
            const uint64_t scale=BlurSum::reciprocal(n);
            for(;x<stop;++x){
                sum.lose(col[(l++)-left]);sum.gain(col[(r++)-left]);
                *d++=sum.average(n,scale);
            }
        }
        edge(dst.right);
    }
    free(history);free(col);
}
static void magnify(const MarkCanvas &s,RECT r,RECT b,int amount){
    // Centre-aligned bilinear sampling. Interpolate in 8-bit fixed point.
    const double cx=(double(r.left)+r.right-1)*.5,cy=(double(r.top)+r.bottom-1)*.5;
    const double inv=10./(10+amount);
    for(int y=b.top;y<b.bottom;++y){
        double fy=cy+(y-cy)*inv;
        int sy=(int)floor(fy);
        int v=clamp(int((fy-sy)*256+.5),0,256);
        int top=clamp(sy,0,s.sourceH-1),bottom=clamp(sy+1,0,s.sourceH-1);
        const DWORD *a=sample(s,0,top),*z=sample(s,0,bottom);
        DWORD *d=pixel(s,b.left,y);
        for(int x=b.left;x<b.right;++x){
            double fx=cx+(x-cx)*inv;
            int sx=(int)floor(fx);
            int u=clamp(int((fx-sx)*256+.5),0,256);
            int left=clamp(sx,0,s.sourceW-1),right=clamp(sx+1,0,s.sourceW-1);
            DWORD c=0xff000000u;
            for(int k=0;k<=16;k+=8){
                int t=((a[left]>>k)&255)*(256-u)+((a[right]>>k)&255)*u;
                int l=((z[left]>>k)&255)*(256-u)+((z[right]>>k)&255)*u;
                c|=DWORD((t*(256-v)+l*v+32768)>>16)<<k;
            }
            *d++=c;
        }
    }
}
static bool effect(const MarkCanvas &s,const Mark &m,RECT r,RECT bounds,bool rendered=false){
    int amount=clamp(m.style.amount,1,rendered&&(m.tool==19||m.tool==20)?400:50);
    if(IsRectEmpty(&r))return true;
    RECT d;
    if(!IntersectRect(&d,&bounds,&r))return true;
    if(!s.source||s.sourceW<=0||s.sourceH<=0)return false;
    RECT full={0,0,s.sourceW,s.sourceH},box;
    if(!IntersectRect(&box,&full,&r)||!IntersectRect(&d,&bounds,&box))return true;
    if(m.tool==14){
        int a=alpha(m.style.alpha);
        int dx=m.src.x-r.left,dy=m.src.y-r.top;
        int x0=hi(d.left,-dx),x1=lo(d.right,s.sourceW-dx);
        if(x0>=x1)return true;
        for(int y=hi(d.top,-dy);y<lo(d.bottom,s.sourceH-dy);++y){
            const DWORD *src=sample(s,x0+dx,y+dy);
            DWORD *dst=pixel(s,x0,y);
            for(int x=x0;x<x1;++x,++src,++dst)*dst=mixPixels(*dst,*src,a);
        }
    }else if(m.tool==18){
        return repair(s,box,d);
    }else if(m.tool==19){
        blur(s,box,d,amount,rendered&&s.source==s.pixels);
    }else if(m.tool==20){
        int step=hi(2,amount);
        // Anchor tiles to the object so dragging or repainting a narrow strip
        // never changes the mosaic pattern.
        int left=d.left-(d.left-r.left)%step,top=d.top-(d.top-r.top)%step;
        for(int y=top;y<d.bottom;y+=step)for(int x=left;x<d.right;x+=step){
            RECT cell={hi(x,box.left),hi(y,box.top),lo(x+step,box.right),lo(y+step,box.bottom)},paint;
            if(IntersectRect(&paint,&cell,&d))fillBlock(s,paint,mean(s,cell));
        }
    }else if(m.tool==21)magnify(s,r,d,amount);
    return true;
}

static void roundRect(GraphicsPath &p,RectF b,float r,float tail=0){
    float x=b.X,y=b.Y,w=b.Width,h=b.Height;
    if(r*2>w)r=w*.5f;
    if(r*2>h)r=h*.5f;
    if(tail>0&&r>w*.18f)r=w*.18f;
    float d=2*r;
    p.StartFigure();
    p.AddLine(x+r,y,x+w-r,y);
    if(r>0)p.AddArc(x+w-d,y,d,d,270.f,90.f);
    p.AddLine(x+w,y+r,x+w,y+h-r);
    if(r>0)p.AddArc(x+w-d,y+h-d,d,d,0.f,90.f);
    if(tail>0){
        float t=w*.18f;
        if(t>tail*1.35f)t=tail*1.35f;
        float at=x+w*.27f;
        p.AddLine(x+w-r,y+h,at+t,y+h);
        p.AddLine(at+t,y+h,at-t*.4f,y+h+tail);
        p.AddLine(at-t*.4f,y+h+tail,at,y+h);
        p.AddLine(at,y+h,x+r,y+h);
    }else p.AddLine(x+w-r,y+h,x+r,y+h);
    if(r>0)p.AddArc(x,y+h-d,d,d,90.f,90.f);
    p.AddLine(x,y+h-r,x,y+r);
    if(r>0)p.AddArc(x,y,d,d,180.f,90.f);
    p.CloseFigure();
}
static void penStyle(Pen &pen,int dash){
    pen.SetLineJoin(LineJoinRound);
    pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    if(dash==1)pen.SetDashStyle(DashStyleDash);
    if(dash==2)pen.SetDashStyle(DashStyleDot);
}
static bool line(Graphics &g,const Mark &m,Pen &pen){
    PointF a((float)m.a.x,(float)m.a.y),b((float)m.b.x,(float)m.b.y);
    float dx=b.X-a.X,dy=b.Y-a.Y,len=sqrtf(dx*dx+dy*dy);
    float width=pen.GetWidth();
    SolidBrush ink(color(m.style.stroke,m.style.alpha));
    if(m.tool==9&&m.points&&m.count>1){
        // Keep the two control points of each cubic inside the corresponding
        // input segment's box. Sparse mouse samples must never produce paint
        // outside the dirty bounds while editing or erasing a previous stroke.
        if(m.count>32768)return false;
        PointF *p=(PointF*)malloc(3*(size_t)m.count*sizeof(PointF));
        if(!p)return false;
        int n=0;
        for(int i=0;i<m.count;++i){
            PointF v((float)m.points[i].x,(float)m.points[i].y);
            if(n&&v.X==p[3*n-3].X&&v.Y==p[3*n-3].Y)continue;
            if(n>1){
                PointF a=p[3*n-6],b=p[3*n-3];
                float x1=b.X-a.X,y1=b.Y-a.Y,x2=v.X-b.X,y2=v.Y-b.Y;
                if(x1*y2==y1*x2&&x1*x2+y1*y2>0)--n;
            }
            p[3*n++]=v;
        }
        Status result;
        if(n>2){
            auto control=[](float before,float a,float b){
                float t=a+(b-before)*(.35f/3.f);
                return fminf(fmaxf(a,b),fmaxf(fminf(a,b),t));
            };
            for(int i=0;i<3*(n-1);i+=3){
                PointF l=p[i?i-3:i],a=p[i],b=p[i+3],r=p[lo(i+6,3*n-3)];
                p[i+1]=PointF(control(l.X,a.X,b.X),control(l.Y,a.Y,b.Y));
                p[i+2]=PointF(control(r.X,b.X,a.X),control(r.Y,b.Y,a.Y));
            }
            result=g.DrawBeziers(&pen,p,3*n-2);
        }
        else if(n==2)result=g.DrawLine(&pen,p[0],p[3]);
        else result=g.FillEllipse(&ink,p[0].X-width/2,p[0].Y-width/2,width,width);
        free(p);
        return result==Ok;
    }
    if(len<.5f)return g.FillEllipse(&ink,a.X-width/2,a.Y-width/2,width,width)==Ok;
    if(m.tool!=8)return g.DrawLine(&pen,a,b)==Ok;
    float ux=dx/len,uy=dy/len;
    float head=width*4+3.f;
    if(head>len*.72f)head=len*.72f;
    float half=head*.44f;
    if(half<width*.65f)half=width*.65f;
    float stem=width*.5f;
    auto at=[&](float u,float v){return PointF(a.X+u*ux-v*uy,a.Y+u*uy+v*ux);};
    float tip=len-head;
    if(m.style.dash){
        PointF triangle[]={at(tip,half),b,at(tip,-half)};
        pen.SetEndCap(LineCapFlat);
        return g.DrawLine(&pen,a,at(tip,0))==Ok&&g.FillPolygon(&ink,triangle,3)==Ok;
    }
    // One path preserves transparency around the join between shaft and head.
    PointF body[]={at(0,stem),at(tip,stem),at(tip,half),b,at(tip,-half),at(tip,-stem),at(0,-stem)};
    return g.FillPolygon(&ink,body,7)==Ok;
}
static float labelPad(const Mark &m){
    int edge=m.style.outlineAlpha>0?clamp(m.style.width,0,40):0;
    return float(edge+hi(3,clamp(m.style.size,8,384)/6));
}
static float bubbleTail(const Mark &m){
    return m.tool==11?float(clamp(m.style.size/2,6,30)):0.f;
}
static bool textPath(GraphicsPath &path,RectF &ink,const Mark &m,int index=-1,RectF *caret=nullptr){
    WCHAR number[16];
    const WCHAR *txt=m.text;
    const WCHAR *face=m.style.font[0]?m.style.font:L"Segoe UI";
    if(m.tool==12){
        _itow_s(m.number,number,16,10);
        txt=number;
    }else if(m.tool==15){
        txt=m.style.emoji[0]?m.style.emoji:L"\U0001F600";
        face=L"Segoe UI Emoji";
    }
    if(!txt||!*txt)txt=L" ";
    FontFamily family(face);
    FontFamily fallback(L"Segoe UI");
    FontFamily *f=family.GetLastStatus()==Ok?&family:&fallback;
    int style=(m.style.bold&&m.tool!=15)?FontStyleBold:FontStyleRegular;
    if(!f->IsStyleAvailable(style))style=FontStyleRegular;
    int size=clamp(m.style.size,8,384);
    StringFormat fmt(StringFormatFlagsNoClip|StringFormatFlagsNoWrap|
                     StringFormatFlagsNoFitBlackBox|StringFormatFlagsMeasureTrailingSpaces);
    // GraphicsPath has no automatic font fallback. Keep the caption font for
    // ordinary text and use the system emoji outlines for pictograph runs.
    auto pictograph=[](const WCHAR *p){
        return (p[0]>=0xd83c&&p[0]<=0xd83e&&IS_LOW_SURROGATE(p[1]))||
               (p[0]>=0x2600&&p[0]<=0x27bf);
    };
    const WCHAR *first=txt;
    while(*first&&!pictograph(first))first++;
    if(*first&&m.tool!=15){
        FontFamily symbols(L"Segoe UI Emoji");
        Bitmap surface(1,1,PixelFormat32bppRGB);
        Graphics layout(&surface);layout.SetPageUnit(UnitPixel);
        StringFormat typographic(StringFormat::GenericTypographic());
        typographic.SetFormatFlags(typographic.GetFormatFlags()|StringFormatFlagsMeasureTrailingSpaces);
        Font base(f,float(size),style,UnitPixel);
        float x=0,y=0;
        for(auto p=txt;*p;){
            if(*p==L'\n'){x=0;y+=base.GetHeight(96.f);p++;continue;}
            bool special=pictograph(p);auto begin=p;
            do{
                p+=IS_HIGH_SURROGATE(p[0])&&IS_LOW_SURROGATE(p[1])?2:1;
                if(special&&*p==0xfe0f)p++;
            }while(*p&&*p!=L'\n'&&pictograph(p)==special);
            auto *family=special?&symbols:f;int weight=special?FontStyleRegular:style;
            Font run(family,float(size),weight,UnitPixel);
            RectF measured;
            if(path.AddString(begin,int(p-begin),family,weight,float(size),PointF(x,y),&typographic)!=Ok||
               layout.MeasureString(begin,int(p-begin),&run,PointF(0,0),&typographic,&measured)!=Ok)return false;
            x+=measured.Width;
        }
    }else if(path.AddString(txt,-1,f,style,(float)size,PointF(0,0),&fmt)!=Ok)return false;
    if(path.GetPointCount()&&path.GetBounds(&ink)!=Ok)return false;
    if(m.tool!=10&&m.tool!=11)return true;
    // A typographic line box keeps the baseline fixed while the user types.
    // Paths alone only account for ink, omitting spaces, new lines and accents.
    Font font(f,(float)size,style,UnitPixel);
    Bitmap single(1,1,PixelFormat32bppRGB);
    Graphics measure(&single);
    measure.SetPageUnit(UnitPixel);
    measure.SetTextRenderingHint(TextRenderingHintAntiAlias);
    float advance=font.GetHeight(96.f);
    if(!(advance>0))advance=size*1.25f;
    RectF extent;
    if(measure.MeasureString(txt,-1,&font,PointF(0,0),&fmt,&extent)!=Ok)return false;
    int lines=1,row=0,begin=0;
    int length=(int)wcslen(txt);
    index=clamp(index,0,length);
    for(int i=0;i<length;++i)if(txt[i]==L'\n'){
        ++lines;
        if(i<index){++row;begin=i+1;}
    }
    float left=fminf(0,ink.X),top=fminf(0,ink.Y);
    float right=fmaxf(ink.GetRight(),extent.Width),bottom=fmaxf(ink.GetBottom(),lines*advance);
    ink=RectF(left,top,fmaxf(right-left,size*.35f),bottom-top);
    if(caret){
        RectF prefix;
        if(index>begin&&measure.MeasureString(txt+begin,index-begin,&font,PointF(0,0),&fmt,&prefix)!=Ok)return false;
        *caret=RectF(prefix.Width,advance*row,1,advance);
    }
    return true;
}
static bool labelLayout(const Mark &m,RectF b,RectF bounds,float &x,float &y,float &scale){
    bool step=m.tool==12,emoji=m.tool==15;
    float width=(float)clamp(m.style.width,0,40);
    scale=1.f;
    float pad=emoji?0:step?width*.5f+2:labelPad(m);
    float w=b.Width-2*pad,h=b.Height-2*pad;
    if(w<=0||h<=0)return false;
    if(step){w*=.82f;h*=.82f;}
    if(bounds.Width>0&&bounds.Height>0){
        float fit=fminf(w/bounds.Width,h/bounds.Height);
        if(emoji||fit<1)scale=fit;
    }
    x=b.X+(b.Width-bounds.Width*scale)*.5f-bounds.X*scale;
    y=b.Y+(b.Height-bounds.Height*scale)*.5f-bounds.Y*scale;
    return true;
}
static bool label(Graphics &g,RectF b,const Mark &m){
    const MarkStyle &s=m.style;
    bool step=m.tool==12,emoji=m.tool==15;
    float width=(float)clamp(s.width,0,40);
    float tail=bubbleTail(m);if(tail>b.Height*.35f)tail=b.Height*.35f;
    b.Height-=tail;
    if(!emoji){
        GraphicsPath plate;
        if(step)plate.AddEllipse(b);else roundRect(plate,b,(float)clamp(s.radius,0,200),tail);
        SolidBrush bg(color(s.fill,s.fillAlpha));
        if(s.fillAlpha>0&&g.FillPath(&bg,&plate)!=Ok)return false;
        if(step&&width>0&&s.outlineAlpha>0){
            Pen border(color(s.outline,s.outlineAlpha),width);
            penStyle(border,s.dash);
            if(g.DrawPath(&border,&plate)!=Ok)return false;
        }
    }
    GraphicsPath glyph(FillModeWinding);
    RectF bounds;
    if(!textPath(glyph,bounds,m))return false;
    if(!glyph.GetPointCount())return true;
    float scale,x,y;
    if(!labelLayout(m,b,bounds,x,y,scale))return true;
    Matrix move(scale,0,0,scale,x,y);
    if(glyph.Transform(&move)!=Ok)return false;
    if(!step&&!emoji&&width>0&&s.outlineAlpha>0){
        Pen outline(color(s.outline,s.outlineAlpha),2*width);
        outline.SetLineJoin(LineJoinRound);
        if(g.DrawPath(&outline,&glyph)!=Ok)return false;
    }
    SolidBrush fg(color(s.stroke,s.alpha));
    return s.alpha<=0||g.FillPath(&fg,&glyph)==Ok;
}
static bool image(Graphics &g,Bitmap *src,RectF b,int a){
    if(!src||!src->GetWidth()||!src->GetHeight())return false;
    ImageAttributes opt;
    opt.SetWrapMode(WrapModeTileFlipXY);
    if(a<255){
        ColorMatrix off={};
        for(int i=0;i<5;++i)off.m[i][i]=1;
        off.m[3][3]=alpha(a)/255.f;
        opt.SetColorMatrix(&off);
    }
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    return g.DrawImage(src,b,0.f,0.f,float(src->GetWidth()),float(src->GetHeight()),UnitPixel,&opt)==Ok;
}

// Colour glyphs via installed fonts only. DirectWrite and
// Direct2D are loaded only when an emoji is actually placed on a capture.
struct FaceBitmap {
    WCHAR name[16];
    DWORD *pixels;
    int left,top,width,height;
};
constexpr int tileSize=192;
static FaceBitmap faces[8];
static int nextFace;
static bool hasAppleEmoji(IDWriteFactory *write){
    IDWriteFontCollection *fonts=nullptr;
    if(FAILED(write->GetSystemFontCollection(&fonts)))return false;
    UINT32 index=0;
    BOOL present=FALSE;
    HRESULT status=fonts->FindFamilyName(L"Apple Color Emoji",&index,&present);
    fonts->Release();
    return SUCCEEDED(status)&&present;
}
static bool rasterFace(FaceBitmap &entry,const WCHAR *text,bool preferApple=true){
    typedef HRESULT (WINAPI *MakeFactory)(D2D1_FACTORY_TYPE,REFIID,const D2D1_FACTORY_OPTIONS*,void**);
    typedef HRESULT (WINAPI *MakeWrite)(DWRITE_FACTORY_TYPE,REFIID,IUnknown**);
    HMODULE d2d=LoadLibraryExW(L"d2d1.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    HMODULE dw=LoadLibraryExW(L"dwrite.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto makeFactory=d2d?(MakeFactory)GetProcAddress(d2d,"D2D1CreateFactory"):nullptr;
    auto makeWrite=dw?(MakeWrite)GetProcAddress(dw,"DWriteCreateFactory"):nullptr;
    ID2D1Factory *factory=nullptr;
    IDWriteFactory *write=nullptr;
    IDWriteTextFormat *font=nullptr;
    ID2D1DCRenderTarget *rt=nullptr;
    ID2D1SolidColorBrush *brush=nullptr;
    HDC dc=CreateCompatibleDC(nullptr);
    BITMAPINFO info={};
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=tileSize;
    info.bmiHeader.biHeight=-tileSize;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    DWORD *p=nullptr;
    HBITMAP bmp=dc?CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&p,nullptr,0):nullptr;
    HGDIOBJ old=bmp?SelectObject(dc,bmp):nullptr;
    D2D1_RENDER_TARGET_PROPERTIES props={};
    props.type=D2D1_RENDER_TARGET_TYPE_SOFTWARE;
    props.pixelFormat.format=DXGI_FORMAT_B8G8R8A8_UNORM;
    props.pixelFormat.alphaMode=D2D1_ALPHA_MODE_PREMULTIPLIED;
    props.dpiX=props.dpiY=96;
    RECT clip={0,0,tileSize,tileSize};
    bool ok=false,apple=false;
    if(makeFactory&&makeWrite&&old&&old!=HGDI_ERROR&&p&&
       SUCCEEDED(makeFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,__uuidof(ID2D1Factory),nullptr,(void**)&factory))&&
       SUCCEEDED(makeWrite(DWRITE_FACTORY_TYPE_ISOLATED,__uuidof(IDWriteFactory),(IUnknown**)&write))&&
       SUCCEEDED(write->CreateTextFormat((apple=preferApple&&hasAppleEmoji(write))?
                  L"Apple Color Emoji":L"Segoe UI Emoji",nullptr,DWRITE_FONT_WEIGHT_NORMAL,
                  DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,144.f,L"en-us",&font))&&
       SUCCEEDED(factory->CreateDCRenderTarget(&props,&rt))&&SUCCEEDED(rt->BindDC(dc,&clip))&&
       SUCCEEDED(rt->CreateSolidColorBrush(D2D1_COLOR_F{.07f,.07f,.07f,1.f},&brush))){
        font->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        font->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        rt->BeginDraw();
        const D2D1_COLOR_F transparent={};
        rt->Clear(&transparent);
        rt->DrawText(text,(UINT32)wcslen(text),font,D2D1_RECT_F{0.f,0.f,tileSize,tileSize},brush,
                     D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
        if(SUCCEEDED(rt->EndDraw())){
            GdiFlush();
            // A family may be listed but its colour format unsupported by this renderer.
            bool colour=false;
            int l=tileSize,t=tileSize,r=0,b=0;
            for(int y=0;y<tileSize;++y)for(int x=0;x<tileSize;++x){
                DWORD pixel=p[y*tileSize+x];
                if(pixel>>24){
                    if(GetRValue(pixel)!=GetGValue(pixel)||GetGValue(pixel)!=GetBValue(pixel))colour=true;
                    l=lo(l,x);t=lo(t,y);r=hi(r,x+1);b=hi(b,y+1);
                }
            }
            if(r>l&&b>t&&(!apple||colour)){
                entry.pixels=(DWORD*)malloc(tileSize*tileSize*sizeof(DWORD));
                if(entry.pixels){
                    memcpy(entry.pixels,p,tileSize*tileSize*sizeof(DWORD));
                    entry.left=l;entry.top=t;entry.width=r-l;entry.height=b-t;
                    ok=true;
                }
            }
        }
    }
    if(brush)brush->Release();
    if(rt)rt->Release();
    if(font)font->Release();
    if(write)write->Release();
    if(factory)factory->Release();
    if(old&&old!=HGDI_ERROR)SelectObject(dc,old);
    if(bmp)DeleteObject(bmp);
    if(dc)DeleteDC(dc);
    if(dw)FreeLibrary(dw);
    if(d2d)FreeLibrary(d2d);
    if(apple&&!ok)return rasterFace(entry,text,false);
    return ok;
}
static FaceBitmap *face(const WCHAR *text){
    for(auto &v:faces)if(!wcscmp(v.name,text))return v.pixels?&v:nullptr;
    FaceBitmap &v=faces[nextFace];
    nextFace=(nextFace+1)%8;
    free(v.pixels);v={};
    wcscpy_s(v.name,16,text);
    return rasterFace(v,text)?&v:nullptr;
}

// Draw the installed cursor over black and white to recover its coverage,
// including monochrome system pointers. Shared cursor handles belong to Windows.
static bool drawPointer(Graphics &g,RectF b,int id){
    constexpr int side=48;
    BITMAPINFO info={};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=side;info.bmiHeader.biHeight=-2*side;
    info.bmiHeader.biBitCount=32;info.bmiHeader.biPlanes=1;
    HDC dc=CreateCompatibleDC(NULL);if(!dc)return false;
    void *bits=nullptr;
    HBITMAP bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,NULL,0);
    bool ok=false;
    if(bmp&&bits){
        auto old=SelectObject(dc,bmp);
        PatBlt(dc,0,0,side,side,BLACKNESS);PatBlt(dc,0,side,side,side,WHITENESS);
        HCURSOR cursor=markPointer(id);
        if(cursor&&DrawIconEx(dc,0,0,cursor,side,side,0,NULL,DI_NORMAL)&&
           DrawIconEx(dc,0,side,cursor,side,side,0,NULL,DI_NORMAL)){
            GdiFlush();
            DWORD *px=(DWORD*)bits;
            for(int i=0;i<side*side;i++){
                int a=alpha(255+int(px[i]&255)-int(px[i+side*side]&255));
                px[i]=(px[i]&0xffffff)|(DWORD(a)<<24);
            }
            Bitmap icon(side,side,side*4,PixelFormat32bppPARGB,(BYTE*)bits);
            ok=image(g,&icon,b,255);
        }
        SelectObject(dc,old);
    }
    if(bmp)DeleteObject(bmp);DeleteDC(dc);return ok;
}
static bool draw(Graphics &g,const Mark &m,RECT box){
    RectF b((float)box.left,(float)box.top,float(box.right-box.left),float(box.bottom-box.top));
    const MarkStyle &s=m.style;
    int width=clamp(s.width,0,40);
    Pen pen(color(s.stroke,s.alpha),float(hi(1,width)));
    penStyle(pen,s.dash);
    bool stroke=width&&s.alpha>0;
    if(m.tool>=7&&m.tool<=9)return !stroke||line(g,m,pen);
    if(b.Width<=0||b.Height<=0)return true;
    switch(m.tool){
    case 5:case 6:{
        GraphicsPath path;
        if(m.tool==5)roundRect(path,b,(float)clamp(s.radius,0,200));else path.AddEllipse(b);
        SolidBrush bg(color(s.fill,s.fillAlpha));
        if(s.fillAlpha>0&&g.FillPath(&bg,&path)!=Ok)return false;
        return !stroke||g.DrawPath(&pen,&path)==Ok;
    }

    case 10:case 11:case 12:return label(g,b,m);
    case 15:{
        if(!s.alpha)return true;
        FaceBitmap *v=face(s.emoji[0]?s.emoji:L"\U0001F600");
        if(v){
            Bitmap source(v->width,v->height,4*tileSize,PixelFormat32bppPARGB,(BYTE*)(v->pixels+v->top*tileSize+v->left));
            if(source.GetLastStatus()==Ok&&image(g,&source,b,s.alpha))return true;
        }
        return label(g,b,m);
    }
    case 13:return !m.image||image(g,(Bitmap*)m.image,b,s.alpha);
    case 16:{
        if(s.pointer&&drawPointer(g,b,s.pointer))return true;
        static const float points[][2]={{0,0},{.015f,.82f},{.29f,.63f},{.53f,1},{.73f,.91f},{.49f,.55f},{.88f,.51f}};
        PointF p[7];
        for(int i=0;i<7;++i)p[i]=PointF(b.X+b.Width*points[i][0],b.Y+b.Height*points[i][1]);
        SolidBrush bg(color(s.fill,s.fillAlpha));
        if(s.fillAlpha>0&&g.FillPolygon(&bg,p,7)!=Ok)return false;
        return !stroke||g.DrawPolygon(&pen,p,7)==Ok;
    }
    case 17:{
        SolidBrush high(color(s.stroke,s.alpha));
        return s.alpha<=0||g.FillRectangle(&high,b)==Ok;
    }
    case 21:return !stroke||g.DrawRectangle(&pen,b)==Ok;
    default:return false;
    }
}
// Detach imports from filenames and borrowed clipboard handles immediately.
static void *detachedImage(Bitmap &src,int *w,int *h){
    if(src.GetLastStatus()!=Ok)return nullptr;
    UINT width=src.GetWidth(),height=src.GetHeight();
    if(!width||!height||width>32767||height>32767||uint64_t(width)*height>32*1024*1024ull)return nullptr;
    Bitmap *copy=new Bitmap((int)width,(int)height,PixelFormat32bppPARGB);
    if(!copy||copy->GetLastStatus()!=Ok){delete copy;return nullptr;}
    bool good;
    {
        Graphics g(copy);
        g.SetCompositingMode(CompositingModeSourceCopy);
        good=g.DrawImage(&src,Rect(0,0,width,height),0,0,(int)width,(int)height,UnitPixel)==Ok;
    }
    if(!good){delete copy;return nullptr;}
    if(w)*w=(int)width;if(h)*h=(int)height;
    return copy;
}
} // namespace

#include "MarkEffects.h"
BOOL markPaintStart(void){
    if(gdipToken)return TRUE;
    Gdiplus::GdiplusStartupInput input;
    input.SuppressExternalCodecs=TRUE;
    return Gdiplus::GdiplusStartup(&gdipToken,&input,nullptr)==Gdiplus::Ok;
}
void markPaintStop(void){
    for(auto &v:faces){free(v.pixels);v={};}
    if(gdipToken){Gdiplus::GdiplusShutdown(gdipToken);gdipToken=0;}
}
void *markImage(const WCHAR *path,int *w,int *h){
    if(!path||!*path||!markPaintStart())return nullptr;
    Gdiplus::Bitmap src(path,FALSE);
    return detachedImage(src,w,h);
}
extern "C" void *markPngStream(IStream *stream,int *w,int *h){
    if(!stream||!markPaintStart())return nullptr;
    Gdiplus::Bitmap src(stream,FALSE);
    return detachedImage(src,w,h);
}
void *markImageFromBitmap(HBITMAP bmp,int *w,int *h){
    if(!bmp||!markPaintStart())return nullptr;
    Gdiplus::Bitmap src(bmp,nullptr);
    return detachedImage(src,w,h);
}
void markFreeImage(void *image){delete (Gdiplus::Bitmap*)image;}
SIZE markTextSize(const Mark *m){
    SIZE out={};
    if(!m||!markPaintStart())return out;
    Gdiplus::GraphicsPath path(Gdiplus::FillModeWinding);
    Gdiplus::RectF b;
    if(!textPath(path,b,*m))return out;
    float padding=2*labelPad(*m);
    out.cx=LONG(ceilf(b.Width+padding));
    out.cy=LONG(ceilf(b.Height+padding+bubbleTail(*m)));
    if(m->tool==12||m->tool==15)out.cx=out.cy=hi(out.cx,out.cy);
    return out;
}
BOOL markTextCaret(const Mark *m,int index,RECT *caret){
    if(!m||!caret||(m->tool!=10&&m->tool!=11)||!markPaintStart())return FALSE;
    Gdiplus::GraphicsPath path(Gdiplus::FillModeWinding);
    Gdiplus::RectF bounds,location;
    if(!textPath(path,bounds,*m,index,&location))return FALSE;
    RECT r=markBox(*m);
    Gdiplus::RectF b(float(r.left),float(r.top),float(r.right-r.left),float(r.bottom-r.top));
    b.Height-=fminf(b.Height*.35f,bubbleTail(*m));
    float x,y,scale;
    if(!labelLayout(*m,b,bounds,x,y,scale))return FALSE;
    LONG left=lroundf(x+location.X*scale),top=lroundf(y+location.Y*scale);
    *caret={left,top,left+2,top+hi(1,lroundf(location.Height*scale))};
    return TRUE;
}
static BOOL paintVector(const MarkCanvas &s,const Mark *m,RECT box,const RECT *area){
    // A fully opaque square mask never blends the original along its edges.
    // Round outwards when a dense source is scaled relative to the editor.
    if(m->tool==5&&!m->angle&&!m->style.radius&&!m->style.width&&m->style.fillAlpha==255){
        RECT view=area?*area:RECT{s.x,s.y,s.x+s.w,s.y+s.h},hit;
        if(!IntersectRect(&hit,&view,&box))return TRUE;
        int w=view.right-view.left,h=view.bottom-view.top;
        int x0=int(int64_t(hit.left-view.left)*s.w/w),y0=int(int64_t(hit.top-view.top)*s.h/h);
        int x1=int((int64_t(hit.right-view.left)*s.w+w-1)/w),y1=int((int64_t(hit.bottom-view.top)*s.h+h-1)/h);
        COLORREF fill=m->style.fill;
        DWORD value=rgb(GetRValue(fill),GetGValue(fill),GetBValue(fill));
        for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)s.pixels[size_t(y)*s.w+x]=value;
        return TRUE;
    }
    if(!markPaintStart())return FALSE;
    Gdiplus::Bitmap tile(s.w,s.h,4*s.w,PixelFormat32bppRGB,(BYTE*)s.pixels);
    if(tile.GetLastStatus()!=Gdiplus::Ok)return FALSE;
    Gdiplus::Graphics g(&tile);
    if(g.GetLastStatus()!=Gdiplus::Ok)return FALSE;
    g.SetPageUnit(Gdiplus::UnitPixel);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
    if(area){
        // Preserve layout, path control points, font metrics and pen widths
        // in their original units. GDI+ rasterises paths only at target DPI.
        float sx=float(s.w)/(area->right-area->left),sy=float(s.h)/(area->bottom-area->top);
        Gdiplus::Matrix project(sx,0,0,sy,-area->left*sx,-area->top*sy);
        if(g.SetTransform(&project)!=Gdiplus::Ok)return FALSE;
    }else g.TranslateTransform(-float(s.x),-float(s.y));
    if(m->angle){
        Gdiplus::Matrix turn;
        if(turn.RotateAt(float(m->angle*180/MARK_PI),Gdiplus::PointF(float(midX(box)),float(midY(box))))!=Gdiplus::Ok||
           g.MultiplyTransform(&turn,Gdiplus::MatrixOrderPrepend)!=Gdiplus::Ok)return FALSE;
    }
    return draw(g,*m,box);
}
// GDI+ rounds a rotated path in single precision after translating to the
// destination. Giving each repaint a different origin changes some edge
// coverage. Keep the raster origin tied to the mark for preview AND export.
// Only touched cells are allocated, independent of the area of a 4K desktop.
static BOOL stableVector(const MarkCanvas &s,const Mark *m,RECT box){
    if(!m->angle)return paintVector(s,m,box,nullptr);
    RECT extent=turnedBox(box,m->angle);
    int margin=hi(28,clamp(m->style.width,0,40)*(m->tool==8?4:1)+8);
    InflateRect(&extent,margin,margin);
    RECT clip={s.x,s.y,s.x+s.w,s.y+s.h},overlap;
    if(!IntersectRect(&overlap,&clip,&extent))return TRUE;
    constexpr int step=512,halo=4;
    int w=lo(step,extent.right-extent.left)+2*halo;
    int h=lo(step,extent.bottom-extent.top)+2*halo;
    MarkCanvas tile=s;tile.w=w;tile.h=h;
    tile.pixels=(DWORD*)calloc(size_t(w)*h,sizeof(DWORD));
    if(!tile.pixels)return FALSE;
    BOOL ok=TRUE;
    int left=extent.left+(overlap.left-extent.left)/step*step;
    int top=extent.top+(overlap.top-extent.top)/step*step;
    for(int y=top;ok&&y<overlap.bottom;y+=step)for(int x=left;ok&&x<overlap.right;x+=step){
        tile.x=x-halo;tile.y=y-halo;
        RECT cell={hi(x,overlap.left),hi(y,overlap.top),lo(x+step,overlap.right),lo(y+step,overlap.bottom)};
        size_t bytes=size_t(cell.right-cell.left)*sizeof(DWORD);
        for(int row=cell.top;row<cell.bottom;row++)memcpy(pixel(tile,cell.left,row),pixel(s,cell.left,row),bytes);
        ok=paintVector(tile,m,box,nullptr);
        if(ok)for(int row=cell.top;row<cell.bottom;row++)memcpy(pixel(s,cell.left,row),pixel(tile,cell.left,row),bytes);
    }
    free(tile.pixels);return ok;
}
BOOL markPaint(MarkCanvas *surface,const Mark *m){
    if(!surface||!m||!surface->pixels||surface->w<=0||surface->h<=0||surface->w>32768||surface->h>32768)return FALSE;
    const MarkCanvas &s=*surface;
    RECT box=markBox(*m);
    RECT bounds={s.x,s.y,s.x+s.w,s.y+s.h};
    if(m->tool==14||(m->tool>=18&&m->tool<=22)){
        if(m->tool==22)return markPaintLights(surface,m,1,nullptr);
        if(!s.source||s.sourceW<1||s.sourceH<1)return FALSE;
        if(!maskedEffect(s,*m,box,bounds))return FALSE;
        if(m->tool!=21||!m->style.width||!m->style.alpha)return TRUE;
    }
    return stableVector(s,m,box);
}

// Unrotated mosaics read before filling each cell and blurs retain a ring
// of original rows. They can work in place until an earlier layer has
// written into their sampling box. Keep the full original footprint for
// tools with different sampling rules (clone, repair, loupe, rotated masks).
static RECT immutableSamples(const Mark *marks,const RECT *dst,int count,RECT all,bool *inPlace,size_t &packed){
    for(int i=0;i<count;i++){
        if(!IsRectEmpty(dst+i)&&(marks[i].angle||(marks[i].tool!=19&&marks[i].tool!=20)))return all;
    }
    RECT needed={};
    bool vectorPainted=false;
    uint64_t pixels=0;
    for(int i=0;i<count;i++){
        int tool=marks[i].tool;
        if(tool==22)continue; // Spotlights are applied last.
        if(tool!=19&&tool!=20){vectorPainted=true;continue;}
        if(IsRectEmpty(dst+i))continue;
        bool touched=vectorPainted;
        for(int k=0;k<i&&!touched;k++){
            RECT overlap;
            touched=IntersectRect(&overlap,dst+i,dst+k)!=FALSE;
        }
        if(touched){
            UnionRect(&needed,&needed,dst+i);
            pixels+=uint64_t(dst[i].right-dst[i].left)*(dst[i].bottom-dst[i].top);
        }else inPlace[i]=true;
    }
    // Distant masks can span a whole monitor. Copy each dependent source
    // before drawing any layer when this saves at least 1 MiB and half
    // the footprint, counting overlapping pixels once per consumer.
    size_t envelope=size_t(needed.right-needed.left)*(needed.bottom-needed.top);
    if(pixels&&pixels<=envelope/2&&envelope-pixels>=1024*1024/sizeof(DWORD)){
        packed=size_t(pixels);
        return needed;
    }
    // A later layer may already need this entire rectangle. Use its
    // snapshot rather than allocating a second history ring for the blur.
    if(!IsRectEmpty(&needed))for(int i=0;i<count;i++){
        RECT overlap;
        if(inPlace[i]&&IntersectRect(&overlap,dst+i,&needed)&&EqualRect(&overlap,dst+i))
            inPlace[i]=false;
    }
    return needed;
}

static size_t copySamples(DWORD *dest,const MarkCanvas &out,RECT box){
    size_t width=box.right-box.left;
    for(int y=box.top;y<box.bottom;y++)
        memcpy(dest+size_t(y-box.top)*width,out.pixels+size_t(y)*out.w+box.left,width*sizeof(DWORD));
    return width*(box.bottom-box.top);
}

BOOL markPaintRendered(MarkCanvas *surface,const Mark *marks,int count,RECT area){
    if(!surface||!surface->pixels||!marks||count<1||count>256||!markAreaValid(area))return FALSE;
    const MarkCanvas &out=*surface;
    int w=out.w,h=out.h,aw=area.right-area.left,ah=area.bottom-area.top;
    if(w<=0||h<=0||w>32767||h>32767||uint64_t(w)*h>67108864)return FALSE;
    auto px=[&](int x){return MulDiv(x-area.left,w,aw);};
    auto py=[&](int y){return MulDiv(y-area.top,h,ah);};
    // No sampling from the frame behind the browser window. Validate the
    // complete footprint before painting, including the clone source.
    RECT samples={},dst[256]={};
    POINT src[256]={};
    for(int i=0;i<count;i++){
        const Mark &m=marks[i];
        if(m.tool!=14&&(m.tool<18||m.tool>22))continue;
        RECT box=markBox(m),visible;
        if(m.tool==22)continue;
        RECT footprint=turnedBox(box,m.angle);
        if(!IntersectRect(&visible,&area,&footprint))continue;
        if(m.angle){
            RECT r={px(box.left),py(box.top),px(box.right),py(box.bottom)};
            if(IsRectEmpty(&r))return FALSE;
            dst[i]=r;
            RECT full={0,0,w,h},needed=turnedBox(r,m.angle),clipped;
            if(m.tool==18)InflateRect(&needed,1,1);
            if(!IntersectRect(&clipped,&full,&needed)){dst[i]={};continue;}
            UnionRect(&samples,&samples,&clipped);
            if(m.tool==14){
                src[i]={px(m.src.x),py(m.src.y)};
                RECT sampleBox={src[i].x,src[i].y,src[i].x+r.right-r.left,src[i].y+r.bottom-r.top};
                if(!IntersectRect(&clipped,&sampleBox,&full)||!EqualRect(&clipped,&sampleBox))return FALSE;
                UnionRect(&samples,&samples,&sampleBox);
            }
            continue;
        }
        if(m.tool!=14&&!EqualRect(&visible,&box))return FALSE;
        RECT r={px(visible.left),py(visible.top),px(visible.right),py(visible.bottom)};
        if(IsRectEmpty(&r))return FALSE;
        dst[i]=r;
        RECT needed=r;
        if(m.tool==18){
            RECT full={0,0,w,h};
            InflateRect(&needed,1,1);IntersectRect(&needed,&needed,&full);
        }
        UnionRect(&samples,&samples,&needed);
        if(m.tool==14){
            int x=m.src.x+(visible.left-box.left),y=m.src.y+(visible.top-box.top);
            if(x<area.left||y<area.top||area.right-x<visible.right-visible.left||
               area.bottom-y<visible.bottom-visible.top)return FALSE;
            // Rounding fractional DPI at opposite edges can differ by one pixel.
            int dx=r.right-r.left,dy=r.bottom-r.top;
            src[i]={lo(px(x),w-dx),lo(py(y),h-dy)};
            RECT sampleBox={src[i].x,src[i].y,src[i].x+dx,src[i].y+dy};
            UnionRect(&samples,&samples,&sampleBox);
        }
    }
    // Keep an immutable copy of the shared sampling footprint only when
    // another layer or another pass over the same pixels can overwrite it.
    MarkCanvas frame=out;
    frame.x=frame.y=0;frame.source=out.pixels;frame.sourceW=w;frame.sourceH=h;
    MarkCanvas s=frame;
    DWORD *copy=nullptr;
    bool inPlace[256]={};
    size_t packed=0;
    if(!IsRectEmpty(&samples))samples=immutableSamples(marks,dst,count,samples,inPlace,packed);
    if(packed){
        copy=(DWORD*)malloc(packed*sizeof(DWORD));
        if(!copy)return FALSE;
        DWORD *p=copy;
        for(int i=0;i<count;i++)if(!inPlace[i]&&!IsRectEmpty(dst+i))
            p+=copySamples(p,out,dst[i]);
        s.source=copy;
    }else if(!IsRectEmpty(&samples)){
        s.x=-samples.left;s.y=-samples.top;
        s.sourceW=samples.right-samples.left;s.sourceH=samples.bottom-samples.top;
        size_t row=size_t(s.sourceW)*sizeof(DWORD);
        copy=(DWORD*)malloc(row*s.sourceH);
        if(!copy)return FALSE;
        copySamples(copy,out,samples);
        s.source=copy;
    }
    const RECT full={0,0,w,h};
    BOOL ok=TRUE;
    for(int i=0;i<count&&ok;i++){
        const Mark &m=marks[i];
        if(m.tool==22||((m.tool==10||m.tool==11)&&(!m.text||!*m.text)))continue;
        if(m.tool==14||(m.tool>=18&&m.tool<=22)){
            if(!IsRectEmpty(dst+i)){
                Mark local=m;
                if(packed&&!inPlace[i]){
                    s.x=-dst[i].left;s.y=-dst[i].top;
                    s.sourceW=dst[i].right-dst[i].left;s.sourceH=dst[i].bottom-dst[i].top;
                }
                if(!inPlace[i])OffsetRect(dst+i,s.x,s.y);
                if(m.tool==14)local.src={src[i].x+s.x,src[i].y+s.y};
                if(m.tool==19||m.tool==20){
                    int amount=clamp(m.style.amount,m.tool==20?2:1,50);
                    local.style.amount=hi(MulDiv(amount,w,aw),MulDiv(amount,h,ah));
                }
                RECT bounds={s.x,s.y,s.x+w,s.y+h};
                ok=maskedEffect(inPlace[i]?frame:s,local,dst[i],inPlace[i]?full:bounds,true);
                if(packed&&!inPlace[i])s.source+=size_t(s.sourceW)*s.sourceH;
            }
            if(!ok||m.tool!=21||!m.style.width||!m.style.alpha)continue;
        }
        if(m.angle&&aw==w&&ah==h){
            MarkCanvas local=out;local.x=area.left;local.y=area.top;
            ok=stableVector(local,&m,markBox(m));
        }else ok=paintVector(out,&m,markBox(m),&area);
    }
    free(copy);return ok&&markPaintLights(surface,marks,count,&area);
}
