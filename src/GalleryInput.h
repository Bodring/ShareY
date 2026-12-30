#pragma once
static BOOL alSave(void){
    if(alPrefsFile(al->w,TRUE))return TRUE;
    al->stale=TRUE;alRedraw();if(!testing)report(mainWnd,gw(GW_ERR));return FALSE;
}
static void alSetTags(AlFile *f,DWORD mask,BOOL add){
    AlMark *mark=alMark(al->w,f->path,add);
    if(!mark){if(add)al->stale=TRUE;return;}
    f->tags=mark->mask=add?mark->mask|mask:mark->mask&~mask;
}
static void alSelectNone(void){
    al->selecting=FALSE;alClearCopy();
    if(al->selected)for(int i=0;i<al->months;i++){
        AlMonth *m=al->w->months+i;if(!m->loaded)continue;
        for(int j=0;j<m->n;j++)m->files[j].selected=FALSE;
    }
    al->selected=al->selectedImages=0;al->anchor=NULL;al->focus=NULL;
}
static void alClearSelection(void){
    AlFile *focus=al->focus;
    alSelectNone();al->focus=focus;
}
static void alSelect(int idx,BOOL ctrl,BOOL range){
    if(idx<0||idx>=al->n)return;
    al->selecting=FALSE;alClearCopy();
    AlFile *f=al->cells[idx].file;
    int from=range?alIndex(al->anchor):-1;
    if(!ctrl&&from<0)alSelectNone();
    if(from<0){al->anchor=f;from=idx;}
    for(int j=min(idx,from);j<=max(idx,from);j++){
        AlFile *p=al->cells[j].file;
        if(!range&&ctrl&&p->selected){p->selected=0;al->selected--;if(p->kind==1)al->selectedImages--;}
        else if(!p->selected){p->selected=1;al->selected++;if(p->kind==1)al->selectedImages++;}
    }
    if(!al->selected)al->anchor=NULL;
    al->focus=f;alRedraw();
}
static void alStar(AlFile *f){
    alSetTags(f,1,!(f->tags&1));al->dirty=TRUE;
    if(al->tab==1)alSelectNone();
    if(!alSave()&&al)changePage(0);
    alRedraw();
}
static void alAssign(int k,BOOL add,AlFile *one){
    if(k<0||k>=AL_BOOKS)return;
    if(one)alSetTags(one,2u<<k,add);
    else for(int i=0;i<al->months;i++){
        AlMonth *m=al->w->months+i;if(!m->loaded)continue;
        for(int j=0;j<m->n;j++)if(m->files[j].selected)alSetTags(m->files+j,2u<<k,add);
    }
    if(!alSave()){if(al)changePage(0);return;}
    if(!one)alSelectNone();
    al->dirty=TRUE;alRedraw();
}
static void alNew(BOOL show){
    al->bookTarget=NULL;al->naming=show;al->calendar=0;
    SetDlgItemTextW(mainWnd,AL_NAME,L"");moveItems();SetFocus(show?GetDlgItem(mainWnd,AL_NAME):mainWnd);
}
static void alCreate(void){
    WCHAR name[AL_NAME_LEN];GetDlgItemTextW(mainWnd,AL_NAME,name,AL_NAME_LEN);
    StrTrimW(name,L"\t \r\n");if(!*name||wcspbrk(name,L"\t\r\n"))return;
    int freeIndex=-1;
    for(int i=0;i<AL_BOOKS;i++){
        LPCWSTR prior=al->w->prefs.names[i];
        if(!lstrcmpiW(prior,name)){freeIndex=i;break;}
        if(!*prior&&freeIndex<0)freeIndex=i;
    }
    if(freeIndex<0){MessageBeep(MB_ICONWARNING);return;}
    wcscpy(al->w->prefs.names[freeIndex],name);
    AlFile *one=alByPath(al->bookTarget);
    if(al->bookTarget&&!one){alNew(FALSE);return;}
    alNew(FALSE);alAssign(freeIndex,TRUE,one);if(!al)return;
    al->tab=2;al->album=freeIndex;al->filter=al->period=0;SetDlgItemTextW(mainWnd,AL_FIND,L"");alReset();
}
static void alForget(int k){
    if(k<0||k>=AL_BOOKS||MessageBoxW(mainWnd,gw(GW_CONFIRM),gw(GW_SETS),MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES||!al)return;
    AlPrefs *p=&al->w->prefs;
    for(int i=0;i<(int)ARRAYSIZE(p->marks);i++)for(AlMark *mark=p->marks[i];mark;mark=mark->next)mark->mask&=~(2u<<k);
    p->names[k][0]=0;alSave();if(al)changePage(0);
}
static void alFolders(POINT pt){
    if(!al->indexed)return;
    Entry items[AL_ROOTS+1];WCHAR labels[AL_ROOTS][MAX_PATH+64];
    int count=0,empty=0;
    for(int i=1;i<AL_ROOTS;i++)if(!*al->w->prefs.folders[i]&&!empty)empty=i;
    if(empty)items[count++]=(Entry){4000,7,0,gw(GW_FOLDER)};
    for(int i=1;i<AL_ROOTS;i++)if(*al->w->prefs.folders[i]){
        StringCchPrintfW(labels[i],ARRAYSIZE(labels[i]),L"%s   ·   %s",gw(GW_DISCONNECT),al->w->prefs.folders[i]);
        items[count++]=(Entry){4000+i,7,0,labels[i]};
    }
    int cmd=alMenu(items,count,pt);if(!cmd||!al)return;
    if(cmd==4000){
        WCHAR dir[MAX_PATH]={0};
        if(!alPickFolder(mainWnd,dir)||!al)return;
        PathRemoveBackslashW(dir);
        if(!alSafeDir(dir)||PathIsRootW(dir)){report(mainWnd,gw(GW_ERR));return;}
        for(int i=0;i<AL_ROOTS;i++)if(*al->w->prefs.folders[i]){
            LPCWSTR other=al->w->prefs.folders[i];
            if(PathIsPrefixW(other,dir)||PathIsPrefixW(dir,other)){report(mainWnd,gw(GW_ERR));return;}
        }
        wcscpy(al->w->prefs.folders[empty],dir);
    }else al->w->prefs.folders[cmd-4000][0]=0;
    alSave();if(al)changePage(0);
}
static void alBooks(POINT pt,BOOL assign,AlFile *one){
    WCHAR *key=one?one->path:NULL;AlWorker *session=al->w;
    Entry items[AL_BOOKS+2];int n=0;
    items[n++]=(Entry){4000,7,0,gw(GW_CREATE)};
    for(int i=0;i<AL_BOOKS;i++)if(*al->w->prefs.names[i])
        items[n++]=(Entry){4001+i,7,0,al->w->prefs.names[i]};
    int cmd=alMenu(items,n,pt);if(!cmd||!al||session!=al->w)return;
    if(key&&!(one=alByPath(key)))return;
    if(cmd==4000){alNew(TRUE);al->bookTarget=key;}
    else if(assign)alAssign(cmd-4001,TRUE,one);
    else{al->album=cmd-4001;alReset();}
}
#include "GallerySend.h"
static void alCopy(BOOL paths,AlFile *one){
    if((!one&&!al->selected)||testing)return;
    AlBatch *batch=alSelectionSnapshot(one);if(!batch)return;
    SIZE_T prefix=paths?0:sizeof(DROPFILES);
    SIZE_T size=prefix+(batch->chars+(paths?batch->n:1))*sizeof(WCHAR);
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,size);
    BYTE *raw=mem?GlobalLock(mem):NULL;
    BOOL ok=FALSE;
    if(raw){
        if(!paths){DROPFILES *drop=(DROPFILES*)raw;drop->pFiles=sizeof(*drop);drop->fWide=TRUE;}
        WCHAR *p=(WCHAR*)(raw+prefix);
        for(int i=0;i<batch->n;i++){
            if(paths&&i){*p++=L'\r';*p++=L'\n';}
            wcscpy(p,batch->path[i]);p+=wcslen(p)+!paths;
        }
        GlobalUnlock(mem);
        if(OpenClipboard(mainWnd)){
            ok=EmptyClipboard()&&SetClipboardData(paths?CF_UNICODETEXT:CF_HDROP,mem)!=NULL;CloseClipboard();
        }
    }
    free(batch);
    if(!ok){if(mem)GlobalFree(mem);feedback(noticeWord(NT_BUSY),noticeWord(NT_RETRY),-1,TRUE);}
    else feedback(noticeWord(paths?NT_PATH:NT_FILES),NULL,-1,FALSE);
}
static void alOpenPath(LPCWSTR source,BOOL reveal){
    if(testing||!source)return;
    WCHAR path[MAX_PATH];
    if(FAILED(StringCchCopyW(path,MAX_PATH,source))){report(mainWnd,T(207));return;}
    if(!alSafeFile(path)){report(mainWnd,T(207));return;}
    if(!reveal){
        if((INT_PTR)ShellExecuteW(mainWnd,L"open",path,NULL,NULL,SW_SHOWNORMAL)<=32)report(mainWnd,T(207));
        return;
    }
    HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    PIDLIST_ABSOLUTE p=ILCreateFromPathW(path);BOOL ok=p&&SUCCEEDED(SHOpenFolderAndSelectItems(p,0,NULL,0));
    if(p)ILFree(p);if(SUCCEEDED(init))CoUninitialize();if(!ok)report(mainWnd,T(207));
}
static void alOpen(AlFile *f,BOOL reveal){if(f)alOpenPath(f->path,reveal);}
static void startFileOcr(HWND,LPCWSTR);
#include "GalleryViewLaunch.h"
#include "GalleryActions.h"
static void alZoom(int value){
    int last=alZoomMax();value=min(last,max(0,value));
    if(al->zoom==value)return;
    alZoomLevel=value==last?INT_MAX:value;al->zoom=value;al->width=0;al->retarget=TRUE;alRedraw();
}
static void alScroll(int amount){
    al->scrub=0;
    al->retarget=TRUE;
    al->scrollBack=amount<0&&!al->scroll&&al->back>=0?-amount:0;
    al->scroll=alClamp(al->scroll+amount);
    if(amount<0)al->pad=min(al->pad,al->scroll);
    alRedraw();
}
static void alYear(int delta){
    int choice=0;
    for(int i=0;i<al->months;i++){
        int year=al->w->months[i].key/100;
        if((year-al->calendar)*delta>0&&(!choice||abs(year-al->calendar)<abs(choice-al->calendar)))choice=year;
    }
    if(choice)al->calendar=choice;
    alRedraw();
}
static BOOL alWheel(WPARAM a,LPARAM b){
    if(!al||ui.tab)return FALSE;
    POINT p={GET_X_LPARAM(b),GET_Y_LPARAM(b)};ScreenToClient(mainWnd,&p);
    if(logical(p.x)<ui.rail||logical(p.x)>=ui.cw||logical(p.y)<ui.edit.v[HEAD_HEIGHT]||logical(p.y)>=ui.ch)return FALSE;
    al->wheel+=GET_WHEEL_DELTA_WPARAM(a);
    int steps=al->wheel/WHEEL_DELTA;al->wheel%=WHEEL_DELTA;
    if(!steps)return TRUE;
    if(al->calendar)alYear(steps>0?1:-1);
    else if((GET_KEYSTATE_WPARAM(a)&MK_CONTROL)||al->hot==AH_ZOOM)alZoom(al->zoom+steps);
    else alScroll(-steps*max(64,al->h*3/4));
    return TRUE;
}
static AlHit alAt(POINT pt){
    for(int i=al->hitCount-1;i>=0;i--)if(PtInRect(&al->hits[i].rect,pt))return al->hits[i];
    return (AlHit){0};
}
static void alTab(int tab){
    al->tab=tab;
    if(tab==2&&al->album<0)for(int i=0;i<AL_BOOKS;i++)if(*al->w->prefs.names[i]){al->album=i;break;}
    alReset();al->findDate=0;
}
static void alYears(POINT pt){
    Entry choices[128];WCHAR names[128][12];int n=0,prior=-1;
    for(int i=0;i<al->months&&n<128;i++){
        int year=al->w->months[i].key/100;if(year==prior)continue;
        prior=year;StringCchPrintfW(names[n],12,L"%d",year);
        choices[n]=(Entry){4000+year,7,0,names[n]};n++;
    }
    int cmd=alMenu(choices,n,pt);if(al&&cmd)al->calendar=cmd-4000;
}
static BOOL alMouse(UINT msg,LPARAM b){
    if(!al||ui.tab||ui.switching)return FALSE;
    if(msg==WM_MOUSELEAVE){
        if(!al->drag)alHover(0,-1,-1);return FALSE;
    }
    if(msg==WM_CAPTURECHANGED){if(al->drag)alHover(0,-1,-1);al->drag=al->pressed=0;al->pressedKey=NULL;return FALSE;}
    POINT p={logical(GET_X_LPARAM(b)),logical(GET_Y_LPARAM(b))},pt={GET_X_LPARAM(b),GET_Y_LPARAM(b)};
    ClientToScreen(mainWnd,&pt);
    AlHit hit=alAt(p);int id=hit.id,idx=hit.idx;
    BOOL tileAction=alTileAction(id);
    BOOL popup=tileAction||id==AH_TRIM||id==AH_COMPARE||id==AH_EDIT||id==AH_VIEW||id==AH_PREVIEW||
        id==AH_PIN||id==AH_PIXELS||id==AH_COPY||id==AH_EXPORT||id==AH_OPTIONS||id==AH_ACTIONS||id==AH_CAPTURE||id==AH_OCR||id==AH_SEND||id==AH_ROOT||id==AH_YEAR||id==AH_BOOK||id==AH_SET||id==AH_ADD;
    if(msg==WM_LBUTTONDOWN&&popup){
        SetFocus(mainWnd);SetCapture(mainWnd);al->pressed=id;al->skipOpen=TRUE;
        al->pressedTile=idx;al->pressedKey=tileAction&&idx>=0&&idx<al->n?al->cells[idx].file->path:NULL;
        return TRUE;
    }
    if(msg==WM_LBUTTONUP&&al->pressed){
        BOOL same=al->pressed==id&&(!tileAction||(al->pressedTile==idx&&idx>=0&&idx<al->n&&al->pressedKey==al->cells[idx].file->path));
        al->pressed=0;al->pressedKey=NULL;ReleaseCapture();
        if(!same||!al||ui.tab)return TRUE;
        msg=WM_LBUTTONDOWN;
    }
    if(msg==WM_MOUSEMOVE||msg==WM_LBUTTONUP){
        if(al->drag){
            if(al->drag==AH_BAR)alScrub(p.y);
            else alZoom(MulDiv(p.x-alEnd()+111,alZoomMax(),107));
            if(msg==WM_LBUTTONUP){ReleaseCapture();alRedraw();}
            return TRUE;
        }
        int bar=id==AH_BAR?alTrackIndex(p.y):-1;
        if(bar>=0&&al->hoverY!=alTrackOffset(p.y)){al->hoverY=alTrackOffset(p.y);alRedraw();}
        if(al->hot!=id||al->under!=(id?idx:-1)||al->hoverMonth!=bar){
            alHover(id,idx,bar);
            TRACKMOUSEEVENT ev={sizeof(ev),TME_LEAVE,mainWnd,0};TrackMouseEvent(&ev);
        }
        return id!=0;
    }
    if(msg==WM_RBUTTONUP){
        if(tileAction||id==AH_TILE||id==AH_FAV||id==AH_CHECK){alContext(idx,pt);return TRUE;}return FALSE;
    }
    if(msg==WM_LBUTTONDBLCLK){
        if(!al->skipOpen&&!al->selected&&id==AH_TILE&&idx>=0&&idx<al->n)alPreview(al->cells[idx].file);
        return TRUE;
    }
    if(msg!=WM_LBUTTONDOWN)return FALSE;
    al->skipOpen=al->selected||id!=AH_TILE;
    if(al->calendar&&!id){
        if(p.x<alLeft()||p.x>alLeft()+364||p.y<alTop()||p.y>alTop()+334)al->calendar=0;
        alRedraw();return TRUE;
    }
    if(!id)return FALSE;
    SetFocus(mainWnd);
    if(tileAction){
        if(idx<0||idx>=al->n)return TRUE;
        AlFile *f=al->cells[idx].file;
        if(id==AH_TILE_OCR)alOcr(f);
        else alShowImage(f,id==AH_QUICK?VIEW_LIGHTBOX:id==AH_TILE_PIN?VIEW_PIN:id==AH_TILE_EDIT?VIEW_EDIT:VIEW_COPY);
        return TRUE;
    }
    switch(id){
        case AH_ALL:case AH_STAR:case AH_SETS:alTab(id-AH_ALL);break;
        case AH_TILE:
            if(!al->selected){if(idx>=0&&idx<al->n)al->focus=al->cells[idx].file;break;}
            // Fall through. Once a check is on, the whole tile toggles it.
        case AH_CHECK:alSelect(idx,TRUE,GetKeyState(VK_SHIFT)<0);break;
        case AH_FAV:if(idx>=0&&idx<al->n)alStar(al->cells[idx].file);break;
        case AH_OPTIONS:alOptions(pt);break;
        case AH_ROOT:alFolders(pt);break;
        case AH_REFRESH:changePage(0);break;
        case AH_FILTER:al->filter=idx;alReset();break;
        case AH_DATE:if(al->months)al->calendar=al->w->months[al->visibleMonth].key/100;break;
        case AH_PREV:case AH_NEXT:alYear(id==AH_NEXT?1:-1);break;
        case AH_YEAR:alYears(pt);break;
        case AH_MONTH:alGo(idx);break;
        case AH_BAR:case AH_ZOOM:
            SetCapture(mainWnd);al->drag=id;
            if(id==AH_BAR)alScrub(p.y);else alZoom(MulDiv(p.x-alEnd()+111,alZoomMax(),107));
            break;
        case AH_X:SetDlgItemTextW(mainWnd,AL_FIND,L"");SetFocus(GetDlgItem(mainWnd,AL_FIND));break;
        case AH_RESET:alResetFilters();break;
        case AH_SELECT_ALL:alSelectAll();break;
        case AH_ADD:case AH_BOOK:alBooks(pt,id==AH_ADD,NULL);break;
        case AH_MORE:alNew(TRUE);break;
        case AH_SET:if(al->album>=0){
            Entry drop={4000,7,0,gw(GW_DROP)};if(alMenu(&drop,1,pt)&&al)alForget(al->album);
        }else alNew(TRUE);break;
        case AH_CANCEL:if(al->naming)alNew(FALSE);else alClearSelection();break;
        case AH_COMPARE:case AH_PREVIEW:case AH_VIEW:alActivateSelection();break;
        case AH_EDIT:case AH_PIXELS:case AH_PIN:
            alShowImage(alSingle(),id==AH_PIXELS?VIEW_COPY:id==AH_EDIT?VIEW_EDIT:VIEW_PIN);break;
        case AH_EXPORT:alExport(NULL,pt);break;
        case AH_TRIM:{AlFile *f=alSingle();if(f&&f->kind==3&&!testing)movieDialog(f->path);break;}
        case AH_SAVE:alCreate();break;
        case AH_ACTIONS:alContext(-1,pt);break;
        case AH_CAPTURE:runItem(trayWnd,109);break;
        case AH_OCR:alOcr(NULL);break;
        case AH_SEND:alSendSelection(NULL);break;
        case AH_COPY:alCopy(FALSE,NULL);break;
    }
    alRedraw();return TRUE;
}
static BOOL galleryKey(MSG *msg,int source){
    if(!al||ui.tab||GetKeyState(VK_MENU)<0)return FALSE;
    int k=(int)msg->wParam;BOOL ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
    if(ctrl&&!shift&&k=='F'){
        al->calendar=0;SetFocus(GetDlgItem(mainWnd,AL_FIND));SendDlgItemMessageW(mainWnd,AL_FIND,EM_SETSEL,0,-1);alRedraw();return TRUE;
    }
    if(source==AL_FIND||source==AL_NAME){
        if(k==VK_RETURN||k==VK_ESCAPE){
            if(source==AL_NAME){if(k==VK_RETURN)alCreate();else alNew(FALSE);}
            else{if(k==VK_ESCAPE)SetDlgItemTextW(mainWnd,AL_FIND,L"");SetFocus(mainWnd);}
            return TRUE;
        }
        return FALSE;
    }
    if(k==VK_ESCAPE){
        if(al->drag){al->scrub=0;ReleaseCapture();alRedraw();return TRUE;}
        if(al->selecting){al->selecting=FALSE;alRedraw();return TRUE;}
        if(al->calendar)al->calendar=0;
        else if(al->naming)alNew(FALSE);
        else if(al->selected)alClearSelection();
        else SetDlgItemTextW(mainWnd,AL_FIND,L"");
        alRedraw();return TRUE;
    }
    if(al->calendar){
        if(k==VK_LEFT||k==VK_RIGHT)alYear(k==VK_RIGHT?1:-1);
        else if(k!=VK_TAB)return FALSE;
        return TRUE;
    }
    if(k==VK_PRIOR||k==VK_NEXT){alScroll((k==VK_PRIOR?-1:1)*max(100,al->bottom-alTop()-40));return TRUE;}
    if(ctrl&&!shift&&k=='A'){
        if(!(msg->lParam&(1L<<30)))alSelectAll();
        return TRUE;
    }
    if(ctrl&&k=='T'){
        AlFile *f=alSingle();
        if(f&&f->kind==1&&!(msg->lParam&(1L<<30))){
            if(shift){if(!testing)startFileOcr(trayWnd,f->path);}
            else alOcr(f);
        }
        return TRUE;
    }
    if(ctrl&&!shift&&(k=='E'||k=='P'||k=='I')){
        if(!(msg->lParam&(1L<<30)))alShowImage(alSingle(),k=='E'?VIEW_EDIT:k=='P'?VIEW_PIN:VIEW_COPY);
        return TRUE;
    }
    if(ctrl&&k=='C'){alCopy(shift,al->selected?NULL:al->focus);return TRUE;}
    if(ctrl&&(k==VK_OEM_PLUS||k==VK_ADD||k==VK_OEM_MINUS||k==VK_SUBTRACT)){
        alZoom(al->zoom+((k==VK_ADD||k==VK_OEM_PLUS)?1:-1));return TRUE;
    }
    if(!ctrl&&al->selected&&(k==VK_APPS||(k==VK_F10&&shift))){
        POINT p={u(alEnd()-85),u(ui.ch-62)};ClientToScreen(mainWnd,&p);alContext(-1,p);return TRUE;
    }
    if(ctrl)return FALSE;
    if(k=='F'&&al->selected){
        BOOL starred;if(!(msg->lParam&(1L<<30))&&alSelectedFile(&starred))alFavoriteSelection(!starred);return TRUE;
    }
    if(k==VK_RETURN){
        if(!(msg->lParam&(1L<<30)))alActivateSelection();
        return TRUE;
    }
    if(!al->n)return FALSE;
    int idx=alIndex(al->focus),next=idx;
    if(k==VK_SPACE&&idx>=0){if(!(msg->lParam&(1L<<30)))alSelect(idx,TRUE,shift);return TRUE;}
    if(k=='F'&&idx>=0){if(!(msg->lParam&(1L<<30)))alStar(al->focus);return TRUE;}
    if((k==VK_APPS||(k==VK_F10&&shift))&&idx>=0){
        POINT pt={u(alLeft()+12),u(alTop()+al->cells[idx].y-al->scroll+10)};ClientToScreen(mainWnd,&pt);alContext(idx,pt);return TRUE;
    }
    if(k==VK_HOME||k==VK_END){
        if(!alFiltered()){
            int dest=k==VK_HOME?0:al->months-1;
            if(!al->w->months[dest].loaded||al->back>=dest||(al->next>=0&&al->next<=dest)){alGo(dest);return TRUE;}
        }
        next=k==VK_HOME?0:al->n-1;
    }else if(k==VK_DOWN||k==VK_UP||k==VK_LEFT||k==VK_RIGHT){
        next=idx<0?alFirst():idx+(k==VK_DOWN?al->cols:k==VK_UP?-al->cols:k==VK_LEFT?-1:1);
        if(next<0&&idx==0&&al->back>=0){alScroll(-1);return TRUE;}
    }else return FALSE;
    next=max(0,min(next,al->n-1));alSelect(next,FALSE,shift);
    int y=al->cells[next].y;
    al->scroll=alClamp(min(y-3,max(al->scroll,y+al->h+alTop()-ui.ch+82)));return TRUE;
}
