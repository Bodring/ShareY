#pragma once
#include "FontFile.h"
// Only the selected files are registered in this process. Other entries in
// the font list are labels, read once from the private directory. A theme or
// profile can refer to an imported font by its digest but never by a path.
static const int fontRoles[]={FACE_OPT,HEAD_FACE};
static const LPCWSTR fontHashKeys[]={L"BodyFontSHA256",L"HeadingFontSHA256"};
static BOOL localFacesScanned;
static BOOL fontHashValid(LPCWSTR s){
    if(!s||lstrlenW(s)!=64)return FALSE;
    for(int j=0;j<64;j++)if(!wcschr(L"0123456789abcdef",s[j]))return FALSE;
    return TRUE;
}
static BOOL safeFaceName(LPCWSTR s){
    if(!*s||lstrlenW(s)>=LF_FACESIZE||wcspbrk(s,L"\\/:*?\"<>|=#,")||s[0]==L'@')return FALSE;
    for(;*s;s++)if(*s<32||(*s>=0x202a&&*s<=0x202e)||(*s>=0x2066&&*s<=0x2069))return FALSE;
    return TRUE;
}
static BOOL fontDirectory(WCHAR path[MAX_PATH],BOOL create){
    if(FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\Fonts",dataDir)))return FALSE;
    if(create){
        if(!CreateDirectoryW(dataDir,NULL)&&GetLastError()!=ERROR_ALREADY_EXISTS)return FALSE;
        if(!CreateDirectoryW(path,NULL)&&GetLastError()!=ERROR_ALREADY_EXISTS)return FALSE;
    }
    DWORD flags=GetFileAttributesW(path);
    return flags!=INVALID_FILE_ATTRIBUTES&&(flags&FILE_ATTRIBUTE_DIRECTORY)&&!(flags&FILE_ATTRIBUTE_REPARSE_POINT);
}
static BOOL profileFontPath(const LocalFace *f,WCHAR path[MAX_PATH]){
    WCHAR dir[MAX_PATH];
    return fontDirectory(dir,FALSE)&&SUCCEEDED(StringCchPrintfW(path,MAX_PATH,L"%s\\%s_%04d_%d_%s.%s",
        dir,f->hash,f->weight,!!f->italic,f->family,f->otf?L"otf":L"ttf"));
}
static int knownFace(LPCWSTR digest){
    for(int i=0;i<localFaceCount;i++)if(!wcscmp(localFaces[i].hash,digest))return FIRST_USER_FACE+i;
    return -1;
}
static int rememberFace(const LocalFace *f){
    if(localFaceCount>=USER_FACE_COUNT)return -1;
    int slot=localFaceCount++;
    localFaces[slot]=*f;
    appFaces[FIRST_USER_FACE+slot]=localFaces[slot].family;
    return FIRST_USER_FACE+slot;
}
static void scanLocalFaces(void){
    if(localFacesScanned)return;
    localFacesScanned=TRUE;
    WCHAR dir[MAX_PATH],mask[MAX_PATH];
    if(!fontDirectory(dir,FALSE)||FAILED(StringCchPrintfW(mask,MAX_PATH,L"%s\\*.*",dir)))return;
    WIN32_FIND_DATAW row;HANDLE it=FindFirstFileW(mask,&row);
    if(it==INVALID_HANDLE_VALUE)return;
    do{
        if(row.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))continue;
        if(row.nFileSizeHigh||row.nFileSizeLow<12||row.nFileSizeLow>16*1024*1024)continue;
        WCHAR *p=row.cFileName;int n=lstrlenW(p);
        if(n<77||n>76+LF_FACESIZE-1||p[64]!='_'||p[69]!='_'||p[71]!='_'||(p[70]!='0'&&p[70]!='1'))continue;
        LocalFace f={0};f.otf=!lstrcmpiW(p+n-4,L".otf");
        if(!f.otf&&lstrcmpiW(p+n-4,L".ttf"))continue;
        for(int j=65;j<69;j++){
            if(p[j]<'0'||p[j]>'9'){f.weight=-1;break;}
            f.weight=f.weight*10+p[j]-'0';
        }
        if(f.weight<1||f.weight>1000)continue;
        f.italic=p[70]=='1';
        p[64]=0;p[n-4]=0;
        if(!fontHashValid(p)||!safeFaceName(p+72)||knownFace(p)>=0)continue;
        StringCchCopyW(f.hash,65,p);StringCchCopyW(f.family,LF_FACESIZE,p+72);rememberFace(&f);
    }while(localFaceCount<USER_FACE_COUNT&&FindNextFileW(it,&row));
    FindClose(it);
}
static int resolveLocalFace(LPCWSTR digest){
    if(!fontHashValid(digest))return -1;
    scanLocalFaces();return knownFace(digest);
}
static BOOL activateLocalFace(int id){
    if(!isLocalFace(id))return FALSE;
    LocalFace *f=&localFaces[id-FIRST_USER_FACE];
    if(f->resource)return TRUE;
    WCHAR file[MAX_PATH],family[LF_FACESIZE],hash[65];int weight;BOOL italic;
    if(!profileFontPath(f,file))return FALSE;
    HANDLE mem=shareyOpenFontFileEx(file,family,hash,&weight,&italic);
    if(!mem)return FALSE;
    if(wcscmp(hash,f->hash)||lstrcmpiW(family,f->family)||weight!=f->weight||!!italic!=!!f->italic){
        RemoveFontMemResourceEx(mem);return FALSE;
    }
    f->resource=mem;return TRUE;
}
static void readLocalFaces(Settings *s){
    for(int j=0;j<2;j++){
        WCHAR hash[66];
        if(GetPrivateProfileStringW(L"Lite",fontHashKeys[j],L"",hash,ARRAYSIZE(hash),ini)!=64)continue;
        int id=resolveLocalFace(hash);if(id>=0)s->v[fontRoles[j]]=id;
    }
}
static BOOL writeLocalFaces(const Settings *s,WCHAR *line,size_t cap){
    for(int j=0;j<2;j++){
        int id=s->v[fontRoles[j]];
        if(!isLocalFace(id))continue;
        WCHAR pair[110];
        if(FAILED(StringCchPrintfW(pair,ARRAYSIZE(pair),L"%s=%s\r\n",fontHashKeys[j],localFaces[id-FIRST_USER_FACE].hash))||
           FAILED(StringCchCatW(line,cap,pair)))return FALSE;
    }
    return TRUE;
}
enum { FONT_INVALID=-1,FONT_FOLDER=-2,FONT_FULL=-3,FONT_CONFLICT=-4 };
static int importLocalFace(LPCWSTR source){
    LPCWSTR ext=PathFindExtensionW(source);
    LocalFace f={0};f.otf=!lstrcmpiW(ext,L".otf");
    if(!f.otf&&lstrcmpiW(ext,L".ttf"))return FONT_INVALID;
    scanLocalFaces();
    // Pin the source against modification between validation and copying.
    HANDLE lock=CreateFileW(source,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(lock==INVALID_HANDLE_VALUE)return FONT_INVALID;
    int result=FONT_INVALID;
    f.resource=shareyOpenFontFileEx(source,f.family,f.hash,&f.weight,&f.italic);
    if(!f.resource||!safeFaceName(f.family)||!fontHashValid(f.hash)||f.weight<1||f.weight>1000)goto done;
    int match=knownFace(f.hash);
    if(match>=0){
        WCHAR old[MAX_PATH];
        LocalFace *stored=&localFaces[match-FIRST_USER_FACE];
        f.otf=stored->otf;
        if(profileFontPath(stored,old)&&GetFileAttributesW(old)!=INVALID_FILE_ATTRIBUTES&&activateLocalFace(match)){
            result=match;goto done;
        }
    }
    if(match<0&&localFaceCount>=USER_FACE_COUNT){result=FONT_FULL;goto done;}
    for(int i=0;i<localFaceCount;i++){
        LocalFace *other=&localFaces[i];
        if(i+FIRST_USER_FACE!=match&&!lstrcmpiW(f.family,other->family)&&f.weight==other->weight&&!!f.italic==!!other->italic){
            result=FONT_CONFLICT;goto done;
        }
    }
    WCHAR dir[MAX_PATH],dest[MAX_PATH];
    if(!fontDirectory(dir,TRUE)||!profileFontPath(&f,dest)||!CopyFileW(source,dest,TRUE)){result=FONT_FOLDER;goto done;}
    if(match>=0){
        LocalFace *stored=&localFaces[match-FIRST_USER_FACE];
        result=match;
        if(stored->resource)goto done;
        *stored=f;
    }
    else result=rememberFace(&f);
    f.resource=NULL;
done:
    if(f.resource)RemoveFontMemResourceEx(f.resource);
    CloseHandle(lock);return result;
}
