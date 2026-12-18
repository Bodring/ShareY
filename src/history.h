#pragma once
// One session owns its private heap and a single STA. The UI never enumerates
// an archive or waits for a shell thumbnail provider.
#define AL_READY (WM_APP+78)
#define AL_FIND 400
#define AL_NAME 401
enum { AL_ROOTS=12, AL_BOOKS=30, AL_CACHE=512, AL_NAME_LEN=44 };
typedef struct {
    WCHAR *path;
    FILETIME time;
    DWORD tags;
    int date; // YYYYMMDD; day zero means the timestamp no longer matches its folder
    BYTE kind,hh,mm,selected;
    unsigned matchVersion; BOOL match;
} AlFile;
typedef struct AlDir { struct AlDir *next; WCHAR *path; int day; } AlDir;
typedef struct { int key,n,cap; AlDir *dirs; AlFile *files; BOOL loaded;
    int bars[16],matches; } AlMonth;
typedef struct AlMark { struct AlMark *next; DWORD mask; WCHAR path[1]; } AlMark;
typedef struct {
    WCHAR folders[AL_ROOTS][MAX_PATH],names[AL_BOOKS][AL_NAME_LEN];
    AlMark *marks[257];
    BOOL damaged;
} AlPrefs;
typedef struct {
    HANDLE heap,wake; HWND owner; LONG refs,stop,done;
    AlPrefs prefs;
    AlMonth *months,batch; int count,cap;
    int layout,job,month,side;
    SYSTEMTIME captured;
    BOOL busy,limited;
    LPWSTR preview; HBITMAP bitmap;
    WCHAR recent[MAX_PATH];
} AlWorker;
enum { AL_INDEX,AL_MONTH,AL_THUMB,AL_CAPTURE };
static BOOL alStopping(AlWorker *w){return InterlockedCompareExchange(&w->stop,0,0)!=0;}
static void *alAlloc(AlWorker *w,SIZE_T size){return HeapAlloc(w->heap,HEAP_ZERO_MEMORY,size);}
static WCHAR *alDup(AlWorker *w,LPCWSTR s){
    size_t size=(wcslen(s)+1)*sizeof(WCHAR);WCHAR *v=alAlloc(w,size);
    if(v)CopyMemory(v,s,size);return v;
}
// Keep the old allocation on failure. Bound both signed counters and byte size.
static int alCapacity(int cap,size_t stride){
    if(cap<0||cap>INT_MAX/2||!stride)return 0;
    int next=cap?cap*2:32;
    return (size_t)next<=SIZE_MAX/stride?next:0;
}
static BOOL alGrow(AlWorker *w,void **p,int *cap,int n,size_t size){
    if(n<*cap)return TRUE;
    int more=alCapacity(*cap,size);if(!more)return FALSE;
    void *next=*p?HeapReAlloc(w->heap,HEAP_ZERO_MEMORY,*p,size*more):alAlloc(w,size*more);
    if(!next)return FALSE;
    *p=next;*cap=more;return TRUE;
}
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
static AlMark *alMark(AlWorker *w,LPCWSTR path,BOOL create){
    unsigned hash=0;
    for(LPCWSTR c=path;*c;c++)hash=hash*31+towupper(*c);
    AlMark **slot=&w->prefs.marks[hash%ARRAYSIZE(w->prefs.marks)];
    for(AlMark *p=*slot;p;p=p->next)if(!_wcsicmp(p->path,path))return p;
    if(!create)return NULL;
    AlMark *p=alAlloc(w,sizeof(*p)+sizeof(WCHAR)*wcslen(path));if(!p)return NULL;
    wcscpy(p->path,path);p->next=*slot;*slot=p;return p;
}
// Only sources, album names and memberships are persisted. Never rewrite
// the media files, and don't replace a corrupt or newer index on save.
static BOOL alPrefsFile(AlWorker *w,BOOL save){
    WCHAR path[MAX_PATH],tmp[MAX_PATH];
    if(FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\gallery-v1.txt",dataDir))||
       FAILED(StringCchPrintfW(tmp,MAX_PATH,L"%s.%lu.tmp",path,GetCurrentProcessId())))return FALSE;
    AlPrefs *p=&w->prefs;
    if(!save){
        DWORD attr=GetFileAttributesW(path);
        if(attr==INVALID_FILE_ATTRIBUTES){
            // The profile directory itself does not exist before the first save.
            DWORD error=GetLastError();return error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND;
        }
        if(attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))return FALSE;
        FILE *f=_wfopen(path,L"rt, ccs=UTF-8");if(!f)return FALSE;
        WCHAR row[MAX_PATH+32];BOOL ok=fgetws(row,ARRAYSIZE(row),f)&&!wcscmp(row,L"ShareY.Gallery.1\n");
        while(ok&&fgetws(row,ARRAYSIZE(row),f)){
            WCHAR *val=wcschr(row,L'\t'),*eol=wcschr(row,L'\n'),*end;
            if(!val||!eol||val>=eol){ok=FALSE;break;}
            *eol=0;*val++=0;
            unsigned long i=wcstoul(row+1,&end,10);
            if(*end||end==row+1||!*val||wcslen(val)>=MAX_PATH){ok=FALSE;break;}
            if(*row=='D'&&i>0&&i<AL_ROOTS)wcscpy(p->folders[i],val);
            else if(*row=='A'&&i<AL_BOOKS&&wcslen(val)<AL_NAME_LEN)wcscpy(p->names[i],val);
            else if(*row=='P'&&i>0&&i<=0x7fffffff){
                AlMark *mark=alMark(w,val,TRUE);if(mark)mark->mask=i;else ok=FALSE;
            }else ok=FALSE;
        }
        ok=ok&&!ferror(f);fclose(f);return ok;
    }
    if(p->damaged||(!CreateDirectoryW(dataDir,NULL)&&GetLastError()!=ERROR_ALREADY_EXISTS))return FALSE;
    FILE *f=_wfopen(tmp,L"wtx, ccs=UTF-8");if(!f)return FALSE;
    BOOL ok=fwprintf(f,L"ShareY.Gallery.1\n")>0;
    for(int i=1;i<AL_ROOTS;i++)if(*p->folders[i])ok&=fwprintf(f,L"D%d\t%s\n",i,p->folders[i])>0;
    for(int i=0;i<AL_BOOKS;i++)if(*p->names[i])ok&=fwprintf(f,L"A%d\t%s\n",i,p->names[i])>0;
    for(UINT i=0;i<ARRAYSIZE(p->marks);i++)for(AlMark *m=p->marks[i];m;m=m->next)
        if(m->mask)ok&=fwprintf(f,L"P%lu\t%s\n",m->mask,m->path)>0;
    if(fclose(f))ok=FALSE;
    if(ok&&MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return TRUE;
    DeleteFileW(tmp);return FALSE;
}
static AlMonth *alBucket(AlWorker *w,int key){
    for(int i=0;i<w->count;i++)if(w->months[i].key==key)return w->months+i;
    if(!alGrow(w,(void**)&w->months,&w->cap,w->count,sizeof(AlMonth))){w->limited=TRUE;return NULL;}
    AlMonth *m=w->months+w->count++;m->key=key;return m;
}
static int alOrder(const void *a,const void *b){
    const AlFile *x=a,*y=b;
    if(x->date!=y->date)return y->date-x->date;
    int c=CompareFileTime(&y->time,&x->time);
    return c?c:_wcsicmp(x->path,y->path);
}
static int alMonthOrder(const void *a,const void *b){return ((const AlMonth*)b)->key-((const AlMonth*)a)->key;}
static void alAddFile(AlWorker *w,AlMonth *m,LPCWSTR path,int kind,FILETIME ft,int day){
    if(w->job==AL_CAPTURE&&kind!=1)return;
    SYSTEMTIME st={0};FILETIME local;
    if(!FileTimeToLocalFileTime(&ft,&local)||!FileTimeToSystemTime(&local,&st)||st.wYear>9999)return;
    int ym=st.wYear*100+st.wMonth;
    if(w->job==AL_CAPTURE&&m&&w->layout>=4&&ym!=m->key)return;
    if(!m)m=alBucket(w,ym);if(!m)return;
    int date=m->key*100+(day?day:ym==m->key?st.wDay:0);
    if(w->job==AL_CAPTURE&&w->month>=0){
        // The UI owns selection/tags. Sort keys stay immutable until AL_READY.
        AlMonth *prior=w->months+w->month;
        AlFile probe={.date=date,.time=ft,.path=(WCHAR*)path};
        if(prior->n&&bsearch(&probe,prior->files,prior->n,sizeof(AlFile),alOrder))return;
        // An externally edited file may have a different timestamp.
        for(int i=0;i<prior->n;i++)if(!_wcsicmp(path,prior->files[i].path))return;
    }
    if(!alGrow(w,(void**)&m->files,&m->cap,m->n,sizeof(AlFile))){w->limited=TRUE;return;}
    WCHAR *p=alDup(w,path);if(!p){w->limited=TRUE;return;}
    AlFile *f=m->files+m->n++;
    f->path=p;f->kind=(BYTE)kind;f->time=ft;
    f->date=date;f->hh=(BYTE)st.wHour;f->mm=(BYTE)st.wMinute;
}
static int alDigits(LPCWSTR s,int n){
    int v=0;for(int i=0;i<n;i++){if(s[i]<L'0'||s[i]>L'9')return -1;v=v*10+s[i]-L'0';}return v;
}
static void alRememberDir(AlWorker *w,LPCWSTR path,int key,int day){
    AlMonth *m=alBucket(w,key);if(!m)return;
    for(AlDir *p=m->dirs;p;p=p->next)if(!_wcsicmp(path,p->path))return;
    AlDir *p=alAlloc(w,sizeof(*p));if(!p||!(p->path=alDup(w,path))){w->limited=TRUE;return;}
    p->day=day;p->next=m->dirs;m->dirs=p;
}
// Discover date directories without listing their files. The capture root
// is never recursively searched. Flat custom layouts retain the recent list.
static void alScan(AlWorker *w,LPCWSTR path,int year,BOOL flat,AlMonth *target,int day){
    WCHAR pattern[MAX_PATH],full[MAX_PATH];
    if(alStopping(w)||!alSafeDir(path)||!PathCombineW(pattern,path,L"*"))return;
    WIN32_FIND_DATAW fd;HANDLE h=FindFirstFileExW(pattern,FindExInfoBasic,&fd,FindExSearchNameMatch,NULL,0);
    if(h==INVALID_HANDLE_VALUE)return;
    do{
        if(alStopping(w))break;
        if(fd.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_HIDDEN))continue;
        LPCWSTR name=fd.cFileName;
        if(*name=='.'||!PathCombineW(full,path,name))continue;
        if(!(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)){
            if(target||flat||year){
                int kind=alKind(name);if(kind)alAddFile(w,target,full,kind,fd.ftLastWriteTime,day);
            }
            continue;
        }
        int len=lstrlenW(name);
        if(target){
            if(!day&&len==2&&w->job!=AL_CAPTURE){
                int dd=alDigits(name,2);if(dd>=1&&dd<=31)alScan(w,full,0,FALSE,target,dd);
            }
            continue;
        }
        if(year){
            int mm=len==2?alDigits(name,2):0;
            if(mm>=1&&mm<=12)alRememberDir(w,full,year*100+mm,0);
            continue;
        }
        if(len!=4&&len!=7&&len!=10)continue;
        int yy=alDigits(name,4);if(yy<1601)continue;
        if(len==4){alScan(w,full,yy,FALSE,NULL,0);continue;}
        if(name[4]!='-')continue;
        int mm=alDigits(name+5,2);if(mm<1||mm>12)continue;
        int dd=len==10?alDigits(name+8,2):0;
        if(len==10&&(name[7]!='-'||dd<1||dd>31))continue;
        alRememberDir(w,full,yy*100+mm,dd);
    }while(FindNextFileW(h,&fd));
    FindClose(h);
}
static void alRecent(AlWorker *w,AlMonth *target){
    LPCWSTR base=w->prefs.folders[0];if(!alSafeDir(base))return;
    FILE *f=_wfopen(w->recent,L"rt, ccs=UNICODE");if(!f)return;
    WCHAR path[MAX_PATH+4],folder[MAX_PATH];
    for(int i=0;i<10&&fgetws(path,ARRAYSIZE(path),f);i++){
        path[wcscspn(path,L"\r\n")]=0;
        if(FAILED(StringCchCopyW(folder,MAX_PATH,path))||!PathRemoveFileSpecW(folder)||_wcsicmp(folder,base)||!alSafeFile(path))continue;
        WIN32_FILE_ATTRIBUTE_DATA fd;
        if(GetFileAttributesExW(path,GetFileExInfoStandard,&fd))alAddFile(w,target,path,alKind(path),fd.ftLastWriteTime,0);
    }
    fclose(f);
}
static LPCWSTR fileValue(int,int,const SYSTEMTIME*,WCHAR[48]);
// The capture notification doesn't carry a path. Probe only the active output
// directory, without mutating the month the UI is still displaying.
static void alScanCapture(AlWorker *w){
    SYSTEMTIME *now=&w->captured;
    AlMonth *batch=&w->batch;
    *batch=(AlMonth){.key=now->wYear*100+now->wMonth};
    if(w->layout==5){alRecent(w,batch);return;}
    WCHAR suffix[48],dir[MAX_PATH];
    if(PathCombineW(dir,w->prefs.folders[0],fileValue(FP_DIR,w->layout,now,suffix)))
        alScan(w,dir,0,FALSE,batch,(w->layout==1||w->layout==3)?now->wDay:0);
}
static void alRelease(AlWorker *w){
    if(InterlockedDecrement(&w->refs))return;
    if(w->bitmap)DeleteObject(w->bitmap);
    CloseHandle(w->wake);HeapDestroy(w->heap);free(w);
}
#ifdef GALLERY_CHECK
static LONG alRunning;
#endif
static DWORD WINAPI alThread(void *arg){
#ifdef GALLERY_CHECK
    InterlockedIncrement(&alRunning);
#endif
    AlWorker *w=arg;HRESULT com=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    for(;;){
        if(WaitForSingleObject(w->wake,INFINITE)!=WAIT_OBJECT_0||alStopping(w))break;
        if(w->job==AL_INDEX){
            for(int i=0;i<AL_ROOTS&&!alStopping(w);i++)if(*w->prefs.folders[i]){
                if(i==0&&w->layout==5)alRecent(w,NULL);
                else alScan(w,w->prefs.folders[i],0,i>0,NULL,0);
            }
            if(w->count>1)qsort(w->months,w->count,sizeof(AlMonth),alMonthOrder);
        }else if(w->job==AL_CAPTURE){
            alScanCapture(w);
        }else if(w->job==AL_MONTH){
            AlMonth *b=&w->batch;*b=w->months[w->month];
            for(AlDir *p=b->dirs;p&&!alStopping(w);p=p->next)alScan(w,p->path,0,FALSE,b,p->day);
            if(!alStopping(w)&&b->n>1)qsort(b->files,b->n,sizeof(AlFile),alOrder);
        }else if(SUCCEEDED(com)&&alSafeFile(w->preview)){
            IShellItemImageFactory *factory=NULL;
            if(SUCCEEDED(SHCreateItemFromParsingName(w->preview,NULL,&IID_IShellItemImageFactory,(void**)&factory))){
                SIZE size={w->side,w->side};
                if(!alStopping(w))IShellItemImageFactory_GetImage(factory,size,SIIGBF_THUMBNAILONLY|SIIGBF_SCALEUP,&w->bitmap);
                IShellItemImageFactory_Release(factory);
            }
        }
        if(alStopping(w))break;
        InterlockedExchange(&w->done,1);
        if(!PostMessageW(w->owner,AL_READY,0,0)&&!IsWindow(w->owner))break;
    }
    if(SUCCEEDED(com))CoUninitialize();
    alRelease(w);
#ifdef GALLERY_CHECK
    InterlockedDecrement(&alRunning);
#endif
    return 0;
}
static void alSend(AlWorker *w,int job){
    w->busy=TRUE;w->job=job;SetEvent(w->wake);
}
static AlWorker *alStart(HWND owner){
    AlWorker *w=calloc(1,sizeof(*w));if(!w)return NULL;
    w->owner=owner;w->heap=HeapCreate(0,0,0);w->wake=CreateEventW(NULL,FALSE,FALSE,NULL);
    if(!w->heap||!w->wake){if(w->heap)HeapDestroy(w->heap);if(w->wake)CloseHandle(w->wake);free(w);return NULL;}
    w->layout=cfg.file.part[FP_DIR];
    if(testing)StringCchPrintfW(w->prefs.folders[0],MAX_PATH,L"%s\\history",dataDir);
    else StringCchCopyW(w->prefs.folders[0],MAX_PATH,cfg.folder);
    PathRemoveBackslashW(w->prefs.folders[0]);
    StringCchPrintfW(w->recent,MAX_PATH,L"%s\\recent-files.txt",dataDir);
    w->prefs.damaged=!alPrefsFile(w,FALSE);
    w->refs=2;HANDLE thread=CreateThread(NULL,0,alThread,w,0,NULL);
    if(!thread){w->refs=1;alRelease(w);return NULL;}
    CloseHandle(thread);alSend(w,AL_INDEX);return w;
}
