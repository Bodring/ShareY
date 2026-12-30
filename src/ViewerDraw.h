#pragma once
#include "ViewerJobs.h"
#include <gdiplus.h>
namespace view {
namespace gp=Gdiplus;
struct GraphicsSession {
    ULONG_PTR token=0;
    GraphicsSession(){
        gp::GdiplusStartupInput input;
        if(gp::GdiplusStartup(&token,&input,nullptr)!=gp::Ok)throw VIEW_FAILED;
    }
    ~GraphicsSession(){gp::GdiplusShutdown(token);}
};
static int width(RECT r){return r.right-r.left;}
static int height(RECT r){return r.bottom-r.top;}
static RECT rect(int x,int y,int w,int h){return {x,y,x+w,y+h};}
static COLORREF tint(COLORREF base,COLORREF other,int percent){
    int n=100-percent;
    return RGB((n*GetRValue(base)+percent*GetRValue(other))/100,
        (n*GetGValue(base)+percent*GetGValue(other))/100,(n*GetBValue(base)+percent*GetBValue(other))/100);
}
static gp::Color color(COLORREF ink){
    return gp::Color(255,GetRValue(ink),GetGValue(ink),GetBValue(ink));
}
static void solid(HDC dc,RECT r,COLORREF ink){
    SetDCBrushColor(dc,ink);FillRect(dc,&r,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}
static void rounded(HDC dc,RECT r,int radius,COLORREF ink){
    if(!radius){solid(dc,r,ink);return;}
    gp::Graphics g(dc);g.SetSmoothingMode(gp::SmoothingModeAntiAlias);
    gp::SolidBrush fill(color(ink));
    int d=std::max(1,std::min({radius*2,width(r),height(r)}));
    if(width(r)==d&&height(r)==d){g.FillEllipse(&fill,int(r.left),int(r.top),d,d);return;}
    gp::GraphicsPath path;
    path.AddArc(int(r.left),int(r.top),d,d,180,90);
    path.AddArc(int(r.right-d),int(r.top),d,d,270,90);
    path.AddArc(int(r.right-d),int(r.bottom-d),d,d,0,90);
    path.AddArc(int(r.left),int(r.bottom-d),d,d,90,90);
    path.CloseFigure();g.FillPath(&fill,&path);
}
static int measure(HDC dc,HFONT font,LPCWSTR value){
    SIZE size{};auto old=SelectObject(dc,font);
    GetTextExtentPoint32W(dc,value,lstrlenW(value),&size);
    SelectObject(dc,old);return size.cx;
}
static void label(HDC dc,RECT r,HFONT font,LPCWSTR value,COLORREF color,UINT align=DT_CENTER){
    if(width(r)<1||height(r)<1)return;
    auto old=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    DrawTextW(dc,value,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|align);
    SelectObject(dc,old);
}
static void grid(HDC dc,RECT bounds,RECT port,COLORREF surface,COLORREF ink,int step){
    RECT clip{};if(!IntersectRect(&clip,&bounds,&port))return;
    solid(dc,clip,tint(surface,ink,4));
    COLORREF shade=tint(surface,ink,10);
    for(int y=(clip.top-bounds.top)/step;bounds.top+y*step<clip.bottom;y++){
        int x=(clip.left-bounds.left)/step;
        if((x^y)&1)x++;
        for(;bounds.left+x*step<clip.right;x+=2){
            RECT box=rect(bounds.left+x*step,bounds.top+y*step,step,step),part{};
            if(IntersectRect(&part,&clip,&box))solid(dc,part,shade);
        }
    }
}
static void picture(HDC dc,const Image& image,RECT target,RECT crop){
    RECT visible{};if(!IntersectRect(&visible,&target,&crop))return;
    int saved=SaveDC(dc);IntersectClipRect(dc,visible.left,visible.top,visible.right,visible.bottom);
    if(width(target)==image.w&&height(target)==image.h){
        HDC src=CreateCompatibleDC(dc);auto old=SelectObject(src,image.bitmap);
        BLENDFUNCTION alpha={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        AlphaBlend(dc,visible.left,visible.top,width(visible),height(visible),src,
            visible.left-target.left,visible.top-target.top,width(visible),height(visible),alpha);
        SelectObject(src,old);DeleteDC(src);
    }else{
        DIBSECTION section{};
        if(GetObjectW(image.bitmap,sizeof(section),&section)){
            gp::Bitmap bmp(image.w,image.h,image.w*4,PixelFormat32bppPARGB,static_cast<BYTE*>(section.dsBm.bmBits));
            gp::Graphics g(dc);
            g.SetPixelOffsetMode(gp::PixelOffsetModeHalf);
            g.SetInterpolationMode(gp::InterpolationModeHighQualityBilinear);
            gp::ImageAttributes attr;attr.SetWrapMode(gp::WrapModeTileFlipXY);
            g.DrawImage(&bmp,gp::Rect(target.left,target.top,width(target),height(target)),
                0,0,image.w,image.h,gp::UnitPixel,&attr);
        }
    }
    RestoreDC(dc,saved);
}
enum Button {
    NONE, BACK, NEXT, SWAP, FIT, ONE, PIN, FOLDER, EXTERNAL, EDIT, OCR, COPY, SLIDER, DIFF_MODE, LIMIT,
    DIVIDER, PAN, BUTTON_COUNT
};
struct Bounds {
    RECT r{};
    bool enabled=false;
    LPCWSTR hint=nullptr;
};
struct Viewer {
    ViewerRequest request;
    std::vector<wstring> files;
    LPCWSTR language;
    bool pair,pinned,actual=false,diffMode=false,reverse=false;
    bool loading=false,computing=false,writing=false,failed=false;
    unsigned index=0,dpi=96;
    HWND hwnd=nullptr;
    HFONT body=nullptr,strong=nullptr,small=nullptr,symbol=nullptr;
    COLORREF bg,field,fg,accent,onAccent,dim,edge,surface;
    RECT canvas{},imageArea{},slider{};
    Button hot=NONE,pressed=NONE,focused=NONE;
    Bounds bounds[BUTTON_COUNT]{};
    int split=500,threshold=8,panX=0,panY=0,wheel=0;
    POINT origin{};
    LPCWSTR notice=nullptr;
    Jobs jobs;
    ULONGLONG pending=0;
    Photo a,b;
    Diff diff;
    Viewer(const ViewerRequest& req,std::vector<wstring> paths,LPCWSTR lang):
        request(req),files(std::move(paths)),language(lang),pair(req.mode==VIEW_COMPARE),
        pinned(req.mode==VIEW_PIN),index(req.index){
        bg=req.style.background;field=req.style.field;fg=req.style.foreground;
        accent=req.style.accent;onAccent=req.style.onAccent;
        dim=tint(bg,fg,73);edge=tint(bg,fg,14);surface=tint(bg,fg,4);
    }
    Viewer(const Viewer&)=delete;
    Viewer& operator=(const Viewer&)=delete;
    ~Viewer(){jobs.quit();freeFonts();}
    int px(int n)const{return MulDiv(n,dpi,96);}
    void freeFonts(){
        for(auto font:{body,strong,small,symbol})if(font)DeleteObject(font);
        body=strong=small=symbol=nullptr;
    }
    void fonts(UINT value){
        dpi=value?value:96;freeFonts();
        auto font=[this](int n,int weight,LPCWSTR face){
            return CreateFontW(-px(n),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
              OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
        };
        auto face=*request.face?request.face:L"Segoe UI";
        body=font(14,FW_NORMAL,face);strong=font(14,FW_SEMIBOLD,face);
        small=font(13,FW_NORMAL,face);symbol=font(16,FW_NORMAL,L"Segoe MDL2 Assets");
    }
    LPCWSTR path(bool right=false)const{return files[pair?(reverse!=right):index].c_str();}
    bool ready()const{return !loading&&!failed&&a&&(!pair||b);}
    bool canCopy()const{return ready()&&!writing&&(!pair||(diffMode&&diff.map&&!computing));}
    void drawButton(HDC dc,Button id,RECT r,LPCWSTR hint,LPCWSTR glyph=nullptr,LPCWSTR text=nullptr,
                    bool active=false,bool enabled=true,bool primary=false){
        bounds[id]={r,enabled,hint};
        bool hover=enabled&&(hot==id||pressed==id);
        COLORREF ink=!enabled?tint(bg,fg,38):primary?onAccent:active?accent:fg;
        COLORREF fill=!enabled?surface:primary?tint(accent,bg,hover?14:0):
            active?tint(bg,accent,hover?22:14):hover?tint(bg,fg,11):field;
        if(focused==id){
            RECT edgeRect=r;InflateRect(&edgeRect,px(2),px(2));rounded(dc,edgeRect,px(9),accent);
        }
        rounded(dc,r,px(7),fill);
        if(glyph&&text&&measure(dc,body,text)+px(38)<=width(r)){
            int tw=measure(dc,body,text);
            int x=r.left+(width(r)-tw-px(23))/2;
            label(dc,rect(x,r.top,px(17),height(r)),symbol,glyph,ink);
            label(dc,rect(x+px(23),r.top,tw+px(1),height(r)),body,text,ink);
        }else if(text&&(!glyph||measure(dc,body,text)+px(14)<=width(r))){
            label(dc,r,body,text,ink);
        }else if(glyph)label(dc,r,symbol,glyph,ink);
    }
    bool compactFit=false;
    void header(HDC dc,RECT r){
        int w=width(r),pad=px(16),y=(height(r)-px(34))/2,button=px(34),gap=px(5);
        solid(dc,rect(0,r.bottom-1,w,1),edge);
        if(pair){
            int x=(w-button)/2;
            drawButton(dc,SWAP,rect(x,y,button,button),gl(GL_SWAP),L"\xE8AB",nullptr,false,ready());
            for(int side=0;side<2;side++){
                int left=side?x+button+pad:pad;
                RECT key=rect(left,y+px(4),px(26),px(26));
                rounded(dc,key,px(7),tint(bg,accent,16));
                label(dc,key,strong,side?L"B":L"A",accent);
                RECT name={key.right+px(10),r.top,(side?w:x)-pad,r.bottom};
                label(dc,name,strong,PathFindFileNameW(path(side)),fg,DT_LEFT);
            }
        }else{
            int x=pad;
            if(files.size()>1){
                drawButton(dc,BACK,rect(x,y,button,button),gl(GL_BACK),L"\xE76B",nullptr,false,index>0);
                x+=button+gap;
                drawButton(dc,NEXT,rect(x,y,button,button),gl(GL_FORWARD),L"\xE76C",nullptr,false,index+1<files.size());
                x+=button+px(12);
                WCHAR n[50];StringCchPrintfW(n,50,L"%u / %u",index+1,unsigned(files.size()));
                int tw=measure(dc,small,n)+px(3);
                label(dc,rect(x,0,tw,r.bottom),small,n,dim);x+=tw+px(13);
            }
            int last=w-pad;
            for(Button id:{PIN,FOLDER,EXTERNAL}){
                last-=button;
                drawButton(dc,id,rect(last,y,button,button),
                    gl(id==PIN?GL_OVER:id==FOLDER?GL_REVEAL:GL_OPEN),id==PIN?(pinned?L"\xE77A":L"\xE718"):
                    id==FOLDER?L"\xE8B7":L"\xE8A7",nullptr,id==PIN&&pinned,id==PIN||ready());
                last-=gap;
            }
            label(dc,rect(x,0,last-x-px(10),height(r)),strong,PathFindFileNameW(path()),fg,DT_LEFT);
        }
    }
    void clampPan(){
        if(!ready())return;
        int x=std::max(0,(std::max(a->w,b?b->w:0)-width(canvas)+1)/2);
        int y=std::max(0,(std::max(a->h,b?b->h:0)-height(canvas)+1)/2);
        panX=actual?std::clamp(panX,-x,x):0;panY=actual?std::clamp(panY,-y,y):0;
    }
    void images(HDC dc){
        solid(dc,canvas,surface);
        imageArea={};
        if(!ready()||(diffMode&&(!diff.map||computing))){
            label(dc,canvas,body,gl((loading||computing)?GL_PREPARING:GL_UNAVAILABLE),dim);return;
        }
        clampPan();
        int w=std::max(a->w,b?b->w:0),h=std::max(a->h,b?b->h:0);
        double scale=actual?1.:std::min({1.,double(width(canvas)-px(36))/w,double(height(canvas)-px(36))/h});
        auto scaled=[scale](int n){return std::max(1,int(std::lround(n*scale)));};
        int displayW=scaled(w),displayH=scaled(h);
        imageArea=rect(canvas.left+(width(canvas)-displayW)/2+panX,
            canvas.top+(height(canvas)-displayH)/2+panY,displayW,displayH);
        grid(dc,imageArea,canvas,bg,fg,px(10));
        if(!pair||diffMode){picture(dc,pair?*diff.map:*a,imageArea,canvas);return;}
        RECT port{};if(!IntersectRect(&port,&imageArea,&canvas))return;
        int boundary=port.left+MulDiv(width(port),split,1000);
        auto half=[&](const Photo& pic,bool right){
            RECT crop=port;
            if(right)crop.left=boundary;else crop.right=boundary;
            int dw=scaled(pic->w),dh=scaled(pic->h);
            picture(dc,*pic,rect(imageArea.left+(displayW-dw)/2,imageArea.top+(displayH-dh)/2,dw,dh),crop);
        };
        half(a,false);half(b,true);
        solid(dc,rect(boundary-px(1),port.top,px(2),height(port)),RGB(255,255,255));
        int radius=px(17),y=port.top+height(port)/2;
        int center=std::clamp(boundary,int(canvas.left)+radius+1,int(canvas.right)-radius-1);
        RECT handle=rect(center-radius,y-radius,radius*2,radius*2);
        rounded(dc,handle,radius,RGB(255,255,255));InflateRect(&handle,-px(2),-px(2));
        rounded(dc,handle,radius,pressed==DIVIDER||hot==DIVIDER?tint(accent,fg,14):accent);
        label(dc,handle,symbol,L"\xE7AD",onAccent);
        bounds[DIVIDER]={rect(center-radius,port.top,radius*2,height(port)),true,nullptr};
    }
    void footer(HDC dc,RECT r){
        int w=width(r),x=px(16),y=r.top+(height(r)-px(34))/2,h=px(34),gap=px(5);
        solid(dc,rect(0,r.top,w,1),edge);
        auto segment=[&](Button id,int n,LPCWSTR text,bool active,LPCWSTR hint){
            drawButton(dc,id,rect(x,y,n,h),hint,nullptr,text,active,ready());x+=n+gap;
        };
        if(pair){
            int cap=std::min(px(124),w/6);
            segment(SLIDER,std::min(cap,measure(dc,body,gl(GL_SLIDER))+px(24)),gl(GL_SLIDER),!diffMode,gl(GL_SLIDER));
            segment(DIFF_MODE,std::min(cap,measure(dc,body,gl(GL_DIFF))+px(24)),gl(GL_DIFF),diffMode,gl(GL_DIFF));
            x+=px(12);
        }
        if(pair&&diffMode){
            int right=w-px(16);
            int copyW=w>=px(790)?std::min(px(215),measure(dc,body,gl(GL_COPY_DIFF))+px(46)):px(36);
            right-=copyW;
            drawButton(dc,COPY,rect(right,y,copyW,h),gl(GL_COPY_DIFF),L"\xE8C8",
                copyW>px(36)?gl(GL_COPY_DIFF):nullptr,false,canCopy(),true);
            WCHAR percent[28]=L"…";
            if(diff.map&&!computing){
                auto n=diff.tenths();
                StringCchPrintfW(percent,28,L"%u%s%u %%",n/10,(currentLanguage==1||currentLanguage==5)?L".":L",",n%10);
            }
            int rightLabel=right-px(78);
            label(dc,rect(rightLabel,y,px(70),h),strong,percent,fg);
            WCHAR text[72];StringCchPrintfW(text,72,L"%s  %d",gl(GL_THRESHOLD),threshold);
            int tw=std::min(w/6,measure(dc,body,text)+px(5));
            label(dc,rect(x,y,tw,h),body,text,fg,DT_LEFT);x+=tw+px(12);
            int length=std::min(px(210),rightLabel-x-px(12));
            if(length>0){
                slider=rect(x,y,length,h);
                bounds[LIMIT]={slider,ready(),gl(GL_THRESHOLD)};
                int n=MulDiv(threshold,length,64),mid=y+h/2;
                rounded(dc,rect(x,mid-px(2),length,px(4)),px(2),edge);
                if(n)rounded(dc,rect(x,mid-px(2),n,px(4)),px(2),accent);
                int radius=px(focused==LIMIT?8:7);
                rounded(dc,rect(x+n-radius,mid-radius,2*radius,2*radius),radius,accent);
            }
        }else{
            bool compact=w<px(630);
            compactFit=compact&&!pair;
            if(compactFit){
                drawButton(dc,FIT,rect(x,y,h,h),gl(actual?GL_FIT:GL_ZOOM),L"\xE9A6",nullptr,actual,ready());x+=h+gap;
            }else{
                segment(FIT,std::min(px(134),measure(dc,body,gl(GL_FIT))+px(22)),gl(GL_FIT),!actual,gl(GL_FIT));
                segment(ONE,px(62),L"100%",actual,gl(GL_ZOOM));
            }
            int right=w-px(16);
            if(!pair){
                for(Button id:{COPY,EDIT,OCR}){
                    LPCWSTR name=id==COPY?gl(GL_COPY):id==EDIT?gl(GL_EDIT):L"OCR";
                    LPCWSTR glyph=id==COPY?L"\xE8C8":id==EDIT?L"\xE70F":L"\xE8C1";
                    int size=w>=px(900)?measure(dc,body,name)+px(43):h;
                    right-=size;
                    drawButton(dc,id,rect(right,y,size,h),id==COPY?gl(GL_IMAGE):id==EDIT?gl(GL_MARKUP):ocrLabel(currentLanguage,OCR_TITLE),
                        glyph,size>h?name:nullptr,false,ready()&&!writing,id==COPY);
                    right-=gap;
                }
            }
            if(ready()){
                WCHAR meta[130];
                if(pair)StringCchPrintfW(meta,130,L"%d × %d    ·    %d × %d",a->w,a->h,b->w,b->h);
                else if(right-x>px(195))StringCchPrintfW(meta,130,L"%d × %d    ·    %.1f MB",a->w,a->h,a->size/1048576.);
                else StringCchPrintfW(meta,130,L"%d × %d",a->w,a->h);
                label(dc,rect(x+px(11),y,right-x-px(22),h),small,meta,dim,pair?DT_RIGHT:DT_LEFT);
            }
        }
    }
    void paint(HDC dc,int w,int h){
        std::fill(std::begin(bounds),std::end(bounds),Bounds{});
        solid(dc,rect(0,0,w,h),bg);
        if(w<px(190)||h<px(170))return;
        RECT top=rect(0,0,w,px(58)),bottom=rect(0,h-px(62),w,px(62));
        canvas={0,top.bottom,w,bottom.top};
        header(dc,top);images(dc);footer(dc,bottom);
        Button tip=hot!=NONE?hot:focused;
        LPCWSTR caption=notice?notice:bounds[tip].hint;
        if(caption&&tip!=LIMIT&&pressed!=DIVIDER&&pressed!=PAN){
            int n=std::min(w-px(24),measure(dc,small,caption)+px(26));
            int left=notice?(w-n)/2:std::clamp(int(bounds[tip].r.left+(width(bounds[tip].r)-n)/2),px(12),w-n-px(12));
            int y=!notice&&bounds[tip].r.top<canvas.top?canvas.top+px(10):canvas.bottom-px(42);
            RECT box=rect(left,y,n,px(32));
            rounded(dc,box,px(8),fg);label(dc,box,small,caption,bg);
        }
    }
#include "ViewerInput.h"
};
} // namespace view
