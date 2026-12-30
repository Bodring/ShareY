#pragma once
static BOOL isLayer(const Mark *m){return m->tool>=5&&m->tool<22;}
static void pickRegion(HWND w,RECT region,BOOL all){
    BYTE mask[MAX_MARKS]={0};
    for(int i=0;i<ed.n;i++){
        Mark *m=&ed.list[i];if(!isLayer(m)||m->locked)continue;
        RECT r=visualBox(m);
        mask[i]=all||ed.downPick.mask[i]||(r.left>=region.left&&r.right<=region.right&&
                 r.top>=region.top&&r.bottom<=region.bottom);
    }
    setPick(w,makePick(mask));
}
static void togglePick(HWND w,int pos){
    BYTE mask[MAX_MARKS]={0};
    if(!pos||!isLayer(&ed.list[pos-1]))return;
    for(int i=0;i<ed.n;i++)mask[i]=ed.pick.mask[i]&&isLayer(&ed.list[i]);
    mask[pos-1]^=1;setPick(w,makePick(mask));
}
static POINT shiftedPoint(POINT p,int dx,int dy){return (POINT){p.x+dx,p.y+dy};}
static void shiftMark(Mark *m,const Mark *base,int dx,int dy){
    m->a=shiftedPoint(base->a,dx,dy);m->b=shiftedPoint(base->b,dx,dy);
    for(int j=0;j<m->count;j++)((POINT*)m->points)[j]=shiftedPoint(base->points[j],dx,dy);
}
static POINT constrainMove(RECT r,int dx,int dy){
    RECT b=lb.desktop;
    return (POINT){max(min(0,b.left-r.left),min(dx,max(0,b.right-r.right))),
                   max(min(0,b.top-r.top),min(dy,max(0,b.bottom-r.bottom)))};
}
static void dirtyGuides(void){
    RECT view=inProject()?projectView:lb.desktop;
    int x=viewPixel((POINT){lround(ed.guideX.guide),0}).x;
    int y=viewPixel((POINT){0,lround(ed.guideY.guide)}).y;
    if(ed.guideX.active)barRedraw(shot.early,(RECT){x-1,0,x+2,view.bottom});
    if(ed.guideY.active)barRedraw(shot.early,(RECT){0,y-1,view.right,y+2});
}
static POINT snapMove(RECT box,int dx,int dy,BOOL snap){
    POINT step=constrainMove(box,dx,dy);OffsetRect(&box,step.x,step.y);
    SYSnap x={.tolerance=4./viewScale()},y=x;
    if(snap)for(int i=-1;i<ed.n;i++){
        if(i>=0&&(ed.pick.mask[i]||!isLayer(ed.list+i)))continue;
        RECT r=i<0?(shot.review?selectionRect():lb.desktop):visualBox(ed.list+i);
        x=sySnapAxis(x,box.left,box.right-box.left,r.left,r.right-r.left);
        y=sySnapAxis(y,box.top,box.bottom-box.top,r.top,r.bottom-r.top);
    }
    POINT extra=constrainMove(box,lround(x.offset),lround(y.offset));
    if(extra.x!=lround(x.offset))x.active=0;
    if(extra.y!=lround(y.offset))y.active=0;
    dirtyGuides();ed.guideX=x;ed.guideY=y;dirtyGuides();
    return shiftedPoint(step,extra.x,extra.y);
}
static void moveKeys(int dx,int dy,BOOL repeat,WPARAM key){
    POINT step=constrainMove(pickBounds(),dx,dy);if(!step.x&&!step.y)return;
    if(!repeat&&!recordBatch(ed.pick.mask,FALSE,FALSE))return;
    ed.repeatKey=key;dirtyPick();
    for(int i=0;i<ed.n;i++)if(ed.pick.mask[i]){
        Mark *m=ed.list+i;dirtyMark(m);shiftMark(m,m,step.x,step.y);dirtyMark(m);
    }
    OffsetRect(&ed.pick.frame,step.x,step.y);dirtyPick();finishChange();
}
static BOOL duplicatePick(HWND w,int x,int y){
    MarkPick p=ed.pick;
    if(!p.count||ed.n+p.count>MAX_MARKS){
        if(p.count)studioNotice(currentLanguage?L"Object limit reached":L"Достигнут лимит объектов");
        return FALSE;
    }
    POINT d=constrainMove(pickBounds(),x,y);int next=ed.n;
    memset(p.mask,0,sizeof(p.mask));
    for(int i=0;i<ed.n;i++)if(ed.pick.mask[i]){
        Mark *m=ed.list+next;if(!dupMark(m,ed.list+i))goto failed;
        shiftMark(m,m,d.x,d.y);p.mask[next++]=1;
    }
    if(!recordBatch(p.mask,TRUE,FALSE))goto failed;
    for(int i=ed.n;i<next;i++)dirtyMark(ed.list+i);
    ed.n=next;p.focus=p.count==1?next:0;OffsetRect(&p.frame,d.x,d.y);
    setPick(w,p);finishChange();return TRUE;
failed:
    while(next>ed.n)releaseMark(ed.list+--next);
    return FALSE;
}
static void lockPick(HWND w,BOOL unlock){
    BYTE mask[MAX_MARKS]={0};
    for(int i=0;i<ed.n;i++)mask[i]=isLayer(ed.list+i)&&(unlock?ed.list[i].locked:ed.pick.mask[i]);
    if(!recordBatch(mask,FALSE,FALSE))return;
    for(int i=0;i<ed.n;i++)if(mask[i])ed.list[i].locked=!unlock;
    setFocusMark(w,0);finishChange();
}
static void orderPick(HWND w,BOOL forward,BOOL extreme){
    BYTE movable[MAX_MARKS]={0};int order[MAX_MARKS];
    for(int i=0;i<ed.n;i++)movable[i]=isLayer(ed.list+i);
    if(!syOrderLayers(movable,ed.pick.mask,ed.n,forward,extreme,order))return;
    MarkDelta d={.cost=ed.n*sizeof(int)};
    d.order=malloc(d.cost);if(!d.order)return;
    memcpy(d.order,order,d.cost);pushDelta(d);
    MarkPick p=ed.pick;
    for(int i=0;i<ed.n;i++){
        p.mask[i]=ed.pick.mask[order[i]];
        if(p.count==1&&p.mask[i])p.focus=i+1;
    }
    applyOrder(order,FALSE);setPick(w,p);finishChange();
}
typedef struct {int index,start,length,delta;} MarkAxis;
static void alignPick(HWND w,int mode){
    BOOL horizontal=mode<3||mode==6;
    if(mode<0||mode>7||ed.pick.count<(mode>=6?3:2))return;
    MarkAxis axis[MAX_MARKS];int n=0,low=INT_MAX,high=INT_MIN,total=0;
    for(int i=0;i<ed.n;i++)if(ed.pick.mask[i]){
        RECT r=visualBox(ed.list+i);int a=horizontal?r.left:r.top,b=horizontal?r.right:r.bottom;
        low=min(low,a);high=max(high,b);total+=b-a;
        int k=n++;
        while(k&&axis[k-1].start>a){axis[k]=axis[k-1];k--;}
        axis[k]=(MarkAxis){i,a,b-a,0};
    }
    double pos=low,gap=sySpacing(high-low,total,n);BOOL changed=FALSE;
    for(int k=0;k<n;k++){
        MarkAxis *s=axis+k;
        s->delta=lround(mode>=6?pos-s->start:syAlignment(s->start,s->length,low,high-low,mode%3));
        changed|=s->delta!=0;pos+=s->length+gap;
    }
    if(!changed||!recordBatch(ed.pick.mask,FALSE,FALSE))return;
    for(int k=0;k<n;k++){
        Mark *m=ed.list+axis[k].index;int d=axis[k].delta;
        dirtyMark(m);shiftMark(m,m,horizontal?d:0,horizontal?0:d);dirtyMark(m);
    }
    setPick(w,makePick(ed.pick.mask));finishChange();
}
static void copyMarkStyle(void){
    Mark *m=focusedMark();if(!m)return;
    ed.sample=m->style;ed.hasSample=TRUE;
    studioNotice(currentLanguage?L"Style copied":L"Стиль скопирован");
}
static void applyMarkStyle(BOOL favorite){
    Mark *m=focusedMark();if(!m)return;int id=m->tool;
    if(favorite?!(ed.savedStyles&(1u<<id)):!ed.hasSample)return;
    MarkStyle before=m->style;
    m->style=favorite?ed.favorites[id]:ed.sample;
    if(!favorite){
        memcpy(m->style.emoji,before.emoji,sizeof(before.emoji));
        m->style.pointer=before.pointer;
    }
    styleApplied(before);barRedraw(shot.early,mbp.box);
}
static void saveMarkStyle(void){
    Mark *m=focusedMark();if(!m)return;
    ed.favorites[m->tool]=m->style;
    ed.savedStyles|=1u<<m->tool;ed.changedStyles|=1u<<m->tool;
    studioNotice(currentLanguage?L"Style saved for this tool":L"Стиль инструмента сохранён");
}
