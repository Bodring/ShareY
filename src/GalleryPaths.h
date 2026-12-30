#pragma once
static int alKind(LPCWSTR path){
    LPCWSTR e=PathFindExtensionW(path);
    const LPCWSTR images[]={L".png",L".jpg",L".jpeg",L".bmp",L".webp",L".avif",L".heic",L".tiff",L".tif"};
    const LPCWSTR movies[]={L".mp4",L".webm",L".mkv",L".mov",L".avi",L".m4v"};
    if(!lstrcmpiW(e,L".gif"))return 2;
    for(UINT i=0;i<ARRAYSIZE(images);i++)if(!lstrcmpiW(e,images[i]))return 1;
    for(UINT i=0;i<ARRAYSIZE(movies);i++)if(!lstrcmpiW(e,movies[i]))return 3;
    return 0;
}
static BOOL alLocal(LPCWSTR path){
    if(!path||!iswalpha(path[0])||path[1]!=':'||path[2]!='\\'||wcspbrk(path+2,L"/:*?\"<>|"))return FALSE;
    WCHAR volume[]={path[0],L':',L'\\',0};
    UINT type=GetDriveTypeW(volume);
    return type==DRIVE_FIXED||type==DRIVE_REMOVABLE||type==DRIVE_RAMDISK;
}
static BOOL alSafeDir(LPCWSTR path){
    if(!alLocal(path))return FALSE;
    WCHAR copy[MAX_PATH];if(FAILED(StringCchCopyW(copy,MAX_PATH,path)))return FALSE;
    for(WCHAR *part=copy+3;*part;){
        WCHAR *end=wcschr(part,L'\\');if(end)*end=0;
        if(!*part||!wcscmp(part,L".")||!wcscmp(part,L".."))return FALSE;
        DWORD a=GetFileAttributesW(copy);
        if(a==INVALID_FILE_ATTRIBUTES||!(a&FILE_ATTRIBUTE_DIRECTORY)||(a&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE)))return FALSE;
        if(!end)break;*end=L'\\';part=end+1;
    }
    return TRUE;
}
static BOOL alSafeFile(LPCWSTR path){
    WCHAR dir[MAX_PATH];
    if(!alKind(path)||FAILED(StringCchCopyW(dir,MAX_PATH,path))||!PathRemoveFileSpecW(dir)||!alSafeDir(dir))return FALSE;
    DWORD a=GetFileAttributesW(path);
    return a!=INVALID_FILE_ATTRIBUTES&&!(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE));
}
