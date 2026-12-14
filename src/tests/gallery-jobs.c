#define wWinMain GalleryUnusedMain
#include "../tray.c"
#undef wWinMain
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Line %d failed: %s (win32 %lu)\n",__LINE__,#x,GetLastError());exit(1);}}while(0)

static void finishJob(AlJob *j,UINT id){
    ULONGLONG start=GetTickCount64();
    while(j->done<j->count&&GetTickCount64()-start<20000){alJobTick(id);Sleep(20);}
    CHECK(j->done==j->count&&!j->errors&&!j->process);
}
static HANDLE pendingSearch(AlFile *f){
    alReset();wcscpy(al->query,L"absent");
    CHECK(!alMatch(f)&&al->lookup.count==1);
    alJobTick(AL_LOOKUP);HANDLE process=NULL;
    CHECK(al->lookup.busy&&DuplicateHandle(GetCurrentProcess(),al->lookup.process,GetCurrentProcess(),&process,SYNCHRONIZE,FALSE,0));
    return process;
}
static void stopped(HANDLE process){
    CHECK(WaitForSingleObject(process,1000)==WAIT_OBJECT_0);CloseHandle(process);
}
int wmain(int argc,WCHAR **argv){
    testing=TRUE;CHECK(paths());currentLanguage=1;
    CHECK(GetFullPathNameW(L"shots",MAX_PATH,cfg.folder,NULL));
    mainWnd=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,NULL,NULL,NULL);CHECK(mainWnd);
    al=calloc(1,sizeof(*al));al->w=calloc(1,sizeof(*al->w));
    AlWorker *w=al->w;w->heap=HeapCreate(0,0,0);w->refs=1;w->wake=CreateEventW(NULL,FALSE,FALSE,NULL);
    WCHAR path[MAX_PATH],dest[MAX_PATH],other[MAX_PATH];
    CHECK(GetFullPathNameW(L"shots\\fixture.png",MAX_PATH,path,NULL)&&GetFullPathNameW(L"copies",MAX_PATH,dest,NULL));
    AlFile file={.path=path,.kind=1};AlMonth month={.files=&file,.loaded=TRUE,.n=1};al->months=1;w->months=&month;
    alReset();wcscpy(al->query,L"ShareY");
    CHECK(!alMatch(&file)&&!al->lookup.count);
    al->searchText=TRUE;
    alReset();wcscpy(al->query,L"   ");CHECK(!alMatch(&file)&&!al->lookup.count);
    alReset();wcscpy(al->query,L"fixture");CHECK(alMatch(&file)&&!al->lookup.count);
    HANDLE old=pendingSearch(&file);
    alReset();stopped(old);wcscpy(al->query,L"capture");CHECK(!alMatch(&file));
    finishJob(&al->lookup,AL_LOOKUP);CHECK(alMatch(&file));
    for(int i=0;i<2;i++){
        AlJob *j=&al->copies;j->limit=i?-1920:720;wcscpy(j->folder,dest);
        CHECK(alEnqueue(j,path)&&alEnqueue(j,path));
        finishJob(j,AL_CONVERT);alCancelJob(j);
    }
    HANDLE last=pendingSearch(&file);alClose();stopped(last);
    puts("OCR opt-in, query change, match, close, export OK");
    CHECK(expireDays==0);cfg.v[HISTORY_ON]=1;alRecordShot(path);
    AlLedger *list=malloc(sizeof(*list));CHECK(alLedgerIO(list,FALSE)&&!list->count);
    expireDays=30;CHECK(storePrefs(&cfg));expireDays=0;readPrefs();
    CHECK(expireDays==30&&cfg.v[HISTORY_ON]);
    CHECK(WritePrivateProfileStringW(L"Lite",L"ExpireDays",L"1",ini));readPrefs();CHECK(!expireDays);
    expireDays=7;alRecordShot(path);CHECK(alLedgerIO(list,FALSE)&&list->count==1);
    AlRecord r=list->entries[0];free(list);
    ULONGLONG later=r.saved+AL_DAY*7;
    CHECK(!alEligible(&r,later-1)&&alEligible(&r,later));
    cfg.v[HISTORY_ON]=0;CHECK(!alEligible(&r,later));cfg.v[HISTORY_ON]=1;
    expireDays=30;CHECK(!alEligible(&r,later)&&alEligible(&r,r.saved+30*AL_DAY));
    expireDays=90;CHECK(!alEligible(&r,r.saved+89*AL_DAY)&&alEligible(&r,r.saved+90*AL_DAY));expireDays=7;
    AlWorker prefs={0};prefs.heap=HeapCreate(0,0,0);
    AlMark *fav=alMark(&prefs,path,TRUE);CHECK(fav);fav->mask=1;
    CHECK(alPrefsFile(&prefs,TRUE)&&!alEligible(&r,later));fav->mask=0;CHECK(alPrefsFile(&prefs,TRUE));
    WCHAR index[MAX_PATH];CHECK(PathCombineW(index,dataDir,L"gallery-v1.txt"));
    FILE *broken=_wfopen(index,L"wb");CHECK(broken);fputs("broken",broken);fclose(broken);
    CHECK(!alEligible(&r,later)&&alPrefsFile(&prefs,TRUE));
    HeapDestroy(prefs.heap);
    AlRecord dummy;
    CHECK(GetFullPathNameW(L"shots\\movie.mp4",MAX_PATH,other,NULL)&&!alIdentify(other,&dummy));
    CHECK(GetFullPathNameW(L"shots-extra\\fixture.png",MAX_PATH,other,NULL)&&!alIdentify(other,&dummy));
    CHECK(GetFullPathNameW(L"shots\\mutable.png",MAX_PATH,other,NULL)&&CopyFileW(path,other,TRUE));
    CHECK(alIdentify(other,&dummy));dummy.saved=r.saved;
    FILE *f=_wfopen(other,L"ab");CHECK(f);fputc(42,f);fclose(f);CHECK(!alEligible(&dummy,later));
    CHECK(alIdentify(other,&dummy));dummy.saved=r.saved;
    CHECK(MoveFileW(other,L"shots\\moved.png")&&!alEligible(&dummy,later));
    CHECK(CopyFileW(L"shots\\moved.png",other,TRUE)&&!alEligible(&dummy,later));
    CHECK(GetFullPathNameW(L"shots\\linked.png",MAX_PATH,other,NULL)&&CreateHardLinkW(other,L"shots\\mutable.png",NULL));
    CHECK(!alIdentify(other,&dummy));
    CHECK(alBeforeTrash(NULL,0,NULL)==E_ABORT);
    puts("Retention 0/7/30/90, history, favorites, changes, moves, replacements, video and sibling folder OK");
    if(argc==2&&!wcscmp(argv[1],L"--recycle-fixture")){
        CHECK(GetFullPathNameW(L"shots\\ShareY-temporary-recycle-test.png",MAX_PATH,other,NULL)&&CopyFileW(path,other,TRUE));
        CHECK(alIdentify(other,&dummy));dummy.saved=r.saved;
        CHECK(alTrash(&dummy,later));
        CHECK(GetFileAttributesW(other)==INVALID_FILE_ATTRIBUTES&&GetLastError()==ERROR_FILE_NOT_FOUND);
        puts("Shell confirmed recycle of newly created temporary copy OK");
    }
    CHECK(alUnchanged(&r));DestroyWindow(mainWnd);return 0;
}
