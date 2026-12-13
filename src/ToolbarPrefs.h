#pragma once
// The first frame and the annotation workspace share one tool order. Entries
// are stable toolbar IDs, not display names, so presets work in every locale.
enum { LB_TOOLS=22, LB_MOVE=23, LB_OK=24, LB_CANCEL=25, LB_SCALE=26, LB_BODY=27, BAR_TOOLTIP=6601 };
static const WCHAR *const barIds[LB_TOOLS]={
    L"RegionRectangle",L"RegionEllipse",L"RegionFreehand",L"Select",L"Rectangle",
    L"Ellipse",L"Line",L"Arrow",L"Freehand",L"Text",L"SpeechBalloon",L"Step",
    L"Image",L"Clone",L"Emoji",L"Cursor",L"Highlight",L"SmartEraser",L"Blur",
    L"Pixelate",L"Magnify",L"Spotlight"
};
_Static_assert(NROLE==36+LB_TOOLS+1,"Synchronize toolbar with icon roles"); // trailing common/info
enum { BO_ALL=1,BO_BASIC,BO_RESET,BO_CONTRAST,BO_LINK,BO_RADIUS,BO_NUMBER,BO_CANCEL,BO_APPLY,
       BO_MIN_REGION,BO_FAILURE,BO_SCROLL,BO_ROW,BO_KEYS=BO_ROW+3*LB_TOOLS };
static LPCWSTR boLabel(int key){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Все",L"All",L"Alle",L"Todas",L"Tous",L"全部"},
        {L"Основные",L"Basic",L"Basis",L"Básicas",L"Essentiels",L"基本"},
        {L"Сбросить",L"Reset",L"Zurücksetzen",L"Restablecer",L"Réinitialiser",L"重置"},
        {L"Повышенный контраст значков",L"Increase icon contrast",L"Symbolkontrast erhöhen",L"Aumentar el contraste de los iconos",L"Augmenter le contraste des icônes",L"增强图标对比度"},
        {L"Скругление как в приложении",L"Use app corner radius",L"Ecken wie in der App abrunden",L"Usar el radio de la aplicación",L"Utiliser l’arrondi de l’application",L"跟随应用圆角"},
        {L"Скругление",L"Corner radius",L"Eckenradius",L"Radio",L"Arrondi",L"圆角"},
        {L"Отмена",L"Cancel",L"Abbrechen",L"Cancelar",L"Annuler",L"取消"},
        {L"Применить",L"Apply",L"Übernehmen",L"Aplicar",L"Appliquer",L"应用"},
        {L"Оставьте один способ выделения",L"Keep one selection tool",L"Ein Auswahlwerkzeug beibehalten",L"Deja una herramienta de selección",L"Gardez un outil de sélection",L"至少保留一种选区工具"},
        {L"Не удалось сохранить панель",L"Could not save toolbar",L"Speichern fehlgeschlagen",L"No se pudo guardar",L"Échec de l’enregistrement",L"保存失败"}
    };
    return labels[key-1-(key>BO_NUMBER)][currentLanguage];
}
typedef struct {int order[LB_TOOLS],radius;BOOL on[LB_TOOLS+1],link,contrast;} BarPrefs;
static BOOL barRegion(const BarPrefs *p){return p->on[1]||p->on[2]||p->on[3];}
static void barRead(BarPrefs *p){
    WCHAR path[MAX_PATH],order[1536]={0};
    int radius=-1,n=0;
    ZeroMemory(p,sizeof(*p));p->contrast=TRUE;
    if(SUCCEEDED(StringCchPrintfW(path,MAX_PATH,L"%s\\tools.ini",dataDir))&&fileExists(path)){
        p->contrast=!!GetPrivateProfileIntW(L"Lite",L"ToolbarIconsContrast",1,path);
        radius=(int)GetPrivateProfileIntW(L"Lite",L"ToolbarRadius",-1,path);
        GetPrivateProfileStringW(L"Lite",L"ToolOrder",L"",order,ARRAYSIZE(order),path);
    }
    p->link=radius<0||radius>20;p->radius=p->link?buttonRadius(&cfg):radius;
    BOOL seen[LB_TOOLS+1]={0};
    WCHAR *next=NULL;
    for(WCHAR *t=wcstok_s(order,L",",&next);t;t=wcstok_s(NULL,L",",&next)){
        int hidden=*t==L'-';
        for(int id=1;id<=LB_TOOLS;id++)if(!seen[id]&&!lstrcmpW(barIds[id-1],t+hidden)){
            seen[id]=TRUE;p->order[n++]=id;p->on[id]=!hidden;break;
        }
    }
    for(int id=1;id<=LB_TOOLS;id++)if(!seen[id]){p->order[n++]=id;p->on[id]=TRUE;}
    if(!barRegion(p))p->on[1]=TRUE;
}
// Update a temporary copy instead of rewriting the whole INI. In particular,
// Favorite.* entries belong to the compatibility editor and must survive.
static BOOL barWrite(LPCWSTR folder,const BarPrefs *p){
    WCHAR path[MAX_PATH],tmp[MAX_PATH],radius[12],order[1536]={0};
    if(!folder||!*folder||!barRegion(p)||FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\tools.ini",folder)))return FALSE;
    for(int i=0;i<LB_TOOLS;i++){
        int id=p->order[i];
        if(i)StringCchCatW(order,ARRAYSIZE(order),L",");
        if(!p->on[id])StringCchCatW(order,ARRAYSIZE(order),L"-");
        if(FAILED(StringCchCatW(order,ARRAYSIZE(order),barIds[id-1])))return FALSE;
    }
    StringCchPrintfW(radius,ARRAYSIZE(radius),L"%d",p->link?-1:p->radius);
    CreateDirectoryW(folder,NULL);
    if(!GetTempFileNameW(folder,L"syb",0,tmp))return FALSE;
    BOOL ok=FALSE;
    if(fileExists(path))ok=CopyFileW(path,tmp,FALSE);
    else{
        HANDLE f=CreateFileW(tmp,GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
        if(f!=INVALID_HANDLE_VALUE){
            static const WCHAR init[]=L"\xfeff[Lite]\r\n";DWORD bytes=0;
            ok=WriteFile(f,init,sizeof(init)-sizeof(WCHAR),&bytes,NULL)&&bytes==sizeof(init)-sizeof(WCHAR);
            CloseHandle(f);
        }
    }
    if(ok)ok=WritePrivateProfileStringW(L"Lite",L"ToolOrder",order,tmp)&&
             WritePrivateProfileStringW(L"Lite",L"ToolbarRadius",radius,tmp)&&
             WritePrivateProfileStringW(L"Lite",L"ToolbarIconsContrast",p->contrast?L"1":L"0",tmp);
    WritePrivateProfileStringW(NULL,NULL,NULL,tmp);
    if(!ok||!MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(tmp);return FALSE;
    }
    WritePrivateProfileStringW(NULL,NULL,NULL,path);
    return TRUE;
}
static void barPreset(BarPrefs *p,int key){
    for(int k=1;k<=LB_TOOLS;k++){
        if(key!=BO_ALL)p->order[k-1]=k;
        p->on[k]=key!=BO_BASIC||k==1||(k>=4&&k<=10)||k==18||k==20;
    }
    if(key==BO_RESET){p->contrast=p->link=TRUE;p->radius=buttonRadius(&cfg);}
}
