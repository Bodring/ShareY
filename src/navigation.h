// A single group of controls stays alive in either rail width. Coordinates
// below are logical; the icon provider receives physical pixels.
static LPCWSTR foldLabel(void){
    static const LPCWSTR labels[2][LANG_COUNT]={
        {L"Свернуть панель",L"Collapse sidebar",L"Seitenleiste einklappen",
         L"Contraer barra lateral",L"Réduire le panneau latéral",L"收起侧边栏"},
        {L"Развернуть панель",L"Expand sidebar",L"Seitenleiste ausklappen",
         L"Expandir barra lateral",L"Développer le panneau latéral",L"展开侧边栏"}
    };
    static const LPCWSTR customize[]={L"Настроить панель",L"Customize sidebar",L"Seitenleiste anpassen",
        L"Personalizar barra lateral",L"Personnaliser le panneau",L"自定义侧边栏"};
    if(ui.workspace.autoCompact)return customize[currentLanguage];
    return labels[ui.rail==78][currentLanguage];
}
static void navTips(BOOL init){
    HWND button=GetDlgItem(mainWnd,SIDEBAR_FOLD);
    SetWindowTextW(button,foldLabel());
    if(!ui.tips)return;
    static WCHAR foldText[100];
    StringCchPrintfW(foldText,ARRAYSIZE(foldText),L"%s  ·  Ctrl + B  ·  Ctrl + Shift + B",foldLabel());
    // Compatible with the common-controls version shipped without a v6 manifest.
    TOOLINFOW info={0};info.cbSize=TTTOOLINFOW_V2_SIZE;info.hwnd=mainWnd;
    info.uFlags=TTF_IDISHWND|TTF_SUBCLASS;
    info.uId=(UINT_PTR)button;
    info.lpszText=foldText;
    SendMessageW(ui.tips,init?TTM_ADDTOOLW:TTM_UPDATETIPTEXTW,0,(LPARAM)&info);
    for(int i=0;i<ui.n;i++){
        Item *p=&ui.items[i];
        if(p->tab!=-2)continue;
        info.uId=(UINT_PTR)p->w;
        LPCWSTR label=NULL;
        if(ui.rail==78)label=p->msg?T(p->msg):NULL;
        if((ui.rail==78)&&p->id>=PAGE+10&&p->id<=PAGE+11)label=ST(p->id-PAGE-10);
        if((ui.rail==78)&&p->id==PAGE+12)label=ST(26);
        if((ui.rail==78)&&p->id==PAGE+13)label=aboutText(0);
        else if(p->id>=101&&p->id<=103)label=T(96+p->id-101);
        if(!init)SendMessageW(ui.tips,TTM_DELTOOLW,0,(LPARAM)&info);
        if(!label)continue;
        info.lpszText=(LPWSTR)label;
        SendMessageW(ui.tips,TTM_ADDTOOLW,0,(LPARAM)&info);
    }
}
static LPCWSTR railIcon(int id){
    static const LPCWSTR key[8]={
        L"sharey/recent",L"sharey/region",L"sharey/hdr",L"sharey/after-capture",
        L"common/shortcuts",L"common/folder-settings",L"sharey/format",L"common/appearance"
    };
    static const LPCWSTR action[4]={L"sharey/capture",L"sharey/record",L"sharey/eyedropper",L"common/open-folder"};
    if(id==PAGE+12)return L"common/settings";
    if(id==PAGE+13)return L"common/info";
    if(id==PAGE+10)return L"sharey/record";
    if(id>=PAGE&&id<=PAGE+7)return key[id-PAGE];
    if(id>=101&&id<=104)return action[id-101];
    return NULL;
}
static BOOL titleInBar(void){
    return !ui.edit.v[SHOW_LOGO]&&!ui.edit.v[SHOW_TITLE];
}
static int railTop(void){return ui.edit.v[HEAD_HEIGHT]+12;}
static int railPage(int page){return page==STORAGE_PAGE?3:page==BAR_PAGE?1:appearanceChild(page)?7:page;}
static int railIndex(int page){
    for(int i=0;i<RAIL_COUNT;i++)if(ui.edit.rail.order[i]==railPage(page))return i;
    return 0;
}
static int railNext(int page,int direction){
    int i=railIndex(page);
    do{i=(i+direction+RAIL_COUNT)%RAIL_COUNT;}while(ui.edit.rail.hidden&(1<<ui.edit.rail.order[i]));
    return ui.edit.rail.order[i];
}
static int railHeight(void){return ui.edit.rail.density==1?30:ui.edit.rail.density==2?44:36;}
static int railStart(void){return railTop()+(ui.rail==78?174:200);}
static int railGroupBreak(void){
    if(ui.rail==78||ui.edit.rail.hidden||memcmp(ui.edit.rail.order,railDefault,sizeof(railDefault)))return 0;
    return ui.ch-65-railStart()>=railHeight()*(RAIL_COUNT-1)+32?32:0;
}
static int railSlots(void){return max(1,(ui.ch-62-railStart()-railGroupBreak())/railHeight());}
static int railRow(int page){
    int row=0;
    for(int i=1;i<RAIL_COUNT;i++){
        int p=ui.edit.rail.order[i];
        if(ui.edit.rail.hidden&(1<<p))continue;
        if(p==page)return row;
        row++;
    }
    return page<0?row:-1;
}
static void railReveal(int page){
    int row=railRow(railPage(page));
    if(row>=0)ui.railScroll=max(row-railSlots()+1,min(row,ui.railScroll));
}
static int markerFor(int page){
    if(!page)return railTop();
    if(workspacePage(page))return railTop()+42+36*(page-CAPTURE_PAGE);
    int row=railRow(railPage(page))-ui.railScroll;
    return row<0||row>=railSlots()?-100:railStart()+row*railHeight()+(row>=6?railGroupBreak():0);
}
static HWND railFocus(int page){
    if(page==11)return GetDlgItem(mainWnd,800);
    if(workspacePage(page))return GetDlgItem(mainWnd,101+page-CAPTURE_PAGE);
    return GetDlgItem(mainWnd,markerFor(page)<0?SIDEBAR_FOLD:PAGE+railPage(page));
}
static void railTabOrder(void){
    HWND prior=GetDlgItem(mainWnd,103);
    for(int i=1;i<RAIL_COUNT;i++){
        HWND b=GetDlgItem(mainWnd,PAGE+ui.edit.rail.order[i]);
        SetWindowPos(b,prior,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
        prior=b;
    }
}
static int railButtonY(int id){
    if(id==104)return ui.ch-48;
    if(id>=101&&id<=103)return railTop()+42+(id-101)*36;
    return markerFor(id-PAGE);
}
static void railControls(void){
    item(-3,SIDEBAR_FOLD,foldLabel(),10,4,32,31,-1);
    item(-3,NAVBACK,T(109),47,4,31,31,-1);
    item(-3,NAVFORWARD,T(110),80,4,31,31,-1);
    const int ico[]={11,1,2,15,8,7,11,16};
    item(-2,PAGE,T(73),10,0,220,36,ico[0]);
    item(-2,101,T(58),10,0,220,36,0);
    item(-2,102,T(59),10,0,220,36,4);
    item(-2,103,T(18),10,0,220,36,6);
    item(-2,PAGE+12,ST(26),10,0,220,36,9);
    for(int i=1;i<=6;i++)item(-2,PAGE+i,pages[i],10,0,220,36,ico[i]);
    item(-2,PAGE+10,ST(0),10,0,220,36,4);
    item(-2,PAGE+7,pages[7],10,0,220,36,ico[7]);
    item(-2,PAGE+11,ST(1),10,0,220,36,-1);
    item(-2,PAGE+13,aboutText(0),10,0,220,36,-1);
    item(-2,104,T(60),10,0,220,36,7);
}
static void railLayout(void){
    int autoCompact=ui.workspace.autoCompact;
    SYWorkspaceLayout plan=ui.workspace=syWorkspaceLayout(ui.cw,240,ui.edit.v[SIDEBAR_SLIM],0);
    BOOL resized=ui.rail!=plan.sidebar;
    ui.rail=plan.sidebar;
    if(resized||autoCompact!=plan.autoCompact){navTips(FALSE);railReveal(ui.tab);}
    ui.railScroll=min(ui.railScroll,max(0,railRow(-1)-railSlots()));
    int cap=workspacePage(ui.tab)?848:692;
    int gutter=ui.tab?max(plan.inset,(ui.cw-ui.rail-cap)/2):plan.inset;
    ui.left=ui.rail+gutter;ui.right=ui.cw-gutter;
    int target=markerFor(ui.tab);
    if(target!=ui.to){
        KillTimer(mainWnd,SLIDE);
        ui.from=ui.to=ui.marker=target;
    }
}
static void railChrome(HDC d){
    BOOL slim=(ui.rail==78);
    int margin=slim?13:20;
    drawRect(d,margin,railTop()+162,ui.rail-2*margin,1,ui.line);
    if(!slim){
        int gap=railGroupBreak();
        for(int i=0;i<(gap?2:1);i++){
            LPCWSTR label=gap?workspaceWord(i?WS_APPEARANCE:WS_CORE):T(138);
            WCHAR group[70];StringCchCopyW(group,70,label);CharUpperBuffW(group,lstrlenW(group));
            int pos=i?railStart()+6*railHeight()+5:railTop()+170;
            int previous=SetTextCharacterExtra(d,u(1));
            textAt(d,24,pos,ui.rail-42,24,group,ui.labelSmall?ui.labelSmall:ui.small,ui.dim,0);
            SetTextCharacterExtra(d,previous);
        }
    }
    drawRect(d,margin,ui.ch-60,ui.rail-2*margin,1,ui.line);
    if(ui.marker>=0)box(d,slim?6:5,ui.marker+((ui.tab&&!workspacePage(ui.tab)?railHeight():36)-20)/2,3,20,2,ui.activeRail,ui.activeRail);
    int count=railRow(-1),slots=railSlots();
    if(count>slots){
        int span=slots*railHeight();
        drawRect(d,ui.rail-5,railStart()+span*ui.railScroll/count,3,span*slots/count,ui.dim);
    }
    if(ui.tab&&!workspacePage(ui.tab)&&(ui.modified||ui.saved)){
        if(ui.ch-96<railStart()+railGroupBreak()+min(slots,count)*railHeight()){
            if(!slim)textAt(d,ui.rail-48,railTop()+170,28,24,ui.modified?L"…":L"\xE73E",ui.modified?ui.small:ui.symbol,ui.modified?ui.dim:ui.accent,DT_CENTER);
        }else if(slim)textAt(d,0,ui.ch-96,ui.rail-1,25,ui.modified?L"…":L"\xE73E",ui.modified?ui.small:ui.symbol,ui.modified?ui.dim:ui.accent,DT_CENTER);
        else textAt(d,20,ui.ch-96,ui.rail-40,25,ui.modified?T(139):T(140),ui.small,ui.modified?ui.dim:ui.accent,0);
    }
}
static void drawRailButton(HDC dc,HWND c,int id,int img,int h,LPCWSTR title,BOOL hover,double heat){
    BOOL slim=(ui.rail==78),selected=workspacePage(ui.tab)?id==101+ui.tab-CAPTURE_PAGE:id==PAGE+railPage(ui.tab);
    int w=slim?36:220,curve=radiusFor(h);
    COLORREF ink=selected?ui.activeRail:ui.fg;
    if(c==menuAnchor)buttonBox(dc,0,0,w,h,curve,mix(ui.side,ui.accent,19),mix(ui.side,ui.accent,31),TRUE);
    else if(heat>0||selected){
        COLORREF fill=selected?mix(ui.side,ui.accent,13):slideMix(ui.side,ui.hi,heat);
        buttonBox(dc,0,0,w,h,curve,fill,fill,selected);
    }
    int size=16,x=slim?10:14,y=(h-size)/2;
    LPCWSTR key=railIcon(id);
    COLORREF iconInk=ip.mode==7?(selected?ui.activeRail:hover?ui.ink:ui.dim):ui.ink;
    if(id==PAGE+11){
        textAt(dc,x,0,size,h,L"\xE721",ui.symbol,iconInk,DT_CENTER);
        title=displayOnly(ui.edit.v[HEAD_FACE])?ST(32):ST(1);
    }
    if(id==PAGE+13&&!packDraw(dc,key,u(x),u(y),u(size),iconInk))textAt(dc,x,0,size,h,L"\xE946",ui.symbol,iconInk,DT_CENTER);
    if(img>=0&&(!key||!packDraw(dc,key,u(x),u(y),u(size),iconInk)))sizedGlyph(dc,img,x,y,size);
    if(slim){
        if(id==PAGE+4&&keyConflicts())box(dc,w-8,4,5,5,3,ui.accent,ui.accent);
        return;
    }
    int end=w-10;
    if(id==PAGE+11){
        LPCWSTR binding=ui.tab==0&&al?L"Ctrl+Shift+F":L"Ctrl+F";
        int width=alLabelWidth(dc,ui.number,binding)+4;
        if(alLabelWidth(dc,ui.label,title)+width+42<=end){
            textAt(dc,end-width,0,width,h,binding,ui.number,ui.dim,DT_RIGHT);end-=width+4;
        }
    }
    if(id==101||id==102){
        end=w-28;
        if(!packDraw(dc,L"common/submenu",u(w-23),u((h-12)/2),u(12),ui.dim))
            textAt(dc,w-29,0,24,h,L"\xE76C",ui.symbol,ui.dim,DT_CENTER);
    }
    if(id==103&&boundKeys[5]){
        WCHAR hint[96];keyDescription(boundKeys[5],hint,96);
        HFONT old=SelectObject(dc,ui.number);SIZE size={0};
        GetTextExtentPoint32W(dc,hint,lstrlenW(hint),&size);SelectObject(dc,old);
        int width=min(100,logical(size.cx)+3);
        textAt(dc,end-width,0,width,h,hint,ui.number,ui.dim,DT_RIGHT);
        end-=width+8;
    }
    if(id==PAGE+4&&keyConflicts()){
        end=w-30;textAt(dc,end,0,24,h,L"!",ui.heading,ui.accent,DT_CENTER);
    }
    labelAt(dc,43,0,end-43,h,title,selected&&ui.edit.v[ACCENT_TITLES]?ui.activeRail:ink,0);
}
static void drawNavButton(HDC dc,int id,int w,int h,BOOL hover,BOOL enabled){
    COLORREF ink=enabled?ui.ink:mix(ui.header,ui.fg,32);
    if(hover&&enabled)buttonBox(dc,1,1,w-2,h-2,5,ui.hi,ui.hi,FALSE);
    if(id==SIDEBAR_FOLD){
        int x=(w-16)/2,y=(h-14)/2;
        COLORREF inside=hover?ui.hi:ui.header;
        glyphBox(dc,x,y,16,14,3,inside,ink);
        drawRect(dc,x+5,y+1,1,12,ink);
    }else{
        textAt(dc,0,0,w,h,id==NAVBACK?L"\xE72B":L"\xE72A",ui.symbol,ink,DT_CENTER);
    }
}
