#pragma once
// Only SHOT_SAVED can enroll a file. Never reconstruct this list by scanning
// a directory or importing gallery entries. The policy defaults to off.
enum { AL_EXPIRY=6867, AL_LEDGER_MAX=2048 };
#define AL_DAY 864000000000ULL
typedef struct {
    ULONGLONG saved;
    WCHAR path[MAX_PATH];
    DWORD volume,high,low,bytes;
    LARGE_INTEGER created,written,changed;
} AlRecord;
typedef struct {
    DWORD magic,count;
    AlRecord entries[AL_LEDGER_MAX];
} AlLedger;
static BOOL alCleanupEnabled(void){
    return cfg.v[HISTORY_ON]&&(expireDays==7||expireDays==30||expireDays==90);
}
static ULONGLONG alNow(void){
    FILETIME t;GetSystemTimeAsFileTime(&t);
    return ((ULONGLONG)t.dwHighDateTime<<32)|t.dwLowDateTime;
}
static BOOL alIdentify(LPCWSTR path,AlRecord *r){
    LPCWSTR ext=PathFindExtensionW(path);
    if(_wcsicmp(ext,L".png")&&_wcsicmp(ext,L".jpg")&&_wcsicmp(ext,L".jpeg"))return FALSE;
    WCHAR drive[]={path[0],L':',L'\\',0},root[MAX_PATH];
    if(!alSafeDir(cfg.folder)||!alSafeFile(path)||GetDriveTypeW(drive)!=DRIVE_FIXED||
       FAILED(StringCchCopyW(root,MAX_PATH,cfg.folder))||!PathAddBackslashW(root)||
       _wcsnicmp(root,path,wcslen(root)))return FALSE;
    HANDLE h=CreateFileW(path,FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(h==INVALID_HANDLE_VALUE)return FALSE;
    BY_HANDLE_FILE_INFORMATION f;FILE_BASIC_INFO basic;
    BOOL ok=GetFileInformationByHandle(h,&f)&&GetFileInformationByHandleEx(h,FileBasicInfo,&basic,sizeof(basic))&&
        f.nNumberOfLinks==1&&!f.nFileSizeHigh&&f.nFileSizeLow&&(f.nFileIndexHigh||f.nFileIndexLow)&&
        !(f.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_READONLY));
    CloseHandle(h);if(!ok)return FALSE;
    ZeroMemory(r,sizeof(*r));StringCchCopyW(r->path,MAX_PATH,path);
    r->volume=f.dwVolumeSerialNumber;r->high=f.nFileIndexHigh;r->low=f.nFileIndexLow;r->bytes=f.nFileSizeLow;
    r->created=basic.CreationTime;r->written=basic.LastWriteTime;r->changed=basic.ChangeTime;
    return TRUE;
}
static BOOL alUnchanged(const AlRecord *record){
    AlRecord current;
    if(!alIdentify(record->path,&current))return FALSE;
    current.saved=record->saved;
    return !memcmp(&current,record,sizeof(current));
}
// A non-empty U5 queue without a binding is not evidence of an empty
// favorites list. Only the first new capture in an empty queue may bind it.
enum { AL_RET_ERROR=-1,AL_RET_PAUSED=-2 };
enum { AL_RET_MISSING=1,AL_RET_LEGACY,AL_RET_CHANGED,AL_RET_INTERRUPTED };
static int alBoundGallery(AlWorker *view,BOOL first,int *reason){
    WCHAR path[MAX_PATH];
    if(!alSafeDir(dataDir)||FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\gallery-v1.txt",dataDir)))return AL_RET_ERROR;
    AlBinding saved,actual;
    int exists=alReadBinding(&saved);if(exists<0)return AL_RET_ERROR;
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES){
        if(GetLastError()!=ERROR_FILE_NOT_FOUND)return AL_RET_ERROR;
        if(!first){*reason=AL_RET_MISSING;return AL_RET_PAUSED;}
        AlWorker empty={0};
        if(!alPrefsFile(&empty,TRUE))return AL_RET_ERROR;
    }
    AlIndexStamp stamp;HANDLE file;
    if(!alOpenIndex(path,&file,&stamp)||!stamp.present)return AL_RET_ERROR;
    // Only enrollment and the read-only status use this cache. Each actual
    // expiry decision and the detailed list parse and verify the same handle.
    static AlIndexStamp recent;
    static AlBinding cached;
    BOOL hit=!view&&(stamp.high||stamp.low)&&!memcmp(&stamp,&recent,sizeof(stamp));
    BOOL ok=TRUE;
    if(hit)actual=cached;
    else{
        AlWorker scratch={0};
        if(!view){scratch.heap=HeapCreate(0,0,0);view=&scratch;}
        view->prefs.stamp=stamp;
        memcpy(actual.tag,alBindingTag,sizeof(actual.tag));
        BY_HANDLE_FILE_INFORMATION info;
        ok=view->heap&&GetFileInformationByHandle(file,&info)&&info.nNumberOfLinks==1&&
           alReadStorage(view,stamp.bytes)&&alIndexRows(view,file,stamp.bytes)&&!view->prefs.damaged&&!view->prefs.ambiguous&&
           alSha256(file,NULL,stamp.bytes,actual.digest);
        if(scratch.heap)HeapDestroy(scratch.heap);
        if(ok&&view==&scratch){recent=stamp;cached=actual;}
    }
    if(ok&&(!exists||memcmp(&saved,&actual,sizeof(saved)))){
        if(!first){
            *reason=exists==2?AL_RET_INTERRUPTED:exists?AL_RET_CHANGED:AL_RET_LEGACY;
            CloseHandle(file);return AL_RET_PAUSED;
        }
        ok=alWriteBinding(exists?&saved:NULL,&actual);
    }
    CloseHandle(file);return ok?0:AL_RET_ERROR;
}
static BOOL alExpiryKnown(const AlRecord *r,BOOL *favorite){
    AlWorker prefs={0};prefs.heap=HeapCreate(0,0,0);if(!prefs.heap)return FALSE;
    int reason=0;
    BOOL ok=alBoundGallery(&prefs,FALSE,&reason)==0;
    AlMark *mark=ok?alMark(&prefs,r->path,FALSE):NULL;
    *favorite=mark&&(mark->mask&1);
    HeapDestroy(prefs.heap);return ok&&!prefs.prefs.damaged;
}

