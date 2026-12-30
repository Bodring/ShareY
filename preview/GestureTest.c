// Reuse the editor's synthetic surface, simulated modifiers and private clipboard.
#define wmain originalFixtureMain
#include "tests/editor.c"
#undef wmain

static void releaseRules(void){
    scene();fixture.cmd=SY_REGION;fixture.tool=1;
    for(int fast=0;fast<2;fast++)for(int once=0;once<2;once++)
    for(int markup=0;markup<2;markup++)for(int text=0;text<2;text++){
        cfg.v[QUICK]=fast;cfg.spaceText=text;
        pvOnceQuick=once;shot.forceEdit=markup;
        int effective=(fast||once)&&!markup;
        CHECK(!!autoCompleteShot()==effective);
        for(int ctrl=0;ctrl<2;ctrl++){
            modifiers=ctrl?MOD_CONTROL:0;
            CHECK(!textAtRelease()&&!!finishOnRelease()==effective);
            modifiers|=0x4000; // the testKey substitute maps this bit to Space
            int expected=ctrl!=(effective&&text);
            CHECK(!!textAtRelease()==expected&&!!finishOnRelease()==expected);
        }
        CHECK(cfg.v[QUICK]==fast&&cfg.spaceText==text);
    }
    fixture.cmd=MULTI_REGION;CHECK(!textAtRelease());
    fixture.cmd=SCROLL_REGION;CHECK(!textAtRelease());
    modifiers=0;fixture.cmd=SY_REGION;pvOnceQuick=shot.forceEdit=cfg.spaceText=0;
    cfg.v[QUICK]=1;
    puts("S09-01 S09-07 S21-04: quick mode, forced edit, one-shot preference, both Space policies and Ctrl inversion OK");
    for(int r=0;r<=4;r++)for(int x=-1;x<=1;x+=2)for(int y=-1;y<=1;y+=2){
        POINT a={190,220},b={190+x*123,220+y*175};
        POINT c=fitRatio(a,b,r);
        if(!r){CHECK(c.x==b.x&&c.y==b.y);continue;}
        int dx=(c.x-a.x)*x,dy=(c.y-a.y)*y;
        CHECK(dx>0&&dy>0&&dx<=123&&dy<=175&&dx*ratios[r].y==dy*ratios[r].x);
    }
    fixture.left=-W;fixture.top=-220;
    POINT edge=framePoint((POINT){-1,H-221});CHECK(edge.x==W&&edge.y==H);
    fixture.left=fixture.top=0;
    puts("S09-02: free, 1:1, 4:3, 16:9, 9:16 in four directions and last pixel of negative-origin display OK");
}
static void checkPanelGaps(void){
    HANDLE decision=shot.decision;shot.decision=(HANDLE)1;
    cfg.v[FRAME_BUTTONS]=3;cfg.v[QUICK]=1;
    int widths[]={610,798,855,856,857,1024,1191,1192,1193,1251,1252,1366,1920};
    int layouts=0;
    for(int compact=0;compact<=1;compact++)for(int scale=75;scale<=200;scale+=25)
    for(int custom=0;custom<3;custom++)for(unsigned i=0;i<ARRAYSIZE(widths);i++){
        endLaunchBar();cfg.v[COMPACT]=compact;
        for(int id=1;id<=LB_TOOLS;id++)
            if(custom!=2||id==1||(id>=4&&id<=10)||id==18||id==20)lb.order[lb.count++]=id;
        if(custom==1){lb.order[6]=17;lb.order[16]=7;}
        RECT bounds={0,0,widths[i],1080};
        arrangeLaunchBar(bounds,scale);
        CHECK(lb.visible&&lb.box.left>=0&&lb.box.right<=bounds.right);
        if(!custom&&scale==100){
            CHECK((lb.box.bottom==2*lb.gap+lb.step)==(widths[i]>=(compact?856:1192)));
            if(widths[i]>=1302)CHECK(lb.box.right-lb.box.left==(compact?922:1298));
        }
        barMove(NULL,(POINT){0,40});
        int hits=0,rules=0;
        for(int id=1;id<LB_BODY;id++){
            RECT k=lb.key[id],overlap;
            if(IsRectEmpty(&k))continue;
            hits++;
            CHECK(k.left>=lb.box.left&&k.right<=lb.box.right&&k.top>=lb.box.top&&k.bottom<=lb.box.bottom);
            CHECK(barHit((POINT){(k.left+k.right)/2,(k.top+k.bottom)/2})==id);
            for(int prior=1;prior<id;prior++)CHECK(!IntersectRect(&overlap,&k,&lb.key[prior]));
            if(lb.dividerOffset[id]){
                rules++;
                CHECK(barHit((POINT){k.left-lb.dividerOffset[id],(k.top+k.bottom)/2})==LB_BODY);
                CHECK(k.left-lb.dividerOffset[id]>lb.box.left+lb.gap);
                if(custom==1)CHECK(id>LB_TOOLS);
            }
        }
        CHECK(hits==lb.count+7);
        if(!custom&&scale==100&&widths[i]>=1302){
            CHECK(rules==7&&lb.dividerOffset[LB_UNDO]&&!lb.dividerOffset[LB_SETTINGS]);
            CHECK(lb.key[LB_SCALE].right<=lb.key[LB_SETTINGS].left);
            CHECK(lb.key[LB_SETTINGS].right<=lb.key[LB_UNDO].left);
            CHECK(lb.key[LB_MOVE].right<=lb.key[lb.order[0]].left);
        }
        if(!custom&&scale==100&&widths[i]==1366){
            RECT gear=lb.key[LB_SETTINGS],anchor=lb.box;
            POINT p={(gear.left+gear.right)/2,(gear.top+gear.bottom)/2};
            int phase=fixture.phase;
            // earlyMessage reads left clicks from the OS queue, not lParam.
            CHECK(launchInput(NULL,WM_LBUTTONDOWN,p)&&lb.press==LB_SETTINGS);
            CHECK(launchInput(NULL,WM_LBUTTONUP,p));
            CHECK(optionsVisible()&&fixture.phase==phase&&fixture.tool==1);
            boClose(NULL);
            CHECK(EqualRect(&anchor,&lb.box));
            for(int id=1;id<=LB_BODY;id++){
                RECT r=id==LB_BODY?lb.box:lb.key[id];
                earlyMessage(NULL,WM_RBUTTONDOWN,0,MAKELPARAM(r.left,r.top));
                CHECK(optionsVisible()&&fixture.phase==phase&&fixture.tool==1);
                boClose(NULL);
            }
            scaleOpen(NULL);CHECK(scaleVisible());
            earlyMessage(NULL,WM_RBUTTONDOWN,0,MAKELPARAM(p.x,p.y));
            CHECK(optionsVisible()&&!scaleVisible());boClose(NULL);
            hoverBar(NULL,LB_SCALE);
            CHECK(barKey(NULL,VK_TAB)&&lb.hover==LB_SETTINGS);
            CHECK(barKey(NULL,VK_RETURN)&&optionsVisible());
            for(int a=BO_ALL;a<BO_KEYS;a++){
                RECT r=bo.key[a],overlap;
                if(IsRectEmpty(&r))continue;
                CHECK(IntersectRect(&overlap,&r,&bo.box)&&EqualRect(&overlap,&r));
                for(int b=BO_ALL;b<a;b++)CHECK(!IntersectRect(&overlap,&r,&bo.key[b]));
            }
            bo.p.link=TRUE;
            CHECK(optionsKey(NULL,WM_KEYDOWN,VK_TAB)&&bo.tab==BO_CONTRAST);
            CHECK(optionsKey(NULL,WM_KEYDOWN,VK_TAB)&&bo.tab==BO_LINK);
            CHECK(optionsKey(NULL,WM_KEYDOWN,VK_TAB)&&bo.tab==BO_CANCEL);
            boNext(NULL,TRUE);CHECK(bo.tab==BO_LINK);
            CHECK(optionsKey(NULL,WM_KEYDOWN,VK_SPACE)&&!bo.p.link);
            CHECK(optionsKey(NULL,WM_KEYDOWN,VK_TAB)&&bo.tab==BO_RADIUS);
            CHECK(optionsKey(NULL,WM_KEYDOWN,VK_END)&&bo.p.radius==20);
            CHECK(optionsKey(NULL,WM_KEYDOWN,VK_LEFT)&&bo.p.radius==19);
            CHECK(optionsKey(NULL,WM_KEYDOWN,VK_TAB)&&bo.tab==BO_NUMBER);
            CHECK(optionsKey(NULL,WM_KEYDOWN,VK_RETURN)&&bo.editing);
            optionsKey(NULL,WM_CHAR,'5');optionsKey(NULL,WM_CHAR,'0');
            CHECK(optionsKey(NULL,WM_KEYDOWN,VK_TAB)&&bo.p.radius==10&&!bo.editing);
            RECT slider=bo.key[BO_RADIUS];
            POINT start={slider.left,slider.top},finish={slider.right-1,slider.top};
            optionsMouse(NULL,WM_LBUTTONDOWN,start,0);CHECK(bo.p.radius==0);
            optionsMouse(NULL,WM_LBUTTONUP,finish,0);CHECK(bo.p.radius==20);
            boClose(NULL);CHECK(fixture.phase==phase&&fixture.tool==1);
        }
        layouts++;
    }
    endLaunchBar();cfg.v[COMPACT]=0;cfg.v[FRAME_BUTTONS]=0;shot.review=FALSE;
    for(int id=1;id<=LB_TOOLS;id++)lb.order[lb.count++]=id;
    arrangeLaunchBar((RECT){0,0,1152,80},100);
    RECT key=lb.key[1];CHECK(!IsRectEmpty(&key)&&IsRectEmpty(&lb.key[LB_OK]));
    shot.review=TRUE;redrawBarConfirm(NULL);
    // Automatic placement may move the toolbar away from the selection.
    key=lb.key[1];CHECK(!IsRectEmpty(&key));
    CHECK(barHit((POINT){(key.left+key.right)/2,(key.top+key.bottom)/2})==1);
    endLaunchBar();shot.decision=decision;
    printf("Panel: %d layouts, hit targets, dividers, custom order, drag and constrained review OK\n",layouts);
}
static void selectionPlates(void){
    scene();
    Session before=fixture;Settings prefs=cfg;int language=currentLanguage;
    fixture.cmd=SY_REGION;fixture.tool=1;fixture.left=-1920;fixture.top=-200;
    cfg.v[FRAME_BUTTONS]=3;cfg.autoBar=TRUE;shot.down=shot.review=TRUE;
    const int sizes[][2]={{960,540},{1366,768},{1920,1080},{3840,2160}};
    int cases=0;
    for(int lang=0;lang<LANG_COUNT;lang++)for(unsigned j=0;j<ARRAYSIZE(sizes);j++)
    for(int scale=75;scale<=200;scale+=25)for(int compact=0;compact<2;compact++){
        currentLanguage=lang;cfg.v[COMPACT]=compact;endLaunchBar();
        int w=fixture.width=sizes[j][0],h=fixture.height=sizes[j][1];
        lb.desktop=shot.monitor=(RECT){0,0,w,h};shot.tagScale=scale;
        for(int id=1;id<=LB_TOOLS;id++)lb.order[lb.count++]=id;
        arrangeLaunchBar(lb.work=lb.desktop,scale);
        CHECK(lb.visible&&*barLabel(LB_UNDO)&&*barLabel(LB_REDO)&&*barLabel(LB_OK)&&*barLabel(LB_CANCEL));
        shot.start=(POINT){w/4,10};shot.last=(POINT){w*3/4,h/3};shot.mark=selectionMark();
        RECT area=shot.mark.area,part;
        redrawBarConfirm(NULL);
        CHECK(!IntersectRect(&part,&lb.box,&area)&&!IntersectRect(&part,&lb.box,&shot.mark.tag));
        CHECK(!IntersectRect(&part,&area,&shot.mark.tag));
        CHECK(IntersectRect(&part,&shot.mark.tag,&lb.desktop)&&EqualRect(&part,&shot.mark.tag));
        CHECK(EqualRect(&area,&shot.mark.area)&&wcsstr(shot.mark.label,L"×"));
        barMove(NULL,(POINT){lb.box.left,0});refreshSelectionTag(NULL);
        CHECK(!IntersectRect(&part,&lb.box,&shot.mark.tag));
        shot.start=(POINT){0,0};shot.last=(POINT){w,h};shot.mark=selectionMark();
        CHECK(!IntersectRect(&part,&lb.box,&shot.mark.tag));
        CHECK(IntersectRect(&part,&shot.mark.tag,&lb.desktop)&&EqualRect(&part,&shot.mark.tag));
        cases++;
    }
    currentLanguage=language;cfg=prefs;fixture=before;shot.down=shot.review=FALSE;
    shot.mark=(SelectionMark){0};shot.monitor=(RECT){0};shot.tagScale=100;endLaunchBar();
    printf("Selection plates: %d automatic, manual and full-frame cases OK\n",cases);
}
static void propertyMenus(void){
    scene();fixture.cmd=SY_REGION;fixture.tool=1;cfg.v[FRAME_BUTTONS]=3;
    int language=currentLanguage,total=0;
    const int cases[][3]={{320,240,400},{480,320,125},{640,480,175},{768,480,200},
        {1024,768,300},{1366,768,200},{768,480,125},{1920,1080,100},{2560,1440,175},{3840,2160,75}};
    int compact=cfg.v[COMPACT];
    for(int lang=0;lang<LANG_COUNT;lang++)for(unsigned test=0;test<ARRAYSIZE(cases);test++)
    for(int pos=0;pos<3;pos++){
        cfg.v[COMPACT]=pos==2;
        currentLanguage=lang;endLaunchBar();
        for(int id=1;id<=LB_TOOLS;id++)lb.order[lb.count++]=id;
        RECT work={0,0,cases[test][0],cases[test][1]};
        arrangeLaunchBar(work,cases[test][2]);
        CHECK(lb.visible&&lb.layoutScale==cases[test][2]);
        if(pos)barMove(NULL,(POINT){0,pos==1?(work.bottom-lb.box.bottom)/2:work.bottom});
        RECT anchor=lb.box;
        for(int tool=5;tool<=22;tool++){
            if(tool==18)continue;
            markBarLayout(NULL,tool,FALSE);CHECK(!IsRectEmpty(&mbp.box));
            RECT intersection;CHECK(!IntersectRect(&intersection,&mbp.box,&lb.box));
            for(int key=1;key<MBP_LAST;key++){
                if(IsRectEmpty(&mbp.key[key])||key==MBP_HEAD||key==MBP_BOLD)continue;
                MarkStyle style={.alpha=255,.width=5,.size=22,.amount=24};
                for(int tab=0;tab<(mbIsColor(key)?3:1);tab++){
                    mbp.tab=MBP_SPECTRUM+tab;mbOpen(NULL,key,&style);
                    RECT r=mbp.pop,tmp;
                    CHECK(r.left>=0&&r.top>=0&&r.right<=work.right&&r.bottom<=work.bottom);
                    CHECK(!IntersectRect(&tmp,&r,&mbp.box)&&!IntersectRect(&tmp,&r,&lb.box));
                    if(mbIsNumber(key)&&mbp.digitMid>0){
                        RECT field=mbp.key[MBP_VALUE];
                        CHECK(!((field.bottom-field.top+mbp.digitMid)&1));
                        CHECK(field.bottom<mbp.key[MBP_SLIDER].top);
                    }
                    for(int i=MBP_LAST;i<MBP_LIMIT;i++){
                        RECT k=mbp.key[i];if(IsRectEmpty(&k))continue;
                        CHECK(k.left>=r.left&&k.top>=r.top&&k.right<=r.right&&k.bottom<=r.bottom);
                        CHECK(mbHit((POINT){(k.left+k.right)/2,(k.top+k.bottom)/2})==i);
                    }
                    if(key==MBP_STROKE){
                        RECT a=mbp.key[MBP_A];
                        CHECK(markBarMouse(NULL,WM_LBUTTONDOWN,(POINT){a.left,a.top},0,&style));
                        CHECK(markBarMouse(NULL,WM_LBUTTONUP,(POINT){a.right-1,a.top},0,&style));
                        CHECK(style.alpha==255);
                    }
                    mbClose(NULL);total++;
                }
            }
            if(tool==10||tool==19){
                RECT occupied=barStack();
                scaleOpen(NULL);
                CHECK(scaleVisible()&&!IntersectRect(&intersection,&occupied,&zoomPick.box));
                closeScale(NULL);
                boOpen(NULL,(POINT){lb.box.left,lb.box.top});
                CHECK(optionsVisible()&&!IntersectRect(&intersection,&occupied,&bo.box));
                boClose(NULL);
            }
            markBarLayout(NULL,1,FALSE);CHECK(EqualRect(&lb.box,&anchor));
        }
    }
    markBarReset();endLaunchBar();currentLanguage=language;cfg.v[COMPACT]=compact;
    printf("Property popups: %d positions, bounds, hit targets and alpha release OK\n",total);
}
static void panels(void){
    scene();fixture.cmd=SY_REGION;fixture.tool=1;cfg.v[QUICK]=1;
    checkPanelGaps();
    RECT work={0,0,1500,930};
    int layouts=0;
    for(int scale=75;scale<=200;scale+=25)for(int compact=0;compact<=1;compact++)
    for(int review=0;review<=1;review++)for(int buttons=0;buttons<=3;buttons++){
        cfg.v[COMPACT]=compact;cfg.v[FRAME_BUTTONS]=buttons;shot.review=review;
        endLaunchBar();lb.count=22;
        for(int i=0;i<lb.count;i++)lb.order[i]=i+1;
        arrangeLaunchBar(work,scale);
        int expected=buttons?buttons:review?3:0;
        CHECK(lb.visible&&lb.step==MulDiv(compact?28:40,scale,100));
        CHECK(!IsRectEmpty(&lb.key[LB_OK])==!!(expected&1));
        CHECK(!IsRectEmpty(&lb.key[LB_CANCEL])==!!(expected&2));
        CHECK(lb.box.left>=0&&lb.box.right<=work.right&&lb.box.bottom<=work.bottom);
        for(int id=1;id<=22;id++){
            RECT r=lb.key[id];
            CHECK(!IsRectEmpty(&r)&&r.left>=lb.box.left&&r.right<=lb.box.right&&r.bottom<=lb.box.bottom);
            CHECK(barHit((POINT){(r.left+r.right)/2,(r.top+r.bottom)/2})==id);
        }
        layouts++;
    }
    printf("S09-08 S09-10: %d valid layouts, all 22 tools, compact/normal, four modes, quick and review, 75-200%% OK\n",layouts);
    cfg.v[FRAME_BUTTONS]=3;cfg.v[COMPACT]=0;shot.review=TRUE;
    shot.start=(POINT){200,0};shot.last=(POINT){1350,160};
    for(int manual=0;manual<2;manual++)for(int automatic=0;automatic<2;automatic++){
        endLaunchBar();lb.count=1;lb.order[0]=1;arrangeLaunchBar(work,100);
        cfg.autoBar=automatic;lb.manual=manual;
        RECT old=lb.box,key=lb.key[LB_OK],intersection;
        RECT area=selectionRect();CHECK(IntersectRect(&intersection,&area,&old));
        redrawBarConfirm(NULL);
        if(!manual&&automatic){
            CHECK(lb.box.top>area.bottom&&!IntersectRect(&intersection,&area,&lb.box));
            CHECK(lb.key[LB_OK].top-key.top==lb.box.top-old.top);
        }else CHECK(EqualRect(&old,&lb.box)&&EqualRect(&key,&lb.key[LB_OK]));
    }
    puts("S09-09: automatic relocation avoids selection, manual placement and disabled state take precedence OK");
    cfg.v[SCALE]=150;cfg.v[TOOLBAR]=90;
    for(int linked=0;linked<2;linked++){
        cfg.v[TOOLBAR_LINKED]=linked;beginLaunchBar();
        CHECK(lb.visible&&lb.layoutScale==(linked?150:90));
    }
    fixture.cmd=SCROLL_REGION;fixture.tool=14;beginLaunchBar();
    CHECK(lb.count==1&&lb.order[0]==1&&fixture.tool==1&&IsRectEmpty(&lb.key[LB_UNDO]));
    fixture.cmd=SY_REGION;cfg.v[SCALE]=cfg.v[TOOLBAR]=100;
    endLaunchBar();
    puts("S09-11 S13-05: linked and independent scales, scrolling locks rectangular selection and omits annotation history OK");
}
static void richText(void){
    for(int t=10;t<=11;t++){
        scene();Mark *m=shape(t,210,155,92,42);
        CHECK(m&&ed.text);
        changeText(L"Первая");
        CHECK(textInput(NULL,WM_CHAR,L' '));changeText(L"строка");
        modifiers=MOD_SHIFT;CHECK(textInput(NULL,WM_KEYDOWN,VK_RETURN)&&ed.text);modifiers=0;
        changeText(L"下一行");
        CHECK(textInput(NULL,WM_KEYDOWN,VK_RETURN)&&!ed.text);
        CHECK(m->text&&!wcscmp(m->text,L"Первая строка\n下一行"));
        CHECK(recordDelta(ed.pick.focus-1,FALSE,FALSE));enterText(m);changeText(L"discard");
        CHECK(textInput(NULL,WM_KEYDOWN,VK_ESCAPE)&&!ed.text);
        CHECK(ed.n==1&&ed.list[0].text&&!wcscmp(ed.list[0].text,L"Первая строка\n下一行"));
    }
    puts("S20-05 S21-06: text and callout, Unicode with space, Shift+Enter, commit and Esc restore OK");
    scene();Mark *src=shape(5,65,92,88,40);
    src->style.stroke=RGB(18,113,247);shortcut(MOD_CONTROL|MOD_ALT,'C');CHECK(ed.hasSample);
    Mark *dst=shape(5,300,140,116,52);dst->style.stroke=RGB(177,103,1);
    POINT a=dst->a,b=dst->b;
    shortcut(MOD_CONTROL|MOD_ALT,'V');
    CHECK(dst->style.stroke==RGB(18,113,247)&&dst->a.x==a.x&&dst->a.y==a.y&&dst->b.x==b.x&&dst->b.y==b.y);
    shortcut(MOD_CONTROL,'Z');CHECK(ed.list[1].style.stroke==RGB(177,103,1));
    shortcut(MOD_CONTROL,'Y');CHECK(ed.list[1].style.stroke==RGB(18,113,247));
    puts("S20-21: copy and paste style preserve geometry, undo and redo OK");
}
static void clickEndpoint(void){
    RECT button=mbp.key[MBP_HEAD];
    POINT p={(button.left+button.right)/2,(button.top+button.bottom)/2};
    CHECK(!IsRectEmpty(&button)&&mbHit(p)==MBP_HEAD);
    CHECK(propsMouse(NULL,WM_LBUTTONDOWN,p,0)&&propsMouse(NULL,WM_LBUTTONUP,p,0));
    CHECK(!mbp.pressed&&!mbp.menu);
}
static void endpoints(void){
    scene();shortcut(MOD_SHIFT,'A');CHECK(studioTool()==7&&mbp.tool==7);
    MarkStyle before=*activeStyle();activeStyle()->width=5;styleApplied(before);
    clickEndpoint();CHECK(studioTool()==8&&mbp.tool==8);
    before=*activeStyle();activeStyle()->width=9;styleApplied(before);
    clickEndpoint();CHECK(studioTool()==7&&activeStyle()->width==5);
    shortcut(0,'A');CHECK(studioTool()==8&&activeStyle()->width==9);
    Mark *m=shape(8,100,120,210,145);
    POINT a=m->a,b=m->b;
    studioChoose(NULL,4);setFocusMark(NULL,1);
    CHECK(makeScratch(&other,lb.desktop,NULL));memcpy(other.c.pixels,pixels(),sizeof(source));
    clickEndpoint();
    CHECK(ed.list[0].tool==7&&ed.list[0].style.width==9&&studioTool()==4);
    CHECK(ed.list[0].a.x==a.x&&ed.list[0].a.y==a.y&&ed.list[0].b.x==b.x&&ed.list[0].b.y==b.y);
    CHECK(memcmp(other.c.pixels,pixels(),sizeof(source))&&ed.style[7].width==5&&ed.style[8].width==9);
    undoMark(NULL,FALSE);CHECK(ed.list[0].tool==8&&!memcmp(other.c.pixels,pixels(),sizeof(source)));
    undoMark(NULL,TRUE);CHECK(ed.list[0].tool==7&&mbp.tool==7);
    clickEndpoint();CHECK(ed.list[0].tool==8&&!memcmp(other.c.pixels,pixels(),sizeof(source)));
    ed.list[0].locked=TRUE;int cursor=ed.cursor;
    clickEndpoint();CHECK(ed.list[0].tool==8&&ed.cursor==cursor);
    puts("S20-04: Line and Arrow with independent width, endpoint toggle, locked layer, unchanged geometry and pixel-identical undo OK");
}
static void panCanvas(void){
    scene();fixture.cmd=SY_REGION;fixture.phase=PRESENTED;
    POINT start={360,244},dragged={240,184},outside={-9999,19999};
    modifiers=0x4000;
    CHECK(!pvPanInput(NULL,WM_LBUTTONDOWN,start));
    shot.review=shot.down=TRUE;
    shot.start=(POINT){120,100};shot.last=(POINT){670,390};
    CHECK(spaceReadsArea()&&!pvPanInput(NULL,WM_LBUTTONDOWN,start));
    RECT crop=selectionRect();int percent=currentPercent(),cursor=ed.cursor;
    changeView(NULL,3,start,0,0);
    POINT origin=ed.pan;
    CHECK(pvCanPan()&&!spaceReadsArea());
    ed.text=TRUE;CHECK(!pvPanInput(NULL,WM_LBUTTONDOWN,start));ed.text=FALSE;
    modifiers|=MOD_CONTROL;CHECK(!pvPanInput(NULL,WM_LBUTTONDOWN,start));modifiers=0x4000;
    CHECK(pvPanInput(NULL,WM_LBUTTONDOWN,start));
    CHECK(pvPanInput(NULL,WM_MOUSEMOVE,dragged)&&ed.pan.x==origin.x+40&&ed.pan.y==origin.y+20);
    CHECK(pvPanInput(NULL,WM_MOUSEMOVE,outside)&&ed.pan.x==W-W/3&&ed.pan.y==0);
    CHECK(pvPanInput(NULL,WM_MOUSEMOVE,dragged)&&ed.pan.x==origin.x+40&&ed.pan.y==origin.y+20);
    pvPanUndo(NULL);CHECK(pvPanInput(NULL,WM_LBUTTONUP,dragged)&&!ed.dragView);
    CHECK(ed.pan.x==origin.x&&ed.pan.y==origin.y&&ed.cursor==cursor&&currentPercent()==percent);
    RECT after=selectionRect();CHECK(EqualRect(&crop,&after));
    EditorShortcut rows[32];
    int count=editorShortcuts(rows);BOOL hint=FALSE;
    CHECK(count>0&&count<=32);
    for(int i=0;i<count;i++)if(!wcscmp(rows[i].key,L"Space")&&!wcscmp(rows[i].label,pvPanLabel()))hint=TRUE;
    CHECK(hint);
    shortcut(MOD_CONTROL,'0');CHECK(!pvCanPan()&&spaceReadsArea());
    shot.down=shot.review=FALSE;projectView=(RECT){0,0,520,390};modifiers=0x4000;
    CHECK(pvCanPan()&&pvPanInput(NULL,WM_LBUTTONDOWN,start));modifiers=0;
    CHECK(pvPanInput(NULL,WM_LBUTTONUP,dragged)&&!ed.dragView);
    CHECK(ed.pan.x==120&&ed.pan.y==60&&ed.cursor==cursor&&currentPercent()==percent&&!ed.modified);
    projectView=(RECT){0};
    puts("S21-07: Space+drag at 3x, edge clamping, Esc undo, F1, 1x frame OCR and project panning preserve crop, history and export size OK");
}
static void checkCaptionGroup(HDC dc,RECT box,TEXTMETRICW tm,LPCWSTR const *words,int count){
    int axis=captionGroup(dc,box.bottom-box.top,words,count);
    CHECK(axis>0&&axis<box.bottom-box.top);
    int high=INT_MAX,low=INT_MIN;
    for(int i=0;i<count;i++){
        RECT a=captionInkRect(dc,box,words[i],TRUE,axis);
        int top=a.top+(a.bottom-a.top-tm.tmHeight)/2;
        CHECK(top+tm.tmAscent==box.top+axis);
        const CaptionMetric *m=captionMeasure(dc,words[i]);
        CHECK(m&&top+m->blank>=box.top&&a.bottom<=box.bottom);
        int offset=top*64+m->centre-(box.top+box.bottom)*32;
        high=min(high,offset);low=max(low,offset);
    }
    CHECK(high<=64&&low>=-64);
}
static void captionAlignment(void){
    HDC dc=CreateCompatibleDC(NULL);CHECK(dc);
    PreviewMetrics saved=pvStyle;int lang=currentLanguage;
    pvStyle=pvInitialMetrics();
    const int textSizes[]={8000,9500,12500};
    for(unsigned size=0;size<ARRAYSIZE(textSizes);size++)for(int scale=75;scale<=200;scale+=25){
        pvStyle.values[pvUI_text]=textSizes[size];
        HFONT font=captureFont(MulDiv(14,scale,100),CAP_ACTION);CHECK(font);
        HGDIOBJ old=SelectObject(dc,font);TEXTMETRICW tm;CHECK(GetTextMetricsW(dc,&tm));
        for(currentLanguage=0;currentLanguage<LANG_COUNT;currentLanguage++){
            LPCWSTR text=boLabel(BO_APPLY);
            RECT outer={17,11,360,11+tm.tmHeight+24},a=captionAxis(dc,outer,text);
            LPCWSTR tools[]={boLabel(BO_ALL),boLabel(BO_BASIC),boLabel(BO_RESET)};
            LPCWSTR actions[]={boLabel(BO_CANCEL),text};
            LPCWSTR tabs[]={mbLabel(MBP_SPECTRUM),mbLabel(MBP_PALETTE),mbLabel(MBP_CHANNELS)};
            checkCaptionGroup(dc,outer,tm,tools,3);
            checkCaptionGroup(dc,outer,tm,actions,2);
            checkCaptionGroup(dc,outer,tm,tabs,3);
            int centre=captionSample(dc,font,text,lstrlenW(text),tm.tmHeight,NULL);
            CHECK(centre>0&&a.top>=outer.top&&a.bottom<=outer.bottom);
            int top=a.top+(a.bottom-a.top-tm.tmHeight)/2;
            CHECK(abs(top*64+centre-(outer.top+outer.bottom)*32)<=32);
            RECT b=captionAxis(dc,outer,L"1 × 1"),c=captionAxis(dc,outer,L"3840 × 2160");
            CHECK(EqualRect(&b,&c));
            outer.bottom=outer.top+tm.tmHeight;
            a=captionAxis(dc,outer,text);CHECK(EqualRect(&outer,&a));
            // The line box may overhang the top only where there is no ink.
            LPCWSTR heading=scaleHeading();
            const CaptionMetric *m=captionMeasure(dc,heading);
            a=captionInkRect(dc,outer,heading,TRUE,0);
            CHECK(m&&a.top+m->blank>=outer.top&&a.bottom<=outer.bottom);
            if(m->centre>=tm.tmHeight*32&&m->blank>1)
                CHECK(abs((a.top-outer.top)*64+m->centre-tm.tmHeight*32)<=32);
        }
        SelectObject(dc,old);DeleteObject(font);
    }
    // A reflow may destroy and recreate the popup font many times. GDI
    // sometimes returns an earlier handle with different metrics.
    for(int i=0;i<1024;i++){
        HFONT f=CreateFontW(-(12+(i/255)*3),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        CHECK(f);
        HGDIOBJ prior=SelectObject(dc,f);
        TEXTMETRICW tm;
        const CaptionMetric *m=captionMeasure(dc,L"−");
        CHECK(m&&GetTextMetricsW(dc,&tm)&&m->line==tm.tmHeight);
        SelectObject(dc,prior);DeleteObject(f);
    }
    DeleteDC(dc);pvStyle=saved;currentLanguage=lang;
    puts("Caption centring, shared baselines, tight bounds and stable digits at 3 text sizes, 6 scales and 6 languages OK");
}
static void captureStyles(void){
    scene();
    PreviewMetrics saved=pvStyle;Settings prefs=cfg;Session session=fixture;
    int language=currentLanguage,total=0;
    cfg.v[FRAME_BUTTONS]=3;cfg.v[SCALE]=125;cfg.v[TOOLBAR]=90;
    cfg.v[TOOLBAR_LINKED]=1;CHECK(captureScale(144)==188);
    cfg.v[TOOLBAR_LINKED]=0;CHECK(captureScale(144)==135);
    fixture.cmd=SY_REGION;fixture.tool=1;fixture.width=1920;fixture.height=1080;
    shot.start=(POINT){40,38};shot.last=(POINT){1161,737};shot.down=TRUE;
    RECT crop=selectionRect();int output=currentPercent();
    for(int profile=0;profile<3;profile++){
        pvStyle=pvInitialMetrics();
        if(profile){
            BOOL big=profile==2;
            pvStyle.values[pvUI_density]=big?12000:8000;
            pvStyle.values[pvUI_step]=big?5000:3100;
            pvStyle.values[pvUI_icon]=big?2400:1200;
            pvStyle.values[pvUI_radius]=big?1800:0;
            pvStyle.values[pvUI_text]=big?12500:8000;
        }
        CHECK(captureStep(FALSE)==(profile==0?40:profile==1?32:52));
        CHECK(captureIcon(100,40)==(profile==0?16:profile==1?12:24));
        CHECK(captureRadius(100,24)==(profile==0?8:profile==1?0:18));
        for(int lang=0;lang<LANG_COUNT;lang++)for(int compact=0;compact<2;compact++)
        for(int scale=75;scale<=200;scale+=25){
            endLaunchBar();currentLanguage=lang;cfg.v[COMPACT]=compact;
            shot.monitor=lb.desktop=(RECT){0,0,1920,1080};
            for(int i=1;i<=LB_TOOLS;i++)lb.order[lb.count++]=i;
            arrangeLaunchBar(lb.desktop,scale);
            CHECK(lb.visible&&lb.icon>0&&lb.icon<=lb.step-2*lb.gap);
            CHECK(captureMonitorScale(lb.desktop,96)==lb.tipScale);
            CHECK(captureMonitorScale((RECT){1920,0,3840,1080},144)==135);
            EditorBand a={0},b={0};shot.review=FALSE;editorBounds(&a);
            shot.review=TRUE;editorBounds(&b);
            CHECK(a.dpi==b.dpi&&a.dpi==lb.tipScale);
            RECT after=selectionRect();CHECK(EqualRect(&crop,&after)&&currentPercent()==output);
            total++;
        }
    }
    pvStyle=pvInitialMetrics();
    CHECK(pvButtonRadius(&pvStyle,80,36,7)==7);
    for(int pct=0;pct<=100;pct+=5){
        pvStyle.values[pvUI_buttonRound]=pct*100;
        CHECK(pvButtonRadius(&pvStyle,80,36,7)==(36*pct+100)/200);
        CHECK(pvButtonRadius(&pvStyle,24,48,7)==(24*pct+100)/200);
    }
    pvStyle=saved;cfg=prefs;fixture=session;currentLanguage=language;
    endLaunchBar();editorBarReset();shot.down=shot.review=FALSE;
    printf("M1: %d scale, density, icon and radius combinations; crop and export unchanged OK\n",total);
}
static void paletteSurfaces(void){
    COLORREF bg=RGB(250,250,251),ink=RGB(38,39,43),accent=RGB(87,91,198);
    COLORREF automatic=RGB(239,239,240);
    PvPanelColors p=pvPanelTheme(bg,ink,automatic,accent,10000,TRUE,FALSE);
    CHECK(p.resolved&&p.paper==bg&&p.card==RGB(253,253,254)&&p.ink==ink);
    p=pvPanelTheme(bg,ink,automatic,accent,10000,TRUE,TRUE);
    CHECK(!p.resolved&&p.card==automatic);
    p=pvPanelTheme(RGB(255,255,255),ink,automatic,accent,14500,TRUE,FALSE);
    CHECK(p.resolved&&p.paper==RGB(251,251,251)&&p.card==RGB(255,255,255));
    p=pvPanelTheme(bg,ink,bg,accent,10000,TRUE,FALSE);
    CHECK(!p.resolved&&p.card==bg);
    p=pvPanelTheme(bg,ink,automatic,accent,10000,FALSE,FALSE);
    CHECK(!p.resolved&&p.card==automatic);
    p=pvPanelTheme(RGB(16,17,20),RGB(242,242,243),RGB(29,30,33),RGB(156,159,255),10000,FALSE,FALSE);
    CHECK(p.resolved&&p.paper==RGB(25,26,34)&&p.card==RGB(32,33,43)&&p.ink==RGB(242,242,248));
}
int wmain(void){
    testing=TRUE;inst=GetModuleHandleW(NULL);CHECK(paths()&&loadIcons());
    for(unsigned i=0;i<W*H;i++)source[i]=0xff457f98;
    releaseRules();panels();richText();endpoints();panCanvas();propertyMenus();selectionPlates();captureStyles();
    captionAlignment();paletteSurfaces();immutableEffects();
    studioEnd();dropScratch(&result);dropScratch(&other);
    return 0;
}
