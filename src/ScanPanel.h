#pragma once
// Accept only printable ASCII HTTP(S) links with an unambiguous host. Other
// payloads remain copyable as plain text, including internationalized URLs.
static BOOL scanHex(WCHAR c){
    return (c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F');
}
static BOOL scanWeb(LPCWSTR s){
    if(!s||wcslen(s)>2048)return FALSE;
    LPCWSTR p=!_wcsnicmp(s,L"https://",8)?s+8:!_wcsnicmp(s,L"http://",7)?s+7:NULL;
    if(!p)return FALSE;
    LPCWSTR start=p;
    int dots=0,token=0;
    for(;*p&&!wcschr(L":/?#",*p);p++){
        WCHAR c=*p;
        if(c=='.'){
            if(!token||p[-1]=='-')return FALSE;
            dots++;token=0;
        }else if((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||(c=='-'&&token)){
            if(++token>63)return FALSE;
        }else return FALSE;
    }
    if(!dots||!token||p[-1]=='-'||p-start>253)return FALSE;
    if(*p==':'){
        int port=0;p++;
        while(*p>='0'&&*p<='9'){
            port=port*10+*p++-'0';if(port>65535)return FALSE;
        }
        if(!port||(*p&&!wcschr(L"/?#",*p)))return FALSE;
    }
    for(;*p;p++){
        if(*p<=32||*p>126||wcschr(L"\"\\<>^{}|",*p))return FALSE;
        if(*p=='%'&&(!scanHex(p[1])||!scanHex(p[2])))return FALSE;
    }
    return TRUE;
}
static LPCWSTR scanCode(void){return scan.count?scan.reply->codes[scan.index].text:L"";}
static void scanLayout(HWND w){
    RECT before=scan.box;
    EditorBand band={0};editorBounds(&band);
    RECT r=band.bounds;
    int width=min(r.right-r.left-ebDip(16),ebDip(scan.count?484:414));
    int height=min(r.bottom-r.top-ebDip(16),ebDip(scan.count?181:108));
    int left=(r.left+r.right-width)/2,top=(r.top+r.bottom-height)/2;
    scan.box=(RECT){left,top,left+width,top+height};
    scan.link=scan.ready&&scanWeb(scanCode());
    ZeroMemory(scan.button,sizeof(scan.button));
    int inner=width-ebDip(30),x=left+ebDip(15),y=top+height-ebDip(50);
    int close=scan.ready?ebDip(84):ebDip(62);
    close=min(close,inner/2);
    scan.button[SCN_CLOSE]=(RECT){x+inner-close,y,x+inner,y+ebDip(34)};
    if(scan.count){
        int space=inner-close-ebDip(7),first=scan.link?space*45/100:space;
        scan.button[SCN_COPY]=(RECT){x,y,x+first,y+ebDip(34)};
        if(scan.link)scan.button[SCN_LINK]=(RECT){x+first+ebDip(7),y,x+space,y+ebDip(34)};
    }
    if(scan.count>1){
        int a=top+ebDip(9),end=x+inner;
        scan.button[SCN_PREV]=(RECT){end-ebDip(73),a,end-ebDip(40),a+ebDip(30)};
        scan.button[SCN_NEXT]=(RECT){end-ebDip(33),a,end,a+ebDip(30)};
    }
    scan.hot=scan.down=scan.focus=0;
    barRedraw(w,before);barRedraw(w,scan.box);
}
static int scanHit(POINT p){
    for(int i=1;i<SCN_BUTTONS;i++)if(PtInRect(&scan.button[i],p))return i;
    return 0;
}
static void scanSnippet(WCHAR out[260],LPCWSTR value){
    int j=0;BOOL space=FALSE;
    for(;*value&&j<256;value++){
        WCHAR ch=*value;
        if(ch<=32||ch==0x7f||ch==0x2028||ch==0x2029||
            (ch>=0x202a&&ch<=0x202e)||(ch>=0x2066&&ch<=0x2069)){
            space=j>0;continue;
        }
        if(space){space=FALSE;out[j++]=' ';}
        out[j++]=ch;
    }
    if(j&&out[j-1]>=0xd800&&out[j-1]<=0xdbff)j--;
    if(*value)out[j++]=0x2026;
    out[j]=0;
}
static void scanPaint(HDC dc){
    if(!scan.kind||!RectVisible(dc,&scan.box))return;
    int saved=SaveDC(dc);RECT box=scan.box;
    IntersectClipRect(dc,box.left,box.top,box.right,box.bottom);
    COLORREF bg=ebSurface(),fg=shot.ink,accent=readableAccent(shot.accent,bg);
    barBox(dc,box,ebDip(13),bg,mix(bg,fg,28));
    RECT title={box.left+ebDip(16),box.top+ebDip(10),box.right-ebDip(scan.count>1?96:16),box.top+ebDip(39)};
    WCHAR label[96];
    LPCWSTR word=scan.kind==SCAN_QR?editorBarWord(EH_QR):scan.kind==SCAN_REDACT?editorBarWord(EH_PRIVACY):editorBarWord(EH_TEXT);
    if(scan.count>1)StringCchPrintfW(label,96,L"%s    %u / %d",word,scan.index+1,scan.count);
    else StringCchCopyW(label,96,word);
    ebText(dc,title,label,fg,footer.heading,0);
    RECT status={title.left,box.bottom-ebDip(84),box.right-ebDip(13),box.bottom-ebDip(55)};
    if(scan.count){
        WCHAR snippet[260];scanSnippet(snippet,scanCode());
        RECT area={title.left,title.bottom+ebDip(5),status.right,status.top-ebDip(2)};
        HGDIOBJ old=SelectObject(dc,footer.body);SetTextColor(dc,fg);SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,snippet,-1,&area,DT_WORDBREAK|DT_NOPREFIX|DT_END_ELLIPSIS|DT_EDITCONTROL);
        SelectObject(dc,old);
    }else{
        status.top=title.bottom;status.bottom=scan.button[SCN_CLOSE].bottom;
        status.right=scan.button[SCN_CLOSE].left-ebDip(6);
    }
    ebText(dc,status,scan.ready?scan.message:scanWord(SW_SCAN),mix(bg,fg,82),footer.body,0);
    LPCWSTR actions[SCN_BUTTONS]={NULL,L"←",L"→",scanWord(SW_COPY),scanWord(SW_OPEN),scan.ready?scanWord(SW_CLOSE):L"Esc"};
    int baseline=0;
    if(scan.count){
        LPCWSTR words[]={actions[SCN_COPY],actions[SCN_CLOSE],actions[SCN_LINK]};
        HGDIOBJ prior=SelectObject(dc,footer.body);
        baseline=captionGroup(dc,ebDip(34),words,scan.link?3:2);
        SelectObject(dc,prior);
    }
    for(int i=1;i<SCN_BUTTONS;i++){
        RECT b=scan.button[i];
        if(IsRectEmpty(&b))continue;
        BOOL active=scan.hot==i||scan.focus==i||i==SCN_COPY;
        COLORREF fill=mix(bg,active?accent:fg,scan.down==i?32:active?17:7);
        barBox(dc,b,ebDip(7),fill,scan.focus==i?accent:fill);
        ebLine(dc,b,actions[i],active?accent:fg,footer.body,DT_CENTER,
               i>=SCN_COPY?baseline:0);
    }
    RestoreDC(dc,saved);
}
static void scanAction(HWND w,int id){
    if(id==SCN_CLOSE){scanDismiss(w,TRUE);return;}
    if(!scan.ready||!scan.count||!id||id>=SCN_BUTTONS||IsRectEmpty(&scan.button[id]))return;
    if(id==SCN_NEXT||id==SCN_PREV){
        scan.index=(scan.index+scan.count+(id==SCN_NEXT?1:-1))%scan.count;
        scan.message=scanWord(SW_PICK);scanLayout(w);return;
    }
    if(id==SCN_COPY)scan.message=scanWord(copyNativeText(w,scanCode())?SW_QR_DONE:SW_CLIP);
    if(id==SCN_LINK&&!testing&&scan.link&&scanWeb(scanCode())){
        WCHAR url[2049];if(FAILED(StringCchCopyW(url,ARRAYSIZE(url),scanCode())))return;
        // This is the only launch site. A successful decode never reaches it.
        ed.modal=TRUE;
        INT_PTR result=(INT_PTR)ShellExecuteW(w,L"open",url,NULL,NULL,SW_SHOWNORMAL);
        ed.modal=FALSE;
        if(result>32){scanDismiss(w,TRUE);return;}
        scan.message=scanWord(SW_LINK_FAIL);
    }
    barRedraw(w,scan.box);
}
