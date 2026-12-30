#pragma once
#include "CaptionAxis.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include "PreviewWorkerFonts.h"
#include "PreviewTextScroll.h"
#include "PreviewPanelPalette.h"

// UI only. OcrDialog still owns recognition, cancellation, text conversion
// and clipboard handoff. The actual text editor, list and check box remain
// Win32 controls with native selection, keyboard and accessibility semantics.
struct PreviewOcrFrame {
    OcrRequest request;
    PreviewWorkerFonts workerFaces{true,PreviewWorkerFonts::Usage::Ocr};
    PreviewTextScroll scroll;
    HWND window{},label{},picker{},list{},output{},flat{},counts{},copy{},close{},minimize{},zoom{},dismiss{},hot{};
    HFONT font{},heading{},caption{},action{},popup{};
    HBRUSH background{},field{};
    ULONG_PTR session{};
    UINT dpi=96;
    RECT textBox{};
    int head=48,pad=20,gap=10,row=36,menuRow=40,toggle=36;
    int bodyHeight=0,captionHeight=0,languageWidth=0,titleWidth=0,switchWidth=0,statsWidth=0;
    int copyWidth=0,closeWidth=0,widestChoice=0;
    struct Shape {
        int width=0,height=0,corner=-1;
        void apply(HWND w,int nextWidth,int nextHeight,int radius){
            if(width==nextWidth&&height==nextHeight&&corner==radius)return;
            width=nextWidth;height=nextHeight;corner=radius;
            HRGN clip=radius?CreateRoundRectRgn(0,0,width+1,height+1,2*radius,2*radius):nullptr;
            if(!SetWindowRgn(w,clip,FALSE)&&clip)DeleteObject(clip);
        }
    } frameShape,listShape;
    bool contrast=false;
    int previousLanguage=-1;
    explicit PreviewOcrFrame(const OcrRequest& data):request(data){
        // An in-memory selection has no path. Its colours are already resolved
        // by the editor, including explicit surface overrides and contrast.
        if(!data.path[0])return;
        auto t=pvPanelColors(data.background,data.foreground,data.field,data.accent,value(pvUI_lift));
        request.background=t.paper;request.foreground=t.ink;request.field=t.card;
    }
    ~PreviewOcrFrame(){
        for(HFONT f:{font,heading,caption,action,popup})if(f)DeleteObject(f);
        for(HBRUSH b:{background,field})if(b)DeleteObject(b);
        if(session)Gdiplus::GdiplusShutdown(session);
    }
    LPCWSTR word(unsigned id)const{return ocrLabel(request.language,id);}
    int px(int logical)const{return MulDiv(logical,dpi,96);}
    int value(int role)const{return workerFaces.metrics.values[role];}
    int metric(int role)const{return MulDiv(value(role),dpi,9600);}
    int scaled(int role)const{return MulDiv(metric(role),value(pvUI_density),10000);}
    int spacing(int n)const{return MulDiv(n*dpi,value(pvUI_density),960000);}
    static COLORREF mix(COLORREF from,COLORREF to,int percent){
        auto channel=[&](int a,int b){return a+(b-a)*percent/100;};
        return RGB(channel(GetRValue(from),GetRValue(to)),channel(GetGValue(from),GetGValue(to)),
                   channel(GetBValue(from),GetBValue(to)));
    }
    COLORREF dim()const{
        return contrast?request.foreground:mix(request.background,request.foreground,
            std::clamp(value(pvUI_dim)*75/10000,54,95));
    }
    COLORREF edge()const{
        return contrast?request.foreground:mix(request.background,request.foreground,value(pvUI_contrast)*16/10000);
    }
    static Gdiplus::Color tint(COLORREF c){return Gdiplus::Color(GetRValue(c),GetGValue(c),GetBValue(c));}
    void box(HDC dc,RECT b,int radius,COLORREF fill,COLORREF line,bool focus=false)const{
        using namespace Gdiplus;
        float stroke=focus?std::max(1.f,dpi/72.f):value(pvUI_stroke)*dpi/9600.f;
        if(fill==line)stroke=0;
        if(contrast&&fill!=line)stroke=std::max(stroke,1.f);
        float x=b.left+stroke/2,y=b.top+stroke/2,w=b.right-b.left-stroke,h=b.bottom-b.top-stroke;
        if(w<=0||h<=0)return;
        float d=std::min<float>(2*radius,std::min(w,h));
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetPixelOffsetMode(PixelOffsetModeHalf);
        GraphicsPath path;
        if(d>0){
            path.AddArc(x,y,d,d,180.f,90.f);path.AddArc(x+w-d,y,d,d,270.f,90.f);
            path.AddArc(x+w-d,y+h-d,d,d,0.f,90.f);path.AddArc(x,y+h-d,d,d,90.f,90.f);
            path.CloseFigure();
        }else path.AddRectangle(RectF(x,y,w,h));
        SolidBrush brush(tint(fill));g.FillPath(&brush,&path);
        if(stroke>0){Pen pen(tint(line),stroke);g.DrawPath(&pen,&path);}
    }
    static void write(HDC dc,RECT r,LPCWSTR text,HFONT face,COLORREF ink,UINT align=DT_LEFT){
        if(r.right<=r.left)return;
        auto old=SelectObject(dc,face);SetTextColor(dc,ink);SetBkMode(dc,TRANSPARENT);
        r=captionAxis(dc,r,text);
        DrawTextW(dc,text,-1,&r,align|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
        SelectObject(dc,old);
    }
    SIZE measure(HFONT face,LPCWSTR text=L"Ag")const{
        HDC dc=GetDC(window);SIZE size{};
        if(dc){
            auto old=SelectObject(dc,face);
            GetTextExtentPoint32W(dc,text,lstrlenW(text),&size);
            SelectObject(dc,old);ReleaseDC(window,dc);
        }
        return size;
    }
    HWND control(LPCWSTR type,LPCWSTR title,DWORD style,int id){
        HWND child=CreateWindowExW(0,type,title,WS_CHILD|WS_VISIBLE|style,0,0,0,0,window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        if(!child)throw E_FAIL;
        return child;
    }
    void systemName(HWND button,UINT command)const{
        WCHAR title[128]={};
        if(GetMenuStringW(GetSystemMenu(window,FALSE),command,title,128,MF_BYCOMMAND)){
            if(auto key=wcschr(title,L'\t'))*key=0;
            SetWindowTextW(button,title);
        }
    }
    void createControls(){
        background=CreateSolidBrush(request.background);field=CreateSolidBrush(request.field);
        if(!background||!field)throw E_FAIL;
        Gdiplus::GdiplusStartupInput input;
        if(Gdiplus::GdiplusStartup(&session,&input,nullptr)!=Gdiplus::Ok)throw E_FAIL;
        dpi=GetDpiForWindow(window);
        HIGHCONTRASTW hc{};hc.cbSize=sizeof(hc);
        contrast=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON);
        DWORD off=1,none=0xfffffffeu;
        DwmSetWindowAttribute(window,33,&off,sizeof(off));
        DwmSetWindowAttribute(window,34,&none,sizeof(none));
        label=control(L"STATIC",word(OCR_LANGUAGE),SS_CENTERIMAGE|SS_NOPREFIX,10);
        picker=control(L"COMBOBOX",L"",WS_TABSTOP|WS_VSCROLL|CBS_DROPDOWNLIST|CBS_OWNERDRAWFIXED|CBS_HASSTRINGS,11);
        output=control(L"EDIT",L"",WS_TABSTOP|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,12);
        scroll.attach(output,request.foreground,request.field,request.accent,dpi);
        SendMessageW(output,EM_SETLIMITTEXT,4*1024*1024,0);
        counts=control(L"STATIC",L"",SS_CENTERIMAGE|SS_NOPREFIX|SS_ENDELLIPSIS,14);
        flat=control(L"BUTTON",ocrInfo(request.language,OC_FLAT),WS_TABSTOP|BS_AUTOCHECKBOX,13);
        copy=control(L"BUTTON",word(OCR_COPY),WS_TABSTOP|BS_OWNERDRAW,IDOK);
        close=control(L"BUTTON",word(OCR_CLOSE),WS_TABSTOP|BS_OWNERDRAW,IDCANCEL);
        minimize=control(L"BUTTON",L"−",BS_OWNERDRAW,SC_MINIMIZE);
        zoom=control(L"BUTTON",L"□",BS_OWNERDRAW,SC_MAXIMIZE);
        dismiss=control(L"BUTTON",word(OCR_CLOSE),BS_OWNERDRAW,SC_CLOSE);
        systemName(minimize,SC_MINIMIZE);
        for(HWND h:{picker,output,flat,copy,close,minimize,zoom,dismiss})
            if(!SetWindowSubclass(h,childProc,1,reinterpret_cast<DWORD_PTR>(this)))throw E_FAIL;
        COMBOBOXINFO info{};info.cbSize=sizeof(info);
        if(GetComboBoxInfo(picker,&info)&&info.hwndList){
            list=info.hwndList;
            if(!SetWindowSubclass(list,listProc,1,reinterpret_cast<DWORD_PTR>(this)))throw E_FAIL;
        }
        scale();layout();
    }
    void measureChoices(){
        widestChoice=0;
        int n=int(SendMessageW(picker,CB_GETCOUNT,0,0));
        for(int i=0;i<n;i++){
            WCHAR name[256];
            if(SendMessageW(picker,CB_GETLBTEXTLEN,i,0)>=256)continue;
            if(SendMessageW(picker,CB_GETLBTEXT,i,reinterpret_cast<LPARAM>(name))!=CB_ERR)
                widestChoice=std::max<int>(widestChoice,measure(popup,name).cx+px(54));
        }
    }
    void scale(){
        scroll.dpi=dpi;
        auto change=[&](HFONT& current,HFONT next,std::initializer_list<HWND> targets){
            if(!next)throw E_FAIL;
            for(HWND child:targets)SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(next),TRUE);
            if(current)DeleteObject(current);
            current=next;
        };
        change(font,workerFaces.make(px(14)),{label,output});
        change(heading,workerFaces.make(px(16),true,pvUI_section),{minimize,zoom,dismiss});
        change(caption,workerFaces.make(px(13),false,pvUI_caption),{counts});
        change(action,workerFaces.make(px(14),false,pvUI_action),{copy,close,flat});
        change(popup,workerFaces.make(px(14),false,pvUI_popup),{picker});
        gap=std::max(px(6),scaled(pvUI_space));
        pad=std::clamp(MulDiv(metric(pvUI_pad),4,5),px(16),px(26));
        head=std::max<int>(spacing(48),measure(heading).cy+spacing(18));
        toggle=metric(pvUI_toggle);
        row=std::max<int>(scaled(pvUI_input),
            std::max({measure(font).cy,measure(action).cy,measure(popup).cy,measure(caption).cy})+spacing(12));
        menuRow=std::max<int>(scaled(pvUI_menuRow),measure(popup).cy+spacing(12));
        bodyHeight=measure(font).cy;captionHeight=measure(caption).cy;
        languageWidth=measure(font,word(OCR_LANGUAGE)).cx+px(3);
        titleWidth=measure(heading,word(OCR_TITLE)).cx+px(3);
        switchWidth=measure(action,ocrInfo(request.language,OC_FLAT)).cx+toggle+spacing(18);
        copyWidth=std::max(measure(action,word(OCR_COPY)).cx,measure(action,word(OCR_COPIED)).cx);
        closeWidth=measure(action,word(OCR_CLOSE)).cx;
        statsWidth=measure(caption,L"9999999     ·     9999999  ").cx+
            measure(caption,ocrInfo(request.language,OC_CHARACTERS)).cx+measure(caption,ocrInfo(request.language,OC_WORDS)).cx;
        measureChoices();
        SendMessageW(picker,CB_SETITEMHEIGHT,0,menuRow);
        SendMessageW(picker,CB_SETITEMHEIGHT,WPARAM(-1),std::max(1,row-2*GetSystemMetricsForDpi(SM_CYEDGE,dpi)));
    }
    bool stacked(int span)const{return switchWidth+gap+statsWidth>span;}
    SIZE minimum()const{
        if(!font)return {px(400),px(320)};
        int w=std::max({px(390),titleWidth+pad+px(146),copyWidth+closeWidth+2*pad+gap+spacing(40),
                        languageWidth+2*pad+gap+px(134),switchWidth+2*pad});
        int h=head+3*row+2*pad+4*gap+2*bodyHeight+spacing(26);
        if(stacked(w-2*pad))h+=captionHeight;
        return {w,h};
    }
    void layout(){
        if(!dismiss||!font)return;
        RECT r{};GetClientRect(window,&r);
        int w=r.right,h=r.bottom,span=w-2*pad;
        if(span<px(60)||IsIconic(window))return;
        int cr=IsZoomed(window)?0:metric(pvUI_radius);
        frameShape.apply(window,w,h,cr);
        int bw=px(44),bh=std::min(head,px(38)),by=(head-bh)/2;
        MoveWindow(minimize,w-3*bw-px(5),by,bw,bh,TRUE);
        MoveWindow(zoom,w-2*bw-px(5),by,bw,bh,TRUE);
        MoveWindow(dismiss,w-bw-px(5),by,bw,bh,TRUE);
        systemName(zoom,IsZoomed(window)?SC_RESTORE:SC_MAXIMIZE);
        int y=head+gap;
        int fieldWidth=std::clamp(span-languageWidth-gap,px(96),std::max(px(212),span/3));
        MoveWindow(label,pad,y,span-fieldWidth-gap,row,TRUE);
        MoveWindow(picker,w-pad-fieldWidth,y,fieldWidth,row+menuRow*7,TRUE);
        SendMessageW(picker,CB_SETDROPPEDWIDTH,std::clamp(widestChoice,fieldWidth,std::max(span,fieldWidth)),0);
        int footer=h-pad-row;
        int secondary=std::max(px(110),closeWidth+spacing(34));
        int primary=std::max(px(164),copyWidth+spacing(36));
        int excess=std::max(0,primary+gap+secondary-span);
        primary-=(excess+1)/2;secondary-=excess/2;
        MoveWindow(close,w-pad-secondary,footer,secondary,row,TRUE);
        MoveWindow(copy,w-pad-secondary-gap-primary,footer,primary,row,TRUE);
        int fy=footer-gap-row,fw=std::min(span,switchWidth);
        bool wrap=stacked(span);
        int cy=wrap?fy-captionHeight:fy;
        MoveWindow(flat,w-pad-fw,fy,fw,row,TRUE);
        MoveWindow(counts,pad,cy,wrap?span:span-fw-gap,wrap?fy-cy:row,TRUE);
        textBox={pad,y+row+gap,w-pad,cy-gap/2};
        int inner=std::max(px(3),metric(pvUI_corner)/2);
        MoveWindow(output,pad+inner,textBox.top+inner,span-2*inner,std::max<int>(1,textBox.bottom-textBox.top-2*inner),TRUE);
        InvalidateRect(window,nullptr,FALSE);
    }
    void paint(HDC dc){
        RECT r{};GetClientRect(window,&r);
        FillRect(dc,&r,background);
        if(!font)return;
        box(dc,r,IsZoomed(window)?0:metric(pvUI_radius),request.background,edge());
        RECT title={pad,0,r.right-px(140),head};
        write(dc,title,word(OCR_TITLE),heading,request.foreground);
        bool focus=GetFocus()==output;
        box(dc,textBox,metric(pvUI_corner),request.field,focus?request.accent:edge(),focus);
    }
    void glyph(HDC dc,HWND h,RECT r,COLORREF color){
        using namespace Gdiplus;
        Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
        float x=(r.left+r.right-1)/2.f,y=(r.top+r.bottom-1)/2.f,d=px(5);
        Pen p(tint(color),std::max(1.f,dpi*value(pvUI_arrow)/9600.f));
        p.SetStartCap(LineCapRound);p.SetEndCap(LineCapRound);
        if(h==minimize)g.DrawLine(&p,x-d,y,x+d,y);
        else if(h==dismiss){g.DrawLine(&p,x-d,y-d,x+d,y+d);g.DrawLine(&p,x+d,y-d,x-d,y+d);}
        else if(h==zoom){
            if(IsZoomed(window)){
                float k=d*.5f;
                g.DrawRectangle(&p,x-d,y-d+k,2*d-k,2*d-k);
                g.DrawLine(&p,x-d+k,y-d+k,x-d+k,y-d);g.DrawLine(&p,x-d+k,y-d,x+d,y-d);
                g.DrawLine(&p,x+d,y-d,x+d,y+d-k);g.DrawLine(&p,x+d,y+d-k,x+d-k,y+d-k);
            }else g.DrawRectangle(&p,x-d,y-d,2*d,2*d);
        }else{
            d=px(4);float center=SendMessageW(picker,CB_GETDROPPEDSTATE,0,0)?-d/2:d/2;
            g.DrawLine(&p,x-d,y-center,x,y+center);g.DrawLine(&p,x,y+center,x+d,y-center);
        }
    }
    void paintControl(HDC dc,HWND h,RECT r,bool down,bool focus){
        bool enabled=IsWindowEnabled(h),hover=hot==h&&enabled;
        COLORREF fg=enabled?request.foreground:dim(),fill=request.field;
        int cr=metric(pvUI_corner);
        WCHAR title[256]={};GetWindowTextW(h,title,256);
        FillRect(dc,&r,background);
        bool system=h==dismiss||h==minimize||h==zoom;
        if(system){
            InflateRect(&r,-px(2),-px(2));
            if(hover||down||focus){
                fill=mix(request.background,request.foreground,down?14:8);
                if(h==dismiss&&!contrast){fill=RGB(193,43,56);fg=RGB(255,255,255);}
                box(dc,r,pvButtonRadius(&workerFaces.metrics,r.right-r.left,r.bottom-r.top,cr),fill,focus?request.accent:fill,focus);
            }
            glyph(dc,h,r,fg);
        }else if(h==flat){
            bool on=SendMessageW(flat,BM_GETCHECK,0,0)==BST_CHECKED;
            int cy=(r.top+r.bottom)/2,ht=std::min<int>(toggle*55/100,r.bottom-r.top-px(4));
            RECT track={r.right-toggle-px(3),cy-ht/2,r.right-px(3),cy-ht/2+ht};
            if(focus)box(dc,r,cr,request.background,request.accent,true);
            r.right=track.left-spacing(10);write(dc,r,title,action,fg,DT_RIGHT);
            fill=on&&enabled?request.accent:mix(request.background,fg,hover?19:10);
            int border=std::max(1,px(3)),side=ht-2*border;
            box(dc,track,ht/2,fill,on&&enabled?fill:mix(request.background,fg,contrast?100:33));
            int x=on?track.right-border-side:track.left+border;
            RECT knob={x,track.top+border,x+side,track.top+border+side};
            COLORREF dot=on&&enabled?request.onAccent:dim();
            box(dc,knob,side/2,dot,dot);
        }else{
            bool primary=h==copy&&enabled;
            if(primary){fill=request.accent;fg=request.onAccent;}
            if(enabled&&(hover||down))fill=mix(fill,fg,down?13:7);
            box(dc,r,pvButtonRadius(&workerFaces.metrics,r.right-r.left,r.bottom-r.top,cr),fill,focus?(primary?request.foreground:request.accent):primary?fill:edge(),focus);
            if(h==picker){
                RECT mark={r.right-px(34),r.top,r.right,r.bottom};
                glyph(dc,h,mark,dim());
                r.left+=px(12);r.right=mark.left;
                write(dc,r,title,popup,fg);
            }else{
                auto old=SelectObject(dc,action);
                SetTextColor(dc,fg);SetBkMode(dc,TRANSPARENT);
                LPCWSTR words[]={word(OCR_COPY),word(OCR_CLOSE)};
                captionDraw(dc,r,title,DT_CENTER,captionGroup(dc,r.bottom-r.top,words,2));
                SelectObject(dc,old);
            }
        }
    }
    void draw(const DRAWITEMSTRUCT& item){
        auto dc=item.hDC;RECT r=item.rcItem;HWND h=item.hwndItem;
        if(item.CtlType==ODT_COMBOBOX&&!(item.itemState&ODS_COMBOBOXEDIT)){
            FillRect(dc,&r,field);
            if(item.itemID==UINT(-1))return;
            WCHAR labelText[256]={};
            if(SendMessageW(h,CB_GETLBTEXTLEN,item.itemID,0)>=256||
               SendMessageW(h,CB_GETLBTEXT,item.itemID,reinterpret_cast<LPARAM>(labelText))==CB_ERR)return;
            bool active=item.itemState&ODS_SELECTED;
            InflateRect(&r,-px(4),-px(2));
            if(active){
                COLORREF fill=contrast?request.accent:mix(request.field,request.foreground,8);
                box(dc,r,std::max(0,metric(pvUI_corner)-px(3)),fill,fill);
            }
            if(int(item.itemID)==SendMessageW(h,CB_GETCURSEL,0,0)){
                int cy=(r.top+r.bottom)/2,d=px(3);
                RECT mark={r.left+px(10)-d,cy-d,r.left+px(10)+d,cy+d};
                COLORREF c=active&&contrast?request.onAccent:request.accent;
                box(dc,mark,d,c,c);
            }
            r.left+=px(23);r.right-=px(10);
            write(dc,r,labelText,popup,active&&contrast?request.onAccent:request.foreground);
        }else if(h!=picker)paintControl(dc,h,r,item.itemState&ODS_SELECTED,item.itemState&ODS_FOCUS);
    }
    // Retain the real ComboLBox and its screen-reader and scroll behavior.
    // Only its stock non-client border and rectangular clipping are replaced.
    static LRESULT CALLBACK listProc(HWND h,UINT m,WPARAM a,LPARAM b,UINT_PTR id,DWORD_PTR context){
        auto& self=*reinterpret_cast<PreviewOcrFrame*>(context);
        if(m==WM_NCDESTROY){
            RemoveWindowSubclass(h,listProc,id);self.list=nullptr;
            return DefSubclassProc(h,m,a,b);
        }
        LRESULT result=DefSubclassProc(h,m,a,b);
        if(m==WM_SIZE||m==WM_NCPAINT){
            RECT r{};GetWindowRect(h,&r);OffsetRect(&r,-r.left,-r.top);
            if(m==WM_SIZE)self.listShape.apply(h,r.right,r.bottom,self.metric(pvUI_radius));
            else{
                HDC dc=GetWindowDC(h);
                if(dc){
                    int save=SaveDC(dc);
                    ExcludeClipRect(dc,1,1,r.right-1,r.bottom-1);
                    self.box(dc,r,self.metric(pvUI_radius),self.request.field,self.edge());
                    if(save)RestoreDC(dc,save);
                    ReleaseDC(h,dc);
                }
            }
        }
        return result;
    }
    static LRESULT CALLBACK childProc(HWND h,UINT m,WPARAM a,LPARAM b,UINT_PTR id,DWORD_PTR context){
        auto& self=*reinterpret_cast<PreviewOcrFrame*>(context);
        if(m==WM_NCDESTROY){
            RemoveWindowSubclass(h,childProc,id);
            return DefSubclassProc(h,m,a,b);
        }
        bool custom=h==self.picker||h==self.flat;
        if(custom&&(m==WM_PAINT||m==WM_PRINTCLIENT)){
            PAINTSTRUCT ps{};RECT r{};GetClientRect(h,&r);
            HDC dc=m==WM_PAINT?BeginPaint(h,&ps):reinterpret_cast<HDC>(a);
            if(dc)self.paintControl(dc,h,r,GetCapture()==h,GetFocus()==h);
            if(m==WM_PAINT)EndPaint(h,&ps);
            return 0;
        }
        if(custom&&(m==WM_ERASEBKGND||m==WM_NCPAINT))return 1;
        if(m==WM_MOUSEMOVE&&h!=self.hot&&h!=self.output){
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,h,0};
            if(TrackMouseEvent(&track)){self.hot=h;InvalidateRect(h,nullptr,FALSE);}
        }
        if(m==WM_MOUSELEAVE&&self.hot==h){self.hot=nullptr;InvalidateRect(h,nullptr,FALSE);}
        auto result=DefSubclassProc(h,m,a,b);
        if(m==WM_KILLFOCUS||m==WM_SETFOCUS){
            if(h==self.output)InvalidateRect(self.window,&self.textBox,FALSE);
            else InvalidateRect(h,nullptr,FALSE);
        }
        if(custom&&(m==WM_ENABLE||m==CB_SETCURSEL||m==BM_SETCHECK||m==WM_LBUTTONUP||
                    m==WM_KEYDOWN||m==CB_SHOWDROPDOWN))InvalidateRect(h,nullptr,FALSE);
        return result;
    }
    LRESULT hit(POINT p)const{
        ScreenToClient(window,&p);
        RECT r{};GetClientRect(window,&r);
        int grip=px(6);
        if(!IsZoomed(window)){
            bool left=p.x<grip,right=p.x>=r.right-grip;
            if(p.y<grip)return left?HTTOPLEFT:right?HTTOPRIGHT:HTTOP;
            if(p.y>=r.bottom-grip)return left?HTBOTTOMLEFT:right?HTBOTTOMRIGHT:HTBOTTOM;
            if(left||right)return left?HTLEFT:HTRIGHT;
        }
        return p.y<head?HTCAPTION:HTCLIENT;
    }
    void limits(MINMAXINFO *info)const{
        auto size=minimum();
        MONITORINFO mi{};mi.cbSize=sizeof(mi);
        if(GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&mi)){
            auto r=mi.rcWork;
            info->ptMaxPosition={r.left-mi.rcMonitor.left,r.top-mi.rcMonitor.top};
            info->ptMaxSize={r.right-r.left,r.bottom-r.top};
            size.cx=std::min(size.cx,info->ptMaxSize.x);
            size.cy=std::min(size.cy,info->ptMaxSize.y);
        }
        info->ptMinTrackSize={size.cx,size.cy};
    }
    bool languageChange(int code){
        bool commit=false;
        if(code==CBN_DROPDOWN)previousLanguage=int(SendMessageW(picker,CB_GETCURSEL,0,0));
        else if(code==CBN_SELENDCANCEL&&previousLanguage>=0)
            SendMessageW(picker,CB_SETCURSEL,previousLanguage,0);
        else if(code==CBN_SELENDOK)commit=true;
        else if(code==CBN_SELCHANGE&&!SendMessageW(picker,CB_GETDROPPEDSTATE,0,0))commit=true;
        if(code==CBN_CLOSEUP)previousLanguage=-1;
        InvalidateRect(picker,nullptr,FALSE);
        return commit;
    }
    bool commandKey(const MSG& key){
        if(key.message!=WM_KEYDOWN||(key.wParam!=VK_RETURN&&key.wParam!=VK_ESCAPE))return false;
        if(key.hwnd==picker&&SendMessageW(picker,CB_GETDROPPEDSTATE,0,0)){
            // The combo must see Enter/Esc before the parent dialog does.
            SendMessageW(picker,key.message,key.wParam,key.lParam);return true;
        }
        if(key.lParam&(1L<<30))return true;
        HWND target=key.hwnd;
        if(key.wParam==VK_ESCAPE)target=close;
        else if(target==output||target==picker)target=copy;
        if(target!=flat&&target!=copy&&target!=close&&target!=dismiss&&target!=zoom&&target!=minimize)return false;
        if(IsWindowEnabled(target))SendMessageW(target,BM_CLICK,0,0);
        return true;
    }
    bool frameMessage(UINT msg,WPARAM a,LPARAM b,LRESULT& result){
        result=0;
        switch(msg){
        case WM_NCCALCSIZE:case WM_NCPAINT:return true;
        case WM_NCACTIVATE:case WM_ERASEBKGND:result=TRUE;return true;
        case WM_NCHITTEST:result=hit({short(LOWORD(b)),short(HIWORD(b))});return true;
        case WM_GETMINMAXINFO:limits(reinterpret_cast<MINMAXINFO*>(b));return true;
        case WM_PAINT:{
            PAINTSTRUCT ps{};HDC dc=BeginPaint(window,&ps);paint(dc);EndPaint(window,&ps);return true;
        }
        case WM_PRINTCLIENT:if(a)paint(reinterpret_cast<HDC>(a));return true;
        case WM_SIZE:if(a!=SIZE_MINIMIZED)layout();return true;
        case WM_DPICHANGED:{
            dpi=LOWORD(a);if(font)scale();
            RECT r=*reinterpret_cast<RECT*>(b);
            SetWindowPos(window,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
            layout();return true;
        }
        case WM_CTLCOLORSTATIC:case WM_CTLCOLORLISTBOX:case WM_CTLCOLOREDIT:{
            auto child=reinterpret_cast<HWND>(b);
            bool plain=child==label||child==counts;
            auto dc=reinterpret_cast<HDC>(a);
            SetTextColor(dc,child==counts?dim():request.foreground);
            SetBkColor(dc,plain?request.background:request.field);
            result=reinterpret_cast<LRESULT>(plain?background:field);return true;
        }
        case WM_DRAWITEM:draw(*reinterpret_cast<DRAWITEMSTRUCT*>(b));result=TRUE;return true;
        case WM_COMMAND:
            switch(LOWORD(a)){
            case SC_MINIMIZE:case SC_MAXIMIZE:case SC_CLOSE:{
                int id=LOWORD(a);
                if(id==SC_MAXIMIZE&&IsZoomed(window))id=SC_RESTORE;
                PostMessageW(window,WM_SYSCOMMAND,id,0);return true;
            }
            }
            break;
        }
        return false;
    }
};
