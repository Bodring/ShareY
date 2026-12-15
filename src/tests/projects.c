// Exercise the Win32 document adapter without opening a window or reading the desktop.
#define wWinMain UnusedProjectEntry
#include "../tray.c"
#undef wWinMain
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Line %d failed: %s\n",__LINE__,#x);exit(1);}}while(0)
static Session session;
static void openFixture(LPCWSTR path){
    session=(Session){.cmd=SY_REGION,.tool=4};
    projectView=(RECT){0,0,1024,720};
    shot.ctl=&session;shot.decision=(HANDLE)1;shot.quick=TRUE;
    CHECK(importProject(&session,path));
    shot.haveFrame=TRUE;ed.scale=100;
    beginLaunchBar();shot.mark=selectionMark();
}
static void original(void){
    CHECK(session.width==240&&session.height==160&&ed.n==2);
    Mark *img=ed.list,*text=img+1;
    CHECK(img->tool==13&&img->image&&img->locked&&fabs(img->angle+.4)<1e-10);
    CHECK(img->a.x==30&&img->a.y==70&&img->b.y==125);
    CHECK(text->tool==10&&!wcscmp(text->text,L"Ёж 🐾")&&text->style.outline==RGB(255,0,0));
    CHECK(text->a.x==0&&text->a.y==90&&text->b.y==150);
}
static void truncated(LPCWSTR path){
    BYTE data[100];FILE *fp=_wfopen(path,L"rb");CHECK(fp);
    CHECK(fread(data,1,100,fp)==100);fclose(fp);
    fp=_wfopen(L"broken.sharey",L"wb");CHECK(fp);
    CHECK(fwrite(data,1,100,fp)==100);fclose(fp);
    ProjectFrame bad={0};
    CHECK(!ed.loadFile(L"broken.sharey",&bad)&&!bad.owner);
}
static void nativeProject(void){
    stopEarly();
    projectView=(RECT){0};session=(Session){.cmd=SY_REGION,.width=320,.height=240};
    static DWORD source[320*240];
    for(int i=0;i<320*240;i++)source[i]=0x4499cc;
    shot.ctl=&session;shot.bgra=source;shot.haveFrame=TRUE;shot.decision=(HANDLE)1;
    CHECK(projectModule());
    ed.kind=3;shot.start=(POINT){20,20};shot.last=(POINT){300,220};
    shot.review=shot.down=TRUE;shot.mark=selectionMark();ed.shapeBase=selectionRect();
    POINT path[]={{20,20},{300,20},{240,220},{20,120}};
    for(int i=0;i<4;i++)CHECK(pushPoint(&ed.path,&ed.pathN,&ed.pathCap,path[i]));
    for(int tool=5;tool<=22;tool++){
        Mark *m=ed.list+ed.n++;
        *m=(Mark){.tool=tool,.a={40,45},.b={160,95},.angle=.25,.style=ed.style[tool],.src={65,54}};
        if(tool==9){
            m->points=malloc(sizeof(path));CHECK(m->points);memcpy((void*)m->points,path,sizeof(path));m->count=4;
        }
        if(tool==10||tool==11)m->text=_wcsdup(L"Привет 🐾");
        if(tool==12)m->number=7;
        if(tool==13){
            int w,h;HBITMAP image=CreateBitmap(14,11,1,32,source);
            m->image=ed.bitmap(image,&w,&h);DeleteObject(image);CHECK(m->image);
            ed.images[ed.imageN++]=m->image;
        }
        if(tool==16)m->style.pointer=2;
    }
    CHECK(writeDocument(L"native.sharey"));shot.bgra=NULL;stopEarly();
    openFixture(L"native.sharey");
    CHECK(ed.n==18&&ed.kind==3&&ed.pathN==4&&shot.review&&ed.path[2].y==220);
    CHECK(ed.list[4].count==4&&ed.list[7].number==7&&ed.list[8].image&&ed.list[9].src.y==54);
    CHECK(ed.list[11].style.pointer==2&&ed.doc.pixels[0]==0xff4499cc);
    for(int i=0;i<18;i++)CHECK(ed.list[i].tool==i+5&&ed.list[i].angle==.25);
    CHECK(writeDocument(L"resaved.sharey")&&exportDocument(L"crop.png"));
    CHECK(ed.doc.count==19);
    puts("Native BGRA, 18 annotations, embedded bitmap, lasso, clone, PNG export OK");
}
int wmain(int argc,WCHAR **args){
    testing=TRUE;inst=GetModuleHandleW(NULL);CHECK(argc==2&&paths()&&loadIcons());
    openFixture(args[1]);original();truncated(args[1]);
    CHECK(writeDocument(L"roundtrip.sharey")&&exportDocument(L"original.png"));
    changeView(NULL,3,(POINT){0},0,0);
    Scratch preview={0};CHECK(makeScratch(&preview,projectView,NULL));
    paintView(preview.c.dc,projectView);GdiFlush();CHECK(shot.drawn);
    POINT at=viewPixel((POINT){117,40});
    CHECK((preview.c.pixels[at.y*preview.c.w+at.x]&0xffffff)==(ed.doc.pixels[40*240+117]&0xffffff));
    dropScratch(&preview);
    setFocusMark(NULL,2);
    CHECK(recordDelta(1,FALSE,FALSE));enterText(focusedMark());
    changeText(L"Ёж 🐾!");leaveText(NULL,FALSE);
    undoMark(NULL,FALSE);original();undoMark(NULL,TRUE);
    CHECK(writeDocument(L"windows.sharey"));stopEarly();
    openFixture(L"windows.sharey");
    CHECK(!wcscmp(ed.list[1].text,L"Ёж 🐾!")&&ed.list[0].locked&&ed.list[0].image);
    puts("Mac fixture, rotated locked image, Cyrillic, emoji, text outline, edit, undo/redo, truncation OK");
    WCHAR *big=calloc(PROJECT_TEXT+2,sizeof(WCHAR));CHECK(big);
    for(int i=0;i<PROJECT_TEXT;i++)big[i]=L'Я';
    free((void*)ed.list[1].text);ed.list[1].text=big;
    CHECK(writeDocument(L"long.sharey"));
    big[PROJECT_TEXT]='x';CHECK(!writeDocument(L"long.sharey"));stopEarly();
    openFixture(L"long.sharey");setFocusMark(NULL,2);enterText(focusedMark());
    CHECK(ed.caret==PROJECT_TEXT&&ed.buffer[PROJECT_TEXT-1]==L'Я');
    leaveText(NULL,FALSE);CHECK(writeDocument(L"long2.sharey"));
    puts("65536 UTF-16 units retained, larger replacement refused without losing original OK");
    nativeProject();stopEarly();return 0;
}
