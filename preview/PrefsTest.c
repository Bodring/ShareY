// Compile against the staged Preview headers. No application entry point,
// shell folder lookup, registry changes, UI or hotkey registration.
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shlobj.h>
#include <strsafe.h>
#include <shlwapi.h>
#include <wchar.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
static HINSTANCE inst;
static BOOL pvIsTest=TRUE;
static WCHAR fixture[MAX_PATH];
#define SHGetFolderPathW(a,b,c,d,e) StringCchCopyW(e,MAX_PATH,fixture)
#define RegGetValueW(a,b,c,d,e,f,g) ((void)(g),ERROR_FILE_NOT_FOUND)
#define GetUserDefaultUILanguage() 0x0409
#include "language.h"
#include "keydefs.h"
#include "settings.h"

int wmain(void){
    if(!GetCurrentDirectoryW(MAX_PATH,fixture)||wcsncmp(PathFindFileNameW(fixture),L"prefs-",6)||
       FAILED(StringCchPrintfW(dataDir,MAX_PATH,L"%s\\Data",fixture))||!CreateDirectoryW(dataDir,NULL)||
       FAILED(StringCchPrintfW(ini,MAX_PATH,L"%s\\settings.ini",dataDir)))return 2;
    assert(!testing&&pvLoadPrefs()&&!pvProfileExists()&&!cfg.v[KEYS]&&cfg.v[LANG_OPT]==1);
    cfg.v[QUALITY]=87;cfg.after.width=371;cfg.after.clear=1;expireDays=30;guideUses=1;
    cfg.v[KEYS]=1;cfg.v[BIND_REGION]=KEY_COMBO('Q',MOD_CONTROL);
    capturePreset(&cfg.preset[0],&cfg);cfg.preset[0].fields=37;
    StringCchCopyW(cfg.preset[0].name,25,L"Захват проекта");
    assert(storePrefs(&cfg)&&GetFileAttributesW(L"Data\\settings.ini.sharey-bak")==INVALID_FILE_ATTRIBUTES);
    LPCWSTR mine[]={L"Data\\settings.ini.bak",L"Data\\settings.ini.bad"};
    PVPrefsFile untouched[2]={0};
    for(int i=0;i<2;i++){
        assert(pvWriteSide(mine[i],&untouched[i],"manual",6));
        assert(pvReadPrefsFile(mine[i],&untouched[i])&&untouched[i].data);
    }
    assert(WritePrivateProfileStringW(L"Lite",L"FutureValue",L"41",ini));
    Settings next=cfg;next.v[QUALITY]=64;next.video.value[VID_DELAY]=2;
    assert(!storePrefs(&next)&&pvLoadPrefs());
    assert(storePrefs(&next)&&pvLoadPrefs()&&cfg.v[QUALITY]==64&&cfg.video.value[VID_DELAY]==2);
    assert(GetPrivateProfileIntW(L"Lite",L"FutureValue",0,ini)==41);
    HANDLE busy=CreateFileW(ini,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    assert(busy!=INVALID_HANDLE_VALUE);
    next.v[QUALITY]=45;
    assert(!storePrefs(&next)&&pvSamePrefs(ini,&pvActivePrefs));CloseHandle(busy);
    HANDLE f=CreateFileW(L"Data\\settings.ini.sharey-bak",GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,0,NULL);
    assert(f!=INVALID_HANDLE_VALUE);CloseHandle(f);
    assert(storePrefs(&next)&&pvLoadPrefs()&&cfg.v[QUALITY]==45);
    assert(GetFileAttributesW(L"Data\\settings.ini.sharey-bak2")!=INVALID_FILE_ATTRIBUTES);
    f=CreateFileW(ini,GENERIC_WRITE,0,NULL,TRUNCATE_EXISTING,0,NULL);
    assert(f!=INVALID_HANDLE_VALUE);CloseHandle(f);
    assert(pvLoadPrefs()&&cfg.v[QUALITY]==64&&cfg.after.width==371&&guideUses==1);
    assert(!expireDays&&!cfg.v[KEYS]&&!cfg.after.clear&&cfg.v[BIND_REGION]==KEY_COMBO('Q',MOD_CONTROL));
    assert(cfg.preset[0].fields==37&&!lstrcmpW(cfg.preset[0].name,L"Захват проекта"));
    assert(GetPrivateProfileIntW(L"Lite",L"FutureValue",0,ini)==41);
    guideUses=2;
    assert(pvSaveHintUses()&&pvLoadPrefs()&&guideUses==2&&cfg.after.width==371);
    assert(GetFileAttributesW(L"Data\\settings.ini.sharey-bad")!=INVALID_FILE_ATTRIBUTES);
    for(int i=0;i<2;i++){assert(pvSamePrefs(mine[i],&untouched[i]));free(untouched[i].data);}
    assert(DeleteFileW(ini)&&pvLoadPrefs()&&!pvProfileExists());
    puts("Profile save, conflicting edits, access denial, safe recovery and intentional reset OK");
    return 0;
}
