#pragma once
enum { FP_FIRST=700,FP_RESET=706 };
static int packMenu(int id,LPCWSTR *labels,int count,int sel,int width);
static LPCWSTR fileText(int n){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Подпапка",L"Subfolder",L"Unterordner",L"Subcarpeta",L"Sous-dossier",L"子文件夹"},
        {L"Название приложения, если известно",L"App name when available",L"Anwendungsname, falls bekannt",L"Nombre de aplicación si se conoce",L"Nom de l’application si disponible",L"已知时使用应用名称"},
        {L"Дата",L"Date",L"Datum",L"Fecha",L"Date",L"日期"},
        {L"Время",L"Time",L"Uhrzeit",L"Hora",L"Heure",L"时间"},
        {L"Случайные буквы и цифры",L"Random letters and digits",L"Zufällige Buchstaben und Ziffern",L"Letras y dígitos aleatorios",L"Lettres et chiffres aléatoires",L"随机字母与数字"},
        {L"Разделитель",L"Separator",L"Trennzeichen",L"Separador",L"Séparateur",L"分隔符"},
        {L"Имя файла",L"File name",L"Dateiname",L"Nombre de archivo",L"Nom du fichier",L"文件名"},
        {L"Сбросить имя",L"Reset file name",L"Dateinamen zurücksetzen",L"Restablecer nombre",L"Réinitialiser le nom",L"重置文件名"},
        {L"Без подпапки",L"No subfolder",L"Kein Unterordner",L"Sin subcarpeta",L"Aucun sous-dossier",L"不使用子文件夹"},
        {L"Нет",L"None",L"Ohne",L"Ninguno",L"Aucun",L"无"},
        {L"Подчёркивание  _",L"Underscore  _",L"Unterstrich  _",L"Guion bajo  _",L"Tiret bas  _",L"下划线  _"},
        {L"Дефис  -",L"Hyphen  -",L"Bindestrich  -",L"Guion  -",L"Trait d’union  -",L"连字符  -"},
        {L"Пробел",L"Space",L"Leerzeichen",L"Espacio",L"Espace",L"空格"},
        {L"Точка  .",L"Period  .",L"Punkt  .",L"Punto  .",L"Point  .",L"句点  ."},
        {L"При совпадении имени добавится номер",L"Duplicate names get a number",L"Bei gleichem Namen wird eine Nummer ergänzt",
         L"Los nombres duplicados se numeran",L"Les doublons sont numérotés",L"重名时自动添加编号"},
        {L"Папка и имя",L"Folder and file name",L"Ordner und Dateiname",L"Carpeta y nombre",L"Dossier et nom",L"文件夹和文件名"}
    };
    return labels[n][currentLanguage];
}
static const int randomSizes[]={10,0,4,6,8,12,16};
static LPCWSTR fileValue(int key,int choice,const SYSTEMTIME *t,WCHAR buf[48]){
    const WCHAR *dirs[]={L"%04u-%02u",L"%04u-%02u-%02u",L"%04u\\%02u",L"%04u\\%02u\\%02u",L"%04u"};
    switch(key){
    case FP_DIR:
        if(choice==5)return fileText(8);
        StringCchPrintfW(buf,48,dirs[choice],t->wYear,t->wMonth,t->wDay);break;
    case FP_DATE:
        if(!choice)return fileText(9);
        if(choice==2)StringCchPrintfW(buf,48,L"%02u.%02u.%04u",t->wDay,t->wMonth,t->wYear);
        else StringCchPrintfW(buf,48,choice==1?L"%04u-%02u-%02u":L"%04u%02u%02u",t->wYear,t->wMonth,t->wDay);break;
    case FP_TIME:
        if(!choice)return fileText(9);
        StringCchPrintfW(buf,48,choice==1?L"%02u-%02u-%02u":choice==2?L"%02u-%02u-%02u-%03u":L"%02u%02u%02u",
            t->wHour,t->wMinute,t->wSecond,t->wMilliseconds);break;
    case FP_RANDOM:
        if(!randomSizes[choice])return fileText(9);
        StringCchPrintfW(buf,48,L"%d",randomSizes[choice]);break;
    case FP_JOIN:return fileText(10+choice);
    default:return L"";
    }
    return buf;
}
static SYSTEMTIME sampleTime;
static void fileExample(WCHAR folder[MAX_PATH+56],WCHAR name[160]){
    const int *v=ui.edit.file.part;
    WCHAR part[48];LPCWSTR join=((LPCWSTR[]){L"_",L"-",L" ",L"."})[v[FP_JOIN]];
    GetDlgItemTextW(mainWnd,FLD,folder,MAX_PATH);
    int len=lstrlenW(folder);
    if(len&&folder[len-1]!=L'\\')StringCchCatW(folder,MAX_PATH+56,L"\\");
    if(v[FP_DIR]!=5){
        StringCchCatW(folder,MAX_PATH+56,fileValue(FP_DIR,v[FP_DIR],&sampleTime,part));
        StringCchCatW(folder,MAX_PATH+56,L"\\");
    }
    StringCchCopyW(name,160,v[FP_APP]?L"":L"firefox");
    for(int key=FP_DATE;key<=FP_RANDOM;key++){
        if(key==FP_RANDOM?!randomSizes[v[key]]:!v[key])continue;
        if(name[0])StringCchCatW(name,160,join);
        if(key==FP_RANDOM)StringCchCatNW(name,160,L"m7Qk4Np2Az1kYj6R",randomSizes[v[key]]);
        else StringCchCatW(name,160,fileValue(key,v[key],&sampleTime,part));
    }
    if(!name[0])StringCchCopyW(name,160,L"ShareY");
    StringCchCatW(name,160,ui.edit.v[FMT]==1?L".jpg":L".png");
}
// Shared baselines keep flat labels aligned with their child controls.
enum { FILE_TOP=108,FILE_PATH_Y=144,FILE_DIR_Y=181,FILE_NAME_Y=240,
       FILE_ROWS_Y=276,FILE_ROW_H=42,FILE_EXAMPLE_Y=495,FILE_BOX_Y=530 };
