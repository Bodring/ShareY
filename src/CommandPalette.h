#pragma once
// A modeless, owned command window. Searching never navigates the workspace,
// commits an edit, clears the gallery selection or registers a global key.
enum { COMMAND_ROWS=8,COMMAND_TOP=66,COMMAND_ROW=49,COMMAND_LIMIT=FIND_MAX+64 };
typedef struct {
    int command,score;
    SearchHit destination;
    LPCWSTR name,detail,icon;
    WCHAR key[88];
    BOOL disabled;
} WindowCommand;
static struct {
    HWND w,edit,back;
    BOOL more,composing,leaving;
    int selected,offset,count,width;
    WCHAR last[MAX_PATH];
    WindowCommand rows[COMMAND_LIMIT];
} palette;
static BOOL commandsOpen(void){return palette.w!=NULL;}
static BOOL commandBlocked(int id){
    return (id==SY_VIDEO||id==SY_GIF||id==SY_REGION||id==SY_WINDOW||id==SY_MONITOR||
            id==SY_REPEAT||id==ANNOTATE_REGION||id==OCR_REGION||id==QR_REGION||id==WINDOW_REGION||id==WINDOW_DENSE||
            id==CHOOSE_MONITOR||id==MULTI_REGION||id==SCROLL_REGION||id==SHOT_DELAY||id==COMMAND_QR)&&
            (recordActive()||shot.busy||delayedAction);
}
static void offerCommand(const SearchQuery *q,int id,LPCWSTR label,LPCWSTR hint,LPCWSTR role,LPCWSTR tags){
    if(!label||palette.count>=COMMAND_LIMIT)return;
    WindowCommand item={.command=id,.name=label,.detail=hint,.icon=role};
    for(int i=0;i<KEY_COUNT;i++)if(keyCommand[i]==(UINT)id){
        int value=keyValue(&cfg,i);
        if(value&&boundKeys[i])keyDescription(value,item.key,ARRAYSIZE(item.key));
        else if(value&&cfg.v[KEYS])StringCchCopyW(item.key,ARRAYSIZE(item.key),T(31));
    }
    if(id==SY_REPEAT&&!canRepeat()){item.disabled=TRUE;item.detail=captureLabel(NO_REGION);}
    if((id==LAST_OPEN||id==LAST_REVEAL||id==LAST_EDIT||id==SY_OCR)&&!palette.last[0]){
        item.disabled=TRUE;item.detail=noticeWord(NT_NOFILE);
    }
    if(commandBlocked(id)){item.disabled=TRUE;item.detail=commandWord(CW_DISABLED);}
    if(q->n){
        WCHAR name[160],terms[528];
        StringCchCopyW(name,ARRAYSIZE(name),label);
        StringCchPrintfW(terms,ARRAYSIZE(terms),L"%s %s %s",tags?tags:L"",hint?hint:L"",item.key);
        searchFold(name);searchFold(terms);
        for(int j=0;j<q->n;j++){
            LPCWSTR word=q->words[j],p=wcsstr(name,word);
            if(p)item.score+=p==name?(!wcscmp(name,word)?50:30):15;
            else if(wcsstr(terms,word))item.score+=8;
            else return;
        }
    }
    int i=palette.count++;
    while(i>0&&palette.rows[i-1].score<item.score){palette.rows[i]=palette.rows[i-1];i--;}
    palette.rows[i]=item;
}
static void commandList(LPCWSTR text){
    SearchQuery query={0};
    StringCchCopyNW(query.text,ARRAYSIZE(query.text),text,90);searchFold(query.text);
    for(WCHAR *p=query.text;*p&&query.n<46;){
        if(*p==L' '){p++;continue;}
        query.words[query.n++]=p;
        while(*p&&*p!=L' ')p++;
        if(*p)*p++=0;
    }
    palette.selected=palette.offset=palette.count=0;
    LPCWSTR path=palette.last[0]?PathFindFileNameW(palette.last):commandWord(CW_LAST);
    LPCWSTR delivery=deliveryLabel(&cfg);
    if(!palette.more){
        offerCommand(&query,SY_REGION,commandWord(CW_CAPTURE),delivery,roles[4].key,L"screenshot capture area screen снимок скриншот область");
        offerCommand(&query,SY_WINDOW,T(15),delivery,roles[26].key,L"screenshot window окно");
        offerCommand(&query,SY_MONITOR,T(14),delivery,roles[25].key,L"screenshot display monitor экран");
        offerCommand(&query,SY_REPEAT,captureLabel(SY_REPEAT),delivery,roles[29].key,L"last repeat повтор захват");
        offerCommand(&query,MORE_CAPTURE,commandWord(CW_MORE),T(58),roles[16].key,L"more modes");
        offerCommand(&query,SY_VIDEO,commandWord(CW_RECORD),L"MP4",roles[2].key,L"record movie видео запись mp4");
        offerCommand(&query,SY_GIF,commandWord(CW_VIDEO),L"GIF",roles[27].key,L"record animation gif анимация");
        offerCommand(&query,ANNOTATE_REGION,workspaceWord(WS_EDIT),workspaceWord(WS_AREAEDIT),roles[43].key,L"markup annotate edit draw разметка области");
        offerCommand(&query,QR_REGION,menuTitle(getItem(QR_REGION)),L"QR",L"utility/qr",L"qr qrcode scan сканировать код область");
        offerCommand(&query,OCR_REGION,menuTitle(getItem(OCR_REGION)),L"OCR",L"sharey/copy-text",L"text ocr area распознать текст");
        offerCommand(&query,SY_PICKER,T(18),L"HEX · RGB · HSL",roles[3].key,L"eyedropper hex colour color пипетка");
        offerCommand(&query,LAST_OPEN,commandWord(CW_OPEN),path,roles[30].key,L"last open последний");
        offerCommand(&query,LAST_EDIT,workspaceWord(WS_FILEEDIT),path,roles[43].key,L"last image edit markup последний разметка редактировать");
        offerCommand(&query,LAST_REVEAL,commandWord(CW_REVEAL),path,roles[11].key,L"reveal explorer last последний");
        offerCommand(&query,SY_OCR,captureLabel(SY_OCR),path,L"sharey/copy-text",L"OCR text last последний текст");
        offerCommand(&query,OPEN_PROJECT,menuTitle(getItem(OPEN_PROJECT)),L".sharey",roles[44].key,L"edit project разметка проект");
        offerCommand(&query,104,T(60),cfg.folder,roles[11].key,L"folder files папка");
        offerCommand(&query,COMMAND_THEME,commandWord(ui.edit.side==1?CW_DARK:CW_LIGHT),pages[9],roles[10].key,L"theme dark light тема светлая темная");
        for(int i=0;i<3;i++)offerCommand(&query,SCENARIO+i,scenarioWord(SC_CHAT+i),scenarioWord(SC_CHAT_INFO+i),
            roles[i==2?2:i==1?45:31].key,i==0?L"preset chat bug чат баг":i==1?L"preset docs png документ":L"preset demo video демонстрация");
    }
    if(palette.more||query.n){
        const int cmds[]={SHOT_DELAY,CHOOSE_MONITOR,MULTI_REGION,SCROLL_REGION,WINDOW_REGION,WINDOW_DENSE,115,116};
        const LPCWSTR tags[]={L"delay timer таймер задержка",L"monitor display",L"multi",L"scroll",L"window",L"hidpi",L"pdf",L"browser"};
        for(int i=0;i<(int)ARRAYSIZE(cmds);i++)offerCommand(&query,cmds[i],menuTitle(getItem(cmds[i])),T(58),roles[1].key,tags[i]);
    }else offerCommand(&query,115,menuTitle(getItem(115)),L"PDF",roles[30].key,L"pdf");
    if(palette.more)return;
    for(int i=0;i<=RECORD_PAGE;i++){
        if(i==11)continue;
        LPCWSTR icon=railIcon(workspacePage(i)?101+i-CAPTURE_PAGE:PAGE+railPage(i));
        offerCommand(&query,PAGE+i,pages[i],commandWord(CW_PAGE),icon?icon:roles[22].key,NULL);
    }
    if(!query.n)return;
    // Reuse the localised settings index without disturbing the current Ctrl+F page.
    SearchResults prev=searchPage;searchCollect(text);
    for(int k=0;k<searchPage.n&&palette.count<COMMAND_LIMIT;k++){
        SearchHit h=searchPage.hits[k];
        if(!h.id||isScenario(h.id))continue;
        LPCWSTR icon=railIcon(PAGE+railPage(h.page));
        palette.rows[palette.count++]=(WindowCommand){.destination=h,.name=h.label,
            .detail=pages[h.page],.icon=icon?icon:roles[22].key};
    }
    searchPage=prev;
}
static void dismissCommands(BOOL restore){
    if(!palette.w||palette.leaving)return;
    palette.leaving=TRUE;
    HWND focus=palette.back;
    DestroyWindow(palette.w);
    if(restore&&!testing&&mainWnd&&IsWindow(mainWnd)){
        SetActiveWindow(mainWnd);
        SetFocus(IsWindow(focus)&&IsChild(mainWnd,focus)&&IsWindowVisible(focus)?focus:mainWnd);
    }
}
static void runLastAction(int id,LPCWSTR path){
    WCHAR file[MAX_PATH];
    if(!path||!*path||alKind(path)!=1||!alSafeFile(path)||FAILED(StringCchCopyW(file,MAX_PATH,path))){
        if(!testing)feedback(noticeWord(NT_NOFILE),NULL,5,TRUE);
        workspaceUpdate();return;
    }
    if(testing){rawActions++;return;}
    if(id==LAST_EDIT){
        if(!editFlatImage(file))feedback(T(207),NULL,5,TRUE);
    }else if(id==SY_OCR)startFileOcr(trayWnd,file);
    else alOpenPath(file,id==LAST_REVEAL);
}
static void commandDispatch(int id){
    if(!mainWnd||commandBlocked(id)||!saveChanged())return;
    if(id>=PAGE&&id<=PAGE+RECORD_PAGE){changePage(id-PAGE);return;}
    if(isScenario(id)){scenarioApply(mainWnd,id-SCENARIO);return;}
    if(id==COMMAND_THEME){action(mainWnd,MODEBTN+(ui.edit.side==1?2:1));return;}
    if(id==LAST_OPEN||id==LAST_REVEAL||id==LAST_EDIT||id==SY_OCR){
        runLastAction(id,palette.last);return;
    }
    runWorkspaceAction(id);
}
static void commandChoose(void){
    if(palette.composing||palette.selected<0||palette.selected>=palette.count)return;
    WindowCommand c=palette.rows[palette.selected];
    if(c.disabled||commandBlocked(c.command)){MessageBeep(MB_OK);return;}
    if(c.command==MORE_CAPTURE){
        palette.more=TRUE;SetWindowTextW(palette.w,commandWord(CW_MORE));SetWindowTextW(palette.edit,L"");commandList(L"");RedrawWindow(palette.w,NULL,NULL,RDW_ALLCHILDREN|RDW_INVALIDATE);return;
    }
    dismissCommands(TRUE);
    if(c.command)commandDispatch(c.command);
    else if(mainWnd&&saveChanged())showSearchHit(mainWnd,c.destination);
}
static void commandMove(int pos){
    palette.selected=max(0,min(pos,palette.count-1));
    if(palette.selected<palette.offset)palette.offset=palette.selected;
    if(palette.selected>=palette.offset+COMMAND_ROWS)palette.offset=palette.selected-COMMAND_ROWS+1;
    if(palette.w)InvalidateRect(palette.w,NULL,FALSE);
}
static void paintCommands(HDC dc){
    int width=palette.width,n=COMMAND_TOP+COMMAND_ROWS*COMMAND_ROW;
    box(dc,0,0,width,n+43,10,ui.bg,ui.edge);
    buttonBox(dc,12,10,width-24,44,8,ui.fill,ui.activePage,FALSE);
    textAt(dc,22,10,22,44,L"\xE721",ui.symbol,ui.ink,DT_CENTER);
    textAt(dc,width-81,10,57,44,L"Ctrl+K",ui.small,ui.dim,DT_RIGHT);
    if(!palette.count)textAt(dc,20,COMMAND_TOP+36,width-40,56,commandWord(CW_EMPTY),ui.heading,ui.dim,DT_CENTER);
    for(int k=0;k<COMMAND_ROWS&&palette.offset+k<palette.count;k++){
        WindowCommand *c=palette.rows+palette.offset+k;int y=COMMAND_TOP+k*COMMAND_ROW;
        BOOL sel=palette.offset+k==palette.selected;
        if(sel){
            COLORREF fill=mix(ui.bg,ui.accent,13);
            box(dc,10,y,width-20,COMMAND_ROW-2,7,fill,ui.contrast?ui.activePage:fill);
            drawRect(dc,10,y+10,3,COMMAND_ROW-22,ui.activePage);
        }
        COLORREF ink=c->disabled?ui.dim:sel?ui.activePage:ui.ink;
        if(!c->icon||!utilityIcon(dc,c->icon,u(25),u(y+14),u(18),ink))
            textAt(dc,22,y,24,COMMAND_ROW,L"\xE76C",ui.symbol,ink,DT_CENTER);
        int right=c->key[0]?min(207,alLabelWidth(dc,ui.number,c->key)+14):0;
        textAt(dc,56,y+3,width-86-right,22,c->name,ui.body,c->disabled?ui.dim:ui.fg,0);
        textAt(dc,56,y+24,width-86-right,20,c->detail?c->detail:L"",ui.small,c->disabled?ui.activePage:ui.dim,0);
        if(right)textAt(dc,width-right-22,y,right,COMMAND_ROW,c->key,ui.number,ui.dim,DT_RIGHT);
    }
    drawRect(dc,18,n+2,width-36,1,ui.line);
    textAt(dc,20,n+3,width-126,38,commandWord(CW_HELP),ui.small,ui.dim,0);
    WCHAR number[32];StringCchPrintfW(number,32,L"%d / %d",palette.count?palette.selected+1:0,palette.count);
    textAt(dc,width-105,n+3,82,38,number,ui.number,ui.dim,DT_RIGHT);
}
static LRESULT CALLBACK commandEdit(HWND w,UINT m,WPARAM a,LPARAM b,UINT_PTR id,DWORD_PTR ref){
    (void)id;(void)ref;
    if(m==WM_IME_STARTCOMPOSITION)palette.composing=TRUE;
    if(m==WM_IME_ENDCOMPOSITION)palette.composing=FALSE;
    if(m==WM_MOUSEWHEEL){commandMove(palette.selected+(GET_WHEEL_DELTA_WPARAM(a)<0?3:-3));return 0;}
    if((m==WM_PAINT||m==WM_PRINT)&&!GetWindowTextLengthW(w)&&!palette.composing){
        LRESULT result=DefSubclassProc(w,m,a,b);
        HDC d=m==WM_PRINT?(HDC)a:GetDC(w);
        if(d){
            int saved=SaveDC(d);RECT r;GetClientRect(w,&r);
            textAt(d,4,0,logical(r.right)-8,logical(r.bottom),commandWord(palette.more?CW_MORE:CW_TITLE),ui.body,ui.dim,0);
            RestoreDC(d,saved);if(m==WM_PAINT)ReleaseDC(w,d);
        }
        return result;
    }
    if(m==WM_CHAR&&!palette.composing&&(a==VK_RETURN||a==VK_ESCAPE||a==VK_TAB||(a==VK_BACK&&!GetWindowTextLengthW(w))))return 0;
    if(m==WM_KEYDOWN&&!palette.composing){
        if(a==VK_ESCAPE||(a=='K'&&GetKeyState(VK_CONTROL)<0)){dismissCommands(TRUE);return 0;}
        if(a==VK_RETURN){if(!(b&(1L<<30)))commandChoose();return 0;}
        if(a==VK_UP||a==VK_DOWN||a==VK_NEXT||a==VK_PRIOR||a==VK_TAB){
            int delta=a==VK_UP?-1:a==VK_PRIOR?-COMMAND_ROWS:a==VK_NEXT?COMMAND_ROWS:
                a==VK_TAB&&GetKeyState(VK_SHIFT)<0?-1:1;
            commandMove(palette.selected+delta);return 0;
        }
        if(a=='A'&&GetKeyState(VK_CONTROL)<0){SendMessageW(w,EM_SETSEL,0,-1);return 0;}
        if(a==VK_BACK&&palette.more&&!GetWindowTextLengthW(w)){
            palette.more=FALSE;SetWindowTextW(palette.w,commandWord(CW_TITLE));commandList(L"");commandMove(0);InvalidateRect(w,NULL,FALSE);return 0;
        }
    }
    return DefSubclassProc(w,m,a,b);
}
static LRESULT CALLBACK commandProc(HWND w,UINT m,WPARAM a,LPARAM b){
    switch(m){
    case WM_NCDESTROY:if(palette.w==w){palette.w=palette.edit=NULL;palette.leaving=FALSE;}break;
    case WM_ERASEBKGND:return 1;
    case WM_ACTIVATE:
        if(LOWORD(a)==WA_INACTIVE&&w==palette.w&&!palette.leaving)PostMessageW(w,WM_CLOSE,0,0);
        break;
    case WM_CLOSE:dismissCommands(FALSE);return 0;
    case WM_DPICHANGED:dismissCommands(TRUE);return 0;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:
        SetTextColor((HDC)a,ui.fg);SetBkColor((HDC)a,ui.fill);return (LRESULT)ui.field;
    case WM_COMMAND:
        if(HIWORD(a)==EN_CHANGE&&palette.edit){
            WCHAR query[91];GetWindowTextW(palette.edit,query,ARRAYSIZE(query));
            commandList(query);InvalidateRect(w,NULL,FALSE);
        }
        return 0;
    case WM_MOUSEWHEEL:commandMove(palette.selected+(GET_WHEEL_DELTA_WPARAM(a)<0?3:-3));return 0;
    case WM_MOUSEMOVE:case WM_LBUTTONUP:{
        int y=logical(GET_Y_LPARAM(b))-COMMAND_TOP,k=y/COMMAND_ROW;
        if(y>=0&&k<COMMAND_ROWS&&palette.offset+k<palette.count){
            if(palette.selected!=palette.offset+k)commandMove(palette.offset+k);
            if(m==WM_LBUTTONUP)commandChoose();
        }else if(m==WM_LBUTTONUP)SetFocus(palette.edit);
        return 0;
    }
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC d=BeginPaint(w,&ps);RECT r;GetClientRect(w,&r);
        PaintBuffer pb={0};HDC target=beginBuffer(&pb,d,r);
        paintCommands(target);endBuffer(&pb,d,r);EndPaint(w,&ps);return 0;
    }
    }
    return DefWindowProcW(w,m,a,b);
}
static void openCommands(BOOL more){
    if(!mainWnd||!ui.ready||ui.busy||ui.committing||palette.w)return;
    WNDCLASSW wc={.hInstance=inst,.lpfnWndProc=commandProc,.lpszClassName=L"ShareY_Commands",.hCursor=LoadCursorW(NULL,IDC_ARROW)};
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
    palette.back=GetFocus();palette.more=more;palette.composing=FALSE;
    palette.last[0]=0;if(!ocrSource(palette.last))palette.last[0]=0;
    palette.width=min(ui.cw-44,634);commandList(L"");
    int width=u(palette.width),height=u(COMMAND_TOP+COMMAND_ROW*COMMAND_ROWS+43);
    RECT r;GetWindowRect(mainWnd,&r);
    MONITORINFO mi={.cbSize=sizeof(mi)};
    if(!GetMonitorInfoW(MonitorFromWindow(mainWnd,MONITOR_DEFAULTTONEAREST),&mi))return;
    int x=max(mi.rcWork.left,min((r.right+r.left-width)/2,mi.rcWork.right-width));
    int y=max(mi.rcWork.top,min(r.top+(r.bottom-r.top-height)/3,mi.rcWork.bottom-height));
    HWND w=palette.w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_CONTROLPARENT,wc.lpszClassName,commandWord(CW_TITLE),
        WS_POPUP|WS_CLIPCHILDREN,x,y,width,height,mainWnd,NULL,inst,NULL);
    if(!w)return;
    palette.edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,
        u(52),u(21),u(palette.width-139),u(23),w,(HMENU)(INT_PTR)1,inst,NULL);
    if(!palette.edit||!SetWindowSubclass(palette.edit,commandEdit,1,0)){dismissCommands(TRUE);return;}
    SendMessageW(palette.edit,WM_SETFONT,(WPARAM)ui.body,FALSE);
    SendMessageW(palette.edit,EM_SETLIMITTEXT,90,0);
    SetWindowTextW(w,commandWord(more?CW_MORE:CW_TITLE));
    DWORD contour=2;DwmSetWindowAttribute(w,33,&contour,sizeof(contour));
    SetWindowDisplayAffinity(w,WDA_EXCLUDEFROMCAPTURE);
    if(!testing){ShowWindow(w,SW_SHOW);SetActiveWindow(w);SetFocus(palette.edit);}
}
