#pragma once
// Only the UI thread touches HWNDs. The worker owns the OCR operation until
// join. Closing the window signals cancellation before releasing the state.
struct SystemClipboard {
    bool open(HWND owner){return OpenClipboard(owner);}
    DWORD sequence(){return GetClipboardSequenceNumber();}
    bool put(HGLOBAL data){return EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,data);}
    void close(){CloseClipboard();}
};
template<class Clipboard=SystemClipboard>
static int copyText(HWND owner,const std::wstring& text,const DWORD *expected,Clipboard clipboard={}){
    if(text.empty())return OCR_EMPTY;
    SIZE_T bytes=(text.size()+1)*sizeof(WCHAR);
    HGLOBAL data=GlobalAlloc(GMEM_MOVEABLE,bytes);
    if(!data)return OCR_BUSY;
    void *buffer=GlobalLock(data);
    if(!buffer){GlobalFree(data);return OCR_BUSY;}
    CopyMemory(buffer,text.c_str(),bytes);GlobalUnlock(data);
    int status=OCR_BUSY;
    for(int i=0;i<6;i++){
        if(!clipboard.open(owner)){Sleep(10);continue;}
        if(expected&&clipboard.sequence()!=*expected)status=OCR_CHANGED;
        else if(clipboard.put(data)){status=0;data=nullptr;}
        clipboard.close();break;
    }
    if(data)GlobalFree(data);
    return status;
}

struct OcrChoice { std::wstring tag,name; };
static int languageChoices(LPCWSTR preferred,std::vector<OcrChoice>& choices){
    auto ocr=factory<OcrStatics>(L"Windows.Media.Ocr.OcrEngine",iidOcrStatics);
    ComPtr<Languages> available;check(ocr->languages(&available));
    UINT32 count=0;check(available->size(&count));
    int best=0,rank=0;
    for(UINT32 i=0;i<count;i++){
        ComPtr<IInspectable> item;check(available->at(i,&item));
        auto language=query<SystemLanguage>(item.Get(),iidSystemLanguage);
        String tag,name;
        check(language->tag(&tag.value));check(language->nativeName(&name.value));
        choices.push_back({WindowsGetStringRawBuffer(tag.value,nullptr),WindowsGetStringRawBuffer(name.value,nullptr)});
        auto &current=choices.back().tag;
        int match=!_wcsicmp(current.c_str(),preferred)?2:
            (!_wcsicmp(current.substr(0,current.find(L'-')).c_str(),preferred)?1:0);
        if(match>rank){rank=match;best=static_cast<int>(i);}
    }
    return best;
}

struct OcrDialog {
    const OcrRequest& request;
    const std::vector<BYTE>* snapshot=nullptr;
    std::vector<OcrChoice> choices;
    HWND window{},label{},picker{},output{},flat{},counts{},copy{},close{};
    HFONT font{};
    HBRUSH background{},field{},accent{};
    UINT dpi=96;
    std::thread job;
    std::atomic_bool cancel{false},ready{false};
    std::wstring text,visible,selectedTag;
    bool single=false;
    int error=0;

