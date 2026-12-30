#pragma once
// User slots also remember the automatic surface and the custom icon tint.
static double contrastRatio(COLORREF x,COLORREF y){
    double a=textLuminance(x)+.05,b=textLuminance(y)+.05;
    return max(a,b)/min(a,b);
}
// Only change the text. An incompatible pair of backgrounds may have no
// common AA text colour. Prioritise the window and leave the warning visible.
static COLORREF repairInk(const Settings *s){
    SurfaceStyle base=surfaceForSide(s,s->side==1);
    COLORREF best=base.fg;
    double score=-1;
    ThemeRoles r=s->theme.side[s->side==1];
    for(int amount=0;amount<=100;amount++)for(int white=0;white<=1;white++){
        COLORREF c=mix(base.fg,white?RGB(255,255,255):0,amount);
        double a=contrastRatio(c,base.bg);
        if(a<4.5)continue;
        COLORREF fill=r.surface?base.fill:automaticSurface(base.bg,c,base.light);
        double b=contrastRatio(c,fill);
        if(b>=4.5)return c;
        if(b>score){best=c;score=b;}
    }
    return best;
}
static struct {int before,after,side,theme,paper,surface;} inkRepair;
static BOOL canRevertInk(void){
    return inkRepair.side&&ui.edit.side==inkRepair.side&&ui.edit.v[THEME]==inkRepair.theme&&
        ui.edit.v[INK]==inkRepair.after&&ui.edit.v[PAPER]==inkRepair.paper&&activeRoles(&ui.edit)->surface==inkRepair.surface;
}
static BOOL needsInkRepair(void){
    return !ui.contrast&&(contrastRatio(ui.bg,ui.fg)<4.5||contrastRatio(ui.fill,ui.fg)<4.5);
}
static void colorSpecimen(HDC d,int x,int y,int w,int h,const COLORREF *p){
    box(d,x,y,w,h,min(6,radiusFor(h)),p[0],mix(p[0],p[1],24));
    textAt(d,x+1,y+1,w-2,h-8,L"Aa",ui.brand,p[1],DT_CENTER);
    box(d,x+7,y+h-8,w-14,4,2,p[2],p[2]);
}
static SavedColors *myColors(void){return ui.edit.colors.slot[ui.edit.side==1];}
static int matchingSlot(void){
    SavedColors *saved=myColors();
    for(int i=0;i<SAVED_COLORS;i++)if(saved[i].name[0]&&saved[i].c[0]==ui.bg&&saved[i].c[1]==ui.fg&&saved[i].c[2]==ui.accent&&
        !memcmp(&saved[i].roles,activeRoles(&ui.edit),sizeof(ThemeRoles)))return i;
    return -1;
}
static BOOL customPalette(void){
    const COLORREF *p=themes[ui.edit.v[THEME]].c[ui.edit.side==1];
    ThemeRoles *r=activeRoles(&ui.edit);
    return p[0]!=ui.bg||p[1]!=ui.fg||p[2]!=ui.accent||r->surface||r->mode||r->tint;
}
static LPCWSTR paletteTitle(void){
    int i=matchingSlot();
    if(customPalette())return i>=0?myColors()[i].name:colorWord(COL_OWN);
    return visibleThemeName(ui.edit.v[THEME],ui.edit.side==1);
}
static void paletteControls(void){
    item(9,COLOR_RESTORE,colorWord(COL_RESET),766,411,210,30,-1);
    for(int i=0;i<3;i++)item(9,ROLE_SURFACE+i,roleWord(i),304,498,216,48,-1);
    item(9,ROLE_FIX,roleWord(RW_FIX),655,411,106,30,-1);
    item(8,ROLE_HEADER,roleWord(RW_HEADER),920,510,56,30,-1);
    item(9,COLOR_NAME,L"",644,624,192,21,-2);
    item(9,COLOR_SAVE,colorWord(COL_SAVE),856,618,120,33,-1);
    for(int i=0;i<SAVED_COLORS;i++){
        item(9,COLOR_USE+i,colorWord(COL_PALETTE),304,659,185,50,-1);
        item(9,COLOR_ERASE+i,colorWord(COL_REMOVE),490,659,30,50,-1);
    }
}
static void paletteLabels(void){
    SetDlgItemTextW(mainWnd,ROLE_HEADER,roleWord(RW_HEADER));
    SetDlgItemTextW(mainWnd,ROLE_FIX,roleWord(canRevertInk()?RW_UNDO:RW_FIX));
    for(int i=0;i<3;i++)SetDlgItemTextW(mainWnd,ROLE_SURFACE+i,roleWord(i));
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
    double window=contrastRatio(ui.bg,ui.fg),card=contrastRatio(ui.fill,ui.fg);
    WCHAR detail[128];
    BOOL alert=needsInkRepair();
    // Truncate to two decimals so a value just under 4.5 never appears to pass.
    StringCchPrintfW(detail,128,L"%s%s  %.2f:1  ·  %.2f:1",alert?L"!  ":L"",
        w<570?L"AA":alert?colorWord(COL_ADJUST):roleWord(RW_AA),
        floor(window*100)/100,floor(card*100)/100);
    if(!currentLanguage)for(WCHAR *p=detail;*p;p++)if(*p==L'.')*p=L',';
    textAt(d,x,411,w-((alert||canRevertInk())?327:215),30,detail,ui.small,alert?ui.activePage:ui.dim,0);
    textAt(d,x,618,w-460,33,colorWord(COL_MINE),ui.heading,ui.fg,0);
    textAt(d,r-455,618,103,33,colorWord(COL_NAME),ui.body,ui.dim,DT_RIGHT);
    editBorder(d,r-342,618,212);
    if(!myColors()[0].name[0])textAt(d,x,653,w,50,colorWord(COL_HINT),ui.body,ui.dim,0);
}
static void drawCustomColor(HDC dc,int id,int w,int h,BOOL over){
    COLORREF color=id==ROLE_SURFACE?ui.fill:id==ROLE_TINT?ui.ink:id==OPT+ACCENT?ui.accent:id==OPT+PAPER?ui.bg:ui.fg;
    buttonBox(dc,0,0,w,h,radiusFor(22),over?ui.hi:ui.fill,over?ui.activePage:ui.edge,FALSE);
    int n=w<165?22:30,x=n+18;
    box(dc,10,(h-n)/2,n,n,radiusFor(16),color,mix(color,ui.fg,22));
    LPCWSTR label=roleButton(id)?roleWord(id-ROLE_SURFACE):T(216+id-OPT-ACCENT);
    textAt(dc,x,3,w-x-21,21,label,w<176?ui.small:ui.body,ui.fg,0);
    WCHAR code[12];StringCchPrintfW(code,12,L"#%02X%02X%02X",GetRValue(color),GetGValue(color),GetBValue(color));
    textAt(dc,x,24,w-x-18,20,id==ROLE_SURFACE&&!activeRoles(&ui.edit)->surface?roleWord(RW_AUTO):code,ui.small,ui.dim,0);
    textAt(dc,w-23,0,19,h,L"\xE70F",ui.symbol,over?ui.activePage:ui.ink,DT_CENTER);
}
static void drawColorAction(HDC d,int id,int w,int h,BOOL over){
    if(id==ROLE_MODE){
        buttonBox(d,0,0,w,h,radiusFor(22),over?ui.hi:ui.fill,over?ui.activePage:ui.edge,FALSE);
        textAt(d,10,3,w-32,21,roleWord(RW_MODE),ui.small,ui.dim,0);
        textAt(d,10,24,w-32,20,roleWord(RW_TEXT+activeRoles(&ui.edit)->mode),ui.body,ui.fg,0);
        textAt(d,w-23,0,19,h,L"\xE70D",ui.symbol,ui.ink,DT_CENTER);
    }else if(id==ROLE_FIX){
        buttonBox(d,0,0,w,h,radiusFor(22),over?ui.hi:ui.bg,ui.activePage,FALSE);
        textAt(d,4,0,w-8,h,roleWord(canRevertInk()?RW_UNDO:RW_FIX),ui.small,ui.activePage,DT_CENTER);
    }else if(id==COLOR_RESTORE){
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
    s->v[PAPER]=slot->c[0];s->v[INK]=slot->c[1];s->v[ACCENT]=slot->c[2];*activeRoles(s)=slot->roles;
}
static BOOL confirmPalette(HWND w,int message,LPCWSTR name){
    WCHAR prompt[256];StringCchPrintfW(prompt,256,colorWord(message),name);
    return !testing&&MessageBoxW(w,prompt,NAME,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;
}
static void colorAction(HWND w,int id){
    if(ui.tab!=9||!saveChanged())return;
    SavedColors *slots=myColors();
    if(id==ROLE_FIX){
        if(ui.contrast)return;
        if(canRevertInk()){ui.edit.v[INK]=inkRepair.before;inkRepair.side=0;}
        else if(needsInkRepair()){
            inkRepair.before=ui.edit.v[INK];inkRepair.side=ui.edit.side;
            inkRepair.paper=ui.edit.v[PAPER];inkRepair.theme=ui.edit.v[THEME];
            inkRepair.surface=activeRoles(&ui.edit)->surface;
            ui.edit.v[INK]=inkRepair.after=(int)repairInk(&ui.edit);
        }else return;
    }else if(id==COLOR_RESTORE){
        inkRepair.side=0;*activeRoles(&ui.edit)=(ThemeRoles){0};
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
        slots[i].c[0]=ui.bg;slots[i].c[1]=ui.fg;slots[i].c[2]=ui.accent;slots[i].roles=*activeRoles(&ui.edit);
    }else if(eraseSlot(id)){
        int i=id-COLOR_ERASE;
        if(!slots[i].name[0]||!confirmPalette(w,COL_DELETE,slots[i].name))return;
        for(;i<SAVED_COLORS-1;i++)slots[i]=slots[i+1];
        ZeroMemory(&slots[i],sizeof(*slots));
    }else if(colorSlot(id)){
        if(!slots[id-COLOR_USE].name[0])return;
        inkRepair.side=0;useColors(&ui.edit,&slots[id-COLOR_USE]);
    }else return;
    if(!applyPrefs(w))ui.edit=cfg;
    else if(id==COLOR_SAVE)SetDlgItemTextW(w,COLOR_NAME,L"");
    styleUI();paletteLabels();moveItems();
}
