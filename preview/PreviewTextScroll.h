#pragma once
// Scoped to the read-only OCR EDIT. Leave normal text selection, shortcuts,
// screen-reader text patterns and keyboard scrolling with the Win32 control.
class PreviewTextScroll {
public:
    struct Track {
        RECT strip{},thumb{};
        int page=0,limit=0,travel=0,first=0;
    };
    HWND edit=nullptr;
    COLORREF fg=0,bg=0,accent=0;
    int dpi=96;
private:
    WNDPROC original=nullptr;
    int line=1,drag=-1,wheel=0;
    bool hover=false;
    int px(int n)const{return MulDiv(n,dpi,96);}
    static LRESULT CALLBACK procedure(HWND w,UINT m,WPARAM a,LPARAM b){
        auto self=reinterpret_cast<PreviewTextScroll*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(!self)return DefWindowProcW(w,m,a,b);
        return self->handle(w,m,a,b);
    }
    void redraw(){
        RECT r{};GetClientRect(edit,&r);
        r.left=std::max<LONG>(0,r.right-px(18));
        InvalidateRect(edit,&r,FALSE);
    }
    void paint(HDC dc){
        auto g=geometry();
        auto old=SelectObject(dc,GetStockObject(DC_BRUSH));
        auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
        auto color=SetDCBrushColor(dc,bg);
        FillRect(dc,&g.strip,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        if(g.limit){
            auto mix=[&](int a,int b){return a+(b-a)*(hover?45:28)/100;};
            COLORREF tint=RGB(mix(GetRValue(bg),GetRValue(fg)),mix(GetGValue(bg),GetGValue(fg)),mix(GetBValue(bg),GetBValue(fg)));
            HIGHCONTRASTW hc{};hc.cbSize=sizeof(hc);
            if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON))tint=fg;
            SetDCBrushColor(dc,drag>=0?accent:tint);
            auto r=g.thumb;
            RoundRect(dc,r.left,r.top,r.right+1,r.bottom+1,px(6),px(6));
        }
        SetDCBrushColor(dc,color);SelectObject(dc,pen);SelectObject(dc,old);
    }
    void scroll(int first,const Track& g){
        int delta=std::clamp(first,0,g.limit)-g.first;
        if(delta)SendMessageW(edit,EM_LINESCROLL,0,delta);
        redraw();
    }
    LRESULT handle(HWND w,UINT m,WPARAM a,LPARAM b){
        int x=short(LOWORD(b)),y=short(HIWORD(b));
        switch(m){
        case WM_NCDESTROY:
            SetWindowLongPtrW(w,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(original));
            SetWindowLongPtrW(w,GWLP_USERDATA,0);edit=nullptr;
            return CallWindowProcW(original,w,m,a,b);
        case WM_MOUSEWHEEL:{
            UINT n=3;SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&n,0);
            auto g=geometry();wheel+=GET_WHEEL_DELTA_WPARAM(a);
            int steps=wheel/WHEEL_DELTA;wheel%=WHEEL_DELTA;
            scroll(g.first-steps*(n==WHEEL_PAGESCROLL?g.page:int(std::min<UINT>(n,100))),g);
            return 0;}
        case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:{
            auto g=geometry();if(!g.limit||x<g.strip.left)break;
            SetFocus(w);
            if(y>=g.thumb.top&&y<g.thumb.bottom){
                drag=y-g.thumb.top;SetCapture(w);redraw();
            }else scroll(g.first+(y<g.thumb.top?-g.page:g.page),g);
            return 0;}
        case WM_MOUSEMOVE:{
            if(drag>=0){
                auto g=geometry();
                if(g.travel>0)scroll(MulDiv(std::clamp(y-drag-px(12),0,g.travel),g.limit,g.travel),g);
                return 0;
            }
            if(!(a&MK_LBUTTON)){
                RECT r{};GetClientRect(w,&r);
                bool over=x>=r.right-px(18);
                if(over!=hover){
                    hover=over;redraw();
                    if(over){TRACKMOUSEEVENT ev{sizeof(ev),TME_LEAVE,w,0};TrackMouseEvent(&ev);}
                }
                if(over){SetCursor(LoadCursorW(nullptr,IDC_ARROW));return 0;}
            }
            break;}
        case WM_CAPTURECHANGED:case WM_CANCELMODE:case WM_LBUTTONUP:
            if(drag>=0){drag=-1;if(GetCapture()==w)ReleaseCapture();redraw();return 0;}break;
        case WM_MOUSELEAVE:hover=false;redraw();break;
        }
        // EDIT clips WM_PRINTCLIENT to its text area. Restore the caller's
        // clip before drawing the inset scroll thumb in a print/preview DC.
        int saved=m==WM_PRINTCLIENT&&a?SaveDC(reinterpret_cast<HDC>(a)):0;
        LRESULT result=CallWindowProcW(original,w,m,a,b);
        if(saved)RestoreDC(reinterpret_cast<HDC>(a),saved);
        switch(m){
        case WM_PAINT:{HDC dc=GetDC(w);if(dc){paint(dc);ReleaseDC(w,dc);}break;}
        case WM_PRINTCLIENT:if(a)paint(reinterpret_cast<HDC>(a));break;
        case WM_SIZE:case WM_SETFONT:arrange();break;
        case WM_VSCROLL:case WM_SETTEXT:case WM_KEYDOWN:case EM_SCROLLCARET:
        case EM_LINESCROLL:case EM_SCROLL:case EM_SETSEL:redraw();break;
        case WM_MOUSEMOVE:if(a&MK_LBUTTON)redraw();break;
        case WM_TIMER:if(GetCapture()==w)redraw();break;
        }
        return result;
    }
