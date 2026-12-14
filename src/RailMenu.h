// Included after the preference transaction and page navigation helpers.
static BOOL railWheel(WPARAM keys,LPARAM point){
    POINT pt={GET_X_LPARAM(point),GET_Y_LPARAM(point)};
    ScreenToClient(mainWnd,&pt);
    if(pt.x<0||pt.x>=u(ui.rail)||pt.y<u(railTop())||pt.y>=u(ui.ch-48))return FALSE;
    int limit=railRow(-1)-railSlots();
    if(limit>0){
        int delta=GET_WHEEL_DELTA_WPARAM(keys);
        ui.railScroll=max(0,min(limit,ui.railScroll+(delta<0?1:-1)));
        moveItems();
        HWND focus=GetFocus();
        if(focus&&IsChild(mainWnd,focus)&&!(GetWindowLongW(focus,GWL_STYLE)&WS_VISIBLE))
            SetFocus(GetDlgItem(mainWnd,SIDEBAR_FOLD));
    }
    return TRUE;
}
static BOOL railCommand(int page,int cmd){
    if(!cmd||!saveChanged())return FALSE;
    RailPrefs *r=&ui.edit.rail;
    int pos=railIndex(page);
    if(cmd==1||cmd==2){
        int to=pos+(cmd==1?-1:1);
        if(!pos||to<=0||to>=RAIL_COUNT)return FALSE;
        r->order[pos]=r->order[to];r->order[to]=page;
    }else if(cmd>=3&&cmd<=5)r->density=cmd-3;
    else if(cmd==6)*r=railParse(L"",0);
    else if(cmd>10&&cmd<10+RAIL_COUNT){
        int target=r->order[cmd-10];
        if(target==7)return FALSE;
        r->hidden^=1<<target;
    }else return FALSE;
    BOOL saved=applyPrefs(mainWnd);
    if(!saved)*r=cfg.rail;
    railTabOrder();railReveal(ui.tab);moveItems();
    if(!testing)SetFocus(railFocus(ui.tab));
    return saved;
}
static BOOL railMenu(HWND control,int id){
    if(id!=SIDEBAR_FOLD&&(id<PAGE||id>PAGE+13||id==PAGE+8||id==PAGE+9))return FALSE;
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Выше",L"Move up",L"Nach oben",L"Subir",L"Monter",L"上移"},
        {L"Ниже",L"Move down",L"Nach unten",L"Bajar",L"Descendre",L"下移"},
        {L"Обычные строки",L"Standard rows",L"Normale Zeilen",L"Filas normales",L"Lignes normales",L"标准行距"},
        {L"Компактные строки",L"Compact rows",L"Kompakte Zeilen",L"Filas compactas",L"Lignes compactes",L"紧凑行距"},
        {L"Просторные строки",L"Spacious rows",L"Große Zeilen",L"Filas amplias",L"Lignes espacées",L"宽松行距"},
        {L"Сбросить панель",L"Reset sidebar",L"Seitenleiste zurücksetzen",L"Restablecer barra lateral",L"Réinitialiser le panneau",L"重置侧边栏"}
    };
    HMENU menu=CreatePopupMenu();if(!menu)return TRUE;
    int page=id==SIDEBAR_FOLD?railPage(ui.tab):id-PAGE,pos=railIndex(page);
    RailPrefs r=ui.edit.rail;
    if(pos){
        WCHAR title[128];GetDlgItemTextW(mainWnd,PAGE+page,title,128);
        AppendMenuW(menu,MF_GRAYED,0,title);
        AppendMenuW(menu,pos==1?MF_GRAYED:0,1,labels[0][currentLanguage]);
        AppendMenuW(menu,pos==RAIL_COUNT-1?MF_GRAYED:0,2,labels[1][currentLanguage]);
        AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    }
    for(int i=0;i<3;i++)AppendMenuW(menu,r.density==i?MF_CHECKED:0,3+i,labels[i+2][currentLanguage]);
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    for(int i=1;i<RAIL_COUNT;i++){
        WCHAR title[128];int p=r.order[i];GetDlgItemTextW(mainWnd,PAGE+p,title,128);
        AppendMenuW(menu,(p==7?MF_GRAYED:0)|(r.hidden&(1<<p)?0:MF_CHECKED),10+i,title);
    }
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,0,6,labels[5][currentLanguage]);
    RECT rect;GetWindowRect(control,&rect);
    int cmd=TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,rect.left,rect.bottom,mainWnd,NULL);
    DestroyMenu(menu);
    if(mainWnd)railCommand(page,cmd);
    return TRUE;
}
