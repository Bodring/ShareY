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
static BOOL alEligible(const AlRecord *r,ULONGLONG now){
    if(!alCleanupEnabled()||!r->saved||r->saved>now||now-r->saved<AL_DAY*expireDays||!alUnchanged(r))return FALSE;
    AlWorker prefs={0};prefs.heap=HeapCreate(0,0,0);if(!prefs.heap)return FALSE;
    BOOL ok=alPrefsFile(&prefs,FALSE);
    AlMark *mark=alMark(&prefs,r->path,FALSE);
    ok=ok&&(!mark||!(mark->mask&1));
    HeapDestroy(prefs.heap);return ok;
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
    if(alLedgerIO(list,FALSE)){
        record.saved=alNow();
        if(list->count==AL_LEDGER_MAX){
            list->count--;memmove(list->entries,list->entries+1,list->count*sizeof(record));
        }
        list->entries[list->count++]=record;alLedgerIO(list,TRUE);
    }
    free(list);
}
static void alScheduleExpiry(void){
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
        if(r.saved<=now&&now-r.saved>=AL_DAY*expireDays){
            list->count--;memmove(list->entries,list->entries+1,list->count*sizeof(r));
            if(alLedgerIO(list,TRUE)){pending=list->count>0;alTrash(&r,now);}
        }
    }
    free(list);
    if(alCleanupEnabled())SetTimer(trayWnd,AL_EXPIRY,pending?1000:3600000,NULL);
}
