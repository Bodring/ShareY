#pragma once
// Keep a menu snapshot independent of writes that complete in the popup loop.
// Only local media confirmed by the capture/recording worker are enrolled.
enum { RECENT_POPUP=5600, RECENT_FIRST, RECENT_LIMIT=10, RECENT_KEYS=5620 };
typedef struct { WCHAR path[RECENT_LIMIT][MAX_PATH]; int count; } RecentFiles;
static RecentFiles recentMenuFiles;
static BOOL recentPath(WCHAR *file){
    return cfg.v[HISTORY_ON]&&SUCCEEDED(StringCchPrintfW(file,MAX_PATH,L"%s\\recent-files.txt",dataDir));
}
static void recentRead(RecentFiles *list,LPCWSTR first){
    WCHAR file[MAX_PATH],lines[4097]={0};
    list->count=0;
    if(!recentPath(file))return;
    if(first&&alSafeFile(first))StringCchCopyW(list->path[list->count++],MAX_PATH,first);
    HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(h==INVALID_HANDLE_VALUE)return;
    DWORD got=0;BOOL ok=ReadFile(h,lines,sizeof(lines)-2,&got,NULL);CloseHandle(h);
    if(!ok||!got||(got&1)||got>=sizeof(lines)-2)return;
    WCHAR *next=NULL;
    for(WCHAR *p=wcstok_s(lines+(lines[0]==0xfeff),L"\r\n",&next);p&&list->count<RECENT_LIMIT;p=wcstok_s(NULL,L"\r\n",&next)){
        if(lstrlenW(p)>=MAX_PATH||!alSafeFile(p))continue;
        BOOL duplicate=FALSE;
        for(int j=0;j<list->count;j++)if(!lstrcmpiW(p,list->path[j]))duplicate=TRUE;
        if(!duplicate)StringCchCopyW(list->path[list->count++],MAX_PATH,p);
    }
}
// Screenshots already update the gallery index in the capture worker.
// Add completed recordings to the same UTF-16 list, never a second history.
static void rememberOutput(LPCWSTR path){
    WCHAR file[MAX_PATH],tmp[MAX_PATH],text[RECENT_LIMIT*(MAX_PATH+2)+2]=L"\xfeff";
    if(!recentPath(file)||!alSafeFile(path)||FAILED(StringCchPrintfW(tmp,MAX_PATH,L"%s.%lu.tmp",file,GetCurrentProcessId())))return;
    RecentFiles files;recentRead(&files,path);
    for(int i=0;i<files.count;i++){
        StringCchCatW(text,ARRAYSIZE(text),files.path[i]);StringCchCatW(text,ARRAYSIZE(text),L"\r\n");
    }
    HANDLE h=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return;
    DWORD bytes=(DWORD)(lstrlenW(text)*sizeof(WCHAR)),done=0;
    BOOL ok=WriteFile(h,text,bytes,&done,NULL)&&done==bytes;CloseHandle(h);
    if(!ok||!MoveFileExW(tmp,file,MOVEFILE_REPLACE_EXISTING))DeleteFileW(tmp);
}
static void addTrayEntry(HMENU menu,Entry *e,HMENU sub){
    MENUITEMINFOW item={.cbSize=sizeof(item),.fMask=MIIM_ID|MIIM_FTYPE|MIIM_DATA|MIIM_STRING,
        .fType=MFT_OWNERDRAW,.wID=e->id,.dwItemData=(ULONG_PTR)e,.dwTypeData=(LPWSTR)e->command};
    if(sub){item.fMask|=MIIM_SUBMENU;item.hSubMenu=sub;}
    InsertMenuItemW(menu,(UINT)-1,TRUE,&item);
}
static void trayExtras(HMENU menu){
    static const LPCWSTR titles[]={L"Недавние файлы",L"Recent files",L"Letzte Dateien",L"Archivos recientes",L"Fichiers récents",L"最近文件"};
    static const LPCWSTR alerts[]={L"Горячие клавиши заняты…",L"Hotkey conflicts…",L"Tastenkonflikte…",L"Conflictos de teclas…",L"Raccourcis en conflit…",L"快捷键冲突…"};
    static Entry root,items[RECENT_LIMIT],warning;
    if(keyConflicts()){
        warning=(Entry){RECENT_KEYS,8,0,alerts[currentLanguage]};
        addTrayEntry(menu,&warning,NULL);
    }
    recentRead(&recentMenuFiles,NULL);
    if(!recentMenuFiles.count)return;
    HMENU sub=CreatePopupMenu();if(!sub)return;
    for(int i=0;i<recentMenuFiles.count;i++){
        items[i]=(Entry){RECENT_FIRST+i,11,0,PathFindFileNameW(recentMenuFiles.path[i])};
        addTrayEntry(sub,&items[i],NULL);
    }
    root=(Entry){RECENT_POPUP,11,0,titles[currentLanguage]};
    addTrayEntry(menu,&root,sub);
}
static BOOL openTrayExtra(HWND w,UINT cmd){
    if(cmd==RECENT_KEYS){if(!mainWnd||saveChanged())showNative(4);return TRUE;}
    if(cmd<RECENT_FIRST||cmd>=RECENT_FIRST+RECENT_LIMIT)return FALSE;
    int i=cmd-RECENT_FIRST;
    if(!cfg.v[HISTORY_ON]||i>=recentMenuFiles.count||testing)return TRUE;
    LPCWSTR path=recentMenuFiles.path[i];
    if(!alSafeFile(path)||(INT_PTR)ShellExecuteW(w,L"open",path,NULL,NULL,SW_SHOWNORMAL)<=32)report(w,T(69));
    return TRUE;
}
