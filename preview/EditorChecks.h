// Runs at the end of the native fixture with fake keyboard state and an
// in-memory frame. No worker, capture window or global input is started.
static void previewEditorChecks(void){
    scene();fixture.phase=PRESENTED;cfg.v[EXPORT_SCALE]=100;ed.scale=100;
    shortcut(0,'E');
    CHECK(studioTool()==18&&!wcscmp(barIds[17],L"SmartEraser"));
    shortcut(0,'V');
    CHECK(studioTool()==4);
    puts("S20-10 ok | E selects SmartEraser in native editor; V switches back to Select");
    POINT point={300,190};ed.mouseKnown=TRUE;ed.mouse=point;
    CHECK(viewWheel(NULL,point,WHEEL_DELTA,MK_CONTROL));
    CHECK(viewScale()==2&&currentPercent()==100);
    lb.key[LB_SCALE]=(RECT){105,8,173,40};
    POINT scale={125,20};
    CHECK(!scaleWheel(NULL,scale,WHEEL_DELTA));
    modifiers=MOD_ALT;CHECK(!scaleWheel(NULL,point,WHEEL_DELTA));
    CHECK(scaleWheel(NULL,scale,WHEEL_DELTA)&&currentPercent()==150&&viewScale()==2);
    CHECK(scaleWheel(NULL,scale,-WHEEL_DELTA)&&currentPercent()==100&&viewScale()==2);
    modifiers=0;shortcut(MOD_CONTROL,'0');CHECK(viewScale()==1);
    puts("S21-02 ok | Ctrl wheel zoom, Alt wheel over export control, independent reset");
    lb.key[LB_MOVE]=(RECT){73,8,100,40};
    POINT mouse={80,22},end={105,100};RECT previous=lb.box;
    shortcut(0,'H');CHECK(lb.hidden&&!barHit(mouse));
    shortcut(0,'H');CHECK(!lb.hidden&&barHit(mouse)==LB_MOVE);
    CHECK(launchInput(NULL,WM_LBUTTONDOWN,mouse)&&lb.drag);
    CHECK(launchInput(NULL,WM_MOUSEMOVE,end));
    CHECK(launchInput(NULL,WM_LBUTTONUP,end)&&!lb.drag&&lb.manual);
    CHECK(lb.box.left==previous.left+25&&lb.box.top==previous.top+78&&barHit(end)==LB_MOVE);
    CHECK(optionsMouse(NULL,WM_RBUTTONDOWN,end,0)&&optionsVisible());
    CHECK(optionsKey(NULL,WM_KEYDOWN,VK_ESCAPE)&&!optionsVisible());
    CHECK(optionsKey(NULL,WM_KEYUP,VK_ESCAPE));
    puts("S21-03 ok | H, drag bar, right click options, Esc");
    shot.bgra=NULL;studioEnd();endLaunchBar();
    HANDLE done=CreateEventW(NULL,TRUE,FALSE,NULL);CHECK(done);
    for(int accept=0;accept<2;accept++){
        Session session={.left=-1920,.top=-100,.width=1920,.height=1080,.phase=PRESENTED,.cmd=SY_REGION};
        shot.ctl=&session;shot.decision=done;
        shot.quick=shot.haveFrame=TRUE;shot.down=shot.review=FALSE;
        lastDesktop=frameDesktop();lastRegion=(RECT){10,20,110,85};ResetEvent(done);
        session.left=0;CHECK(!reviewFrame(NULL,'R',0));
        session.left=-1920;CHECK(reviewFrame(NULL,'R',0)&&shot.review&&session.phase==DRAGGING);
        CHECK(shot.start.x==10&&shot.start.y==20&&shot.last.x==110&&shot.last.y==85);
        CHECK(reviewFrame(NULL,VK_RETURN,1L<<30)&&session.phase==DRAGGING);
        if(accept){
            CHECK(reviewFrame(NULL,VK_RETURN,0)&&session.phase==CROPPED);
            CHECK(session.x==10&&session.y==20&&session.w==100&&session.h==65);
        }else{
            earlyMessage(NULL,WM_KEYDOWN,VK_ESCAPE,0);
            CHECK(session.phase==CANCELLED);
        }
        CHECK(WaitForSingleObject(done,0)==WAIT_OBJECT_0);
        shot.ctl=NULL;shot.decision=NULL;shot.quick=shot.haveFrame=FALSE;
    }
    SetRectEmpty(&lastRegion);CloseHandle(done);
    puts("S21-05 ok | restore same desktop only, Esc, ignore held Enter, commit rectangle");
}
