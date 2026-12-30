#pragma once
// Portable, versioned appearance presets. Never serialize an entire Settings,
// read an external profile with the Win32 INI APIs or follow file references.
#include <commdlg.h>

enum { LOOK_LOAD, LOOK_SAVE, LOOK_INVALID, LOOK_LOCAL, LOOK_READ, LOOK_WRITE, LOOK_DIALOG, LOOK_FONT, LOOK_COUNT };
static LPCWSTR lookText(int id){
    static const LPCWSTR text[LOOK_COUNT][LANG_COUNT]={
        {L"Импорт оформления",L"Import appearance",L"Design importieren",L"Importar apariencia",L"Importer l’apparence",L"导入外观"},
        {L"Экспорт оформления",L"Export appearance",L"Design exportieren",L"Exportar apariencia",L"Exporter l’apparence",L"导出外观"},
        {L"Файл оформления повреждён или имеет другой формат. Настройки не изменены.",
         L"The appearance file is damaged or unsupported. Settings were not changed.",
         L"Die Designdatei ist beschädigt oder nicht kompatibel. Die Einstellungen bleiben unverändert.",
         L"El archivo de apariencia está dañado o no es compatible. No se han cambiado los ajustes.",
         L"Le fichier d’apparence est endommagé ou incompatible. Les réglages restent inchangés.",
         L"外观文件已损坏或格式不受支持。设置未更改。"},
        {L"Выберите локальный файл .ini. Сетевые пути, ссылки и файл настроек программы не поддерживаются.",
         L"Choose a local .ini file. Network paths, links and the app settings file are not supported.",
         L"Wählen Sie eine lokale INI-Datei. Netzwerkpfade, Verknüpfungen und die Einstellungsdatei der App werden nicht unterstützt.",
         L"Elija un archivo .ini local. No se admiten rutas de red, enlaces ni el archivo de configuración de la aplicación.",
         L"Choisissez un fichier .ini local. Les chemins réseau, les liens et le fichier de configuration de l’application sont exclus.",
         L"请选择本地 .ini 文件。不支持网络路径、链接或应用设置文件。"},
        {L"Не удалось прочитать файл оформления.",L"Could not read the appearance file.",L"Die Designdatei konnte nicht gelesen werden.",
         L"No se pudo leer el archivo de apariencia.",L"Impossible de lire le fichier d’apparence.",L"无法读取外观文件。"},
        {L"Не удалось сохранить оформление. Проверьте имя файла и доступ к папке.",
         L"Could not export the appearance. Check the file name and folder permissions.",
         L"Das Design konnte nicht gespeichert werden. Prüfen Sie den Dateinamen und die Ordnerberechtigungen.",
         L"No se pudo guardar la apariencia. Compruebe el nombre del archivo y los permisos de la carpeta.",
         L"Impossible d’enregistrer l’apparence. Vérifiez le nom du fichier et les droits sur le dossier.",
         L"无法导出外观。请检查文件名和文件夹权限。"},
        {L"Не удалось открыть окно выбора файла.",L"Could not open the file dialog.",L"Der Dateidialog konnte nicht geöffnet werden.",
         L"No se pudo abrir el cuadro de selección de archivos.",L"Impossible d’ouvrir la fenêtre de sélection de fichier.",L"无法打开文件选择窗口。"},
        {L"Шрифт из файла не установлен. Вместо него будет использован Segoe UI.",
         L"The specified font is not installed. Segoe UI will be used.",
         L"Die angegebene Schriftart ist nicht installiert. Es wird Segoe UI verwendet.",
         L"La fuente indicada no está instalada. Se usará Segoe UI.",
         L"La police indiquée n’est pas installée. Segoe UI sera utilisée.",
         L"未安装指定字体，将使用 Segoe UI。"}
    };
    return text[id][currentLanguage<LANG_COUNT?currentLanguage:1];
}

// Keep this list explicit: adding an app preference must never make it public.
#include "../shared/AppearanceFields.h"
// The active palette stays in the original fields. Preserve which side it
// belongs to even when exporting on a PC with a different Windows theme.
enum { LOOK_CAP=4096, LOOK_FIELDS=ARRAYSIZE(lookFields), LOOK_SIDE=LOOK_FIELDS,
       LOOK_HAS_OTHER, LOOK_OTHER, LOOK_V2=LOOK_OTHER+ARRAYSIZE(paletteKeys),
       LOOK_TOTAL=LOOK_V2+ARRAYSIZE(roleKeys) };
