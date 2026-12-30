// Exercises Preview-only entry points using the isolated hidden workspace.
static BOOL visibleCommand(int id) {
    return !!(GetWindowLongPtrW(GetDlgItem(mainWnd,id),GWL_STYLE)&WS_VISIBLE);
}
static void previewClassicChecks(void){
    changePage(1);
    if(!regionAdvanced)action(mainWnd,REGION_ADVANCED);
    assert(visibleCommand(OPT+KEEP_WARM));
    int warm=ui.edit.v[KEEP_WARM];
    for(int k=0;k<2;k++){
        action(mainWnd,OPT+KEEP_WARM);
        assert(visibleCommand(OPT+WARM_SECONDS)==!!ui.edit.v[KEEP_WARM]);
    }
    assert(warm==ui.edit.v[KEEP_WARM]);
    changePage(7);
    assert(visibleCommand(LOAD_LOOK)&&visibleCommand(SAVE_LOOK));
    action(mainWnd,PK_FONTS);
    assert(ui.tab==LOOK_FONTS);
    for(int r=0;r<2;r++){
        int id=OPT+(r?HEAD_FACE:FACE_OPT);
        ZeroMemory(optionList,sizeof(optionList));
        assert(visibleCommand(id)&&!pickOption(id));
        int n=0;while(n<UI_OPTIONS&&optionList[n].title[0])n++;
        assert(n>=2&&optionList[n-1].face==IMPORT_FACE);
    }
    changePage(LOOK_ICONS);
    assert(visibleCommand(PK_FOLDER)&&visibleCommand(PK_LIST));
    changePage(STORAGE_PAGE);
    assert(testing&&!storage.op&&!storage.process);
    storeAction(STORE_MODE+1);
    storeAction(STORE_KIND+4);
    WCHAR addr[128];
    GetDlgItemTextW(mainWnd,STORE_ADDR,addr,ARRAYSIZE(addr));
    assert(storage.kind==4&&visibleCommand(STORE_USER)&&visibleCommand(STORE_PASS));
    assert(!lstrcmpW(addr,L"https://webdav.cloud.mail.ru/"));
    storeAction(STORE_KIND+9);
    assert(!lstrcmpW(storeKindName(9),L"rclone"));
    assert(!visibleCommand(STORE_PASS)&&visibleCommand(STORE_PICK)&&visibleCommand(STORE_USER));
    assert(!storage.op&&!storage.process);
    changePage(12);
    assert(!storage.kind&&!storage.dirty);
    puts("Classic links: preparation, themes, both font roles, icon sets, Mail and rclone controls OK");
}
