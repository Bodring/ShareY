#pragma once
// The built-in theme samples, user palettes and picker use the same three
// colour roles. The small specimen shows the actual text against its paper.
static void colorSpecimen(HDC d,int x,int y,int w,int h,const COLORREF *p){
    box(d,x,y,w,h,min(6,radiusFor(h)),p[0],mix(p[0],p[1],24));
    textAt(d,x+1,y+1,w-2,h-8,L"Aa",ui.brand,p[1],DT_CENTER);
    box(d,x+7,y+h-8,w-14,4,2,p[2],p[2]);
}
static SavedColors *myColors(void){return ui.edit.colors.slot[ui.edit.side==1];}
static int matchingSlot(void){
    SavedColors *saved=myColors();
    for(int i=0;i<SAVED_COLORS;i++)if(saved[i].name[0]&&saved[i].c[0]==ui.bg&&saved[i].c[1]==ui.fg&&saved[i].c[2]==ui.accent)return i;
    return -1;
}
static BOOL customPalette(void){
    const COLORREF *p=themes[ui.edit.v[THEME]].c[ui.edit.side==1];
    return p[0]!=ui.bg||p[1]!=ui.fg||p[2]!=ui.accent;
}
static LPCWSTR paletteTitle(void){
    int i=matchingSlot();
    if(customPalette())return i>=0?myColors()[i].name:colorWord(COL_OWN);
    return visibleThemeName(ui.edit.v[THEME],ui.edit.side==1);
}
static void paletteControls(void){
    item(9,COLOR_RESTORE,colorWord(COL_RESET),766,411,210,30,-1);
    item(9,COLOR_NAME,L"",644,615,192,21,-2);
    item(9,COLOR_SAVE,colorWord(COL_SAVE),856,609,120,33,-1);
    for(int i=0;i<SAVED_COLORS;i++){
        item(9,COLOR_USE+i,colorWord(COL_PALETTE),304,653,185,50,-1);
        item(9,COLOR_ERASE+i,colorWord(COL_REMOVE),490,653,30,50,-1);
    }
}
static void paletteLabels(void){
    SetDlgItemTextW(mainWnd,COLOR_RESTORE,colorWord(COL_RESET));
    SetDlgItemTextW(mainWnd,COLOR_SAVE,colorWord(COL_SAVE));
    SavedColors *saved=myColors();
    for(int i=0;i<SAVED_COLORS;i++){
        SetDlgItemTextW(mainWnd,COLOR_USE+i,saved[i].name);
        WCHAR title[96];StringCchPrintfW(title,96,L"%s %s",colorWord(COL_REMOVE),saved[i].name);
        SetDlgItemTextW(mainWnd,COLOR_ERASE+i,title);
    }
}
static void userColorRow(HDC d,int x,int r){
    int w=r-x;
    textAt(d,x,411,158,30,colorWord(COL_OWN),ui.heading,ui.fg,0);
    double a=textLuminance(ui.bg)+.05,b=textLuminance(ui.fg)+.05;
    double ratio=max(a,b)/min(a,b);
    WCHAR detail[84];
    StringCchPrintfW(detail,84,L"%s  %.1f:1",colorWord(ratio<4.5?COL_ADJUST:COL_RATIO),ratio);
    if(!currentLanguage)for(WCHAR *p=detail;*p;p++)if(*p==L'.')*p=L',';
    textAt(d,x+165,411,w-381,30,detail,ui.small,ratio<4.5?ui.activePage:ui.dim,0);
    textAt(d,x,609,w-460,33,colorWord(COL_MINE),ui.heading,ui.fg,0);
    textAt(d,r-455,609,103,33,colorWord(COL_NAME),ui.body,ui.dim,DT_RIGHT);
    editBorder(d,r-342,609,212);
    if(!myColors()[0].name[0])textAt(d,x,653,w,50,colorWord(COL_HINT),ui.body,ui.dim,0);
}
static void drawCustomColor(HDC dc,int id,int w,int h,BOOL over){
    COLORREF color=id==OPT+ACCENT?ui.accent:id==OPT+PAPER?ui.bg:ui.fg;
    buttonBox(dc,0,0,w,h,radiusFor(22),over?ui.hi:ui.fill,over?ui.activePage:ui.edge,FALSE);
    box(dc,12,10,34,34,radiusFor(16),color,mix(color,ui.fg,22));
    textAt(dc,58,5,w-82,22,T(216+id-OPT-ACCENT),ui.body,ui.fg,0);
    WCHAR code[10];StringCchPrintfW(code,10,L"#%02X%02X%02X",GetRValue(color),GetGValue(color),GetBValue(color));
    textAt(dc,58,26,w-82,21,code,ui.small,ui.dim,0);
    textAt(dc,w-30,0,22,h,L"\xE70F",ui.symbol,over?ui.activePage:ui.dim,DT_CENTER);
}
static void drawColorAction(HDC d,int id,int w,int h,BOOL over){
    if(id==COLOR_RESTORE){
        if(over)buttonBox(d,0,0,w,h,radiusFor(22),ui.fill,ui.edge,FALSE);
        textAt(d,4,0,w-10,h,colorWord(COL_RESET),ui.small,ui.activePage,DT_RIGHT);
    }else if(id==COLOR_SAVE){
        buttonBox(d,0,0,w,h,radiusFor(h),mix(ui.fill,ui.accent,over?19:10),over?ui.activePage:ui.edge,FALSE);
        textAt(d,4,0,w-8,h,colorWord(COL_SAVE),ui.body,ui.fg,DT_CENTER);
    }else if(eraseSlot(id)){
        if(over)box(d,1,(h-28)/2,28,28,radiusFor(20),ui.hi,ui.edge);
        textAt(d,0,0,w,h,L"\xE8BB",ui.symbol,over?ui.fg:ui.dim,DT_CENTER);
    }else{
        int i=id-COLOR_USE;SavedColors *slot=myColors()+i;
        BOOL selected=matchingSlot()==i;
        buttonBox(d,0,0,w,h,radiusFor(20),over?ui.hi:ui.fill,selected?ui.activePage:over?ui.dim:ui.edge,selected);
        colorSpecimen(d,8,7,46,36,slot->c);
        textAt(d,63,0,w-69,h,slot->name,ui.body,ui.fg,0);
    }
}
static void useColors(Settings *s,const SavedColors *slot){
    s->v[PAPER]=slot->c[0];s->v[INK]=slot->c[1];s->v[ACCENT]=slot->c[2];
}
static BOOL confirmPalette(HWND w,int message,LPCWSTR name){
    WCHAR prompt[256];StringCchPrintfW(prompt,256,colorWord(message),name);
    return !testing&&MessageBoxW(w,prompt,NAME,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;
}
static void colorAction(HWND w,int id){
    if(ui.tab!=9||!saveChanged())return;
    SavedColors *slots=myColors();
    if(id==COLOR_RESTORE){
        ui.edit.v[PAPER]=ui.edit.v[INK]=ui.edit.v[ACCENT]=16777216;
    }else if(id==COLOR_SAVE){
        WCHAR name[COLOR_NAME_LEN];GetDlgItemTextW(w,COLOR_NAME,name,ARRAYSIZE(name));cleanProfileName(name);
        int i=0;
        while(i<SAVED_COLORS&&slots[i].name[0]&&lstrcmpiW(name,slots[i].name))i++;
        if(i==SAVED_COLORS){report(w,colorWord(COL_FULL));return;}
        if(slots[i].name[0]&&!confirmPalette(w,COL_REPLACE,name))return;
        if(!name[0]){
            for(int n=1;n<=SAVED_COLORS;n++){
                StringCchPrintfW(name,ARRAYSIZE(name),L"%s %d",colorWord(COL_PALETTE),n);
                int j=0;while(j<i&&lstrcmpiW(name,slots[j].name))j++;
                if(j==i)break;
            }
        }
        StringCchCopyW(slots[i].name,COLOR_NAME_LEN,name);
        slots[i].c[0]=ui.bg;slots[i].c[1]=ui.fg;slots[i].c[2]=ui.accent;
    }else if(eraseSlot(id)){
        int i=id-COLOR_ERASE;
        if(!slots[i].name[0]||!confirmPalette(w,COL_DELETE,slots[i].name))return;
        for(;i<SAVED_COLORS-1;i++)slots[i]=slots[i+1];
        ZeroMemory(&slots[i],sizeof(*slots));
    }else if(colorSlot(id)){
        if(!slots[id-COLOR_USE].name[0])return;
        useColors(&ui.edit,&slots[id-COLOR_USE]);
    }else return;
    if(!applyPrefs(w))ui.edit=cfg;
    else if(id==COLOR_SAVE)SetDlgItemTextW(w,COLOR_NAME,L"");
    styleUI();paletteLabels();moveItems();
}
