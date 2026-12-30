#pragma once
// Input is expressed in physical pixels throughout, including negative-origin
// desktops. Moving a shape always transforms its original geometry once.
enum { M_NEW=1,M_MOVE,M_RESIZE,M_LASSO,M_MARQUEE,M_ROTATE };
static POINT remapPt(POINT p,RECT from,RECT to){
    return (POINT){to.left+MulDiv(p.x-from.left,to.right-to.left,max(1,from.right-from.left)),
                   to.top+MulDiv(p.y-from.top,to.bottom-to.top,max(1,from.bottom-from.top))};
}
static void fitLasso(RECT r){
    if(ed.kind!=3||ed.pathN<3)return;
    if(ed.shapeCap<ed.pathN){
        POINT *buf=realloc(ed.shape,ed.pathCap*sizeof(POINT));
        if(!buf){ed.shapeN=0;return;}ed.shape=buf;ed.shapeCap=ed.pathCap;
    }
    ed.shapeN=ed.pathN;
    for(int i=0;i<ed.pathN;i++)ed.shape[i]=remapPt(ed.path[i],ed.shapeBase,(RECT){0,0,r.right-r.left,r.bottom-r.top});
}
static void studioRegionChange(HWND w,RECT prior,RECT next){
    if(inProject()&&!EqualRect(&prior,&next))ed.modified=TRUE;
    if(ed.kind<=1)return;
    fitLasso(next);barRedraw(w,prior);barRedraw(w,next);
}
static void dimCut(HDC dc){
    if(ed.kind<=1||!shot.mark.active||!shot.stamp)return;
    RECT r=shot.mark.area;
    RECT clip,visible;
    if(GetClipBox(dc,&clip)==ERROR)clip=r;
    if(!IntersectRect(&visible,&r,&clip))return;
    HRGN mask=NULL;
    if(ed.kind==2)mask=CreateEllipticRgn(r.left,r.top,r.right,r.bottom);
    else if(ed.shapeN>2){
        mask=CreatePolygonRgn(ed.shape,ed.shapeN,ALTERNATE);if(mask)OffsetRgn(mask,r.left,r.top);
    }
    if(!mask)return;
    // FrameRgn processes the source region even outside the DC clip.
    // Keep one extra pixel on each edge so the temporary tile boundary
    // cannot become a visible part of the 1 px selection outline.
    InflateRect(&clip,1,1);
    HRGN tile=CreateRectRgnIndirect(&clip);
    if(tile){
        if(CombineRgn(tile,mask,tile,RGN_AND)!=ERROR){DeleteObject(mask);mask=tile;}
        else DeleteObject(tile);
    }
    // Clip regions take device coordinates. FrameRgn below uses logical ones.
    POINT origin={0};LPtoDP(dc,&origin,1);
    OffsetRgn(mask,origin.x,origin.y);
    int prior=SaveDC(dc);ExtSelectClipRgn(dc,mask,RGN_DIFF);
    OffsetRgn(mask,-origin.x,-origin.y);
    BLENDFUNCTION dim={AC_SRC_OVER,0,(BYTE)MulDiv(cfg.dimPercent,255,100),0};
    AlphaBlend(dc,visible.left,visible.top,visible.right-visible.left,visible.bottom-visible.top,shot.stamp,26,0,1,1,dim);
    RestoreDC(dc,prior);
    SetDCBrushColor(dc,RGB(9,170,255));FrameRgn(dc,mask,GetStockObject(DC_BRUSH),1,1);
    DeleteObject(mask);
}
#include "MarkHandles.h"
static void markControls(HDC dc,RECT clip){
    if(ed.clone){
        int old=SaveDC(dc);POINT src=viewPixel(ed.source);int x=src.x,y=src.y;
        SetDCPenColor(dc,RGB(9,170,255));SelectObject(dc,GetStockObject(DC_PEN));SelectObject(dc,GetStockObject(NULL_BRUSH));
        Ellipse(dc,x-6,y-6,x+6,y+6);MoveToEx(dc,x-9,y,NULL);LineTo(dc,x+10,y);
        MoveToEx(dc,x,y-9,NULL);LineTo(dc,x,y+10);RestoreDC(dc,old);
    }
    if(ed.message[0]&&RectVisible(dc,&ed.notice))infoPlate(dc,ed.notice,ed.message);
    if(inStudio())markBarPaint(dc,clip,activeStyle());
}
static BOOL segmentHit(POINT p,POINT a,POINT b,double tol){
    return sySegmentHit(p.x,p.y,a.x,a.y,b.x,b.y,tol);
}
static int hitLayer(POINT at,BOOL locked){
    for(int i=ed.n-1;i>=0;i--){
        Mark*m=&ed.list[i];if(m->locked!=locked)continue;
        RECT b=markBox(m);POINT p=markTurn(at,b,-m->angle);
        int tol=max(1,5/viewScale())+m->style.width/2;
        InflateRect(&b,tol,tol);if(!PtInRect(&b,p))continue;
        if(m->tool==22){InflateRect(&b,-2*tol,-2*tol);if(PtInRect(&b,p))continue;}
        if(lineMark(m)){if(segmentHit(p,m->a,m->b,tol))return i+1;continue;}
        if(m->tool==9&&m->count>1){
            for(int j=1;j<m->count;j++)if(segmentHit(p,m->points[j-1],m->points[j],tol))return i+1;
            continue;
        }
        if(m->tool==6){
            double u=(2.*p.x-b.right-b.left)/(b.right-b.left);
            double v=(2.*p.y-b.bottom-b.top)/(b.bottom-b.top);
            if(u*u+v*v>1.1)continue;
        }
        return i+1;
    }
    return 0;
}
static int hitObject(POINT at){return hitLayer(at,FALSE);}
static BOOL lockedAt(POINT at){return hitLayer(at,TRUE)!=0;}
static void placeObject(Mark*m,const Mark*from,RECT after){
    RECT before=markBox(from);
    m->a=remapPt(from->a,before,after);m->b=remapPt(from->b,before,after);
    for(int i=0;i<m->count;i++)((POINT*)m->points)[i]=remapPt(from->points[i],before,after);
    if((textTool(m->tool)||m->tool==15||m->tool==16)&&after.bottom-after.top!=before.bottom-before.top)
        m->style.size=max(8,min(384,MulDiv(from->style.size,after.bottom-after.top,before.bottom-before.top)));
}
static SIZE symbolSize(const MarkStyle *s,int tool){
    int side=s->size;
    return (SIZE){tool==16&&!s->pointer?MulDiv(side,22,32):side,side};
}
static void fitMarkText(Mark*m){
    if(!ed.measure||!m)return;
    SIZE dim=ed.measure(m);
    // Keep imported long captions editable without growing a box beyond
    // the v1 coordinate and area limits on the first keystroke.
    if(textTool(m->tool)&&m->text&&m->b.x>m->a.x&&m->b.y>m->a.y&&
       (m->a.x+dim.cx>65536||m->a.y+dim.cy>65536||(INT64)dim.cx*dim.cy>PROJECT_PIXELS))return;
    m->b.x=m->a.x+max(12,dim.cx);m->b.y=m->a.y+max(m->style.size,dim.cy);
}
static void removeSelected(HWND w){
    if(!recordBatch(ed.pick.mask,FALSE,TRUE))return;
    MarkDelta *d=lastChange();setFocusMark(w,0);
    for(int j=d->count-1;j>=0;j--)popMark(d->items[j].pos,&d->items[j].m);
    finishChange();
}
static void enterText(Mark*m){
    StringCchCopyW(ed.buffer,PROJECT_TEXT+1,m->text?m->text:L"");
    ed.text=TRUE;ed.caret=lstrlenW(ed.buffer);ed.anchor=0;
}
static void leaveText(HWND w,BOOL cancel){
    if(!ed.text)return;
    Mark*m=focusedMark();ed.text=FALSE;
    if(!m)return;
    dirtyMark(m);
    if(cancel||!ed.buffer[0]){
        undoMark(w,FALSE);trimRedo();
    }
}
static void changeText(LPCWSTR insert){
    Mark*m=focusedMark();if(!m)return;
    int from=min(ed.anchor,ed.caret),to=max(ed.anchor,ed.caret),len=lstrlenW(ed.buffer);
    int n=lstrlenW(insert);
    if(n>PROJECT_TEXT-len+(to-from)){
        studioNotice(currentLanguage?L"Text is too long (65,536 UTF-16 units)":L"Слишком длинный текст (лимит 65 536 единиц UTF-16)");
        return;
    }
    memmove(ed.buffer+from+n,ed.buffer+to,(len-to+1)*sizeof(WCHAR));
    memcpy(ed.buffer+from,insert,n*sizeof(WCHAR));
    ed.anchor=ed.caret=from+n;
    WCHAR *value=_wcsdup(ed.buffer);if(!value)return;
    dirtyMark(m);free((void*)m->text);m->text=value;fitMarkText(m);dirtyMark(m);
}
static BOOL textInput(HWND w,UINT msg,WPARAM key){
    if(!ed.text)return FALSE;
    if(msg==WM_CHAR){
        if(key>=32&&key!=127){WCHAR value[2]={(WCHAR)key,0};changeText(value);}
        return TRUE;
    }
    if(msg!=WM_KEYDOWN)return TRUE;
    BOOL ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
    int len=lstrlenW(ed.buffer),prev=ed.caret-1,next=ed.caret+1;
    if(prev>0&&IS_LOW_SURROGATE(ed.buffer[prev]))prev--;
    if(next<len&&IS_LOW_SURROGATE(ed.buffer[next]))next++;
    if(key==VK_ESCAPE){ed.consumedEsc=TRUE;leaveText(w,TRUE);return TRUE;}
    if(key==VK_RETURN){
        if(shift)changeText(L"\n");else leaveText(w,FALSE);
    }else if(ctrl&&key=='A'){ed.anchor=0;ed.caret=len;}
    else if(ctrl&&key=='V'&&OpenClipboard(w)){
        HANDLE h=GetClipboardData(CF_UNICODETEXT);
        if(h){
            const WCHAR *str=GlobalLock(h);
            if(str){
                WCHAR data[PROJECT_TEXT+1];int n=0;
                size_t length=GlobalSize(h)/2;
                for(size_t i=0;i<length&&str[i]&&n<=PROJECT_TEXT;i++)if(str[i]!=L'\r')data[n++]=str[i];
                GlobalUnlock(h);
                if(n>PROJECT_TEXT)studioNotice(currentLanguage?L"Clipboard text is too long":L"Текст в буфере слишком длинный");
                else{data[n]=0;changeText(data);}
            }
        }
        CloseClipboard();
    }else if(key==VK_BACK||key==VK_DELETE){
        if(ed.caret==ed.anchor)ed.anchor=key==VK_BACK?max(0,prev):min(len,next);
        if(ed.anchor!=ed.caret)changeText(L"");
    }else if(key==VK_LEFT||key==VK_RIGHT||key==VK_HOME||key==VK_END){
        ed.caret=key==VK_HOME?0:key==VK_END?len:key==VK_LEFT?max(0,prev):min(len,next);
        if(!shift)ed.anchor=ed.caret;
    }
    dirtyMark(focusedMark());return TRUE;
}
#include <shlwapi.h>
// Copy encoded bytes before releasing the clipboard. Decode after releasing
// the lock so a large image doesn't block another app's copy operation.
static IStream *importPng(const BYTE *p,SIZE_T bytes){
    if(!p||bytes<33||bytes>256u*1024*1024||memcmp(p,"\x89PNG\r\n\x1a\n\0\0\0\rIHDR",16))return NULL;
    DWORD w,h;CopyMemory(&w,p+16,4);CopyMemory(&h,p+20,4);
    w=_byteswap_ulong(w);h=_byteswap_ulong(h);
    if(!w||!h||w>32767||h>32767||(UINT64)w*h*4+ed.imageBytes>128ull*1024*1024)return NULL;
    return SHCreateMemStream(p,(UINT)bytes);
}
static void *pasteImage(HWND w,int *width,int *height){
    if(!OpenClipboard(w))return NULL;
    UINT format=RegisterClipboardFormatW(L"PNG");
    HGLOBAL png=ed.pngStream&&format?GetClipboardData(format):NULL;
    IStream *stream=NULL;
    if(png){
        const BYTE *p=GlobalLock(png);
        if(p){stream=importPng(p,GlobalSize(png));GlobalUnlock(png);}
    }
    if(stream){
        DWORD revision=GetClipboardSequenceNumber();
        CloseClipboard();
        void *image=ed.pngStream(stream,width,height);
        IStream_Release(stream);
        if(image)return image;
        if(!OpenClipboard(w))return NULL;
        if(revision!=GetClipboardSequenceNumber()){CloseClipboard();return NULL;}
    }
    HBITMAP bitmap=(HBITMAP)GetClipboardData(CF_BITMAP);
    void *image=bitmap?ed.bitmap(bitmap,width,height):NULL;
    CloseClipboard();return image;
}
static BOOL imageAt(HWND w,POINT p,BOOL paste){
    if(ed.n>=MAX_MARKS||!canAddImage()||!studioPrepare()||!startPaint())return FALSE;
    int width=0,height=0;void*data=NULL;
    if(paste){
        data=pasteImage(w,&width,&height);
    }else if(!testing){
        WCHAR path[MAX_PATH]={0};
        OPENFILENAMEW o={.lStructSize=sizeof(o),.hwndOwner=w,.lpstrFilter=L"PNG, JPEG, BMP, GIF, TIFF\0*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff\0\0",
                .lpstrFile=path,.nMaxFile=MAX_PATH,.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST};
        ed.modal=TRUE;if(GetCapture()==w)ReleaseCapture();
        BOOL chosen=GetOpenFileNameW(&o);
        if(w!=shot.early)return FALSE;
        SetForegroundWindow(w);SetFocus(w);SetCapture(w);ed.modal=FALSE;
        if(!chosen)return FALSE;
        data=ed.file(path,&width,&height);
    }
    if(!data||width<1||height<1||ed.n>=MAX_MARKS||!canAddImage()||
       ed.imageBytes+(UINT64)width*height*4>128ull*1024*1024){
        if(data)ed.freeImage(data);
        studioNotice(currentLanguage?L"Cannot add this image":L"Не удалось добавить изображение");return FALSE;
    }
    if(!recordDelta(ed.n,TRUE,FALSE)){ed.freeImage(data);return FALSE;}
    ed.imageBytes+=(UINT64)width*height*4;
    ed.imageSize[ed.imageN]=(SIZE){width,height};
    ed.images[ed.imageN++]=data;
    RECT r=shot.review?selectionRect():lb.desktop;
    double factor=min(1.,min((r.right-r.left)/(double)width,(r.bottom-r.top)/(double)height));
    width=max(1,lround(factor*width));height=max(1,lround(factor*height));
    p.x=max(r.left,min(r.right-width,p.x));p.y=max(r.top,min(r.bottom-height,p.y));
    Mark m={.a=p,.b={p.x+width,p.y+height},.tool=13,.style=ed.style[13],.image=data};
    ed.list[ed.n++]=m;
    setFocusMark(w,ed.n);finishChange();return TRUE;
}
static void studioChoose(HWND w,int id){
    if(shot.ctl->cmd==SCROLL_REGION&&id!=1){studioNotice(captureLabel(PLAIN_SCROLL));return;}
    leaveText(w,FALSE);
    if(ed.message[0]){ed.message[0]=0;barRedraw(w,ed.notice);}
    if(id>=4&&(!studioPrepare()||(id>=5&&!startPaint()))){
        if(renderSource){studioNotice(currentLanguage?L"Drawing module unavailable":L"Модуль разметки недоступен");return;}
        studioNotice(currentLanguage?L"Drawing module unavailable.":L"Модуль разметки недоступен.");
        return;
    }
    if(ed.clone){ed.clone=FALSE;barRedraw(w,lb.desktop);}
    shot.ctl->tool=id;redrawBarConfirm(w);setFocusMark(w,0);
    barRedraw(w,lb.box);lb.clickTime=0;
    if(id==14&&!cfg.hideTips)studioNotice(discovery(14));
}
static void styleApplied(MarkStyle before){
    Mark*m=focusedMark();MarkStyle *s=activeStyle();int id=m?m->tool:studioTool();
    if(!memcmp(&before,s,sizeof(before))||id<5||id>22)return;
    if(m){
        MarkStyle now=*s;*s=before;
        if(!ed.text&&!ed.stylus&&!ed.hexEdit){
            if(id==22){
                BYTE mask[MAX_MARKS]={0};
                for(int i=0;i<ed.n;i++)mask[i]=ed.list[i].tool==22;
                if(!recordBatch(mask,FALSE,FALSE))return;
            }else if(!recordDelta(ed.pick.focus-1,FALSE,FALSE))return;
        }
        dirtyMark(m);*s=now;
        if(id==22)for(int i=0;i<ed.n;i++)if(ed.list[i].tool==22)ed.list[i].style.amount=s->amount;
        if(textTool(id)&&(s->size!=before.size||s->width!=before.width||
           s->bold!=before.bold||lstrcmpW(s->font,before.font)))fitMarkText(m);
        if((id==15||id==16)&&(before.size!=s->size||(id==16&&!!before.pointer!=!!s->pointer))){
            SIZE size=symbolSize(s,id);
            if(id==15){
                RECT r=markBox(m);
                m->a=(POINT){lround(midX(r)-size.cx*.5),lround(midY(r)-size.cy*.5)};
            }
            m->b=(POINT){m->a.x+size.cx,m->a.y+size.cy};
        }
        dirtyMark(m);
    }
    ed.style[id]=*s;ed.dirty|=1u<<id;
    if(id==16&&!!before.pointer!=!!s->pointer)layoutForPick(shot.early);
}
static BOOL propsMouse(HWND w,UINT msg,POINT p,int wheel){
    if(!inStudio()||ed.action||lb.press||shot.grip||(shot.down&&!shot.review))return FALSE;
    if((msg==WM_LBUTTONDOWN||msg==WM_MOUSEWHEEL)&&ed.hexEdit){
        ed.hexEdit=FALSE;
        if(mbp.focus==MBP_HEX&&(!*mbp.input||!mbCommitInput(activeStyle()))){
            *activeStyle()=ed.hexOriginal;dirtyMark(focusedMark());
        }else styleApplied(ed.hexOriginal);
    }
    MarkStyle before=*activeStyle();
    BOOL handled=markBarMouse(w,msg,p,wheel,activeStyle());
    if(handled){
        BOOL changed=memcmp(&before,activeStyle(),sizeof(before))!=0;
        styleApplied(before);if(mbp.drag&&changed)ed.stylus=TRUE;
        if(lb.hover)hoverBar(w,0);
    }
    if(msg==WM_LBUTTONUP||!mbp.drag)ed.stylus=FALSE;
    return handled;
}