static BOOL alEligible(const AlRecord *r,ULONGLONG now){
    if(!alCleanupEnabled()||!r->saved||r->saved>now||now-r->saved<AL_DAY*expireDays||!alUnchanged(r))return FALSE;
    BOOL favorite;
    return alExpiryKnown(r,&favorite)&&!favorite;
}

// Per-item sink, scoped to this synchronous shell operation. Veto a direct
// delete or a file/profile change between queueing and the shell callback.
typedef struct { IFileOperationProgressSink iface;const AlRecord *record;ULONGLONG now;BOOL recycled,manual; } AlGuard;
typedef IFileOperationProgressSink AlSink;
static ULONG WINAPI alGuardRef(AlSink *s){(void)s;return 1;}
static HRESULT WINAPI alGuardQuery(AlSink *s,REFIID id,void **out){
    *out=NULL;
    if(!IsEqualIID(id,&IID_IUnknown)&&!IsEqualIID(id,&IID_IFileOperationProgressSink))return E_NOINTERFACE;
    *out=s;return S_OK;
}
static HRESULT WINAPI alBeforeTrash(AlSink *s,DWORD flags,IShellItem *item){
    AlGuard *g=(AlGuard*)s;PWSTR path=NULL;
    if(!(flags&TSF_DELETE_RECYCLE_IF_POSSIBLE)||FAILED(IShellItem_GetDisplayName(item,SIGDN_FILESYSPATH,&path)))return E_ABORT;
    BOOL ok=!_wcsicmp(path,g->record->path)&&(g->manual?alUnchanged(g->record):alEligible(g->record,g->now));
    CoTaskMemFree(path);return ok?S_OK:E_ABORT;
}
static HRESULT WINAPI alAfterTrash(AlSink *s,DWORD flags,IShellItem *item,HRESULT hr,IShellItem *dest){
    (void)flags;(void)item;
    ((AlGuard*)s)->recycled=SUCCEEDED(hr)&&dest!=NULL;return S_OK;
}
static HRESULT WINAPI alGuardOk(AlSink *s){(void)s;return S_OK;}
static HRESULT WINAPI alGuardFinish(AlSink *s,HRESULT hr){(void)s;return hr;}
static HRESULT WINAPI alGuardProgress(AlSink *s,UINT total,UINT done){(void)s;(void)total;(void)done;return S_OK;}
static BOOL alTrashChecked(const AlRecord *r,ULONGLONG now,BOOL manual){
    static IFileOperationProgressSinkVtbl methods={
        .QueryInterface=alGuardQuery,.AddRef=alGuardRef,.Release=alGuardRef,
        .StartOperations=alGuardOk,.FinishOperations=alGuardFinish,
        .PreDeleteItem=alBeforeTrash,.PostDeleteItem=alAfterTrash,.UpdateProgress=alGuardProgress,
        .ResetTimer=alGuardOk,.PauseTimer=alGuardOk,.ResumeTimer=alGuardOk
    };
    AlGuard guard={{&methods},r,now,FALSE,manual};
    WCHAR volume[]={r->path[0],L':',L'\\',0};
    SHQUERYRBINFO bin={.cbSize=sizeof(bin)};
    if(!(manual?alUnchanged(r):alEligible(r,now))||FAILED(SHQueryRecycleBinW(volume,&bin))||
       FAILED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED)))return FALSE;
    IFileOperation *op=NULL;IShellItem *item=NULL;
    DWORD flags=FOFX_RECYCLEONDELETE|FOFX_EARLYFAILURE|FOF_ALLOWUNDO|FOF_NOERRORUI|
        FOF_NOCONFIRMATION|FOF_SILENT|FOF_WANTNUKEWARNING;
    BOOL aborted=TRUE;
    BOOL ok=SUCCEEDED(CoCreateInstance(&CLSID_FileOperation,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOperation,(void**)&op))&&
        SUCCEEDED(SHCreateItemFromParsingName(r->path,NULL,&IID_IShellItem,(void**)&item))&&
        SUCCEEDED(IFileOperation_SetOperationFlags(op,flags))&&SUCCEEDED(IFileOperation_DeleteItem(op,item,&guard.iface))&&
        SUCCEEDED(IFileOperation_PerformOperations(op))&&SUCCEEDED(IFileOperation_GetAnyOperationsAborted(op,&aborted));
    if(item)IShellItem_Release(item);
    if(op)IFileOperation_Release(op);
    CoUninitialize();return ok&&!aborted&&guard.recycled;
}
static BOOL alTrash(const AlRecord *r,ULONGLONG now){return alTrashChecked(r,now,FALSE);}
static BOOL alLedgerIO(AlLedger *list,BOOL save){
    WCHAR path[MAX_PATH],tmp[MAX_PATH];
    if(!alSafeDir(dataDir)||FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\captures-v1.bin",dataDir))||
       FAILED(StringCchPrintfW(tmp,MAX_PATH,L"%s.%lu.tmp",path,GetCurrentProcessId())))return FALSE;
    const DWORD magic=0x314c5953;
    size_t header=offsetof(AlLedger,entries);
    if(!save){
        DWORD attr=GetFileAttributesW(path);
        if(attr==INVALID_FILE_ATTRIBUTES){list->magic=magic;list->count=0;return GetLastError()==ERROR_FILE_NOT_FOUND;}
        if(attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))return FALSE;
        FILE *f=_wfopen(path,L"rb");if(!f)return FALSE;
        BOOL ok=fread(list,1,header,f)==header&&list->magic==magic&&list->count<=AL_LEDGER_MAX&&
            fread(list->entries,sizeof(AlRecord),list->count,f)==list->count&&fgetc(f)==EOF&&!ferror(f);
        fclose(f);
        for(DWORD i=0;ok&&i<list->count;i++)if(list->entries[i].path[MAX_PATH-1])ok=FALSE;
        return ok;
    }
    FILE *f=_wfopen(tmp,L"wbx");if(!f)return FALSE;
    BOOL ok=fwrite(list,header+list->count*sizeof(AlRecord),1,f)==1;
    if(fclose(f))ok=FALSE;
    if(ok&&MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return TRUE;
    DeleteFileW(tmp);return FALSE;
}
static void alRecordShot(LPCWSTR path){
    AlRecord record;
    if(!alCleanupEnabled()||!alIdentify(path,&record))return;
    AlLedger *list=malloc(sizeof(*list));if(!list)return;
    int reason=0;
    if(alLedgerIO(list,FALSE)&&!alBoundGallery(NULL,!list->count,&reason)){
        record.saved=alNow();
        if(list->count==AL_LEDGER_MAX){
            list->count--;memmove(list->entries,list->entries+1,list->count*sizeof(record));
        }
        list->entries[list->count++]=record;alLedgerIO(list,TRUE);
    }
    free(list);
}
static void alScheduleExpiry(void){
    if(alCleanupEnabled())alRememberIndex();
    KillTimer(trayWnd,AL_EXPIRY);
    if(!testing&&alCleanupEnabled())SetTimer(trayWnd,AL_EXPIRY,60000,NULL);
}
static void alExpiryTick(void){
    KillTimer(trayWnd,AL_EXPIRY);
    if(testing||!alCleanupEnabled())return;
    if(al||worker){alScheduleExpiry();return;}
    // Remove the candidate from the ledger before entering the shell's
    // nested message loop. No stale write can replace a concurrent new shot.
    AlLedger *list=malloc(sizeof(*list));BOOL pending=FALSE;
    ULONGLONG now=alNow();
    if(list&&alLedgerIO(list,FALSE)&&list->count){
        AlRecord r=list->entries[0];
        // Keep the ledger entry for a later retry if the index is unavailable.
        BOOL favorite;
        if(r.saved<=now&&now-r.saved>=AL_DAY*expireDays&&alExpiryKnown(&r,&favorite)){
            list->count--;memmove(list->entries,list->entries+1,list->count*sizeof(r));
            if(alLedgerIO(list,TRUE)){pending=list->count>0;if(!favorite)alTrash(&r,now);}
        }
    }
    free(list);
    if(alCleanupEnabled())SetTimer(trayWnd,AL_EXPIRY,pending?1000:3600000,NULL);
}
