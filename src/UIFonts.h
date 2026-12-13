#pragma once
// Indices are part of the profile and theme file format. Never reorder old slots.
enum { PLEX_MONO=25, FIRST_USER_FACE=26, USER_FACE_COUNT=64, IMPORT_FACE=-3, UI_OPTIONS=80 };
typedef struct {WCHAR family[LF_FACESIZE],hash[65];BOOL otf,italic;int weight;HANDLE resource;} LocalFace;
static LocalFace localFaces[USER_FACE_COUNT];
static int localFaceCount;
static BOOL isLocalFace(int face){return face>=FIRST_USER_FACE&&face<FIRST_USER_FACE+localFaceCount;}
static const BYTE uiFaces[]={0,11,16,5,10,PLEX_MONO,18,19,24,22};
static BOOL offeredFace(int id,int lang){
    if(isLocalFace(id))return TRUE;
    if(lang==5)return id==0||id==10;
    return id==0||id==5||id==11||id==16||id==PLEX_MONO||id==18||id==19||id==22||id==24;
}
static struct {int id; LPCWSTR file; HANDLE loaded;} privateFiles[]={
    {11,L"Inter-Regular.ttf",0},{11,L"Inter-SemiBold.ttf",0},
    {16,L"IBMPlexSans-Regular.ttf",0},{16,L"IBMPlexSans-SemiBold.ttf",0},
    {PLEX_MONO,L"IBMPlexMono-Regular.ttf",0},
    {18,L"UbuntuMono-Regular.ttf",0},{19,L"JetBrainsMono-Regular.ttf",0},
    {19,L"JetBrainsMono-SemiBold.ttf",0},{24,NULL,0}
};
// A memory font is private and never appears in another app or in the system
// font list. GDI keeps its own copy; release the read-only file mapping at once.
static BOOL displayOnly(int face){return face==24;}
static HANDLE readFace(LPCWSTR file){
    if(!file){
        HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(103),RT_RCDATA);
        if(!res)return NULL;
        void *bytes=LockResource(LoadResource(NULL,res));DWORD count=0;
        return bytes?AddFontMemResourceEx(bytes,SizeofResource(NULL,res),NULL,&count):NULL;
    }
    WCHAR path[MAX_PATH];DWORD n=GetModuleFileNameW(NULL,path,ARRAYSIZE(path));
    if(!n||n>=ARRAYSIZE(path))return NULL;
    WCHAR *tail=wcsrchr(path,L'\\');if(!tail)return NULL;
    if(FAILED(StringCchPrintfW(tail,ARRAYSIZE(path)-(tail-path),L"\\Fonts\\%s",file)))return NULL;
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return NULL;
    LARGE_INTEGER size;HANDLE resource=NULL;
    if(GetFileSizeEx(h,&size)&&size.QuadPart>0&&size.QuadPart<=1024*1024){
        HANDLE map=CreateFileMappingW(h,NULL,PAGE_READONLY,0,0,NULL);
        if(map){
            void *bytes=MapViewOfFile(map,FILE_MAP_READ,0,0,0);
            if(bytes){
                DWORD count=0;resource=AddFontMemResourceEx(bytes,size.LowPart,NULL,&count);
                UnmapViewOfFile(bytes);
            }
            CloseHandle(map);
        }
    }
    CloseHandle(h);return resource;
}
static void privateFont(int id,BOOL enable){
    for(unsigned i=0;i<ARRAYSIZE(privateFiles);i++){
        if(privateFiles[i].id!=id||!!privateFiles[i].loaded==enable)continue;
        if(enable)privateFiles[i].loaded=readFace(privateFiles[i].file);
        else if(RemoveFontMemResourceEx(privateFiles[i].loaded))privateFiles[i].loaded=NULL;
    }
}
static void releaseUnusedFonts(int active,int heading){
    for(int i=0;i<localFaceCount;i++){
        LocalFace *f=&localFaces[i];
        if(i+FIRST_USER_FACE!=active&&i+FIRST_USER_FACE!=heading&&f->resource&&RemoveFontMemResourceEx(f->resource))f->resource=NULL;
    }
    for(unsigned i=0;i<ARRAYSIZE(privateFiles);i++)
        if(!(active==16&&privateFiles[i].id==PLEX_MONO)&&privateFiles[i].id!=active&&privateFiles[i].id!=heading&&privateFiles[i].loaded)privateFont(privateFiles[i].id,FALSE);
}
