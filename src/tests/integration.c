// Standalone settings test. Only profile copies are moved. Never invoke
// the real tray entry point, system UI, capture engine or profile lookup.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shellscalingapi.h>
#include <strsafe.h>
#include <wchar.h>
#include <stdio.h>
#include "language.h"
#include "StudioWords.h"
#include "keydefs.h"
static WCHAR sandbox[MAX_PATH];
// readPrefs normally asks Windows for the Pictures folder. Keep this test
// self-contained even when run on a developer's main machine.
#define SHGetFolderPathW(w,c,h,f,b) StringCchCopyW(b,MAX_PATH,sandbox)
#define RegGetValueW(a,b,c,d,e,f,g) (ERROR_FILE_NOT_FOUND)
#include "settings.h"

#define VERIFY(cond) do{if(!(cond)){printf("FAIL at %d: %s (err %lu)\n",__LINE__,#cond,GetLastError());return 1;}}while(0)
static BOOL resetTest(void){
    releaseUnusedFonts(-1,-1);
    for(int i=0;i<localFaceCount;i++){
        if(localFaces[i].resource)return FALSE;
        appFaces[FIRST_USER_FACE+i]=NULL;
    }
    localFaceCount=0;localFacesScanned=FALSE;
    ZeroMemory(localFaces,sizeof(localFaces));ZeroMemory(&cfg,sizeof(cfg));
    return TRUE;
}
static BOOL fingerprint(int key,const WCHAR *hash){
    int id=cfg.v[key];
    return isLocalFace(id)&&!wcscmp(localFaces[id-FIRST_USER_FACE].hash,hash);
}
// Directory enumeration is not ordered. Force an index change if this
// filesystem returned the original import order.
static BOOL switchOrder(void){
    if(localFaceCount!=2)return FALSE;
    LocalFace a=localFaces[0];
    localFaces[0]=localFaces[1];localFaces[1]=a;
    return TRUE;
}
int wmain(int argc,WCHAR **argv){
    VERIFY(argc==3);
    DWORD n=GetCurrentDirectoryW(MAX_PATH,sandbox);
    VERIFY(n&&n<MAX_PATH&&!wcsncmp(PathFindFileNameW(sandbox),L"FontTest-",9));
    VERIFY(SUCCEEDED(StringCchPrintfW(dataDir,MAX_PATH,L"%s\\integration-%lu-%llu",sandbox,GetCurrentProcessId(),GetTickCount64())));
    VERIFY(CreateDirectoryW(dataDir,NULL));
    VERIFY(SUCCEEDED(StringCchPrintfW(ini,MAX_PATH,L"%s\\settings.ini",dataDir)));
    testing=TRUE;
    readPrefs();
    int head=importLocalFace(argv[2]),body=importLocalFace(argv[1]);
    VERIFY(isLocalFace(body)&&isLocalFace(head)&&head!=body);
    VERIFY(localFaceCount==2);
    VERIFY(importLocalFace(argv[1])==body&&importLocalFace(argv[2])==head&&localFaceCount==2);
    VERIFY(activateLocalFace(body)&&activateLocalFace(head));
    cfg.v[FACE_OPT]=body;cfg.v[HEAD_FACE]=head;
    LocalFace b=localFaces[body-FIRST_USER_FACE],h=localFaces[head-FIRST_USER_FACE];
    WCHAR bodyFile[MAX_PATH],headingFile[MAX_PATH],hold[MAX_PATH],v[66];
    VERIFY(profileFontPath(&b,bodyFile)&&profileFontPath(&h,headingFile));
    VERIFY(SUCCEEDED(StringCchPrintfW(hold,MAX_PATH,L"%s\\saved-font.off",dataDir)));
    VERIFY(storePrefs(&cfg));
    VERIFY(GetPrivateProfileIntW(L"Lite",L"FontIndex",-9,ini)==0);
    VERIFY((int)GetPrivateProfileIntW(L"Lite",L"HeadingFontIndex",-9,ini)==-1);
    VERIFY(GetPrivateProfileStringW(L"Lite",L"BodyFontSHA256",L"",v,66,ini)==64&&!wcscmp(v,b.hash));
    VERIFY(GetPrivateProfileStringW(L"Lite",L"HeadingFontSHA256",L"",v,66,ini)==64&&!wcscmp(v,h.hash));
    printf("PASS import, activation, dedup and SHA256 persistence, body=%d head=%d\n",body,head);

    VERIFY(resetTest());scanLocalFaces();
    VERIFY(localFaceCount==2&&!localFaces[0].resource&&!localFaces[1].resource);
    if(knownFace(b.hash)==body)VERIFY(switchOrder());
    readPrefs();
    VERIFY(fingerprint(FACE_OPT,b.hash)&&fingerprint(HEAD_FACE,h.hash));
    VERIFY(cfg.v[FACE_OPT]!=body&&cfg.v[HEAD_FACE]!=head);
    VERIFY(!wcscmp(appFaces[cfg.v[FACE_OPT]],b.family)&&!wcscmp(appFaces[cfg.v[HEAD_FACE]],h.family));
    VERIFY(activateLocalFace(cfg.v[FACE_OPT])&&activateLocalFace(cfg.v[HEAD_FACE]));
    printf("PASS reversed directory order, body=%d head=%d\n",cfg.v[FACE_OPT],cfg.v[HEAD_FACE]);

    VERIFY(resetTest());VERIFY(MoveFileW(bodyFile,hold));readPrefs();
    VERIFY(cfg.v[FACE_OPT]==0&&fingerprint(HEAD_FACE,h.hash));
    VERIFY(activateLocalFace(cfg.v[HEAD_FACE]));
    VERIFY(MoveFileW(hold,bodyFile));
    VERIFY(resetTest());VERIFY(MoveFileW(headingFile,hold));readPrefs();
    VERIFY(cfg.v[HEAD_FACE]==-1&&fingerprint(FACE_OPT,b.hash));
    VERIFY(activateLocalFace(cfg.v[FACE_OPT]));
    VERIFY(MoveFileW(hold,headingFile));printf("PASS missing file on fresh load defaults each role independently\n");

    VERIFY(resetTest());scanLocalFaces();
    VERIFY(MoveFileW(headingFile,hold));readPrefs();
    int stale=cfg.v[HEAD_FACE];
    VERIFY(!activateLocalFace(stale));VERIFY(MoveFileW(hold,headingFile));
    VERIFY(activateLocalFace(knownFace(h.hash)));
    printf("PASS removed after scan: readPrefs id=%d, activate refused until restored\n",stale);

    VERIFY(resetTest());readPrefs();
    VERIFY(MoveFileW(bodyFile,hold));VERIFY(CopyFileW(headingFile,bodyFile,TRUE));
    VERIFY(!activateLocalFace(cfg.v[FACE_OPT]));
    WCHAR bad[MAX_PATH];VERIFY(SUCCEEDED(StringCchPrintfW(bad,MAX_PATH,L"%s\\wrong-contents.off",dataDir)));
    VERIFY(MoveFileW(bodyFile,bad)&&MoveFileW(hold,bodyFile));
    VERIFY(activateLocalFace(cfg.v[FACE_OPT]));printf("PASS valid file with wrong digest refused\n");

    VERIFY(resetTest());readPrefs();
    cfg.v[HEAD_FACE]=cfg.v[FACE_OPT];VERIFY(storePrefs(&cfg));
    VERIFY(resetTest());readPrefs();VERIFY(fingerprint(FACE_OPT,b.hash)&&fingerprint(HEAD_FACE,b.hash));
    VERIFY(activateLocalFace(cfg.v[FACE_OPT])&&activateLocalFace(cfg.v[HEAD_FACE]));
    printf("PASS same imported family for both roles\n");

    // A live AddFontMemResourceEx handle can mask a missing disk file. A
    // successful re-import must repair the copy, even before the next restart.
    VERIFY(MoveFileW(bodyFile,hold));
    VERIFY(importLocalFace(argv[1])==cfg.v[FACE_OPT]);
    VERIFY(localFaceCount==2&&GetFileAttributesW(bodyFile)!=INVALID_FILE_ATTRIBUTES);
    VERIFY(resetTest());readPrefs();
    VERIFY(fingerprint(FACE_OPT,b.hash)&&fingerprint(HEAD_FACE,b.hash));
    VERIFY(activateLocalFace(cfg.v[FACE_OPT]));
    printf("PASS re-import after removal while active, restored copy loads after restart\n");
    VERIFY(resetTest());readPrefs();
    DWORD g=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS),h0=0,h1=0;
    GetProcessHandleCount(GetCurrentProcess(),&h0);
    for(int j=0;j<100;j++){
        VERIFY(resetTest());readPrefs();
        VERIFY(fingerprint(FACE_OPT,b.hash)&&fingerprint(HEAD_FACE,b.hash));
        VERIFY(activateLocalFace(knownFace(b.hash))&&activateLocalFace(knownFace(h.hash)));
    }
    VERIFY(resetTest());
    GetProcessHandleCount(GetCurrentProcess(),&h1);
    DWORD g1=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    printf("100 read/activate/release loops: GDI %lu -> %lu handles %lu -> %lu\n",g,g1,h0,h1);
    VERIFY(g==g1&&h0==h1);
    return 0;
}
