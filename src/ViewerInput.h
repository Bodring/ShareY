// Member functions of view::Viewer. This window never owns the gallery's
// selection and never changes the album when it advances through the files.
    void repaint(){if(hwnd)InvalidateRect(hwnd,nullptr,FALSE);}
    void message(LPCWSTR value){
        notice=value;
        if(hwnd){KillTimer(hwnd,1);if(value)SetTimer(hwnd,1,2000,nullptr);}
        repaint();
    }
    void decode(){
        jobs.cancel();a.reset();b.reset();diff={};
        failed=computing=writing=false;loading=true;
        panX=panY=wheel=0;hot=pressed=focused=NONE;message(nullptr);
        Request r;r.first=path();
        if(pair)r.second=path(true);
        pending=jobs.submit(std::move(r));repaint();
    }
    void compute(){
        if(!ready()||!pair)return;
        jobs.cancel();pending=0;writing=false;diff={};computing=diffMode;
        message(nullptr);
        if(computing){
            Request r;r.task=Task::Compare;r.a=a;r.b=b;r.threshold=threshold;
            pending=jobs.submit(std::move(r));
        }
        repaint();
    }
    void accept(){
        Result r;if(!jobs.take(pending,r))return;
        pending=0;
        if(r.task==Task::Decode){
            loading=false;failed=r.error||!r.a||(pair&&!r.b);
            if(!failed){a=std::move(r.a);b=std::move(r.b);if(diffMode)compute();}
        }else if(r.task==Task::Compare){
            computing=false;diff=r.error?Diff{}:std::move(r.diff);
        }else{
            writing=false;
            message(r.error==VIEW_CHANGED?ocrLabel(currentLanguage,OCR_CHANGED):
                r.error?gl(r.task==Task::Edit?GL_UNAVAILABLE:GL_COPY_FAIL):
                r.task==Task::Edit?nullptr:gl(GL_COPIED));
        }
        repaint();
    }
    void changeThreshold(int value){
        value=std::clamp(value,0,64);
        if(value==threshold)return;
        threshold=value;compute();
    }
    void requestOutput(bool annotate){
        if(annotate?(pair||writing||!ready()):!canCopy())return;
        Request r;r.task=annotate?Task::Edit:Task::Copy;r.a=pair?diff.map:a;
        r.sequence=GetClipboardSequenceNumber();writing=true;message(gl(GL_PREPARING));
        pending=jobs.submit(std::move(r));repaint();
    }
    void step(int delta){
        if(pair)return;
        int next=int(index)+delta;
        if(next<0||next>=int(files.size()))return;
        index=next;decode();
    }
    void reveal(bool open){
        if(!alSafeFile(path())||alKind(path())!=1)throw VIEW_FAILED;
        if(open){
            if(INT_PTR(ShellExecuteW(hwnd,L"open",path(),nullptr,nullptr,SW_SHOWNORMAL))<=32)throw VIEW_FAILED;
        }else{
            auto file=ILCreateFromPathW(path());if(!file)throw VIEW_FAILED;
            HRESULT hr=SHOpenFolderAndSelectItems(file,0,nullptr,0);ILFree(file);check(hr);
        }
    }
    void zoom(bool value){
        actual=value;panX=panY=0;repaint();
    }
    void action(Button id){
        if(id==BACK||id==NEXT){step(id==BACK?-1:1);return;}
        if(id==PIN&&!pair){
            if(SetWindowPos(hwnd,pinned?HWND_NOTOPMOST:HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE))
                pinned=!pinned;
            repaint();return;
        }
        if(!ready())return;
        try{
            switch(id){
                case SWAP:
                    if(pair){reverse=!reverse;std::swap(a,b);compute();}
                    break;
                case DIFF_MODE:case SLIDER:
                    if(pair&&diffMode!=(id==DIFF_MODE)){diffMode=id==DIFF_MODE;compute();hot=NONE;}
                    break;
                case FIT:zoom(compactFit?!actual:false);break;
                case ONE:zoom(true);break;
                case COPY:case EDIT:requestOutput(id==EDIT);break;
                case FOLDER:case EXTERNAL:if(!pair)reveal(id==EXTERNAL);break;
                case OCR:if(!pair)showText(request.style,language,path());break;
                default:break;
            }
        }catch(...){message(gl(GL_UNAVAILABLE));}
        repaint();
    }
    Button hit(POINT pt)const{
        for(int i=1;i<BUTTON_COUNT;i++)if(bounds[i].enabled&&PtInRect(&bounds[i].r,pt))return Button(i);
        if(!ready()||!PtInRect(&canvas,pt))return NONE;
        if(pair&&!diffMode&&!actual&&PtInRect(&imageArea,pt))return DIVIDER;
        return actual?PAN:NONE;
    }
    void move(POINT p){
        if(pressed==DIVIDER){
            RECT port{};
            if(IntersectRect(&port,&canvas,&imageArea)&&width(port)>0)
                split=std::clamp(MulDiv(p.x-port.left,1000,width(port)),0,1000);
        }else if(pressed==LIMIT&&width(slider)>0)
            changeThreshold(MulDiv(p.x-slider.left,64,width(slider)));
        else if(pressed==PAN){
            panX+=p.x-origin.x;panY+=p.y-origin.y;origin=p;clampPan();
        }
        repaint();
    }
    void cycle(bool back){
        for(int k=0;k<BUTTON_COUNT;k++){
            int n=(int(focused)+(back?BUTTON_COUNT-1:1))%BUTTON_COUNT;
            focused=Button(n);
            if(bounds[n].enabled&&n!=DIVIDER&&n!=PAN)break;
        }
        repaint();
    }
    void key(WPARAM k,LPARAM l){
        bool shift=GetKeyState(VK_SHIFT)<0,ctrl=GetKeyState(VK_CONTROL)<0;
        if(k==VK_ESCAPE){DestroyWindow(hwnd);return;}
        if(k==VK_TAB){cycle(shift);return;}
        if(k==VK_LEFT||k==VK_RIGHT||k==VK_HOME||k==VK_END){
            int delta=k==VK_LEFT?-1:k==VK_RIGHT?1:k==VK_HOME?-10000:10000;
            if(pair){
                if(diffMode)changeThreshold(threshold+delta*(shift?4:1));
                else split=std::clamp(split+delta*(shift?100:10),0,1000);
            }else if(k==VK_HOME||k==VK_END)step(int(k==VK_HOME?0:files.size()-1)-int(index));
            else step(delta);
            repaint();return;
        }
        if(k==VK_UP||k==VK_DOWN){
            int delta=k==VK_UP?1:-1;
            if(pair&&diffMode)changeThreshold(threshold+delta);
            else if(actual){panY+=delta*px(64);clampPan();repaint();}
            return;
        }
        if(l&(1L<<30))return;
        if((k==VK_RETURN||k==VK_SPACE)&&focused!=NONE){
            if(bounds[focused].enabled)action(focused);return;
        }
        if(k=='C'&&ctrl)action(COPY);
        else if(k=='E'&&ctrl)action(EDIT);
        else if(k=='T'&&ctrl)action(OCR);
        else if(k=='O'&&ctrl)action(EXTERNAL);
        else if(k=='P'&&!pair)action(PIN);
        else if(k=='R'&&!pair)action(FOLDER);
        else if(k=='D'&&pair)action(diffMode?SLIDER:DIFF_MODE);
        else if(k=='S'&&pair&&!ctrl)action(SWAP);
        else if(k=='0'&&pair&&!ctrl){split=500;repaint();}
        else if(k=='0'||k=='1'||k==VK_SPACE)zoom(k==VK_SPACE?!actual:k=='1');
    }
    void draw(){
        PAINTSTRUCT ps{};HDC target=BeginPaint(hwnd,&ps);RECT r{};GetClientRect(hwnd,&r);
        HDC dc=CreateCompatibleDC(target);auto bitmap=CreateCompatibleBitmap(target,width(r),height(r));
        auto old=dc&&bitmap?SelectObject(dc,bitmap):nullptr;
        if(old){
            paint(dc,width(r),height(r));BitBlt(target,0,0,width(r),height(r),dc,0,0,SRCCOPY);
            SelectObject(dc,old);
        }else solid(target,r,bg);
        if(bitmap)DeleteObject(bitmap);if(dc)DeleteDC(dc);
        EndPaint(hwnd,&ps);
    }
    LRESULT event(UINT m,WPARAM w,LPARAM l){
        POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};
        switch(m){
        case WM_GETMINMAXINFO:{
            auto *info=reinterpret_cast<MINMAXINFO*>(l);
            info->ptMinTrackSize={px(pair?680:440),px(340)};return 0;
        }
        case WM_DPICHANGED:{
            fonts(HIWORD(w));auto r=*reinterpret_cast<RECT*>(l);
            SetWindowPos(hwnd,nullptr,r.left,r.top,width(r),height(r),SWP_NOACTIVATE|SWP_NOZORDER);repaint();return 0;
        }
        case WM_SIZE:repaint();return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:draw();return 0;
        case WM_KEYDOWN:key(w,l);return 0;
        case WM_MOUSEWHEEL:case WM_MOUSEHWHEEL:{
            wheel+=GET_WHEEL_DELTA_WPARAM(w);int n=wheel/WHEEL_DELTA;wheel%=WHEEL_DELTA;
            if(!n)return 0;
            if(GET_KEYSTATE_WPARAM(w)&MK_CONTROL)zoom(n>0);
            else if(actual){
                if(m==WM_MOUSEHWHEEL||(GET_KEYSTATE_WPARAM(w)&MK_SHIFT))panX+=px(m==WM_MOUSEHWHEEL?-60:60)*n;
                else panY+=px(60)*n;
                clampPan();repaint();
            }else if(pair&&diffMode)changeThreshold(threshold+n);
            else if(!pair)step(n>0?-1:1);
            return 0;
        }
        case WM_MOUSELEAVE:hot=NONE;repaint();return 0;
        case WM_MOUSEMOVE:{
            if(pressed==DIVIDER||pressed==LIMIT||pressed==PAN){move(p);return 0;}
            auto id=hit(p);
            if(id!=hot){hot=id;repaint();}
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,hwnd,0};TrackMouseEvent(&track);return 0;
        }
        case WM_SETCURSOR:
            if(LOWORD(l)==HTCLIENT){
                POINT at{};GetCursorPos(&at);ScreenToClient(hwnd,&at);auto id=hit(at);
                SetCursor(LoadCursorW(nullptr,id==DIVIDER||id==LIMIT?IDC_SIZEWE:id==PAN?IDC_SIZEALL:id?IDC_HAND:IDC_ARROW));return TRUE;
            }
            break;
        case WM_LBUTTONDBLCLK:
            if(PtInRect(&canvas,p)){
                if(pair&&!diffMode){split=500;repaint();}else zoom(!actual);
            }
            return 0;
        case WM_LBUTTONDOWN:
            focused=NONE;origin=p;pressed=hit(p);
            if(pressed){SetCapture(hwnd);move(p);}else repaint();
            return 0;
        case WM_LBUTTONUP:{
            auto id=pressed;
            if(id==DIVIDER||id==LIMIT||id==PAN)move(p);
            pressed=NONE;if(GetCapture()==hwnd)ReleaseCapture();
            if(id!=NONE&&id==hit(p))action(id);return 0;
        }
        case WM_CAPTURECHANGED:pressed=NONE;repaint();return 0;
        case WM_TIMER:if(w==1)message(nullptr);return 0;
        case VIEW_DONE:accept();return 0;
        case WM_DESTROY:jobs.cancel();KillTimer(hwnd,1);PostQuitMessage(0);return 0;
        case WM_NCDESTROY:{
            HWND self=hwnd;hwnd=nullptr;SetWindowLongPtrW(self,GWLP_USERDATA,0);return DefWindowProcW(self,m,w,l);
        }
        }
        return DefWindowProcW(hwnd,m,w,l);
    }
    static LRESULT CALLBACK proc(HWND hwnd,UINT m,WPARAM w,LPARAM l){
        auto self=reinterpret_cast<Viewer*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
        if(m==WM_NCCREATE){
            self=static_cast<Viewer*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            self->hwnd=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(self));
        }
        if(!self)return DefWindowProcW(hwnd,m,w,l);
        try{return self->event(m,w,l);}catch(...){PostMessageW(hwnd,WM_CLOSE,0,0);return 0;}
    }
