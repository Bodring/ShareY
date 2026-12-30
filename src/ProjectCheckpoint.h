#pragma once
// Editable state only. Immutable image assets are owned by the document,
// so a checkpoint duplicates neither the captured frame nor placed bitmaps.
// Compare at close, not while dragging or on each undo. A cursor alone is
// insufficient when a redo branch is replaced or older entries are trimmed.
static struct {
    Mark *layers;int count;
    RECT crop;
    int kind,points;
    POINT *path;
    BOOL saved,failed;
} checkpoint;
static void forgetCheckpoint(void){
    for(int i=0;i<checkpoint.count;i++)releaseMark(&checkpoint.layers[i]);
    free(checkpoint.layers);free(checkpoint.path);
    ZeroMemory(&checkpoint,sizeof(checkpoint));
}
static BOOL sameLayer(const Mark *a,const Mark *b){
    if(a->tool!=b->tool||a->number!=b->number||a->angle!=b->angle||a->count!=b->count||
       a->locked!=b->locked||a->image!=b->image||a->origin!=b->origin||
       a->a.x!=b->a.x||a->a.y!=b->a.y||a->b.x!=b->b.x||a->b.y!=b->b.y||a->src.x!=b->src.x||a->src.y!=b->src.y||
       memcmp(&a->style,&b->style,sizeof(a->style)))return FALSE;
    if(a->count&&memcmp(a->points,b->points,sizeof(POINT)*(size_t)a->count))return FALSE;
    return !lstrcmpW(a->text?a->text:L"",b->text?b->text:L"");
}
static RECT documentCrop(void){return shot.review?selectionRect():(RECT){0};}
static void releaseUnusedImages(void);
static void rememberDocument(void){
    forgetCheckpoint();
    releaseUnusedImages();
    if(ed.n){
        checkpoint.layers=calloc(ed.n,sizeof(Mark));
        if(!checkpoint.layers)goto fail;
        for(;checkpoint.count<ed.n;checkpoint.count++)
            if(!dupMark(checkpoint.layers+checkpoint.count,ed.list+checkpoint.count))goto fail;
    }
    checkpoint.crop=documentCrop();checkpoint.kind=shot.review?max(1,ed.kind):0;
    if(checkpoint.kind==3&&ed.shapeN){
        size_t bytes=(size_t)ed.shapeN*sizeof(POINT);
        checkpoint.path=malloc(bytes);if(!checkpoint.path)goto fail;
        CopyMemory(checkpoint.path,ed.shape,bytes);checkpoint.points=ed.shapeN;
    }
    checkpoint.saved=TRUE;ed.modified=FALSE;
    ed.repeatKey=0;ed.hexEdit=FALSE;ed.stylus=FALSE;
    return;
fail:
    forgetCheckpoint();checkpoint.failed=TRUE;
}
static BOOL unsavedMarkup(void){
    if(checkpoint.failed)return TRUE;
    if(!checkpoint.saved)return ed.n!=0;
    if(ed.n!=checkpoint.count)return TRUE;
    RECT current=documentCrop();
    if(!EqualRect(&current,&checkpoint.crop)||checkpoint.kind!=(shot.review?max(1,ed.kind):0))return TRUE;
    if(checkpoint.kind==3&&(ed.shapeN!=checkpoint.points||
       (ed.shapeN&&memcmp(checkpoint.path,ed.shape,(size_t)ed.shapeN*sizeof(POINT)))))return TRUE;
    for(int i=0;i<ed.n;i++)if(!sameLayer(checkpoint.layers+i,ed.list+i))return TRUE;
    return FALSE;
}
