#pragma once
// Hierarchy, not visit history. The search page with an empty query is
// already the Settings directory; every root link opens that directory.
static BOOL atSettingsRoot(void);
static int crumbParentPage(int page){
    if(workspacePage(page))return 0;
    if(page==STORAGE_PAGE)return 3;
    if(page==BAR_PAGE)return 1;
    if(page==LOOK_THEMES)return 9;
    if(appearanceChild(page))return 7;
    return page&&!atSettingsRoot()?11:0;
}
static int crumbAt(POINT p){
    for(int i=0;i<ui.crumb.count;i++)if(PtInRect(&ui.crumb.area[i],p))return ui.crumb.page[i];
    return 0;
}
static void crumbHover(HWND w,int hot){
    if(hot==ui.crumb.hot)return;
    int prior=ui.crumb.hot;ui.crumb.hot=hot;
    for(int i=0;i<ui.crumb.count;i++)if(ui.crumb.page[i]==hot||ui.crumb.page[i]==prior)
        InvalidateRect(w,&ui.crumb.area[i],FALSE);
    if(hot){
        TRACKMOUSEEVENT leave={sizeof(leave),TME_LEAVE,w,0};TrackMouseEvent(&leave);
    }
}
static void drawCrumbLine(HDC d,int x,int right,int y,int bottom,HFONT parentFont,HFONT currentFont,BOOL interactive){
    int route[4]={11},last=1;
    if(ui.tab==STORAGE_PAGE)route[last++]=3;
    if(ui.tab==BAR_PAGE)route[last++]=1;
    if(appearanceChild(ui.tab))route[last++]=7;
    if(ui.tab==LOOK_THEMES)route[last++]=9;
    route[last]=ui.tab;
    if(atSettingsRoot()||workspacePage(ui.tab))last=0;
    if(interactive)ui.crumb.count=0;
    int left=u(x),end=u(right);
    if(end-left<u(48))return;
    int saved=SaveDC(d);if(!saved)return;
    IntersectClipRect(d,left,y,end,bottom);SetBkMode(d,TRANSPARENT);
    TEXTMETRICW parent={0},current={0};
    SelectObject(d,parentFont);GetTextMetricsW(d,&parent);
    SelectObject(d,currentFont);GetTextMetricsW(d,&current);
    int ascent=max(parent.tmAscent,current.tmAscent),descent=max(parent.tmDescent,current.tmDescent);
    int baseline=y+(bottom-y-ascent-descent)/2+ascent;
    int gap=last?min(u(26),(end-left)/(4*last)):0,room=end-left-gap*last,total=0;
    int widths[4]={0};LPCWSTR labels[4];
    for(int i=0;i<=last;i++){
        SIZE extent={0};labels[i]=workspacePage(ui.tab)?pages[ui.tab]:i?pages[route[i]]:T(138);
        SelectObject(d,i==last?currentFont:parentFont);
        GetTextExtentPoint32W(d,labels[i],lstrlenW(labels[i]),&extent);
        widths[i]=extent.cx+u(2);total+=widths[i];
    }
    // Keep all levels and independent hit targets even in a narrow title bar.
    if(total>room){
        int lo=1,hi=room;
        while(lo<hi){
            int cap=(lo+hi+1)/2,sum=0;
            for(int i=0;i<=last;i++)sum+=min(widths[i],cap);
            if(sum<=room)lo=cap;else hi=cap-1;
        }
        for(int i=0;i<last;i++){widths[i]=min(widths[i],lo);room-=widths[i];}
        widths[last]=room;
    }
    for(int i=0;i<=last;i++){
        BOOL leaf=i==last,hot=interactive&&!leaf&&ui.crumb.hot==route[i];
        int span=widths[i];
        RECT run={left,baseline-(leaf?current:parent).tmAscent,left+span,bottom};
        SelectObject(d,leaf?currentFont:parentFont);
        COLORREF accent=y==0?ui.activeBar:ui.activePage;
        SetTextColor(d,leaf?activeTitle(y==0):hot?accent:ui.dim);
        DrawTextW(d,labels[i],-1,&run,DT_TOP|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
        if(leaf)break;
        if(interactive){
            ui.crumb.page[i]=route[i];
            ui.crumb.area[i]=(RECT){left-(i?gap/5:0),y,left+span+gap/5,bottom};
            ui.crumb.count=i+1;
            if(hot){
                int line=min(bottom-1,baseline+max(1,u(3)));
                RECT edge={left,line,left+span-1,line+1};
                SetDCBrushColor(d,accent);FillRect(d,&edge,(HBRUSH)GetStockObject(DC_BRUSH));
            }
        }
        left+=span;
        RECT sep={left,y,left+gap,bottom};SelectObject(d,ui.body);SetTextColor(d,ui.dim);
        DrawTextW(d,L"›",1,&sep,DT_VCENTER|DT_SINGLELINE|DT_CENTER|DT_NOPREFIX);
        left+=gap;
    }
    RestoreDC(d,saved);
}
static void drawCrumbs(HDC d,int x,int right){
    drawCrumbLine(d,x,right,u(68),u(95),ui.crumbParent,ui.crumbCurrent,TRUE);
}
