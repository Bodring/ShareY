#pragma once
// Imported bitmaps can be shared by duplicates, saved checkpoints and several
// history entries. Project-owned images never enter ed.images.
static BOOL imageInUse(void *image,int history){
    for(int i=0;i<ed.n;i++)if(ed.list[i].image==image)return TRUE;
    for(int i=0;i<checkpoint.count;i++)if(checkpoint.layers[i].image==image)return TRUE;
    for(int i=0;i<history;i++){
        const MarkDelta *d=ed.changes+i;
        for(int j=0;j<d->count;j++)if(d->items[j].m.image==image)return TRUE;
    }
    return FALSE;
}
static void releaseUnusedImages(void){
    for(int i=ed.imageN-1;i>=0;i--){
        if(imageInUse(ed.images[i],ed.used))continue;
        ed.freeImage(ed.images[i]);
        ed.imageBytes-=(UINT64)ed.imageSize[i].cx*ed.imageSize[i].cy*4;
        int last=--ed.imageN;
        ed.images[i]=ed.images[last];ed.imageSize[i]=ed.imageSize[last];
        ed.images[last]=NULL;ed.imageSize[last]=(SIZE){0};
    }
}
static BOOL canAddImage(void){
    if(ed.imageN==(int)ARRAYSIZE(ed.images))releaseUnusedImages();
    if(ed.imageN<(int)ARRAYSIZE(ed.images))return TRUE;
    // The next successful edit discards redo. Do not discard it on cancel
    // or on a failed import just to make room for a possible new image.
    if(ed.cursor<ed.used)for(int i=0;i<ed.imageN;i++)
        if(!imageInUse(ed.images[i],ed.cursor))return TRUE;
    return FALSE;
}
static BOOL freeDelta(MarkDelta *d){
    BOOL images=FALSE;
    for(int i=0;i<d->count;i++){
        if(d->items[i].m.image)images=TRUE;
        releaseMark(&d->items[i].m);
    }
    free(d->items);free(d->order);*d=(MarkDelta){0};
    return images;
}
static RECT pickBox(void){
    Mark *m=focusedMark();return m?markLocalBox(m):ed.pick.frame;
}
static double pickAngle(void){
    Mark *m=focusedMark();return m?m->angle:ed.pick.angle;
}
static RECT pickBounds(void){return turnedBox(pickBox(),pickAngle());}
static void dirtyPick(void){
    if(!ed.pick.count)return;
    if(inProject()||ed.zoom>1){barRedraw(shot.early,lb.desktop);return;}
    RECT b=pickBounds();InflateRect(&b,28,28);barRedraw(shot.early,b);
}
static MarkPick makePick(const BYTE *mask){
    MarkPick result={0};
    for(int i=0;i<ed.n;i++)if(mask[i]&&!ed.list[i].locked){
        result.mask[i]=1;result.focus=i+1;result.count++;
        RECT r=visualBox(ed.list+i);UnionRect(&result.frame,&result.frame,&r);
    }
    if(result.count!=1)result.focus=0;
    return result;
}
static void layoutForPick(HWND w){
    Mark *m=focusedMark();
    markBarLayout(w,m?m->tool:ed.pick.count?4:studioTool(),activeStyle()->pointer!=0);
}
static void setPick(HWND w,MarkPick p){
    ed.repeatKey=0;ed.hexEdit=FALSE;dirtyPick();ed.pick=p;dirtyPick();
    layoutForPick(w);
}
static void setFocusMark(HWND w,int pos){
    BYTE mask[MAX_MARKS]={0};
    if(pos>0&&pos<=ed.n)mask[pos-1]=1;
    setPick(w,makePick(mask));
}
static MarkDelta *lastChange(void){return ed.cursor?ed.changes+ed.cursor-1:NULL;}
static void finishChange(void){if(ed.cursor)lastChange()->after=ed.pick;}
static void trimRedo(void){
    BOOL images=FALSE;
    while(ed.used>ed.cursor)images|=freeDelta(ed.changes+--ed.used);
    if(images)releaseUnusedImages();
}
static size_t markBytes(const Mark *m){
    return sizeof(*m)+sizeof(POINT)*(size_t)m->count+(m->text?(wcslen(m->text)+1)*sizeof(WCHAR):0);
}
// Normal edits exchange only the affected marks. Layer moves store a
// permutation and exchange no paths, strings, image handles or frame pixels.
static BOOL historyAvailable(int id){
    return id==LB_UNDO?ed.cursor>0:id==LB_REDO?ed.cursor<ed.used:TRUE;
}
static void repaintHistory(HWND w){
    barRedraw(w,lb.key[LB_UNDO]);barRedraw(w,lb.key[LB_REDO]);
}
static void pushDelta(MarkDelta d){
    ed.modified=TRUE;ed.repeatKey=0;trimRedo();
    size_t cost=d.cost;
    for(int i=0;i<ed.used;i++)cost+=ed.changes[i].cost;
    BOOL images=FALSE;
    while(ed.used&&(ed.used>=MARK_HISTORY||cost>64u*1024*1024)){
        cost-=ed.changes[0].cost;images|=freeDelta(ed.changes);
        memmove(ed.changes,ed.changes+1,(--ed.used)*sizeof(d));
    }
    if(images)releaseUnusedImages();
    d.before=d.after=ed.pick;
    ed.changes[ed.used++]=d;ed.cursor=ed.used;repaintHistory(shot.early);
}
static BOOL recordBatch(const BYTE *mask,BOOL add,BOOL remove){
    if(add&&remove)return FALSE;
    int n=0;
    for(int i=0;i<MAX_MARKS;i++)if(mask[i])n++;
    if(!n||!ed.changes)return FALSE;
    MarkDelta d={.add=add,.remove=remove,.items=calloc(n,sizeof(MarkEntry))};
    if(!d.items)return FALSE;
    for(int i=0;i<MAX_MARKS;i++)if(mask[i]){
        MarkEntry *e=d.items+d.count++;e->pos=i;
        // A removal moves the original into the reserved slot after the
        // whole batch is validated. Only an in-place edit needs a copy.
        if(!add&&(i>=ed.n||(!remove&&!dupMark(&e->m,ed.list+i)))){freeDelta(&d);return FALSE;}
        d.cost+=markBytes(remove?ed.list+i:&e->m);
    }
    pushDelta(d);return TRUE;
}
static BOOL recordDelta(int index,BOOL added,BOOL removed){
    if((unsigned)index>=MAX_MARKS)return FALSE;
    BYTE mask[MAX_MARKS]={0};mask[index]=1;return recordBatch(mask,added,removed);
}
static void popMark(int pos,Mark *out){
    *out=ed.list[pos];dirtyMark(out);
    --ed.n;memmove(&ed.list[pos],&ed.list[pos+1],(ed.n-pos)*sizeof(Mark));
    ed.list[ed.n]=(Mark){0};
}
static void applyOrder(const int *order,BOOL inverse){
    Mark tmp[MAX_MARKS];
    for(int i=0;i<ed.n;i++){
        if(inverse)tmp[order[i]]=ed.list[i];
        else tmp[i]=ed.list[order[i]];
    }
    memcpy(ed.list,tmp,sizeof(Mark)*ed.n);barRedraw(shot.early,lb.desktop);
}
static void undoMark(HWND w,BOOL redo){
    if(redo?ed.cursor==ed.used:!ed.cursor)return;
    ed.modified=TRUE;setFocusMark(w,0);
    MarkDelta *d=&ed.changes[redo?ed.cursor++:--ed.cursor];
    if(d->order)applyOrder(d->order,!redo);
    else if(redo?d->remove:d->add){
        d->cost=0;
        for(int k=d->count-1;k>=0;k--){
            MarkEntry *e=d->items+k;
            popMark(e->pos,&e->m);d->cost+=markBytes(&e->m);
        }
    }else for(int k=0;k<d->count;k++){
        MarkEntry *e=d->items+k;int i=e->pos;
        if(d->add||d->remove){
            memmove(&ed.list[i+1],&ed.list[i],(ed.n-i)*sizeof(Mark));
            ed.list[i]=(Mark){0};ed.n++;
        }
        Mark tmp=ed.list[i];dirtyMark(&tmp);ed.list[i]=e->m;e->m=tmp;
        dirtyMark(ed.list+i);
    }
    setPick(w,redo?d->after:d->before);repaintHistory(w);
}