    explicit OcrDialog(const OcrRequest& data):request(data){}
    ~OcrDialog(){
        cancel=true;
        if(job.joinable())job.join();
        if(font)DeleteObject(font);
        if(background)DeleteObject(background);
        if(field)DeleteObject(field);
        if(accent)DeleteObject(accent);
    }
    LPCWSTR word(unsigned id)const{return ocrLabel(request.language,id);}
    int px(int logical)const{return MulDiv(logical,dpi,96);}
    HWND control(LPCWSTR type,LPCWSTR title,DWORD style,int id){
        HWND child=CreateWindowExW(0,type,title,WS_CHILD|WS_VISIBLE|style,0,0,0,0,window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        if(!child)throw E_FAIL;
        return child;
    }
    void layout(){
        if(!close)return;
        RECT r;GetClientRect(window,&r);
        int pad=px(16),width=r.right-2*pad,bottom=r.bottom-pad-px(34);
        MoveWindow(label,pad,pad,px(140),px(30),TRUE);
        MoveWindow(picker,pad+px(144),pad,width-px(144),px(280),TRUE);
        MoveWindow(output,pad,px(60),width,std::max(1,bottom-px(115)),TRUE);
        MoveWindow(counts,pad,bottom-px(49),width-px(188),px(34),TRUE);
        MoveWindow(flat,r.right-pad-px(178),bottom-px(49),px(178),px(34),TRUE);
        MoveWindow(close,r.right-pad-px(120),bottom,px(120),px(34),TRUE);
        MoveWindow(copy,r.right-pad-px(344),bottom,px(214),px(34),TRUE);
    }
    void scale(){
        HFONT next=CreateFontW(-px(15),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        if(!next)return;
        for(HWND child:{label,picker,output,flat,counts,copy,close})SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(next),TRUE);
        if(font)DeleteObject(font);
        font=next;
    }
    void display(){
        bool available=!error&&!text.empty();
        visible=available?(single?ocrSingleLine(text):text):L"";
        available=available&&!visible.empty();
        SetWindowTextW(copy,word(OCR_COPY));
        EnableWindow(copy,available);EnableWindow(flat,available);
        ShowWindow(counts,available?SW_SHOWNOACTIVATE:SW_HIDE);
        SetWindowTextW(output,available?visible.c_str():word(error?error:OCR_EMPTY));
        WCHAR line[140]={};
        if(available){
            OcrStats info=ocrStats(visible,selectedTag);
            swprintf_s(line,140,L"%u %s    ·    %u %s",info.characters,ocrInfo(request.language,OC_CHARACTERS),
                info.words,ocrInfo(request.language,OC_WORDS));
        }
        SetWindowTextW(counts,line);InvalidateRect(flat,nullptr,FALSE);
    }
    void start(){
        if(job.joinable())return;
        auto index=SendMessageW(picker,CB_GETCURSEL,0,0);
        if(index<0||static_cast<size_t>(index)>=choices.size())return;
        EnableWindow(copy,FALSE);EnableWindow(flat,FALSE);EnableWindow(picker,FALSE);
        SetWindowTextW(counts,L"");ShowWindow(counts,SW_HIDE);visible.clear();error=0;
        selectedTag=choices[index].tag;
        SetWindowTextW(copy,word(OCR_COPY));SetWindowTextW(output,word(OCR_READING));
        text.clear();ready=false;
        if(!SetTimer(window,1,30,nullptr)){SetWindowTextW(output,word(OCR_FAILED));EnableWindow(picker,TRUE);return;}
        job=std::thread([this]{
            stop=&cancel;
            if(SUCCEEDED(RoInitialize(RO_INIT_MULTITHREADED))){
                if(snapshot){
                    try{
                        ComPtr<IStream> stream;stream.Attach(SHCreateMemStream(snapshot->data(),UINT(snapshot->size())));
                        if(!stream)throw E_OUTOFMEMORY;
                        deadline=GetTickCount64()+60000;
                        Recognizer ocr;ocr.prepare(selectedTag.c_str(),false);
                        error=process(AlRequest{},ocr,selectedTag.c_str(),&text,stream.Get())==AL_MATCH?0:OCR_FAILED;
                    }catch(decltype(OCR_EMPTY) code){error=code;}catch(...){error=OCR_FAILED;}
                }else error=recognizeFile(request.path,selectedTag.c_str(),false,text);
                RoUninitialize();
            }else error=OCR_FAILED;
            ready=true;
        });
    }
    void create(int chosen){
        dpi=GetDpiForWindow(window);
        label=control(L"STATIC",word(OCR_LANGUAGE),SS_CENTERIMAGE,10);
        picker=control(L"COMBOBOX",L"",WS_TABSTOP|WS_VSCROLL|CBS_DROPDOWNLIST,11);
        output=control(L"EDIT",L"",WS_TABSTOP|WS_VSCROLL|WS_BORDER|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,12);
        SendMessageW(output,EM_SETLIMITTEXT,4*1024*1024,0);
        counts=control(L"STATIC",L"",SS_CENTERIMAGE,14);
        flat=control(L"BUTTON",ocrInfo(request.language,OC_FLAT),WS_TABSTOP|BS_OWNERDRAW,13);
        copy=control(L"BUTTON",word(OCR_COPY),WS_TABSTOP|BS_OWNERDRAW,IDOK);
        close=control(L"BUTTON",word(OCR_CLOSE),WS_TABSTOP|BS_OWNERDRAW,IDCANCEL);
        scale();layout();
        for(auto& choice:choices)
            if(SendMessageW(picker,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(choice.name.c_str()))<0)throw E_FAIL;
        if(choices.empty()){
            EnableWindow(picker,FALSE);error=OCR_UNAVAILABLE;display();return;
        }
        SendMessageW(picker,CB_SETCURSEL,chosen,0);
        start();
    }
    void draw(const DRAWITEMSTRUCT& item){
        bool primary=(item.hwndItem==copy||(item.hwndItem==flat&&single))&&!(item.itemState&ODS_DISABLED);
        auto dc=item.hDC;
        RECT r=item.rcItem;
        FillRect(dc,&r,primary?accent:field);
        auto faded=[&](BYTE x,BYTE y){return (unsigned(x)*55+unsigned(y)*45)/100;};
        COLORREF fg=request.foreground,bg=request.field;
        if(item.itemState&ODS_DISABLED)fg=RGB(faded(GetRValue(fg),GetRValue(bg)),faded(GetGValue(fg),GetGValue(bg)),faded(GetBValue(fg),GetBValue(bg)));
        SetTextColor(dc,primary?request.onAccent:fg);
        SetBkMode(dc,TRANSPARENT);
        WCHAR title[80];GetWindowTextW(item.hwndItem,title,80);
        if(item.hwndItem==flat&&single)swprintf_s(title,80,L"✓   %s",ocrInfo(request.language,OC_FLAT));
        HGDIOBJ old=SelectObject(dc,font);
        if(item.itemState&ODS_SELECTED)OffsetRect(&r,0,px(1));
        DrawTextW(dc,title,-1,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
        SelectObject(dc,old);
        if(item.itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);}
    }
    LRESULT message(UINT msg,WPARAM a,LPARAM b){
        switch(msg){
        case WM_GETMINMAXINFO:
            reinterpret_cast<MINMAXINFO*>(b)->ptMinTrackSize={px(490),px(322)};return 0;
        case WM_DPICHANGED:{
            dpi=LOWORD(a);scale();
            RECT r=*reinterpret_cast<RECT*>(b);
            SetWindowPos(window,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);return 0;
        }
        case WM_SIZE:if(a!=SIZE_MINIMIZED)layout();return 0;
        case WM_ERASEBKGND:{
            RECT r;GetClientRect(window,&r);FillRect(reinterpret_cast<HDC>(a),&r,background);return 1;
        }
        case WM_CTLCOLORSTATIC:case WM_CTLCOLORLISTBOX:{
            bool plain=reinterpret_cast<HWND>(b)==label||reinterpret_cast<HWND>(b)==counts;
            SetTextColor(reinterpret_cast<HDC>(a),request.foreground);
            SetBkColor(reinterpret_cast<HDC>(a),plain?request.background:request.field);
            return reinterpret_cast<LRESULT>(plain?background:field);
        }
        case WM_DRAWITEM:draw(*reinterpret_cast<DRAWITEMSTRUCT*>(b));return TRUE;
        case WM_TIMER:
            if(ready&&job.joinable()){
                KillTimer(window,1);job.join();
                display();EnableWindow(picker,TRUE);
            }
            return 0;
        case WM_COMMAND:
            if(LOWORD(a)==IDCANCEL){DestroyWindow(window);return 0;}
            if(LOWORD(a)==11&&HIWORD(a)==CBN_SELCHANGE)start();
            if(LOWORD(a)==13&&IsWindowEnabled(flat)&&!job.joinable()){
                single=!single;display();return 0;
            }
            if(LOWORD(a)==IDOK&&IsWindowEnabled(copy)&&!job.joinable()){
                int status=copyText(window,visible,nullptr);
                if(status)MessageBoxW(window,word(status),L"ShareY",MB_ICONWARNING);
                else SetWindowTextW(copy,word(OCR_COPIED));
            }
            return 0;
        case WM_DESTROY:cancel=true;PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(window,msg,a,b);
    }
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b){
        auto *dialog=reinterpret_cast<OcrDialog*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            dialog=static_cast<OcrDialog*>(reinterpret_cast<CREATESTRUCTW*>(b)->lpCreateParams);
            dialog->window=w;
            SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(dialog));
        }
        if(!dialog)return DefWindowProcW(w,msg,a,b);
        try{return dialog->message(msg,a,b);}
        catch(...){PostMessageW(w,WM_CLOSE,0,0);return 0;}
    }
};

