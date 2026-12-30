#pragma once
#include "GalleryLabels.h"
#include "GalleryWords.h"
static int galleryTextWidth(HDC d,LPCWSTR s){
    SIZE size={0};GetTextExtentPoint32W(d,s,lstrlenW(s),&size);return size.cx;
}
static LPCWSTR galleryLabel(int code){
    static const LPCWSTR translations[6][3]={
        {L"Показать в папке",L"Копировать файл",L"Копировать путь"},
        {L"Show in folder",L"Copy file",L"Copy path"},
        {L"Im Ordner anzeigen",L"Datei kopieren",L"Pfad kopieren"},
        {L"Mostrar en la carpeta",L"Copiar archivo",L"Copiar ruta"},
        {L"Afficher dans le dossier",L"Copier le fichier",L"Copier le chemin"},
        {L"在文件夹中显示",L"复制文件",L"复制路径"}
    };
    return translations[currentLanguage<6?currentLanguage:1][code-300];
}

typedef struct { AlFile *file; int y,col,group; } AlCell;
typedef struct { WCHAR *key; HBITMAP bmp; unsigned touched;int side; } AlThumb;
typedef struct { RECT rect; int id,idx; } AlHit;
enum {
    AH_ALL=1,AH_STAR,AH_SETS,AH_FILTER,AH_DATE,AH_PREV,AH_NEXT,AH_ZOOM,AH_CLEAR,
    AH_TILE,AH_FAV,AH_CHECK,AH_OCR,AH_ADD,AH_CANCEL,AH_SAVE,AH_COPY,AH_BAR,AH_MONTH,AH_YEAR,AH_X,
    AH_ROOT,AH_SET,AH_MORE,AH_BOOK,AH_REFRESH,AH_RECENT,AH_SEND,AH_ACTIONS,AH_CAPTURE,AH_OPTIONS,
    AH_COMPARE,AH_VIEW,AH_EDIT,AH_EXPORT,AH_RESET,AH_SELECT_ALL,AH_QUICK,AH_TILE_EDIT,AH_TILE_COPY,AH_TILE_OCR,AH_TILE_PIN,AH_TRIM,AH_PIN,AH_PIXELS,AH_PREVIEW
};
typedef struct {
    HANDLE process,send,receive;
    WCHAR **paths,folder[MAX_PATH];
    int count,done,cap,errors,limit;
    BOOL busy;
    ULONGLONG started;
} AlJob;
typedef struct {
    BOOL searchText;
    int period;
    FILETIME since,until;
    AlJob lookup,copies;
    AlWorker *w;AlCell *cells;int n,cap;
    int scrub,scrubY,hoverY;
    int pad,months,at,tab,album,filter,zoom,scroll,total,cols,h,width,bottom,first,last;
    int hot,under,wheel,scrollBack,drag,hoverMonth,calendar,chooseYear,selected,selectedImages;
    int next,back,visible,visibleMonth,pending,waiting,findDate;
    int copied;
    BOOL naming,dirty,indexed,stale,captureQueued,retarget,skipOpen,selecting;
    int day,previousDay,pressedTile,selectionCursor;
    WCHAR *bookTarget,*pressedKey;
    SYSTEMTIME captured;
    AlFile *focus,*anchor,*jump;
    AlHit hits[1024];int hitCount;
    AlThumb cache[AL_CACHE];unsigned tick,version;int cacheSide,cacheLimit,pressed;
    WCHAR query[96];
} Album;
static Album *al;
enum { AL_COPY_NOTICE=6864, AL_DAY_TIMER=6886 };
static void alClearCopy(void){
    if(al&&al->copied){KillTimer(mainWnd,AL_COPY_NOTICE);al->copied=0;}
}
// Keep only a bookmark when the main window is hidden for a recording.
// All thumbnails, folder lists and the STA are still released.
static struct {
    int tab,album,filter,period,month,offset;
    BOOL searchText;
    WCHAR path[MAX_PATH];
} alResume;
static int alFirst(void);
static int alTrackIndex(int y);
static void alRememberView(void){
    if(!al)return;
    alResume.tab=al->tab;alResume.album=al->album;alResume.filter=al->filter;alResume.period=al->period;alResume.searchText=al->searchText;
    if(!al->indexed||al->dirty)return;
    alResume.month=0;*alResume.path=0;
    int i=alFirst();
    if(i<al->n&&(al->scroll||al->at||al->tab||al->filter||al->period||*al->query)){
        AlCell *c=al->cells+i;
        alResume.offset=al->scroll-c->y;alResume.month=c->file->date/100;
        StringCchCopyW(alResume.path,MAX_PATH,c->file->path);
    }
}
// A pinned maximum stays at one column even when the window gets wider.
static int alZoomLevel=2;
static void changePage(int page);
static void moveItems(void);
static BOOL titleInBar(void);
static BOOL alPickFolder(HWND,WCHAR*);
static int alMenu(Entry*,int,POINT);
static BOOL alStackFilters(void){return al&&(ui.workspace.stackFilters||al->tab==2);}
static int alTop(void){return alStackFilters()?238:200;}
static int alLeft(void){return ui.rail+(ui.cw-ui.rail>=746?40:ui.workspace.inset);}
static int alRight(void){return ui.cw-36;}
static int alEnd(void){return alRight()-24;}
static void alRedraw(void){
    if(!mainWnd||ui.tab)return;
    RECT r={u(ui.rail),u(ui.edit.v[HEAD_HEIGHT]),u(ui.cw),u(ui.ch)};
    InvalidateRect(mainWnd,&r,FALSE);
}
static BOOL alTileAction(int id){return id==AH_QUICK||id==AH_TILE_EDIT||id==AH_TILE_COPY||id==AH_TILE_OCR||id==AH_TILE_PIN;}
static BOOL alDirtyTile(int idx){
    if(al->dirty||al->calendar||idx<0||idx>=al->n)return FALSE;
    for(int k=0;k<al->hitCount;k++){
        AlHit *hit=al->hits+k;
        if(hit->id!=AH_TILE||hit->idx!=idx)continue;
        RECT r=hit->rect;
        RECT pixels={u(r.left)-1,u(r.top)-1,u(r.right)+1,u(r.bottom)+1};
        InvalidateRect(mainWnd,&pixels,FALSE);return TRUE;
    }
    return FALSE;
}
static void alHover(int id,int idx,int month){
    if(!id)idx=-1;
    if(al->hot==id&&al->under==idx&&al->hoverMonth==month)return;
    BOOL tile=alTileAction(id)||id==AH_TILE||id==AH_FAV||id==AH_CHECK,prior=alTileAction(al->hot)||al->hot==AH_TILE||al->hot==AH_FAV||al->hot==AH_CHECK;
    BOOL local=(!id||tile)&&(!al->hot||prior)&&month<0&&al->hoverMonth<0;
    if(local&&prior)local=alDirtyTile(al->under);
    if(local&&tile)local=alDirtyTile(idx);
    al->hot=id;al->under=idx;al->hoverMonth=month;
    if(!local)alRedraw();
}
static AlFile *alByPath(WCHAR *key);
#include "GalleryJobs.h"
#include "CaptureLedger.h"
static void alClose(void){
    if(!al)return;
    KillTimer(mainWnd,AL_DAY_TIMER);
    alClearCopy();alCancelJob(&al->lookup);alCancelJob(&al->copies);
    if((al->drag||al->pressed)&&GetCapture()==mainWnd)ReleaseCapture();
    AlWorker *w=al->w;
    InterlockedExchange(&w->stop,1);SetEvent(w->wake);
    for(int i=0;i<AL_CACHE;i++)if(al->cache[i].bmp)DeleteObject(al->cache[i].bmp);
    free(al->cells);free(al);al=NULL;alRelease(w);
}
static void alSuspend(void){alRememberView();alClose();}
static const int alPeriods[]={0,1,7,30};
// Shift calendar dates before UTC conversion to allow 23/25 hour local days.
static BOOL alBoundary(SYSTEMTIME day,int offset,FILETIME *out){
    FILETIME wall;
    SYSTEMTIME utc;
    day.wHour=day.wMinute=day.wSecond=day.wMilliseconds=0;
    if(!SystemTimeToFileTime(&day,&wall))return FALSE;
    ULARGE_INTEGER ticks={.LowPart=wall.dwLowDateTime,.HighPart=wall.dwHighDateTime};
    ticks.QuadPart+=(LONGLONG)offset*(LONGLONG)AL_DAY;
    wall.dwLowDateTime=ticks.LowPart;wall.dwHighDateTime=ticks.HighPart;
    return FileTimeToSystemTime(&wall,&day)&&TzSpecificLocalTimeToSystemTime(NULL,&day,&utc)&&SystemTimeToFileTime(&utc,out);
}
static void alPeriod(int index){
    SYSTEMTIME today;GetLocalTime(&today);
    al->period=index;
    if(index&&(!alBoundary(today,1-alPeriods[index],&al->since)||!alBoundary(today,1,&al->until))){
        al->period=0;al->stale=TRUE;
    }
}
static int alDayNumber(SYSTEMTIME date){
    return date.wYear*10000+date.wMonth*100+date.wDay;
}
static int alDayBefore(SYSTEMTIME day){
    FILETIME wall;day.wHour=day.wMinute=day.wSecond=day.wMilliseconds=0;
    if(!SystemTimeToFileTime(&day,&wall))return -1;
    ULARGE_INTEGER ticks={.LowPart=wall.dwLowDateTime,.HighPart=wall.dwHighDateTime};
    if(ticks.QuadPart<AL_DAY)return -1;
    ticks.QuadPart-=AL_DAY;wall.dwLowDateTime=ticks.LowPart;wall.dwHighDateTime=ticks.HighPart;
    return FileTimeToSystemTime(&wall,&day)?alDayNumber(day):-1;
}
static BOOL alReadDay(void){
    SYSTEMTIME day;GetLocalTime(&day);
    if(al->day==alDayNumber(day))return FALSE;
    al->day=alDayNumber(day);al->previousDay=alDayBefore(day);return TRUE;
}
static void alDayLabel(WCHAR *out,int cap,int date){
    if(date==al->day||date==al->previousDay)
        StringCchCopyW(out,cap,gl(date==al->day?GL_TODAY:GL_YESTERDAY));
    else alDateLabel(out,cap,date,FALSE);
}
static void alReadQuery(void){
    GetDlgItemTextW(mainWnd,AL_FIND,al->query,ARRAYSIZE(al->query));
    if(!al->query[wcsspn(al->query,L" \t\r\n")])*al->query=0;
}
static void alEnter(void){
    alSuspend();
    if(!cfg.v[HISTORY_ON]||IsIconic(mainWnd))return;
    Album *a=calloc(1,sizeof(*a));if(!a)return;
    if(!(a->w=alStart(mainWnd))){free(a);return;}
    al=a;alReadDay();SetTimer(mainWnd,AL_DAY_TIMER,30000,NULL);a->version=1;a->album=-1;a->zoom=0;a->under=-1;a->hoverMonth=-1;a->next=-1;a->back=-1;
    a->tab=alResume.tab;a->filter=alResume.filter;
    if(a->tab==2&&alResume.album>=0&&*a->w->prefs.names[alResume.album])a->album=alResume.album;
    a->searchText=alResume.searchText;alPeriod(alResume.period);alReadQuery();
}
static void alPlace(int id,int *x,int *y,int *width,BOOL *show){
    if(id==AL_FIND){*x=alRight()-294;*y=72;*width=186;*show=*show&&cfg.v[HISTORY_ON];}
    if(id==AL_NAME){*x=alLeft()+20;*y=ui.ch-55;*width=alEnd()-*x-152;*show=*show&&al&&al->naming;}
}
static BOOL alFiltered(void){return al->tab||al->filter||al->period||*al->query;}
static BOOL alMatch(AlFile *f){
    if(al->filter&&al->filter!=f->kind)return FALSE;
    if(al->period&&(CompareFileTime(&f->time,&al->since)<0||CompareFileTime(&f->time,&al->until)>=0))return FALSE;
    if(al->tab==1&&!(f->tags&1))return FALSE;
    if(al->tab==2&&(al->album<0||!(f->tags&(2u<<al->album))))return FALSE;
    if(!*al->query)return TRUE;
    if(f->matchVersion!=al->version){
        f->matchVersion=al->version;
        f->match=alWords(PathFindFileNameW(f->path),al->query);
        if(!f->match&&al->searchText&&f->kind==1&&!alEnqueue(&al->lookup,f->path))al->stale=TRUE;
    }
    return f->match;
}
static int alWhich(int key){
    for(int i=0;i<al->months;i++)if(al->w->months[i].key==key)return i;
    return -1;
}
static void alResetView(void){
    al->selecting=FALSE;alClearCopy();alResetSearch();
    alResume.month=0;*alResume.path=0;
    al->scrub=al->scroll=al->pad=al->scrollBack=0;al->dirty=TRUE;al->version++;al->focus=al->anchor=NULL;al->at=0;al->calendar=0;
    al->jump=NULL;al->findDate=0;al->hoverMonth=-1;al->chooseYear=FALSE;al->under=-1;alRedraw();
}
static void alSelectNone(void);
static void alReset(void){alSelectNone();alResetView();}
static void alDayTick(BOOL force){
    if(!al||(!alReadDay()&&!force))return;
    if(al->period){alPeriod(al->period);alReset();}
    else alRedraw();
}
static BOOL alPair(void){return al&&al->selected==2&&al->selectedImages==2;}
static void alGo(int i){
    if(i<0||i>=al->months)return;
    alResetView();al->at=i;al->findDate=al->w->months[i].key;
}
static int alClamp(int value){return max(0,min(value,max(al->pad,al->total-(al->bottom-alTop()))));}
static int alIndex(AlFile *file){
    if(file)for(int i=0;i<al->n;i++)if(al->cells[i].file==file)return i;
    return -1;
}
static int alFirst(void){
    int lo=0,hi=al->n;
    while(lo<hi){int mid=(lo+hi)/2;if(al->cells[mid].y+al->h<=al->scroll)lo=mid+1;else hi=mid;}
    return lo;
}
// Only expose zoom stops that actually change the number of columns.
static int alZoomStops(int level,int *columns){
    static const int pitch[]={123,152,181,222,282,374,512,740,1024,INT_MAX};
    int span=alEnd()-alLeft()+10,last=0,n=0;
    for(unsigned i=0;i<ARRAYSIZE(pitch);i++){
        int cols=max(1,span/pitch[i]);
        if(cols==last)continue;
        if(columns&&n<=level)*columns=cols;
        last=cols;n++;
    }
    return n-1;
}
static int alZoomMax(void){return alZoomStops(0,NULL);}
static void alReflow(void){
    int width=alEnd()-alLeft(),bottom=ui.ch-78;
    BOOL sameHeight=al->bottom==bottom;al->bottom=bottom;
    if(!al->dirty&&al->width==width&&sameHeight){al->scroll=alClamp(al->scroll);return;}
    int old=al->dirty?al->n:alFirst(),delta=0;AlFile *keep=NULL;
    if(!al->dirty&&old<al->n){keep=al->cells[old].file;delta=al->scroll-al->cells[old].y;}
    al->width=width;al->dirty=FALSE;
    int oldHeight=al->h;
    al->zoom=min(alZoomLevel,alZoomMax());
    alZoomStops(al->zoom,&al->cols);
    int tile=(width+10)/al->cols-10;
    al->h=min(max(224,bottom-alTop()-42),max(78,MulDiv(tile,9,16)));
    if(delta>0&&oldHeight)delta=MulDiv(delta,al->h,oldHeight);
    al->total=0;al->next=al->back=-1;al->waiting=-1;
    // Keep roughly the same pixel budget on large displays and at every zoom.
    int want=al->cols*(3+max(1,ui.ch-20-alTop())/(al->h+10));
    int side=tile<=256?256:min(1024,((u(tile)+63)/64)*64);
    int limit=min(AL_CACHE,max(want,56*256*256/(side*side)));
    while(side>80&&side*side*limit>56*256*256)side-=16;
    if(al->cacheLimit!=limit||al->cacheSide!=side){
        // Keep the first visible rows as placeholders while sharper previews load.
        // Never retain a larger bitmap in a smaller slot.
        int kept=0;
        if(side>=al->cacheSide)for(int i=old;i<al->n&&i-old<limit;i++){
            for(int k=kept;k<al->cacheLimit;k++)if(al->cache[k].key==al->cells[i].file->path){
                AlThumb tmp=al->cache[kept];al->cache[kept++]=al->cache[k];al->cache[k]=tmp;break;
            }
        }
        for(int i=kept;i<al->cacheLimit;i++)if(al->cache[i].bmp)DeleteObject(al->cache[i].bmp);
        ZeroMemory(al->cache+kept,sizeof(AlThumb)*(AL_CACHE-kept));
        al->cacheLimit=limit;al->cacheSide=side;
    }
    al->n=0;
    if(!al->months)return;
    AlMonth *m=al->w->months;
    int start=al->at,end=al->at;
    if(alFiltered()){start=0;end=al->months-1;}
    else{
        while(start>0&&m[start-1].loaded)start--;
        while(end+1<al->months&&m[end+1].loaded)end++;
        al->back=start-1;al->next=end+1<al->months?end+1:-1;
    }
    int last=-1,row=0,y=0,group=0;
    for(int j=start;j<=end;j++){
        if(!m[j].loaded){if(al->waiting<0)al->waiting=j;continue;}
        m[j].matches=0;ZeroMemory(m[j].bars,sizeof(m[j].bars));
        for(int k=0;k<m[j].n;k++){
            AlFile *f=m[j].files+k;if(!alMatch(f))continue;
            m[j].matches++;int day=f->date%100;if(day)m[j].bars[(day-1)/2]++;
            if(al->n>=al->cap){
                int more=al->cap?alCapacity(al->cap,sizeof(AlCell)):256;
                if(!more){al->stale=TRUE;break;}
                AlCell *cells=realloc(al->cells,sizeof(*cells)*more);
                if(!cells){al->stale=TRUE;break;}al->cells=cells;al->cap=more;
            }
            if(last!=f->date){
                if(al->n)y+=al->h+15;
                y+=35;last=f->date;row=0;group=al->n;
            }else if(row>=al->cols){y+=al->h+10;row=0;}
            al->cells[al->n++]=(AlCell){f,y,row++,group};
        }
    }
    al->total=al->n?y+al->h+8:0;
    if(al->jump){keep=al->jump;delta=-35;al->jump=NULL;}
    int index=alIndex(keep);
    if(index>=0)al->scroll=al->cells[index].y+delta;
    if(al->findDate&&m[al->at].loaded){
        for(int i=0;i<al->n;i++)if(al->cells[i].file->date/100<=al->findDate){
            al->scroll=al->cells[i].y-35;break;
        }
        al->findDate=0;
    }
    if(alResume.month&&m[al->at].loaded){
        for(int i=0;i<al->n;i++)if(!_wcsicmp(al->cells[i].file->path,alResume.path)){
            al->scroll=max(0,al->cells[i].y+alResume.offset);break;
        }
        alResume.month=0;*alResume.path=0;
    }
    // Allow an explicitly chosen, short final month to start at the top.
    al->pad=al->n?min(al->scroll,y):0;
    al->scroll=alClamp(al->scroll);
}
// A path string has a stable address even when its month's array is grown
// or sorted. Preserve selection, keyboard focus and the first visible row.
static AlFile *alByPath(WCHAR *key){
    if(key)for(int i=0;i<al->months;i++){
        AlMonth *m=al->w->months+i;
        if(m->loaded)for(int k=0;k<m->n;k++)if(m->files[k].path==key)return m->files+k;
    }
    return NULL;
}
static void alMergeCapture(void){
    AlWorker *w=al->w;
    AlMonth *batch=&w->batch;
    if(!batch->n)return;
    int first=alFirst(),offset=0;
    WCHAR *top=NULL,*focus=al->focus?al->focus->path:NULL,*anchor=al->anchor?al->anchor->path:NULL;
    WCHAR *jump=al->jump?al->jump->path:NULL;
    if(first<al->n&&(al->scroll||al->at||al->tab||al->filter||al->period||*al->query||al->selected)){
        top=al->cells[first].file->path;offset=al->scroll-al->cells[first].y;
    }
    int previous=al->months?w->months[al->at].key:0;
    AlMonth *m=alBucket(w,batch->key);
    int prior=m?m->n:0;
    for(int i=0;i<batch->n;i++){
        AlFile f=batch->files[i];
        if(!m){
            HeapFree(w->heap,0,f.path);continue;
        }
        if(!alGrow(w,(void**)&m->files,&m->cap,m->n,sizeof(AlFile))){
            al->stale=TRUE;HeapFree(w->heap,0,f.path);continue;
        }
        AlMark *mark=alMark(w,f.path,FALSE);if(mark)f.tags=mark->mask;
        m->files[m->n++]=f;
    }
    HeapFree(w->heap,0,batch->files);*batch=(AlMonth){0};
    if(!m)return;
    BOOL added=al->months!=w->count;
    if(!added&&prior==m->n)return;
    m->loaded=TRUE;
    qsort(m->files,m->n,sizeof(AlFile),alOrder);
    if(added){
        al->months=w->count;
        qsort(w->months,w->count,sizeof(AlMonth),alMonthOrder);
        if(al->scrub&&!alFiltered())al->scrub=1+alTrackIndex(alTop()+13+al->scrubY);
        if(previous&&(top||al->at||al->findDate))al->at=max(0,alWhich(previous));
    }
    al->anchor=alByPath(anchor);al->focus=alByPath(focus);al->jump=alByPath(jump);
    al->dirty=TRUE;al->retarget=TRUE;al->hitCount=0;
    alReflow();
    if(top){
        int idx=alIndex(alByPath(top));
        if(idx>=0)al->scroll=al->pad=max(0,al->cells[idx].y+offset);
    }
}
static void alSchedule(void);
static void alAccept(void){
    if(!al)return;
    AlWorker *w=al->w;
    if(!InterlockedExchange(&w->done,0))return;
    w->busy=FALSE;al->stale|=w->limited;
    if(w->job==AL_CAPTURE){
        alMergeCapture();
    }else if(w->job==AL_INDEX){
        al->months=w->count;al->indexed=TRUE;al->dirty=TRUE;
        int saved=alWhich(alResume.month);
        if(saved>=0)al->at=saved;
        else alResume.month=0;
    }else if(w->job==AL_MONTH){
        AlMonth *m=w->months+w->month;*m=w->batch;m->loaded=TRUE;m->matches=m->n;
        for(int i=0;i<m->n;i++){
            int day=m->files[i].date%100;if(day)m->bars[(day-1)/2]++;
            AlMark *mark=alMark(w,m->files[i].path,FALSE);if(mark)m->files[i].tags=mark->mask;
        }
        int first=alFirst();
        if(first<al->n&&!al->findDate&&!al->dirty&&!al->jump&&!alResume.month){
            AlFile *f=al->cells[first].file;
            int offset=al->scroll-al->cells[first].y;
            al->dirty=TRUE;alReflow();
            int k=alIndex(f);if(k>=0)al->scroll=al->pad=max(0,al->cells[k].y+offset);
            if(al->scrollBack&&(al->scroll||al->back<0)){
                al->scroll=al->pad=max(0,al->scroll-al->scrollBack);al->scrollBack=0;
            }
        }else al->dirty=TRUE;
    }else{
        int slot=-1;
        for(int i=0;w->side==al->cacheSide&&i<al->cacheLimit;i++){
            if(al->cache[i].key==w->preview||!al->cache[i].key){slot=i;break;}
            if(al->cache[i].touched!=al->tick&&(slot<0||al->cache[i].touched<al->cache[slot].touched))slot=i;
        }
        if(slot>=0){
            AlThumb *entry=al->cache+slot;
            if(entry->key==w->preview&&!w->bitmap)entry->side=w->side;
            else{
                if(entry->bmp)DeleteObject(entry->bmp);
                *entry=(AlThumb){w->preview,w->bitmap,al->tick,w->side};
            }
        }else if(w->bitmap)DeleteObject(w->bitmap);
        w->bitmap=NULL;
        if(!al->calendar&&!al->dirty&&!al->drag){
            for(int k=0;k<al->hitCount;k++){
                AlHit *hit=al->hits+k;
                if(hit->id==AH_TILE&&hit->idx<al->n&&al->cells[hit->idx].file->path==w->preview&&alDirtyTile(hit->idx))return;
            }
            if(slot>=0&&al->pending<0&&!GetUpdateRect(mainWnd,NULL,FALSE)){alSchedule();return;}
        }
    }
    alRedraw();
}
static void alRead(int index){
    AlWorker *w=al->w;
    if(!w->busy&&index>=0&&index<al->months&&!w->months[index].loaded){
        w->month=index;alSend(w,AL_MONTH);
    }
}
static BOOL alHasMarks(void){
    if(!al->tab)return TRUE;
    if(al->tab==2&&al->album<0)return FALSE;
    DWORD mask=al->tab==1?1:2u<<al->album;
    AlPrefs *p=&al->w->prefs;
    for(int i=0;i<(int)ARRAYSIZE(p->marks);i++)
        for(AlMark *m=p->marks[i];m;m=m->next)if(m->mask&mask)return TRUE;
    return FALSE;
}
static void alSelectAll(void){
    if(al->naming||al->selecting)return;
    alSelectNone();al->selecting=TRUE;al->selectionCursor=0;
    alRedraw();alSchedule();
}
// Ctrl+A includes the complete filtered result, not only cached thumbnails.
// Wait for lazy directory reads and OCR, then commit the selection once.
static BOOL alCompleteSelection(void){
    if(!al->selecting)return FALSE;
    while(al->selectionCursor<al->months&&al->w->months[al->selectionCursor].loaded)al->selectionCursor++;
    if(al->selectionCursor<al->months&&alHasMarks()){
        alRead(al->selectionCursor);return TRUE;
    }
    alReflow();
    if(al->lookup.done<al->lookup.count)return TRUE;
    al->selecting=FALSE;
    if(al->stale||al->lookup.errors){alRedraw();return FALSE;}
    for(int j=0;j<al->n;j++){
        AlFile *file=al->cells[j].file;file->selected=TRUE;
        al->selected++;if(file->kind==1)al->selectedImages++;
    }
    if(al->n)al->anchor=al->focus=al->cells[0].file;
    alRedraw();return FALSE;
}
static void alSchedule(void){
    AlWorker *w=al->w;
    if(w->busy||!al->indexed)return;
    if(al->captureQueued){
        int index=alWhich(al->captured.wYear*100+al->captured.wMonth);
        alRead(index);
        if(!w->busy){
            al->captureQueued=FALSE;w->captured=al->captured;w->month=index;
            alSend(w,AL_CAPTURE);
        }
        return;
    }
    if(alCompleteSelection()||!al->months)return;
    if(al->scrub){alRead(al->scrub-1);if(w->busy)return;}
    alRead(al->at);
    if(w->busy)return;
    if(al->pending>=0&&al->visible<al->cacheLimit){
        w->preview=al->cells[al->pending].file->path;w->side=al->cacheSide;alSend(w,AL_THUMB);return;
    }
    if(al->calendar){
        for(int i=0;i<al->months&&!w->busy;i++)if(w->months[i].key/100==al->calendar)alRead(i);
    }
    if(al->scrollBack>0&&al->back>=0)alRead(al->back);
    if(alFiltered()&&alHasMarks())alRead(al->waiting);
    else if(!alFiltered()&&al->total-al->scroll<=al->bottom-alTop()+al->h)alRead(al->next);
    if(w->busy||al->calendar||al->drag||al->pending>=0||!al->n)return;
    // Use spare slots for one row above and below. Don't enlarge the cache or
    // repaint the viewport for an offscreen result.
    int room=al->cacheLimit-al->visible;
    for(int k=0;k<2*al->cols&&room>0;k++){
        int idx=k%2?al->first-1-k/2:al->last+k/2;
        if(idx<0||idx>=al->n)continue;
        room--;
        WCHAR *key=al->cells[idx].file->path;
        int s=0;while(s<al->cacheLimit&&al->cache[s].key!=key)s++;
        if(s<al->cacheLimit){al->cache[s].touched=al->tick;continue;}
        w->preview=key;w->side=al->cacheSide;alSend(w,AL_THUMB);return;
    }
}
