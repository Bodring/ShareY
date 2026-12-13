#pragma once
#include "MarkInput.h"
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
        SIZE d=tool==16?(SIZE){22,32}:ed.measure(&m);
        if(tool!=16){m.a.x-=d.cx/2;m.a.y-=d.cy/2;}
        m.b=(POINT){m.a.x+max(8,d.cx),m.a.y+max(8,d.cy)};
    }else if(textTool(tool)){
        fitMarkText(&m);enterText(&m);
    }else if(tool==9){
        POINT*pts=NULL;int cap=0;
        if(!pushPoint(&pts,&m.count,&cap,p))return FALSE;
        m.points=pts;ed.penCap=cap;
    }
    recordDelta(ed.n,TRUE,FALSE);ed.list[ed.n++]=m;
    ed.start=p;setFocusMark(w,ed.n);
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
        }else if(cfg.v[QUICK]&&GetKeyState(VK_SPACE)>=0){
            fitLasso(ed.shapeBase);dragDone();return;
        }else{
            if(cfg.v[QUICK]&&!renderSource&&nativeFrame())guideUses=2;
            shot.review=TRUE;
        }
    }
    invalidateMark(w);barRedraw(w,ed.shapeBase);
}
static void movingMark(HWND w,UINT msg,POINT p){
    if(ed.action==M_LASSO){lassoPoint(w,p,msg==WM_LBUTTONUP);return;}
    Mark*m=focusedMark();if(!m)return;
    int dx=p.x-ed.start.x,dy=p.y-ed.start.y;
    BOOL shift=GetKeyState(VK_SHIFT)<0;
    dirtyMark(m);
    if(ed.action==M_NEW){
        if(m->tool==9){
            POINT*pts=(POINT*)m->points;pushPoint(&pts,&m->count,&ed.penCap,p);m->points=pts;
        }else if(shift&&(m->tool==7||m->tool==8)){
            double angle=round(atan2((double)dy,dx)*4/3.14159265359)*3.14159265359/4;
            double length=hypot(dx,dy);
            p.x=ed.start.x+lround(length*cos(angle));p.y=ed.start.y+lround(length*sin(angle));
        }else if(shift)p=fitRatio(ed.start,p,1);
        m->b=p;
    }else{
        if(!ed.moveRecorded&&(dx||dy)){recordDelta(ed.selected-1,FALSE,FALSE);ed.moveRecorded=TRUE;}
        RECT b=markBox(&ed.original),after=adjustFrame(b,ed.grip,dx,dy,shift?1:0);
        if(!dx&&!dy)after=b;
        placeObject(m,&ed.original,after);
    }
    if(msg==WM_LBUTTONUP){
        if(ed.action==M_NEW&&m->tool!=9){
            if(!dx&&!dy){m->b.x+=m->tool==7||m->tool==8?60:72;m->b.y+=m->tool==7||m->tool==8?0:44;}
            if(m->tool!=7&&m->tool!=8){
                RECT r=markBox(m);m->a=(POINT){r.left,r.top};m->b=(POINT){max(r.left+2,r.right),max(r.top+2,r.bottom)};
            }
        }
        releaseMark(&ed.original);ed.action=0;
    }
    dirtyMark(m);
}
static BOOL startMove(HWND w,int index,int grip,POINT p){
    Mark*m=&ed.list[index-1];
    releaseMark(&ed.original);if(!dupMark(&ed.original,m))return FALSE;
    setFocusMark(w,index);ed.moveRecorded=FALSE;
    ed.action=grip==GRIP_MOVE?M_MOVE:M_RESIZE;ed.grip=grip;ed.start=p;
    setFrameCursor(grip);return TRUE;
}
static BOOL studioMouse(HWND w,UINT msg,POINT p){
    if(!inStudio())return FALSE;
    if(ed.action){movingMark(w,msg,p);return TRUE;}
    if(shot.grip||(shot.down&&!shot.review))return FALSE;
    int t=studioTool();
    Mark*m=focusedMark();int grip=m?gripAt(markBox(m),p):0;
    int selected=t==4||t<=3||grip?hitObject(p):0;
    if(msg==WM_MOUSEMOVE){
        if(grip&&grip!=GRIP_MOVE){setFrameCursor(grip);return TRUE;}
        if(selected){setFrameCursor(GRIP_MOVE);return TRUE;}
        if(t>3){setFrameCursor(0);return TRUE;}
        return FALSE;
    }
    if(msg!=WM_LBUTTONDOWN)return t>3;
    BOOL wasText=ed.text;
    leaveText(w,FALSE);
    if(wasText){m=focusedMark();grip=m?gripAt(markBox(m),p):0;selected=hitObject(p);}
    if(grip&&grip!=GRIP_MOVE)return startMove(w,ed.selected,grip,p);
    if(selected&&(t<=4||grip||GetKeyState(VK_CONTROL)<0)){
        ULONGLONG now=GetTickCount64();BOOL again=ed.lastClick&&now-ed.lastClick<=GetDoubleClickTime()
            &&abs(p.x-ed.click.x)<=GetSystemMetrics(SM_CXDOUBLECLK)&&abs(p.y-ed.click.y)<=GetSystemMetrics(SM_CYDOUBLECLK);
        ed.lastClick=now;ed.click=p;
        if(again&&textTool(ed.list[selected-1].tool)){
            setFocusMark(w,selected);m=focusedMark();
            if(dupMark(&ed.original,m)){recordDelta(selected-1,FALSE,FALSE);enterText(m);}
            return TRUE;
        }
        return startMove(w,selected,GRIP_MOVE,p);
    }
    setFocusMark(w,0);
    if(t>=5){addMark(w,t,p);return TRUE;}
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
    if(key==VK_ESCAPE&&(msg==WM_KEYUP||msg==WM_SYSKEYUP)&&ed.consumedEsc){ed.consumedEsc=FALSE;return TRUE;}
    if(msg!=WM_KEYDOWN&&msg!=WM_SYSKEYDOWN&&msg!=WM_CHAR)return FALSE;
    MarkStyle before=*activeStyle();
    if(!ed.action&&markBarKey(w,msg,key,activeStyle())){
        if(key==VK_ESCAPE)ed.consumedEsc=TRUE;
        styleApplied(before);return TRUE;
    }
    if(textInput(w,msg,key))return TRUE;
    if(msg==WM_CHAR)return TRUE;
    if(ed.action||shot.grip||lb.press)return key!=VK_ESCAPE;
    if(key==VK_RETURN&&(flags&(1L<<30)))return TRUE;
    BOOL ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
    Mark *m=focusedMark();int t=studioTool();
    if(ctrl&&key=='V'){
        POINT p=shot.pointerKnown?shot.pointer:shot.start;imageAt(w,p,TRUE);return TRUE;
    }
    if(ctrl&&(key=='Z'||key=='Y')){undoMark(w,key=='Y'||shift);return TRUE;}
    if(m&&(key==VK_DELETE||key==VK_BACK)){removeSelected(w);return TRUE;}
    if(m&&ctrl&&key=='D'&&ed.n<MAX_MARKS){
        Mark copy;if(dupMark(&copy,m)){
            RECT r=markBox(m);OffsetRect(&r,12,12);placeObject(&copy,m,r);
            recordDelta(ed.n,TRUE,FALSE);ed.list[ed.n++]=copy;setFocusMark(w,ed.n);
        }
        return TRUE;
    }
    if(m&&key>=VK_LEFT&&key<=VK_DOWN){
        int step=shift?10:1;RECT b=markBox(m);
        RECT after=adjustFrame(b,GRIP_MOVE,step*((key==VK_RIGHT)-(key==VK_LEFT)),step*((key==VK_DOWN)-(key==VK_UP)),0);
        if(!(flags&(1L<<30)))recordDelta(ed.selected-1,FALSE,FALSE);
        dirtyMark(m);placeObject(m,m,after);dirtyMark(m);return TRUE;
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
    if(key==VK_RETURN&&t>3&&!shot.review&&!lb.hover&&ed.n){studioChoose(w,1);return TRUE;}
    return FALSE;
}