static int showOcr(const OcrRequest& request,LPCWSTR preferred,const std::vector<BYTE> *snapshot=nullptr){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    OcrDialog dialog(request);dialog.snapshot=snapshot;
    try{
        int selected=languageChoices(preferred,dialog.choices);
        dialog.background=CreateSolidBrush(request.background);
        dialog.field=CreateSolidBrush(request.field);
        dialog.accent=CreateSolidBrush(request.accent);
        if(!dialog.background||!dialog.field||!dialog.accent)throw E_FAIL;
        WNDCLASSW cls{};
        cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=OcrDialog::proc;
        cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.lpszClassName=L"ShareY.Ocr";
        if(!RegisterClassW(&cls))throw E_FAIL;
        std::wstring title=std::wstring(L"ShareY  ·  ")+dialog.word(OCR_TITLE);
        if(!snapshot)title+=std::wstring(L"  —  ")+PathFindFileNameW(request.path);
        POINT p{};GetCursorPos(&p);
        MONITORINFO info{};info.cbSize=sizeof(info);
        if(!GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&info))throw E_FAIL;
        auto work=info.rcWork;
        if(!CreateWindowExW(snapshot?WS_EX_TOPMOST:0,cls.lpszClassName,title.c_str(),WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
            work.left,work.top,490,265,nullptr,nullptr,cls.hInstance,&dialog))throw E_FAIL;
        dialog.create(selected);
        int w=std::min<int>(work.right-work.left,dialog.px(650)),h=std::min<int>(work.bottom-work.top,dialog.px(460));
        MoveWindow(dialog.window,(work.left+work.right-w)/2,(work.top+work.bottom-h)/2,w,h,FALSE);
        ShowWindow(dialog.window,SW_SHOW);
        SetFocus(dialog.output);
        MSG m;
        while(GetMessageW(&m,nullptr,0,0)>0){
            if(m.message==WM_KEYDOWN&&m.wParam=='A'&&m.hwnd==dialog.output&&(GetKeyState(VK_CONTROL)&0x8000)){
                SendMessageW(dialog.output,EM_SETSEL,0,-1);continue;
            }
            if(!IsDialogMessageW(dialog.window,&m)){TranslateMessage(&m);DispatchMessageW(&m);}
        }
        return 0;
    }catch(...){
        if(dialog.window)DestroyWindow(dialog.window);
        MessageBoxW(nullptr,dialog.word(OCR_FAILED),L"ShareY",MB_ICONWARNING);
        return OCR_FAILED;
    }
}
