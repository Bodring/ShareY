#pragma once
// The document window runs in its own process. It never asks the capture
// worker for a new frame, writes to history, or sends a project to the clipboard.
static BOOL projectModule(void){
    if(ed.projectDLL)return TRUE;
    if(!studioPrepare()||!startPaint())return FALSE;
    WCHAR file[MAX_PATH];
    if(FAILED(StringCchCopyW(file,MAX_PATH,engine))||!PathRemoveFileSpecW(file)||
       !PathAppendW(file,L"MarkProject.dll"))return FALSE;
    HMODULE dll=LoadLibraryExW(file,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!dll)return FALSE;
    ed.loadFile=(ProjectRead)GetProcAddress(dll,"projectRead");
    ed.saveFile=(ProjectWrite)GetProcAddress(dll,"projectWrite");
    ed.exportFile=(ProjectExport)GetProcAddress(dll,"projectExport");
    ed.closeFile=(ProjectClose)GetProcAddress(dll,"projectClose");
    if(!ed.loadFile||!ed.saveFile||!ed.exportFile||!ed.closeFile){FreeLibrary(dll);return FALSE;}
    ed.projectDLL=dll;return TRUE;
}
#include "OpenMappedShot.h"
static BOOL editShot(ShotData *p){
    WCHAR exe[MAX_PATH];DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
    return n&&n<MAX_PATH&&editMappedShot(exe,p->section,(DWORD)(p->png-p->view),p->size);
}
// Last-shot and gallery actions keep a read-only mapping of the selected
// file. A rename or a new capture cannot redirect the editor to another file.
static BOOL mapFlatImage(LPCWSTR path,ShotData *p){
    if(!path||!alSafeFile(path)||alKind(path)!=1)return FALSE;
    LPCWSTR suffix=PathFindExtensionW(path);
    BOOL png=!lstrcmpiW(suffix,L".png");
    if(!png&&lstrcmpiW(suffix,L".jpg")&&lstrcmpiW(suffix,L".jpeg"))return FALSE;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,NULL);
    if(file==INVALID_HANDLE_VALUE)return FALSE;
    LARGE_INTEGER size;BY_HANDLE_FILE_INFORMATION info;
    if(GetFileInformationByHandle(file,&info)&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_REPARSE_POINT))&&
        GetFileSizeEx(file,&size)&&size.QuadPart>=33&&size.QuadPart<=256ll*1024*1024){
        p->section=CreateFileMappingW(file,NULL,PAGE_READONLY,0,0,NULL);p->size=size.LowPart;
    }
    CloseHandle(file);
    if(!p->section)return FALSE;
    p->view=p->png=MapViewOfFile(p->section,FILE_MAP_READ,0,0,0);
    if(p->view&&(png?!memcmp(p->view,"\x89PNG\r\n\x1a\n",8):!memcmp(p->view,"\xff\xd8\xff",3)))return TRUE;
    if(p->view)UnmapViewOfFile(p->view);
    CloseHandle(p->section);*p=(ShotData){0};return FALSE;
}
static BOOL editFlatImage(LPCWSTR path){
    ShotData copy={0};
    if(!mapFlatImage(path,&copy))return FALSE;
    BOOL ok=!testing&&editShot(&copy);
    UnmapViewOfFile(copy.view);CloseHandle(copy.section);return ok;
}
static HGLOBAL cardBase;
static BOOL cardPng;
static BOOL mapCardArgument(LPCWSTR args){
    UINT64 handle=0;DWORD offset=0,length=0;
    if(swscanf(args,L"--edit-shot %llu %lu %lu",&handle,&offset,&length)!=3||!handle||
       offset>960*560*4||length<33||length>256u*1024*1024)return FALSE;
    HANDLE section=(HANDLE)(UINT_PTR)handle;
    const BYTE *view=MapViewOfFile(section,FILE_MAP_READ,0,0,offset+length);
    CloseHandle(section);
    if(!view)return FALSE;
    ShotData p={.png=view+offset,.size=length};
    cardPng=!memcmp(p.png,"\x89PNG\r\n\x1a\n",8);
    if(cardPng||!memcmp(p.png,"\xff\xd8\xff",3))cardBase=decodeShotDib(&p);
    UnmapViewOfFile(view);return cardBase!=NULL;
}
static BOOL importProject(Session *s,LPCWSTR path){
    if(!projectModule())return FALSE;
    if(cardBase){
        BITMAPINFOHEADER *h=GlobalLock(cardBase);
        if(!h)return FALSE;
        ed.doc=(ProjectFrame){.width=h->biWidth,.height=-h->biHeight,.pixels=(DWORD*)(h+1)};
    }else if(!ed.loadFile(path,&ed.doc))return FALSE;
    s->width=ed.doc.width;s->height=ed.doc.height;s->tool=4;
    shot.bgra=(void*)ed.doc.pixels;
    shot.header=(BITMAPINFO){.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=s->width,.biHeight=-s->height,
        .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    ed.cropSlot=-1;
    for(int i=0;i<ed.doc.count;i++){
        const Mark *m=ed.doc.marks+i;
        if(m->tool<=3){
            ed.cropSlot=i;ed.kind=m->tool;ed.shapeBase=markBox(m);
            RECT bounds={0,0,s->width,s->height},r;
            if(!IntersectRect(&r,&bounds,&ed.shapeBase))return FALSE;
            shot.start=(POINT){r.left,r.top};shot.last=(POINT){r.right,r.bottom};
            shot.down=shot.review=TRUE;
            if(ed.kind==3){
                if(m->count<3)return FALSE;
                ed.path=malloc(m->count*sizeof(POINT));if(!ed.path)return FALSE;
                ed.pathCap=ed.pathN=m->count;
                memcpy(ed.path,m->points,m->count*sizeof(POINT));
                fitLasso(r);if(ed.shapeN!=ed.pathN)return FALSE;
            }
        }else{
            if(!dupMark(ed.list+ed.n,m))return FALSE;
            ed.n++;
        }
    }
    rememberDocument();return TRUE;
}
static BOOL writeDocument(LPCWSTR path){
    if(!projectModule()||!shot.bgra||!shot.ctl)return FALSE;
    BOOL crop=shot.review&&!IsRectEmpty(&shot.mark.area);
    if(crop&&ed.n>=MAX_MARKS)return FALSE;
    Mark layers[MAX_MARKS];int n=0;
    int slot=ed.doc.owner?ed.cropSlot:-1;
    int kind=max(ed.kind,1);
    POINT *lasso=NULL;
    if(crop&&kind==3){
        fitLasso(selectionRect());
        if(ed.shapeN<3)return FALSE;
        lasso=malloc(sizeof(POINT)*ed.shapeN);if(!lasso)return FALSE;
        RECT r=selectionRect();
        for(int j=0;j<ed.shapeN;j++)lasso[j]=shiftedPoint(ed.shape[j],r.left,r.top);
    }
    for(int i=0;i<=ed.n;i++){
        if(crop&&i==(slot<0?ed.n:min(ed.n,slot))){
            RECT r=selectionRect();
            Mark m={.tool=kind,.style=ed.style[5]};
            if(slot>=0&&ed.doc.marks[slot].tool==kind)m=ed.doc.marks[slot];
            m.a=(POINT){r.left,r.top};m.b=(POINT){r.right,r.bottom};
            if(lasso){m.points=lasso;m.count=ed.shapeN;}
            layers[n++]=m;
        }
        if(i<ed.n)layers[n++]=ed.list[i];
    }
    ProjectFrame frame={shot.ctl->width,shot.ctl->height,n,shot.bgra,layers,ed.doc.owner};
    ProjectWrite save=ed.saveFile;
    if(cardBase&&cardPng)save=(ProjectWrite)GetProcAddress(ed.projectDLL,"projectWritePng");
    BOOL ok=save&&save(path,&frame);free(lasso);return ok;
}
static BOOL exportDocument(LPCWSTR path){
    RECT r=shot.review?selectionRect():lb.desktop;
    int w=r.right-r.left,h=r.bottom-r.top,scale=currentPercent();
    int tw=MulDiv(w,scale,100),th=MulDiv(h,scale,100);
    if(!inProject()||tw>32768||th>32768||(INT64)tw*th>PROJECT_PIXELS)return FALSE;
    Scratch z={0};BOOL ok=composite(&z,r,NULL);
    if(ok&&shot.review&&ed.kind>1){
        fitLasso(r);
        ok=(ed.kind!=3||ed.shapeN>=3)&&assistMask(z.c.pixels,w,(RECT){0,0,w,h},
            ed.kind==3?ed.shape:NULL,ed.kind==3?ed.shapeN:0);
    }
    if(ok)ok=ed.exportFile(path,z.c.pixels,w,h,scale);
    dropScratch(&z);return ok;
}
static LPCWSTR projectFilter=L"ShareY (*.sharey)\0*.sharey\0";
static void projectResume(HWND w){
    if(w==shot.early&&w){SetForegroundWindow(w);SetFocus(w);SetCapture(w);ed.modal=FALSE;}
}
static BOOL saveDocument(HWND w,BOOL flattened){
    if(ed.modal||!inStudio()||ed.action||shot.grip||lb.press||testing)return FALSE;
    if(flattened&&!exportFits(shot.review?selectionRect():lb.desktop,currentPercent())){
        studioNotice(scaleHint(TRUE));return FALSE;
    }
    leaveText(w,FALSE);ed.modal=TRUE;
    if(GetCapture()==w)ReleaseCapture();
    BOOL ok=FALSE;
    if(!flattened&&MessageBoxW(w,editorWord(EW_WARNING),
        L"ShareY · .sharey",MB_ICONWARNING|MB_YESNO|MB_DEFBUTTON2)!=IDYES){
        projectResume(w);return FALSE;
    }
    WCHAR path[MAX_PATH]={0};
    OPENFILENAMEW dialog={.lStructSize=sizeof(dialog),.hwndOwner=w,.lpstrFile=path,.nMaxFile=MAX_PATH,
        .lpstrFilter=flattened?L"PNG (*.png)\0*.png\0":projectFilter,.lpstrDefExt=flattened?L"png":L"sharey",
        .lpstrTitle=editorWord(flattened?EW_EXPORT:EW_PROJECT),
        .Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_OVERWRITEPROMPT|OFN_DONTADDTORECENT};
    if(GetSaveFileNameW(&dialog)){
        if(!lstrcmpiW(PathFindExtensionW(path),flattened?L".png":L".sharey"))
            ok=flattened?exportDocument(path):writeDocument(path);
        if(!ok)MessageBoxW(w,editorWord(flattened?EW_FAIL_PNG:EW_FAILED),NAME,MB_ICONERROR);
        else{
            if(!flattened)rememberDocument();
            studioNotice(editorWord(flattened?EW_PNG_SAVED:EW_SAVED));
        }
    }
    projectResume(w);return ok;
}
static int markupChoice(HWND w){
    TASKDIALOG_BUTTON buttons[]={{IDYES,editorWord(EW_SAVE)},{IDNO,editorWord(EW_DISCARD)},{IDCANCEL,editorWord(EW_BACK)}};
    TASKDIALOGCONFIG c={.cbSize=sizeof(c),.hwndParent=w,.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION|TDF_POSITION_RELATIVE_TO_WINDOW,
        .pszWindowTitle=NAME,.pszMainInstruction=editorWord(EW_SAVE_TITLE),.pszContent=editorWord(EW_UNSAVED),
        .pszFooter=editorWord(EW_KEEP),.cButtons=ARRAYSIZE(buttons),.pButtons=buttons,.nDefaultButton=IDCANCEL};
    int answer=IDCANCEL;
    typedef HRESULT (WINAPI *TaskDialogProc)(const TASKDIALOGCONFIG*,int*,int*,BOOL*);
    TaskDialogProc show=(TaskDialogProc)(void*)GetProcAddress(GetModuleHandleW(L"comctl32.dll"),"TaskDialogIndirect");
    if(!show||FAILED(show(&c,&answer,NULL,NULL)))answer=MessageBoxW(w,editorWord(EW_SAVE_TITLE),editorWord(EW_UNSAVED),MB_ICONQUESTION|MB_YESNOCANCEL|MB_DEFBUTTON3);
    return answer;
}
static BOOL tryProjectClose(HWND w,int (*choose)(HWND),BOOL (*save)(HWND,BOOL)){
    if(!inStudio())return TRUE;
    if(ed.modal)return FALSE;
    if(ed.text)leaveText(w,FALSE);
    if(!unsavedMarkup())return TRUE;
    ed.modal=TRUE;if(w&&GetCapture()==w)ReleaseCapture();
    int answer=choose(w);
    if(w)projectResume(w);else ed.modal=FALSE;
    return answer==IDNO||(answer==IDYES&&save(w,FALSE));
}
static BOOL confirmProjectClose(HWND w){
    return testing||tryProjectClose(w,markupChoice,saveDocument);
}
static BOOL launchProject(void){
    WCHAR exe[MAX_PATH],cmd[MAX_PATH+32];DWORD len=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if(!len||len>=MAX_PATH||FAILED(StringCchPrintfW(cmd,ARRAYSIZE(cmd),L"\"%s\" --project",exe)))return FALSE;
    STARTUPINFOW si={.cb=sizeof(si)};PROCESS_INFORMATION pi={0};
    if(!CreateProcessW(exe,cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi))return FALSE;
    AllowSetForegroundWindow(pi.dwProcessId);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return TRUE;
}
static BOOL projectArgument(LPWSTR args){
    if(!args||!*args||*args=='-')return FALSE;
    if(*args=='"')PathUnquoteSpacesW(args);
    return !lstrcmpiW(PathFindExtensionW(args),L".sharey");
}
static int runProject(LPCWSTR file){
    WCHAR path[MAX_PATH]={0};
    if(!file){
        OPENFILENAMEW d={.lStructSize=sizeof(d),.lpstrFilter=projectFilter,.lpstrFile=path,.nMaxFile=MAX_PATH,
            .lpstrTitle=currentLanguage?L"Open ShareY project":L"Открыть проект ShareY",
            .Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT};
        if(!GetOpenFileNameW(&d))return 0;
        file=path;
    }
    POINT p={0};GetCursorPos(&p);MONITORINFO info={.cbSize=sizeof(info)};
    if(!GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&info))return 2;
    RECT r=info.rcMonitor;
    projectView=(RECT){0,0,r.right-r.left,r.bottom-r.top};
    Session s={.cmd=SY_REGION,.left=r.left,.top=r.top};
    shot.ctl=&s;shot.quick=TRUE;shot.decision=CreateEventW(NULL,FALSE,FALSE,NULL);
    int status=2;
    if(shot.decision&&importProject(&s,file)){
        cfg.v[QUICK]=cfg.v[DETECT]=cfg.v[MAGNIFIER]=0;ed.scale=100;
        beginEarly();
        if(shot.early){
            HWND w=shot.early;
            shot.haveFrame=TRUE;s.phase=shot.review?DRAGGING:PRESENTED;
            beginLaunchBar();shot.mark=selectionMark();
            int z=max(1,min(4,min((projectView.right-48)/s.width,(projectView.bottom-240)/s.height)));
            changeView(w,z,(POINT){0},0,0);
            SetWindowTextW(w,PathFindFileNameW(file));
            SetWindowPos(w,HWND_NOTOPMOST,r.left,r.top,projectView.right,projectView.bottom,SWP_SHOWWINDOW);
            studioNotice(currentLanguage?L"Ctrl+S   Save project      Ctrl+E   Export PNG      Esc   Close":
                L"Ctrl+S   Сохранить проект      Ctrl+E   Экспорт PNG      Esc   Закрыть");
            InvalidateRect(w,NULL,FALSE);UpdateWindow(w);
            MSG msg;
            while(shot.early&&GetMessageW(&msg,NULL,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
            status=0;
        }
    }
    stopEarly();
    if(shot.decision)CloseHandle(shot.decision);
    if(cardBase){GlobalUnlock(cardBase);GlobalFree(cardBase);cardBase=NULL;}
    if(status)MessageBoxW(NULL,currentLanguage?
        L"Cannot open ShareY project. Check the file, version, image limits and editor modules.":
        L"Не удалось открыть проект ShareY. Проверьте файл, версию формата, размеры изображений и наличие модулей редактора.",
        NAME,MB_ICONERROR);
    return status;
}
