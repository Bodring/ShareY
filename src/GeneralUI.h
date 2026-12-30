#pragma once
#include "SettingsWords.h"
enum { GENERAL_ENABLED=860,GENERAL_TRAY,GENERAL_WINDOW,GENERAL_REFRESH,GENERAL_TIPS,GENERAL_IMPORT,GENERAL_EXPORT };
static LPCWSTR generalText(int id){
    static const LPCWSTR text[][LANG_COUNT]={
        {L"Вход в Windows",L"Windows sign-in",L"Windows-Anmeldung",L"Inicio de sesión en Windows",L"Connexion à Windows",L"登录 Windows"},
        {L"Запускать ShareY при входе",L"Start ShareY at sign-in",L"ShareY bei der Anmeldung starten",L"Iniciar ShareY al iniciar sesión",L"Ouvrir ShareY à la connexion",L"登录时启动 ShareY"},
        {L"Только для вашей учётной записи",L"Only for your Windows account",L"Nur für Ihr Benutzerkonto",L"Solo para tu cuenta de Windows",L"Uniquement pour votre compte Windows",L"仅对当前 Windows 账户生效"},
        {L"Как открывать ShareY",L"How ShareY opens",L"Startansicht",L"Cómo abrir ShareY",L"Mode d’ouverture",L"启动方式"},
        {L"В трее",L"In the system tray",L"Im Infobereich",L"En la bandeja",L"Zone de notification",L"系统托盘"},
        {L"С окном",L"With the window open",L"Mit Fenster",L"Con ventana",L"Avec la fenêtre",L"显示窗口"},
        {L"Без главного окна",L"Keep the window hidden",L"Fenster ausgeblendet",L"Sin ventana principal",L"Masquer la fenêtre principale",L"隐藏主窗口"},
        {L"Открыть последние снимки",L"Show recent screenshots",L"Letzte Aufnahmen anzeigen",L"Ver capturas recientes",L"Afficher les captures récentes",L"打开最近截图"},
        {L"Путь к программе",L"Program path",L"Programmpfad",L"Ruta del programa",L"Chemin de l’application",L"程序路径"},
        {L"После переноса программы откройте эту страницу в новой папке и обновите автозапуск.",
         L"If you move ShareY, open this page from the new location and update startup.",
         L"Nach einem Umzug können Sie den Autostart am neuen Speicherort aktualisieren.",
         L"Si mueves ShareY, abre esta página desde la nueva ubicación y actualiza el inicio automático.",
         L"Si vous déplacez ShareY, actualisez le démarrage automatique depuis le nouvel emplacement.",
         L"移动 ShareY 后，请在新位置打开此页并更新启动设置。"},
        {L"При входе запускается другая копия ShareY",L"Another copy of ShareY starts at sign-in",L"Eine andere ShareY-Kopie startet bei der Anmeldung",
         L"Se inicia otra copia de ShareY",L"Une autre copie de ShareY démarre à la connexion",L"登录时会启动另一个 ShareY 副本"},
        {L"Использовать эту копию ShareY при входе в Windows?\n\nСейчас\n%s\n\nНовый путь\n%s",
         L"Use this copy of ShareY at sign-in?\n\nCurrent location\n%s\n\nNew location\n%s",
         L"Diese Kopie von ShareY bei der Anmeldung verwenden?\n\nAktueller Pfad\n%s\n\nNeuer Pfad\n%s",
         L"¿Usar esta copia de ShareY al iniciar sesión?\n\nUbicación actual\n%s\n\nNueva ubicación\n%s",
         L"Utiliser cette copie de ShareY à la connexion ?\n\nEmplacement actuel\n%s\n\nNouvel emplacement\n%s",
         L"是否在登录时使用此 ShareY 副本？\n\n当前路径\n%s\n\n新路径\n%s"},
        {L"Имя ShareY занято другой командой. Запись автозапуска сохранена без изменений.",
         L"Another command uses the ShareY startup name. Its entry has been left unchanged.",
         L"Ein anderer Befehl belegt den Namen ShareY. Der Eintrag bleibt unverändert.",
         L"Otro comando usa el nombre ShareY. Se conserva su entrada de inicio.",
         L"Une autre commande utilise le nom ShareY. Son entrée reste inchangée.",
         L"另一条命令正在使用 ShareY 启动项名称，原启动项未更改。"},
        {L"Не удалось прочитать настройки автозапуска Windows.",L"Could not read Windows startup settings.",
         L"Autostarteinstellungen konnten nicht gelesen werden.",L"No se pudo leer el inicio automático de Windows.",
         L"Lecture des paramètres de démarrage impossible.",L"无法读取 Windows 启动设置。"},
        {L"Не удалось сохранить автозапуск. Проверьте разрешения Windows.",L"Could not save startup settings. Check Windows permissions.",
         L"Autostart konnte nicht gespeichert werden. Prüfen Sie die Berechtigungen.",L"No se pudo guardar el inicio automático. Revisa los permisos de Windows.",
         L"Enregistrement impossible. Vérifiez les autorisations Windows.",L"无法保存启动设置，请检查 Windows 权限。"},
        {L"Путь слишком длинный для автозапуска Windows.",L"The path is too long for Windows startup.",
         L"Der Pfad ist zu lang für den Autostart.",L"La ruta es demasiado larga para el inicio automático.",
         L"Chemin trop long pour le démarrage automatique.",L"路径过长，无法配置 Windows 启动项。"},
        {L"Настройка изменилась вне ShareY. Проверьте её и повторите действие.",L"Startup changed outside ShareY. Check the setting and try again.",
         L"Der Autostart wurde extern geändert. Bitte prüfen und erneut versuchen.",L"El inicio se cambió fuera de ShareY. Revisa el ajuste e inténtalo de nuevo.",
         L"Le démarrage a été modifié ailleurs. Vérifiez le réglage et réessayez.",L"启动设置已在外部更改。请检查后重试。"},
        {L"Если ShareY не открывается при входе, проверьте раздел «Автозагрузка» в параметрах Windows.",
         L"If ShareY does not open at sign-in, check Startup apps in Windows Settings.",
         L"Wenn ShareY nicht startet, prüfen Sie den Bereich Autostart in den Windows-Einstellungen.",
         L"Si ShareY no se abre al iniciar sesión, comprueba las aplicaciones de inicio de Windows.",
         L"Si ShareY ne s’ouvre pas à la connexion, vérifiez les applications de démarrage dans Windows.",
         L"若登录后 ShareY 未启动，请检查 Windows 设置中的启动应用。"}
    };
    return text[id][currentLanguage];
}