_Static_assert(ARRAYSIZE(otherKeys)==ARRAYSIZE(paletteKeys),"Invalid palette key count");
_Static_assert(ARRAYSIZE(((Settings*)0)->other)==ARRAYSIZE(paletteKeys),"Invalid palette length");
static const char lookHeader[]="[ShareY.Appearance.v1]";
static const char priorLookHeader[]="[ShareX-Lite.Appearance.v1]";
static const char lookHeader2[]="[ShareY.Appearance.v2]";

static const char lookHeader3[]="[ShareY.Appearance.v3]";
static LPCWSTR lookKey(int i){
    if(i>=LOOK_V2)return roleKeys[i-LOOK_V2];
    if(i<LOOK_FIELDS)return meta[lookFields[i]].key;
    if(i==LOOK_SIDE)return L"PaletteSide";
    if(i==LOOK_HAS_OTHER)return L"HasOtherPalette";
    return otherKeys[i-LOOK_OTHER];
}
static BOOL lookValueValid(int i,int value){
    if(i>=LOOK_V2)return validRole(i-LOOK_V2,value);
    if(i==LOOK_SIDE)return value==1||value==2;
    if(i==LOOK_HAS_OTHER)return value==0||value==1;
    int k=i<LOOK_FIELDS?lookFields[i]:paletteKeys[i-LOOK_OTHER];
    return value>=meta[k].min&&value<=meta[k].max;
}

static int lookEncode(const Settings *s,char *bytes,size_t cap){
    if((!s->side&&s->hasOther)||(s->side&&s->v[MODE]&&s->side!=s->v[MODE]))return 0;
    ThemeExtras extra=s->theme;
    BOOL extended=memcmp(&extra,&(ThemeExtras){0},sizeof(extra))!=0;
    if(extended&&!s->side)return 0;
    int count=extended?LOOK_TOTAL:!s->side?LOOK_FIELDS:s->hasOther?LOOK_V2:LOOK_OTHER;
    if(FAILED(StringCchPrintfA(bytes,cap,"%s\r\n",extended?lookHeader3:s->side?lookHeader2:lookHeader)))return 0;
    size_t n=strlen(bytes);
    for(int i=0;i<count;i++){
        if(i<LOOK_FIELDS&&i>=LOOK_FIELDS-3&&s->v[lookFields[i]]==meta[lookFields[i]].def)continue;
        if(i>=LOOK_OTHER&&i<LOOK_V2&&!s->hasOther)continue;
        int v=i>=LOOK_V2?*roleField(&extra,i-LOOK_V2):i<LOOK_FIELDS?s->v[lookFields[i]]:i==LOOK_SIDE?s->side:
              i==LOOK_HAS_OTHER?s->hasOther:s->other[i-LOOK_OTHER];
        if(i<LOOK_FIELDS&&(lookFields[i]==FACE_OPT||lookFields[i]==HEAD_FACE)&&isLocalFace(v))v=meta[lookFields[i]].def;
        if(!lookValueValid(i,v))return 0;
        char key[48];
        if(!WideCharToMultiByte(CP_UTF8,0,lookKey(i),-1,key,ARRAYSIZE(key),NULL,NULL))return 0;
        if(FAILED(StringCchPrintfA(bytes+n,cap-n,"%s=%d\r\n",key,v)))return 0;
        n+=strlen(bytes+n);
    }
    for(int j=0;j<2;j++){
        int id=s->v[fontRoles[j]];
        if(!isLocalFace(id))continue;
        if(FAILED(StringCchPrintfA(bytes+n,cap-n,"%ls=%ls\r\n",fontHashKeys[j],localFaces[id-FIRST_USER_FACE].hash)))return 0;
        n+=strlen(bytes+n);
    }
    if(s->fillOnly&&FAILED(StringCchCatA(bytes,cap,"FillOnly=1\r\n")))return 0;
    if(s->raised&&FAILED(StringCchCatA(bytes,cap,"RaisedButtons=1\r\n")))return 0;
    return (int)strlen(bytes);
}

