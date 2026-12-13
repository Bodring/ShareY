#pragma once
// Pairs are explicit RGB values. Only the picked value is persisted, just
// like a manual colour. Existing profiles and exported themes need no changes.
static const struct {
    COLORREF dark,light;
    LPCWSTR name[LANG_COUNT];
} accentChoices[]={
    {RGB(255,137,128),RGB(205,61,56),{L"Коралл",L"Coral",L"Koralle",L"Coral",L"Corail",L"珊瑚红"}},
    {RGB(255,178,96),RGB(189,87,12),{L"Мандарин",L"Tangerine",L"Mandarine",L"Mandarina",L"Mandarine",L"橘色"}},
    {RGB(248,213,103),RGB(157,112,5),{L"Янтарь",L"Amber",L"Bernstein",L"Ámbar",L"Ambre",L"琥珀色"}},
    {RGB(149,221,144),RGB(38,135,70),{L"Зелень",L"Leaf",L"Blattgrün",L"Hoja",L"Feuille",L"叶绿"}},
    {RGB(85,218,197),RGB(1,126,118),{L"Бирюза",L"Teal",L"Türkis",L"Turquesa",L"Turquoise",L"青绿"}},
    {RGB(116,184,255),RGB(31,106,211),{L"Лазурь",L"Azure",L"Azur",L"Azul",L"Azur",L"天蓝"}},
    {RGB(182,151,255),RGB(117,78,203),{L"Сирень",L"Lilac",L"Flieder",L"Lila",L"Lilas",L"丁香紫"}},
    {RGB(255,148,198),RGB(194,54,126),{L"Роза",L"Rose",L"Rosa",L"Rosa",L"Rose",L"玫瑰红"}}
};
enum { ACCENT_FIRST=880, ACCENT_AUTO=ACCENT_FIRST+ARRAYSIZE(accentChoices) };
static LPCWSTR accentLabel(void){
    static const LPCWSTR label[LANG_COUNT]={L"Быстрый выбор акцента",L"Quick accent colours",L"Akzentfarben",
        L"Colores de acento",L"Couleurs d’accentuation",L"快速选择强调色"};
    return label[currentLanguage];
}
static COLORREF accentValue(int id){
    if(id==ACCENT_AUTO)return meta[ACCENT].def;
    int k=id-ACCENT_FIRST;
    return ui.edit.side==1?accentChoices[k].light:accentChoices[k].dark;
}
static void accentControls(void){
    for(int id=ACCENT_FIRST;id<ACCENT_AUTO;id++)
        item(9,id,accentChoices[id-ACCENT_FIRST].name[currentLanguage],586+(id-ACCENT_FIRST)*35,507,32,34,-1);
    item(9,ACCENT_AUTO,T(133),876,509,100,30,-1);
}
static void accentHints(void){
    for(int id=ACCENT_FIRST;id<ACCENT_AUTO;id++){
        HWND button=GetDlgItem(mainWnd,id);
        LPCWSTR name=accentChoices[id-ACCENT_FIRST].name[currentLanguage];
        SetWindowTextW(button,name);
        TOOLINFOW info={0};info.cbSize=TTTOOLINFOW_V2_SIZE;info.hwnd=mainWnd;
        info.uFlags=TTF_IDISHWND|TTF_SUBCLASS;info.uId=(UINT_PTR)button;
        info.lpszText=(LPWSTR)name;
        if(button&&ui.tips)SendMessageW(ui.tips,TTM_ADDTOOLW,0,(LPARAM)&info);
    }
}
static void drawAccent(HDC dc,int id,int w,int h,BOOL hover){
    COLORREF value=accentValue(id);
    BOOL chosen=ui.edit.v[ACCENT]==(int)value;
    if(id==ACCENT_AUTO){
        buttonBox(dc,0,0,w,h,radiusFor(h),hover?ui.hi:chosen?mix(ui.bg,ui.accent,12):ui.fill,chosen?ui.accent:ui.edge,chosen);
        textAt(dc,3,0,w-6,h,T(133),ui.body,ui.fg,DT_CENTER);
        return;
    }
    int x=w/2,y=h/2;
    if(hover||chosen){
        COLORREF ring=chosen?ui.fg:ui.dim;
        box(dc,x-15,y-15,30,30,15,noOutline()?mix(ui.bg,ring,27):ui.bg,ring);
    }
    box(dc,x-12,y-12,24,24,12,value,mix(value,ui.fg,14));
    if(chosen){
        COLORREF ink=ui.edit.side==1?RGB(255,255,255):RGB(25,25,30);
        textAt(dc,0,0,w,h,L"\xE73E",ui.symbol,ink,DT_CENTER);
    }
}
