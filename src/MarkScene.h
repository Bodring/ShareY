#pragma once
// A capture owns all live geometry, undo records and image resources. History
// stores only the object being edited. It never stores a copy of the screen.
#include "MarkApi.h"
#include <stdlib.h>
#include <commdlg.h>
#include "../shared/Tools.h"
typedef struct { Mark m; int pos; BOOL add,remove; } MarkDelta;
typedef struct {MarkCanvas c; HBITMAP bmp; HGDIOBJ prev;} Scratch;
static struct {
    HMODULE dll;
    BOOL (*init)(void); void (*close)(void);
    BOOL (*paint)(MarkCanvas*,const Mark*);
    SIZE (*measure)(const Mark*);
    BOOL (*caretAt)(const Mark*,int,RECT*);
    void *(*file)(LPCWSTR,int*,int*);
    void *(*bitmap)(HBITMAP,int*,int*);
    void (*freeImage)(void*);
    Mark *list; int n,selected,action,grip;
    MarkDelta *changes; int used,cursor;
    MarkStyle style[23]; unsigned dirty;
    BOOL ready,modal,text,clone,stylus,consumedEsc,moveRecorded;
    int kind,scale,penCap;
    POINT start,source,*path,*shape; int pathN,pathCap,shapeN,shapeCap;
    RECT shapeBase;
    Mark original;
    WCHAR buffer[MARK_TEXT];int caret,anchor;
    void *images[64]; int imageN;
    SIZE imageSize[64];
    UINT64 imageBytes;
    Scratch temp;
    ULONGLONG lastClick;POINT click;
    RECT notice; WCHAR message[180];
} ed;
static BOOL inStudio(void){return shot.decision&&shot.haveFrame&&shot.ctl;}
static int studioTool(void){return shot.ctl&&shot.ctl->tool?shot.ctl->tool:1;}
static void studioNotice(LPCWSTR text){
    if(!shot.early)return;
    StringCchCopyW(ed.message,ARRAYSIZE(ed.message),text);
    RECT r=lb.work;int cx=(r.left+r.right)/2;
    ed.notice=(RECT){max(r.left,cx-250),r.bottom-66,min(cx+250,r.right),r.bottom-32};
    barRedraw(shot.early,ed.notice);SetTimer(shot.early,6604,2200,NULL);
}
static void dropScratch(Scratch *z){
    if(z->prev)SelectObject(z->c.dc,z->prev);
    if(z->c.dc)DeleteDC(z->c.dc);
    if(z->bmp)DeleteObject(z->bmp);
    *z=(Scratch){0};
}
static BOOL makeScratch(Scratch *z,RECT area,HANDLE mapping){
    int w=area.right-area.left,h=area.bottom-area.top;
    if(w<1||h<1||(UINT64)w*h>67108864)return FALSE;
    if(!z->bmp||z->c.w<w||z->c.h<h||mapping){
        dropScratch(z);
        BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=w,.biHeight=-h,
                         .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
        z->c.dc=CreateCompatibleDC(NULL);
        if(z->c.dc)z->bmp=CreateDIBSection(z->c.dc,&bi,DIB_RGB_COLORS,(void**)&z->c.pixels,mapping,0);
        if(z->bmp)z->prev=SelectObject(z->c.dc,z->bmp);
        if(!z->prev||z->prev==HGDI_ERROR){dropScratch(z);return FALSE;}
        z->c.w=w;z->c.h=h;
    }
    z->c.x=area.left;z->c.y=area.top;
    z->c.source=shot.bgra;z->c.sourceW=shot.ctl->width;z->c.sourceH=shot.ctl->height;
    return TRUE;
}
static RECT markBox(const Mark *m){
    RECT b={min(m->a.x,m->b.x),min(m->a.y,m->b.y),max(m->a.x,m->b.x),max(m->a.y,m->b.y)};
    if(m->tool==9&&m->count>0){
        b=(RECT){m->points[0].x,m->points[0].y,m->points[0].x,m->points[0].y};
        for(int i=1;i<m->count;i++){
            POINT v=m->points[i];b.left=min(v.x,b.left);b.right=max(v.x,b.right);
            b.top=min(v.y,b.top);b.bottom=max(v.y,b.bottom);
        }
    }
    if(b.left==b.right)b.right++;if(b.top==b.bottom)b.bottom++;
    return b;
}
static RECT markExtent(const Mark *m){
    if(m->tool==22)return lb.desktop;
    RECT r=markBox(m);int pad=max(10,m->style.width*(m->tool==8?4:1)+8);
    InflateRect(&r,pad,pad);return r;
}
static void dirtyMark(const Mark*m){if(m)barRedraw(shot.early,markExtent(m));}
static Mark *focusedMark(void){return ed.selected>0&&ed.selected<=ed.n?&ed.list[ed.selected-1]:NULL;}
static BOOL textTool(int t){return t==10||t==11;}
static MarkStyle *activeStyle(void){
    Mark *m=focusedMark();return m?&m->style:&ed.style[studioTool()];
}
static BOOL startPaint(void){
    if(ed.ready)return TRUE;
    WCHAR path[MAX_PATH];StringCchCopyW(path,MAX_PATH,engine);
    WCHAR *p=wcsrchr(path,L'\\');
    if(!p||FAILED(StringCchCopyW(p+1,MAX_PATH-(p+1-path),L"MarkPaint.dll")))return FALSE;
    ed.dll=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(ed.dll){
#define PAINT_PROC(field,exp) ed.field=(void*)GetProcAddress(ed.dll,#exp)
        PAINT_PROC(init,markPaintStart);PAINT_PROC(close,markPaintStop);
        PAINT_PROC(paint,markPaint);PAINT_PROC(measure,markTextSize);PAINT_PROC(file,markImage);
        PAINT_PROC(caretAt,markTextCaret);
        PAINT_PROC(bitmap,markImageFromBitmap);PAINT_PROC(freeImage,markFreeImage);
#undef PAINT_PROC
        if(ed.init&&ed.close&&ed.paint&&ed.measure&&ed.file&&ed.bitmap&&ed.freeImage&&ed.init()){
            ed.ready=TRUE;return TRUE;
        }
        FreeLibrary(ed.dll);ed.dll=NULL;
    }
    return FALSE;
}
static void styleFile(WCHAR path[MAX_PATH]){StringCchPrintfW(path,MAX_PATH,L"%s\\native-tools.ini",dataDir);}
static BOOL studioPrepare(void){
    if(ed.list)return TRUE;
    ed.list=calloc(MAX_MARKS,sizeof(Mark));ed.changes=calloc(MARK_HISTORY,sizeof(MarkDelta));
    if(!ed.list||!ed.changes){free(ed.list);free(ed.changes);ed.list=NULL;ed.changes=NULL;return FALSE;}
    WCHAR path[MAX_PATH];styleFile(path);
    for(int i=5;i<=22;i++){
        MarkStyle s={.stroke=RGB(239,64,62),.alpha=255,.fill=RGB(217,43,59),.width=3,.size=25,
            .outline=RGB(10,10,10),.outlineAlpha=255,.amount=12,.radius=3};
        StringCchCopyW(s.font,LF_FACESIZE,L"Segoe UI");StringCchCopyW(s.emoji,16,L"🙂");
        if(textTool(i)||i==12){s.stroke=RGB(255,255,255);s.bold=1;s.width=i==10?2:0;s.fillAlpha=i==10?0:255;s.radius=7;s.size=i==12?19:25;}
        if(i==16){s.stroke=0;s.fill=RGB(255,255,255);s.fillAlpha=255;s.width=2;}
        if(i==17){s.stroke=RGB(255,231,0);s.alpha=130;}
        if(i==21)s.width=2;
        if(i==22)s.amount=27;
        MarkStyle saved;
        if(!testing&&GetPrivateProfileStructW(L"styles-v1",barIds[i-1],&saved,sizeof(saved),path)
           &&saved.width>=0&&saved.width<=40&&saved.size>=8&&saved.size<=160&&saved.amount>0&&saved.amount<=50
           &&saved.dash>=0&&saved.dash<=2&&saved.radius>=0&&saved.radius<=200
           &&(unsigned)saved.alpha<=255&&(unsigned)saved.fillAlpha<=255&&(unsigned)saved.outlineAlpha<=255){
            saved.font[LF_FACESIZE-1]=0;saved.emoji[15]=0;s=saved;
        }
        ed.style[i]=s;
    }
    return TRUE;
}
static void releaseMark(Mark *m){
    free((void*)m->points);free((void*)m->text);*m=(Mark){0};
}
static BOOL dupMark(Mark *to,const Mark *m){
    *to=*m;
    to->points=m->count?malloc((size_t)m->count*sizeof(POINT)):NULL;
    to->text=m->text?_wcsdup(m->text):NULL;
    if((m->count&&!to->points)||(m->text&&!to->text)){releaseMark(to);return FALSE;}
    if(m->count)memcpy((void*)to->points,m->points,(size_t)m->count*sizeof(POINT));return TRUE;
}
static void studioEnd(void){
    if(shot.early)KillTimer(shot.early,6604);
    markBarReset();assistReset();
    if(ed.dirty&&!testing){
        WCHAR f[MAX_PATH];styleFile(f);
        for(int i=5;i<=22;i++)if(ed.dirty&(1u<<i))
            WritePrivateProfileStructW(L"styles-v1",barIds[i-1],&ed.style[i],sizeof(MarkStyle),f);
    }
    for(int i=0;i<ed.n;i++)releaseMark(&ed.list[i]);
    for(int i=0;i<ed.used;i++)releaseMark(&ed.changes[i].m);
    for(int i=0;i<ed.imageN;i++)ed.freeImage(ed.images[i]);
    free(ed.list);free(ed.changes);free(ed.path);free(ed.shape);
    releaseMark(&ed.original);
    dropScratch(&ed.temp);
    if(ed.ready)ed.close();
    if(ed.dll)FreeLibrary(ed.dll);
    ZeroMemory(&ed,sizeof(ed));
}
static void setFocusMark(HWND w,int pos){
    dirtyMark(focusedMark());ed.selected=pos;Mark*m=focusedMark();dirtyMark(m);
    markBarLayout(w,m?m->tool:studioTool());
}
static void recordDelta(int index,BOOL added,BOOL removed){
    MarkDelta op={.pos=index,.add=added,.remove=removed};
    if(!added&&!dupMark(&op.m,&ed.list[index])){
        // Discard history on allocation failure, never leave stale object indices.
        while(ed.used)releaseMark(&ed.changes[--ed.used].m);
        ed.cursor=0;return;
    }
    while(ed.used>ed.cursor)releaseMark(&ed.changes[--ed.used].m);
    if(ed.used==MARK_HISTORY){
        releaseMark(&ed.changes[0].m);memmove(ed.changes,ed.changes+1,(MARK_HISTORY-1)*sizeof(op));ed.used--;
    }
    ed.changes[ed.used++]=op;ed.cursor=ed.used;
}
static void popMark(int pos,Mark *out){
    *out=ed.list[pos];dirtyMark(out);
    --ed.n;memmove(&ed.list[pos],&ed.list[pos+1],(ed.n-pos)*sizeof(Mark));
    ed.list[ed.n]=(Mark){0};
}
static void undoMark(HWND w,BOOL redo){
    if(redo?ed.cursor==ed.used:!ed.cursor)return;
    setFocusMark(w,0);
    MarkDelta *d=&ed.changes[redo?ed.cursor++:--ed.cursor];int i=d->pos;
    if(redo?d->remove:d->add)popMark(i,&d->m);
    else{
        if(d->add||d->remove){
            memmove(&ed.list[i+1],&ed.list[i],(ed.n-i)*sizeof(Mark));
            ed.list[i]=(Mark){0};ed.n++;
        }
        Mark tmp=ed.list[i];dirtyMark(&tmp);ed.list[i]=d->m;d->m=tmp;
        setFocusMark(w,i+1);
    }
}
static BOOL pushPoint(POINT **arr,int *n,int *capacity,POINT p){
    if(*n&&(*arr)[*n-1].x==p.x&&(*arr)[*n-1].y==p.y)return TRUE;
    if(*n>=MARK_PATH){(*arr)[*n-1]=p;return TRUE;}
    if(*n>=*capacity){
        int nc=*capacity?*capacity*2:128;POINT *q=realloc(*arr,nc*sizeof(POINT));if(!q)return FALSE;
        *arr=q;*capacity=nc;
    }
    (*arr)[(*n)++]=p;return TRUE;
}
static BOOL composite(Scratch *z,RECT r,HANDLE map){
    if(!shot.ctl||!shot.bgra||r.left<0||r.top<0||r.right>shot.ctl->width||r.bottom>shot.ctl->height)return FALSE;
    if(!makeScratch(z,r,map))return FALSE;
    MarkCanvas *c=&z->c;
    int w=r.right-r.left,h=r.bottom-r.top;GdiFlush();
    for(int y=0;y<h;y++)memcpy(c->pixels+(size_t)y*c->w,
        c->source+(size_t)(r.top+y)*c->sourceW+r.left,w*sizeof(DWORD));
    for(int i=0;i<ed.n;i++){
        Mark*m=&ed.list[i];RECT overlap,bounds=markExtent(m);
        if(!IntersectRect(&overlap,&bounds,&r))continue;
        if(textTool(m->tool)&&(!m->text||!*m->text))continue;
        if(!ed.ready||!ed.paint(c,m))return FALSE;
    }
    GdiFlush();return TRUE;
}
static void paintScene(HDC dc,RECT clip){
    if(!ed.n||!shot.bgra)return;
    RECT area={0},r;
    for(int i=0;i<ed.n;i++){RECT b=markExtent(&ed.list[i]);if(IntersectRect(&r,&b,&clip))UnionRect(&area,&area,&r);}
    if(!IntersectRect(&area,&area,&lb.desktop))return;
    // A damage tile never keeps a full monitor-sized surface alive.
    for(int y=area.top;y<area.bottom;y+=512)for(int x=area.left;x<area.right;x+=768){
        RECT tile={x,y,min(x+768,area.right),min(y+512,area.bottom)};
        if(RectVisible(dc,&tile)&&composite(&ed.temp,tile,NULL))
            BitBlt(dc,x,y,tile.right-x,tile.bottom-y,ed.temp.c.dc,0,0,SRCCOPY);
    }
}
static void fitLasso(RECT r);
#include "RenderMarks.h"
static BOOL stageResult(RECT area){
    if(!shot.decision||!shot.haveFrame)return TRUE;
    if(ed.kind==3){fitLasso(area);if(!ed.shape||ed.shapeN<3)return FALSE;}
    Session *s=shot.ctl;
    if(s->cmd==SCROLL_REGION&&(ed.n||ed.kind>1)){
        studioNotice(captureLabel(PLAIN_SCROLL));return FALSE;
    }
    s->percent=currentPercent();
    if(renderSource){
        // Only coordinates and geometry cross this boundary. In particular
        // desktop OutputScale and the flattened preview are never used here.
        INT64 w=((INT64)(area.right-area.left)*s->percent+50)/100;
        INT64 h=((INT64)(area.bottom-area.top)*s->percent+50)/100;
        if(!renderFits(w,h)){
            studioNotice(currentLanguage?L"Choose a smaller area or scale (24 MP, 16,384 px per side)":L"Уменьшите область или масштаб (24 Мп, до 16 384 по стороне)");
            return FALSE;
        }
        s->masked=ed.kind>1;
        return TRUE;
    }
    if(!ed.n&&ed.kind<=1)return TRUE;
    UINT64 count=(UINT64)(area.right-area.left)*(area.bottom-area.top);
    if(!count||count>67108864)return FALSE;
    DWORD bytes=(DWORD)(count*4);
    HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,bytes,NULL),remote=NULL;
    if(!map)return FALSE;
    Scratch z={0};BOOL ok=composite(&z,area,map);
    if(ok){
        for(size_t i=0;i<bytes/4;i++)z.c.pixels[i]|=0xff000000u;
        if(ed.kind>1)ok=assistMask(z.c.pixels,z.c.w,(RECT){0,0,z.c.w,z.c.h},ed.kind==3?ed.shape:NULL,ed.kind==3?ed.shapeN:0);
        if(ok)ok=DuplicateHandle(GetCurrentProcess(),map,worker,&remote,0,FALSE,DUPLICATE_SAME_ACCESS);
    }
    dropScratch(&z);CloseHandle(map);
    if(ok){s->masked=ed.kind>1;s->output=(INT64)(INT_PTR)remote;}
    return ok;
}