// ASCII keys and decimal integers, with optional UTF-8 BOM. Reject unknown,
// repeated or missing keys, extra sections, NULs, overflow and trailing junk.
// Parsing has no side effects until all values have been checked.
static BOOL lookDecode(const char *bytes,size_t length,Settings *next){
    if(!length||length>LOOK_CAP)return FALSE;
    const char *p=bytes,*end=bytes+length;
    if(length>=3&&!memcmp(p,"\xEF\xBB\xBF",3))p+=3;
    WCHAR refs[2][65]={{0}};
    BOOL seen[LOOK_TOTAL]={0},raised=FALSE,fillOnly=FALSE;
    int values[LOOK_TOTAL]={0},limit=0;
    while(p<end){
        const char *begin=p;
        while(p<end&&*p!='\n'&&*p!='\r'){
            if((unsigned char)*p<32||(unsigned char)*p>126)return FALSE;
            p++;
        }
        const char *stop=p;
        if(p<end&&*p=='\r'){
            p++;
            if(p==end||*p!='\n')return FALSE;
        }
        if(p<end)p++;
        if(stop==begin)continue;
        if(!limit){
            size_t len=(size_t)(stop-begin);
            if(len==sizeof(lookHeader3)-1&&!memcmp(begin,lookHeader3,len))limit=LOOK_TOTAL;
            else if(len==sizeof(lookHeader2)-1&&!memcmp(begin,lookHeader2,len))limit=LOOK_V2;
            else if((len==sizeof(lookHeader)-1&&!memcmp(begin,lookHeader,len))||
                    (len==sizeof(priorLookHeader)-1&&!memcmp(begin,priorLookHeader,len)))limit=LOOK_FIELDS;
            else return FALSE;
            continue;
        }
        const char *eq=memchr(begin,'=',(size_t)(stop-begin));
        if(!eq||eq==begin||eq+1==stop)return FALSE;
        if(stop-begin==10&&!memcmp(begin,"FillOnly=1",10)){
            if(fillOnly)return FALSE;
            fillOnly=TRUE;continue;
        }
        if(stop-begin==15&&!memcmp(begin,"RaisedButtons=1",15)){
            if(raised)return FALSE;
            raised=TRUE;continue;
        }
        int role=-1;
        for(int j=0;j<2;j++){
            LPCWSTR key=fontHashKeys[j];const char *s=begin;
            while(s<eq&&*key==(WCHAR)(unsigned char)*s){s++;key++;}
            if(s==eq&&!*key){role=j;break;}
        }
        if(role>=0){
            if(refs[role][0]||stop-eq-1!=64)return FALSE;
            for(int k=0;k<64;k++)refs[role][k]=(unsigned char)eq[1+k];
            if(!fontHashValid(refs[role]))return FALSE;
            continue;
        }
        int idx=0;
        for(;idx<limit;idx++){
            LPCWSTR key=lookKey(idx);
            const char *s=begin;
            while(s<eq&&*key==(WCHAR)(unsigned char)*s){s++;key++;}
            if(s==eq&&!*key)break;
        }
        if(idx==limit||seen[idx])return FALSE;
        const char *q=eq+1;
        BOOL negative=*q=='-';
        if(negative)q++;
        if(q==stop||stop-q>9)return FALSE;
        int v=0;
        for(;q<stop;q++){
            if(*q<'0'||*q>'9')return FALSE;
            v=v*10+(*q-'0');
        }
        if(negative)v=-v;
        if(!lookValueValid(idx,v))return FALSE;
        values[idx]=v;seen[idx]=TRUE;
    }
    // A second palette is all-or-nothing. Neither legacy imports nor v2
    // imports of a single palette may inherit stale colors from this PC.
    if(!limit)return FALSE;
    // Older appearance files use one family for both roles.
    for(int i=LOOK_FIELDS-3;i<LOOK_FIELDS;i++)if(!seen[i]){values[i]=meta[lookFields[i]].def;seen[i]=TRUE;}
    for(int i=0;i<limit;i++)if(seen[i]!=(i<LOOK_OTHER||i>=LOOK_V2||values[LOOK_HAS_OTHER]))return FALSE;
    for(int i=0;i<LOOK_FIELDS;i++)
        if(lookFields[i]==MODE&&values[i]&&values[LOOK_SIDE]&&values[LOOK_SIDE]!=values[i])return FALSE;
    for(int i=0;i<LOOK_FIELDS;i++)next->v[lookFields[i]]=values[i];
    next->raised=raised;next->fillOnly=fillOnly;
    // Imported themes set geometry only. Keep the local last-used manual
    // radius when an imported theme specifies a preset.
    syncRadiusChoice(next,FALSE);
    for(int j=0;j<2;j++)if(refs[j][0]){
        int face=resolveLocalFace(refs[j]);next->v[fontRoles[j]]=face>=0?face:meta[fontRoles[j]].def;
    }
    // Keep the indices of surviving families stable when loading older themes.
    if(next->v[HEAD_FACE]==23)next->v[HEAD_FACE]=-1;
    if(next->v[FACE_OPT]==23)next->v[FACE_OPT]=0;
    for(int i=LOOK_V2;i<LOOK_TOTAL;i++)*roleField(&next->theme,i-LOOK_V2)=values[i];
    next->side=values[LOOK_SIDE];
    next->hasOther=values[LOOK_HAS_OTHER];
    memcpy(next->other,values+LOOK_OTHER,sizeof(next->other));
    return TRUE;
}

