#pragma once
// Input is expressed in physical pixels throughout, including negative-origin
// desktops. Moving a shape always transforms its original geometry once.
enum { M_NEW=1,M_MOVE,M_RESIZE,M_LASSO };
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
    if(ed.kind<=1)return;
    fitLasso(next);barRedraw(w,prior);barRedraw(w,next);
}
static void dimCut(HDC dc){
    if(ed.kind<=1||!shot.mark.active||!shot.stamp)return;
    RECT r=shot.mark.area;
    HRGN mask=NULL;
    if(ed.kind==2)mask=CreateEllipticRgn(r.left,r.top,r.right,r.bottom);
    else if(ed.shapeN>2){
        mask=CreatePolygonRgn(ed.shape,ed.shapeN,ALTERNATE);if(mask)OffsetRgn(mask,r.left,r.top);
    }
    if(!mask)return;
    // Clip regions take device coordinates. FrameRgn below uses logical ones.
    POINT origin={0};LPtoDP(dc,&origin,1);
    OffsetRgn(mask,origin.x,origin.y);
    int prior=SaveDC(dc);ExtSelectClipRgn(dc,mask,RGN_DIFF);
    OffsetRgn(mask,-origin.x,-origin.y);
    BLENDFUNCTION dim={AC_SRC_OVER,0,51,0};
    AlphaBlend(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,shot.stamp,26,0,1,1,dim);
    RestoreDC(dc,prior);
    SetDCBrushColor(dc,RGB(9,170,255));FrameRgn(dc,mask,GetStockObject(DC_BRUSH),1,1);
    DeleteObject(mask);
}
static void markControls(HDC dc,RECT clip){
    Mark*m=focusedMark();
    if(inStudio()&&m&&!ed.action){
        RECT r=markBox(m);
        int old=SaveDC(dc);
        InflateRect(&r,4,4);SetDCBrushColor(dc,RGB(24,32,39));
        FrameRect(dc,&r,GetStockObject(DC_BRUSH));InflateRect(&r,-1,-1);
        SetDCBrushColor(dc,RGB(127,207,255));FrameRect(dc,&r,GetStockObject(DC_BRUSH));
        for(int y=0;y<3;y++)for(int x=0;x<3;x++)if(x!=1||y!=1){
            int cx=r.left+(r.right-r.left)*x/2,cy=r.top+(r.bottom-r.top)*y/2;
            aaShape(dc,cx-4,cy-4,8,8,2,RGB(255,255,255),RGB(40,75,103),1,FALSE);
        }
        if(ed.text){
            if(ed.anchor!=ed.caret){
                SetDCBrushColor(dc,shot.accent);FrameRect(dc,&r,GetStockObject(DC_BRUSH));
            }
            RECT caret={r.right-2,r.top+4,r.right,r.bottom-4};
            if(ed.caretAt&&m->text)ed.caretAt(m,ed.caret,&caret);
            SetDCBrushColor(dc,RGB(9,170,255));FillRect(dc,&caret,GetStockObject(DC_BRUSH));
        }
        RestoreDC(dc,old);
    }
    if(ed.clone){
        int old=SaveDC(dc);int x=ed.source.x,y=ed.source.y;
        SetDCPenColor(dc,RGB(9,170,255));SelectObject(dc,GetStockObject(DC_PEN));SelectObject(dc,GetStockObject(NULL_BRUSH));
        Ellipse(dc,x-6,y-6,x+6,y+6);MoveToEx(dc,x-9,y,NULL);LineTo(dc,x+10,y);
        MoveToEx(dc,x,y-9,NULL);LineTo(dc,x,y+10);RestoreDC(dc,old);
    }
    if(ed.message[0]&&RectVisible(dc,&ed.notice))infoPlate(dc,ed.notice,ed.message);
    if(inStudio())markBarPaint(dc,clip,activeStyle());
}
static BOOL segmentHit(POINT p,POINT a,POINT b,double tol){
    double x=b.x-a.x,y=b.y-a.y,v=p.x-a.x,w=p.y-a.y,d=x*x+y*y;
    double t=d?max(0.,min(1.,(x*v+y*w)/d)):0;
    x=v-x*t;y=w-y*t;return x*x+y*y<=tol*tol;
}
static int hitObject(POINT p){
    for(int i=ed.n-1;i>=0;i--){
        Mark*m=&ed.list[i];RECT b=markBox(m);int tol=5+m->style.width/2;
        InflateRect(&b,tol,tol);if(!PtInRect(&b,p))continue;
        if(m->tool==7||m->tool==8){if(segmentHit(p,m->a,m->b,tol))return i+1;continue;}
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
static void placeObject(Mark*m,const Mark*from,RECT after){
    RECT before=markBox(from);
    m->a=remapPt(from->a,before,after);m->b=remapPt(from->b,before,after);
    for(int i=0;i<m->count;i++)((POINT*)m->points)[i]=remapPt(from->points[i],before,after);
    if(textTool(m->tool)&&after.bottom-after.top!=before.bottom-before.top)
        m->style.size=max(8,min(160,MulDiv(from->style.size,after.bottom-after.top,before.bottom-before.top)));
}
static void fitMarkText(Mark*m){
    if(!ed.measure||!m)return;
    SIZE dim=ed.measure(m);
    m->b.x=m->a.x+max(12,dim.cx);m->b.y=m->a.y+max(m->style.size,dim.cy);
}
static void removeSelected(HWND w){
    if(!focusedMark())return;
    int i=ed.selected-1;Mark old;
    recordDelta(i,FALSE,TRUE);setFocusMark(w,0);popMark(i,&old);releaseMark(&old);
}
static void enterText(Mark*m){
    StringCchCopyW(ed.buffer,MARK_TEXT,m->text?m->text:L"");
    ed.text=TRUE;ed.caret=lstrlenW(ed.buffer);ed.anchor=0;
}
static void leaveText(HWND w,BOOL cancel){
    if(!ed.text)return;
    Mark*m=focusedMark();ed.text=FALSE;
    if(!m)return;
    dirtyMark(m);
    if(cancel||!ed.buffer[0]){
        if(ed.original.text){
            releaseMark(m);*m=ed.original;ed.original=(Mark){0};dirtyMark(m);
        }else if(ed.cursor&&ed.changes[ed.cursor-1].add){
            undoMark(w,FALSE);
            if(ed.used>ed.cursor)releaseMark(&ed.changes[--ed.used].m);
        }else removeSelected(w);
    }
    releaseMark(&ed.original);
}
static void changeText(LPCWSTR insert){
    Mark*m=focusedMark();if(!m)return;
    int from=min(ed.anchor,ed.caret),to=max(ed.anchor,ed.caret),len=lstrlenW(ed.buffer);
    int n=min(lstrlenW(insert),MARK_TEXT-1-len+(to-from));
    if(n&&IS_HIGH_SURROGATE(insert[n-1])&&insert[n])n--;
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
                WCHAR data[MARK_TEXT];int n=0;
                for(size_t i=0;i<GlobalSize(h)/2&&str[i]&&n<MARK_TEXT-1;i++)if(str[i]!=L'\r')data[n++]=str[i];
                data[n]=0;GlobalUnlock(h);changeText(data);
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
static BOOL imageAt(HWND w,POINT p,BOOL paste){
    if(ed.n>=MAX_MARKS||ed.imageN>=64||!studioPrepare()||!startPaint())return FALSE;
    int width=0,height=0;void*data=NULL;
    if(paste){
        if(OpenClipboard(w)){
            HBITMAP bmp=(HBITMAP)GetClipboardData(CF_BITMAP);
            if(bmp)data=ed.bitmap(bmp,&width,&height);
            CloseClipboard();
        }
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
    if(!data||width<1||height<1||ed.imageBytes+(UINT64)width*height*4>128ull*1024*1024){
        if(data)ed.freeImage(data);
        studioNotice(currentLanguage?L"Cannot add this image":L"Не удалось добавить изображение");return FALSE;
    }
    ed.imageBytes+=(UINT64)width*height*4;
    ed.images[ed.imageN++]=data;
    RECT r=shot.review?selectionRect():lb.desktop;
    double factor=min(1.,min((r.right-r.left)/(double)width,(r.bottom-r.top)/(double)height));
    width=max(1,lround(factor*width));height=max(1,lround(factor*height));
    p.x=max(r.left,min(r.right-width,p.x));p.y=max(r.top,min(r.bottom-height,p.y));
    Mark m={.a=p,.b={p.x+width,p.y+height},.tool=13,.style=ed.style[13],.image=data};
    recordDelta(ed.n,TRUE,FALSE);ed.list[ed.n++]=m;
    setFocusMark(w,ed.n);return TRUE;
}
static void studioChoose(HWND w,int id){
    leaveText(w,FALSE);
    if(ed.message[0]){ed.message[0]=0;barRedraw(w,ed.notice);}
    if(id>=5&&(!studioPrepare()||!startPaint())){
        if(renderSource){studioNotice(currentLanguage?L"Drawing module unavailable":L"Модуль разметки недоступен");return;}
        studioNotice(currentLanguage?L"Drawing module unavailable.":L"Модуль разметки недоступен.");
        return;
    }
    if(ed.clone){ed.clone=FALSE;barRedraw(w,lb.desktop);}
    shot.ctl->tool=id;setFocusMark(w,0);
    barRedraw(w,lb.box);lb.clickTime=0;
    if(id==14&&!cfg.hideTips)studioNotice(discovery(14));
}
static void styleApplied(MarkStyle before){
    Mark*m=focusedMark();MarkStyle *s=activeStyle();int id=m?m->tool:studioTool();
    if(!memcmp(&before,s,sizeof(before))||id<5||id>22)return;
    if(m){
        MarkStyle now=*s;*s=before;
        if(!ed.text&&!ed.stylus)recordDelta(ed.selected-1,FALSE,FALSE);
        dirtyMark(m);*s=now;
        if(textTool(id))fitMarkText(m);dirtyMark(m);
    }
    ed.style[id]=*s;ed.dirty|=1u<<id;
}
static BOOL propsMouse(HWND w,UINT msg,POINT p,int wheel){
    if(!inStudio()||ed.action||lb.press||shot.grip||(shot.down&&!shot.review))return FALSE;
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
