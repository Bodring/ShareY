#pragma once
// From the project's 240 x 160 fixture, verify PNG headers on disk, including
// the popup hit targets, keyboard selection and lower bound at one pixel.
static void verifyPngSize(LPCWSTR path,int width,int height){
    unsigned char h[24];
    FILE *stream=_wfopen(path,L"rb");CHECK(stream);
    CHECK(fread(h,1,sizeof(h),stream)==sizeof(h));fclose(stream);
    CHECK(!memcmp(h,"\x89PNG\r\n\x1a\n",8)&&!memcmp(h+12,"IHDR",4));
    CHECK(!h[16]&&!h[17]&&h[18]*256+h[19]==width);
    CHECK(!h[20]&&!h[21]&&h[22]*256+h[23]==height);
}
static void checkProjectAlpha(void){
    ProjectWrite save=(ProjectWrite)GetProcAddress(ed.projectDLL,"projectWritePng");
    CHECK(save);
    DWORD rgba[]={0x00112233,0x40123456,0x80ffbb77,0xffaa7733,0x01ff0101,0x7fa93110,0xfe654321,0x00ffffff};
    ProjectFrame frame={.width=4,.height=2,.pixels=rgba},loaded={0};
    CHECK(save(L"alpha.sharey",&frame)&&ed.loadFile(L"alpha.sharey",&loaded));
    CHECK(loaded.width==4&&loaded.height==2&&!memcmp(rgba,loaded.pixels,sizeof(rgba)));
    ed.closeFile(&loaded);
    CHECK(ed.saveFile(L"screen.sharey",&frame)&&ed.loadFile(L"screen.sharey",&loaded));
    for(unsigned i=0;i<ARRAYSIZE(rgba);i++)CHECK(loaded.pixels[i]==(rgba[i]|0xff000000));
    ed.closeFile(&loaded);
    puts("PNG project preserves all 8 BGRA samples; raw desktop pixels stay opaque");
}
static void checkPngScale(void){
    checkProjectAlpha();
    CHECK(viewScale()==3&&currentPercent()==100&&scaleCount()==9);
    scaleOpen(NULL);CHECK(scaleVisible());
    for(int i=0;i<scaleCount();i++){
        RECT r=zoomPick.key[i];POINT cell={(r.left+r.right)/2,(r.top+r.bottom)/2};
        CHECK(!IsRectEmpty(&r)&&PtInRect(&zoomPick.box,cell)&&scaleHit(cell)==i+1);
    }
    CHECK(scaleKey(NULL,WM_KEYDOWN,VK_LEFT,0));
    CHECK(scaleKey(NULL,WM_KEYDOWN,VK_RETURN,0)&&currentPercent()==75);
    CHECK(exportDocument(L"small-75.png"));verifyPngSize(L"small-75.png",180,120);
    scaleOpen(NULL);CHECK(scaleVisible());
    RECT r=zoomPick.key[1];POINT pt={(r.left+r.right)/2,(r.top+r.bottom)/2};
    CHECK(scaleMouse(NULL,WM_LBUTTONDOWN,pt)&&scaleMouse(NULL,WM_LBUTTONUP,pt)&&currentPercent()==50);
    CHECK(exportDocument(L"small-50.png"));verifyPngSize(L"small-50.png",120,80);
    WCHAR summary[220];editorResult(summary);CHECK(wcsstr(summary,L"120 × 80"));
    scaleChoose(NULL,scaleStep(50,FALSE));CHECK(currentPercent()==25&&scaleStep(25,FALSE)==25);
    CHECK(exportDocument(L"small-25.png"));verifyPngSize(L"small-25.png",60,40);
    scaleChoose(NULL,24);CHECK(currentPercent()==25);
    DWORD pixel=0xff345678;
    CHECK(outputEdge(1,25)==1&&ed.exportFile(L"one.png",&pixel,1,1,25));
    verifyPngSize(L"one.png",1,1);
    CHECK(!ed.exportFile(L"no.png",&pixel,1,1,24));
    scaleChoose(NULL,100);
    CHECK(viewScale()==3&&currentPercent()==100&&!unsavedMarkup());
    puts("S20-24: 240x160 project at 300% view, verified PNG IHDR at 25/50/75%, one-pixel minimum, 9 hit targets, keyboard, unchanged document OK");
}
