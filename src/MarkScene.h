#pragma once
// A capture owns all live geometry, undo records and image resources. History
// stores only changed objects, selection and ordering. It never stores a copy of the screen.
#include "MarkGeometry.h"
#include "ProjectApi.h"
#include <stdlib.h>
#include <commdlg.h>
#include "../shared/Tools.h"
typedef struct { BYTE mask[MAX_MARKS]; int count,focus; RECT frame; double angle; } MarkPick;
typedef struct { Mark m; int pos; } MarkEntry;
// Live tools still use byte masks; a history entry only needs one bit per layer.
typedef struct { BYTE mask[(MAX_MARKS+7)/8]; int count,focus; RECT frame; double angle; } SavedPick;
typedef struct { SavedPick before,after; MarkEntry *items;int count,*order;size_t cost;BOOL add,remove; } MarkDelta;
typedef struct {MarkCanvas c; HBITMAP bmp; HGDIOBJ prev;} Scratch;
static struct {
    HMODULE dll,projectDLL;
    ProjectRead loadFile;ProjectClose closeFile;
    ProjectWrite saveFile;ProjectExport exportFile;
    ProjectFrame doc;
    int cropSlot;
    BOOL modified;
    BOOL (*init)(void); void (*close)(void);
    BOOL (*paint)(MarkCanvas*,const Mark*);
    BOOL (*lights)(MarkCanvas*,const Mark*,int,const RECT*);
    SIZE (*measure)(const Mark*);
    BOOL (*caretAt)(const Mark*,int,RECT*);
    void *(*file)(LPCWSTR,int*,int*);
    void *(*bitmap)(HBITMAP,int*,int*);
    void *(*pngStream)(IStream*,int*,int*);
    void (*freeImage)(void*);
    Mark *list; int n,action,grip;
    MarkPick pick,downPick,dragPick;
    RECT dragBox,marquee;
    double dragAngle;
    SYSnap guideX,guideY;
    BOOL guides,duplicate,hexEdit,hasSample;
    int lastGrip,lastFocus;
    MarkStyle sample,favorites[23];unsigned savedStyles,changedStyles;
    HCURSOR rotateCursor;
    int zoom,wheel;POINT pan,mouse;BOOL mouseKnown;
    MarkDelta *changes; int used,cursor,oldest; size_t historyCost;
    MarkStyle hexOriginal,style[23]; unsigned dirty;
    BOOL ready,modal,text,clone,stylus,consumedEsc,moveRecorded,tileDamage;
    int kind,scale,penCap;
    POINT start,source,*path,*shape; int pathN,pathCap,shapeN,shapeCap;
    RECT shapeBase;
    WPARAM repeatKey;
    WCHAR *buffer;int caret,anchor;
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
    if(z->prev&&z->prev!=HGDI_ERROR)SelectObject(z->c.dc,z->prev);
    if(z->c.dc)DeleteDC(z->c.dc);
    if(z->bmp)DeleteObject(z->bmp);
    *z=(Scratch){0};
}
static BOOL makeScratch(Scratch *z,RECT area,HANDLE mapping){
    if(!shot.ctl||!markAreaValid(area))return FALSE;
    int w=area.right-area.left,h=area.bottom-area.top;
    if((UINT64)w*h>PROJECT_PIXELS)return FALSE;
    if(!z->bmp||z->c.w<w||z->c.h<h||mapping){
        dropScratch(z);
        BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=w,.biHeight=-h,
                         .biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
        z->c.dc=CreateCompatibleDC(NULL);
        if(z->c.dc)z->bmp=CreateDIBSection(z->c.dc,&bi,DIB_RGB_COLORS,(void**)&z->c.pixels,mapping,0);
        if(z->bmp&&z->c.pixels)z->prev=SelectObject(z->c.dc,z->bmp);
        if(!z->prev||z->prev==HGDI_ERROR){dropScratch(z);return FALSE;}
        z->c.w=w;z->c.h=h;
    }
    z->c.x=area.left;z->c.y=area.top;
    z->c.source=shot.bgra;z->c.sourceW=shot.ctl->width;z->c.sourceH=shot.ctl->height;
    return TRUE;
}
static RECT markBox(const Mark *m){return markLocalBox(m);}
static RECT markExtent(const Mark *m){
    if(m->tool==22)return lb.desktop;
    RECT r=visualBox(m);int pad=max(28,m->style.width*(m->tool==8?4:1)+8);
    InflateRect(&r,pad,pad);return r;
}
enum { STUDIO_TILE_W=1024,STUDIO_TILE_H=512 };
// A project can be panned past the edge of its image. Clip to the client,
// then redraw whole presentation tiles so a moved layer uses the same
// raster origin and edge coverage as a full paint. Keep the old and new
// regions separate: Windows coalesces them even across several mouse moves.
static int damageEdge(int edge,int pan,int zoom,int limit){
    INT64 x=((INT64)edge-pan)*zoom;
    return x<=0?0:x>=limit?limit:(int)x;
}
static void dirtyArtwork(RECT r){
    if(!inProject()&&ed.zoom<=1){barRedraw(shot.early,r);return;}
    if(!shot.early)return;
    RECT view=inProject()?projectView:lb.desktop;
    int z=max(1,ed.zoom);
    r.left=damageEdge(r.left,ed.pan.x,z,view.right);
    r.top=damageEdge(r.top,ed.pan.y,z,view.bottom);
    r.right=damageEdge(r.right,ed.pan.x,z,view.right);
    r.bottom=damageEdge(r.bottom,ed.pan.y,z,view.bottom);
    if(IsRectEmpty(&r))return;
    r.left=r.left/STUDIO_TILE_W*STUDIO_TILE_W;
    r.top=r.top/STUDIO_TILE_H*STUDIO_TILE_H;
    r.right=min(view.right,((r.right-1)/STUDIO_TILE_W+1)*STUDIO_TILE_W);
    r.bottom=min(view.bottom,((r.bottom-1)/STUDIO_TILE_H+1)*STUDIO_TILE_H);
    ed.tileDamage=TRUE;
    // Already in client coordinates. A tile can equal the dimensions of a
    // smaller image, which barRedraw would interpret as a full-view request.
    InvalidateRect(shot.early,&r,FALSE);
}
static void dirtyMark(const Mark*m){
    if(!m)return;
    if(m->tool==22){barRedraw(shot.early,lb.desktop);return;}
    dirtyArtwork(markExtent(m));
}
static Mark *focusedMark(void){return ed.pick.focus>0&&ed.pick.focus<=ed.n?&ed.list[ed.pick.focus-1]:NULL;}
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
        PAINT_PROC(lights,markPaintLights);PAINT_PROC(paint,markPaint);PAINT_PROC(measure,markTextSize);PAINT_PROC(file,markImage);
        PAINT_PROC(caretAt,markTextCaret);
        PAINT_PROC(pngStream,markPngStream);PAINT_PROC(bitmap,markImageFromBitmap);PAINT_PROC(freeImage,markFreeImage);
