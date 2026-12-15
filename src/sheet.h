#pragma once
// The system menu structure remains the source for labels, accelerators and state.
// A pair of temporary, borderless windows provides the same palette on both levels.
enum {SHEET_OPT,SHEET_TRAY,SHEET_NEXT,SHEET_BELOW,SHEET_FILE};
static void setup(POINT pt);
static void releaseStyle(void);
typedef struct MenuLayer MenuLayer;
typedef struct {
    Entry *entry;HMENU sub;UINT cmd;BOOL disabled,divider;
    int top,height;WCHAR binding[88];
} MenuLine;
typedef struct {
    BOOL done;int picked,level,downLevel,pressed;
    MenuLayer *panels;
} MenuChain;
struct MenuLayer{
    HWND w;HMENU menu;MenuChain *chain;RECT area,screen;
    MenuLine rows[UI_OPTIONS];int count,hot,scroll,visible,pad,width,height,total,step,unit,mode;
    COLORREF paper,ink,line,accent,highlight;HFONT text,small,icon;BOOL own;int pixelRadius;
};
static int sheetPx(MenuLayer *p,int x){return MulDiv(x,p->unit,9600);}
static void sheetDiscard(MenuLayer *p){
    if(p->w)DestroyWindow(p->w);
    if(p->own){DeleteObject(p->small);DeleteObject(p->icon);}
    ZeroMemory(p,sizeof(*p));
}
static BOOL sheetEnabled(MenuLayer *p,int j){
    return j>=0&&j<p->count&&!p->rows[j].divider&&!p->rows[j].disabled;
}
static int sheetNearest(MenuLayer *p,int at,int dir){
    for(int n=0;n<p->count;n++){
        at=(at+dir+p->count)%p->count;
        if(sheetEnabled(p,at))return at;
    }
    return -1;
}
static void sheetPrepare(MenuLayer *p,MenuChain *chain,HMENU menu,int mode,POINT pt,HWND anchor){
    p->chain=chain;p->menu=menu;p->mode=mode;p->hot=-1;
    BOOL opt=mode==SHEET_OPT;
    p->unit=opt?ui.unit:dpi*100;
    BOOL light=opt?ui.edit.side==1:lightMode(&cfg);
    BOOL contrast=!opt&&highContrast();
    p->ink=opt?ui.fg:paletteColor(&cfg,1,light,contrast);
    p->accent=opt?ui.accent:paletteColor(&cfg,2,light,contrast);
    p->paper=opt?ui.fill:mix(paletteColor(&cfg,0,light,contrast),p->ink,3);
    p->line=mix(p->paper,p->ink,light?15:13);
    p->highlight=mix(p->paper,p->accent,light?16:18);
    p->text=opt?ui.label:font;
    if(opt){p->small=ui.small;p->icon=ui.symbol;}
    else{
        p->own=TRUE;
        p->small=appFontPx(sheetPx(p,12),FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);
        p->icon=CreateFontW(-sheetPx(p,11),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe MDL2 Assets");
    }
    MONITORINFO mon={0};mon.cbSize=sizeof(mon);GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mon);
    p->screen=mon.rcWork;
    p->pad=max(3,sheetPx(p,5));p->step=sheetPx(p,opt?32:31);
    p->count=min((int)ARRAYSIZE(p->rows),GetMenuItemCount(menu));
    int widest=sheetPx(p,mode==SHEET_TRAY?240:212);
    HDC d=CreateCompatibleDC(NULL);
    for(int j=0;j<p->count;j++){
        MENUITEMINFOW info={0};info.cbSize=sizeof(info);
        info.fMask=MIIM_DATA|MIIM_SUBMENU|MIIM_ID|MIIM_STATE|MIIM_FTYPE;
        if(!GetMenuItemInfoW(menu,j,TRUE,&info))continue;
        MenuLine *r=&p->rows[j];r->sub=info.hSubMenu;r->cmd=info.wID;
        r->disabled=(info.fState&MFS_DISABLED)!=0;r->divider=(info.fType&MFT_SEPARATOR)!=0;
        r->height=r->divider?max(5,sheetPx(p,9)):p->step;
        r->top=p->total;p->total+=r->height;
        if(opt){if(j<(int)ARRAYSIZE(optionList)&&optionList[j].checked)p->hot=j;continue;}
        if(r->divider)continue;
        r->entry=(Entry*)info.dwItemData;if(!r->entry){r->disabled=TRUE;continue;}
        if(r->entry->id==301)StringCchCopyW(r->binding,88,L"Ctrl + C");
        else if(r->entry->id==302)StringCchCopyW(r->binding,88,L"Ctrl + Shift + C");
        else if((r->entry->id==AL_STAR_ONE||r->entry->id==AL_STAR_MANY)&&mode==SHEET_FILE)StringCchCopyW(r->binding,88,L"F");
        else if(r->entry->id==AL_OCR&&mode==SHEET_FILE)StringCchCopyW(r->binding,88,L"Ctrl + T");
        else if(r->entry->id==112&&mode==SHEET_FILE)StringCchCopyW(r->binding,88,L"Enter");
        else for(int i=0;i<KEY_COUNT;i++)if(r->entry->id==keyCommand[i]&&boundKeys[i])keyDescription(boundKeys[i],r->binding,88);
        SelectObject(d,p->text);
        int line=sheetPx(p,70)+galleryTextWidth(d,menuTitle(r->entry));
        if(r->binding[0]){
            SelectObject(d,p->small);line+=sheetPx(p,10)+galleryTextWidth(d,r->binding);
        }
        widest=max(widest,line);
    }
    DeleteDC(d);
    RECT a={0};if(anchor)GetWindowRect(anchor,&a);
    if(opt)widest=max(a.right-a.left,u(optionWidth));
    int edge=max(4,sheetPx(p,4)),sw=p->screen.right-p->screen.left-2*edge;
    int sh=p->screen.bottom-p->screen.top-2*edge;
    p->width=min(sw,widest);p->height=min(sh,p->total+2*p->pad);
    p->visible=p->height-2*p->pad;
    int x=pt.x,y=pt.y,off=sheetPx(p,3);
    if(mode==SHEET_TRAY){x-=p->width;y-=p->height;}
    if(mode==SHEET_OPT||mode==SHEET_BELOW){
        x=opt?a.right-p->width:a.left;
        int below=p->screen.bottom-a.bottom-edge-off,above=a.top-p->screen.top-edge-off;
        if(max(above,below)>=p->step*5&&p->height>max(above,below)){
            p->height=max(above,below);p->visible=p->height-2*p->pad;
        }
        y=below>=p->height||below>=above?a.bottom+off:a.top-off-p->height;
    }else if(mode==SHEET_NEXT){
        x=pt.x+off;y=pt.y-p->pad;
        if(x+p->width>p->screen.right-edge){
            int left=anchor?a.left:chain->panels[0].area.left;
            x=left-p->width-off;
        }
    }else if(mode==SHEET_FILE){
        if(x+p->width>p->screen.right-edge)x-=p->width;
        if(y+p->height>p->screen.bottom-edge)y-=p->height;
    }
    x=max(p->screen.left+edge,min(x,p->screen.right-edge-p->width));
    y=max(p->screen.top+edge,min(y,p->screen.bottom-edge-p->height));
    if(p->hot>=0)p->scroll=max(0,min(p->total-p->visible,p->rows[p->hot].top-p->visible/2));
    p->area=(RECT){x,y,x+p->width,y+p->height};
}
static void sheetDraw(MenuLayer *p,HDC dc){
    HBRUSH brush=GetStockObject(DC_BRUSH);RECT frame={0,0,p->width,p->height};
    SetDCBrushColor(dc,p->paper);FillRect(dc,&frame,brush);
    if(p->pixelRadius)smoothBoxStep(dc,0,0,p->width,p->height,p->pixelRadius,p->paper,p->line,sheetPx(p,pixelStep));
    else{SetDCBrushColor(dc,p->line);FrameRect(dc,&frame,brush);}
    int saved=SaveDC(dc),pad=p->pad;
    IntersectClipRect(dc,pad,pad,p->width-pad,p->height-pad);
    SetBkMode(dc,TRANSPARENT);
    for(int i=0;i<p->count;i++){
        MenuLine *r=&p->rows[i];
        int y=pad+r->top-p->scroll;
        if(y+r->height<=pad||y>=p->height-pad)continue;
        RECT line={pad,y,p->width-pad,y+r->height};
        if(r->divider){
            RECT sep={sheetPx(p,14),y+r->height/2,p->width-sheetPx(p,14),y+r->height/2+1};
            SetDCBrushColor(dc,p->line);FillRect(dc,&sep,brush);continue;
        }
        BOOL active=i==p->hot&&!r->disabled;
        if(p->mode==SHEET_OPT){
            DRAWITEMSTRUCT item={0};item.hDC=dc;item.rcItem=line;item.itemID=r->cmd;
            item.itemState=active?ODS_SELECTED:0;drawOption(&item);continue;
        }
        Entry *e=r->entry;if(!e)continue;
        if(active){
            COLORREF hi=p->highlight;
            int radius=sheetPx(p,min(10,buttonRadius(&cfg)));
            if(!cfg.raised||highContrast()||!relief(dc,pad,y,p->width-2*pad,r->height,radius,sheetPx(p,pixelStep),hi,hi,FALSE))
                smoothBoxStep(dc,pad,y,p->width-2*pad,r->height,radius,hi,hi,sheetPx(p,pixelStep));
        }
        int icon=sheetPx(p,16);
        LPCWSTR symbol=NULL;
        if(p->mode==SHEET_FILE)switch(e->id){
            case AL_STAR_ONE:case AL_STAR_MANY:symbol=L"\xE734";break;
            case AL_ADD_SET:symbol=L"\xE710";break;
            case AL_REMOVE_SET:symbol=L"\xE738";break;
            case AL_TIMELINE:symbol=L"\xE787";break;
            case AL_EXPORT:symbol=L"\xE792";break;
            case AL_OCR:symbol=L"\xE8D2";break;
            case AL_CLOUD:symbol=L"\xE753";break;
        }
        if(symbol&&p->icon){
            RECT slot={pad+sheetPx(p,8),line.top,pad+sheetPx(p,8)+icon,line.bottom};
            SelectObject(dc,p->icon);SetTextColor(dc,p->ink);
            DrawTextW(dc,symbol,-1,&slot,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
        }else if(!packBlit(dc,roleIndex(menuRole(e)),-1,pad+sheetPx(p,8),y+(r->height-icon)/2,icon,p->ink,r->disabled?112:255)){
        HDC src=CreateCompatibleDC(dc);
        HGDIOBJ old=SelectObject(src,icons[e->image]);
        BLENDFUNCTION blend={AC_SRC_OVER,0,(BYTE)(r->disabled?112:255),AC_SRC_ALPHA};
        AlphaBlend(dc,pad+sheetPx(p,8),y+(r->height-icon)/2,icon,icon,src,0,0,32,32,blend);
        SelectObject(src,old);DeleteDC(src);}
        line.left+=sheetPx(p,35);line.right-=sheetPx(p,10);
        if(r->binding[0]||r->sub){
            SelectObject(dc,r->sub?p->icon:p->small);
            LPCWSTR text=r->sub?L"\xE76C":r->binding;
            SetTextColor(dc,mix(p->paper,p->ink,r->disabled?44:74));
            DrawTextW(dc,text,-1,&line,DT_RIGHT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
            line.right-=galleryTextWidth(dc,text)+sheetPx(p,12);
        }
        SelectObject(dc,p->text);SetTextColor(dc,r->disabled?mix(p->paper,p->ink,47):p->ink);
        DrawTextW(dc,menuTitle(e),-1,&line,DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
    }
    RestoreDC(dc,saved);
    if(p->total>p->visible){
        int y=pad+MulDiv(p->visible,p->scroll,p->total);
        RECT scroll={p->width-4,y,p->width-2,y+MulDiv(p->visible,p->visible,p->total)};
        SetDCBrushColor(dc,mix(p->paper,p->ink,39));FillRect(dc,&scroll,brush);
    }
}

static LRESULT CALLBACK sheetProc(HWND w,UINT m,WPARAM a,LPARAM b){
    MenuLayer *p=(MenuLayer*)GetWindowLongPtrW(w,GWLP_USERDATA);
    if(m==WM_NCCREATE){
        p=(MenuLayer*)((CREATESTRUCTW*)b)->lpCreateParams;p->w=w;
        SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)p);
    }
    if(!p)return DefWindowProcW(w,m,a,b);
    switch(m){
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC target=BeginPaint(w,&ps);
        HDC dc=CreateCompatibleDC(target);HBITMAP bm=CreateCompatibleBitmap(target,p->width,p->height);
        HGDIOBJ old=SelectObject(dc,bm);
        sheetDraw(p,dc);
        BitBlt(target,0,0,p->width,p->height,dc,0,0,SRCCOPY);
        SelectObject(dc,old);DeleteObject(bm);DeleteDC(dc);EndPaint(w,&ps);return 0;
    }
    case WM_ACTIVATE:
        if(LOWORD(a)!=WA_INACTIVE||p!=p->chain->panels)break;
        p->chain->done=TRUE;return 0;
    case WM_CLOSE:case WM_CANCELMODE:case WM_CAPTURECHANGED:
        if(p==p->chain->panels)p->chain->done=TRUE;return 0;
    case WM_NCDESTROY:
        if(p==p->chain->panels)p->chain->done=TRUE;p->w=NULL;SetWindowLongPtrW(w,GWLP_USERDATA,0);break;
    }
    return DefWindowProcW(w,m,a,b);
}
static BOOL sheetCreate(MenuLayer *p,HWND owner,BOOL sub){
    WNDCLASSW wc={0};wc.hInstance=inst;wc.lpszClassName=L"SXL_CommandPopup_1";
    wc.lpfnWndProc=sheetProc;wc.hCursor=LoadCursorW(NULL,IDC_ARROW);wc.style=CS_DROPSHADOW;
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return FALSE;
    HWND w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|(sub?WS_EX_NOACTIVATE:0),
        wc.lpszClassName,NAME,WS_POPUP,p->area.left,p->area.top,p->width,p->height,owner,NULL,inst,p);
    if(!w)return FALSE;
    DWORD border=0xfffffffeu;
    DwmSetWindowAttribute(w,34,&border,sizeof(border));
    int corner=1;DwmSetWindowAttribute(w,33,&corner,sizeof(corner));
    int radius=sheetPx(p,min(12,buttonRadius(p->mode==SHEET_OPT?&ui.edit:&cfg)));
    p->pixelRadius=pixelPopup(w,p->width,p->height,radius,sheetPx(p,pixelStep))?radius:0;
    ShowWindow(w,sub?SW_SHOWNOACTIVATE:SW_SHOW);UpdateWindow(w);
    return TRUE;
}
static void sheetFocus(MenuLayer *p,int n,BOOL reveal){
    if(p->hot==n)return;
    if(p==p->chain->panels&&p[1].w)sheetDiscard(&p[1]);
    p->hot=n;
    if(n>=0&&reveal){
        MenuLine *r=p->rows+n;
        if(r->top<p->scroll)p->scroll=r->top;
        if(r->top+r->height>p->scroll+p->visible)p->scroll=r->top+r->height-p->visible;
    }
    if(p->w)InvalidateRect(p->w,NULL,FALSE);
}
static void sheetChoose(MenuLayer *p,BOOL keyboard){
    int n=p->hot;if(!sheetEnabled(p,n))return;
    MenuLine *r=&p->rows[n];MenuChain *chain=p->chain;
    if(r->sub){
        if(p!=chain->panels)return;
        MenuLayer *child=&p[1];
        if(!child->w){
            POINT pt={p->area.right-sheetPx(p,3),p->area.top+p->pad+r->top-p->scroll};
            sheetPrepare(child,chain,r->sub,SHEET_NEXT,pt,NULL);
            if(!sheetCreate(child,p->w,TRUE)){sheetDiscard(child);return;}
        }
        if(keyboard){chain->level=1;sheetFocus(child,sheetNearest(child,-1,1),TRUE);}
    }else if(r->cmd){chain->picked=r->cmd;chain->done=TRUE;}
}
static int sheetHit(MenuLayer *p,POINT where){
    int y=where.y-p->area.top-p->pad;
    if(y<0||y>=p->visible)return -1;
    y+=p->scroll;
    for(int i=0;i<p->count;i++)if(y>=p->rows[i].top&&y<p->rows[i].top+p->rows[i].height)return i;
    return -1;
}
static void sheetKey(MenuChain *chain,UINT vk){
    MenuLayer *p=chain->panels+chain->level;
    if(vk==VK_ESCAPE||vk==VK_LEFT){
        if(chain->level||chain->panels[1].w){sheetDiscard(chain->panels+1);chain->level=0;}
        else chain->done=TRUE;
    }else if(vk==VK_RETURN||vk==VK_SPACE)sheetChoose(p,TRUE);
    else if(vk==VK_RIGHT&&p->hot>=0&&p->rows[p->hot].sub)sheetChoose(p,TRUE);
    else if(vk==VK_DOWN||vk==VK_UP||vk==VK_HOME||vk==VK_END){
        int step=vk==VK_UP||vk==VK_END?-1:1;
        int at=vk==VK_HOME||vk==VK_END||p->hot<0?(step>0?-1:0):p->hot;
        sheetFocus(p,sheetNearest(p,at,step),TRUE);
    }else if(vk==VK_TAB||vk==VK_MENU)chain->done=TRUE;
}
static UINT trackSheet(HMENU menu,int mode,HWND anchor,HWND owner,POINT pt){
    if(testing||!menu||menuAnchor)return 0;
    MenuLayer layers[2]={0};MenuChain chain={0};chain.panels=layers;chain.pressed=-1;
    MenuLayer *root=layers;
    HWND priorFocus=GetFocus();
    menuAnchor=anchor?anchor:trayWnd;
    if(ui.tips)SendMessageW(ui.tips,TTM_POP,0,0);
    if(anchor)RedrawWindow(anchor,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    sheetPrepare(root,&chain,menu,mode,pt,anchor);
    if(!sheetCreate(root,owner==trayWnd?NULL:owner,FALSE)){
        sheetDiscard(root);menuAnchor=NULL;
        if(anchor)InvalidateRect(anchor,NULL,FALSE);
        return TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|
            (mode==SHEET_TRAY?TPM_RIGHTALIGN|TPM_BOTTOMALIGN:TPM_LEFTALIGN|TPM_TOPALIGN),pt.x,pt.y,owner,NULL);
    }
    SetForegroundWindow(root->w);SetFocus(root->w);SetCapture(root->w);
    MSG msg;
    while(!chain.done&&root->w&&GetCapture()==root->w&&nextMessage(&msg)){
        if(msg.message==WM_QUIT){PostQuitMessage((int)msg.wParam);break;}
        if(chain.done||!root->w){
            if(msg.hwnd&&IsWindow(msg.hwnd))DispatchMessageW(&msg);
            break;
        }
        if(msg.message==EVENT&&msg.hwnd==trayWnd)continue;
        // Recording shortcuts have local meaning while navigating a menu.
        if(recKeyEvent(&msg)){sheetKey(&chain,HIWORD(msg.lParam));continue;}
        if(msg.message==WM_HOTKEY||msg.message==WM_SYSKEYDOWN){
            if(msg.message==WM_HOTKEY)PostMessageW(msg.hwnd,msg.message,msg.wParam,msg.lParam);
            break;
        }
        if(msg.message==WM_KEYDOWN){sheetKey(&chain,(UINT)msg.wParam);continue;}
        if(msg.message>=WM_MOUSEFIRST&&msg.message<=WM_MOUSELAST){
            POINT point=msg.pt;
            int level=layers[1].w&&PtInRect(&layers[1].area,point)?1:PtInRect(&root->area,point)?0:-1;
            BOOL press=msg.message==WM_LBUTTONDOWN||msg.message==WM_RBUTTONDOWN;
            BOOL release=msg.message==WM_LBUTTONUP||msg.message==WM_RBUTTONUP;
            if(level<0){
                if(press||release||msg.message==WM_MBUTTONDOWN)break;
                continue;
            }
            MenuLayer *p=layers+level;
            if(msg.message==WM_MOUSEWHEEL){
                if(p->total>p->visible){
                    int delta=GET_WHEEL_DELTA_WPARAM(msg.wParam)>0?-3:3;
                    p->scroll=max(0,min(p->total-p->visible,p->scroll+delta*p->step));
                    InvalidateRect(p->w,NULL,FALSE);
                }
                continue;
            }
            int n=sheetHit(p,point);if(!sheetEnabled(p,n))n=-1;
            if(n<0&&p==root&&layers[1].w)continue;
            chain.level=level;
            sheetFocus(p,n,FALSE);
            if(press){chain.pressed=n;chain.downLevel=level;}
            if(n>=0&&p->rows[n].sub)sheetChoose(p,FALSE);
            if(release){
                if(n>=0&&chain.pressed==n&&chain.downLevel==level)sheetChoose(p,FALSE);
                chain.pressed=-1;
            }
            continue;
        }
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    if(root->w&&GetCapture()==root->w)ReleaseCapture();
    BOOL restore=GetForegroundWindow()==root->w;
    sheetDiscard(&layers[1]);sheetDiscard(root);menuAnchor=NULL;
    if(anchor&&IsWindow(anchor)){
        if(restore&&IsWindow(mainWnd))SetForegroundWindow(mainWnd);
        if(restore&&priorFocus&&IsWindow(priorFocus))SetFocus(priorFocus);
        if(ui.hover==GetDlgCtrlID(anchor))ui.hover=0;
        InvalidateRect(anchor,NULL,FALSE);
    }
    return (UINT)chain.picked;
}
static int alMenu(Entry *items,int n,POINT point){
    if(testing||!al||!n)return 0;
    HMENU menu=CreatePopupMenu();if(!menu)return 0;
    AlWorker *session=al->w;
    InterlockedIncrement(&session->refs);
    for(int i=0;i<n;i++)AppendMenuW(menu,items[i].id?MF_OWNERDRAW:MF_SEPARATOR,items[i].id,(LPCWSTR)&items[i]);
    setup(point);
    int cmd=(int)trackSheet(menu,SHEET_FILE,mainWnd,trayWnd,point);
    releaseStyle();DestroyMenu(menu);
    if(!al||al->w!=session)cmd=0;
    alRelease(session);return cmd;
}