public:
    void arrange(){
        if(!edit)return;
        RECT r{};GetClientRect(edit,&r);
        if(r.right<=px(30)||r.bottom<=px(16))return;
        HDC dc=GetDC(edit);
        if(dc){
            auto font=reinterpret_cast<HFONT>(SendMessageW(edit,WM_GETFONT,0,0));
            auto old=font?SelectObject(dc,font):nullptr;
            TEXTMETRICW tm{};if(GetTextMetricsW(dc,&tm))line=std::max<int>(1,tm.tmHeight);
            if(old)SelectObject(dc,old);
            ReleaseDC(edit,dc);
        }
        r.left=px(10);r.right-=px(20);r.top=px(8);r.bottom-=px(8);
        if(line>1&&r.bottom>=r.top+line)r.bottom-=(r.bottom-r.top)%line;
        SendMessageW(edit,EM_SETRECTNP,0,reinterpret_cast<LPARAM>(&r));
        InvalidateRect(edit,nullptr,TRUE);
    }
    Track geometry()const{
        Track g{};
        RECT text{};GetClientRect(edit,&g.strip);
        g.strip.left=std::max<LONG>(0,g.strip.right-px(18));
        SendMessageW(edit,EM_GETRECT,0,reinterpret_cast<LPARAM>(&text));
        g.page=std::max<int>(1,(text.bottom-text.top)/line);
        int n=int(SendMessageW(edit,EM_GETLINECOUNT,0,0));
        int h=g.strip.bottom-2*px(12);
        if(n<=g.page||h<px(16))return g;
        g.limit=n-g.page;
        g.first=std::clamp(int(SendMessageW(edit,EM_GETFIRSTVISIBLELINE,0,0)),0,g.limit);
        int size=std::clamp(MulDiv(h,g.page,n),std::min(h/2,px(34)),h-1);
        g.travel=h-size;
        int top=px(12)+MulDiv(g.first,g.travel,g.limit);
        g.thumb={g.strip.right-px(12),top,g.strip.right-px(6),top+size};
        return g;
    }
    void attach(HWND w,COLORREF ink,COLORREF paper,COLORREF mark,int resolution){
        edit=w;fg=ink;bg=paper;accent=mark;dpi=resolution;
        SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
        original=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(w,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(procedure)));
        if(!original)throw E_FAIL;
        arrange();
    }
};
