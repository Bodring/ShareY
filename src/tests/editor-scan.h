#pragma once
// Exercise both ends of the local IPC contract. The worker is real, the
// desktop, clipboard, user input, HWND target and documents are all fixtures.
static void drawCode(const char *const *matrix,int size,int left,int top){
    CHECK(left+size*6<W&&top+size*6<H);
    for(int y=0;y<size*6;y++)for(int x=0;x<size*6;x++)
        source[(y+top)*W+x+left]=matrix[y/6][x/6]=='#'?0xff000000:0xffffffff;
}
static void finishScan(HWND w,BOOL permitTestCopy){
    CHECK(scan.job.process&&WaitForSingleObject(scan.job.process,15000)==WAIT_OBJECT_0);
    testing=!permitTestCopy;
    CHECK(scanMessage(w,WM_TIMER,SCAN_TIMER,0));testing=TRUE;
}
static void verifyBoard(HWND w,LPCWSTR text){
    CHECK(OpenClipboard(w));HGLOBAL saved=GetClipboardData(CF_UNICODETEXT);
    CHECK(saved&&!wcscmp(text,GlobalLock(saved)));GlobalUnlock(saved);CloseClipboard();
}
static void editorScanChecks(void){
    scene();Session old=fixture;Settings settings=cfg;
    unsigned lang=currentLanguage;currentLanguage=0;cfg.v[THEME]=10;cfg.v[MODE]=2;
    HWND w=shot.early=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,1,1,HWND_MESSAGE,NULL,inst,NULL);
    CHECK(w);fixture.cmd=SY_REGION;fixture.phase=DRAGGING;fixture.afterOptions=0;
    CHECK(scanWeb(L"HTTPS://example.org/a%20b?x=1#c")&&scanWeb(L"http://one.example:8080"));
    LPCWSTR invalid[]={L"",L"sample",L"javascript:void(0)",L"file:///x",L"https:foo",L"http://",
        L"//example.org",L"https://test.org/path x",L"https://a@ex.org",L"http://a..b",L"http://xx.org:70000/",
        L"http://ex.org/\\a",L"https://www.example.org/%A",L"https://a.b:555xx",L"http://foo.bar\n"};
    for(unsigned i=0;i<ARRAYSIZE(invalid);i++)CHECK(!scanWeb(invalid[i]));
    CHECK(makeScratch(&other,lb.desktop,NULL));memcpy(other.c.pixels,source,sizeof(source));
    for(int i=0;i<W*H;i++)source[i]=0xffffffff;
    drawCode(qrTest0,ARRAYSIZE(qrTest0),34,78);drawCode(qrTest1,ARRAYSIZE(qrTest1),427,72);
    shot.start=(POINT){20,40};shot.last=(POINT){696,360};shot.down=shot.review=TRUE;
    shot.monitor=lb.desktop;shot.tagScale=100;ed.scale=150;ed.zoom=2;
    modifiers=MOD_CONTROL|MOD_SHIFT;
    CHECK(editorBarKey(w,WM_KEYDOWN,'Q',0));modifiers=0;
    CHECK(scan.kind==SCAN_QR&&scan.job.process&&!ed.n);
    HANDLE first=scan.job.process;scanStart(w,SCAN_REDACT);CHECK(scan.job.process==first);
    finishScan(w,TRUE);CHECK(scan.count==2&&!board.sequence&&scan.ready);
    if(!scan.link)scanAction(w,SCN_NEXT);
    CHECK(scan.link&&!IsRectEmpty(&scan.button[SCN_LINK]));
    CHECK(makeScratch(&result,lb.desktop,NULL));memcpy(result.c.pixels,source,sizeof(source));
    scanPaint(result.c.dc);GdiFlush();previewPixels(764,result.c.pixels,W,scan.box);
    CHECK(scanMessage(w,WM_KEYDOWN,VK_LEFT,0)&&!scan.link&&IsRectEmpty(&scan.button[SCN_LINK]));
    testing=FALSE;CHECK(scanMessage(w,WM_KEYDOWN,VK_RETURN,0));testing=TRUE;
    LPCWSTR example=L"Привет, ShareY!\nLine 2 🙂";
    verifyBoard(w,example);scanAction(w,SCN_CLOSE);CHECK(!scan.kind);
    shot.last.x=328;fixture.afterOptions=AF_WINDOW_AREA;
    board.replaceBeforeLock=TRUE;scanStart(w,SCAN_QR);finishScan(w,TRUE);
    CHECK(scan.count==1&&scan.message==scanWord(SW_CLIP));verifyBoard(w,example);scanDismiss(w,FALSE);
    scanStart(w,SCAN_QR);board.sequence++;finishScan(w,TRUE);
    CHECK(scan.message==scanWord(SW_CHANGED));scanDismiss(w,FALSE);
    scanStart(w,SCAN_QR);finishScan(w,TRUE);
    CHECK(scan.message==scanWord(SW_QR_DONE)&&!scan.link&&scan.count==1);verifyBoard(w,example);scanDismiss(w,FALSE);
    fixture.afterOptions=0;
    shot.scanQr=TRUE;dragDoneMode(FALSE);CHECK(scan.kind==SCAN_QR&&fixture.phase==DRAGGING&&!fixture.output&&!fixture.file[0]);
    finishScan(w,TRUE);CHECK(scan.count==1&&!fixture.output&&fixture.phase==DRAGGING&&!fixture.file[0]);shot.scanQr=FALSE;scanDismiss(w,FALSE);
    DWORD before=board.sequence;
    scanStart(w,SCAN_QR);CHECK(scanMessage(w,WM_KEYDOWN,VK_ESCAPE,0)&&!scan.kind&&!scan.job.process);
    CHECK(board.sequence==before);
    scanStart(w,SCAN_QR);shot.start.x++;finishScan(w,TRUE);CHECK(!scan.kind&&board.sequence==before);shot.start.x--;
    shot.start.y=360;shot.last.y=459;scanStart(w,SCAN_QR);finishScan(w,TRUE);
    CHECK(!scan.count&&scan.message==scanWord(SW_QR_NONE)&&board.sequence==before);scanDismiss(w,FALSE);
    shot.start=(POINT){20,40};shot.last.y=360;
    ScanReply *reply=calloc(1,sizeof(*reply));CHECK(reply);
    reply->count=2;reply->masks[0]=(RECT){115,120,128,134};reply->masks[1]=(RECT){9,9,58,32};
    RECT area=selectionRect();
    CHECK(scanMasks(w,area,reply)==SCAN_DONE&&ed.n==2&&ed.cursor==1&&ed.pick.count==2);
    CHECK(ed.list[0].a.x==135&&ed.list[0].a.y==160&&ed.list[0].style.fillAlpha==255);
    DWORD *out=pixels();
    for(int y=160;y<174;y++)for(int x=135;x<148;x++)CHECK(out[y*W+x]==0xff000000);
    CHECK(!codeVisible(area,(RECT){38,18,245,260},NULL));
    scanStart(w,SCAN_QR);finishScan(w,TRUE);
    CHECK(!scan.count&&scan.message==scanWord(SW_MASKED)&&board.sequence==before);scanDismiss(w,FALSE);
    undoMark(w,FALSE);CHECK(!ed.n&&!memcmp(source,pixels(),sizeof(source)));
    undoMark(w,TRUE);CHECK(ed.n==2&&pixels()[160*W+135]==0xff000000);
    reply->count=0;CHECK(scanMasks(w,area,reply)==SCAN_NONE&&ed.cursor==1);
    reply->count=SCAN_MASKS;CHECK(scanMasks(w,area,reply)==SCAN_MANY&&ed.n==2);
    reply->count=1;reply->masks[0].left=-1;CHECK(scanMasks(w,area,reply)==SCAN_FAILED&&ed.n==2);free(reply);
    undoMark(w,FALSE);
    projectView=lb.desktop;shot.down=shot.review=FALSE;
    source[160*W+135]=0x00070809;
    scanStart(w,SCAN_QR);finishScan(w,TRUE);
    CHECK(scan.count==1&&scan.link&&scan.message==scanWord(SW_PICK)&&board.sequence==before);
    scanDismiss(w,FALSE);SetRectEmpty(&projectView);
    currentLanguage=1;
    // Actual Windows OCR. Test a crop at a nonzero origin and repeat the
    // recognition on the flattened result, with scaling and zoom enabled.
    GdiFlush();for(int i=0;i<W*H;i++)result.c.pixels[i]=0xffffffff;
    HFONT font=CreateFontW(-47,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Arial");
    HFONT saved=SelectObject(result.c.dc,font);
    SetBkMode(result.c.dc,TRANSPARENT);SetTextColor(result.c.dc,0);
    LPCWSTR phrase=L"Password: Example42";
    TextOutW(result.c.dc,110,165,phrase,lstrlenW(phrase));GdiFlush();
    for(int i=0;i<W*H;i++)source[i]=result.c.pixels[i]|0xff000000;
    SelectObject(result.c.dc,saved);DeleteObject(font);
    shot.start=(POINT){87,110};shot.last=(POINT){715,310};shot.review=shot.down=TRUE;
    fixture.cmd=SY_REGION;ed.scale=150;ed.zoom=2;ed.kind=1;fixture.afterOptions=0;
    modifiers=MOD_CONTROL|MOD_SHIFT;
    CHECK(editorBarKey(w,WM_KEYDOWN,'B',0));modifiers=0;CHECK(scan.kind==SCAN_REDACT);
    finishScan(w,TRUE);
    CHECK(!scan.kind&&ed.n>=1&&ed.cursor==1&&board.sequence==before);
    CHECK(pixels()[190*W+425]==0xff000000);
    int marks=ed.n;
    scanStart(w,SCAN_TEXT);finishScan(w,TRUE);
    CHECK(ed.n==marks&&ed.cursor==1&&board.sequence!=before);
    HGLOBAL data=GetClipboardData(CF_UNICODETEXT);CHECK(data);
    LPCWSTR text=GlobalLock(data);CHECK(text&&wcsstr(text,L"Password")&&!wcsstr(text,L"Example42"));
    GlobalUnlock(data);
    scanStart(w,SCAN_REDACT);finishScan(w,TRUE);CHECK(ed.cursor==1&&ed.n==marks);
    undoMark(w,FALSE);CHECK(!ed.n&&ed.cursor==0);
    CHECK(OpenClipboard(w)&&EmptyClipboard()&&CloseClipboard());
    puts("Ctrl+Shift+B actual Windows OCR on offset crop at 150%, no secret in OCR after masking, zero matches and one undo OK");
    memcpy(source,other.c.pixels,sizeof(source));shot.early=NULL;DestroyWindow(w);
    currentLanguage=lang;cfg=settings;fixture=old;studioEnd();
    puts("QR worker IPC, area/window/document, Unicode, masking, transparency, duplicate dispatch, clipboard races, cancel, stale results, source coordinates and grouped undo OK");
}
