#pragma once
// Built only for the gallery fixture run. Native tests never open a viewer.
static BOOL alSettle(void){
    ULONGLONG start=GetTickCount64();
    while(al&&GetTickCount64()-start<16000){
        MSG m;
        while(PeekMessageW(&m,NULL,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        if(!al)return FALSE;
        UpdateWindow(mainWnd);
        if(!al->w->busy&&!al->dirty)return TRUE;
        MsgWaitForMultipleObjects(0,NULL,FALSE,8,QS_ALLINPUT);
    }
    return FALSE;
}
// Compare the real double-buffered partial update with a full frame.
static BOOL alCheckFrame(RECT dirty,FILE *log){
    RECT client;GetClientRect(mainWnd,&client);
    int width=client.right,height=client.bottom;
    BITMAPINFO info={0};info.bmiHeader=(BITMAPINFOHEADER){.biSize=sizeof(BITMAPINFOHEADER),
        .biWidth=width,.biHeight=-height,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB};
    DWORD *pixels=NULL;HDC dc=CreateCompatibleDC(NULL);
    HBITMAP bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
    HGDIOBJ old=SelectObject(dc,bmp);int diff=0;
    size_t size=(size_t)width*height*4;
    DWORD *reference=malloc(size);
    if(!dc||!bmp||!reference||!old){diff=1;goto finish;}
    alPresent(mainWnd,dc,client);GdiFlush();CopyMemory(reference,pixels,size);
    FillRect(dc,&dirty,(HBRUSH)GetStockObject(WHITE_BRUSH));
    alPresent(mainWnd,dc,dirty);GdiFlush();
    for(int i=0;i<width*height;i++)if((pixels[i]^reference[i])&0x00ffffff)diff++;
    fprintf(log,"partial frame mismatched pixels = %d\n",diff);
finish:
    free(reference);if(old)SelectObject(dc,old);if(bmp)DeleteObject(bmp);if(dc)DeleteDC(dc);
    return !diff;
}
static int alHitWidth(int type,int idx){
    for(int i=0;i<al->hitCount;i++)if(al->hits[i].id==type&&al->hits[i].idx==idx)
        return al->hits[i].rect.right-al->hits[i].rect.left;
    return -1;
}
static BOOL alTestAdd(LPCWSTR filename){
    WCHAR target[MAX_PATH];
    if(FAILED(StringCchPrintfW(target,MAX_PATH,L"%s\\2026-12\\%s",al->w->prefs.folders[0],filename)))return FALSE;
    if(!CopyFileW(L"samples\\80.png",target,TRUE))return FALSE;
    // Keep the fixture deterministic even after the test year.
    SetFileAttributesW(target,FILE_ATTRIBUTE_NORMAL);
    HANDLE h=CreateFileW(target,FILE_WRITE_ATTRIBUTES,0,NULL,OPEN_EXISTING,0,NULL);
    if(h==INVALID_HANDLE_VALUE)return FALSE;
    SYSTEMTIME when={.wYear=2026,.wMonth=12,.wDay=29,.wHour=14};
    FILETIME ft;BOOL ok=SystemTimeToFileTime(&when,&ft)&&SetFileTime(h,NULL,NULL,&ft);
    CloseHandle(h);
    al->captured=when;al->captureQueued=TRUE;alSchedule();
    return ok&&alSettle();
}
#include "tests/DiscoveryCheck.h"
static int galleryCheck(void){
    FILE *log=fopen("gallery.log","w");if(!log)return 91;
    cfg.v[THEME]=THEME_PRISM;cfg.v[MODE]=2;cfg.v[LANG_OPT]=currentLanguage=0;
    cfg.v[FACE_OPT]=16;cfg.v[HISTORY_ON]=1;cfg.file.part[FP_DIR]=0;
    showNative(7);
    SetWindowPos(mainWnd,NULL,-16000,-16000,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    ShowWindow(mainWnd,SW_SHOWNOACTIVATE);UpdateWindow(mainWnd);
    HDC checkDC=GetDC(mainWnd);
    BOOL facesOk=TRUE;
    for(int phase=0;phase<3;phase++){
        ui.edit.v[FACE_OPT]=phase==2?11:16;ui.edit.v[HEAD_FACE]=phase==2?16:phase?11:-1;replaceFonts();
        HFONT handles[]={ui.body,ui.label,ui.heading,ui.title,ui.crumbCurrent};
        for(int k=0;k<5;k++){
            HFONT prev=SelectObject(checkDC,handles[k]);WCHAR actual[LF_FACESIZE]={0};TEXTMETRICW metrics;
            GetTextFaceW(checkDC,LF_FACESIZE,actual);GetTextMetricsW(checkDC,&metrics);
            BOOL semi=k>=2,plex=k?phase!=1:phase!=2;
            LPCWSTR expected=plex?(semi?L"IBM Plex Sans SmBld":L"IBM Plex Sans"):(semi?L"Inter SemiBold":L"Inter");
            if(lstrcmpiW(actual,expected)||metrics.tmWeight!=(semi?600:400)){
                fprintf(log,"font mismatch phase %d slot %d: %ls weight %ld\n",phase,k,actual,metrics.tmWeight);facesOk=FALSE;
            }
            SelectObject(checkDC,prev);
        }
    }
    ReleaseDC(mainWnd,checkDC);
    if(!facesOk){fclose(log);return 92;}
    fprintf(log,"realized body, labels, headings and crumbs: inherited and separate Plex / Inter OK\n");
    ui.edit.v[FACE_OPT]=16;ui.edit.v[HEAD_FACE]=-1;replaceFonts();releaseUnusedFonts(16,-1);
    if(!discoveryCheck(log)){fprintf(log,"discovery failed\n");fclose(log);return 93;}
    measure(log,"settings");changePage(0);
    #define AL_CHECK(cond) do{if(!(cond)){fprintf(log,"FAILED at line %d: %s\n",__LINE__,#cond);fclose(log);return __LINE__;}}while(0)
    AL_CHECK(al&&alSettle());
    int loaded=0,bitmaps=0;
    for(int i=0;i<al->months;i++)loaded+=al->w->months[i].loaded;
    for(int i=0;i<AL_CACHE;i++)bitmaps+=al->cache[i].bmp!=NULL;
    fprintf(log,"folders=%d opened=%d matches=%d thumbnails=%d\n",al->months,loaded,al->n,bitmaps);
    measure(log,"gallery");
    preview(91);AL_CHECK(al->months==72&&loaded==1&&al->n>=20&&bitmaps>0);
    int widths[4];
    for(int i=0;i<4;i++)widths[i]=alHitWidth(AH_FILTER,i);
    int width=ui.cw,height=ui.ch;
    SetWindowPos(mainWnd,NULL,0,0,u(2540),u(884),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    AL_CHECK(alSettle());
    for(int i=0;i<4;i++)AL_CHECK(widths[i]>0&&widths[i]==alHitWidth(AH_FILTER,i));
    HDC dc=GetDC(mainWnd);
    AL_CHECK(alBadgeWidth(dc,L"GIF")-alLabelWidth(dc,ui.small,L"GIF")==16);
    AL_CHECK(alBadgeWidth(dc,L"MP4")-alLabelWidth(dc,ui.small,L"MP4")==16);
    ReleaseDC(mainWnd,dc);
    alHover(AH_FILTER,1,-1);preview(95);
    alHover(0,-1,-1);AL_CHECK(alSettle());
    alHover(AH_TILE,0,-1);
    RECT dirty;
    AL_CHECK(GetUpdateRect(mainWnd,&dirty,FALSE)&&dirty.right-dirty.left<u(400)&&dirty.bottom-dirty.top<u(280));
    fprintf(log,"wide=%d filters=%d %d %d %d hover=%ld x %ld\n",ui.cw,widths[0],widths[1],widths[2],widths[3],dirty.right-dirty.left,dirty.bottom-dirty.top);
    AL_CHECK(alCheckFrame(dirty,log));
    alHover(0,-1,-1);
    SetWindowPos(mainWnd,NULL,0,0,u(width),u(height),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    AL_CHECK(alSettle());
    SendMessageW(mainWnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(u(alLeft()+20),u(170)));
    AL_CHECK(alSettle()&&al->calendar==2026);preview(92);
    al->calendar=0;alRedraw();AL_CHECK(alSettle());
    POINT cursor={alLeft()+40,alTop()+64};
    alAim(cursor,alFirst());AL_CHECK(al->hot==AH_TILE&&al->under==0);
    int step=al->h+10;
    alScroll(step);AL_CHECK(alSettle());alAim(cursor,alFirst());
    AL_CHECK(al->hot==AH_TILE&&al->under==al->cols);
    alScroll(-step);AL_CHECK(alSettle());alAim(cursor,alFirst());
    AL_CHECK(al->hot==AH_TILE&&al->under==0);
    alHover(0,-1,-1);AL_CHECK(alSettle());
    for(int pass=0;pass<4;pass++){
        alScroll(225);AL_CHECK(alSettle());alScroll(-225);AL_CHECK(alSettle()&&al->scroll==0);
    }
    RECT view={u(alLeft()),u(alTop()),u(alRight()),u(al->bottom)};
    AL_CHECK(alCheckFrame(view,log));
    alStar(al->cells[0].file);AL_CHECK(alSettle()&&!al->w->prefs.damaged&&al->cells[0].file->tags==1);
    RECT a=alCellBounds(0),b=alCellBounds(1);
    LPARAM center=MAKELPARAM(u(a.left+50),u(a.top+48)),other=MAKELPARAM(u(b.left+50),u(b.top+48));
    LPARAM badge=MAKELPARAM(u(a.left+15),u(a.top+15));
    alMouse(WM_LBUTTONDOWN,center);AL_CHECK(!al->selected&&!al->skipOpen);
    alMouse(WM_LBUTTONDBLCLK,center);AL_CHECK(!al->selected);
    alMouse(WM_MOUSEMOVE,badge);UpdateWindow(mainWnd);AL_CHECK(alHitWidth(AH_CHECK,0)>0);
    alMouse(WM_LBUTTONDOWN,badge);AL_CHECK(al->selected==1&&alSettle());
    alMouse(WM_LBUTTONDOWN,other);AL_CHECK(al->selected==2);
    alMouse(WM_LBUTTONDOWN,center);AL_CHECK(al->selected==1&&!al->cells[0].file->selected);
    AlBatch *only=alSelectionSnapshot(al->cells[0].file);
    AL_CHECK(only&&only->n==1&&!wcscmp(only->path[0],al->cells[0].file->path));free(only);
    Entry menu[AL_ACTION_CAP];int menuCount=alActionList(menu,FALSE,al->cells[0].file);
    AL_CHECK(menuCount<=AL_ACTION_CAP&&menu[0].id==112&&al->selected==1);
    alMouse(WM_LBUTTONDOWN,other);AL_CHECK(!al->selected&&al->skipOpen&&alSettle());
    alMouse(WM_MOUSEMOVE,badge);UpdateWindow(mainWnd);
    alMouse(WM_LBUTTONDOWN,badge);AL_CHECK(al->selected==1&&alSettle());
    ui.edit.fillOnly=TRUE;ui.edit.v[PIXEL_STEP]=3;styleUI();preview(105);
    ui.edit.fillOnly=FALSE;ui.edit.v[PIXEL_STEP]=0;styleUI();
    fprintf(log,"hover check, double click, multi-toggle, context target OK\n");
    int barX=u(alRight()-4);
    SendMessageW(mainWnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(barX,u(240)));
    int midY=alTop()+13+(alTrackSpan()+1)/2;
    SendMessageW(mainWnd,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(barX,u(midY)));
    AL_CHECK(alSettle());
    fprintf(log,"drag=%d at=%d visible=%d expected=%d scroll=%d pending=%d y=%d bottom=%d\n",al->drag,al->at,al->visibleMonth,alTrackIndex(midY),al->scroll,al->scrub,midY,al->bottom);
    AL_CHECK(alSettle()&&al->drag==AH_BAR&&al->visibleMonth==alTrackIndex(midY));
    SendMessageW(mainWnd,WM_LBUTTONUP,0,MAKELPARAM(barX,u(al->bottom-10)));
    AL_CHECK(alSettle()&&al->n&&al->cells[0].file->date/100==202101);
    alSelect(0,TRUE,FALSE);AL_CHECK(al->selected==2&&alSettle());
    AlBatch *selection=alSelectionSnapshot(NULL);
    AL_CHECK(selection&&selection->n==2&&wcsstr(selection->path[0],L"2026-12")&&wcsstr(selection->path[1],L"2021-01"));
    LONGLONG bytes;
    AL_CHECK(alBatchSize(selection,&bytes)&&bytes>0);
    HRESULT apt=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    WCHAR target[MAX_PATH],collision[MAX_PATH],pattern[MAX_PATH];
    AL_CHECK(SUCCEEDED(apt)&&GetFullPathNameW(L"Копии галереи",MAX_PATH,target,NULL)&&CreateDirectoryW(target,NULL));
    AL_CHECK(PathCombineW(collision,target,PathFindFileNameW(selection->path[0])));
    HANDLE keep=CreateFileW(collision,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    AL_CHECK(keep!=INVALID_HANDLE_VALUE);CloseHandle(keep);
    IShellItem *dest=NULL;
    AL_CHECK(SUCCEEDED(SHCreateItemFromParsingName(target,NULL,&IID_IShellItem,(void**)&dest)));
    HRESULT result=alCopyToFolder(mainWnd,selection,dest);
    fprintf(log,"copy HRESULT %08lx\n",result);
    AL_CHECK(result==S_OK&&alSafeFile(selection->path[0])&&alSafeFile(selection->path[1]));
    WIN32_FIND_DATAW found;
    AL_CHECK(PathCombineW(pattern,target,L"*"));
    HANDLE scan=FindFirstFileW(pattern,&found);AL_CHECK(scan!=INVALID_HANDLE_VALUE);
    int copied=0,kept=0;
    do{
        if(found.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;
        if(!found.nFileSizeLow&&!lstrcmpW(found.cFileName,PathFindFileNameW(collision)))kept++;
        else copied++;
    }while(FindNextFileW(scan,&found));
    FindClose(scan);AL_CHECK(copied==2&&kept==1);
    selection->path[1]=L"missing.png";
    AL_CHECK(!alBatchSize(selection,&bytes)&&FAILED(alCopyToFolder(mainWnd,selection,dest)));
    IShellItem_Release(dest);free(selection);CoUninitialize();
    fprintf(log,"multi-month copy, duplicate protection and missing file OK\n");
    alNew(TRUE);SetDlgItemTextW(mainWnd,AL_NAME,L"Архив и референсы");alCreate();
    AL_CHECK(alSettle()&&al->tab==2&&al->n==2);preview(93);
    AlWorker *live=al->w;
    SendMessageW(mainWnd,REFRESH_HISTORY,0,0);
    AL_CHECK(alSettle()&&al->w==live&&al->tab==2&&al->album==0&&al->n==2);
    changePage(7);AL_CHECK(!al);changePage(0);AL_CHECK(alSettle());
    alTab(1);AL_CHECK(alSettle()&&al->n==1);alTab(2);AL_CHECK(alSettle()&&al->n==2);
    AL_CHECK(alHitWidth(AH_FILTER,1)>0);
    al->filter=1;alReset();alTab(1);AL_CHECK(alSettle()&&al->filter==1&&al->n==1);
    alTab(0);al->filter=0;
    SetDlgItemTextW(mainWnd,AL_FIND,L" PNG  firEfox ");AL_CHECK(alSettle()&&al->n==72);
    SetDlgItemTextW(mainWnd,AL_FIND,L"Firefox");AL_CHECK(alSettle()&&al->n==72);
    SetDlgItemTextW(mainWnd,AL_FIND,L"");al->filter=3;alReset();AL_CHECK(alSettle()&&al->n==1);
    live=al->w;alSelect(0,FALSE,FALSE);
    AL_CHECK(alTestAdd(L"capture-1.png")&&al->filter==3&&al->w==live&&al->n==1&&al->focus&&al->focus->selected);
    alSelectNone();
    al->filter=2;alReset();AL_CHECK(alSettle()&&al->n==1);
    SendMessageW(mainWnd,REFRESH_HISTORY,0,0);
    AL_CHECK(alSettle()&&al->w==live&&al->filter==2&&al->n==1);
    hideForRecording();AL_CHECK(!al);restoreAfterRecording();
    AL_CHECK(alSettle()&&al->filter==2&&al->n==1);
    al->filter=0;alReset();AL_CHECK(alSettle());
    alGo(alWhich(202101));AL_CHECK(alSettle());preview(96);
    SetDlgItemTextW(mainWnd,AL_FIND,L"");alReset();AL_CHECK(alSettle());
    al->filter=1;alReset();AL_CHECK(alSettle()&&al->n>90);measure(log,"search");
    SendMessageW(mainWnd,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(barX,u(midY)));
    AL_CHECK(alSettle()&&al->drag==AH_BAR&&al->scroll>0);
    int scrollMid=al->scroll;
    SendMessageW(mainWnd,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(0,u(al->bottom+50)));
    AL_CHECK(alSettle()&&al->drag==AH_BAR&&al->scroll>scrollMid&&al->scroll==alClamp(INT_MAX));
    SendMessageW(mainWnd,WM_LBUTTONUP,0,MAKELPARAM(0,u(0)));
    AL_CHECK(alSettle()&&!al->drag&&!al->scroll&&al->filter==1);
    alScroll(350);AL_CHECK(alSettle());
    int count=al->n;int first=alFirst();int offset=al->scroll-al->cells[first].y;
    WCHAR *key=al->cells[first].file->path;
    alSelect(first,FALSE,FALSE);
    AL_CHECK(alTestAdd(L"capture-2.png")&&al->n==count+1&&al->filter==1&&al->selected==1);
    AL_CHECK(al->focus&&al->focus->path==key&&al->focus->selected);
    AL_CHECK(al->scroll-al->cells[alIndex(al->focus)].y==offset);
    alSelectNone();
    changePage(0);AL_CHECK(alSettle()&&al->filter==1&&al->scroll>0);
    fprintf(log,"recording, GIF, video, collection, inserted images, selection and scroll OK\n");
    alTab(0);alZoom(0);alScroll(150);AL_CHECK(alSettle());alZoom(alZoomMax());alScroll(-150);AL_CHECK(alSettle());
    AL_CHECK(al->cols==1&&al->h>224&&al->cacheSide>256&&al->cacheLimit*al->cacheSide*al->cacheSide<=56*256*256);
    preview(99);alZoom(2);AL_CHECK(alSettle());
    ShowWindow(mainWnd,SW_MINIMIZE);AL_CHECK(!al);
    ShowWindow(mainWnd,SW_RESTORE);AL_CHECK(alSettle());
    ShowWindow(mainWnd,SW_HIDE);AL_CHECK(!al);
    ShowWindow(mainWnd,SW_SHOWNOACTIVATE);AL_CHECK(alSettle());
    for(int i=0;i<20;i++){changePage(7);AL_CHECK(!al);changePage(0);AL_CHECK(al);}
    al->tab=0;alZoom(2);
    SetWindowPos(mainWnd,NULL,0,0,u(924),u(728),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    ui.edit.v[MODE]=1;styleUI();moveItems();
    AL_CHECK(alSettle());
    preview(94);
    alSelect(0,FALSE,FALSE);AL_CHECK(alSettle());
    Entry items[AL_ACTION_CAP];BOOL all=FALSE;
    AL_CHECK(alHitWidth(AH_ACTIONS,0)>0&&alActionList(items,FALSE,NULL)>0&&items[0].id==112);
    AL_CHECK(alHitWidth(AH_OCR,0)>0&&alHitWidth(AH_SEND,0)>0);preview(109);
    BOOL hasOcr=FALSE,hasCloud=FALSE;
    int single=alActionList(items,FALSE,al->cells[0].file);
    for(int i=0;i<single;i++){hasOcr|=items[i].id==AL_OCR;hasCloud|=items[i].id==AL_CLOUD;}
    AL_CHECK(hasOcr&&hasCloud&&single<=AL_ACTION_CAP&&alHitWidth(AH_OPTIONS,0)>0);
    AlFile movie={.kind=3};int videoItems=alActionList(items,FALSE,&movie);
    for(int i=0;i<videoItems;i++)AL_CHECK(items[i].id!=AL_OCR&&items[i].id!=AL_EXPORT);
    alSelect(1,TRUE,FALSE);AL_CHECK(alSettle());preview(101);
    AL_CHECK(alHitWidth(AH_OCR,0)<0&&alHitWidth(AH_SEND,0)>0);
    int actions=alActionList(items,FALSE,NULL);AL_CHECK(actions>0&&actions<=AL_ACTION_CAP);
    for(int a=0;a<actions;a++)AL_CHECK(items[a].id!=AL_OCR&&items[a].id!=112&&items[a].id!=300&&items[a].id!=AL_TIMELINE);
    BOOL hasExport=FALSE;
    for(int i=0;i<actions;i++)hasExport|=items[i].id==AL_EXPORT;
    AL_CHECK(hasExport);
    MSG fav={.message=WM_KEYDOWN,.wParam='F'};
    AL_CHECK(galleryKey(&fav,0)&&alSettle()&&alSelectedFile(&all)&&all&&al->selected==2);
    AL_CHECK(galleryKey(&fav,0)&&alSettle()&&alSelectedFile(&all)&&!all&&al->selected==2);
    AL_CHECK(!(al->cells[0].file->tags&1)&&!(al->cells[1].file->tags&1));alSelectNone();
    fprintf(log,"single/multi actions and bulk favorites OK\n");
    changePage(7);Sleep(350);UpdateWindow(mainWnd);measure(log,"left");
    AL_CHECK(!InterlockedCompareExchange(&alRunning,0,0));
    for(int i=0;i<4;i++){
        changePage(0);AL_CHECK(alSettle());changePage(7);Sleep(120);
        AL_CHECK(!al&&!InterlockedCompareExchange(&alRunning,0,0));
        measure(log,"released");
    }
    cfg.v[HISTORY_ON]=0;changePage(0);AL_CHECK(!al);
    cfg.v[HISTORY_ON]=1;changePage(0);AL_CHECK(alSettle());
    WCHAR extra[MAX_PATH];GetFullPathNameW(L"samples",MAX_PATH,extra,NULL);
    wcscpy(al->w->prefs.folders[1],extra);AL_CHECK(alSave());changePage(0);AL_CHECK(alSettle());
    AL_CHECK(!wcscmp(al->w->prefs.folders[1],extra));
    SetDlgItemTextW(mainWnd,AL_FIND,L"86.png");AL_CHECK(alSettle()&&al->n==1);
    changePage(1);AL_CHECK(!al&&GetDlgItem(mainWnd,BAR_OPEN));preview(98);
    RECT openRect,memRect,overlap;
    GetWindowRect(GetDlgItem(mainWnd,BAR_OPEN),&openRect);GetWindowRect(GetDlgItem(mainWnd,MEMORY_INFO),&memRect);
    AL_CHECK(!IntersectRect(&overlap,&openRect,&memRect));
    SendDlgItemMessageW(mainWnd,BAR_OPEN,BM_CLICK,0,0);
    fprintf(log,"toolbar page=%d expected=%d controls=%d/%zu\n",ui.tab,BAR_PAGE,ui.n,ARRAYSIZE(ui.items));
    AL_CHECK(ui.n<(int)ARRAYSIZE(ui.items));
    AL_CHECK(ui.tab==BAR_PAGE&&crumbParentPage(ui.tab)==1&&GetDlgItem(mainWnd,BAR_END-1));
    changePage(11);preview(104);SetDlgItemTextW(mainWnd,FIND_EDIT,L"убрать надпись");
    AL_CHECK(searchPage.n&&searchPage.hits[0].id==BAR_TOOL+17);preview(102);
    SetDlgItemTextW(mainWnd,FIND_EDIT,L"пронумеровать шаги");
    AL_CHECK(searchPage.n&&searchPage.hits[0].id==BAR_TOOL+11);
    SetDlgItemTextW(mainWnd,FIND_EDIT,L"Стрелка");
    action(mainWnd,FIND_EDIT);AL_CHECK(ui.tab==BAR_PAGE);
    action(mainWnd,BAR_PRESET+BO_RESET-BO_ALL);
    action(mainWnd,BAR_GROUP+2);readBarLayout();
    AL_CHECK(lb.count==18&&groupState(2)==0&&panel.on[17]&&!panel.on[13]);
    BarStrip bs=barStrip();AL_CHECK(bs.n==18&&bs.tool[12]==17);
    LPARAM start=MAKELPARAM(u(bs.x+bs.pitch*12+6),u(128)),end=MAKELPARAM(u(bs.x+bs.pitch*7+6),u(128));
    SendMessageW(mainWnd,WM_LBUTTONDOWN,MK_LBUTTON,start);SendMessageW(mainWnd,WM_MOUSEMOVE,MK_LBUTTON,end);
    AL_CHECK(barDrag.tool==17&&barDrag.slot==7);SendMessageW(mainWnd,WM_LBUTTONUP,0,end);
    readBarLayout();AL_CHECK(!barDrag.tool&&lb.order[7]==17&&panel.order[12]==13&&!panel.on[13]);
    stripDrop(barStrip(),7,12);readBarLayout();AL_CHECK(lb.order[7]==8&&lb.order[12]==17);
    fprintf(log,"drag across hidden toolbar group and restore OK\n");
    action(mainWnd,BAR_TOOL+12);AL_CHECK(groupState(2)==2);
    HWND arrow=GetDlgItem(mainWnd,BAR_TOOL+7);RECT row;GetClientRect(arrow,&row);
    LPARAM point=MAKELPARAM(row.right-u(43),row.bottom/2);
    SendMessageW(arrow,WM_LBUTTONDOWN,MK_LBUTTON,point);
    SendMessageW(arrow,WM_LBUTTONUP,0,point);readBarLayout();AL_CHECK(lb.order[6]==8&&lb.count==19);
    ui.edit.v[MODE]=2;styleUI();moveItems();SetFocus(mainWnd);ui.hover=BAR_TOOL+7;preview(97);
    ui.edit.raised=TRUE;ui.edit.v[RADIUS]=20;ui.edit.v[COMPACT]=1;styleUI();moveItems();preview(106);
    action(mainWnd,BAR_PRESET+1);action(mainWnd,BAR_TOOL);
    AL_CHECK(panelWarning==BO_MIN_REGION&&panel.on[1]);
    action(mainWnd,BAR_LINK);action(mainWnd,BAR_MINUS);action(mainWnd,BAR_CONTRAST);
    changePage(1);action(mainWnd,BAR_OPEN);readBarLayout();
    AL_CHECK(!panel.link&&!lb.contrast&&lb.radius==panel.radius&&lb.count==10);
    action(mainWnd,BAR_PRESET+2);readBarLayout();AL_CHECK(lb.count==22&&lb.order[7]==8);
    fprintf(log,"toolbar groups, partial selection, order, last region and persistence OK\n");
    ui.edit.fillOnly=TRUE;ui.edit.v[PIXEL_STEP]=4;styleUI();
    changePage(1);preview(107);changePage(12);preview(108);
    for(int k=0;k<4;k++){
        SetWindowPos(mainWnd,NULL,0,0,u(1130+k*13),u(806+k*7),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        changePage(1);changePage(12);UpdateWindow(mainWnd);
        RECT bounds;GetClientRect(mainWnd,&bounds);
        AL_CHECK(alCheckFrame((RECT){bounds.right-u(130),u(282),bounds.right,bounds.bottom},log));
        AL_CHECK(alCheckFrame((RECT){0,bounds.bottom-u(18),bounds.right,bounds.bottom},log));
    }
    changePage(11);searchCollect(L"OCR");AL_CHECK(searchPage.n&&searchPage.hits[0].id==AL_OCR);
    searchCollect(L"облако");AL_CHECK(searchPage.n&&searchPage.hits[0].id==STORAGE_OPEN);
    searchAction(mainWnd,FIND_EDIT);AL_CHECK(ui.tab==3&&IsWindowVisible(GetDlgItem(mainWnd,STORAGE_OPEN)));preview(115);
    action(mainWnd,STORAGE_OPEN);
    AL_CHECK(ui.tab==STORAGE_PAGE&&crumbParentPage(ui.tab)==3&&railPage(ui.tab)==3&&GetDlgItem(mainWnd,STORE_FOLDER));
    AL_CHECK(!IsWindowVisible(GetDlgItem(mainWnd,STORE_PASS)));preview(116);
    storeAction(STORE_MODE+2);storeAction(STORE_KIND+2);
    SetDlgItemTextW(mainWnd,STORE_ADDR,L"https://cloud.example.com/remote.php/dav/files/demo/");
    SetDlgItemTextW(mainWnd,STORE_USER,L"demo");SetDlgItemTextW(mainWnd,STORE_PASS,L"demo-password");
    AL_CHECK(IsWindowVisible(GetDlgItem(mainWnd,STORE_PASS))&&SendDlgItemMessageW(mainWnd,STORE_PASS,EM_GETPASSWORDCHAR,0,0));preview(117);
    storeAction(STORE_MODE+1);storeAction(STORE_KIND+1);AL_CHECK(!GetWindowTextLengthW(GetDlgItem(mainWnd,STORE_PASS)));
    int oldMode=ui.edit.v[MODE],oldStep=ui.edit.v[PIXEL_STEP],oldRadius=ui.edit.v[RADIUS];BOOL oldFill=ui.edit.fillOnly,oldRaised=ui.edit.raised;
    ui.edit.v[MODE]=1;ui.edit.raised=FALSE;ui.edit.fillOnly=FALSE;ui.edit.v[RADIUS]=8;ui.edit.v[PIXEL_STEP]=0;styleUI();moveItems();preview(118);
    for(int k=0;k<10;k++){
        storeAction(STORE_KIND+k);
        AL_CHECK(storage.kind==k&&IsWindowVisible(GetDlgItem(mainWnd,STORE_KIND+k)));
        AL_CHECK(IsWindowVisible(GetDlgItem(mainWnd,STORE_PICK))==(storeFolderKind(k)||k==9));
        AL_CHECK(IsWindowVisible(GetDlgItem(mainWnd,STORE_PASS))==(!storeFolderKind(k)&&k!=9));
        if(k==4||k==5||k==9)preview(120+k);
    }
    ui.edit.v[MODE]=oldMode;ui.edit.raised=oldRaised;ui.edit.fillOnly=oldFill;ui.edit.v[RADIUS]=oldRadius;ui.edit.v[PIXEL_STEP]=oldStep;styleUI();
    changePage(3);AL_CHECK(!GetWindowTextLengthW(GetDlgItem(mainWnd,STORE_PASS)));
    fprintf(log,"OCR image-only, folder multi-selection, cloud setup, context menu and search OK\n");
    changePage(2);HWND split=GetDlgItem(mainWnd,HDR_COMPARE);
    for(int i=0;i<=100;i++){moveSplit(split,i);UpdateWindow(split);}
    changePage(6);action(mainWnd,FMT_JPEG);sampleQueue();
    for(int pass=0;pass<2;pass++){
        for(int t=0;t<500&&sampleJob.scheduled;t++){Sleep(10);sampleTick(mainWnd,SAMPLE_TIMER);}
        AL_CHECK(!sampleJob.scheduled&&!sampleJob.failed&&sampleJob.preview&&sampleJob.preview->jpeg);
        if(pass)break;
        const SampleOutput *prior=sampleJob.preview;UpdateWindow(mainWnd);
        split=GetDlgItem(mainWnd,FMT_COMPARE);
        for(int i=1;i<=100;i++){
            setFormatValue(QUALITY,i);moveSplit(split,i);UpdateWindow(split);
            RECT update;AL_CHECK(!GetUpdateRect(mainWnd,&update,FALSE)||update.left>=u(ui.left));
            AL_CHECK(sampleJob.preview==prior);
        }
    }
    changePage(6);action(mainWnd,FMT_PNG);
    for(int i=0;i<=9;i++){setFormatValue(COMPRESSION,i);UpdateWindow(GetDlgItem(mainWnd,FMT_COMPRESSION));}
    changePage(12);AL_CHECK(!sampleJob.preview&&!sampleJob.section&&!sampleJob.process);
    fprintf(log,"resize, page switches, HDR & JPEG splits, JPEG and PNG drag, stable preview and release OK\n");
    DestroyWindow(mainWnd);AL_CHECK(!al);measure(log,"closed");
    fprintf(log,"monthly archive, favorites, album persistence, filters, zoom, release OK\n");
    fclose(log);return 0;
    #undef AL_CHECK
}
