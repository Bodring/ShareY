// Exercise the production eligibility and pre-delete checks on private fixtures.
// Do not instantiate IFileOperation or call a delete / recycling operation.
#include "tests/PrivateClipboard.h"
static BOOL WINAPI watchExpiryRename(HANDLE,FILE_INFO_BY_HANDLE_CLASS,LPVOID,DWORD);
#define SetFileInformationByHandle watchExpiryRename
#define wWinMain ShareYRetentionApplication
#include "tray.c"
#undef wWinMain
#undef SetFileInformationByHandle
#include <assert.h>

// Inject a sharing violation exactly after the queue moved. All operations
// still use the real Windows API and the private fixture selected below.
static BOOL watchExpiry;
static HANDLE lockedPrefs;
static BOOL WINAPI watchExpiryRename(HANDLE file,FILE_INFO_BY_HANDLE_CLASS kind,LPVOID data,DWORD size){
    BOOL ok=SetFileInformationByHandle(file,kind,data,size);
    if(ok&&watchExpiry&&kind==FileRenameInfo){
        FILE_RENAME_INFO *target=data;
        size_t n=target->FileNameLength/sizeof(WCHAR);
        if(n>=4&&!wcsncmp(target->FileName+n-4,L".bak",4)){
            assert(!expireDays&&pvProfileExists()&&pvSamePrefs(ini,&pvActivePrefs));
            assert(wcsstr((LPCWSTR)pvActivePrefs.data,L"\nExpireDays=0\r\n"));
            watchExpiry=FALSE;
            lockedPrefs=CreateFileW(ini,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
            assert(lockedPrefs!=INVALID_HANDLE_VALUE);
        }
    }
    return ok;
}
static void sample(LPCWSTR path){
    HANDLE file=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    assert(file!=INVALID_HANDLE_VALUE);
    DWORD n=0;assert(WriteFile(file,"fixture",7,&n,NULL)&&n==7);
    CloseHandle(file);
}
static int expiryLabelsChecked;
static void WINAPI checkExpiryLabels(int event,int days,int count,LPCWSTR names){
    assert(event==PV_AGE_LIST&&days==7&&count==3);
    assert(!wcscmp(names,L"Серия 1.png\n2026-01\\Серия 1.png\n2026-02\\Серия 1.png\n"));
    expiryLabelsChecked++;
}
static void WINAPI checkFullExpiryList(int event,int days,int count,LPCWSTR names){
    LPCWSTR expected[]={L"Серия 1.png\n",L"2026-01\\Серия 1.png\n",L"2026-02\\Серия 1.png\n"};
    assert(event==PV_AGE_LIST&&days==7&&count==AL_LEDGER_MAX);
    for(int i=0;i<count;i++){
        LPCWSTR row=expected[i%3];size_t n=wcslen(row);
        assert(!wcsncmp(names,row,n));names+=n;
    }
    assert(!*names);expiryLabelsChecked++;
}
static void testRelativeNames(void){
    AlLedger *q=malloc(sizeof(*q));assert(q&&alLedgerIO(q,FALSE)&&q->count==1);
    ULONGLONG saved=q->entries[0].saved;
    for(int month=1;month<=2;month++){
        WCHAR path[MAX_PATH];
        assert(SUCCEEDED(StringCchPrintfW(path,MAX_PATH,L"%s\\2026-%02d",cfg.folder,month)));
        assert(CreateDirectoryW(path,NULL)&&PathAppendW(path,L"Серия 1.png"));sample(path);
        assert(alIdentify(path,&q->entries[q->count]));q->count++;
    }
    for(DWORD i=0;i<q->count;i++)q->entries[i].saved=alNow()-AL_DAY*8;
    assert(alLedgerIO(q,TRUE));
    PVCallback previous=pvNotify;pvNotify=checkExpiryLabels;
    pvExpiryList(7);
    size_t n=wcslen(cfg.folder);assert(PathAddBackslashW(cfg.folder));pvExpiryList(7);
    cfg.folder[n]=0;pvNotify=previous;assert(expiryLabelsChecked==2);
    // Repeat the same three verified fixtures with distinct saved times.
    // The complete list exceeds the old 4096-character callback buffer.
    for(DWORD i=3;i<AL_LEDGER_MAX;i++){
        q->entries[i]=q->entries[i%3];q->entries[i].saved-=i;
    }
    q->count=AL_LEDGER_MAX;assert(alLedgerIO(q,TRUE));
    BYTE digest[32];DWORD size=(DWORD)(offsetof(AlLedger,entries)+q->count*sizeof(AlRecord));
    assert(alSha256(NULL,q,size,digest));
    pvNotify=checkFullExpiryList;pvExpiryList(7);pvNotify=previous;
    assert(expiryLabelsChecked==3&&!memcmp(digest,pvPendingExpiry.digest,sizeof(digest)));
    assert(alLedgerIO(q,FALSE)&&q->count==AL_LEDGER_MAX);
    BYTE after[32];assert(alSha256(NULL,q,size,after)&&!memcmp(digest,after,sizeof(digest)));
    pvForgetExpiry();
    q->count=1;q->entries[0].saved=saved;assert(alLedgerIO(q,TRUE));free(q);
    puts("S16-03 all 2048 relative paths, ordering and unchanged ledger OK");
}
static void testExpiryRestart(void){
    WCHAR dir[MAX_PATH],index[MAX_PATH],held[MAX_PATH];
    assert(testing&&pvIsTest&&GetFullPathNameW(L"tray-test-profile",MAX_PATH,dir,NULL));
    assert(!wcscmp(dir,dataDir)&&!pvProfileExists()&&GetFileAttributesW(ini)==INVALID_FILE_ATTRIBUTES&&GetLastError()==ERROR_FILE_NOT_FOUND);
    assert(PathCombineW(index,dataDir,L"gallery-v1.txt")&&PathCombineW(held,dataDir,L"paused.txt"));
    AlLedger *q=malloc(sizeof(*q));assert(q&&alLedgerIO(q,FALSE)&&q->count==1);
    AlRecord prior=q->entries[0];
    // paths() has already selected the private fixture. Use the production
    // writer here without starting the app, timers or hotkeys.
    testing=FALSE;
    assert(pvSetExpiryDays(90)&&MoveFileW(index,held));
    pvExpiryStatus();assert(alRestartExpiry(7)==AL_RET_ERROR);
    pvExpiryList(7);assert(alRestartExpiry(30)==AL_RET_ERROR&&alRestartExpiry(7)==AL_RET_ERROR);
    pvExpiryList(7);assert(MoveFileW(held,index)&&alRestartExpiry(7)==AL_RET_ERROR);
    assert(expireDays==90&&MoveFileW(index,held));
    pvExpiryList(7);
    HANDLE lock=CreateFileW(ini,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    assert(lock!=INVALID_HANDLE_VALUE&&alRestartExpiry(7)==AL_RET_ERROR&&expireDays==90);
    CloseHandle(lock);
    assert(alLedgerIO(q,FALSE)&&q->count==1&&!memcmp(&prior,q->entries,sizeof(prior)));
    pvExpiryList(7);watchExpiry=TRUE;
    assert(alRestartExpiry(7)==AL_RET_ERROR&&!watchExpiry&&!expireDays);
    CloseHandle(lockedPrefs);
    assert(alRestartExpiry(7)==AL_RET_ERROR&&alLedgerIO(q,FALSE)&&q->count==1&&!memcmp(&prior,q->entries,sizeof(prior)));
    pvExpiryList(7);assert(!alRestartExpiry(7)&&expireDays==7);
    assert(alRestartExpiry(7)==AL_RET_ERROR&&alLedgerIO(q,FALSE)&&!q->count);
    testing=TRUE;
    assert(MoveFileW(held,index));
    q->count=1;q->entries[0]=prior;assert(alLedgerIO(q,TRUE));free(q);
    puts("S16-03 paused queue: stale request, restored index, blocked initial/final writes, replay and restart OK");
}
static void testExpiryReview(void){
    // testExpiryRestart has selected and initialized the isolated profile.
    WCHAR dir[MAX_PATH],second[MAX_PATH],recent[MAX_PATH],binding[MAX_PATH],held[MAX_PATH];
    assert(testing&&pvIsTest&&pvProfileExists()&&GetFullPathNameW(L"tray-test-profile",MAX_PATH,dir,NULL));
    assert(!wcscmp(dir,dataDir)&&alBindingPath(binding)&&PathCombineW(held,dataDir,L"old-binding"));
    assert(PathCombineW(second,cfg.folder,L"2026-01\\Серия 1.png"));
    assert(PathCombineW(recent,cfg.folder,L"2026-02\\Серия 1.png"));
    AlLedger *q=malloc(sizeof(*q));assert(q&&alLedgerIO(q,FALSE)&&q->count==1);
    AlRecord original=q->entries[0];
    assert(alIdentify(second,&q->entries[1])&&alIdentify(recent,&q->entries[2]));
    q->entries[0].saved=q->entries[1].saved=alNow()-AL_DAY*8;
    q->entries[2].saved=alNow();q->count=3;assert(alLedgerIO(q,TRUE));
    testing=FALSE;
    assert(pvSetExpiryDays(90));
    // Wrong duration, a newly changed policy, and a U5 queue without
    // the binding must never inherit the previous approval.
    pvExpiryList(7);assert(!pvConfirmExpiry(30)&&!pvConfirmExpiry(7));
    pvExpiryList(7);assert(pvSetExpiryDays(30)&&!pvConfirmExpiry(7)&&expireDays==30);
    pvExpiryList(7);assert(MoveFileW(binding,held)&&!pvConfirmExpiry(7));
    pvExpiryList(7);assert(!pvConfirmExpiry(7)&&MoveFileW(held,binding));
    AlWorker w={0};w.heap=HeapCreate(0,0,0);assert(w.heap&&alPrefsFile(&w,FALSE));
    AlMark *m=alMark(&w,original.path,TRUE);assert(m);m->mask=1;assert(alPrefsFile(&w,TRUE));
    pvExpiryList(7);
    m->mask=0;assert(alPrefsFile(&w,TRUE));
    // Unstarring an excluded capture cannot add it to the approved set.
    assert(pvConfirmExpiry(7)&&expireDays==7&&!pvConfirmExpiry(7));
    assert(alLedgerIO(q,FALSE)&&q->count==2&&!wcscmp(q->entries[0].path,second)&&!wcscmp(q->entries[1].path,recent));
    pvExpiryList(7);
    m=alMark(&w,second,TRUE);assert(m);m->mask=1;assert(alPrefsFile(&w,TRUE));
    assert(pvConfirmExpiry(7)&&alLedgerIO(q,FALSE)&&q->count==1&&!wcscmp(q->entries[0].path,recent));
    m->mask=0;assert(alPrefsFile(&w,TRUE));HeapDestroy(w.heap);
    assert(!pvConfirmExpiry(7)&&alLedgerIO(q,FALSE)&&q->count==1);
    testing=TRUE;q->entries[0]=original;assert(alLedgerIO(q,TRUE));free(q);
    puts("S16-03 single-use review, age change, U5 queue, unstar, late favorite and retained younger record OK");
}

int wmain(void){
    testing=TRUE;pvIsTest=TRUE;inst=GetModuleHandleW(NULL);
    assert(paths());
    assert(CreateDirectoryW(dataDir,NULL));
    assert(CreateDirectoryW(L"shots",NULL)&&CreateDirectoryW(L"shots-more",NULL));
    WCHAR path[MAX_PATH],other[MAX_PATH],index[MAX_PATH];
    assert(GetFullPathNameW(L"shots",MAX_PATH,cfg.folder,NULL));
    assert(GetFullPathNameW(L"shots\\Серия 1.png",MAX_PATH,path,NULL));sample(path);
    assert(GetFullPathNameW(L"shots-more\\Серия 1.png",MAX_PATH,other,NULL));sample(other);
    AlRecord wrong;
    assert(!alIdentify(other,&wrong));
    AlLedger *list=malloc(sizeof(*list));assert(list);
    assert(expireDays==0);cfg.v[HISTORY_ON]=1;alRecordShot(path);
    assert(alLedgerIO(list,FALSE)&&!list->count);
    expireDays=7;alRecordShot(path);assert(alLedgerIO(list,FALSE)&&list->count==1);
    AlRecord r=list->entries[0];free(list);
    assert(!_wcsicmp(r.path,path));
    testRelativeNames();
    testExpiryRestart();
    testExpiryReview();
    ULONGLONG later=r.saved+AL_DAY*7;
    assert(!alEligible(&r,later-1)&&alEligible(&r,later)&&!alEligible(&r,r.saved-1));
    expireDays=30;assert(!alEligible(&r,later)&&alEligible(&r,r.saved+30*AL_DAY));
    expireDays=90;assert(!alEligible(&r,r.saved+89*AL_DAY)&&alEligible(&r,r.saved+90*AL_DAY));
    expireDays=7;cfg.v[HISTORY_ON]=0;assert(!alEligible(&r,later));cfg.v[HISTORY_ON]=1;
    AlWorker prefs={0};prefs.heap=HeapCreate(0,0,0);assert(prefs.heap);
    assert(alPrefsFile(&prefs,FALSE)&&prefs.prefs.stamp.present);
    AlMark *fav=alMark(&prefs,path,TRUE);assert(fav);fav->mask=1;
    assert(alPrefsFile(&prefs,TRUE)&&!alEligible(&r,later));fav->mask=0;assert(alPrefsFile(&prefs,TRUE));
    assert(PathCombineW(index,dataDir,L"gallery-v1.txt"));
    FILE *bad=_wfopen(index,L"wb");assert(bad);fputs("invalid",bad);fclose(bad);
    assert(!alEligible(&r,later)&&!alPrefsFile(&prefs,TRUE));
    char data[8]={0};
    FILE *verify=_wfopen(index,L"rb");assert(verify);
    assert(fread(data,1,sizeof(data),verify)==7&&!memcmp(data,"invalid",7));fclose(verify);
    WCHAR alternate[MAX_PATH],missing[MAX_PATH];
    assert(GetFullPathNameW(L"shots\\серия 1.png",MAX_PATH,alternate,NULL));
    assert(PathCombineW(missing,dataDir,L"gallery-held.txt"));
    FILE *out=_wfopen(index,L"wt, ccs=UTF-8");assert(out);
    assert(fwprintf(out,L"ShareY.Gallery.1\nP1\t%s\n",alternate)>0&&fclose(out)==0);
    assert(!alEligible(&r,later));
    assert(MoveFileW(index,missing)&&!alEligible(&r,later)&&MoveFileW(missing,index));
    out=_wfopen(index,L"wt, ccs=UTF-8");assert(out);
    assert(fwprintf(out,L"ShareY.Gallery.1\nP1\t%s\nP2\t%s\n",alternate,path)>0&&fclose(out)==0);
    assert(!alEligible(&r,later));
    out=_wfopen(index,L"wb");assert(out);
    const char abnormal[]="ShareY.Gallery.1\nA0\tX\x1a" "Y\n";
    assert(fwrite(abnormal,1,sizeof(abnormal)-1,out)==sizeof(abnormal)-1&&fclose(out)==0);
    assert(!alEligible(&r,later));
    out=_wfopen(index,L"wt, ccs=UTF-8");assert(out);
    assert(fwprintf(out,L"ShareY.Gallery.1\nA0\tAlbum\nP2\t%s\n",path)>0&&fclose(out)==0);
    assert(!alEligible(&r,later));
    // A valid but different replacement must not reactivate an old queue.
    FILE *clean=_wfopen(index,L"wt, ccs=UTF-8");assert(clean);
    assert(fwprintf(clean,L"ShareY.Gallery.1\n")>0&&fclose(clean)==0&&alEligible(&r,later));
    HeapDestroy(prefs.heap);
    puts("S16-03 opt-in, exactly 7/30/90 days, history off, Unicode favorites, duplicate and missing indexes, invalid bytes, stale write, future timestamp, adjacent directory OK");
    assert(SUCCEEDED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED)));
    IShellItem *item=NULL,*adjacent=NULL;
    assert(SUCCEEDED(SHCreateItemFromParsingName(path,NULL,&IID_IShellItem,(void**)&item)));
    assert(SUCCEEDED(SHCreateItemFromParsingName(other,NULL,&IID_IShellItem,(void**)&adjacent)));
    AlGuard guard={.record=&r,.now=later,.root=cfg.folder};
    DWORD recycle=TSF_DELETE_RECYCLE_IF_POSSIBLE;
    for(int i=0;i<2;i++){
        guard.manual=i;
        assert(alBeforeTrash(&guard.iface,0,item)==E_ABORT);
        assert(alBeforeTrash(&guard.iface,recycle,adjacent)==E_ABORT);
        assert(alBeforeTrash(&guard.iface,recycle,item)==S_OK);
    }
    assert(CreateHardLinkW(L"shots\\link.png",path,NULL));
    assert(!alEligible(&r,later)&&!alIdentifyAt(path,&wrong,cfg.folder));
    assert(alBeforeTrash(&guard.iface,recycle,item)==E_ABORT);
    IShellItem_Release(item);IShellItem_Release(adjacent);CoUninitialize();
    WCHAR file[MAX_PATH];
    assert(GetFullPathNameW(L"shots\\test.jpg",MAX_PATH,file,NULL));sample(file);
    assert(alIdentify(file,&r));r.saved=alNow();
    assert(alEligible(&r,r.saved+7*AL_DAY));
    FILE *stream=_wfopen(file,L"ab");assert(stream);fputc(42,stream);fclose(stream);
    assert(!alEligible(&r,r.saved+7*AL_DAY)&&!alUnchangedAt(&r,cfg.folder));
    assert(fileExists(path)&&fileExists(other)&&fileExists(file));
    puts("S18-10 real Windows shell items: refuse permanent deletion, wrong path, link, changed file, allow only exact recycle request. No deletion executed");
    return 0;
}
