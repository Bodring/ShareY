#pragma once
// The destination already contains the independently rendered crop. Its
// pixels and dimensions are authoritative. Ignore the preview in c.source.
static BOOL renderAnnotations(Scratch *z,RECT area){
    if(!z||!z->c.pixels||!markAreaValid(area))return FALSE;
    int w=z->c.w,h=z->c.h;
    if(w<1||h<1||w>32767||h>32767||(UINT64)w*h>67108864)return FALSE;
    if(ed.kind==3&&(!ed.shape||ed.shapeN<3||ed.shapeN>MARK_PATH))return FALSE;
    GdiFlush();
    if(ed.n){
        if(!startPaint())return FALSE;
        BOOL (*paint)(MarkCanvas*,const Mark*,int,RECT)=(void*)GetProcAddress(ed.dll,"markPaintRendered");
        if(!paint||!paint(&z->c,ed.list,ed.n,area))return FALSE;
    }
    if(ed.kind<=1){
        for(size_t i=0;i<(size_t)w*h;i++)z->c.pixels[i]|=0xff000000u;
        return TRUE;
    }
    // fitLasso() supplies points relative to the selection, not the desktop.
    // Keep the preview's geometry intact if the user exports a second time.
    int n=ed.kind==3?ed.shapeN:0;
    POINT *points=NULL;
    if(n){
        points=malloc(sizeof(*points)*(size_t)n);
        if(!points)return FALSE;
        for(int i=0;i<n;i++)points[i]=(POINT){
            MulDiv(ed.shape[i].x,w,area.right-area.left),
            MulDiv(ed.shape[i].y,h,area.bottom-area.top)};
    }
    BOOL ok=assistMask(z->c.pixels,w,(RECT){0,0,w,h},points,n);
    free(points);
    return ok;
}