static void fileControls(void){
    item(5,FLD,cfg.folder,314,FILE_PATH_Y+7,598,21,-2);
    item(5,BROWSE,L"…",932,FILE_PATH_Y,44,33,-1);
    for(int j=0;j<FP_COUNT;j++)item(5,FP_FIRST+j,fileText(j),0,0,214,30,-1);
    item(5,FP_RESET,fileText(7),0,0,192,28,-1);
}
static void filePaint(HDC d){
    int x=ui.left,r=ui.right,w=r-x;
    textAt(d,x,FILE_TOP,w,28,T(60),ui.heading,ui.fg,0);editBorder(d,x,FILE_PATH_Y,w-54);
    row(d,FILE_DIR_Y,48,T(170),NULL,228);
    textAt(d,x,FILE_NAME_Y,w-212,28,fileText(6),ui.heading,ui.fg,0);
    for(int k=1;k<FP_COUNT;k++)row(d,FILE_ROWS_Y+(k-1)*FILE_ROW_H,FILE_ROW_H,fileText(k),NULL,k==FP_APP?70:228);
    WCHAR dir[MAX_PATH+56],name[160];
    fileExample(dir,name);
    int labelWidth=w*38/100;
    textAt(d,x,FILE_EXAMPLE_Y,labelWidth,28,T(176),ui.heading,ui.fg,0);
    if(!randomSizes[ui.edit.file.part[FP_RANDOM]])
        textAt(d,x+labelWidth+8,FILE_EXAMPLE_Y,w-labelWidth-8,28,fileText(14),ui.small,ui.dim,DT_RIGHT);
    box(d,x,FILE_BOX_Y,w,56,radiusFor(56),ui.flat,ui.edge);
    HFONT prev=SelectObject(d,ui.small);SetTextColor(d,ui.dim);SetBkMode(d,TRANSPARENT);
    RECT path={u(x+13),u(FILE_BOX_Y+3),u(r-13),u(FILE_BOX_Y+26)};
    DrawTextW(d,dir,-1,&path,DT_NOPREFIX|DT_SINGLELINE|DT_VCENTER|DT_PATH_ELLIPSIS);
    SelectObject(d,prev);
    textAt(d,x+13,FILE_BOX_Y+25,w-26,25,name,ui.body,ui.accent,0);
    row(d,599,52,T(250),T(251),90);
}
static void fileEnter(void){
    if(ui.tab==6){sampleQueue();return;}
    GetLocalTime(&sampleTime);
    for(int j=0;j<FP_COUNT;j++)SetDlgItemTextW(mainWnd,FP_FIRST+j,fileText(j));
    SetDlgItemTextW(mainWnd,FP_RESET,fileText(7));
}
static void fileLeave(void){sampleLeave();}
static BOOL fileTimer(HWND w,WPARAM id){return sampleTick(w,id);}
static BOOL fileDraw(HDC dc,int id,int w,int h,BOOL hover){
    if(id==FP_RESET){
        if(hover)buttonBox(dc,0,0,w,h,radiusFor(h),ui.hi,ui.hi,FALSE);
        textAt(dc,4,0,w-8,h,fileText(7),ui.small,ui.fg,DT_RIGHT);return TRUE;
    }
    int key=id-FP_FIRST;if(key<0||key>=FP_COUNT)return FALSE;
    int choice=ui.edit.file.part[key];
    if(key==FP_APP){
        COLORREF fill=!choice?ui.accent:hover?ui.dim:ui.edge,dot=!choice?ui.bg:ui.fg;
        box(dc,12,5,42,21,11,fill,fill);box(dc,!choice?36:15,8,15,15,8,dot,dot);
        return TRUE;
    }
    BOOL open=menuAnchor==GetDlgItem(mainWnd,id);
    buttonBox(dc,0,0,w,h,radiusFor(h),hover?ui.hi:ui.fill,open?ui.accent:ui.edge,open);
    WCHAR value[48];textAt(dc,12,0,w-40,h,fileValue(key,choice,&sampleTime,value),ui.body,ui.fg,0);
    if(open||!packDraw(dc,L"common/dropdown",u(w-21),u((h-14)/2),u(14),ui.dim))
        textAt(dc,w-24,0,21,h,open?L"\xE70E":L"\xE70D",ui.symbol,ui.dim,DT_CENTER);
    return TRUE;
}
static BOOL fileAction(HWND w,int id){
    int key=id-FP_FIRST;
    if(key<0||id>FP_RESET)return FALSE;
    if(!saveChanged())return TRUE;
    FilePrefs before=ui.edit.file;
    if(id==FP_RESET)ZeroMemory(ui.edit.file.part+1,sizeof(ui.edit.file.part)-sizeof(int));
    else if(key==FP_APP)ui.edit.file.part[key]=!ui.edit.file.part[key];
    else{
        LPCWSTR labels[7];WCHAR store[7][48];
        for(unsigned i=0;i<fileLimits[key];i++)labels[i]=fileValue(key,i,&sampleTime,store[i]);
        int n=packMenu(id,labels,fileLimits[key],ui.edit.file.part[key],214);
        if(mainWnd!=w||n<0)return TRUE;
        ui.edit.file.part[key]=n;
    }
    if(!memcmp(&before,&ui.edit.file,sizeof(before)))return TRUE;
    requestSave();if(mainWnd==w){ui.edit.file=cfg.file;moveItems();}
    return TRUE;
}
static BOOL filePlace(int id,int *x,int *y,int *width,int *height){
    if(id<FP_FIRST||id>FP_RESET)return FALSE;
    int k=id-FP_FIRST;
    *width=id==FP_RESET?192:k==FP_APP?56:214;
    *height=id==FP_RESET?28:30;*x=ui.right-*width;
    *y=id==FP_RESET?FILE_NAME_Y:k==FP_DIR?FILE_DIR_Y+9:FILE_ROWS_Y+(k-1)*FILE_ROW_H+(FILE_ROW_H-*height)/2;
    return TRUE;
}