// Refuse UNC and device namespaces, mapped network drives, alternate streams
// and reparse points (including ancestor directories). No shell links.
static BOOL lookLocalFile(LPCWSTR path,BOOL save){
    if(!path||!((path[0]>=L'A'&&path[0]<=L'Z')||(path[0]>=L'a'&&path[0]<=L'z'))||
       path[1]!=L':'||path[2]!=L'\\'||wcspbrk(path+3,L"/:*?\"<>|"))return FALSE;
    size_t n=wcslen(path);
    if(n<8||n>=MAX_PATH||_wcsicmp(path+n-4,L".ini")||!_wcsicmp(path,ini))return FALSE;
    WCHAR drive[]={path[0],L':',L'\\',0};
    UINT type=GetDriveTypeW(drive);
    if(type!=DRIVE_FIXED&&type!=DRIVE_REMOVABLE&&type!=DRIVE_RAMDISK)return FALSE;
    WCHAR part[MAX_PATH];
    StringCchCopyW(part,ARRAYSIZE(part),path);
    for(WCHAR *start=part+3;;){
        WCHAR *slash=wcschr(start,L'\\');
        if(slash)*slash=0;
        size_t len=wcslen(start);
        if(!len||start[len-1]==L'.'||start[len-1]==L' ')return FALSE;
        DWORD attrs=GetFileAttributesW(part);
        if(attrs==INVALID_FILE_ATTRIBUTES)return save&&!slash&&GetLastError()==ERROR_FILE_NOT_FOUND;
        if(attrs&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DEVICE))return FALSE;
        if(!slash){
            WCHAR full[MAX_PATH];
            DWORD m=GetLongPathNameW(part,full,MAX_PATH);
            return !(attrs&FILE_ATTRIBUTE_DIRECTORY)&&m>0&&m<MAX_PATH&&_wcsicmp(full,ini);
        }
        if(!(attrs&FILE_ATTRIBUTE_DIRECTORY))return FALSE;
        *slash=L'\\';start=slash+1;
    }
}
static BOOL pickLocalIni(HWND w,BOOL save,WCHAR *path,LPCWSTR title){
    WCHAR filter[160]={0};
    StringCchPrintfW(filter,ARRAYSIZE(filter),L"%ls (*.ini)",title);
    size_t used=wcslen(filter)+1;
    StringCchCopyW(filter+used,ARRAYSIZE(filter)-used,L"*.ini");
    OPENFILENAMEW dlg={0};dlg.lStructSize=sizeof(dlg);dlg.hwndOwner=w;
    dlg.lpstrFile=path;dlg.nMaxFile=MAX_PATH;dlg.lpstrDefExt=L"ini";
    dlg.lpstrFilter=filter;dlg.lpstrTitle=title;dlg.nFilterIndex=1;
    dlg.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_NONETWORKBUTTON|
              OFN_HIDEREADONLY|OFN_DONTADDTORECENT|OFN_NODEREFERENCELINKS|
              (save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(!(save?GetSaveFileNameW(&dlg):GetOpenFileNameW(&dlg))){
        if(CommDlgExtendedError())report(w,lookText(LOOK_DIALOG));
        return FALSE;
    }
    if(!lookLocalFile(path,save)){report(w,lookText(LOOK_LOCAL));return FALSE;}
    return TRUE;
}

static BOOL lookPickFile(HWND w,BOOL save,WCHAR *path){
    return pickLocalIni(w,save,path,lookText(save?LOOK_SAVE:LOOK_LOAD));
}
static BOOL loadLook(HWND w,Settings *next){
    WCHAR path[MAX_PATH]=L"";
    if(!lookPickFile(w,FALSE,path))return FALSE;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(file==INVALID_HANDLE_VALUE){report(w,lookText(LOOK_READ));return FALSE;}
    char bytes[LOOK_CAP+1];
    DWORD n=0;
    BY_HANDLE_FILE_INFORMATION info;
    BOOL ok=GetFileType(file)==FILE_TYPE_DISK&&GetFileInformationByHandle(file,&info)&&
            !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))&&
            ReadFile(file,bytes,sizeof(bytes),&n,NULL);
    CloseHandle(file);
    if(!ok){report(w,lookText(LOOK_READ));return FALSE;}
    if(!lookDecode(bytes,n,next)){report(w,lookText(LOOK_INVALID));return FALSE;}
    syncPaletteSide(next);
    if(next->v[HEAD_FACE]>=0){
        HDC dc=GetDC(w);BOOL found=dc&&faceAvailable(dc,next->v[HEAD_FACE]);if(dc)ReleaseDC(w,dc);
        if(!found){next->v[HEAD_FACE]=-1;report(w,lookText(LOOK_FONT));}
    }
    if(next->v[FACE_OPT]){
        HDC dc=GetDC(w);
        BOOL found=dc&&faceAvailable(dc,next->v[FACE_OPT]);
        if(dc)ReleaseDC(w,dc);
        if(!found){next->v[FACE_OPT]=0;report(w,lookText(LOOK_FONT));}
    }
    return TRUE;
}

