#pragma once
// Always transform the geometry from mouse-down, including on a long drag.
// Regular gestures use history as their snapshot. An Alt-drag reads the
// unchanged originals below the newly inserted copies.
static BOOL beginTransform(HWND w){
    if(ed.moveRecorded)return TRUE;
    if(ed.duplicate){
        if(!duplicatePick(w,0,0))return FALSE;
    }else if(!recordBatch(ed.pick.mask,FALSE,FALSE))return FALSE;
    lastChange()->before=savePick(&ed.downPick);ed.moveRecorded=TRUE;
    return TRUE;
}
static void startMove(HWND w,int index,int grip,POINT p,BOOL alt){
    ed.downPick=ed.pick;
    if(index&&!ed.pick.mask[index-1])setFocusMark(w,index);
    ed.dragPick=ed.pick;ed.dragBox=pickBox();ed.dragAngle=pickAngle();
    ed.duplicate=alt&&grip==GRIP_MOVE&&(!focusedMark()||isLayer(focusedMark()));
    ed.moveRecorded=FALSE;
    ed.action=grip==GRIP_MOVE?M_MOVE:grip==HANDLE_TURN?M_ROTATE:M_RESIZE;
    ed.grip=grip;ed.start=p;selectionCursor(p);
}
static double turnDelta(POINT p,BOOL snap){
    double x=midX(ed.dragBox),y=midY(ed.dragBox);
    double a=atan2(p.y-y,p.x-x)-atan2(ed.start.y-y,ed.start.x-x);
    double unit=MARK_PI/12;
    return snap?round((ed.dragAngle+a)/unit)*unit-ed.dragAngle:a;
}
static void rotateMark(Mark *m,const Mark *base,double delta){
    RECT r=markBox(base);
    double x=midX(r)-midX(ed.dragBox),y=midY(r)-midY(ed.dragBox);
    shiftMark(m,base,lround(x*(cos(delta)-1)-y*sin(delta)),lround(x*sin(delta)+y*(cos(delta)-1)));
    m->angle=remainder(base->angle+delta,2*MARK_PI);
}
static POINT scalePoint(POINT p,POINT anchor,double factor){
    return shiftedPoint(anchor,lround((p.x-anchor.x)*factor),lround((p.y-anchor.y)*factor));
}
static RECT scaleBox(RECT r,POINT anchor,double factor){
    POINT a=scalePoint((POINT){r.left,r.top},anchor,factor),b=scalePoint((POINT){r.right,r.bottom},anchor,factor);
    return (RECT){a.x,a.y,max(a.x+1,b.x),max(a.y+1,b.y)};
}
static double groupScale(int dx,int dy,POINT *anchor){
    RECT r=ed.dragBox;
    POINT handle=markTurn(gripPoint(r,ed.grip),r,ed.dragAngle);
    int opposite=0;
    if(ed.grip&GRIP_LEFT)opposite|=GRIP_RIGHT;
    if(ed.grip&GRIP_RIGHT)opposite|=GRIP_LEFT;
    if(ed.grip&GRIP_TOP)opposite|=GRIP_BOTTOM;
    if(ed.grip&GRIP_BOTTOM)opposite|=GRIP_TOP;
    *anchor=markTurn(gripPoint(r,opposite),r,ed.dragAngle);
    double x=handle.x-anchor->x,y=handle.y-anchor->y;
    double shortEdge=min(r.right-r.left,r.bottom-r.top);
    double cap=min(2.*lb.desktop.right/(r.right-r.left),2.*lb.desktop.bottom/(r.bottom-r.top));
    return max(min(1.,3./shortEdge),min(cap,1.+(dx*x+dy*y)/max(1.,x*x+y*y)));
}
static void scaleMark(Mark *m,const Mark *base,POINT anchor,double factor){
    m->a=scalePoint(base->a,anchor,factor);m->b=scalePoint(base->b,anchor,factor);
    for(int j=0;j<m->count;j++)((POINT*)m->points)[j]=scalePoint(base->points[j],anchor,factor);
    const MarkStyle *s=&base->style;
    m->style.width=s->width?max(1,min(40,lround(s->width*factor))):0;
    m->style.size=max(8,min(384,lround(s->size*factor)));
    m->style.radius=min(200,lround(s->radius*factor));
}
static POINT angleStep(POINT start,POINT p){
    double dx=p.x-start.x,dy=p.y-start.y,len=hypot(dx,dy);
    double angle=round(atan2(dy,dx)*4/MARK_PI)*MARK_PI/4;
    return shiftedPoint(start,lround(len*cos(angle)),lround(len*sin(angle)));
}
static void resizeMark(Mark *m,const Mark *base,int dx,int dy,BOOL shift){
    RECT r=ed.dragBox;double c=cos(ed.dragAngle),s=sin(ed.dragAngle);
    if(ed.grip==HANDLE_A||ed.grip==HANDLE_B){
        m->a=markTurn(base->a,r,base->angle);m->b=markTurn(base->b,r,base->angle);m->angle=0;
        POINT *end=ed.grip==HANDLE_A?&m->a:&m->b;
        *end=shiftedPoint(*end,dx,dy);
        if(shift)*end=angleStep(ed.grip==HANDLE_A?m->b:m->a,*end);
        return;
    }
    RECT next=adjustFrame(r,ed.grip,lround(dx*c+dy*s),lround(dy*c-dx*s),shift?1:0);
    if(!dx&&!dy)next=r;
    // Keep the opposite side fixed in screen space when resizing a turned shape.
    double x=midX(next)-midX(r),y=midY(next)-midY(r);
    OffsetRect(&next,lround(x*(c-1)-y*s),lround(x*s+y*(c-1)));
    m->style=base->style;placeObject(m,base,next);
}
static void transformPick(HWND w,POINT p,BOOL shift,BOOL ctrl,BOOL reset){
    int dx=p.x-ed.start.x,dy=p.y-ed.start.y;
    if(!ed.moveRecorded&&!dx&&!dy&&!reset)return;
    if(!beginTransform(w))return;
    MarkDelta *d=lastChange();int src=0;
    POINT step={0},anchor={0};double delta=0,factor=1;
    dirtyPick();ed.pick.frame=ed.dragBox;
    if(ed.action==M_MOVE){
        BOOL guides=ed.guides&&!ctrl&&(!focusedMark()||isLayer(focusedMark()));
        step=snapMove(turnedBox(ed.dragBox,ed.dragAngle),dx,dy,guides);
        OffsetRect(&ed.pick.frame,step.x,step.y);
    }else if(ed.action==M_ROTATE){
        delta=reset?-ed.dragAngle:turnDelta(p,shift);
        ed.pick.angle=remainder(ed.dragAngle+delta,2*MARK_PI);
    }else if(d->count>1){
        factor=groupScale(dx,dy,&anchor);
        ed.pick.frame=scaleBox(ed.dragBox,anchor,factor);
    }
    for(int k=0;k<d->count;k++){
        MarkEntry *e=d->items+k;Mark *m=ed.list+e->pos;const Mark *base=&e->m;
        if(ed.duplicate){
            while(src<ed.n&&!ed.dragPick.mask[src])src++;
            if(src==ed.n)break;
            base=ed.list+src++;
        }
        dirtyMark(m);
        if(ed.action==M_MOVE)shiftMark(m,base,step.x,step.y);
        else if(ed.action==M_ROTATE)rotateMark(m,base,delta);
        else if(d->count>1)scaleMark(m,base,anchor,factor);
        else resizeMark(m,base,dx,dy,shift);
        dirtyMark(m);
    }
    dirtyPick();finishChange();
}
static void endTransform(HWND w){
    dirtyGuides();
    if(ed.action==M_MARQUEE)barRedraw(w,lb.desktop);
    ed.guideX=ed.guideY=(SYSnap){0};ed.action=ed.grip=0;
    ed.duplicate=ed.moveRecorded=FALSE;
}
static void resetAngle(HWND w){
    if(!ed.pick.count||!pickAngle())return;
    startMove(w,0,HANDLE_TURN,(POINT){0},FALSE);
    transformPick(w,ed.start,FALSE,TRUE,TRUE);endTransform(w);
}
