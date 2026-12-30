#pragma once
// A single retained ARGB mask exists only while choosing a video area.
// Interior pixels are transparent, every other pixel has a defined alpha.
// The final fade is applied once by Windows, not accumulated on mouse moves.
enum { REC_PICK_ALPHA=167 };
#define REC_SHADE_PIXEL 0xff1d1e21u
static void recMaskRect(RECT rect,RECT clip,RECT *dirty,DWORD color){
    RECT r;
    if(!IntersectRect(&r,&rect,&clip))return;
    UnionRect(dirty,dirty,&r);
    for(int y=r.top;y<r.bottom;y++){
        DWORD *dst=rec.picker.pixels+(size_t)y*rec.picker.size.cx+r.left;
        for(int i=0;i<r.right-r.left;i++)dst[i]=color;
    }
}
// GDI does not preserve DIB alpha. Restore only the small label and the
// dashed one-pixel outline after flushing GDI, never the transparent hole.
static void recMaskInk(RECT rect,RECT clip,BOOL keyed){
    RECT r;
    if(!IntersectRect(&r,&rect,&clip))return;
    DWORD clear=RGB(GetBValue(REC_CLEAR),GetGValue(REC_CLEAR),GetRValue(REC_CLEAR));
    for(int y=r.top;y<r.bottom;y++){
        DWORD *row=rec.picker.pixels+(size_t)y*rec.picker.size.cx+r.left;
        for(int i=0;i<r.right-r.left;i++){
            DWORD rgb=row[i]&0xffffff;
            row[i]=keyed&&rgb==clear?0:0xff000000u|rgb;
        }
    }
}
static RECT recPickTag(RECT client,RECT area){
    if(!rec.dragging)return rec.hint;
    RECT screen=rec.pickScreen,clip;
    OffsetRect(&screen,-rec.desktop.left,-rec.desktop.top);
    if(!IntersectRect(&clip,&screen,&client))clip=client;
    LONG width=min(clip.right-clip.left,recPx(136)),height=min(clip.bottom-clip.top,recPx(26));
    LONG x=max(clip.left,min(clip.right-width,area.left)),y=area.top-height-recPx(4);
    if(y<clip.top)y=area.bottom+recPx(4);
    y=max(clip.top,min(clip.bottom-height,y));
    return (RECT){x,y,x+width,y+height};
}
static void recDrawPickTag(HDC dc,RECT box,RECT hole){
    if(rec.dragging){
        WCHAR sz[72];
        StringCchPrintfW(sz,72,L"%ld × %ld",hole.right-hole.left,hole.bottom-hole.top);
        RECT through;
        if(IntersectRect(&through,&box,&hole))recFill(dc,through,REC_CLEAR);
        smoothBoxStep(dc,box.left,box.top,box.right-box.left,box.bottom-box.top,
            recPx(min(13,rec.pick.radius)),rec.pick.bg,rec.pick.edge,recPx(pixelStep));
        recText(dc,box,sz,rec.pick.fg);
    }else{
        smoothBoxStep(dc,box.left,box.top,box.right-box.left,box.bottom-box.top,
            recPx(rec.pick.radius),rec.pick.bg,rec.pick.edge,recPx(pixelStep));
        RECT top=box;top.bottom-=recPx(26);
        recText(dc,top,rec.gif?T(48):T(49),rec.pick.fg);
        box.top+=recPx(25);
        recText(dc,box,recWord(4),rec.pick.fg);
    }
}
static void recDrawCountdown(HDC dc,RECT client){
    WCHAR line[96];
    recFill(dc,client,REC_CLEAR);
    smoothBoxStep(dc,0,0,client.right,client.bottom,recPx(min(rec.pick.radius,20)),rec.pick.bg,rec.pick.edge,recPx(pixelStep));
    RECT top=client;top.top+=recPx(7);top.bottom=recPx(37);
    RECT lower=client;lower.top=top.bottom;lower.bottom-=recPx(7);
    StringCchPrintfW(line,ARRAYSIZE(line),recWord(5),rec.countdown);
    recText(dc,top,line,rec.pick.fg);
    StringCchPrintfW(line,ARRAYSIZE(line),L"%s%s",recWord(1),rec.keyEsc?L"   Esc":L"");
    recText(dc,lower,line,rec.pick.accent);
}
// Use the same rectangle subtraction as the screenshot selector. Restore
// the previous label and the part leaving the hole, then clear new pixels.
// Repainting from scratch must yield an identical image for every drag.
static BOOL recDrawSelection(RECT client,BOOL first,RECT *changed){
    RECT dirty={0},hole={0},frame={0},bands[4],r;
    SetRectEmpty(changed);
    if(rec.dragging){
        hole=rec.area;OffsetRect(&hole,-rec.desktop.left,-rec.desktop.top);
        frame=hole;InflateRect(&frame,1,1);
    }
    RECT tag=recPickTag(client,hole);
    // A paint notification alone does not invalidate compositor-owned pixels.
    if(!first&&EqualRect(&frame,&rec.priorFrame)&&EqualRect(&tag,&rec.priorTag)&&
       EqualRect(&hole,&rec.priorHole))return TRUE;
    int n;
    if(first){
        recMaskRect(client,client,&dirty,REC_SHADE_PIXEL);
        recMaskRect(hole,client,&dirty,0);
    }else{
        recMaskRect(rec.priorTag,client,&dirty,REC_SHADE_PIXEL);
        n=regionStrips(rec.priorFrame,hole,bands);
        for(int i=0;i<n;i++)recMaskRect(bands[i],client,&dirty,REC_SHADE_PIXEL);
        n=regionStrips(hole,rec.priorHole,bands);
        for(int i=0;i<n;i++)recMaskRect(bands[i],client,&dirty,0);
        if(IntersectRect(&r,&rec.priorTag,&hole))recMaskRect(r,client,&dirty,0);
    }
    HDC dc=rec.picker.dc;
    int saved=SaveDC(dc);
    if(!saved)return FALSE;
    if(!SelectObject(dc,rec.font)){RestoreDC(dc,saved);return FALSE;}
    if(rec.dragging)recPickEdges(dc,frame);
    recDrawPickTag(dc,tag,hole);
    if(!RestoreDC(dc,saved)||!GdiFlush())return FALSE;
    n=regionStrips(frame,hole,bands);
    for(int i=0;i<n;i++)recMaskInk(bands[i],client,FALSE);
    recMaskInk(tag,client,TRUE);
    if(IntersectRect(&r,&frame,&client))UnionRect(&dirty,&dirty,&r);
    if(IntersectRect(&r,&tag,&client))UnionRect(&dirty,&dirty,&r);
    rec.priorHole=hole;rec.priorFrame=frame;rec.priorTag=tag;
    *changed=dirty;
    return TRUE;
}
static BOOL recPresentPicker(HWND panel){
    RECT client;
    if(!GetClientRect(panel,&client)||IsRectEmpty(&client))return FALSE;
    RecSurface *surface=&rec.picker;
    BOOL first=!surface->dc||surface->size.cx!=client.right||surface->size.cy!=client.bottom;
    if(first){
        recDropSurface(surface);
        if(!recMakeSurface(surface,client.right,client.bottom))return FALSE;
    }
    if(rec.state==REC_WAIT){
        int saved=SaveDC(surface->dc);
        if(!saved)return FALSE;
        if(!SelectObject(surface->dc,rec.font)){RestoreDC(surface->dc,saved);return FALSE;}
        recDrawCountdown(surface->dc,client);
        if(!RestoreDC(surface->dc,saved)||!GdiFlush())return FALSE;
        recMaskInk(client,client,TRUE);
        return recCommitSurface(panel,surface,255,TRUE,NULL);
    }
    RECT dirty;
    if(recDrawSelection(client,first,&dirty)){
        if(!first&&IsRectEmpty(&dirty))return TRUE;
        if(recCommitSurface(panel,surface,REC_PICK_ALPHA,TRUE,first?NULL:&dirty))return TRUE;
    }
    // A failed submission must never count as the previous successful
    // frame, even if a retry uses exactly the same pointer position.
    recDropSurface(surface);
    return FALSE;
}
