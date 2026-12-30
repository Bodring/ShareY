// No hooks, actual input, clipboard access or screen capture in this fixture.
#include "PrivateClipboard.h"
#include "QRPatterns.h"
static int modifiers;
static SHORT testKey(int key){
    int flag=key==VK_SPACE?0x4000:key==VK_CONTROL?MOD_CONTROL:key==VK_SHIFT?MOD_SHIFT:key==VK_MENU?MOD_ALT:0;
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
static void immutableEffects(void){
    // Compare the in-place export against a separate immutable preview.
    // The four corners force sparse samples; two overlap and must both
    // see the image from before the cover, irrespective of layer order.
    DWORD *saved=malloc(sizeof(source));CHECK(saved);
    memcpy(saved,source,sizeof(source));
    for(unsigned i=0;i<W*H;i++)source[i]=0xff000000|((i*2654435761u)>>8);
    for(int pass=0;pass<5;pass++){
        scene();
        if(pass==1)ed.list[ed.n++]=(Mark){.tool=5,.b={W,H},.style={.fill=RGB(88,77,55),.fillAlpha=255}};
        if(pass==2||pass==3)ed.list[ed.n++]=(Mark){.tool=19,.b={W,H},.style={.amount=50}};
        if(pass==3)ed.list[ed.n++]=(Mark){.tool=20,.b={W,H},.style={.amount=7}};
        for(int j=0;j<4;j++){
            int x=j&1?W-77:0,y=j&2?H-51:0;
            ed.list[ed.n++]=(Mark){.tool=j&1?19:20,.a={x,y},.b={x+77,y+51},.style={.amount=13}};
        }
        ed.list[ed.n++]=(Mark){.tool=19,.a={8,11},.b={99,67},.style={.amount=12},.angle=pass==4?.12:0};
        ed.list[ed.n++]=(Mark){.tool=20,.a={W-80,H-63},.b={W-5,H-8},.style={.amount=10}};
        DWORD *expected=pixels();CHECK(makeScratch(&other,lb.desktop,NULL));
        memcpy(other.c.pixels,source,sizeof(source));
        CHECK(renderAnnotations(&other,lb.desktop));
        CHECK(!memcmp(expected,other.c.pixels,sizeof(source)));
    }
    memcpy(source,saved,sizeof(source));free(saved);
    puts("Immutable blur and mosaic samples: disjoint, sparse, covered, repeated, rotated OK");
}
static DWORD backdrop(int k,int x,int y){
    if(k==1)return 0xff000000u|((80+(x/6))<<16)|((40+y/3)<<8)|90;
    if(k==2&&y==165)return 0xffbaff08;
    if(k==3&&x==73)return 0xff152469;
    return 0xff4e6074;
}
static void eraserTests(void){
    for(int k=0;k<6;k++){
        scene();
        RECT r={k==3?0:50,k==4?0:93,k==5?W:345,k==5?H:243};
        for(int y=0;y<H;y++)for(int x=0;x<W;x++)
            source[y*W+x]=PtInRect(&r,(POINT){x,y})?0xfffd3222:backdrop(k,x,y);
        shape(18,r.left,r.top,r.right-r.left,r.bottom-r.top);
        DWORD *out=pixels();int error=0;
        for(int y=0;y<H;y++)for(int x=0;x<W;x++){
            DWORD expected=backdrop(k,x,y);
            for(int shift=0;shift<24;shift+=8){
                int d=abs((int)((expected>>shift)&255)-(int)((out[y*W+x]>>shift)&255));
                error=max(error,d);
            }
        }
        CHECK(error<=(k==1?2:0));
        CHECK(makeScratch(&other,lb.desktop,NULL));memcpy(other.c.pixels,source,sizeof(source));
        CHECK(renderAnnotations(&other,lb.desktop)&&!memcmp(out,other.c.pixels,sizeof(source)));
        undoMark(NULL,FALSE);CHECK(!memcmp(source,pixels(),sizeof(source)));
        undoMark(NULL,TRUE);CHECK(!memcmp(other.c.pixels,pixels(),sizeof(source)));
    }
    puts("Smart erase solid/gradient/one-pixel lines/edges, export and undo/redo OK");
}
static void damageTests(void){
    enum { DW=3840,DH=2160 };
    DWORD *large=malloc(sizeof(DWORD)*DW*DH);CHECK(large);
    for(int i=0;i<DW*DH;i++)large[i]=0xff000000u|((unsigned)i*743u&0xffffff);
    Scratch full={0},partial={0},tile={0};RECT bounds={0,0,DW,DH};
    int tools[]={5,8,10,14,18,21};
    ULONGLONG fast=0,complete=0;
    for(int i=0;i<6;i++){
        scene();shot.bgra=large;fixture.width=DW;fixture.height=DH;lb.desktop=bounds;
        int t=tools[i];
        Mark m={.tool=t,.a={1200,800},.b={1450,887},.angle=.38,.style=ed.style[t],.src={432,594}};
        if(t==10){m.text=_wcsdup(L"ShareY · Aa 42");fitMarkText(&m);}
        m.style.width=t==8?17:5;
        CHECK(recordDelta(0,TRUE,FALSE));ed.list[0]=m;ed.n=1;finishChange();
        CHECK(composite(&partial,bounds,NULL));
        for(int op=0;op<4;op++){
            RECT old=ed.n?markExtent(ed.list):(RECT){0};
            if(!op){
                CHECK(recordDelta(0,FALSE,FALSE));ed.list[0].a.x+=28;ed.list[0].b.x+=28;
                ed.list[0].a.y+=29;ed.list[0].b.y+=29;finishChange();
            }else if(op==1)undoMark(NULL,FALSE);
            else if(op==2)undoMark(NULL,TRUE);
            else {setFocusMark(NULL,1);removeSelected(NULL);}
            RECT next=ed.n?markExtent(ed.list):(RECT){0},changed;
            UnionRect(&changed,&old,&next);CHECK(IntersectRect(&changed,&changed,&bounds));
            ULONGLONG start=testMicros();
            CHECK(composite(&tile,changed,NULL));
            for(int y=changed.top;y<changed.bottom;y++)memcpy(partial.c.pixels+(size_t)y*DW+changed.left,
                tile.c.pixels+(y-changed.top)*tile.c.w,(changed.right-changed.left)*4u);
            fast+=testMicros()-start;start=testMicros();CHECK(composite(&full,bounds,NULL));complete+=testMicros()-start;
            if(memcmp(partial.c.pixels,full.c.pixels,DW*DH*4)){
                int count=0;
                for(int j=0;j<DW*DH;j++)if(partial.c.pixels[j]!=full.c.pixels[j]){
                    if(count<3)fprintf(stderr,"xy %d %d partial=%08lx full=%08lx bg=%08lx\n",j%DW,j/DW,partial.c.pixels[j],full.c.pixels[j],large[j]);
                    count++;
                }
                fprintf(stderr,"damage mismatch tool %d, action %d pixels %d\n",t,op,count);CHECK(0);
            }
        }
    }
    printf("4K: 24 damage draws %llu us, full redraws %llu us, all pixels equal\n",fast,complete);
    fixture.width=W;fixture.height=H;shot.bgra=source;free(large);
    dropScratch(&full);dropScratch(&partial);dropScratch(&tile);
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
    unsigned language=currentLanguage;
    for(currentLanguage=0;currentLanguage<LANG_COUNT;currentLanguage++){
        for(int id=1;id<=22;id++)CHECK(barLabel(id)&&*barLabel(id));
        for(int id=1;id<MBP_LAST;id++)CHECK(mbLabel(id)&&*mbLabel(id));
    }
    currentLanguage=language;
    mbOpen(NULL,MBP_STROKE,activeStyle());
    for(LPCWSTR ch=L"#F0F";*ch;ch++)CHECK(studioKey(NULL,WM_CHAR,*ch,0));
    CHECK(activeStyle()->stroke==RGB(255,0,255)&&ed.cursor==start+1);
    shortcut(0,VK_ESCAPE);
    CHECK(!mbp.menu&&activeStyle()->stroke==RGB(18,52,171)&&activeStyle()->alpha==128&&ed.cursor==start+1);
    mbOpen(NULL,MBP_STROKE,activeStyle());
    for(LPCWSTR ch=L"#00ff12";*ch;ch++)CHECK(studioKey(NULL,WM_CHAR,*ch,0));
    CHECK(activeStyle()->stroke==RGB(0,255,18)&&ed.cursor==start+1);
    CHECK(studioKey(NULL,WM_CHAR,'3',0));shortcut(0,VK_RETURN);
    CHECK(mbp.menu==MBP_STROKE&&ed.cursor==start+1);shortcut(0,VK_ESCAPE);
    CHECK(activeStyle()->stroke==RGB(18,52,171)&&activeStyle()->alpha==128);
    mbOpen(NULL,MBP_STROKE,activeStyle());mbp.focus=MBP_HEX;
    wcscpy(mbp.input,L"112233g8");CHECK(!mbCommitInput(activeStyle()));shortcut(0,VK_ESCAPE);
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
static void editorHistory(void){
    scene();CHECK(!unsavedMarkup());shot.review=shot.down=TRUE;
    shot.start=(POINT){10,12};shot.last=(POINT){210,102};
    CHECK(reviewFrame(NULL,VK_RIGHT,0)&&shot.start.x==11&&shot.last.x==211);
    modifiers=MOD_CONTROL;CHECK(reviewFrame(NULL,VK_DOWN,0)&&shot.start.y==13&&shot.last.y==102);
    modifiers=MOD_SHIFT;CHECK(reviewFrame(NULL,VK_RIGHT,0)&&shot.start.x==11&&shot.last.x==212);
    modifiers=0;CHECK(!unsavedMarkup()&&!historyAvailable(LB_UNDO)&&!historyAvailable(LB_REDO));
    shape(5,90,45,54,34);CHECK(unsavedMarkup()&&historyAvailable(LB_UNDO));
    rememberDocument();CHECK(!unsavedMarkup());
    studioChoose(NULL,4);setFocusMark(NULL,1);shortcut(0,VK_LEFT);
    CHECK(unsavedMarkup()&&ed.list[0].a.x==89);
    undoMark(NULL,FALSE);CHECK(!unsavedMarkup()&&historyAvailable(LB_REDO));
    undoMark(NULL,TRUE);CHECK(unsavedMarkup()&&!historyAvailable(LB_REDO));
    rememberDocument();int recorded=ed.cursor;
    undoMark(NULL,FALSE);shortcut(MOD_SHIFT,VK_LEFT);CHECK(unsavedMarkup()&&ed.cursor==recorded&&!historyAvailable(LB_REDO));
    rememberDocument();shot.start.y+=1;CHECK(unsavedMarkup());shot.start.y--;CHECK(!unsavedMarkup());
    shot.down=shot.review=FALSE;
    puts("1 px frame/mark, edge nudges, 10 px mark, undo/redo and replaced save branch OK");
}
static void editorBand(void){
    scene();Settings original=cfg;Session originalSession=fixture;
    fixture.cmd=SY_REGION;fixture.afterOptions=0;cfg.v[SAVE]=1;cfg.v[FMT]=1;cfg.v[QUALITY]=87;cfg.hideTips=FALSE;
    cfg.v[THEME]=10;cfg.v[MODE]=2;cfg.side=2;
    shot.ink=RGB(248,248,242);shot.paper=RGB(40,42,54);shot.accent=RGB(255,121,198);
    shot.monitor=lb.desktop;shot.tagScale=100;ed.scale=150;studioChoose(NULL,1);
    CHECK(GetCurrentDirectoryW(MAX_PATH,dataDir));readPack();
    int channels=0;CHECK(iconPlane(roleIndex(L"common/save"),1,&channels)&&channels==1);
    CHECK(exportFits((RECT){0,0,1200,800},800)&&!exportFits((RECT){0,0,9200,4800},800));
    cfg.v[SAVE]=0;CHECK(!exportFits((RECT){0,0,1200,800},800));cfg.v[SAVE]=1;
    lastDesktop=frameDesktop();lastRegion=(RECT){8,8,38,38};CHECK(previousFrameAvailable());
    editorBarUpdate(NULL);CHECK(!wcscmp(footer.band.line,editorWord(EW_REPEAT))&&footer.band.plain);
    RECT info=footer.band.keys[EB_HELP];POINT help={info.left+4,info.top+4};
    int priorQuick=cfg.v[QUICK],priorSpace=cfg.spaceText;cfg.v[QUICK]=1;
    for(int i=0;i<2;i++){
        cfg.spaceText=i;modifiers=0;CHECK(finishOnRelease()&&!textAtRelease());
        modifiers=0x4000;CHECK(textAtRelease()==i&&finishOnRelease()==i);
        modifiers|=MOD_CONTROL;CHECK(textAtRelease()==!i&&finishOnRelease()==!i);
    }
    modifiers=0;cfg.v[QUICK]=priorQuick;cfg.spaceText=priorSpace;
    CHECK(editorBarHit(help)==EB_HELP&&editorBarMouse(NULL,WM_LBUTTONDOWN,help));
    CHECK(editorBarMouse(NULL,WM_LBUTTONUP,help)&&footer.help);editorShowHelp(NULL,FALSE);
    fixture.cmd=MULTI_REGION;CHECK(!previousFrameAvailable()&&!canReadArea());fixture.cmd=SY_REGION;
    renderSource=2;CHECK(!previousFrameAvailable()&&!canReadArea());renderSource=0;
    fixture.afterOptions=AF_WINDOW_AREA;CHECK(!previousFrameAvailable()&&!canReadArea());fixture.afterOptions=0;
    lastDesktop.bottom++;CHECK(!previousFrameAvailable());SetRectEmpty(&lastRegion);
    shot.start=(POINT){80,72};shot.last=(POINT){281,175};shot.down=shot.review=TRUE;
    editorBarUpdate(NULL);CHECK(spaceReadsArea()&&wcsstr(footer.band.summary,L"302 × 155")&&wcsstr(footer.band.summary,L"JPEG 87%"));
    CHECK(!editorButtonEnabled(EB_UNDO)&&!editorButtonEnabled(EB_REDO));
    CHECK(!IsRectEmpty(&footer.band.keys[EB_OCR])&&wcsstr(footer.band.line,L"OCR"));
    CHECK(!IsRectEmpty(&footer.band.keys[EB_QR])&&!IsRectEmpty(&footer.band.keys[EB_REDACT]));
    CHECK(makeScratch(&other,lb.desktop,NULL));
    memset(other.c.pixels,0x57,sizeof(source));paintEditorBar(other.c.dc);GdiFlush();
    previewPixels(761,other.c.pixels,W,footer.band.area);
    CHECK(editorBarKey(NULL,WM_KEYDOWN,VK_F1,0)&&footer.help&&!spaceReadsArea());
    paintEditorHelp(other.c.dc);GdiFlush();previewPixels(762,other.c.pixels,W,footer.panel);
    CHECK(editorBarKey(NULL,WM_KEYDOWN,VK_ESCAPE,0)&&!footer.help);
    CHECK(editorBarKey(NULL,WM_CHAR,'?',0)&&footer.help);
    editorShowHelp(NULL,FALSE);
    CHECK(editorBarKey(NULL,WM_KEYDOWN,VK_F6,0)&&footer.focus==EB_OCR&&!spaceReadsArea());
    CHECK(editorBarKey(NULL,WM_KEYDOWN,VK_ESCAPE,0)&&!footer.focus);
    ed.text=TRUE;CHECK(!spaceReadsArea()&&!editorBarKey(NULL,WM_KEYDOWN,VK_SPACE,0));ed.text=FALSE;
    mbp.menu=MBP_WIDTH;CHECK(!spaceReadsArea());mbp.menu=0;
    lb.hover=1;CHECK(!spaceReadsArea());lb.hover=0;
    int sizes[]={400,640,768,1216,1920};
    for(unsigned j=0;j<ARRAYSIZE(sizes);j++){
        shot.tagScale=200;shot.monitor=(RECT){0,0,sizes[j],960};
        shot.start=(POINT){5,723};shot.last=(POINT){sizes[j]-6,957};
        editorBarUpdate(NULL);
        RECT r=footer.band.area;CHECK(!IsRectEmpty(&r)&&!ebCovered(r,selectionRect()));
        CHECK(!ebCovered(r,lb.box)&&r.left>=0&&r.right<=sizes[j]&&r.bottom<=960);
        for(int id=1;id<EB_COUNT;id++){
            RECT key=footer.band.keys[id];
            CHECK(!IsRectEmpty(&key)&&editorBarHit((POINT){key.left+3,key.top+3})==id);
            CHECK(key.right<=r.right&&key.left>=r.left&&key.top>=r.top&&key.bottom<=r.bottom);
            for(int other=1;other<id;other++)CHECK(!ebCovered(key,footer.band.keys[other]));
        }
    }
    shot.tagScale=100;shot.monitor=lb.desktop;shot.start=(POINT){80,72};shot.last=(POINT){281,175};
    editorBarUpdate(NULL);
    shape(5,120,80,45,24);editorBarUpdate(NULL);
    CHECK(editorButtonEnabled(EB_UNDO)&&!footer.band.redo);
    RECT button=footer.band.keys[EB_UNDO];POINT pt={button.left+6,button.top+6};
    CHECK(editorBarMouse(NULL,WM_LBUTTONDOWN,pt)&&editorBarMouse(NULL,WM_LBUTTONUP,pt));
    editorBarUpdate(NULL);CHECK(!ed.n&&!footer.band.undo&&footer.band.redo&&wcsstr(footer.band.summary,L" 0"));
    CHECK(!memcmp(source,pixels(),sizeof(source)));
    editorBarAction(NULL,EB_REDO);CHECK(ed.n==1);
    projectView=lb.desktop;editorBarUpdate(NULL);
    CHECK(wcsstr(footer.band.summary,L"PNG")&&!IsRectEmpty(&footer.band.keys[EB_OCR])&&!spaceReadsArea());
    SetRectEmpty(&projectView);shot.down=shot.review=FALSE;fixture=originalSession;cfg=original;
    puts("Editor status: repeat/unsupported modes, summary/scale/format, F1, ?, F6, text focus, undo/redo, clean export OK");
}
static void rulerTests(void){
    scene();CHECK(makeScratch(&other,lb.desktop,NULL));Settings saved=cfg;
    fixture.cmd=SY_REGION;fixture.afterOptions=0;ed.mouseKnown=TRUE;ed.mouse=(POINT){260,180};
    int tool=studioTool();ed.text=TRUE;CHECK(!editorBarKey(NULL,WM_KEYDOWN,'U',0)&&!measuring);ed.text=FALSE;
    for(int i=0;i<W*H;i++)source[i]=0xffb0b0b0;
    CHECK(editorBarKey(NULL,WM_KEYDOWN,'U',0)&&measuring&&!ed.n&&studioTool()==tool&&!ruler.edges);
    for(int y=138;y<214;y++)for(int x=197;x<340;x++)source[y*W+x]=0xff202020;
    rulerMouse(NULL,WM_MOUSEMOVE,ed.mouse);
    CHECK(ruler.edges==15&&ruler.gap.left==197&&ruler.gap.right==340&&ruler.gap.top==138&&ruler.gap.bottom==214);
    CHECK(wcsstr(ruler.text,L"143 × 76"));
    rulerMouse(NULL,WM_MOUSEMOVE,(POINT){0,0});CHECK(!ruler.edges);
    for(int y=0;y<H;y++)for(int x=0;x<W;x++)source[y*W+x]=x==120?0x80222222:x==163?0xff424242:0xff222222;
    rulerMouse(NULL,WM_MOUSEMOVE,(POINT){140,100});CHECK(ruler.edges==3&&ruler.gap.right-ruler.gap.left==42);
    rulerMouse(NULL,WM_LBUTTONDOWN,(POINT){150,135});rulerMouse(NULL,WM_LBUTTONUP,(POINT){150,135});
    CHECK(!ruler.fixed&&!ruler.dragging);
    rulerKey(NULL,WM_KEYDOWN,VK_ESCAPE,0);CHECK(!measuring&&!ed.n&&studioTool()==tool);
    WCHAR t[180];rulerValue((POINT){5,5},(POINT){5,5},t);CHECK(wcsstr(t,L"0,0°")||wcsstr(t,L"0.0°"));
    for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++){
        if(!x&&!y)continue;
        POINT p={160,160},f=rulerSnap(p,(POINT){p.x+30*x,p.y+30*y});
        CHECK(f.x==p.x+30*x&&f.y==p.y+30*y);
    }
    POINT snapped=rulerSnap((POINT){100,100},(POINT){120,117});CHECK(snapped.x==snapped.y);
    for(int zoom=1;zoom<=3;zoom+=2){
        ed.zoom=zoom;ed.pan=(POINT){36,15};
        CHECK(editorBarKey(NULL,WM_KEYDOWN,'U',0)&&measuring);
        rulerMouse(NULL,WM_LBUTTONDOWN,viewPixel((POINT){120,72}));
        rulerMouse(NULL,WM_LBUTTONUP,viewPixel((POINT){150,112}));
        CHECK(ruler.fixed&&wcsstr(ruler.text,L"30")&&wcsstr(ruler.text,L"40")&&(wcsstr(ruler.text,L"50,0")||wcsstr(ruler.text,L"50.0")));
        CHECK(wcsstr(ruler.text,L"53,1°")||wcsstr(ruler.text,L"53.1°"));
        memcpy(other.c.pixels,source,sizeof(source));rulerPaint(other.c.dc);GdiFlush();
        previewPixels(762+zoom,other.c.pixels,W,lb.desktop);
        CHECK(!memcmp(source,pixels(),sizeof(source)));
        rulerKey(NULL,WM_KEYDOWN,VK_RETURN,0);
        CHECK(!measuring&&ed.n==2&&ed.cursor==1&&ed.list[0].tool==7&&ed.list[1].tool==11&&ed.pick.count==2);
        CHECK(!memcmp(&ed.list[0].a,&(POINT){120,72},sizeof(POINT))&&ed.list[0].b.x==150);
        CHECK(memcmp(source,pixels(),sizeof(source)));
        undoMark(NULL,FALSE);CHECK(!ed.n&&!memcmp(source,pixels(),sizeof(source)));
        undoMark(NULL,TRUE);CHECK(ed.n==2&&ed.pick.count==2);undoMark(NULL,FALSE);
    }
    ed.zoom=1;ed.pan=(POINT){0};cfg=saved;
    for(unsigned i=0;i<W*H;i++)source[i]=0xff000000|((i*7919u+0x83911f)&0xffffff);
    puts("Ruler: flat, gap, translucent boundary, snap, 30x40 at zoom 1 & 3, clean image and atomic two-layer history OK");
}
static void loupe(void){
    scene();studioChoose(NULL,1);
    Settings saved=cfg;cfg.v[MAGNIFIER]=1;cfg.lensGrid=1;cfg.lensZoom=6;
    shot.paper=RGB(32,34,42);shot.ink=0xffffff;shot.accent=RGB(72,160,235);
    fixture.left=-1024;fixture.top=378;
    CHECK(makeScratch(&other,lb.desktop,NULL));POINT p={230,205};ed.mouse=p;ed.mouseKnown=TRUE;
    DWORD start=source[p.y*W+p.x];source[p.y*W+p.x]=0xff3b82f6;
    assistMove(NULL,p,TRUE,FALSE);
    CHECK(assist.zoom==6&&assist.color==RGB(59,130,246)&&!wcscmp(assist.hex,L"#3B82F6")&&!wcscmp(assist.coords,L"-794, 583"));
    for(int k=0;k<7;k++){
        CHECK(assist.zoom==loupeSteps[k]&&assist.cells==(k<4?13:k==4?9:7));
        RECT lens=assist.loupe;CHECK(!IsRectEmpty(&lens)&&!PtInRect(&lens,p));
        memset(other.c.pixels,0x35,sizeof(source));assistPaint(other.c.dc);GdiFlush();
        int x=(lens.left+lens.right)/2,y=lens.top+assistPx(5)+assist.cells*assist.cellSize/2;
        CHECK((other.c.pixels[y*W+x]&0xffffff)==0x3b82f6);
        previewPixels(750+k,other.c.pixels,W,lens);
        for(int n=0;n<7;n++){CHECK(viewWheel(NULL,p,15,0));CHECK(assist.zoom==loupeSteps[k]);}
        CHECK(viewWheel(NULL,p,15,0));
    }
    CHECK(assist.zoom==24);CHECK(viewWheel(NULL,p,65,0)&&viewWheel(NULL,p,-60,0)&&assist.zoom==24);
    CHECK(viewWheel(NULL,p,-60,0)&&assist.zoom==20);CHECK(viewWheel(NULL,p,-8*WHEEL_DELTA,0)&&assist.zoom==6);
    CHECK(viewWheel(NULL,p,6*WHEEL_DELTA,0)&&assist.zoom==24);
    modifiers=MOD_ALT;CHECK(!viewWheel(NULL,p,-120,0)&&assist.zoom==24);modifiers=0;
    shortcut(0,'M');CHECK(IsRectEmpty(&assist.loupe)&&cfg.v[MAGNIFIER]);
    shortcut(0,'M');CHECK(!IsRectEmpty(&assist.loupe)&&cfg.lensZoom==6);
    for(int k=0;k<4;k++){
        POINT edge={k&1?W-1:0,k&2?H-1:0};
        assistMove(NULL,edge,TRUE,FALSE);
        RECT frame=assist.loupe,temp={0};CHECK(!IsRectEmpty(&frame)&&!PtInRect(&frame,edge));
        CHECK(!IntersectRect(&temp,&frame,&lb.box));
        CHECK(IntersectRect(&temp,&lb.desktop,&frame)&&EqualRect(&temp,&frame));
        assistPaint(other.c.dc);GdiFlush();
        CHECK((other.c.pixels[(frame.top+5+84)*W+(frame.left+frame.right)/2]&0xffffff)==(source[edge.y*W+edge.x]&0xffffff));
    }
    assist.monitor=(RECT){0,0,W/2,H};assist.scale=150;
    POINT border={W/2-1,4};assistMove(NULL,border,TRUE,FALSE);
    CHECK(assist.cellSize==36&&assist.loupe.right<=W/2);
    assistPaint(other.c.dc);GdiFlush();
    int gx=(assist.loupe.left+assist.loupe.right)/2+36*3,gy=assist.loupe.top+assistPx(5)+36*3+18;
    CHECK((other.c.pixels[gy*W+gx]&0xffffff)==(source[border.y*W+border.x]&0xffffff));
    assistMove(NULL,(POINT){W-1,H-1},TRUE,FALSE);CHECK(assist.scale==100&&assist.cellSize==24);
    CHECK(source[p.y*W+p.x]==0xff3b82f6);source[p.y*W+p.x]=start;
    fixture.left=fixture.top=0;cfg=saved;assistReset();
    puts("Loupe: wheel/reversal, M, 7 grids and centre colors, HEX, negative origins, monitor/DPI changes OK");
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
#include "editor-scan.h"
int wmain(void){
    testing=TRUE;inst=GetModuleHandleW(NULL);CHECK(paths()&&loadIcons());
    for(unsigned i=0;i<W*H;i++)source[i]=0xff000000|((i*7919u+0x83911f)&0xffffff);
    groups();turns();effects();immutableEffects();eraserTests();damageTests();toolsAndStyles();transparentPaste();capacity();editorHistory();editorBand();editorScanChecks();rulerTests();loupe();viewAndSettings();
    studioEnd();dropScratch(&result);dropScratch(&other);return 0;
}
