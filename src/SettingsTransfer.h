#pragma once
#include "../shared/SettingsINI.h"

// Only the explicit interchange fields cross the platform boundary.
static int encodeSettings(const Settings *s,const BarPrefs *bar,char *bytes,size_t cap){
    int fields[SY_INI_COUNT]={0};
    for(int i=0;i<NSET;i++)fields[i]=s->v[i];
    fields[SY_INI_BAR_RADIUS]=bar->link?-1:bar->radius;
    fields[SY_INI_CONTRAST]=!!bar->contrast;
    fields[SY_INI_CLEAR]=s->after.clear;
    fields[SY_INI_SECONDS]=s->after.interval;
    fields[SY_INI_DELAY]=s->captureDelay;
    fields[SY_INI_PREVIEW]=s->after.show;
    fields[SY_INI_CORNER]=s->after.corner;
    fields[SY_INI_WIDTH]=s->after.width;
    fields[SY_INI_DISMISS]=s->after.seconds;
    for(int i=0;i<FP_COUNT;i++)fields[SY_INI_FILE+i]=s->file.part[i];
    return syIniEncode(fields,bytes,cap);
}
static BOOL decodeSettings(const BYTE *bytes,DWORD n,int *fields){
    if(!n||n>SY_INI_MAX)return FALSE;
    BOOL little=n>=2&&bytes[0]==255&&bytes[1]==254;
    BOOL big=n>=2&&bytes[0]==254&&bytes[1]==255;
    if(!little&&!big){
        if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)bytes,n,NULL,0))return FALSE;
        return syIniParse((const char*)bytes,n,cfg.v[SAVE],cfg.v[COPY],fields)>0;
    }
    if(n<=2||n%2)return FALSE;
    int count=(int)(n/2-1);
    WCHAR *wide=malloc(count*sizeof(WCHAR));
    if(!wide)return FALSE;
    for(int i=0;i<count;i++){
        const BYTE *p=bytes+2+i*2;
        wide[i]=big?(WCHAR)(256*p[0]+p[1]):(WCHAR)(p[0]+256*p[1]);
    }
    int length=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,count,NULL,0,NULL,NULL);
    char *utf8=length>0&&length<=SY_INI_MAX?malloc(length):NULL;
    BOOL ok=utf8&&WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,count,utf8,length,NULL,NULL)==length&&
        syIniParse(utf8,length,cfg.v[SAVE],cfg.v[COPY],fields)>0;
    free(utf8);free(wide);return ok;
}
static BOOL readSettingsFile(LPCWSTR path,int *fields){
    if(!lookLocalFile(path,FALSE))return FALSE;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(file==INVALID_HANDLE_VALUE)return FALSE;
    BY_HANDLE_FILE_INFORMATION info;
    BOOL valid=GetFileType(file)==FILE_TYPE_DISK&&GetFileInformationByHandle(file,&info)&&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))&&
        !info.nFileSizeHigh&&info.nFileSizeLow>0&&info.nFileSizeLow<=SY_INI_MAX;
    BYTE *bytes=valid?malloc(info.nFileSizeLow):NULL;
    DWORD read=0;
    BOOL ok=bytes&&ReadFile(file,bytes,info.nFileSizeLow,&read,NULL)&&read==info.nFileSizeLow;
    CloseHandle(file);
    ok=ok&&decodeSettings(bytes,read,fields);
    free(bytes);return ok;
}
static BOOL importSettings(HWND w,const int *fields){
    Settings next=cfg;
    for(int i=0;i<NSET;i++)if(i!=THEME&&fields[i]!=SY_INI_MISSING)next.v[i]=fields[i];
    // Switching mode can swap the saved palettes. Set the incoming family on
    // the resulting side without replacing local colour overrides.
    syncPaletteSide(&next);
    if(fields[THEME]!=SY_INI_MISSING)next.v[THEME]=themeVariant(fields[THEME],lightMode(&next));
    if(fields[RADIUS]!=SY_INI_MISSING&&next.v[RADIUS]!=cfg.v[RADIUS])syncRadiusChoice(&next,FALSE);
    for(int i=0;i<FP_COUNT;i++)if(fields[SY_INI_FILE+i]!=SY_INI_MISSING)next.file.part[i]=fields[SY_INI_FILE+i];
    int *extra[]={&next.after.clear,&next.after.interval,&next.captureDelay,&next.after.show,
                  &next.after.corner,&next.after.width,&next.after.seconds};
    _Static_assert(ARRAYSIZE(extra)==SY_INI_FILE-SY_INI_CLEAR,"Check settings fields");
    for(int i=0;i<(int)ARRAYSIZE(extra);i++)if(fields[SY_INI_CLEAR+i]!=SY_INI_MISSING)*extra[i]=fields[SY_INI_CLEAR+i];

    // tools.ini also holds local tool order and favourites. Keep an exact
    // rollback copy until the ordinary settings transaction has succeeded.
    WCHAR path[MAX_PATH],backup[MAX_PATH]={0};
    BOOL writeBar=fields[SY_INI_BAR_RADIUS]!=SY_INI_MISSING||fields[SY_INI_CONTRAST]!=SY_INI_MISSING;
    if(writeBar){
        if(FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\tools.ini",dataDir)))return FALSE;
        DWORD attrs=GetFileAttributesW(path);
        if(attrs!=INVALID_FILE_ATTRIBUTES){
            if((attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_READONLY))||
               !GetTempFileNameW(dataDir,L"syi",0,backup))return FALSE;
            if(!CopyFileW(path,backup,FALSE)){DeleteFileW(backup);return FALSE;}
        }else if(GetLastError()!=ERROR_FILE_NOT_FOUND&&GetLastError()!=ERROR_PATH_NOT_FOUND)return FALSE;
        BarPrefs bar;barRead(&bar);
        if(fields[SY_INI_BAR_RADIUS]!=SY_INI_MISSING){
            bar.link=fields[SY_INI_BAR_RADIUS]<0;
            bar.radius=bar.link?buttonRadius(&next):fields[SY_INI_BAR_RADIUS];
        }
        if(fields[SY_INI_CONTRAST]!=SY_INI_MISSING)bar.contrast=fields[SY_INI_CONTRAST];
        if(!barWrite(dataDir,&bar)){if(*backup)DeleteFileW(backup);return FALSE;}
    }
    if(!commitSettings(w,next)){
        if(writeBar){
            if(*backup)MoveFileExW(backup,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
            else DeleteFileW(path);
            WritePrivateProfileStringW(NULL,NULL,NULL,path);
        }
        return FALSE;
    }
    if(*backup)DeleteFileW(backup);
    BOOL busy=ui.busy;ui.busy=TRUE;
    for(int k=QUALITY;k<=THRESHOLD;k++)SetDlgItemInt(w,OPT+k,cfg.v[k],FALSE);
    SetDlgItemInt(w,OPT+EXPORT_SCALE,cfg.v[EXPORT_SCALE],FALSE);
    ui.busy=busy;
    styleUI();moveItems();return TRUE;
}
static void transferSettings(HWND w,BOOL save){
    if(!saveChanged())return;
    WCHAR path[MAX_PATH]=L"ShareY-Settings.ini";
    if(!pickLocalIni(w,save,path,iniWord(save?INI_EXPORT:INI_IMPORT))||mainWnd!=w)return;
    if(save){
        WCHAR full[MAX_PATH];
        DWORD n=GetLongPathNameW(path,full,MAX_PATH);
        if(PathIsPrefixW(dataDir,path)||(n&&n<MAX_PATH&&PathIsPrefixW(dataDir,full))){
            report(w,lookText(LOOK_LOCAL));return;
        }
        BarPrefs bar;barRead(&bar);
        char bytes[SY_INI_BUFFER];
        int length=encodeSettings(&cfg,&bar,bytes,sizeof(bytes));
        if(!length||!lookWriteFile(path,bytes,length))report(w,iniWord(INI_WRITE));
    }else{
        int fields[SY_INI_COUNT];
        if(!readSettingsFile(path,fields)){report(w,iniWord(INI_INVALID));return;}
        if(MessageBoxW(w,iniWord(INI_CONFIRM),NAME,MB_OKCANCEL|MB_ICONQUESTION)!=IDOK||mainWnd!=w)return;
        if(!importSettings(w,fields))report(w,iniWord(INI_WRITE));
        else MessageBoxW(w,iniWord(INI_DONE),NAME,MB_OK|MB_ICONINFORMATION);
    }
}
