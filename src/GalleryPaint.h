#pragma once
static BOOL alHit(int id,int idx,int x,int y,int w,int h){
    if(al->hitCount<(int)ARRAYSIZE(al->hits))
        al->hits[al->hitCount++]=(AlHit){{x,y,x+w,y+h},id,idx};
    return al->hot==id&&al->under==idx;
}
static void alButton(HDC d,int id,int k,int x,int y,int w,LPCWSTR text,BOOL symbol,BOOL on){
    BOOL hot=alHit(id,k,x,y,w,31);
    COLORREF fill=on?mix(ui.bg,ui.accent,14):hot?ui.hi:ui.fill;
    buttonBox(d,x,y,w,31,radiusFor(31),fill,on?ui.activePage:hot?ui.edge:fill,on);
    LPCWSTR role=id==AH_ROOT?L"common/open-folder":id==AH_REFRESH?L"common/refresh":id==AH_PREV?L"common/back":
        id==AH_NEXT?L"common/forward":id==AH_CANCEL?L"common/close":id==AH_ACTIONS||id==AH_SET?L"common/menu":NULL;
    if(symbol&&role&&utilityIcon(d,role,
        u(x+(w-15)/2),u(y+8),u(15),hot?ui.activePage:ui.ink))return;
    textAt(d,x+4,y,w-8,31,text,symbol?ui.symbol:ui.body,on?ui.activePage:ui.fg,DT_CENTER);
}
static int alLabelWidth(HDC d,HFONT font,LPCWSTR text){
    HFONT old=SelectObject(d,font);
    int width=logical(galleryTextWidth(d,text));
    SelectObject(d,old);
    return width;
}
#include "GalleryFooter.h"
static int alBadgeWidth(HDC d,LPCWSTR ext){
    return alLabelWidth(d,ui.small,ext)+16;
}
static void alFilters(HDC d,int left,int right,int y){
    // Each filter hugs its label. Only reduce padding when space is scarce.
    const int gap=5;
    int sizes[4],total=0;
    for(int k=0;k<4;k++){
        sizes[k]=alLabelWidth(d,ui.small,gw(GW_ANY+k));total+=sizes[k];
    }
    int space=right-left-3*gap;
    int padding=max(4,min(14,(space-total)/8));
    int room=max(4,space-8*padding);
    for(int k=0;k<4;k++){
        int width=2*padding+(room<total?MulDiv(sizes[k],room,total):sizes[k]);
        BOOL over=alHit(AH_FILTER,k,left,y,width,32);
        if(k==al->filter||over){
            COLORREF face=k==al->filter?mix(ui.bg,ui.accent,13):ui.fill;
            buttonBox(d,left,y+1,width,30,radiusFor(30),face,face,k==al->filter);
        }
        textAt(d,left+2,y,width-4,32,gw(GW_ANY+k),ui.small,k==al->filter?ui.activePage:over?ui.fg:ui.dim,DT_CENTER);
        left+=width+gap;
    }
}
static void alDrawTile(HDC d,int i,int x,int y,int w,int h){
    AlFile *f=al->cells[i].file;
    BOOL hot=alHit(AH_TILE,i,x,max(y,alTop()),w,min(y+h,al->bottom)-max(y,alTop()));
    BOOL star=al->hot==AH_FAV&&al->under==i;BOOL check=al->hot==AH_CHECK&&al->under==i;
    hot|=star||check||(alTileAction(al->hot)&&al->under==i);
    BOOL showCheck=(hot||al->selected)&&y+6>=alTop()&&y+31<=al->bottom;
    if(showCheck)alHit(AH_CHECK,i,x+3,y+3,32,30);
    BOOL showStar=(hot||(f->tags&1))&&y+6>=alTop()&&y+31<=al->bottom;
    if(showStar)alHit(AH_FAV,i,x+w-35,y+3,32,30);
    int r=min(11,radiusFor(h));
    COLORREF shade=mix(ui.bg,ui.fg,6);
    if(noOutline()&&(hot||f->selected))shade=mix(shade,ui.activePage,f->selected?32:10);
    AlThumb *found=NULL;
    for(int s=0;s<al->cacheLimit;s++)if(al->cache[s].key==f->path){found=&al->cache[s];break;}
    if(found)found->touched=al->tick;
    if(found&&found->side>=al->cacheSide)al->visible++;
    else if(al->pending<0)al->pending=i;
    // Layout, cache touches and hit testing still cover the whole viewport.
    RECT bounds={u(x),u(y),u(x+w),u(y+h)};
    if(!RectVisible(d,&bounds))return;
    box(d,x,y,w,h,r,shade,f->selected?ui.activePage:hot?ui.edge:shade);
    if(f->selected&&!noOutline())box(d,x+1,y+1,w-2,h-2,max(0,r-1),shade,ui.activePage);
    BITMAP bm;
    if(found&&found->bmp&&GetObjectW(found->bmp,sizeof(bm),&bm)&&bm.bmWidth>0&&bm.bmHeight>0){
        int gap=max(3,r/2);
        int bw=u(w-gap*2),bh=MulDiv(bw,bm.bmHeight,bm.bmWidth);
        if(bh>u(h-gap*2)){bh=u(h-gap*2);bw=MulDiv(bh,bm.bmWidth,bm.bmHeight);}
        HDC src=CreateCompatibleDC(d);HGDIOBJ old=SelectObject(src,found->bmp);
        SetStretchBltMode(d,HALFTONE);SetBrushOrgEx(d,0,0,NULL);
        StretchBlt(d,u(x)+(u(w)-bw)/2,u(y)+(u(h)-bh)/2,max(1,bw),max(1,bh),src,0,0,bm.bmWidth,bm.bmHeight,SRCCOPY);
        SelectObject(src,old);DeleteDC(src);
    }else if(found||al->visible>=al->cacheLimit){
        textAt(d,x+6,y+h/2-24,w-12,21,f->kind==3?L"\xE714":L"\xEB9F",ui.symbol,ui.dim,DT_CENTER);
        textAt(d,x+10,y+h/2-1,w-20,22,PathFindFileNameW(f->path),ui.small,ui.dim,DT_CENTER|DT_PATH_ELLIPSIS);
    }
    if(showStar){
        box(d,x+w-33,y+6,27,25,min(8,r),ui.side,ui.edge);
        if(!utilityIcon(d,f->tags&1?L"common/star-filled":L"common/star",u(x+w-28),u(y+10),u(17),star||f->tags&1?ui.activePage:ui.ink))
            textAt(d,x+w-33,y+6,27,25,f->tags&1?L"\xE735":L"\xE734",ui.symbol,star||f->tags&1?ui.activePage:ui.ink,DT_CENTER);
    }
    if(showCheck){
        COLORREF fill=f->selected?ui.activePage:check?mix(ui.side,ui.activePage,22):ui.side;
        box(d,x+6,y+6,25,25,min(7,r),fill,f->selected?fill:ui.edge);
        textAt(d,x+6,y+6,25,25,f->selected?L"\xE73E":L"\xE739",ui.symbol,f->selected?ui.onAccent:ui.fg,DT_CENTER);
    }else if(f->kind!=1){
        WCHAR ext[8]={0};StringCchCopyNW(ext,8,PathFindExtensionW(f->path)+1,6);CharUpperBuffW(ext,lstrlenW(ext));
        int badge=alBadgeWidth(d,ext);
        box(d,x+6,y+6,badge,22,min(7,r),ui.side,ui.edge);
        textAt(d,x+6,y+6,badge,22,ext,ui.small,ui.fg,DT_CENTER);
    }
    if(hot&&y+h-33>=alTop()&&y+h<=al->bottom){
        int right=x+w-6;
        int actions[]={AH_TILE_EDIT,AH_TILE_OCR,AH_TILE_PIN,AH_TILE_COPY,AH_QUICK};
        int n=f->kind==1?min(5,(w-12)/31):0;
        for(int j=n-1;j>=0;j--){
            BOOL active=alHit(actions[j],i,right-29,y+h-35,29,30);
            box(d,right-28,y+h-34,27,28,min(6,r),active?ui.hi:ui.side,active?ui.activePage:ui.edge);
            utilityIcon(d,alActionRole(actions[j]),u(right-22),u(y+h-28),u(16),active?ui.activePage:ui.ink);
            right-=31;
        }
        if(right-x>=65){
            WCHAR note[MAX_PATH+14];
            if(alTileAction(al->hot)&&al->under==i)StringCchCopyW(note,ARRAYSIZE(note),alActionTitle(al->hot));
            else StringCchPrintfW(note,ARRAYSIZE(note),L"%02d:%02d   %s",f->hh,f->mm,PathFindFileNameW(f->path));
            box(d,x+5,y+h-34,right-x-6,28,min(6,r),ui.side,ui.side);
            textAt(d,x+11,y+h-34,right-x-15,28,note,ui.small,ui.fg,0);
        }
    }
}
static int alTrackSpan(void){return max(1,al->bottom-alTop()-25);}
static int alTrackOffset(int y){return min(alTrackSpan(),max(0,y-alTop()-13));}
static int alTrackProgress(void){
    return MulDiv(al->scroll,alTrackSpan(),max(1,alClamp(INT_MAX)));
}
static int alTrackIndex(int y){
    if(!al->months)return -1;
    int pos=alTrackOffset(y),span=alTrackSpan();
    if(!alFiltered())return min(al->months-1,pos*al->months/span);
    if(!al->n)return -1;
    int offset=MulDiv(pos,alClamp(INT_MAX),span),lo=0,hi=al->n-1;
    while(lo<hi){int mid=(lo+hi)/2;if(al->cells[mid].y+al->h<=offset)lo=mid+1;else hi=mid;}
    return alWhich(al->cells[lo].file->date/100);
}
// Keep the previous frame until the latest requested month has arrived.
// One outstanding worker job, no queue of intermediate mouse positions.
static void alScrub(int y){
    int index=alTrackIndex(y);
    if(index<0)return;
    al->scrub=index+1;al->scrubY=al->hoverY=alTrackOffset(y);
    al->hoverMonth=index;al->hot=AH_BAR;al->under=-1;
    al->findDate=al->scrollBack=alResume.month=0;al->jump=NULL;
    alRedraw();
}
static int alMonthStart(int key){
    int lo=0,hi=al->n;
    while(lo<hi){int mid=(lo+hi)/2;if(al->cells[mid].file->date/100>key)lo=mid+1;else hi=mid;}
    return lo;
}
static void alApplyScrub(void){
    int index=al->scrub-1;
    if(index<0||index>=al->months||!al->w->months[index].loaded)return;
    al->scrub=0;
    int span=alTrackSpan(),pos=min(span,al->scrubY);
    if(alFiltered()||al->months==1){
        al->pad=0;al->scroll=MulDiv(pos,alClamp(INT_MAX),span);
        return;
    }
    int key=al->w->months[index].key;
    int first=alMonthStart(key);
    if(first>=al->n||al->cells[first].file->date/100!=key){
        al->at=index;al->dirty=TRUE;alReflow();first=alMonthStart(key);
    }
    if(first>=al->n){al->scroll=al->pad=0;return;}
    int next=alMonthStart(key-1),start=al->cells[first].y-35;
    int end=next<al->n?al->cells[next].y-35:al->total;
    if(index==al->months-1)end=max(start,end-(al->bottom-alTop()));
    al->at=index;
    al->scroll=al->pad=start+MulDiv(max(0,end-start),max(0,min(span,pos*al->months-index*span)),span);
}
static void alTimeline(HDC d,int current){
    BOOL linear=alFiltered()||al->months==1;
    if(!al->months||(linear&&(!al->n||!alClamp(INT_MAX))))return;
    int x=alRight()+3,top=alTop()+13,span=alTrackSpan();
    alHit(AH_BAR,0,x-20,top-12,40,span+24);
    int prev=-10;
    for(int i=0;i<(linear?21:al->months);i++){
        int y=top+MulDiv(i,span,linear?20:al->months);
        if(linear){drawRect(d,x-6,y,6,1,ui.edge);continue;}
        AlMonth *m=al->w->months+i;BOOL year=!i||m->key%100==1;
        if(y-prev<3&&!year)continue;
        int len=year?14:m->loaded?min(11,4+m->n/40):5;
        drawRect(d,x-len,y,len,1,year?ui.dim:ui.edge);prev=y;
    }
    int y=top+(linear?alTrackProgress():MulDiv(max(0,current),span,al->months));
    if(al->drag==AH_BAR||al->scrub)y=top+al->scrubY;
    else if(!linear&&current>=0&&al->n){
        int key=al->w->months[current].key,first=alMonthStart(key),next=alMonthStart(key-1);
        if(first<al->n){
            int start=al->cells[first].y-35,end=next<al->n?al->cells[next].y-35:al->total;
            if(current==al->months-1)end-=al->bottom-alTop();
            int range=top+MulDiv(current+1,span,al->months)-y;
            if(end>start)y+=MulDiv(max(0,min(end-start,al->scroll-start)),range,end-start);
            else if(current==al->months-1)y=top+span;
        }
    }
    box(d,x-17,y-2,18,4,2,ui.activePage,ui.activePage);
    if(al->hoverMonth>=0&&al->hoverMonth<al->months){
        AlMonth *m=al->w->months+al->hoverMonth;
        WCHAR label[80];alDateLabel(label,80,m->key*100,TRUE);
        if(m->loaded){WCHAR n[28];StringCchPrintfW(n,28,L"   ·   %d",alFiltered()?m->matches:m->n);StringCchCatW(label,80,n);}
        y=top+al->hoverY;
        box(d,x-219,y-16,195,33,radiusFor(33),ui.side,ui.activePage);
        textAt(d,x-212,y-16,181,33,label,ui.body,ui.activePage,DT_CENTER);
        drawRect(d,x-17,y,18,2,ui.activePage);
    }
}
static void alCalendar(HDC d){
    int x=alLeft(),y=alTop()+1,w=364;
    box(d,x,y,w,333,radiusFor(36),ui.side,ui.edge);
    WCHAR title[36];StringCchPrintfW(title,36,L"%d",al->calendar);
    int latest=al->w->months->key/100,oldest=al->w->months[al->months-1].key/100;
    if(al->calendar>oldest)alButton(d,AH_PREV,0,x+14,y+12,36,L"\xE76B",TRUE,FALSE);
    if(al->calendar<latest)alButton(d,AH_NEXT,0,x+w-50,y+12,36,L"\xE76C",TRUE,FALSE);
    alButton(d,AH_YEAR,0,x+115,y+12,134,title,FALSE,al->chooseYear);
    for(int i=0;i<12;i++){
        int left=x+14+i%3*114,top=y+54+i/3*68;
        int key=al->calendar*100+i+1,at=alWhich(key);
        if(at>=0&&al->w->months[at].loaded&&!(alFiltered()?al->w->months[at].matches:al->w->months[at].n))at=-1;
        BOOL active=at>=0&&at==al->visibleMonth;
        BOOL hot=at>=0&&alHit(AH_MONTH,at,left,top,107,61);
        COLORREF bg=active?mix(ui.fill,ui.activePage,13):hot?ui.hi:ui.fill;
        box(d,left,top,107,61,radiusFor(34),bg,active?ui.activePage:bg);
        SYSTEMTIME st={0};st.wYear=al->calendar;st.wMonth=i+1;st.wDay=1;
        GetDateFormatEx(languageTags[currentLanguage],0,&st,L"MMM",title,36,NULL);
        CharUpperBuffW(title,1);
        textAt(d,left+9,top+4,50,23,title,ui.body,at<0?ui.dim:ui.fg,0);
        if(at<0)continue;
        AlMonth *m=al->w->months+at;
        if(!m->loaded){textAt(d,left+67,top+4,30,23,L"…",ui.small,ui.dim,DT_RIGHT);continue;}
        StringCchPrintfW(title,36,L"%d",alFiltered()?m->matches:m->n);
        textAt(d,left+49,top+4,49,23,title,ui.small,ui.activePage,DT_RIGHT);
        int peak=1,*bars=m->bars;
        for(int j=0;j<16;j++)peak=max(peak,bars[j]);
        for(int j=0;j<16;j++){
            int height=1+MulDiv(bars[j],18,peak);
            drawRect(d,left+12+j*5,top+51-height,3,height,bars[j]?ui.activePage:ui.edge);
        }
    }
}
static RECT alCellBounds(int i){
    int l=alLeft(),span=alEnd()-l+10,col=al->cells[i].col;
    int y=alTop()+al->cells[i].y-al->scroll;
    return (RECT){l+MulDiv(span,col,al->cols),y,l+MulDiv(span,col+1,al->cols)-10,y+al->h};
}
// A wheel event can move a new tile under a stationary pointer.
static void alAim(POINT p,int first){
    if(alTileAction(al->hot)||al->hot==AH_TILE||al->hot==AH_FAV||al->hot==AH_CHECK){al->hot=0;al->under=-1;}
    if(p.y<alTop()||p.y>=al->bottom||p.x<alLeft()||p.x>=alEnd())return;
    for(int i=first;i<al->n;i++){
        RECT r=alCellBounds(i);
        if(r.top>p.y)break;
        if(!PtInRect(&r,p))continue;
        al->under=i;
        BOOL badges=r.top+6>=alTop()&&r.top+31<=al->bottom&&p.y>=r.top+3&&p.y<r.top+33;
        al->hot=badges&&p.x>=r.right-35&&p.x<r.right-3?AH_FAV:
            badges&&p.x>=r.left+3&&p.x<r.left+35?AH_CHECK:AH_TILE;
        return;
    }
}
static void alPaint(HDC d){
    int l=alLeft(),r=alRight(),e=alEnd();
    if(!titleInBar())textAt(d,l,63,min(215,r-l-330),37,pages[0],ui.title,activeTitle(FALSE),0);
    if(!al){
        textAt(d,l,145,r-l,30,cfg.v[HISTORY_ON]?shortcutWord(KH_FAILED):T(252),ui.heading,ui.fg,0);
        textAt(d,l,176,r-l,27,cfg.v[HISTORY_ON]?gw(GW_ERR):T(253),ui.body,ui.dim,0);
        textAt(d,l,285,r-l,26,commandWord(CW_TIP),ui.small,ui.dim,0);
        return;
    }
    HFONT prior=SelectObject(d,ui.title);
    int pathX=l+(titleInBar()?0:logical(galleryTextWidth(d,pages[0]))+18);
    SelectObject(d,prior);
    int pathW=r-341-pathX;
    if(pathW>72){
        WCHAR source[MAX_PATH];
        StringCchCopyW(source,MAX_PATH,testing?L"…\\Screenshots":al->w->prefs.folders[0]);
        prior=SelectObject(d,ui.small);
        PathCompactPathW(d,source,u(pathW));SelectObject(d,prior);
        textAt(d,pathX,65,pathW,35,source,ui.small,ui.dim,0);
    }
    al->hitCount=0;al->tick++;al->pending=-1;al->visible=0;
    alReflow();alApplyScrub();
    int first=alFirst(),current=al->at;
    if(first<al->n)current=alWhich(al->cells[first].file->date/100);
    al->visibleMonth=current;
    box(d,r-324,66,246,32,radiusFor(32),ui.fill,GetFocus()==GetDlgItem(mainWnd,AL_FIND)?ui.activePage:ui.edge);
    alButton(d,AH_OPTIONS,0,r-322,66,27,al->searchText?L"\xE8D2":L"\xE721",TRUE,al->searchText||al->period);
    if(GetWindowTextLengthW(GetDlgItem(mainWnd,AL_FIND))){
        BOOL hot=alHit(AH_X,0,r-106,66,27,32);
        textAt(d,r-106,66,27,32,L"\xE711",ui.symbol,hot?ui.activePage:ui.dim,DT_CENTER);
    }
    alButton(d,AH_ROOT,0,r-70,66,31,L"\xE8D5",TRUE,FALSE);
    alButton(d,AH_REFRESH,0,r-31,66,31,L"\xE72C",TRUE,FALSE);
    drawRect(d,l,145,r-l,1,ui.line);
    HFONT old=SelectObject(d,ui.body);int x=l;
    for(int k=0;k<3;k++){
        int w=logical(galleryTextWidth(d,gw(k)))+6;
        BOOL hot=alHit(AH_ALL+k,0,x,107,w,38);
        textAt(d,x,107,w,36,gw(k),ui.body,al->tab==k?ui.activePage:hot?ui.fg:ui.dim,DT_CENTER);
        if(al->tab==k)drawRect(d,x,144,w,2,ui.activePage);
        x+=w+22;
    }
    SelectObject(d,old);
    if(al->tab==2)alButton(d,AH_MORE,0,e-288,154,156,gw(GW_CREATE),FALSE,FALSE);
    WCHAR label[96]={0};
    if(al->months)alDateLabel(label,96,al->w->months[current].key*100,TRUE);
    else StringCchCopyW(label,96,gw(GW_BROWSE));
    if(al->tab==2){
        LPCWSTR name=al->album>=0?al->w->prefs.names[al->album]:gw(GW_SETS);
        WCHAR caption[64];StringCchPrintfW(caption,64,L"%s   ▾",name);
        int bw=min(e-l-344,min(284,alLabelWidth(d,ui.body,caption)+30));
        alButton(d,AH_BOOK,0,l,154,bw,caption,FALSE,TRUE);
        alButton(d,AH_SET,0,l+bw+6,154,36,L"\xE712",TRUE,FALSE);
    }else{
        BOOL hot=alHit(AH_DATE,0,l,154,165,33);
        textAt(d,l,154,142,33,label,ui.heading,hot||al->calendar?ui.activePage:ui.fg,0);
        textAt(d,l+140,154,20,33,L"\xE70D",ui.symbol,ui.dim,DT_CENTER);
        if(!alStackFilters())alFilters(d,l+169,e-132,154);
    }
    if(alStackFilters())alFilters(d,l,e,192);
    BOOL over=alHit(AH_ZOOM,0,e-115,154,115,32);
    RECT track={u(e-111),u(163),u(e-4),u(177)};
    paintStrokes(d,track,ui.unit/96,u(radiusFor(14)),ui.bg,ui.fg,ui.accent,(double)al->zoom/max(1,alZoomMax()),over?1.:0.);
    AlJob *job=al->copies.done<al->copies.count?&al->copies:
        al->lookup.done<al->lookup.count||al->lookup.errors?&al->lookup:&al->copies;
    if(al->hot==AH_OPTIONS){
        textAt(d,x,108,r-x,32,gj(GJ_OPTIONS),ui.small,ui.dim,DT_RIGHT);
    }else if(*alActionTitle(al->hot)&&!alTileAction(al->hot)){
        LPCWSTR detail=al->hot==AH_OCR?gw(GW_LOCAL):al->hot==AH_ACTIONS?discovery(GUIDE_MORE):
            al->hot==AH_SEND?gw(GW_CLOUD):alActionTitle(al->hot);
        textAt(d,x,108,r-x,32,detail,ui.small,ui.dim,DT_RIGHT);
    }else if(al->hot==AH_ROOT||al->hot==AH_REFRESH||al->hot==AH_ZOOM){
        if(al->hot==AH_ZOOM)StringCchPrintfW(label,96,L"%d / %d    ·    Ctrl +  ±",al->zoom+1,alZoomMax()+1);
        else StringCchCopyW(label,96,al->hot==AH_ROOT?gw(GW_FOLDER):T(103));
        textAt(d,l+303,108,r-l-303,32,label,ui.small,ui.dim,DT_RIGHT);
    }else if(job->count){
        StringCchPrintfW(label,96,L"%s   %d / %d",!job->limit?L"OCR":job->limit<0?L"JPEG":L"PNG",job->done-job->errors,job->count);
        if(job->errors){
            WCHAR warning[40];StringCchPrintfW(warning,40,L"   %s %d",gj(GJ_ERRORS),job->errors);
            StringCchCatW(label,96,warning);
        }
        textAt(d,x,108,r-x,32,label,ui.small,job->errors?ui.activePage:ui.dim,DT_RIGHT);
    }else if(al->stale||al->w->prefs.damaged)textAt(d,l+278,108,r-l-280,33,gw(GW_ERR),ui.small,ui.activePage,DT_RIGHT);
    else if((al->waiting>=0&&alHasMarks())||!al->indexed)textAt(d,r-156,108,156,32,gw(GW_WAIT),ui.small,ui.dim,DT_RIGHT);
    else if(alFiltered()){
        if(al->period)StringCchPrintfW(label,96,L"%s  ·  %d",alPeriodName(al->period),al->n);
        else StringCchPrintfW(label,96,L"%d",al->n);
        textAt(d,x,108,r-x,32,label,ui.small,ui.dim,DT_RIGHT);
    }
    int saved=SaveDC(d);IntersectClipRect(d,u(l),u(alTop()),u(e),u(al->bottom));
    if(!al->n){
        BOOL pending=al->lookup.count>al->lookup.done||!al->indexed||(al->waiting>=0&&alHasMarks())||(!alFiltered()&&al->next>=0);
        BOOL error=al->stale||al->w->prefs.damaged;
        LPCWSTR empty=error?shortcutWord(KH_FAILED):pending?gw(GW_WAIT):
            *al->query||al->filter||al->period?gw(GW_NONE):al->tab==1?gw(GW_HINT):
            al->tab==2?gw(GW_EMPTY):commandWord(CW_START);
        int mid=(l+e)/2,top=alTop()+min(83,max(8,(al->bottom-alTop()-152)/3));
        textAt(d,l,top,e-l,32,empty,ui.heading,error?ui.activePage:ui.fg,DT_CENTER);
        if(error)textAt(d,l,top+35,e-l,28,gw(GW_ERR),ui.small,ui.dim,DT_CENTER);
        else if(!pending&&!alFiltered()){
            int bw=min(226,(e-l-12)/2);
            textAt(d,l,top+32,e-l,25,deliveryLabel(&cfg),ui.body,ui.dim,DT_CENTER);
            alButton(d,AH_CAPTURE,0,mid-bw-6,top+72,bw,commandWord(CW_CAPTURE),FALSE,TRUE);
            alButton(d,AH_ROOT,0,mid+6,top+72,bw,gw(GW_FOLDER),FALSE,FALSE);
            if(boundKeys[0])keyDescription(boundKeys[0],label,96);
            else StringCchCopyW(label,96,!cfg.v[KEYS]?T(29):keyValue(&cfg,0)?shortcutWord(KH_TAKEN):T(28));
            textAt(d,mid-bw-6,top+109,bw,22,label,boundKeys[0]?ui.number:ui.small,ui.dim,DT_CENTER);
            textAt(d,l,top+144,e-l,22,commandWord(CW_TIP),ui.small,ui.dim,DT_CENTER);
        }
    }
    if(al->retarget&&!al->calendar){
        al->retarget=FALSE;
        POINT pt={-1,-1};
        if(!testing&&!al->drag&&GetCursorPos(&pt)&&WindowFromPoint(pt)==mainWnd){
            ScreenToClient(mainWnd,&pt);pt=(POINT){logical(pt.x),logical(pt.y)};
        }else pt=(POINT){-1,-1};
        alAim(pt,first);
    }
    al->first=al->last=first;
    for(int i=first;i<al->n;i++){
        AlCell c=al->cells[i];int y=alTop()+c.y-al->scroll;if(y-36>=al->bottom)break;
        if(c.group==i){
            alDayLabel(label,96,c.file->date);
            int labelWidth=min(e-l-78,alLabelWidth(d,ui.body,label)+2);
            textAt(d,l,y-36,labelWidth,28,label,ui.body,ui.dim,0);
            int end=i+1;while(end<al->n&&al->cells[end].group==i)end++;
            StringCchPrintfW(label,96,L"%d",end-i);
            int countX=l+labelWidth+10;
            drawRect(d,countX,y-27,1,10,ui.edge);
            textAt(d,countX+11,y-36,50,28,label,ui.small,ui.dim,0);
        }
        if(y>=al->bottom)continue;
        al->last=i+1;
        RECT rect=alCellBounds(i);
        alDrawTile(d,i,rect.left,y,rect.right-rect.left,al->h);
    }
    RestoreDC(d,saved);
    alTimeline(d,current);
    alFooter(d,l,e);
    if(al->calendar){al->hitCount=0;alCalendar(d);}
    alSchedule();
}
