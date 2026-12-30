#pragma once
// One review on the tray thread. Consent is single-use and tied to the
// exact ledger, prior policy and requested interval.
typedef struct {
    int reason,days,prior;
    ULONGLONG reviewed;
    AlBinding gallery;
    BYTE digest[32],offered[(AL_LEDGER_MAX+7)/8];
} PvExpiryPlan;
static PvExpiryPlan pvPendingExpiry;
static void pvForgetExpiry(void){pvPendingExpiry=(PvExpiryPlan){0};}
static BOOL pvLedgerInfo(HANDLE file,BY_HANDLE_FILE_INFORMATION *info){
    return GetFileInformationByHandle(file,info)&&info->nNumberOfLinks==1&&!info->nFileSizeHigh&&
        info->nFileSizeLow<=sizeof(AlLedger)&&!(info->dwFileAttributes&
        (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DEVICE));
}
static int alInspectExpiry(AlLedger *list,AlWorker *view,PvExpiryPlan *plan,BOOL verified){
    if(!list||!alLedgerIO(list,FALSE))return AL_RET_ERROR;
    if(!list->count){
        if(verified)return AL_RET_ERROR;
        // An empty queue is normal on first use. A broken index or marker
        // still prevents future enrollment. Report that in the confirmation.
        AlBinding saved;
        if(view&&(alReadBinding(&saved)<0||!alPrefsFile(view,FALSE)||view->prefs.ambiguous))return AL_RET_ERROR;
        return 0;
    }
    int reason=0,status=verified?0:alBoundGallery(view,FALSE,&reason);
    if(plan&&(status==0||status==AL_RET_PAUSED)){
        DWORD n=(DWORD)(offsetof(AlLedger,entries)+list->count*sizeof(AlRecord));
        if(!alSha256(NULL,list,n,plan->digest))return AL_RET_ERROR;
        plan->reason=reason;
    }
    return status;
}
static BOOL pvSetExpiryDays(int days){
    int previous=expireDays;expireDays=days;
    if(storePrefs(&cfg))return TRUE;
    expireDays=previous;return FALSE;
}
static BOOL pvRenameExpiry(HANDLE file,LPCWSTR path){
    union { FILE_RENAME_INFO name; BYTE storage[sizeof(FILE_RENAME_INFO)+MAX_PATH*sizeof(WCHAR)]; } target={0};
    target.name.FileNameLength=(DWORD)(wcslen(path)*sizeof(WCHAR));
    memcpy(target.name.FileName,path,target.name.FileNameLength);
    return SetFileInformationByHandle(file,FileRenameInfo,&target,sizeof(target));
}
// Replace the queue only for an explicit restart or to retire already due
// entries excluded by the review. Never overwrite a concurrent replacement.
static BOOL pvReplaceExpiry(const PvExpiryPlan *prior,const AlLedger *keep){
    int reason=0;
    WCHAR path[MAX_PATH],backup[MAX_PATH];ULONGLONG now=alNow();
    if(FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\captures-v1.bin",dataDir))||
       FAILED(StringCchPrintfW(backup,MAX_PATH,L"%s\\captures-%08lx%08lx.bak",dataDir,(DWORD)(now>>32),(DWORD)now)))return FALSE;
    HANDLE file=CreateFileW(path,GENERIC_READ|DELETE,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(file==INVALID_HANDLE_VALUE)return FALSE;
    BYTE digest[32];BY_HANDLE_FILE_INFORMATION info;
    BOOL ok=pvLedgerInfo(file,&info)&&
        alSha256(file,NULL,info.nFileSizeLow,digest)&&!memcmp(digest,prior->digest,sizeof(digest));
    BOOL archived=ok&&pvSetExpiryDays(0)&&
        alBoundGallery(NULL,FALSE,&reason)==(prior->reason?AL_RET_PAUSED:0)&&reason==prior->reason&&
        pvRenameExpiry(file,backup);
    BOOL installed=FALSE;
    if(archived&&keep&&keep->count){
        DWORD bytes=(DWORD)(offsetof(AlLedger,entries)+keep->count*sizeof(AlRecord));
        installed=pvWriteSide(path,&(PVPrefsFile){0},keep,bytes);
    }
    ok=archived&&(!keep||!keep->count||installed)&&pvSetExpiryDays(prior->days);
    if(archived&&!installed&&!ok&&pvRenameExpiry(file,path))archived=FALSE;
    CloseHandle(file);
    if(archived&&prior->reason==AL_RET_MISSING)InterlockedExchange(&alIndexSeen,0);
    return ok;
}
static int alRestartExpiry(int days){
    PvExpiryPlan prior=pvPendingExpiry;int reason=0;
    pvForgetExpiry();
    if(!prior.reason||!cfg.v[HISTORY_ON]||days!=prior.days||expireDays!=prior.prior||
       alBoundGallery(NULL,FALSE,&reason)!=AL_RET_PAUSED||reason!=prior.reason)return AL_RET_ERROR;
    return pvReplaceExpiry(&prior,NULL)?0:AL_RET_ERROR;
}
static void pvExpiryStatus(void){
    int status=0;
    pvForgetExpiry();
    if(alCleanupEnabled()){
        AlLedger *list=malloc(sizeof(*list));
        status=alInspectExpiry(list,NULL,NULL,FALSE);free(list);
    }
    pvEmit(PV_AGE_LIST,0,status,L"");
}
// Tie each offered record to the complete ledger before reusing any
// storage. Return the number offered on preview or excluded on confirmation.
static int pvExpiryScan(int days,AlLedger *l,PvExpiryPlan *plan,const PvExpiryPlan *prior,BOOL verified){
    AlWorker prefs={0};if(!verified)prefs.heap=HeapCreate(0,0,0);
    int count=!verified&&!prefs.heap?AL_RET_ERROR:alInspectExpiry(l,&prefs,plan,verified);
    if(!count&&!prior&&l->count){
        WCHAR path[MAX_PATH];
        if(FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\gallery-v1.txt",dataDir))||
           !alHashIndex(path,&prefs.prefs.stamp,&plan->gallery))count=AL_RET_ERROR;
    }
    if(!count&&prior&&memcmp(plan->digest,prior->digest,sizeof(plan->digest)))count=AL_RET_ERROR;
    if(!count){
        plan->reviewed=alNow();
        ULONGLONG now=prior?max(prior->reviewed,plan->reviewed):plan->reviewed;
        DWORD keep=0;
        for(unsigned i=0;i<l->count;i++){
            const AlRecord *r=&l->entries[i];
            BYTE bit=(BYTE)(1u<<(i%8));
            BOOL due=r->saved&&r->saved<=now&&now-r->saved>=AL_DAY*days;
            AlMark *m=due&&!verified?alMark(&prefs,r->path,FALSE):NULL;
            if(prefs.prefs.damaged){count=AL_RET_ERROR;break;}
            BOOL favorite=m&&(m->mask&1);
            if(prior){
                // Keep younger captures and previously offered candidates
                // only. A later unstar must never revive an excluded file.
                if(!due||(!favorite&&(prior->offered[i/8]&bit))){
                    if(keep!=i)l->entries[keep]=*r;
                    keep++;
                }
                continue;
            }
            if(!due||favorite||!alUnchanged(r))continue;
            plan->offered[i/8]|=bit;
            count++;
        }
        if(prior&&!count){count=(int)(l->count-keep);l->count=keep;}
    }
    if(prefs.heap)HeapDestroy(prefs.heap);
    return count;
}
// The ledger is a disposable, verified copy. Once the digest and all bits
// are final, pack names into its consumed prefix. memmove allows a path to
// overlap its own destination; no write can reach an unread record.
static LPCWSTR pvExpiryNames(AlLedger *list,const PvExpiryPlan *plan,int expected){
    WCHAR root[MAX_PATH];
    if(!list||!plan||expected<=0||list->count>AL_LEDGER_MAX||
       FAILED(StringCchCopyW(root,MAX_PATH,cfg.folder))||!PathAddBackslashW(root))return NULL;
    DWORD count=list->count;
    size_t prefix=wcslen(root),used=0;
    BYTE *out=(BYTE*)list;
    for(DWORD i=0;i<count;i++){
        if(!(plan->offered[i/8]&(1u<<(i%8))))continue;
        LPCWSTR path=list->entries[i].path;
        if(path[MAX_PATH-1]||_wcsnicmp(path,root,prefix)||!alIndexValue(path+prefix))return NULL;
        size_t bytes=wcslen(path+prefix)*sizeof(WCHAR);
        if(used+bytes+sizeof(L"\n")>offsetof(AlLedger,entries)+(i+1)*sizeof(AlRecord))return NULL;
        memmove(out+used,path+prefix,bytes);
        memcpy(out+used+bytes,L"\n",sizeof(L"\n"));
        used+=bytes+sizeof(WCHAR);
        expected--;
    }
    return !expected?(LPCWSTR)(void*)list:NULL;
}
static void pvExpiryList(int days){
    pvForgetExpiry();
    if(days!=0&&days!=7&&days!=30&&days!=90)return;
    AlLedger *list=days?malloc(sizeof(*list)):NULL;
    int count=days?pvExpiryScan(days,list,&pvPendingExpiry,NULL,FALSE):0;
    LPCWSTR names=count>0?pvExpiryNames(list,&pvPendingExpiry,count):L"";
    if(!names)count=AL_RET_ERROR;
    if(count>=0||count==AL_RET_PAUSED){
        pvPendingExpiry.days=days;
        pvPendingExpiry.prior=expireDays;
    }else pvForgetExpiry();
    pvEmit(PV_AGE_LIST,days,count,names?names:L"");
    free(list);
}
static BOOL pvConfirmExpiry(int days){
    PvExpiryPlan prior=pvPendingExpiry,now={0};
    pvForgetExpiry();
    if(!days||!cfg.v[HISTORY_ON]||prior.reason||days!=prior.days||expireDays!=prior.prior)return FALSE;
    // Block replacement of existing metadata between validation and save.
    WCHAR path[MAX_PATH];AlIndexStamp stamp;HANDLE index,ledger;
    if(!alSafeDir(dataDir)||FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\gallery-v1.txt",dataDir))||
       !alOpenIndex(path,&index,&stamp))return FALSE;
    // Only this confirmation may reuse its own review, and only after
    // rehashing the locked index and checking the current binding.
    AlBinding binding;BY_HANDLE_FILE_INFORMATION info;BYTE digest[32];
    BOOL verified=index!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(index,&info)&&info.nNumberOfLinks==1&&
        alReadBinding(&binding)==1&&!memcmp(&binding,&prior.gallery,sizeof(binding))&&
        alSha256(index,NULL,stamp.bytes,digest)&&!memcmp(digest,binding.digest,sizeof(digest));
    BOOL ok=SUCCEEDED(StringCchPrintfW(path,MAX_PATH,L"%s\\captures-v1.bin",dataDir));
    ledger=ok?CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL):INVALID_HANDLE_VALUE;
    ok=ok&&(ledger==INVALID_HANDLE_VALUE?GetLastError()==ERROR_FILE_NOT_FOUND:pvLedgerInfo(ledger,&info));
    AlLedger *list=ok?malloc(sizeof(*list)):NULL;
    int excluded=list?pvExpiryScan(days,list,&now,&prior,verified):AL_RET_ERROR;
    if(!excluded)ok=pvSetExpiryDays(days);
    if(ledger!=INVALID_HANDLE_VALUE)CloseHandle(ledger);
    if(excluded)ok=excluded>0&&pvReplaceExpiry(&prior,list);
    free(list);
    if(index!=INVALID_HANDLE_VALUE)CloseHandle(index);
    if(ok||expireDays!=prior.prior)alScheduleExpiry();
    return ok;
}
static void pvColorList(PVRequest *cmd){
    if(cmd->a==1){
        COLORREF values[PICKED_COUNT];int n=0;
        for(WCHAR *s=cmd->text;*s;){
            if(n>=PICKED_COUNT||*s++!='#')return;
            WCHAR *end;unsigned long rgb=wcstoul(s,&end,16);
            if(end-s!=6||(*end&&*end!=',')||rgb>0xffffff)return;
            values[n++]=RGB(rgb>>16,(rgb>>8)&255,rgb&255);
            s=*end?end+1:end;
        }
        clearPickedColors();
        while(n)rememberPickedColor(values[--n]);
        hdrHistoryChanged();
    }
    WCHAR colors[100]={0};
    for(int i=0;i<recentColorCount;i++){
        WCHAR hex[12];COLORREF c=recentColors[i];
        StringCchPrintfW(hex,ARRAYSIZE(hex),L"#%02X%02X%02X,",GetRValue(c),GetGValue(c),GetBValue(c));
        StringCchCatW(colors,ARRAYSIZE(colors),hex);
    }
    pvEmit(PV_COLORS_LIST,0,recentColorCount,colors);
}
