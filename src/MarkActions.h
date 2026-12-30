#pragma once
#include "MarkInput.h"
#include "MarkGroup.h"
#include "MarkTransform.h"
#include "MarkMenu.h"
static BOOL addMark(HWND w,int tool,POINT p){
    if(ed.n==MAX_MARKS||!studioPrepare()||!startPaint()){
        studioNotice(currentLanguage?L"Unable to add another object":L"Не удалось добавить ещё один объект");
        return FALSE;
    }
    if(tool==13)return imageAt(w,p,FALSE);
    if(tool==14&&(!ed.clone||GetKeyState(VK_CONTROL)<0)){
        ed.clone=TRUE;ed.source=p;barRedraw(w,lb.desktop);return TRUE;
    }
    Mark m={.tool=tool,.style=ed.style[tool],.a=p,.b=p,.src=ed.source};
    if(tool==12||tool==15||tool==16){
        if(tool==12){
            m.number=1;
            for(int i=0;i<ed.n;i++)if(ed.list[i].tool==12)m.number=max(m.number,ed.list[i].number+1);
        }
        SIZE d=tool==12?ed.measure(&m):symbolSize(&m.style,tool);
        if(tool!=16){m.a.x-=d.cx/2;m.a.y-=d.cy/2;}
        m.b=(POINT){m.a.x+max(8,d.cx),m.a.y+max(8,d.cy)};
    }else if(textTool(tool)){
        fitMarkText(&m);enterText(&m);
    }else if(tool==9){
        POINT*pts=NULL;int cap=0;
        if(!pushPoint(&pts,&m.count,&cap,p))return FALSE;
        m.points=pts;ed.penCap=cap;
    }
    if(tool==22)for(int i=0;i<ed.n;i++)if(ed.list[i].tool==22){m.style.amount=ed.list[i].style.amount;break;}
    if(!recordDelta(ed.n,TRUE,FALSE)){releaseMark(&m);ed.text=FALSE;return FALSE;}
    ed.list[ed.n++]=m;
    // The first spotlight dims the entire canvas even before the mouse moves.
    if(tool==22)dirtyMark(&m);
    ed.start=p;setFocusMark(w,ed.n);finishChange();
    if(tool!=12&&tool!=15&&tool!=16&&!textTool(tool))ed.action=M_NEW;
    return TRUE;
}
static void lassoPoint(HWND w,POINT p,BOOL final){
    if(!pushPoint(&ed.path,&ed.pathN,&ed.pathCap,p))return;
    ed.shapeBase.left=min(ed.shapeBase.left,p.x);ed.shapeBase.top=min(ed.shapeBase.top,p.y);
    ed.shapeBase.right=max(ed.shapeBase.right,p.x);ed.shapeBase.bottom=max(ed.shapeBase.bottom,p.y);
    shot.start=(POINT){ed.shapeBase.left,ed.shapeBase.top};shot.last=(POINT){ed.shapeBase.right,ed.shapeBase.bottom};
    if(final){
        ed.action=0;
        if(ed.pathN<3||shot.last.x-shot.start.x<3||shot.last.y-shot.start.y<3){
            shot.down=shot.review=FALSE;ed.kind=1;InterlockedExchange(&shot.ctl->phase,PRESENTED);
        }else if(finishOnRelease()){
            fitLasso(ed.shapeBase);dragDone();return;
        }else{
            if(autoCompleteShot()&&!renderSource&&nativeFrame())guideUses=2;
            shot.review=TRUE;
        }
    }
    invalidateMark(w);barRedraw(w,ed.shapeBase);
}
static void movingMark(HWND w,UINT msg,POINT p){
    if(ed.action==M_LASSO){lassoPoint(w,p,msg==WM_LBUTTONUP);return;}
    BOOL shift=GetKeyState(VK_SHIFT)<0,up=msg==WM_LBUTTONUP;
    if(ed.action==M_MARQUEE){
        ed.marquee=(RECT){min(p.x,ed.start.x),min(p.y,ed.start.y),max(p.x,ed.start.x),max(p.y,ed.start.y)};
        pickRegion(w,ed.marquee,FALSE);barRedraw(w,lb.desktop);
        if(up)endTransform(w);
        return;
    }
    if(ed.action!=M_NEW){
        transformPick(w,p,shift,GetKeyState(VK_CONTROL)<0,FALSE);
        if(up)endTransform(w);
        return;
    }
    Mark*m=focusedMark();if(!m)return;
    dirtyMark(m);
    if(m->tool==9){
        POINT*pts=(POINT*)m->points;pushPoint(&pts,&m->count,&ed.penCap,p);m->points=pts;
        // Undo owns the finished path when the stroke is removed. Drop
        // the growth reserve now so its stored size tracks the point count.
        if(up&&m->count>0&&ed.penCap>m->count){
            POINT *trimmed=realloc(pts,(size_t)m->count*sizeof(POINT));
            if(trimmed){m->points=trimmed;ed.penCap=m->count;}
        }
    }else if(shift)p=lineMark(m)?angleStep(ed.start,p):fitRatio(ed.start,p,1);
    m->b=p;
    if(up){
        if(m->tool!=9){
            if(p.x==ed.start.x&&p.y==ed.start.y){m->b.x+=lineMark(m)?60:72;m->b.y+=lineMark(m)?0:44;}
            if(!lineMark(m)){
                RECT r=markBox(m);m->a=(POINT){r.left,r.top};m->b=(POINT){max(r.left+2,r.right),max(r.top+2,r.bottom)};
            }
        }
        ed.action=0;dirtyPick();finishChange();
    }
    dirtyMark(m);
}
static BOOL studioMouse(HWND w,UINT msg,POINT p){
    if(!inStudio())return FALSE;
    if(ed.action){movingMark(w,msg,p);return TRUE;}
    if(shot.grip||(shot.down&&!shot.review))return FALSE;
    int t=studioTool();
    if(msg==WM_LBUTTONDOWN)leaveText(w,FALSE);
    int grip=pickGrip(p),selected=hitObject(p);
    BOOL hit=selected&&(t<=4||ed.pick.mask[selected-1]||GetKeyState(VK_CONTROL)<0);
    if(msg==WM_MOUSEMOVE){
        if(grip&&selectionCursor(p))return TRUE;
        if(hit){setFrameCursor(GRIP_MOVE);return TRUE;}
        if(t==4&&lockedAt(p)){SetCursor(LoadCursorW(NULL,IDC_NO));return TRUE;}
        if(t>3){setFrameCursor(0);return TRUE;}
        return FALSE;
    }
    if(msg!=WM_LBUTTONDOWN)return t>3;
    ULONGLONG now=GetTickCount64();
    BOOL again=ed.lastClick&&now-ed.lastClick<=GetDoubleClickTime()&&grip==ed.lastGrip&&ed.lastFocus==selected&&
        abs(p.x-ed.click.x)*viewScale()<=GetSystemMetrics(SM_CXDOUBLECLK)&&
        abs(p.y-ed.click.y)*viewScale()<=GetSystemMetrics(SM_CYDOUBLECLK);
    ed.lastClick=now;ed.click=p;ed.lastGrip=grip;ed.lastFocus=selected;
    if(grip){
        if(again&&grip==HANDLE_TURN)resetAngle(w);
        else startMove(w,0,grip,p,FALSE);
        return TRUE;
    }
    if(t==4&&GetKeyState(VK_SHIFT)<0){
        if(selected&&isLayer(ed.list+selected-1))togglePick(w,selected);
        else{
            ed.action=M_MARQUEE;ed.downPick=ed.pick;ed.start=p;
            ed.marquee=(RECT){p.x,p.y,p.x,p.y};
        }
        return TRUE;
    }
    if(hit){
        if(again&&textTool(ed.list[selected-1].tool)){
            setFocusMark(w,selected);
            if(recordDelta(selected-1,FALSE,FALSE))enterText(focusedMark());
            return TRUE;
        }
        startMove(w,selected,GRIP_MOVE,p,GetKeyState(VK_MENU)<0);return TRUE;
    }
    if(t>=5){addMark(w,t,p);return TRUE;}
    setFocusMark(w,0);
    if(t==4)return TRUE;
    if(shot.review&&gripAt(selectionRect(),p))return FALSE;
    if(ed.kind>1&&ed.kind!=t)barRedraw(w,selectionRect());
    ed.kind=t;ed.pathN=ed.shapeN=0;
    if(t==3){
        ed.action=M_LASSO;shot.review=FALSE;shot.down=TRUE;
        ed.shapeBase=(RECT){p.x,p.y,p.x,p.y};
        InterlockedExchange(&shot.ctl->phase,DRAGGING);lassoPoint(w,p,FALSE);return TRUE;
    }
    return FALSE;
}
static BOOL studioKey(HWND w,UINT msg,WPARAM key,LPARAM flags){
    if(!inStudio()||ed.modal)return FALSE;
    if(msg==WM_KEYUP||msg==WM_SYSKEYUP||!(flags&(1L<<30)))ed.repeatKey=0;
    if(key==VK_ESCAPE&&(msg==WM_KEYUP||msg==WM_SYSKEYUP)&&ed.consumedEsc){ed.consumedEsc=FALSE;return TRUE;}
    if(msg!=WM_KEYDOWN&&msg!=WM_SYSKEYDOWN&&msg!=WM_CHAR)return FALSE;
    MarkStyle before=*activeStyle();
    if(!ed.action&&markBarKey(w,msg,key,activeStyle())){
        if(key==VK_ESCAPE)ed.consumedEsc=TRUE;
        // Preview a valid partial HEX value without consuming an undo slot
        // or discarding the redo branch. Commit only on acceptance.
        if(mbp.menu&&mbp.focus==MBP_HEX){
            if(!ed.hexEdit)ed.hexOriginal=before;
            ed.hexEdit=TRUE;
            if(!*mbp.input)*activeStyle()=ed.hexOriginal;
            dirtyMark(focusedMark());return TRUE;
        }
        if(ed.hexEdit){
            ed.hexEdit=FALSE;
            if(key==VK_ESCAPE){
                *activeStyle()=ed.hexOriginal;dirtyMark(focusedMark());return TRUE;
            }
            before=ed.hexOriginal;
        }
        styleApplied(before);return TRUE;
    }
    if(ed.hexEdit){ed.hexEdit=FALSE;styleApplied(ed.hexOriginal);}
    if(msg==WM_KEYDOWN&&GetKeyState(VK_CONTROL)<0&&(key=='S'||(key=='E'&&inProject()))){
        if(!(flags&(1L<<30))&&!ed.action&&!shot.grip&&!lb.press&&(!shot.down||shot.review)){
            leaveText(w,FALSE);saveDocument(w,key=='E');
        }
        return TRUE;
    }
    if(textInput(w,msg,key))return TRUE;
    if(msg==WM_CHAR)return TRUE;
    if(!inProject()&&msg==WM_KEYDOWN&&!lb.press&&!mbp.menu&&GetKeyState(VK_CONTROL)>=0&&(key=='M'||key=='H')){
        if(flags&(1L<<30))return TRUE;
        if(key=='H'){
            lb.hidden=!lb.hidden;hoverBar(w,0);barRedraw(w,lb.box);
        }else assist.inverted=!assist.inverted;
        POINT p=ed.mouse;
        if(!ed.mouseKnown&&GetCursorPos(&p))p=framePoint(p);
        assistMove(w,p,viewScale()==1&&!barHit(p)&&studioTool()<=3&&!ed.action,!shot.down&&!ed.n&&studioTool()==1);
        return TRUE;
    }
    if(ed.action||shot.grip||lb.press||(shot.down&&!shot.review))return key!=VK_ESCAPE;
    if(key==VK_RETURN&&(flags&(1L<<30)))return TRUE;
    BOOL ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
    int t=studioTool();BOOL alt=GetKeyState(VK_MENU)<0;
    if(ctrl&&alt&&(key=='C'||key=='V')){editCommand(w,key=='C'?MC_SAMPLE:MC_PASTE);return TRUE;}
    if(ctrl&&key=='V'){
        POINT p=ed.mouseKnown?viewPoint(ed.mouse):shot.start;imageAt(w,p,TRUE);return TRUE;
    }
    if(ctrl&&(key=='Z'||key=='Y')){undoMark(w,key=='Y'||shift);return TRUE;}
    if(ctrl&&(key==VK_OEM_PLUS||key==VK_ADD||key==VK_OEM_MINUS||key==VK_SUBTRACT||key=='0'||key==VK_NUMPAD0)){
        int z=key=='0'||key==VK_NUMPAD0?1:viewScale()+(key==VK_OEM_PLUS||key==VK_ADD?1:-1);
        RECT viewport=inProject()?projectView:lb.desktop;
        changeView(w,z,(POINT){viewport.right/2,viewport.bottom/2},0,0);return TRUE;
    }
    if(ctrl&&key=='A'){studioChoose(w,4);pickRegion(w,lb.desktop,TRUE);return TRUE;}
    if(ctrl&&key=='L'){lockPick(w,shift);return TRUE;}
    if(ctrl&&(key==VK_OEM_4||key==VK_OEM_6)){orderPick(w,key==VK_OEM_6,shift);return TRUE;}
    if(ed.pick.count){
        if(key==VK_ESCAPE){ed.consumedEsc=TRUE;setFocusMark(w,0);return TRUE;}
        if(key==VK_DELETE||key==VK_BACK){removeSelected(w);return TRUE;}
        if(ctrl&&key=='D'){duplicatePick(w,12,12);return TRUE;}
        if(key>=VK_LEFT&&key<=VK_DOWN){
            int step=shift?10:1;
            moveKeys(step*((key==VK_RIGHT)-(key==VK_LEFT)),step*((key==VK_DOWN)-(key==VK_UP)),ed.repeatKey==key,key);
            return TRUE;
        }
    }
    if(msg==WM_SYSKEYDOWN&&!ctrl&&!shift&&!mbp.menu&&
       ((key>='1'&&key<='8')||(key>=VK_NUMPAD1&&key<=VK_NUMPAD8))){
        int digit=key>=VK_NUMPAD1?(int)(key-VK_NUMPAD0):(int)(key-'0');
        scaleChoose(w,100*digit);return TRUE;
    }
    if(!ctrl&&key=='R'&&!shot.down){ed.kind=1;studioChoose(w,1);assistMove(w,shot.pointer,FALSE,FALSE);return FALSE;}
    if(!ctrl&&!(shot.down&&!shot.review)){
        int id=key=='V'?4:key=='T'?10:key=='P'?9:key=='A'?8:key=='E'?18:key=='B'?19:key=='S'?1:0;
        if(id){studioChoose(w,id);return TRUE;}
    }
    if(!inProject()&&key==VK_RETURN&&t>3&&!shot.review&&!lb.hover&&ed.n){studioChoose(w,1);return TRUE;}
    return FALSE;
}