// A missing value means off. Accept exactly the two commands ShareY writes.
// Opening this page, saving other preferences and switching versions never
// create a Run entry. This page does not modify Windows startup approval.
static const WCHAR generalRunKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
enum { START_OFF,START_CURRENT,START_OTHER,START_FOREIGN,START_UNREADABLE,START_LONG };
typedef struct {int status;BOOL window;WCHAR command[MAX_PATH],exe[MAX_PATH];} GeneralEntry;
static GeneralEntry generalCurrent;
static WCHAR generalPath[MAX_PATH];
static int generalNotice;
// Tests exercise the same parser and compare-before-write behaviour, with no
// access to either the real key or the interactive confirmation dialog.
static struct {WCHAR command[MAX_PATH];DWORD type;BOOL deny,confirm;int changes;} generalTest;
static BOOL generalCommand(WCHAR *out,BOOL window){
    return generalPath[0]&&SUCCEEDED(StringCchPrintfW(out,MAX_PATH,L"\"%s\" %s",generalPath,window?L"--page=0":L"--tray"));
}
static int generalParse(GeneralEntry *v){
    if(v->command[0]!=L'"')return START_FOREIGN;
    LPCWSTR end=wcschr(v->command+1,L'"');
    if(!end||end==v->command+1)return START_FOREIGN;
    if(!wcscmp(end+1,L" --page=0"))v->window=TRUE;
    else if(wcscmp(end+1,L" --tray"))return START_FOREIGN;
    StringCchCopyNW(v->exe,MAX_PATH,v->command+1,(size_t)(end-v->command-1));
    if(!lstrcmpiW(v->exe,generalPath))return START_CURRENT;
    // Another installation is only replaceable after the user sees both paths.
    // Never open the executable obtained from the registry.
    if(PathGetDriveNumberW(v->exe)<0||v->exe[2]!=L'\\'||wcspbrk(v->exe+3,L":/*?<>|\r\n"))return START_FOREIGN;
    LPCWSTR file=PathFindFileNameW(v->exe);
    if(!lstrcmpiW(file,L"ShareY.exe"))return START_OTHER;
#ifdef PV_DISPATCH
    // The portable release shares the Preview 4 Run value. Even in the
    // same folder, replacing the old filename requires explicit consent.
    if(!lstrcmpiW(file,L"ShareY Preview.exe"))return START_OTHER;
#endif
    return START_FOREIGN;
}
static GeneralEntry generalRead(HKEY key){
    GeneralEntry v={0};DWORD size=sizeof(v.command),type=0;
    LONG result;
    if(testing){
        if(!generalTest.command[0])return v;
        type=generalTest.type;
        StringCchCopyW(v.command,MAX_PATH,generalTest.command);
        size=(DWORD)((wcslen(v.command)+1)*sizeof(WCHAR));result=ERROR_SUCCESS;
    }else if(key)result=RegQueryValueExW(key,NAME,NULL,&type,(BYTE*)v.command,&size);
    else result=RegGetValueW(HKEY_CURRENT_USER,generalRunKey,NAME,RRF_RT_ANY|RRF_NOEXPAND,&type,v.command,&size);
    if(result==ERROR_FILE_NOT_FOUND||result==ERROR_PATH_NOT_FOUND)return v;
    if(result!=ERROR_SUCCESS&&result!=ERROR_MORE_DATA){v.status=START_UNREADABLE;return v;}
    if(result!=ERROR_SUCCESS||type!=REG_SZ||!size||size%sizeof(WCHAR)||
       v.command[size/sizeof(WCHAR)-1]||size!=(wcslen(v.command)+1)*sizeof(WCHAR)){
        v.status=START_FOREIGN;return v;
    }
    v.status=generalParse(&v);return v;
}
static LONG generalWrite(BOOL enable,BOOL window,BOOL replacement){
    WCHAR command[MAX_PATH];HKEY key=NULL;
    if(enable&&!generalCommand(command,window))return ERROR_FILENAME_EXCED_RANGE;
    if(!testing){
        REGSAM access=KEY_QUERY_VALUE|KEY_SET_VALUE;
        LONG rc=generalCurrent.status==START_OFF&&enable?
            RegCreateKeyExW(HKEY_CURRENT_USER,generalRunKey,0,NULL,REG_OPTION_NON_VOLATILE,access,NULL,&key,NULL):
            RegOpenKeyExW(HKEY_CURRENT_USER,generalRunKey,0,access,&key);
        if(rc!=ERROR_SUCCESS)return rc;
    }
    GeneralEntry live=generalRead(key);LONG result=ERROR_RETRY;
    if(live.status==generalCurrent.status&&!wcscmp(live.command,generalCurrent.command)&&
       (live.status==START_CURRENT||(enable&&(live.status==START_OFF||(live.status==START_OTHER&&replacement))))){
        if(testing){
            if(generalTest.deny)return ERROR_ACCESS_DENIED;
            StringCchCopyW(generalTest.command,MAX_PATH,enable?command:L"");
            generalTest.type=REG_SZ;generalTest.changes++;return ERROR_SUCCESS;
        }
        result=enable?RegSetValueExW(key,NAME,0,REG_SZ,(const BYTE*)command,(DWORD)((wcslen(command)+1)*sizeof(WCHAR))):
                      RegDeleteValueW(key,NAME);
    }
    if(key)RegCloseKey(key);
    return result;
}
// Timestamps are monotonic and process-local. The user's selection time is excluded.
static struct {ULONGLONG start,confirmed,frame,clipboard,png,preview,saved;} recentTimes;
static void generalControls(void){
    for(int k=0;k<3;k++)item(12,SCENARIO+k,scenarioWord(SC_CHAT+k),0,0,200,92,-1);
    item(12,GENERAL_DETAILS,scenarioWord(SC_DETAILS),0,0,200,34,-1);
    item(12,GENERAL_TRANSFER,scenarioWord(SC_INI),0,0,200,34,-1);
    item(12,GENERAL_ENABLED,generalText(1),0,0,56,30,-1);
    item(12,GENERAL_TRAY,generalText(4),0,0,324,80,-1);
    item(12,GENERAL_WINDOW,generalText(5),0,0,324,80,-1);
    item(12,GENERAL_REFRESH,T(111),0,0,116,30,-1);
    item(12,GENERAL_IMPORT,iniWord(INI_IMPORT),0,0,180,34,-1);
    item(12,GENERAL_EXPORT,iniWord(INI_EXPORT),0,0,180,34,-1);
    item(12,GENERAL_TIPS,discovery(GUIDE_LABEL),0,0,56,30,-1);
}
static void generalEnter(void){
    generalNotice=0;
    DWORD n=GetModuleFileNameW(NULL,generalPath,ARRAYSIZE(generalPath));
    if(!n||n>=ARRAYSIZE(generalPath))generalPath[0]=0;
    generalCurrent=generalRead(NULL);
    WCHAR command[MAX_PATH];
    if(generalCurrent.status!=START_CURRENT&&!generalCommand(command,TRUE))generalCurrent.status=START_LONG;
    if(!mainWnd)return;
    for(int k=0;k<3;k++)SetDlgItemTextW(mainWnd,SCENARIO+k,scenarioWord(SC_CHAT+k));
    SetDlgItemTextW(mainWnd,GENERAL_DETAILS,scenarioWord(SC_DETAILS));
    SetDlgItemTextW(mainWnd,GENERAL_TRANSFER,scenarioWord(SC_INI));
    SetDlgItemTextW(mainWnd,SMART_GUIDES,scenarioWord(SC_GUIDES));
    if(generalCurrent.status>=START_OTHER)generalDetails=TRUE;
    SetDlgItemTextW(mainWnd,GENERAL_ENABLED,generalText(1));
    SetDlgItemTextW(mainWnd,GENERAL_IMPORT,iniWord(INI_IMPORT));
    SetDlgItemTextW(mainWnd,GENERAL_EXPORT,iniWord(INI_EXPORT));
    SetDlgItemTextW(mainWnd,GENERAL_TIPS,discovery(GUIDE_LABEL));
    SetDlgItemTextW(mainWnd,GENERAL_TRAY,generalText(4));
    SetDlgItemTextW(mainWnd,GENERAL_WINDOW,generalText(5));
    EnableWindow(GetDlgItem(mainWnd,GENERAL_ENABLED),generalCurrent.status<=START_OTHER);
    EnableWindow(GetDlgItem(mainWnd,GENERAL_TRAY),generalCurrent.status==START_CURRENT);
    EnableWindow(GetDlgItem(mainWnd,GENERAL_WINDOW),generalCurrent.status==START_CURRENT);
}
static int generalInset(void){return generalDetails?0:102;}
static BOOL generalPlace(int id,int *x,int *y,int *width,int *height){
    int span=ui.right-ui.left,delta=generalInset();
    if(isScenario(id)){
        int k=id-SCENARIO;
        *x=ui.left+MulDiv(span+10,k,3);*width=ui.left+MulDiv(span+10,k+1,3)-10-*x;
        *height=94;*y=144;return TRUE;
    }
    if(id==GENERAL_DETAILS||id==GENERAL_TRANSFER){
        *width=span-(id==GENERAL_DETAILS?128:0);*height=34;*x=ui.left;
        *y=id==GENERAL_DETAILS?385:592-delta;return TRUE;
    }
    if(id==GENERAL_IMPORT||id==GENERAL_EXPORT){
        *width=(span-12)/2;*height=34;*y=635-delta;
        *x=id==GENERAL_IMPORT?ui.left:ui.right-*width;return transferDetails;
    }
    if(id==GENERAL_TIPS){*width=56;*height=30;*x=ui.right-56;*y=538-delta;return TRUE;}
    if(id==GENERAL_ENABLED){*width=56;*height=30;*x=ui.right-56;*y=252;return TRUE;}
    if(id==GENERAL_REFRESH){*width=116;*height=32;*x=ui.right-116;*y=386;return TRUE;}
    if(id!=GENERAL_TRAY&&id!=GENERAL_WINDOW)return FALSE;
    *width=(span-12)/2;*height=80;*y=295;
    *x=id==GENERAL_TRAY?ui.left:ui.right-*width;
    return TRUE;
}
static void generalPaint(HDC d){
    int left=ui.left,right=ui.right,width=right-left,state=generalCurrent.status;
    static const LPCWSTR stages[][LANG_COUNT]={
        {L"Кадр",L"Frame",L"Bild",L"Captura",L"Image",L"帧"},
        {L"Буфер",L"Clipboard",L"Ablage",L"Portapapeles",L"Presse-papiers",L"剪贴板"},
        {L"Миниатюра",L"Preview",L"Vorschau",L"Miniatura",L"Aperçu",L"预览"},
        {L"Файл",L"File",L"Datei",L"Archivo",L"Fichier",L"文件"}
    };
    WCHAR line[240]={0},part[56];
    ULONGLONG values[]={recentTimes.frame,recentTimes.clipboard,recentTimes.png,recentTimes.preview,recentTimes.saved};
    for(int i=0;i<5;i++)if(values[i]){
        LPCWSTR name=i==2?L"PNG":stages[i>2?i-1:i][currentLanguage];
        StringCchPrintfW(part,56,L"%s%s %.1f %s",*line?L"   ·   ":L"",name,values[i]/1000.,currentLanguage?L"ms":L"мс");
        StringCchCatW(line,240,part);
    }
    if(*line)textAt(d,left,682,width,25,line,ui.small,ui.dim,0);
    int delta=generalInset();
    textAt(d,left,108,width-176,29,scenarioWord(SC_TITLE),ui.heading,ui.fg,0);
    textAt(d,right-180,108,180,29,scenarioWord(SC_HINT),ui.small,ui.dim,DT_RIGHT);
    formCard(d,243,49);
    textAt(d,left,246,width-68,22,generalText(1),ui.body,ui.fg,0);
    textAt(d,left,267,width-68,21,generalText(2),ui.small,ui.dim,0);
    formCard(d,521-delta,62);
    textAt(d,left,527-delta,width-68,24,discovery(GUIDE_LABEL),ui.body,ui.fg,0);
    textAt(d,left,551-delta,width-68,25,discovery(GUIDE_EXPLAIN),ui.small,ui.dim,0);
    if(!generalDetails)return;
    RECT path={u(left),u(424),u(right),u(447)};
    HFONT old=SelectObject(d,ui.body);SetBkMode(d,TRANSPARENT);SetTextColor(d,ui.fg);
    DrawTextW(d,generalPath,-1,&path,DT_VCENTER|DT_SINGLELINE|DT_PATH_ELLIPSIS|DT_NOPREFIX);
    int hint=generalNotice?generalNotice:state==START_OTHER?10:state==START_FOREIGN?12:
        state==START_UNREADABLE?13:state==START_LONG?15:state==START_CURRENT?17:9;
    RECT note={u(left),u(448),u(right),u(514)};
    SelectObject(d,ui.small);
    SetTextColor(d,(generalNotice||state>=START_OTHER)?ui.accent:ui.dim);
    DrawTextW(d,generalText(hint),-1,&note,DT_LEFT|DT_WORDBREAK|DT_NOPREFIX);
    if(!generalNotice&&state==START_OTHER){
        RECT prior={u(left),u(484),u(right),u(514)};
        SetTextColor(d,ui.dim);
        DrawTextW(d,generalCurrent.exe,-1,&prior,DT_SINGLELINE|DT_PATH_ELLIPSIS|DT_NOPREFIX);
    }
    SelectObject(d,old);
}
static BOOL generalDraw(HDC dc,int id,int w,int h,BOOL hover){
    BOOL enabled=generalCurrent.status==START_CURRENT;
    if(isScenario(id)){
        int k=id-SCENARIO;
        const LPCWSTR icon[]={L"common/copy",L"sharey/tool-text",L"sharey/capture-video"};
        LPCWSTR fallback[]={L"\xE8C8",L"\xE70F",L"\xE714"};
        buttonBox(dc,0,0,w,h,radiusFor(22),hover?mix(ui.fill,ui.accent,12):ui.fill,hover?ui.activePage:ui.edge,FALSE);
        if(!utilityIcon(dc,icon[k],u(12),u(10),u(16),ui.ink))
            textAt(dc,10,8,20,20,fallback[k],ui.symbol,ui.ink,DT_CENTER);
        textAt(dc,w-32,8,24,21,L"\xE72A",ui.symbol,hover?ui.activePage:ui.dim,DT_CENTER);
        textAt(dc,12,30,w-22,22,scenarioWord(SC_CHAT+k),w<170?ui.small:ui.heading,ui.fg,0);
        textAt(dc,12,51,w-18,19,scenarioWord(SC_CHAT_INFO+k),ui.small,ui.dim,0);
        textAt(dc,12,69,w-18,19,scenarioWord(SC_CHAT_SUB+k),ui.small,ui.dim,0);
        return TRUE;
    }
    if(id==GENERAL_DETAILS||id==GENERAL_TRANSFER){
        BOOL first=id==GENERAL_DETAILS,open=first?generalDetails:transferDetails;
        LPCWSTR note=open?formWord(FR_HIDE):first?generalText(8):L"INI";
        foldButton(dc,w,h,first?scenarioWord(SC_DETAILS):scenarioWord(SC_INI),note,open,hover);
        return TRUE;
    }
    if(id==GENERAL_ENABLED||id==GENERAL_TIPS){
        if(id==GENERAL_TIPS)enabled=!ui.edit.hideTips;
        int index=(int)GetWindowLongPtrW(GetDlgItem(mainWnd,id),GWLP_USERDATA)-1;
        if(index>=0&&index<ui.n)drawSwitch(dc,index,enabled,controlMotion(index,FALSE,hover));
        return TRUE;
    }
    if(id==GENERAL_REFRESH||id==GENERAL_IMPORT||id==GENERAL_EXPORT){
        buttonBox(dc,0,0,w,h,radiusFor(h),hover?ui.hi:ui.fill,ui.edge,FALSE);
        textAt(dc,6,0,w-12,h,id==GENERAL_REFRESH?T(111):iniWord(id==GENERAL_IMPORT?INI_IMPORT:INI_EXPORT),ui.body,ui.fg,DT_CENTER);return TRUE;
    }
    if(id!=GENERAL_TRAY&&id!=GENERAL_WINDOW)return FALSE;
    BOOL window=id==GENERAL_WINDOW,selected=enabled&&window==generalCurrent.window;
    COLORREF fill=enabled?(hover?ui.hi:ui.fill):ui.flat;
    COLORREF ink=enabled?ui.fg:ui.dim;
    if(selected)fill=mix(fill,ui.accent,12);
    buttonBox(dc,0,0,w,h,radiusFor(h),fill,selected?ui.accent:ui.edge,selected);
    // Two small window diagrams, drawn directly with the active palette.
    COLORREF edge=mix(fill,ink,48),mark=selected?ui.accent:mix(fill,ink,78);
    glyphBox(dc,15,24,47,32,4,ui.bg,edge);
    drawRect(dc,17,48,43,1,edge);
    if(window){
        glyphBox(dc,22,29,33,15,2,ui.fill,mark);
        drawRect(dc,24,33,29,1,mark);drawRect(dc,29,34,1,9,mark);
    }else glyphBox(dc,50,50,4,4,2,mark,mark);
    labelAt(dc,76,14,w-87,24,generalText(window?5:4),ink,0);
    textAt(dc,76,39,w-87,23,generalText(window?7:6),ui.small,enabled?ui.dim:mix(fill,ink,85),0);
    return TRUE;
}
static void generalAction(HWND w,int id){
    if(!mainWnd||w!=mainWnd||ui.tab!=12||ui.busy||ui.committing)return;
    if(id==GENERAL_REFRESH){generalEnter();moveItems();return;}
    BOOL active=generalCurrent.status==START_CURRENT,replace=generalCurrent.status==START_OTHER;
    if(id!=GENERAL_ENABLED&&id!=GENERAL_TRAY&&id!=GENERAL_WINDOW)return;
    if((id!=GENERAL_ENABLED&&!active)||generalCurrent.status>START_OTHER)return;
    BOOL enable=id!=GENERAL_ENABLED||!active;
    BOOL window=id==GENERAL_WINDOW||(id==GENERAL_ENABLED&&replace&&generalCurrent.window);
    if(active&&enable&&window==generalCurrent.window)return;
    if(replace){
        WCHAR message[MAX_PATH*2+256];
        StringCchPrintfW(message,ARRAYSIZE(message),generalText(11),generalCurrent.exe,generalPath);
        if(testing?!generalTest.confirm:MessageBoxW(w,message,NAME,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
        if(mainWnd!=w||ui.tab!=12)return;
    }
    LONG result=generalWrite(enable,window,replace);
    generalEnter();
    if(result!=ERROR_SUCCESS)generalNotice=result==ERROR_RETRY?16:result==ERROR_FILENAME_EXCED_RANGE?15:14;
    if(generalNotice)generalDetails=TRUE;
    moveItems();
}