#undef PAINT_PROC
        if(ed.init&&ed.close&&ed.lights&&ed.paint&&ed.measure&&ed.file&&ed.bitmap&&ed.freeImage&&ed.init()){
            ed.ready=TRUE;return TRUE;
        }
        FreeLibrary(ed.dll);ed.dll=NULL;
    }
    return FALSE;
}
static BOOL studioPrepare(void){
    if(ed.list)return TRUE;
    ed.buffer=calloc(PROJECT_TEXT+1,sizeof(WCHAR));
    ed.list=calloc(MAX_MARKS,sizeof(Mark));ed.changes=calloc(MARK_HISTORY,sizeof(MarkDelta));
    if(!ed.list||!ed.changes||!ed.buffer){free(ed.buffer);ed.buffer=NULL;free(ed.list);free(ed.changes);ed.list=NULL;ed.changes=NULL;return FALSE;}
    WCHAR path[MAX_PATH];styleFile(path);
    ed.guides=smartGuides();
    for(int i=5;i<=22;i++){
        MarkStyle s={.stroke=RGB(239,64,62),.alpha=255,.fill=RGB(217,43,59),.width=3,.size=25,
            .outline=RGB(10,10,10),.outlineAlpha=255,.amount=12,.radius=3};
        StringCchCopyW(s.font,LF_FACESIZE,L"Segoe UI");StringCchCopyW(s.emoji,16,L"🙂");
        if(textTool(i)||i==12){s.stroke=RGB(255,255,255);s.bold=1;s.width=i==10?2:0;s.fillAlpha=i==10?0:255;s.radius=7;s.size=i==12?19:25;}
        if(i==15||i==16)s.size=32;
        if(i==16){s.stroke=0;s.fill=RGB(255,255,255);s.fillAlpha=255;s.width=2;}
        if(i==17){s.stroke=RGB(255,231,0);s.alpha=130;}
        if(i==21)s.width=2;
        if(i==22)s.amount=27;
        for(int j=0;j<2&&!testing;j++){
            MarkStyle saved={0};
            BOOL loaded=GetPrivateProfileStructW(j?L"favorites":L"styles-v2",barIds[i-1],&saved,sizeof(saved),path);
            if(!loaded&&!j)loaded=GetPrivateProfileStructW(L"styles-v1",barIds[i-1],&saved,offsetof(MarkStyle,pointer),path);
            if(loaded&&(unsigned)saved.pointer<=11
               &&saved.width>=0&&saved.width<=40&&saved.size>=8&&saved.size<=384&&saved.amount>0&&saved.amount<=50
               &&saved.dash>=0&&saved.dash<=2&&saved.radius>=0&&saved.radius<=200
               &&(unsigned)saved.alpha<=255&&(unsigned)saved.fillAlpha<=255&&(unsigned)saved.outlineAlpha<=255){
                saved.font[LF_FACESIZE-1]=0;saved.emoji[15]=0;
                if(j){ed.favorites[i]=saved;ed.savedStyles|=1u<<i;}else s=saved;
            }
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
#include "EditorWords.h"
#include "ProjectCheckpoint.h"
#include "MarkHistory.h"
static void studioEnd(void){
    if(shot.early)KillTimer(shot.early,6604);
    markBarReset();assistReset();forgetCheckpoint();editorBarReset();
    if(ed.rotateCursor)DestroyCursor(ed.rotateCursor);
    if((ed.dirty||ed.changedStyles)&&!testing){
        WCHAR f[MAX_PATH];styleFile(f);
        if(ed.changedStyles&1)WritePrivateProfileStringW(L"editor",L"SmartGuides",ed.guides?L"1":L"0",f);
        for(int i=5;i<=22;i++){
            if(ed.dirty&(1u<<i))WritePrivateProfileStructW(L"styles-v2",barIds[i-1],&ed.style[i],sizeof(MarkStyle),f);
            if(ed.changedStyles&(1u<<i))WritePrivateProfileStructW(L"favorites",barIds[i-1],&ed.favorites[i],sizeof(MarkStyle),f);
        }
    }
    for(int i=0;i<ed.n;i++)releaseMark(&ed.list[i]);
    for(int i=0;i<ed.used;i++)freeDelta(historyAt(i));
    for(int i=0;i<ed.imageN;i++)ed.freeImage(ed.images[i]);
    free(ed.list);free(ed.changes);free(ed.buffer);free(ed.path);free(ed.shape);
    dropScratch(&ed.temp);
    if(ed.doc.owner)ed.closeFile(&ed.doc);
    if(ed.projectDLL)FreeLibrary(ed.projectDLL);
    if(ed.ready)ed.close();
    if(ed.dll)FreeLibrary(ed.dll);
    ZeroMemory(&ed,sizeof(ed));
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
static BOOL compositeLayers(Scratch *z,RECT r,HANDLE map,const RECT *extents){
    if(!shot.ctl||!shot.bgra||r.left<0||r.top<0||r.right>shot.ctl->width||r.bottom>shot.ctl->height)return FALSE;
    if(!makeScratch(z,r,map))return FALSE;
    MarkCanvas *c=&z->c;
    int w=r.right-r.left,h=r.bottom-r.top;GdiFlush();
    for(int y=0;y<h;y++)memcpy(c->pixels+(size_t)y*c->w,
        c->source+(size_t)(r.top+y)*c->sourceW+r.left,w*sizeof(DWORD));
    BOOL lights=FALSE;
    for(int i=0;i<ed.n;i++){
        Mark*m=&ed.list[i];if(m->tool==22){lights=TRUE;continue;}
        RECT overlap,bounds=extents?extents[i]:markExtent(m);
        if(!IntersectRect(&overlap,&bounds,&r))continue;
        if(textTool(m->tool)&&(!m->text||!*m->text))continue;
        if(!ed.ready||!ed.paint(c,m))return FALSE;
    }
    if(lights&&(!ed.ready||!ed.lights(c,ed.list,ed.n,NULL)))return FALSE;
    GdiFlush();return TRUE;
}
static BOOL composite(Scratch *z,RECT r,HANDLE map){
    return compositeLayers(z,r,map,NULL);
}
static void paintScene(HDC dc,RECT clip,const RECT *extents){
    if(!ed.n||!shot.bgra)return;
    RECT area={0},r;
    for(int i=0;i<ed.n;i++){RECT b=extents?extents[i]:markExtent(&ed.list[i]);if(IntersectRect(&r,&b,&clip))UnionRect(&area,&area,&r);}
    if(!IntersectRect(&area,&area,&lb.desktop))return;
    // A damage tile never keeps a full monitor-sized surface alive.
    for(int y=area.top;y<area.bottom;y+=512)for(int x=area.left;x<area.right;x+=768){
        RECT tile={x,y,min(x+768,area.right),min(y+512,area.bottom)};
        if(RectVisible(dc,&tile)&&compositeLayers(&ed.temp,tile,NULL,extents))
            BitBlt(dc,x,y,tile.right-x,tile.bottom-y,ed.temp.c.dc,0,0,SRCCOPY);
    }
}
static void fitLasso(RECT r);
#include "RenderMarks.h"
static BOOL stageDensity(Session *s,RECT area){
    if(!markAreaValid(area))return FALSE;
    int w=area.right-area.left,h=area.bottom-area.top;
    if(w<1||h<1||area.left<0||area.top<0||area.right>s->width||area.bottom>s->height||
       !syScreenFrameBytes(s->width,s->height))return FALSE;
    BOOL logical=nativeDensity();
    int factor=logical?1:2;
    int dw=outputEdge(w,s->percent),dh=outputEdge(h,s->percent);
    if(logical){
        if(dw<1||dh<1||dw>w||dh>h||!shot.bgra)return FALSE;
    }else if(max(s->width,s->height)>2560||min(s->width,s->height)>1440||dw<w||dh<h||dw>2*w||dh>2*h)return FALSE;
    HANDLE source=NULL,remote=NULL;
    const DWORD *base=shot.bgra;
    if(!logical){
        if(!DuplicateHandle(worker,(HANDLE)(INT_PTR)s->denseSection,GetCurrentProcess(),&source,FILE_MAP_READ,FALSE,0))return FALSE;
        base=MapViewOfFile(source,FILE_MAP_READ,0,0,(SIZE_T)s->width*s->height*16);
        CloseHandle(source);if(!base)return FALSE;
    }
    HANDLE dest=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,dw*dh*4,NULL);
    Scratch z={0};BOOL ok=dest&&makeScratch(&z,(RECT){0,0,dw,dh},dest);
    if(ok&&dw==2*w&&dh==2*h){
        for(int y=0;y<dh;y++)CopyMemory(z.c.pixels+y*dw,base+(area.top*2+y)*2*s->width+area.left*2,dw*4);
    }else if(ok){
        BITMAPINFO bi={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=s->width*factor,
            .biHeight=-h*factor,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
        SetStretchBltMode(z.c.dc,HALFTONE);SetBrushOrgEx(z.c.dc,0,0,NULL);
        // Limit the top-down source to the exact selected rows so the GDI
        // bottom-origin ySrc convention cannot mirror the crop offset.
        const DWORD *rows=base+(size_t)area.top*factor*factor*s->width;
        ok=StretchDIBits(z.c.dc,0,0,dw,dh,area.left*factor,0,w*factor,h*factor,rows,&bi,DIB_RGB_COLORS,SRCCOPY)>0;
        GdiFlush();
    }
    if(!logical)UnmapViewOfFile(base);
    // Scale vector geometry, effects and masks against the independently
    // redrawn crop. No unredacted pixels are forwarded to clipboard or OCR.
    if(ok)ok=renderAnnotations(&z,area);
    GdiFlush();dropScratch(&z);
    if(ok)ok=DuplicateHandle(GetCurrentProcess(),dest,worker,&remote,FILE_MAP_READ,FALSE,0);
    if(dest)CloseHandle(dest);
    if(ok&&logical)s->afterOptions|=AF_LOGICAL;
    if(ok){s->denseWidth=dw;s->denseHeight=dh;s->masked=ed.kind>1;s->output=(INT64)(INT_PTR)remote;}
    return ok;
}
#include "../shared/ImageOutput.h"
static LPCWSTR scaleHint(BOOL large);
static BOOL exportFits(RECT area,int scale){
    if(!markAreaValid(area))return FALSE;
    int w=area.right-area.left,h=area.bottom-area.top;
    int64_t x=outputEdge(w,scale),y=outputEdge(h,scale);
    if(x<1||y<1)return FALSE;
    if(renderSource)return renderFits(x,y);
    if(inProject())return x<=32768&&y<=32768&&x*y<=PROJECT_PIXELS;
    if((ed.n||ed.kind>1)&&(UINT64)w*h>67108864)return FALSE;
    if(denseReady())return x<=32767&&y<=32767&&x*y<=67108864;
    return syOutputSize(w,h,scale,cfg.v[SAVE]).width!=0;
}
static BOOL stageCrop(RECT area,StagedCrop *local){
    if(!shot.decision||!shot.haveFrame)return TRUE;
    if(ed.kind==3){fitLasso(area);if(!ed.shape||ed.shapeN<3)return FALSE;}
    Session *s=shot.ctl;
    if(s->cmd==SCROLL_REGION&&(ed.n||ed.kind>1)){
        studioNotice(captureLabel(PLAIN_SCROLL));return FALSE;
    }
    s->percent=currentPercent();
    if(!exportFits(area,s->percent)){studioNotice(scaleHint(TRUE));return FALSE;}
    if(renderSource){
        // Only coordinates and geometry cross this boundary. In particular
        // desktop OutputScale and the flattened preview are never used here.
        s->masked=ed.kind>1;
        return TRUE;
    }
    if(ed.n||ed.kind>1)s->afterOptions|=AF_COMPOSITED;
    else s->afterOptions&=~AF_COMPOSITED;
    if(nativeDensity()){
        // Percent in the worker is relative to the physical frame. The UI
        // shows density relative to 96 DPI, so never enlarge it a second time.
        BOOL logical=s->percent==100;
        s->percent=100;
        if(logical)return stageDensity(s,area);
    }else if(denseReady()&&s->percent>100)return stageDensity(s,area);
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
    // The tray just painted this exact DIB. Keep the bitmap alive through
    // publication instead of remapping and faulting in the edited crop.
    // dropScratch still deselects it and closes the temporary DC.
    if(ok&&local&&s->percent==100&&s->cmd==SY_REGION){
        local->image=(FinalPixels){z.c.pixels,z.c.w,z.c.h,z.c.w,FALSE};
        local->dib=z.bmp;z.bmp=NULL;
        local->section=map;map=NULL;
    }
    dropScratch(&z);if(map)CloseHandle(map);
    if(ok){s->masked=ed.kind>1;s->output=(INT64)(INT_PTR)remote;}
    return ok;
}
static inline BOOL stageResult(RECT area){return stageCrop(area,NULL);}
