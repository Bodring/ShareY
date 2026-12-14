#pragma once
enum { HANDLE_TURN=32,HANDLE_A,HANDLE_B };
static BOOL lineMark(const Mark *m){return m&&(m->tool==7||m->tool==8);}
static POINT gripPoint(RECT r,int grip){
    return (POINT){grip&GRIP_LEFT?r.left:grip&GRIP_RIGHT?r.right:(int)midX(r),
                   grip&GRIP_TOP?r.top:grip&GRIP_BOTTOM?r.bottom:(int)midY(r)};
}
static const int markGrips[]={
    GRIP_LEFT|GRIP_TOP,GRIP_TOP,GRIP_RIGHT|GRIP_TOP,GRIP_RIGHT,
    GRIP_RIGHT|GRIP_BOTTOM,GRIP_BOTTOM,GRIP_LEFT|GRIP_BOTTOM,GRIP_LEFT
};
static int pickGrip(POINT p){
    if(!ed.pick.count)return 0;
    Mark *m=focusedMark();RECT r=pickBox();int z=viewScale();
    POINT q=markTurn(p,r,-pickAngle());
    if(lineMark(m)){
        if(hypot(q.x-m->a.x,q.y-m->a.y)*z<=7)return HANDLE_A;
        if(hypot(q.x-m->b.x,q.y-m->b.y)*z<=7)return HANDLE_B;
    }
    double best=7.1;int grip=0;
    for(int k=0;k<8;k++){
        POINT g=gripPoint(r,markGrips[k]);double d=hypot(q.x-g.x,q.y-g.y)*z;
        if(!lineMark(m)&&d<best){best=d;grip=markGrips[k];}
        if(!(k&1)&&!grip&&d>=8&&d<=22&&
           ((g.x==r.left?q.x<g.x:q.x>g.x)||(g.y==r.top?q.y<g.y:q.y>g.y)))grip=HANDLE_TURN;
    }
    return grip;
}
static HCURSOR turnCursor(void){
    if(!ed.rotateCursor){
        BYTE a[128],b[128]={0};memset(a,255,sizeof(a));
        for(int y=0;y<32;y++)for(int x=0;x<32;x++){
            double d=fabs(hypot(x-15,y-20)-10);
            BOOL arc=y<=20,tip=y>=14&&y<=23&&abs(x-25)<=23-y;
            int i=y*4+x/8,v=128>>(x&7);
            if((arc&&d<=2.4)||tip)a[i]&=~v;
            if((arc&&d<=1.2)||(tip&&y>=16&&abs(x-25)<22-y))b[i]|=v;
        }
        ed.rotateCursor=CreateCursor(inst,15,15,32,32,a,b);
    }
    return ed.rotateCursor?ed.rotateCursor:LoadCursorW(NULL,IDC_CROSS);
}
static BOOL selectionCursor(POINT p){
    if(!inStudio()||!ed.pick.count||ed.action==M_NEW||ed.action==M_MARQUEE)return FALSE;
    int grip=ed.action?ed.grip:pickGrip(p);
    if(!grip)return FALSE;
    if(grip==HANDLE_TURN){SetCursor(turnCursor());return TRUE;}
    if(grip==GRIP_MOVE){setFrameCursor(grip);return TRUE;}
    Mark *m=focusedMark();
    double dir=pickAngle()+((grip==HANDLE_A||grip==HANDLE_B)&&m?
        atan2(m->b.y-m->a.y,m->b.x-m->a.x):-syGripDegrees(grip)*MARK_PI/180.);
    const int axis[]={GRIP_RIGHT,GRIP_RIGHT|GRIP_BOTTOM,GRIP_BOTTOM,GRIP_RIGHT|GRIP_TOP};
    setFrameCursor(axis[lround(dir*4/MARK_PI)&3]);return TRUE;
}
static void controlLine(HDC dc,POINT a,POINT b){
    a=viewPixel(a);b=viewPixel(b);MoveToEx(dc,a.x,a.y,NULL);LineTo(dc,b.x,b.y);
}
static void controlGrip(HDC dc,POINT p){
    p=viewPixel(p);aaShape(dc,p.x-4,p.y-4,8,8,2,RGB(255,255,255),RGB(40,75,103),1,FALSE);
}
static void controlBox(HDC dc,RECT r,double angle,BOOL grips){
    POINT corners[4];
    for(int i=0;i<4;i++)corners[i]=markTurn(gripPoint(r,markGrips[2*i]),r,angle);
    for(int i=0;i<4;i++)controlLine(dc,corners[i],corners[(i+1)%4]);
    if(grips)for(int i=0;i<8;i++)controlGrip(dc,markTurn(gripPoint(r,markGrips[i]),r,angle));
}
static void drawSelection(HDC dc){
    int old=SaveDC(dc);SelectObject(dc,GetStockObject(DC_PEN));
    SetDCPenColor(dc,RGB(36,162,255));
    if(ed.action==M_MARQUEE)controlBox(dc,ed.marquee,0,FALSE);
    if(ed.pick.count&&ed.action!=M_NEW){
        Mark *m=focusedMark();RECT r=pickBox();double a=pickAngle();
        if(ed.pick.count>1){
            for(int i=0;i<ed.n;i++)if(ed.pick.mask[i])
                controlBox(dc,markBox(ed.list+i),ed.list[i].angle,FALSE);
            SetDCPenColor(dc,RGB(121,215,255));
        }
        if(lineMark(m)){
            controlGrip(dc,markTurn(m->a,r,a));controlGrip(dc,markTurn(m->b,r,a));
        }else controlBox(dc,r,a,TRUE);
        if(ed.text&&m){
            RECT caret={r.right-2,r.top+4,r.right,r.bottom-4};
            if(ed.caretAt&&m->text)ed.caretAt(m,ed.caret,&caret);
            SetDCPenColor(dc,ed.anchor!=ed.caret?shot.accent:RGB(9,170,255));
            controlLine(dc,markTurn((POINT){caret.left,caret.top},r,a),markTurn((POINT){caret.left,caret.bottom},r,a));
        }
    }
    SetDCPenColor(dc,RGB(246,69,180));
    if(ed.guideX.active){int x=lround(ed.guideX.guide);controlLine(dc,(POINT){x,0},(POINT){x,lb.desktop.bottom});}
    if(ed.guideY.active){int y=lround(ed.guideY.guide);controlLine(dc,(POINT){0,y},(POINT){lb.desktop.right,y});}
    RestoreDC(dc,old);
}
