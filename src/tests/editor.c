// No hooks, actual input, clipboard access or screen capture in this fixture.
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#include <windows.h>
static int modifiers;
static SHORT testKey(int key){
    int flag=key==VK_CONTROL?MOD_CONTROL:key==VK_SHIFT?MOD_SHIFT:key==VK_MENU?MOD_ALT:0;
    return (modifiers&flag)?-1:0;
}
#define GetKeyState testKey
#define wWinMain UnusedEditorEntry
#include "../tray.c"
#undef wWinMain
#define CHECK(x) do{if(!(x)){fprintf(stderr,"Line %d failed: %s\n",__LINE__,#x);exit(1);}}while(0)
enum { W=768,H=480 };
static DWORD source[W*H];
static Session fixture={.width=W,.height=H};
static Scratch result,other;
static void scene(void){
    if(ed.list)studioEnd();
    shot.ctl=&fixture;shot.decision=(HANDLE)1;shot.haveFrame=shot.quick=TRUE;
    shot.bgra=source;shot.down=shot.review=FALSE;
    lb.desktop=lb.work=(RECT){0,0,W,H};lb.visible=TRUE;lb.tipScale=100;
    lb.box=(RECT){70,4,W-70,45};
    CHECK(studioPrepare()&&startPaint());
    studioChoose(NULL,4);
}
static DWORD *pixels(void){
    CHECK(composite(&result,lb.desktop,NULL));return result.c.pixels;
}
static void shortcut(int mods,WPARAM key){
    modifiers=mods;
    CHECK(studioKey(NULL,mods&MOD_ALT?WM_SYSKEYDOWN:WM_KEYDOWN,key,0));
    studioKey(NULL,WM_KEYUP,key,0);modifiers=0;
}
static void drag(POINT a,POINT b,int mods){
    modifiers=mods;
    CHECK(studioMouse(NULL,WM_LBUTTONDOWN,a));
    CHECK(studioMouse(NULL,WM_MOUSEMOVE,(POINT){(a.x+b.x)/2,(a.y+b.y)/2}));
    CHECK(studioMouse(NULL,WM_LBUTTONUP,b));modifiers=0;
}
static Mark *shape(int tool,int x,int y,int w,int h){
    if(studioTool()!=tool)studioChoose(NULL,tool);
    CHECK(addMark(NULL,tool,(POINT){x,y}));
    if(ed.action)movingMark(NULL,WM_LBUTTONUP,(POINT){x+w,y+h});
    Mark *m=focusedMark();CHECK(m&&m->tool==tool);return m;
}
static void groups(void){
    scene();
    shape(5,80,90,60,40);shape(6,210,110,60,40);shape(22,520,310,120,50);
    shape(17,420,160,60,40);shape(5,600,120,80,60);
    studioChoose(NULL,4);
    drag((POINT){55,75},(POINT){250,160},MOD_SHIFT);
    CHECK(ed.pick.count==1&&ed.pick.focus==1);
    drag((POINT){240,130},(POINT){240,130},MOD_SHIFT);
    CHECK(ed.pick.count==2&&ed.pick.mask[1]);
    int language=currentLanguage;
    for(currentLanguage=0;currentLanguage<LANG_COUNT;currentLanguage++){
        for(int cmd=1;cmd<=MC_GUIDES;cmd++)CHECK(editLabel(cmd)&&editLabel(cmd)[0]);
        HMENU menu=editMenu();CHECK(menu&&(GetMenuState(menu,7,MF_BYCOMMAND)&MF_GRAYED));
        CHECK(!(GetMenuState(menu,MC_LOCK,MF_BYCOMMAND)&MF_GRAYED));DestroyMenu(menu);
    }
    currentLanguage=language;
    int start=ed.cursor;
    drag((POINT){100,110},(POINT){122,150},0);
    CHECK(ed.cursor==start+1&&ed.list[0].a.x==102&&ed.list[1].a.y==150);
    shortcut(MOD_CONTROL,'Z');CHECK(ed.pick.count==2&&ed.list[0].a.x==80);
    shortcut(MOD_CONTROL,'Y');CHECK(ed.pick.count==2&&ed.list[0].a.x==102);
    shortcut(MOD_CONTROL|MOD_SHIFT,VK_OEM_6);
    CHECK(ed.list[2].tool==22&&ed.pick.mask[3]&&ed.pick.mask[4]&&ed.list[3].tool==5&&ed.list[4].tool==6);
    int after=ed.cursor;shortcut(MOD_CONTROL,VK_OEM_6);CHECK(ed.cursor==after);
    shortcut(MOD_CONTROL,'Z');CHECK(ed.pick.mask[0]&&ed.pick.mask[1]);
    shortcut(MOD_CONTROL,'L');CHECK(!ed.pick.count&&!hitObject((POINT){120,150}));
    shortcut(MOD_CONTROL,'A');CHECK(ed.pick.count==2&&!ed.pick.mask[2]);
    shortcut(MOD_CONTROL|MOD_SHIFT,'L');shortcut(MOD_CONTROL,'A');CHECK(ed.pick.count==4);
    alignPick(NULL,3);alignPick(NULL,6);
    CHECK(ed.list[0].a.y==120&&ed.list[3].a.y==120&&ed.list[1].a.x==268);
    shortcut(MOD_CONTROL,'D');CHECK(ed.n==9&&ed.pick.count==4);
    shortcut(0,VK_DELETE);CHECK(ed.n==5&&!ed.pick.count);
    shortcut(MOD_CONTROL,'Z');CHECK(ed.n==9&&ed.pick.count==4);
    shortcut(MOD_CONTROL,'Z');CHECK(ed.n==5&&ed.pick.mask[0]);
    shortcut(0,VK_ESCAPE);
    drag((POINT){120,140},(POINT){140,165},MOD_ALT);
    CHECK(ed.n==6&&ed.pick.focus==6&&ed.list[5].a.x==122&&ed.list[0].a.x==102);
    shortcut(MOD_CONTROL,'Z');CHECK(ed.n==5&&!ed.pick.count);
    shortcut(MOD_CONTROL,'Y');CHECK(ed.n==6&&ed.pick.focus==6);
    shortcut(MOD_SHIFT,VK_RIGHT);CHECK(ed.list[5].a.x==132);
    puts("Marquee, Shift, layer order, locking, alignment, distribution, duplicate, delete and selection history OK");
}
static void turns(void){
    scene();
    shape(5,100,120,80,60);shape(6,220,120,80,60);
    shortcut(MOD_CONTROL,'A');int start=ed.cursor;
    CHECK(pickGrip((POINT){310,110})==HANDLE_TURN&&turnCursor());
    drag((POINT){310,110},(POINT){240,260},MOD_SHIFT);
    CHECK(ed.cursor==start+1&&fabs(pickAngle()-MARK_PI/2)<1e-6);
    CHECK(ed.list[0].a.x==160&&ed.list[0].a.y==60&&ed.list[1].a.y==180);
    CHECK(hitObject((POINT){200,90})==1);
    CHECK(makeScratch(&other,lb.desktop,NULL));
    memcpy(other.c.pixels,pixels(),sizeof(source));
    changeView(NULL,3,(POINT){300,210},0,0);
    changeView(NULL,7,(POINT){300,210},W,H);
    CHECK(ed.pan.x+(W+6)/7==W&&ed.pan.y+(H+6)/7==H);
    changeView(NULL,1,(POINT){0},0,0);
    CHECK(viewWheel(NULL,(POINT){300,210},2*WHEEL_DELTA,MK_CONTROL));
    CHECK(viewScale()==3&&viewPoint((POINT){300,210}).x==300);
    CHECK(viewPixel((POINT){300,210}).y==210&&currentPercent()==100);
    CHECK(!memcmp(other.c.pixels,pixels(),sizeof(source)));
    shortcut(MOD_CONTROL,'0');shortcut(MOD_CONTROL,'Z');CHECK(ed.pick.count==2&&!pickAngle());
    shortcut(MOD_CONTROL,'Y');CHECK(!memcmp(other.c.pixels,pixels(),sizeof(source)));
    editCommand(NULL,MC_RESET);CHECK(!pickAngle()&&ed.list[0].a.x==100);
    drag((POINT){300,180},(POINT){400,210},0);
    CHECK(ed.list[0].a.x==100&&ed.list[0].b.x==220&&ed.list[1].b.x==400);
    shortcut(MOD_CONTROL,'Z');CHECK(ed.list[1].b.x==300);
    setFocusMark(NULL,1);editCommand(NULL,MC_GUIDES);
    startMove(NULL,1,GRIP_MOVE,(POINT){140,150},FALSE);
    transformPick(NULL,(POINT){177,150},FALSE,FALSE,FALSE);
    CHECK(ed.guideX.active&&ed.list[0].b.x==220);
    transformPick(NULL,(POINT){177,150},FALSE,TRUE,FALSE);
    CHECK(!ed.guideX.active&&ed.list[0].b.x==217);
    endTransform(NULL);CHECK(!ed.guideY.active);
    shape(8,370,250,100,0);drag((POINT){470,250},(POINT){440,320},MOD_SHIFT);
    CHECK(focusedMark()->a.x==370&&focusedMark()->b.y==320);
    puts("Rotation, reset, proportional resize, endpoints, snapping, zoom and pixel-identical undo/redo OK");
}
static void effects(void){
    scene();
    shape(22,50,50,150,100);
    DWORD dim=pixels()[0];
    CHECK(dim!=source[0]);
    shape(22,140,70,160,110);
    DWORD *out=pixels();CHECK(out[0]==dim);
    for(int x=90;x<=250;x+=80)CHECK(out[100*W+x]==source[100*W+x]);
    CHECK(!hitObject((POINT){100,100})&&hitObject((POINT){50,100})==1);
    MarkStyle before=*activeStyle();activeStyle()->amount=40;styleApplied(before);
    CHECK(ed.list[0].style.amount==40&&ed.list[1].style.amount==40);
    shortcut(MOD_CONTROL,'Z');CHECK(pixels()[0]==dim);
    focusedMark()->angle=MARK_PI/4;
    memcpy(other.c.pixels,source,sizeof(source));CHECK(renderAnnotations(&other,lb.desktop));
    CHECK(!memcmp(other.c.pixels,pixels(),sizeof(source)));
    for(int tool=18;tool<=21;tool++){
        scene();
        Mark *m=shape(tool,220,100,200,60);m->angle=MARK_PI/2;m->style.width=0;
        DWORD *p=pixels();CHECK(p[105*W+225]==source[105*W+225]);
        CHECK(p[48*W+310]!=source[48*W+310]);
        memcpy(other.c.pixels,source,sizeof(source));CHECK(renderAnnotations(&other,lb.desktop));
        CHECK(!memcmp(other.c.pixels,p,sizeof(source)));
        m->angle=0;m->a=(POINT){290,30};m->b=(POINT){350,230};
        CHECK(!memcmp(other.c.pixels,pixels(),sizeof(source)));
    }
    puts("Spotlight union, shared strength and rotated sampling effects in both export paths OK");
}
static void toolsAndStyles(void){
    scene();
    for(int y=0;y<H;y++)for(int x=0;x<W;x++)
        source[y*W+x]=0xff000000|((180+x*64/W)<<16)|((198+y*56/H)<<8)|(220+((x/20+y/20)&1)*35);
    for(int t=1;t<=4;t++){studioChoose(NULL,t);CHECK(studioTool()==t&&barLabel(t)[0]);}
    DWORD *buf=pixels();POINT tri[]={{0,H-1},{W/2,0},{W-1,H-1}};
    CHECK(assistMask(buf,W,lb.desktop,NULL,0)&&!buf[0]&&buf[W*H/2+W/2]);
    CHECK(assistMask(pixels(),W,lb.desktop,tri,3)&&!buf[0]&&buf[W*H/2+W/2]);
    for(int t=5;t<=22;t++){
        int x=42+(t-5)%6*117,y=122+(t-5)/6*112;
        CHECK(barLabel(t)[0]);studioChoose(NULL,t);
        if(t==13){
            int width,height;
            HBITMAP bmp=CreateBitmap(56,45,1,32,source);
            void *img=ed.bitmap(bmp,&width,&height);DeleteObject(bmp);
            CHECK(img&&width==56&&height==45);
            ed.images[ed.imageN++]=img;
            ed.list[ed.n++]=(Mark){.tool=13,.image=img,.style=ed.style[t],.a={x,y},.b={x+56,y+45}};
            setFocusMark(NULL,ed.n);
        }else{
            if(t==14)CHECK(addMark(NULL,t,(POINT){12,14})&&ed.clone);
            Mark *m=shape(t,x,y,76,44);
            if(textTool(t)){
                CHECK(ed.text);changeText(L"Тест");
                CHECK(m->text&&m->style.size>0);pixels();leaveText(NULL,FALSE);
            }
        }
        CHECK(mbp.tool==t&&((t==18)==!!IsRectEmpty(&mbp.box)));
        if(t==15||t==16){
            for(int k=0;k<(t==15?42:12);k++){
                if(t==16)CHECK(markPointer(k));
                mbOpen(NULL,MBP_SYMBOL,activeStyle());
                CHECK(!IsRectEmpty(&mbp.key[MBP_ITEM+k]));
                mbActivate(NULL,MBP_ITEM+k,activeStyle());
                if(t==16)CHECK(activeStyle()->pointer==k);
                else CHECK(!lstrcmpW(activeStyle()->emoji,mbSymbols[k]));
                pixels();
            }
        }
        focusedMark()->angle=MARK_PI/10;
    }
    CHECK(ed.n==18);
    previewPixels(733,pixels(),W,lb.desktop);
    memcpy(other.c.pixels,pixels(),sizeof(source));
    studioChoose(NULL,4);shortcut(MOD_CONTROL,'A');CHECK(ed.pick.count==17);
    shortcut(MOD_CONTROL,'D');CHECK(ed.n==35);
    CHECK(ed.list[22].points!=ed.list[4].points&&ed.list[23].text!=ed.list[5].text);
    shortcut(MOD_CONTROL,'Z');CHECK(!memcmp(other.c.pixels,pixels(),sizeof(source)));
    setFocusMark(NULL,1);int start=ed.cursor;
    mbOpen(NULL,MBP_STROKE,activeStyle());
    for(LPCWSTR ch=L"1234AB80";*ch;ch++){
        CHECK(studioKey(NULL,WM_CHAR,*ch,0));
        if(*ch=='3')CHECK(activeStyle()->stroke==RGB(17,34,51));
    }
    CHECK(activeStyle()->stroke==RGB(18,52,171)&&activeStyle()->alpha==128);
    shortcut(0,VK_RETURN);CHECK(ed.cursor==start+1);
    editCommand(NULL,MC_SAVE);shortcut(MOD_CONTROL|MOD_ALT,'C');
    setFocusMark(NULL,12);shortcut(MOD_CONTROL|MOD_ALT,'V');
    MarkStyle old=*activeStyle();activeStyle()->size=47;styleApplied(old);
    CHECK(focusedMark()->b.y-focusedMark()->a.y==47);
    CHECK(IsRectEmpty(&mbp.key[MBP_FILL])&&!IsRectEmpty(&mbp.key[MBP_SIZE]));
    CHECK(activeStyle()->pointer==11&&activeStyle()->stroke==RGB(18,52,171));
    old=*activeStyle();activeStyle()->pointer=0;styleApplied(old);
    CHECK(!IsRectEmpty(&mbp.key[MBP_FILL]));
    setFocusMark(NULL,11);shortcut(MOD_CONTROL|MOD_ALT,'V');
    CHECK(!lstrcmpW(activeStyle()->emoji,mbSymbols[41]));
    setFocusMark(NULL,1);activeStyle()->stroke=0;editCommand(NULL,MC_APPLY);
    CHECK(activeStyle()->stroke==RGB(18,52,171));
    puts("22 tool IDs, masks, properties, text, imported bitmap, clone, 42 emoji, 12 pointers, live HEX and presets OK");
}
static void viewAndSettings(void){
    scene();
    shot.header=(BITMAPINFO){.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),
        .biWidth=W,.biHeight=-H,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
    shot.mark.active=TRUE;shot.mark.area=lb.desktop;
    changeView(NULL,3,(POINT){300,210},0,0);
    paintView(other.c.dc,(RECT){85,91,488,333});GdiFlush();
    for(int y=108;y<309;y+=17)for(int x=101;x<470;x+=23){
        POINT p=viewPoint((POINT){x,y});
        CHECK((other.c.pixels[y*W+x]&0xffffff)==(source[p.y*W+p.x]&0xffffff));
    }
    shot.mark=(SelectionMark){0};shot.bgra=NULL;dropPixels();
    MarkStyle old=ed.style[5];old.width=13;studioEnd();
    // Use only this test's private working directory, even outside test mode.
    DWORD len=GetCurrentDirectoryW(MAX_PATH,dataDir);CHECK(len&&len<MAX_PATH-32);
    WCHAR path[MAX_PATH];styleFile(path);
    CHECK(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES);
    CHECK(WritePrivateProfileStructW(L"styles-v1",barIds[4],&old,offsetof(MarkStyle,pointer),path));
    testing=FALSE;CHECK(studioPrepare()&&ed.style[5].width==13);
    ed.style[16].pointer=8;ed.dirty=1u<<16;
    ed.favorites[16]=ed.style[16];ed.guides=TRUE;ed.changedStyles=ed.dirty|1;
    studioEnd();CHECK(studioPrepare());
    CHECK(ed.style[16].pointer==8&&ed.guides&&(ed.savedStyles&(1u<<16))&&ed.favorites[16].pointer==8);
    testing=TRUE;
    puts("Cropped zoom redraw, styles-v1 migration, pointer, guides and saved style persistence OK");
}
static void transparentPaste(void){
    // Transparent red followed by opaque blue. A CF_BITMAP import would
    // destroy the first pixel's alpha channel.
    static const BYTE png[]={
        137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,2,0,0,0,1,8,6,0,0,0,244,34,127,138,
        0,0,0,15,73,68,65,84,120,156,99,248,207,0,2,255,255,3,0,10,254,2,254,95,45,130,53,0,0,0,0,73,69,78,68,174,66,96,130};
    scene();
    CHECK(!importPng(png,31)&&!importPng(png+1,sizeof(png)-1));
    IStream *stream=importPng(png,sizeof(png));CHECK(stream&&ed.pngStream);
    int w=0,h=0;void *image=ed.pngStream(stream,&w,&h);IStream_Release(stream);
    CHECK(image&&w==2&&h==1);
    ed.images[ed.imageN++]=image;
    ed.list[ed.n++]=(Mark){.tool=13,.image=image,.style={.alpha=255},.a={20,20},.b={22,21}};
    DWORD *out=pixels();
    CHECK(out[20*W+20]==source[20*W+20]&&out[20*W+21]==0xff0000ff);
    puts("PNG paste retains transparency and colors after stream release OK");
}
static void capacity(void){
    scene();
    for(int i=0;i<MAX_MARKS;i++){
        Mark *m=shape(5,15+(i%16)*43,18+(i/16)*28,24,12);m->number=i;
    }
    CHECK(ed.used==MARK_HISTORY&&ed.n==MAX_MARKS);
    shortcut(MOD_CONTROL,'A');CHECK(ed.pick.count==MAX_MARKS);
    CHECK(!duplicatePick(NULL,12,12)&&ed.n==MAX_MARKS);
    drag((POINT){26,24},(POINT){44,42},0);
    CHECK(lastChange()->count==MAX_MARKS&&ed.list[255].a.y==456);
    shortcut(MOD_CONTROL,'Z');CHECK(ed.list[255].a.y==438&&ed.pick.count==256);
    shortcut(MOD_CONTROL,'Y');CHECK(ed.list[255].a.y==456);
    memcpy(other.c.pixels,pixels(),sizeof(source));
    shortcut(0,VK_DELETE);CHECK(!ed.n);
    shortcut(MOD_CONTROL,'Z');CHECK(ed.n==256&&!memcmp(other.c.pixels,pixels(),sizeof(source)));
    for(int i=0;i<256;i++)CHECK(ed.list[i].number==i);
    puts("256 marks, history limit, atomic rejection, move and delete/restore OK");
}
int wmain(void){
    testing=TRUE;inst=GetModuleHandleW(NULL);CHECK(paths()&&loadIcons());
    for(unsigned i=0;i<W*H;i++)source[i]=0xff000000|((i*7919u+0x83911f)&0xffffff);
    groups();turns();effects();toolsAndStyles();transparentPaste();capacity();viewAndSettings();
    studioEnd();dropScratch(&result);dropScratch(&other);return 0;
}