// Create a sibling file first. A failed write must not truncate the old preset.
static BOOL lookWriteFile(LPCWSTR path,const char *bytes,DWORD length){
    WCHAR tmp[MAX_PATH];
    if(FAILED(StringCchCopyW(tmp,ARRAYSIZE(tmp),path)))return FALSE;
    WCHAR *leaf=wcsrchr(tmp,L'\\');
    if(!leaf)return FALSE;
    leaf++;
    if(FAILED(StringCchPrintfW(leaf,ARRAYSIZE(tmp)-(size_t)(leaf-tmp),L"~sxl%08lx%08lx.tmp",
                               GetCurrentProcessId(),(DWORD)GetTickCount64())))return FALSE;
    HANDLE file=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)return FALSE;
    DWORD written=0;
    BOOL ok=WriteFile(file,bytes,length,&written,NULL)&&written==length&&FlushFileBuffers(file);
    if(!CloseHandle(file))ok=FALSE;
    if(ok&&MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return TRUE;
    DeleteFileW(tmp);
    return FALSE;
}
static void saveLook(HWND w,const Settings *current){
    char bytes[LOOK_CAP];
    int n=lookEncode(current,bytes,sizeof(bytes));
    if(!n){report(w,lookText(LOOK_WRITE));return;}
    WCHAR path[MAX_PATH]=L"ShareY.ini";
    if(!lookPickFile(w,TRUE,path))return;
    if(!lookWriteFile(path,bytes,(DWORD)n))report(w,lookText(LOOK_WRITE));
}

