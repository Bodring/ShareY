// Handle custom packs without a filesystem watcher or an idle managed host.
static int packMenu(int id,LPCWSTR *labels,int count,int sel,int width){
    if(count<1||count>(int)ARRAYSIZE(optionList))return -1;
    HWND source=GetDlgItem(mainWnd,id);HMENU menu=CreatePopupMenu();if(!menu)return -1;
    optionWidth=width;
    for(int i=0;i<count;i++){
        StringCchCopyW(optionList[i].title,64,labels[i]);optionList[i].theme=-1;
        optionList[i].face=id==PK_LIST&&i<PK_BUILTINS?-2:-1;
        optionList[i].checked=i==sel;
        AppendMenuW(menu,MF_OWNERDRAW,i+1,(LPCWSTR)(INT_PTR)(i+1));
    }
    RECT r;GetWindowRect(source,&r);
    int pick=(int)trackSheet(menu,SHEET_OPT,source,mainWnd,(POINT){r.right,r.bottom})-1;
    DestroyMenu(menu);return pick>=0&&pick<count?pick:-1;
}
static void refreshCards(void);
static void refreshIcons(void){
    readPack();syncTrayPack();refreshCards();quitIdle();
    if(mainWnd){packLabels();repaint();}
}
static void setPackMode(int mode,LPCWSTR name){
    if(mode!=2&&packBuiltinIndex(mode)<0){iconNotice=23;return;}
    if(name&&!savePackValue(L"UI",L"Name",name)){iconNotice=23;return;}
    WCHAR value[12];StringCchPrintfW(value,ARRAYSIZE(value),L"%d",mode);
    if(!savePackValue(L"UI",L"Mode",value)){iconNotice=23;return;}
    refreshIcons();
}
static void finishImport(void){
    if(!importProcess)return;
    if(WaitForSingleObject(importProcess,0)!=WAIT_OBJECT_0){
        if(GetTickCount64()-importBegan>4000)SetTimer(trayWnd,PK_TIMER,300,NULL);
        return;
    }
    DWORD result=1;GetExitCodeProcess(importProcess,&result);
    CloseHandle(importProcess);importProcess=NULL;KillTimer(trayWnd,PK_TIMER);iconNotice=0;
    if(result==0||result==6){
        setPackMode(2,importName);
        if(result==6)iconNotice=24;
    }else iconNotice=23;
    if(mainWnd){packLabels();repaint();}
}
static void importIcon(LPCWSTR input,LPCWSTR name){
    if(importProcess||!input||!input[0]||wcschr(input,'"'))return;
    WCHAR args[4*MAX_PATH+128];
    iconNotice=23;
    if(!name||FAILED(StringCchPrintfW(importOutput,MAX_PATH,L"%s\\Active.syi",dataDir)))return;
    StringCchCopyW(importName,64,name);
    if(FAILED(StringCchPrintfW(args,ARRAYSIZE(args),L"\"%s\" --make-icons \"%s\" \"%s\"",engine,input,importOutput)))return;
    CreateDirectoryW(dataDir,NULL);
    STARTUPINFOW si={0};PROCESS_INFORMATION pi={0};si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
    if(!SetTimer(trayWnd,PK_TIMER,40,NULL))return;
    if(!CreateProcessW(engine,args,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,dataDir,&si,&pi)){KillTimer(trayWnd,PK_TIMER);return;}
    CloseHandle(pi.hThread);importProcess=pi.hProcess;importBegan=GetTickCount64();
    iconNotice=22;packLabels();repaint();
}
static BOOL packDirectory(LPCWSTR dir){
    WCHAR sub[MAX_PATH];DWORD a=GetFileAttributesW(dir);
    if(a==INVALID_FILE_ATTRIBUTES||!(a&FILE_ATTRIBUTE_DIRECTORY)||(a&FILE_ATTRIBUTE_REPARSE_POINT))return FALSE;
    return (SUCCEEDED(StringCchPrintfW(sub,MAX_PATH,L"%s\\common",dir))&&dirExists(sub))||
           (SUCCEEDED(StringCchPrintfW(sub,MAX_PATH,L"%s\\sharey",dir))&&dirExists(sub));
}
static int listPacks(LPCWSTR dir,WCHAR paths[][MAX_PATH],int n){
    WCHAR mask[MAX_PATH];WIN32_FIND_DATAW fd;
    if(FAILED(StringCchPrintfW(mask,MAX_PATH,L"%s\\*",dir)))return n;
    HANDLE find=FindFirstFileW(mask,&fd);if(find==INVALID_HANDLE_VALUE)return n;
    int previous=n;
    do{
        if(n>=PK_CUSTOM_LIMIT)break;
        int i=0;
        while(i<previous&&lstrcmpiW(PathFindFileNameW(paths[i]),fd.cFileName))i++;
        if(i<previous)continue; // The editable profile copy wins over the bundled copy.
        if((fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&!(fd.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
           fd.cFileName[0]!='.'&&lstrlenW(fd.cFileName)<60&&
           SUCCEEDED(StringCchPrintfW(paths[n],MAX_PATH,L"%s\\%s",dir,fd.cFileName))&&packDirectory(paths[n]))n++;
    }while(FindNextFileW(find,&fd));
    FindClose(find);return n;
}
// Only requested when Explorer opens a read-only installation's alternate directory.
// No startup scan. Existing files in the profile, including edited examples, stay intact.
static void copyPackExampleFile(LPCWSTR name){
    WCHAR from[MAX_PATH],to[MAX_PATH];
    if(FAILED(StringCchPrintfW(from,MAX_PATH,L"%s\\%s",ip.root,name))||
       FAILED(StringCchPrintfW(to,MAX_PATH,L"%s\\%s",ip.profile,name)))return;
    WIN32_FILE_ATTRIBUTE_DATA a;
    if(GetFileAttributesExW(from,GetFileExInfoStandard,&a)&&
       !(a.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
       !a.nFileSizeHigh&&a.nFileSizeLow<=1048576)CopyFileW(from,to,TRUE);
}
static BOOL prepareExampleFolder(LPCWSTR sub){
    WCHAR dir[MAX_PATH];
    for(int copy=0;copy<=1;copy++){
        if(FAILED(StringCchPrintfW(dir,MAX_PATH,L"%s\\%s",copy?ip.profile:ip.root,sub)))return FALSE;
        if(copy)CreateDirectoryW(dir,NULL);
        DWORD attrs=GetFileAttributesW(dir);
        if(attrs==INVALID_FILE_ATTRIBUTES||!(attrs&FILE_ATTRIBUTE_DIRECTORY)||(attrs&FILE_ATTRIBUTE_REPARSE_POINT))return FALSE;
    }
    return TRUE;
}
static void providePackExample(void){
    if(!lstrcmpiW(ip.root,ip.profile))return;
    copyPackExampleFile(L"README.txt");
    LPCWSTR bases[]={L"ShareY Sample",L"Templates\\Classic"};
    LPCWSTR files[]={L"LICENSE.txt",L"NOTICE.txt",L"Карта значков - Icon map.png",
                     L"Fugue_Icons_license.txt",L"Icons_license.txt",L"ShareX_license.txt",L"BlobEmoji_license.txt"};
    for(int j=0;j<2;j++){
        WCHAR name[128];
        if(j&&!prepareExampleFolder(L"Templates"))continue;
        if(!prepareExampleFolder(bases[j]))continue;
        StringCchPrintfW(name,128,L"%s\\common",bases[j]);if(!prepareExampleFolder(name))continue;
        StringCchPrintfW(name,128,L"%s\\sharey",bases[j]);if(!prepareExampleFolder(name))continue;
        for(unsigned i=0;i<ARRAYSIZE(files);i++){
            StringCchPrintfW(name,128,L"%s\\%s",bases[j],files[i]);copyPackExampleFile(name);
        }
        for(int k=0;k<NROLE;k++)for(int z=0;z<2;z++){
            if(FAILED(StringCchPrintfW(name,128,L"%s\\%s.%s",bases[j],roles[k].key,z?L"png":L"svg")))continue;
            WCHAR *slash=wcschr(name,L'/');if(slash)*slash=L'\\';
            copyPackExampleFile(name);
        }
    }
}
static void openPackFolder(void){
    if(testing)return;
    if(!dirExists(ip.root))CreateDirectoryW(ip.root,NULL);
    LPCWSTR path=ip.root;
    WCHAR probe[MAX_PATH];
    HANDLE token=INVALID_HANDLE_VALUE;
    if(SUCCEEDED(StringCchPrintfW(probe,MAX_PATH,L"%s\\.write-%lu.tmp",path,GetCurrentProcessId())))
       token=CreateFileW(probe,GENERIC_WRITE|DELETE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,NULL);
    if(token!=INVALID_HANDLE_VALUE)CloseHandle(token);
    else{CreateDirectoryW(dataDir,NULL);CreateDirectoryW(ip.profile,NULL);path=ip.profile;providePackExample();}
    if(!dirExists(path)||(INT_PTR)ShellExecuteW(mainWnd,L"open",path,NULL,NULL,SW_SHOWNORMAL)<=32)iconNotice=23;
}
static void browsePack(void){
    if(testing)return;
    HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    IFileOpenDialog *dialog=NULL;
    if(SUCCEEDED(CoCreateInstance(&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOpenDialog,(void**)&dialog))){
        DWORD flags=0;IFileOpenDialog_GetOptions(dialog,&flags);
        IFileOpenDialog_SetOptions(dialog,flags|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT);
        IFileOpenDialog_SetTitle(dialog,P(27));
        if(SUCCEEDED(IFileOpenDialog_Show(dialog,mainWnd))){
            IShellItem *result=NULL;
            if(SUCCEEDED(IFileOpenDialog_GetResult(dialog,&result))){
                LPWSTR path=NULL;
                if(SUCCEEDED(IShellItem_GetDisplayName(result,SIGDN_FILESYSPATH,&path))){
                    if(lstrlenW(path)<MAX_PATH&&packDirectory(path))importIcon(path,PathFindFileNameW(path));else iconNotice=25;
                    CoTaskMemFree(path);
                }
                IShellItem_Release(result);
            }
        }
        IFileOpenDialog_Release(dialog);
    }else iconNotice=23;
    if(SUCCEEDED(init))CoUninitialize();
}
static void packAction(HWND w,int id){
    if(id==PK_EDITOR||id==PK_BASE){
        LPCWSTR choices[PK_BUILTINS+1],fields[]={L"EditorIconStyle",L"CustomIconBase"};
        WCHAR number[16];int values[PK_BUILTINS+1],count=0,active=0;
        if(id==PK_EDITOR){values[count]=-1;choices[count++]=iconWord(IW_SAME);}
        for(int i=0;i<PK_BUILTINS;i++){
            values[count]=builtinPacks[i].mode;choices[count++]=P(builtinPacks[i].title);
        }
        int now=id==PK_EDITOR?ip.editor:ip.fallback;
        for(int k=0;k<count;k++)if(values[k]==now)active=k;
        int pick=settingMenu(id,choices,count,active);
        if(pick<0||pick==active)return;
        StringCchPrintfW(number,16,L"%d",values[pick]);
        if(!savePackValue(L"UI",fields[id-PK_EDITOR],number)){report(w,T(206));return;}
        refreshIcons();return;
    }
    if(id==PK_LABELS){action(w,SIDEBAR_FOLD);return;}
    if(id==PK_COLORS){changePage(9);return;}
    if(id==PK_MORE){changePage(8);return;}
    if(id>=PK_FONTS&&id<=PK_ICONS){changePage(LOOK_FONTS+id-PK_FONTS);return;}
    if(id==PK_FOLDER)openPackFolder();
    else if(id==PK_LIST){
        if(importProcess)return;
        iconNotice=0;
        WCHAR paths[PK_CUSTOM_LIMIT][MAX_PATH];LPCWSTR items[PK_BUILTINS+PK_CUSTOM_LIMIT+1];
        _Static_assert(ARRAYSIZE(items)<=ARRAYSIZE(optionList),"Icon pack list exceeds menu capacity");
        for(int i=0;i<PK_BUILTINS;i++)items[i]=P(builtinPacks[i].title);
        int n=listPacks(ip.profile,paths,0);n=listPacks(ip.root,paths,n);
        int sel=packBuiltinIndex(ip.mode),browse=PK_BUILTINS+n;
        for(int j=0;j<n;j++){
            int at=PK_BUILTINS+j;
            items[at]=PathFindFileNameW(paths[j]);if(ip.mode==2&&!lstrcmpiW(items[at],ip.name))sel=at;
        }
        items[browse]=P(29);
        int pick=packMenu(id,items,browse+1,sel,266);
        if(pick>=0&&pick<PK_BUILTINS){
            if(pick!=sel)setPackMode(builtinPacks[pick].mode,NULL);
        }else if(pick>=PK_BUILTINS&&pick<browse)importIcon(paths[pick-PK_BUILTINS],items[pick]);
        else if(pick==browse)browsePack();
    }else if(id==PK_HEAD){
        LPCWSTR list[]={P(18),P(19),P(20),P(21)};
        int pick=packMenu(id,list,4,(!ui.edit.v[SHOW_LOGO]?2:0)+(!ui.edit.v[SHOW_TITLE]?1:0),235);
        if(pick>=0){ui.edit.v[SHOW_LOGO]=pick<2;ui.edit.v[SHOW_TITLE]=!(pick&1);moveItems();requestSave();}
    }
    packLabels();repaint();
}
