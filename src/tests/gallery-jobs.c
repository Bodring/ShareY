#define wWinMain GalleryUnusedMain
#include "../tray.c"
#undef wWinMain
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Line %d failed: %s (win32 %lu)\n",__LINE__,#x,GetLastError());exit(1);}}while(0)

static void finishJob(AlJob *j,UINT id){
    ULONGLONG start=GetTickCount64();
    while(j->done<j->count&&GetTickCount64()-start<20000){alJobTick(id);Sleep(20);}
    CHECK(j->done==j->count&&!j->errors&&!j->busy);
    CHECK(id==AL_LOOKUP?j->process!=NULL:j->process==NULL);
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
static void checkOcrSource(LPCWSTR path){
    WCHAR recent[MAX_PATH],selected[MAX_PATH];
    CHECK(PathCombineW(recent,dataDir,L"recent-files.txt"));
    FILE *f=_wfopen(recent,L"wb");CHECK(f);
    CHECK(fwrite(L"\xfeff",2,1,f)==1&&fwrite(path,2,wcslen(path),f)==wcslen(path));
    CHECK(fwrite(L"\r\nignored",2,9,f)==9&&!fclose(f));
    cfg.v[HISTORY_ON]=1;
    CHECK(ocrSource(selected)&&!wcscmp(path,selected));
    wcscpy(latestShot,L"C:\\missing.invalid");
    CHECK(!ocrSource(selected));*latestShot=0;
    cfg.v[HISTORY_ON]=0;CHECK(!ocrSource(selected));
    wcscpy(latestShot,path);CHECK(ocrSource(selected)&&!wcscmp(path,selected));
    *latestShot=0;
    puts("OCR session, disabled history, missing file and UTF-16 history OK");
}
static HWND findPreview(DWORD pid){
    HWND w=NULL;
    while((w=FindWindowExW(NULL,w,L"ShareY.Ocr",NULL))){
        DWORD owner=0;GetWindowThreadProcessId(w,&owner);
        if(owner==pid)return w;
    }
    return NULL;
}
static void checkOcrWindow(LPCWSTR path){
    OcrRequest request={.language=1,.background=0xffffff,.field=0xffffff,.accent=0x884411,.onAccent=0xffffff};
    wcscpy(request.path,path);
    HANDLE child=alStartOcr(&request,TRUE);CHECK(child);
    HWND w=NULL;
    ULONGLONG start=GetTickCount64();
    while(GetTickCount64()-start<15000&&WaitForSingleObject(child,10)==WAIT_TIMEOUT){
        w=findPreview(GetProcessId(child));
        // IDOK exists briefly before create() starts OCR and disables it.
        // The worker shows the dialog only after initialization is complete.
        if(w&&IsWindowVisible(w)&&IsWindowEnabled(GetDlgItem(w,IDOK)))break;
    }
    CHECK(w&&IsWindowVisible(w)&&IsWindowEnabled(GetDlgItem(w,IDOK)));
    WCHAR result[512]={0};
    CHECK(SendDlgItemMessageW(w,12,WM_GETTEXT,512,(LPARAM)result)>0&&alWords(result,L"capture"));
    HWND picker=GetDlgItem(w,11);
    LRESULT count=SendMessageW(picker,CB_GETCOUNT,0,0);
    CHECK(count>0);
    LRESULT next=(SendMessageW(picker,CB_GETCURSEL,0,0)+1)%count;
    CHECK(SendMessageW(picker,CB_SETCURSEL,next,0)==next);
    SendMessageW(w,WM_COMMAND,MAKEWPARAM(11,CBN_SELCHANGE),(LPARAM)picker);
    PostMessageW(w,WM_CLOSE,0,0);
    DWORD code;
    CHECK(WaitForSingleObject(child,5000)==WAIT_OBJECT_0&&GetExitCodeProcess(child,&code)&&!code);
    CloseHandle(child);
    printf("OCR preview, %lld installed language(s), restart and close OK\n",(long long)count);
}
int wmain(int argc,WCHAR **argv){
    testing=TRUE;CHECK(paths());currentLanguage=1;
    CHECK(GetFullPathNameW(L"shots",MAX_PATH,cfg.folder,NULL));
    mainWnd=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,NULL,NULL,NULL);CHECK(mainWnd);
    al=calloc(1,sizeof(*al));al->w=calloc(1,sizeof(*al->w));
    AlWorker *w=al->w;w->heap=HeapCreate(0,0,0);w->refs=1;w->wake=CreateEventW(NULL,FALSE,FALSE,NULL);
    WCHAR path[MAX_PATH],dest[MAX_PATH],other[MAX_PATH];
    CHECK(GetFullPathNameW(L"shots\\fixture.png",MAX_PATH,path,NULL)&&GetFullPathNameW(L"copies",MAX_PATH,dest,NULL));
    checkOcrSource(path);checkOcrWindow(path);
    AlFile file={.path=path,.kind=1};AlMonth month={.files=&file,.loaded=TRUE,.n=1};al->months=1;w->months=&month;
    alReset();wcscpy(al->query,L"ShareY");
    CHECK(!alMatch(&file)&&!al->lookup.count);
    al->searchText=TRUE;
    CHECK(!alCapacity(INT_MAX,1)&&!alCapacity(32,SIZE_MAX)&&alCapacity(32,sizeof(AlFile))==64);
    CHECK(alWords(L"Снимок-Экран.PNG",L" пНг png ")==FALSE);
    CHECK(alWords(L"Снимок-Экран.PNG",L"  ЭкРАН\tpng  сни"));
    CHECK(!alWords(L"fixture.png",L"fixture absent"));
    AlRequest bad={.limit=INT_MIN,.path=L"x",.value=L"y"};
    CHECK(!alValidRequest(&bad));bad.limit=720;bad.value[MAX_PATH-1]=1;CHECK(!alValidRequest(&bad));
    alReset();wcscpy(al->query,L"   ");CHECK(alMatch(&file)&&!al->lookup.count);
    alPeriod(2);al->filter=1;al->tab=1;file.tags=1;file.time=al->since;
    CHECK(alMatch(&file));file.time=al->until;CHECK(!alMatch(&file));
    file.time=al->since;file.tags=0;CHECK(!alMatch(&file));file.tags=1;
    al->filter=3;CHECK(!alMatch(&file));al->filter=1;
    file.selected=1;al->selected=1;alTab(0);
    CHECK(!file.selected&&!al->selected&&al->filter==1&&al->period==2);
    alPeriod(0);al->filter=0;
    alReset();wcscpy(al->query,L"PNG   Fixt");CHECK(alMatch(&file)&&!al->lookup.count);
    HANDLE old=pendingSearch(&file);
    alReset();stopped(old);wcscpy(al->query,L"CAPTURE  share");CHECK(!alMatch(&file));
    finishJob(&al->lookup,AL_LOOKUP);CHECK(alMatch(&file));
    DWORD pid=GetProcessId(al->lookup.process);
    CHECK(pid);
    alReset();wcscpy(al->query,L"unrelated");CHECK(!alMatch(&file));
    finishJob(&al->lookup,AL_LOOKUP);
    CHECK(!alMatch(&file)&&GetProcessId(al->lookup.process)==pid);
    HANDLE cached=NULL;
    CHECK(DuplicateHandle(GetCurrentProcess(),al->lookup.process,GetCurrentProcess(),&cached,SYNCHRONIZE,FALSE,0));
    alJobTick(AL_LOOKUP);stopped(cached);CHECK(!al->lookup.process);
    puts("OCR process reused on second query, negative match and idle cleanup OK");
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
    CHECK(alPrefsFile(&prefs,FALSE)&&prefs.prefs.stamp.present);
    AlMark *fav=alMark(&prefs,path,TRUE);CHECK(fav);fav->mask=1;
    CHECK(alPrefsFile(&prefs,TRUE)&&!alEligible(&r,later));fav->mask=0;CHECK(alPrefsFile(&prefs,TRUE));
    WCHAR index[MAX_PATH];CHECK(PathCombineW(index,dataDir,L"gallery-v1.txt"));
    FILE *broken=_wfopen(index,L"wb");CHECK(broken);fputs("broken",broken);fclose(broken);
    CHECK(!alEligible(&r,later)&&!alPrefsFile(&prefs,TRUE));
    WIN32_FILE_ATTRIBUTE_DATA remaining;
    CHECK(GetFileAttributesExW(index,GetFileExInfoStandard,&remaining)&&remaining.nFileSizeLow==6);
    // Restore the precise bound bytes for the independent identity checks.
    FILE *clean=_wfopen(index,L"wt, ccs=UTF-8");CHECK(clean);
    CHECK(fwprintf(clean,L"ShareY.Gallery.1\n")>0&&fclose(clean)==0&&alEligible(&r,later));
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