// In-memory only. No profile access, file picker, message box or font lookup.
static BOOL lookSelfTest(void){
    Settings original={0},source={0},expected={0},result={0};
    StringCchCopyW(source.folder,MAX_PATH,L"D:\\PRIVATE_DO_NOT_EXPORT");
    StringCchCopyW(original.folder,MAX_PATH,L"C:\\UNCHANGED");
    for(int i=0;i<NSET;i++){source.v[i]=meta[i].max;original.v[i]=meta[i].min;}
    source.v[RADIUS]=-1;source.v[ACCENT]=0x123456;
    source.fillOnly=TRUE;source.raised=TRUE;source.roundWindow=TRUE;
    expected=original;
    expected.fillOnly=source.fillOnly;expected.raised=source.raised;
    for(int i=0;i<LOOK_FIELDS;i++)expected.v[lookFields[i]]=source.v[lookFields[i]];
    char data[LOOK_CAP+1],bad[LOOK_CAP+1];
    int n=lookEncode(&source,data,sizeof(data));
    if(!n||strstr(data,"PRIVATE")||strstr(data,"Folder=")||strstr(data,"Language")||
       strstr(data,"ExportScale=")||strstr(data,"CaptureSound=")||strstr(data,"HDR="))return FALSE;
    result=original;
    if(!lookDecode(data,(size_t)n,&result)||memcmp(&result,&expected,sizeof(result)))return FALSE;
    if(strncmp(data,lookHeader,sizeof(lookHeader)-1)||
       FAILED(StringCchPrintfA(bad,sizeof(bad),"%s%s",priorLookHeader,data+sizeof(lookHeader)-1)))return FALSE;
    result=original;result.side=2;result.hasOther=TRUE;result.other[2]=123;
    if(!lookDecode(bad,strlen(bad),&result)||memcmp(&result,&expected,sizeof(result)))return FALSE;
    result=original;
    if(lookDecode(data,(size_t)n/2,&result)||lookDecode(data,LOOK_CAP+1,&result))return FALSE;
    static const char *const extras[]={"Scale=100","[Lite]","Folder=private","Include=other.ini",
                                      "Theme=999999999999999","PaletteSide=1","OtherAccent=0"};
    for(unsigned i=0;i<ARRAYSIZE(extras);i++){
        if(FAILED(StringCchPrintfA(bad,sizeof(bad),"%s%s",data,extras[i]))||
           lookDecode(bad,strlen(bad),&result))return FALSE;
    }
    memcpy(bad,data,(size_t)n);
    bad[n-2]=0;
    if(lookDecode(bad,(size_t)n,&result))return FALSE;
    char *scale=strstr(data,"Scale=200");
    if(!scale)return FALSE;
    scale[6]='9';
    if(lookDecode(data,(size_t)n,&result)||memcmp(&result,&original,sizeof(result)))return FALSE;

    // Test both Windows and explicit modes without consulting the registry.
    for(int side=1;side<=2;side++)for(int automatic=0;automatic<=1;automatic++){
        expected.side=side;expected.v[MODE]=automatic?0:side;
        expected.hasOther=TRUE;
        expected.other[0]=3;expected.other[1]=0;expected.other[2]=0xFFFFFF;expected.other[3]=16777216;
        n=lookEncode(&expected,data,sizeof(data));
        result=original;
        if(!n||strncmp(data,lookHeader2,sizeof(lookHeader2)-1)||!lookDecode(data,(size_t)n,&result)||
           memcmp(&result,&expected,sizeof(result)))return FALSE;
    }
    result=original;
    static const struct {const char *from,*to;} invalid[]={
        {"PaletteSide=2","PaletteSide=0"},{"PaletteSide=2","PaletteSide=3"},
        {"Mode=0","Mode=1"},{"HasOtherPalette=1","HasOtherPalette=2"},
        {"HasOtherPalette=1","HasOtherPalette=0"},{"PaletteSide=2\r\n",""},
        {"HasOtherPalette=1\r\n",""},{"OtherTheme=3\r\n",""},
        {"OtherTheme=3","OtherTheme=999999999"},{"OtherBackground=0","OtherBackground=-1"},
        {"OtherForeground=16777215","OtherForeground=16777217"},{"OtherAccent=16777216","OtherAccent=16777217"},
        {"OtherAccent=16777216","OtherAccent=1\r\nOtherAccent=2"},{"OtherAccent=16777216","OtherAccent=1x"}
    };
    for(unsigned i=0;i<ARRAYSIZE(invalid);i++){
        const char *at=strstr(data,invalid[i].from);
        if(!at)return FALSE;
        size_t prefix=(size_t)(at-data);
        memcpy(bad,data,prefix);
        if(FAILED(StringCchPrintfA(bad+prefix,sizeof(bad)-prefix,"%s%s",invalid[i].to,at+strlen(invalid[i].from)))||
           lookDecode(bad,strlen(bad),&result)||memcmp(&result,&original,sizeof(result)))return FALSE;
    }
    Settings retired=expected;retired.v[HEAD_FACE]=23;
    int legacyLength=lookEncode(&retired,data,sizeof(data));
    if(!legacyLength||!lookDecode(data,(size_t)legacyLength,&result)||result.v[HEAD_FACE]!=-1)return FALSE;
    expected.other[0]=-1;
    if(lookEncode(&expected,data,sizeof(data)))return FALSE;
    expected.side=0;
    if(lookEncode(&expected,data,sizeof(data)))return FALSE;
    expected.side=1;expected.hasOther=FALSE;
    result=expected;result.hasOther=TRUE;
    n=lookEncode(&expected,data,sizeof(data));
    ZeroMemory(expected.other,sizeof(expected.other));
    if(!n||strstr(data,"OtherTheme=")||!lookDecode(data,(size_t)n,&result)||
       memcmp(&result,&expected,sizeof(result)))return FALSE;
    return TRUE;
}

