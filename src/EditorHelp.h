#pragma once
typedef struct {LPCWSTR key,label;} EditorShortcut;
static int editorShortcuts(EditorShortcut rows[32]){
    int n=0;
    BOOL scroll=shot.ctl&&shot.ctl->cmd==SCROLL_REGION;
    if(!scroll){
        int ids[]={1,4,8,9,10,18,19};
        LPCWSTR keys[]={L"S",L"V",L"A",L"P",L"T",L"E",L"B"};
        for(unsigned i=0;i<ARRAYSIZE(keys);i++)rows[n++]=(EditorShortcut){keys[i],barLabel(ids[i])};
    }
    if(!inProject()){
        rows[n++]=(EditorShortcut){L"M",editorBarWord(EH_KEY_GRID)};
        rows[n++]=(EditorShortcut){L"H",editorBarWord(EH_PANEL)};
        if(previousFrameAvailable())rows[n++]=(EditorShortcut){L"R",editorWord(EW_REPEAT)};
    }
    rows[n++]=(EditorShortcut){L"← ↑ ↓ →",editorBarWord(EH_MOVE)};
    rows[n++]=(EditorShortcut){L"Ctrl / Shift + →",editorBarWord(EH_FRAME_MOVE)};
    if(!scroll){
        rows[n++]=(EditorShortcut){L"Shift + →",editorBarWord(EH_SELECTED)};
        rows[n++]=(EditorShortcut){L"Ctrl + Z / Y",editorBarWord(EH_HISTORY)};
        rows[n++]=(EditorShortcut){L"Ctrl + [ / ]",editorBarWord(EH_ORDER)};
        rows[n++]=(EditorShortcut){L"Ctrl + L",editorBarWord(EH_LOCK)};
        rows[n++]=(EditorShortcut){L"Ctrl + ± / 0",editorBarWord(EH_ZOOM)};
        rows[n++]=(EditorShortcut){L"Alt + 1 … 8",editorBarWord(EH_DIMENSIONS)};
        if(!renderSource)rows[n++]=(EditorShortcut){L"Ctrl + S",editorWord(EW_PROJECT)};
        if(inProject())rows[n++]=(EditorShortcut){L"Ctrl + E",editorWord(EW_EXPORT)};
    }
    if(rulerAllowed())rows[n++]=(EditorShortcut){L"U",editorBarWord(EH_RULER)};
    if(scanSupported()){
        rows[n++]=(EditorShortcut){L"Ctrl + T",editorBarWord(EH_SCAN)};
        if(canReadArea())rows[n++]=(EditorShortcut){L"Space",editorBarWord(EH_TEXT)};
        rows[n++]=(EditorShortcut){L"Ctrl+Shift+Q",editorBarWord(EH_QR_TITLE)};
        rows[n++]=(EditorShortcut){L"Ctrl+Shift+B",editorBarWord(EH_PRIVACY)};
    }
    rows[n++]=(EditorShortcut){L"F6",editorBarWord(EH_HELP)};
    rows[n++]=(EditorShortcut){L"Enter",inProject()?editorWord(EW_EXPORT):editorBarWord(EH_DONE)};
    rows[n++]=(EditorShortcut){L"Esc / F1",editorBarWord(EH_BACK)};
    return n;
}
static void editorShowHelp(HWND w,BOOL show){
    footer.help=show;footer.down=footer.focus=footer.hot=0;
    if(show){
        EditorBand b={0};editorBounds(&b);
        RECT r=b.bounds;
        int width=min(r.right-r.left-ebDip(24),ebDip(840));
        int height=min(r.bottom-r.top-ebDip(24),ebDip(488));
        if(width<ebDip(260)||height<ebDip(180)){footer.help=FALSE;return;}
        int x=(r.left+r.right-width)/2,y=(r.top+r.bottom-height)/2;
        footer.panel=(RECT){x,y,x+width,y+height};
        hoverBar(w,0);assistMove(w,ed.mouse,FALSE,FALSE);
    }else{
        barRedraw(w,footer.panel);SetRectEmpty(&footer.panel);editorBarUpdate(w);
    }
    barRedraw(w,footer.band.area);barRedraw(w,footer.panel);
}
static void paintEditorHelp(HDC dc){
    if(!footer.help||!RectVisible(dc,&footer.panel))return;
    int saved=SaveDC(dc);
    EditorShortcut keys[32];int n=editorShortcuts(keys);
    RECT r=footer.panel;
    COLORREF bg=ebSurface(),fg=shot.ink,accent=readableAccent(shot.accent,bg);
    barBox(dc,r,ebDip(13),bg,mix(bg,fg,28));
    InflateRect(&r,-ebDip(18),-ebDip(12));
    RECT title=r;title.bottom=title.top+ebDip(32);
    ebText(dc,title,editorBarWord(EH_KEYS),fg,footer.heading,0);
    ebText(dc,title,L"F1   /   ?     ·     Esc",accent,footer.body,DT_RIGHT);
    r.top=title.bottom+ebDip(7);
    int cols=r.right-r.left>=ebDip(552)?2:1,rows=(n+cols-1)/cols;
    int step=min(ebDip(35),(r.bottom-r.top)/rows);
    int gap=ebDip(17),width=(r.right-r.left+gap)/cols;
    for(int i=0;i<n;i++){
        int x=r.left+width*(i/rows),y=r.top+(i%rows)*step;
        int split=x+min(ebDip(112),width*40/100);
        RECT cell={x,y,x+width-gap,y+step};
        if(!(i%2))barBox(dc,cell,ebDip(5),mix(bg,fg,6),mix(bg,fg,6));
        // A lone capital and a mixed-case description have different optical centres.
        ebText(dc,(RECT){x+ebDip(7),y,split,y+step},keys[i].key,accent,footer.body,0);
        ebText(dc,(RECT){split,y,cell.right-ebDip(4),y+step},keys[i].label,fg,footer.body,0);
    }
    RestoreDC(dc,saved);
}
static int editorBarHit(POINT p){
    if(!PtInRect(&footer.band.area,p))return 0;
    for(int i=1;i<EB_COUNT;i++)if(PtInRect(&footer.band.keys[i],p))return i;
    return footer.band.plain?0:EB_COUNT;
}
static void editorBarAction(HWND w,int id){
    if(!editorButtonEnabled(id)||!editorUnobstructed())return;
    footer.hot=footer.down=footer.focus=0;barRedraw(w,footer.band.area);
    switch(id){
        case EB_UNDO:case EB_REDO:undoMark(w,id==EB_REDO);break;
        case EB_DONE:if(inProject())saveDocument(w,TRUE);else if(shot.review)dragDoneMode(FALSE);break;
        case EB_OCR:scanStart(w,SCAN_REVIEW);break;
        case EB_QR:scanStart(w,SCAN_QR);break;
        case EB_REDACT:scanStart(w,SCAN_REDACT);break;
        case EB_PROJECT:saveDocument(w,FALSE);break;
        case EB_MEASURE:rulerBegin(w);break;
        case EB_HELP:editorShowHelp(w,TRUE);break;
    }
}
static BOOL editorBarMouse(HWND w,UINT m,POINT p){
    if(footer.swallow){if(m==WM_LBUTTONUP)footer.swallow=FALSE;return TRUE;}
    if(footer.help){
        if(m==WM_LBUTTONDOWN){footer.swallow=TRUE;editorShowHelp(w,FALSE);}
        return TRUE;
    }
    int hit=editorBarHit(p);
    if(!editorUnobstructed()||lb.drag||(!shot.review&&shot.down))hit=0;
    if(m==WM_LBUTTONDOWN)footer.focus=0;
    int hot=hit<EB_COUNT?hit:0;
    if(hot!=footer.hot){footer.hot=hot;barRedraw(w,footer.band.area);}
    if(m==WM_LBUTTONDOWN&&hit)footer.down=hit;
    if(m==WM_LBUTTONUP&&footer.down){
        int previous=footer.down;footer.down=0;
        if(previous==hit&&hit<EB_COUNT)editorBarAction(w,hit);
        return TRUE;
    }
    if(!hit&&!footer.down)return FALSE;
    if(m!=WM_MOUSEMOVE)barRedraw(w,footer.band.area);
    if(!IsRectEmpty(&assist.loupe)||shot.pointerKnown)assistMove(w,p,FALSE,FALSE);
    hoverBar(w,0);
    return TRUE;
}
static BOOL editorBarKey(HWND w,UINT m,WPARAM key,LPARAM flags){
    BOOL down=m==WM_KEYDOWN;
    BOOL help=(down&&key==VK_F1)||(m==WM_CHAR&&key=='?');
    if(footer.help){
        if((help||(down&&key==VK_ESCAPE))&&!(flags&(1L<<30)))editorShowHelp(w,FALSE);
        return TRUE;
    }
    if(!editorUnobstructed()||(shot.down&&!shot.review))return FALSE;
    if(help){
        if(!(flags&(1L<<30)))editorShowHelp(w,TRUE);
        return TRUE;
    }
    if(!down)return FALSE;
    if(GetKeyState(VK_CONTROL)<0&&GetKeyState(VK_MENU)>=0&&scanSupported()){
        BOOL shift=GetKeyState(VK_SHIFT)<0;
        int id=shift?(key=='Q'?EB_QR:key=='B'?EB_REDACT:0):(key=='T'?EB_OCR:0);
        if(id){
            if(!(flags&(1L<<30)))editorBarAction(w,id);
            return TRUE;
        }
    }
    if(key=='U'&&rulerAllowed()&&GetKeyState(VK_CONTROL)>=0&&GetKeyState(VK_MENU)>=0){
        if(!(flags&(1L<<30)))rulerBegin(w);
        return TRUE;
    }
    if((key==VK_F6||(key==VK_TAB&&footer.focus))&&!footer.band.plain&&!IsRectEmpty(&footer.band.area)){
        int d=GetKeyState(VK_SHIFT)<0?-1:1;
        for(int k=0;k<EB_COUNT;k++){
            footer.focus=(footer.focus+EB_COUNT+d)%EB_COUNT;
            if(!footer.focus||(!IsRectEmpty(&footer.band.keys[footer.focus])&&editorButtonEnabled(footer.focus)))break;
        }
        barRedraw(w,footer.band.area);return TRUE;
    }
    if(footer.focus){
        int id=footer.focus;footer.focus=0;barRedraw(w,footer.band.area);
        if(key==VK_ESCAPE)return TRUE;
        if(key==VK_RETURN||key==VK_SPACE){
            if(!(flags&(1L<<30)))editorBarAction(w,id);return TRUE;
        }
    }
    if(key==VK_SPACE&&spaceReadsArea()&&GetKeyState(VK_CONTROL)>=0&&GetKeyState(VK_MENU)>=0&&!footer.hot){
        if(!(flags&(1L<<30))){
            if(ed.n)scanStart(w,SCAN_TEXT);
            else dragDoneMode(TRUE);
        }
        return TRUE;
    }
    return FALSE;
}
