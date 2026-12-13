#pragma once
static LPCWSTR aboutText(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"О программе",L"About",L"Über ShareY",L"Acerca de",L"À propos",L"关于"},
        {L"Снимки экрана, разметка и запись в MP4 и GIF",L"Screenshots, annotations and MP4 or GIF recording",
         L"Screenshots, Anmerkungen und Aufnahmen als MP4 oder GIF",L"Capturas de pantalla, anotaciones y grabación en MP4 y GIF",
         L"Captures d’écran, annotations et enregistrement MP4 ou GIF",L"屏幕截图、标注及 MP4 和 GIF 录制"},
        {L"Сделано @bodr1ng",L"Made by @bodr1ng",L"Von @bodr1ng",L"Creado por @bodr1ng",L"Créé par @bodr1ng",L"作者 @bodr1ng"},
        {L"Версия",L"Version",L"Version",L"Versión",L"Version",L"版本"},
        {L"Папка программы",L"Application folder",L"Programmordner",L"Carpeta del programa",L"Dossier de l’application",L"程序文件夹"},
        {L"Открыть папку",L"Open folder",L"Ordner öffnen",L"Abrir carpeta",L"Ouvrir le dossier",L"打开文件夹"},
        {L"Лицензии и авторы",L"Licenses and credits",L"Lizenzen und Mitwirkende",L"Licencias y créditos",L"Licences et crédits",L"许可和致谢"},
        {L"ShareY использует компоненты ShareX и FFmpeg.",L"ShareY uses components from ShareX and FFmpeg.",
         L"ShareY nutzt Komponenten von ShareX und FFmpeg.",L"ShareY usa componentes de ShareX y FFmpeg.",
         L"ShareY utilise des composants de ShareX et FFmpeg.",L"ShareY 使用 ShareX 和 FFmpeg 组件。"},
        {L"Не удалось открыть профиль Telegram.",L"Could not open the Telegram profile.",L"Telegram-Profil konnte nicht geöffnet werden.",
         L"No se pudo abrir el perfil de Telegram.",L"Impossible d’ouvrir le profil Telegram.",L"无法打开 Telegram 个人资料。"},
        {L"Не удалось открыть папку.",L"Could not open the folder.",L"Ordner konnte nicht geöffnet werden.",
         L"No se pudo abrir la carpeta.",L"Impossible d’ouvrir le dossier.",L"无法打开文件夹。"}
    };
    return labels[id][currentLanguage];
}
static BOOL aboutDirectory(WCHAR path[MAX_PATH]){
    DWORD n=GetModuleFileNameW(NULL,path,MAX_PATH);
    return n&&n<MAX_PATH&&PathRemoveFileSpecW(path);
}
static void aboutVersion(WCHAR line[96]){
    // trayBuild has already validated the layout of this executable's VERSIONINFO.
    ULONGLONG v=trayBuild(NULL);
    WCHAR number[32];buildLabel(v,number);
    BOOL preview=FALSE;
    if(v){
        HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(1),RT_VERSION);
        const BYTE *bytes=res?LockResource(LoadResource(NULL,res)):NULL;
        size_t offset=(3*sizeof(WORD)+sizeof(L"VS_VERSION_INFO")+3)&~(size_t)3;
        if(bytes&&SizeofResource(NULL,res)>=offset+sizeof(VS_FIXEDFILEINFO)){
            VS_FIXEDFILEINFO info;memcpy(&info,bytes+offset,sizeof(info));
            preview=(info.dwFileFlags&info.dwFileFlagsMask&VS_FF_PRERELEASE)!=0;
        }
    }
    StringCchPrintfW(line,96,L"%s%s  ·  Windows x64",number,preview?L"-preview":L"");
}
static LRESULT CALLBACK aboutLinkProc(HWND w,UINT msg,WPARAM a,LPARAM b,UINT_PTR sub,DWORD_PTR data){
    (void)data;
    if(msg==WM_SETCURSOR&&LOWORD(b)==HTCLIENT){SetCursor(LoadCursorW(NULL,IDC_HAND));return TRUE;}
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,aboutLinkProc,sub);
    return DefSubclassProc(w,msg,a,b);
}
static void aboutControls(void){
    HWND link=item(13,ABOUT_AUTHOR,aboutText(2),0,0,200,28,-1);
    if(link)SetWindowSubclass(link,aboutLinkProc,1,0);
    item(13,ABOUT_FOLDER,aboutText(4),0,0,158,32,-1);
    item(13,ABOUT_LICENSES,aboutText(6),0,0,158,32,-1);
}
static BOOL aboutPlace(int id,int *x,int *y,int *width,int *height){
    if(id<ABOUT_AUTHOR||id>ABOUT_LICENSES)return FALSE;
    SetDlgItemTextW(mainWnd,id,aboutText(2+2*(id-ABOUT_AUTHOR)));
    if(id==ABOUT_AUTHOR){
        *x=ui.left+80;*y=165;*height=28;*width=200;
        HDC dc=GetDC(mainWnd);
        if(dc){
            SIZE size={0};HFONT old=SelectObject(dc,ui.body);
            if(GetTextExtentPoint32W(dc,aboutText(2),lstrlenW(aboutText(2)),&size))
                *width=min(ui.right-*x,logical(size.cx)+26);
            SelectObject(dc,old);ReleaseDC(mainWnd,dc);
        }
    }else{
        *width=158;*height=32;*x=ui.right-*width;*y=id==ABOUT_FOLDER?276:394;
    }
    return TRUE;
}
static void aboutPaint(HDC dc){
    int left=ui.left,width=ui.right-left;
    int pxLogo=u(60);
    HICON icon=(HICON)LoadImageW(inst,MAKEINTRESOURCEW(101),IMAGE_ICON,pxLogo,pxLogo,LR_DEFAULTCOLOR);
    if(icon){DrawIconEx(dc,u(left),u(122),icon,pxLogo,pxLogo,0,NULL,DI_NORMAL);DestroyIcon(icon);}
    textAt(dc,left+80,112,width-80,28,NAME,ui.title,ui.fg,0);
    textAt(dc,left+80,141,width-80,22,aboutText(1),ui.body,ui.dim,0);
    divider(dc,211);
    WCHAR version[96];aboutVersion(version);
    labelAt(dc,left,212,width/3,48,aboutText(3),ui.fg,0);
    textAt(dc,left+width/3,212,width-width/3,48,version,ui.body,ui.fg,DT_RIGHT);
    divider(dc,260);
    labelAt(dc,left,269,width-176,22,aboutText(4),ui.fg,0);
    WCHAR path[MAX_PATH];
    if(aboutDirectory(path)){
        RECT area={u(left),u(293),u(ui.right-176),u(315)};
        HFONT old=SelectObject(dc,ui.body);SetTextColor(dc,ui.dim);SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,path,-1,&area,DT_SINGLELINE|DT_VCENTER|DT_PATH_ELLIPSIS|DT_NOPREFIX);
        SelectObject(dc,old);
    }
    divider(dc,324);
    section(dc,348,aboutText(6));
    labelAt(dc,left,387,width-176,22,L"ShareY  ·  GPL-3.0",ui.fg,0);
    textAt(dc,left,411,width-176,22,aboutText(7),ui.body,ui.dim,0);
}
static BOOL aboutDraw(HDC dc,int id,int w,int h,BOOL hover){
    if(id==ABOUT_AUTHOR){
        textAt(dc,0,0,w-20,h,aboutText(2),ui.body,ui.activePage,0);
        textAt(dc,w-18,0,18,h,L"\xE8A7",ui.symbol,ui.activePage,DT_CENTER);
        if(hover)drawRect(dc,0,h-4,w-24,1,ui.activePage);
        return TRUE;
    }
    if(id!=ABOUT_FOLDER&&id!=ABOUT_LICENSES)return FALSE;
    buttonBox(dc,0,0,w,h,radiusFor(h),hover?ui.hi:ui.fill,ui.edge,FALSE);
    textAt(dc,8,0,w-16,h,aboutText(5),ui.body,ui.fg,DT_CENTER);
    return TRUE;
}
static void aboutAction(HWND w,int id){
    if(testing||!w||w!=mainWnd||ui.tab!=13||ui.busy||ui.committing)return;
    if(id==ABOUT_AUTHOR){
        if((INT_PTR)ShellExecuteW(w,L"open",aboutTelegram,NULL,NULL,SW_SHOWNORMAL)<=32)report(w,aboutText(8));
        return;
    }
    if(id!=ABOUT_FOLDER&&id!=ABOUT_LICENSES)return;
    WCHAR path[MAX_PATH];
    if(!aboutDirectory(path)||(id==ABOUT_LICENSES&&!PathAppendW(path,L"licenses"))||!dirExists(path)||
        (INT_PTR)ShellExecuteW(w,L"open",path,NULL,NULL,SW_SHOWNORMAL)<=32)report(w,aboutText(9));
}
