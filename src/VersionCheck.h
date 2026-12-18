#pragma once
#include <winver.h>
// ShareY x64 keeps the original single-instance mutex. A small query avoids
// reopening some other build when two portable copies live side by side.
#define SHAREY_QUERY_VERSION (WM_APP+34)
_Static_assert(sizeof(LRESULT)==8,"The tray version reply contains four WORDs");

// Read the fixed portion of VERSIONINFO from the PE's resource section.
// tray.rc remains the single source of truth, including for the tooltip.
static ULONGLONG trayBuild(HMODULE module){
    HRSRC res=FindResourceW(module,MAKEINTRESOURCEW(1),RT_VERSION);
    if(!res)return 0;
    DWORD size=SizeofResource(module,res);
    const WORD *data=(const WORD *)LockResource(LoadResource(module,res));
    static const WCHAR key[]=L"VS_VERSION_INFO";
    size_t start=(3*sizeof(WORD)+sizeof(key)+3)&~(size_t)3;
    if(!data||size<start+sizeof(VS_FIXEDFILEINFO)||data[0]<start+sizeof(VS_FIXEDFILEINFO)||
       data[0]>size||data[1]<sizeof(VS_FIXEDFILEINFO)||memcmp(data+3,key,sizeof(key)))return 0;
    VS_FIXEDFILEINFO info;
    memcpy(&info,(const BYTE*)data+start,sizeof(info));
    if(info.dwSignature!=VS_FFI_SIGNATURE)return 0;
    return ((ULONGLONG)info.dwFileVersionMS<<32)|info.dwFileVersionLS;
}
static void buildLabel(ULONGLONG v,WCHAR text[32]){
    static const LPCWSTR unknown[LANG_COUNT]={
        L"(версия неизвестна)",L"(version unknown)",L"(Version unbekannt)",
        L"(versión desconocida)",L"(version inconnue)",L"（版本未知）"
    };
    if(!v){StringCchCopyW(text,32,unknown[currentLanguage]);return;}
    DWORD high=(DWORD)(v>>32),low=(DWORD)v;
    if(high==9&&low==2){StringCchCopyW(text,32,L"0.9.0");return;}
    if(high==8&&HIWORD(low)==1&&LOWORD(low)==1946){StringCchCopyW(text,32,L"0.8.1 · 19.4 R6");return;}
    if(high==8&&HIWORD(low)==1&&LOWORD(low)==1945){StringCchCopyW(text,32,L"0.8.1 · 19.4 R5");return;}
    if(high==8&&HIWORD(low)==1&&LOWORD(low)==1944){StringCchCopyW(text,32,L"0.8.1 · 19.4 R4");return;}
    if(high==8&&HIWORD(low)==1&&LOWORD(low)==1943){StringCchCopyW(text,32,L"0.8.1 · 19.4 R3");return;}
    StringCchPrintfW(text,32,LOWORD(low)?L"%u.%u.%u.%u":L"%u.%u.%u",
        (unsigned)HIWORD(high),(unsigned)LOWORD(high),(unsigned)HIWORD(low),(unsigned)LOWORD(low));
}
static void setVersionTip(void){
    ULONGLONG build=trayBuild(NULL);
    if(!build){StringCchCopyW(tray.szTip,ARRAYSIZE(tray.szTip),T(71));return;}
    WCHAR version[32];buildLabel(build,version);
    StringCchPrintfW(tray.szTip,ARRAYSIZE(tray.szTip),L"%s  ·  v%s",T(71),version);
}
static ULONGLONG legacyTrayBuild(DWORD pid){
    // Older releases don't implement the query. Map their executable as
    // resource data only, without loading dependencies or executing code.
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!process)return 0;
    WCHAR file[MAX_PATH];DWORD count=ARRAYSIZE(file);
    BOOL found=QueryFullProcessImageNameW(process,0,file,&count);
    CloseHandle(process);
    if(!found)return 0;
    HMODULE module=LoadLibraryExW(file,NULL,LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE|LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if(!module)return 0;
    ULONGLONG v=trayBuild(module);FreeLibrary(module);return v;
}
static BOOL canReopenTray(HWND other,DWORD pid){
    DWORD_PTR reply=0;
    if(!SendMessageTimeoutW(other,SHAREY_QUERY_VERSION,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,350,&reply)||!reply)
        reply=legacyTrayBuild(pid);
    ULONGLONG requested=trayBuild(NULL);
    if(requested&&requested==reply)return TRUE;
    static const LPCWSTR notice[LANG_COUNT]={
        L"В трее уже работает ShareY %s. Вы открыли ShareY %s.\n\nЧтобы сменить версию, щёлкните правой кнопкой по значку в трее, выберите «%s» и снова запустите эту копию.",
        L"ShareY %s is already running in the system tray. You opened ShareY %s.\n\nTo switch versions, right-click the tray icon, choose “%s” and open this copy again.",
        L"ShareY %s läuft bereits im Infobereich. Sie haben ShareY %s geöffnet.\n\nKlicken Sie zum Wechseln mit der rechten Maustaste auf das Symbol im Infobereich, wählen Sie „%s“ und öffnen Sie diese Kopie erneut.",
        L"ShareY %s ya está en la bandeja del sistema. Has abierto ShareY %s.\n\nPara cambiar de versión, haz clic derecho en el icono de la bandeja, elige «%s» y vuelve a abrir esta copia.",
        L"ShareY %s est déjà actif dans la zone de notification. Vous avez ouvert ShareY %s.\n\nPour changer de version, faites un clic droit sur l’icône, choisissez « %s » puis relancez cette copie.",
        L"ShareY %s 已在系统托盘中运行。你打开的是 ShareY %s。\n\n如需切换版本，请右键单击托盘图标，选择“%s”，然后重新打开此副本。"
    };
    WCHAR active[32],next[32],message[512];
    buildLabel(reply,active);buildLabel(requested,next);
    StringCchPrintfW(message,ARRAYSIZE(message),notice[currentLanguage],active,next,T(64));
    MessageBoxW(NULL,message,NAME,MB_OK|MB_ICONINFORMATION);
    return FALSE;
}
