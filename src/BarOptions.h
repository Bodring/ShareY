#pragma once
// Toolbar customization on the existing frozen surface. Edits are staged here,
// independently of document geometry, and committed only by Apply or Enter.
static struct {
    RECT box,key[BO_KEYS],track,thumb;
    HFONT body,heading,arrows;
    int scale,scroll,rows,focus,hover,down,warning,wheel,grab;
    BarPrefs p;
    WPARAM consume;
    BOOL editing,resetPosition;
    WCHAR number[4];
} bo;
static BOOL optionsVisible(void){return !IsRectEmpty(&bo.box);}
static void optionsReset(void){
    sliderReset(SL_BAR);
    if(bo.body)DeleteObject(bo.body);
    if(bo.heading)DeleteObject(bo.heading);
    if(bo.arrows)DeleteObject(bo.arrows);
    ZeroMemory(&bo,sizeof(bo));
}
static int boPx(int n){return MulDiv(n,bo.scale,100);}
static RECT boRect(int x,int y,int w,int h){
    return (RECT){bo.box.left+boPx(x),bo.box.top+boPx(y),bo.box.left+boPx(x+w),bo.box.top+boPx(y+h)};
}
static void boRows(void){
    int end=74+bo.rows*29;
    ZeroMemory(bo.key+BO_ROW,(BO_KEYS-BO_ROW)*sizeof(RECT));
    for(int i=0;i<bo.rows;i++){
        int id=BO_ROW+3*(bo.scroll+i),y=74+i*29;
        bo.key[id]=boRect(10,y,249,28);
        bo.key[id+1]=boRect(260,y,28,28);
        bo.key[id+2]=boRect(289,y,28,28);
    }
    bo.key[BO_SCROLL]=boRect(318,74,14,bo.rows*29);
    bo.track=boRect(322,76,5,bo.rows*29-5);
    int h=bo.track.bottom-bo.track.top,t=max(boPx(12),MulDiv(h,bo.rows,LB_TOOLS));
    int y=bo.track.top+MulDiv(bo.scroll,h-t,LB_TOOLS-bo.rows);
    bo.thumb=(RECT){bo.track.left,y,bo.track.right,y+t};
    bo.key[BO_CONTRAST]=boRect(10,end+10,318,28);
    bo.key[BO_LINK]=boRect(10,end+39,318,28);
    bo.key[BO_RADIUS]=boRect(128,end+68,132,28);
    bo.key[BO_NUMBER]=boRect(268,end+68,56,28);
    bo.key[BO_CANCEL]=boRect(105,end+105,105,31);
    bo.key[BO_APPLY]=boRect(216,end+105,109,31);
}
static void boOpen(HWND w,POINT p){
    optionsReset();
    int width=lb.work.right-lb.work.left,height=lb.work.bottom-lb.work.top;
    bo.scale=min(lb.tipScale,min(MulDiv(width-6,100,338),MulDiv(height-8,100,310)));
    if(bo.scale<45){optionsReset();return;}
    bo.rows=max(3,min(9,((height-8)*100/bo.scale-221)/29));
    int ww=boPx(338),hh=boPx(221+29*bo.rows);
    int x=max(lb.work.left+2,min(p.x-boPx(32),lb.work.right-ww-2));
    int y=lb.box.bottom+boPx(4);
    if(y+hh>lb.work.bottom&&lb.box.top-hh-boPx(4)>=lb.work.top)y=lb.box.top-hh-boPx(4);
    y=max(lb.work.top+2,min(y,lb.work.bottom-hh-2));
    bo.box=(RECT){x,y,x+ww,y+hh};
    barRead(&bo.p);
    for(int i=0;i<LB_TOOLS;i++)if(bo.p.order[i]==studioTool())bo.focus=i;
    bo.scroll=max(0,min(bo.focus-bo.rows/2,LB_TOOLS-bo.rows));
    for(int j=0;j<3;j++)bo.key[BO_ALL+j]=boRect(12+106*j,37,102,29);
    boRows();mbClose(w);hoverBar(w,0);assistMove(w,p,FALSE,FALSE);
    bo.body=appFontPx(boPx(13),FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);
    bo.heading=headingFontPx(&cfg,boPx(14));
    bo.arrows=CreateFontW(-boPx(11),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe MDL2 Assets");
    barRedraw(w,bo.box);
}
static void boClose(HWND w){
    barRedraw(w,bo.box);optionsReset();
}
static void boApply(HWND w){
    if(!barRegion(&bo.p)){bo.warning=BO_MIN_REGION;return;}
    // Compute layout before touching disk. An unusually small monitor must
    // never leave the editor with a hidden or unreachable first toolbar.
    unsigned char saved[sizeof(lb)];memcpy(saved,&lb,sizeof(lb));
    RECT previous=lb.box;int scale=MulDiv(lb.step,100,cfg.v[COMPACT]?28:40);
    lb.count=0;lb.visible=FALSE;lb.contrast=bo.p.contrast;
    lb.radius=bo.p.link?buttonRadius(&cfg):bo.p.radius;
    ZeroMemory(lb.key,sizeof(lb.key));
    int region=0;
    for(int i=0;i<LB_TOOLS;i++){
        int id=bo.p.order[i];
        if(!bo.p.on[id])continue;
        lb.order[lb.count++]=id;
        if(id<=3&&!region)region=id;
    }
    arrangeLaunchBar(lb.work,scale);
    if(!lb.visible||(!testing&&!barWrite(dataDir,&bo.p))){
        memcpy(&lb,saved,sizeof(lb));bo.warning=BO_FAILURE;barRedraw(w,bo.box);return;
    }
    if(!testing&&mainWnd)PostMessageW(mainWnd,REFRESH_PANEL,0,0);
    int width=lb.box.right-lb.box.left,height=lb.box.bottom-lb.box.top;
    int x=max(lb.work.left,min((previous.left+previous.right-width)/2,lb.work.right-width));
    int y=max(lb.work.top,min(previous.top,lb.work.bottom-height));
    if(bo.resetPosition){x=lb.box.left;y=lb.box.top;lb.manual=FALSE;}
    int dx=x-lb.box.left,dy=y-lb.box.top;
    OffsetRect(&lb.box,dx,dy);
    for(int k=1;k<LB_BODY;k++)if(!IsRectEmpty(&lb.key[k]))OffsetRect(&lb.key[k],dx,dy);
    // Preserve the selected object's identity and any live text buffer.
    if(!bo.p.on[studioTool()])shot.ctl->tool=region;
    if(ed.clone&&studioTool()!=14){ed.clone=FALSE;barRedraw(w,lb.desktop);}
    barRedraw(w,previous);barRedraw(w,lb.box);
    layoutForPick(w);
    boClose(w);
}
static int boHit(POINT p){
    for(int k=BO_ALL;k<BO_KEYS;k++)if(PtInRect(&bo.key[k],p))return k;
    return 0;
}
static void boScroll(int line){
    bo.scroll=max(0,min(line,LB_TOOLS-bo.rows));
    boRows();
}
static void boFocus(int i){
    bo.focus=max(0,min(i,LB_TOOLS-1));
    if(bo.focus<bo.scroll)boScroll(bo.focus);
    else if(bo.focus>=bo.scroll+bo.rows)boScroll(bo.focus-bo.rows+1);
}
static void boChange(HWND w,int key){
    bo.warning=0;
    if(key==BO_APPLY){boApply(w);return;}
    if(key==BO_CANCEL){boClose(w);return;}
    if(key>=BO_ROW){
        int i=(key-BO_ROW)/3,j=(key-BO_ROW)%3,id=bo.p.order[i];
        if(!j){
            bo.p.on[id]=!bo.p.on[id];
            if(!barRegion(&bo.p)){bo.p.on[id]=TRUE;bo.warning=BO_MIN_REGION;}
        }else{
            int at=i+(j==1?-1:1);
            if(at>=0&&at<LB_TOOLS){
                bo.p.order[i]=bo.p.order[at];bo.p.order[at]=id;i=at;
            }
        }
        boFocus(i);
    }else if(key==BO_LINK)bo.p.link=!bo.p.link;
    else if(key==BO_CONTRAST)bo.p.contrast=!bo.p.contrast;
    else if(key>=BO_ALL&&key<=BO_RESET){
        barPreset(&bo.p,key);if(key==BO_RESET)bo.resetPosition=TRUE;
        boFocus(0);
    }
    barRedraw(w,bo.box);
}
static void boAdjust(HWND w,POINT p){
    if(bo.down==BO_SCROLL){
        int span=bo.track.bottom-bo.track.top-(bo.thumb.bottom-bo.thumb.top);
        boScroll(MulDiv(p.y-bo.track.top-bo.grab,LB_TOOLS-bo.rows,max(1,span)));
    }else if(bo.down==BO_RADIUS&&!bo.p.link){
        RECT r=bo.key[BO_RADIUS];
        bo.p.radius=sliderPoint(SL_BAR,p.x-r.left,r.right-r.left-1,bo.p.radius,20,boPx(8));
    }
    barRedraw(w,bo.box);
}
static BOOL boFinishNumber(BOOL commit){
    if(commit&&bo.number[0]){
        int v=(int)wcstol(bo.number,NULL,10);
        if(v>100){if(!testing)MessageBeep(MB_ICONWARNING);return FALSE;}
        bo.p.radius=percentRadius(v);
    }
    bo.editing=FALSE;bo.number[0]=0;return TRUE;
}
static BOOL optionsMouse(HWND w,UINT msg,POINT p,int wheel){
    if(!optionsVisible()){
        if(msg!=WM_RBUTTONDOWN||!inStudio()||!barHit(p)||lb.inspect||lb.press||shot.grip||
           ed.action||(shot.down&&!shot.review))return FALSE;
        if(shot.ctl->cmd==SCROLL_REGION){studioNotice(captureLabel(PLAIN_SCROLL));return TRUE;}
        boOpen(w,p);return TRUE;
    }
    int key=boHit(p);
    if(msg==WM_RBUTTONDOWN||(msg==WM_LBUTTONDOWN&&!PtInRect(&bo.box,p))){
        boClose(w);return TRUE;
    }
    if(msg==WM_MOUSEWHEEL){
        if((key==BO_RADIUS||key==BO_NUMBER)&&!bo.p.link){
            int steps=sliderNotches(SL_BAR,wheel);
            if(steps){boFinishNumber(FALSE);bo.p.radius=max(0,min(20,bo.p.radius+steps));barRedraw(w,bo.box);}
            return TRUE;
        }
        bo.wheel+=wheel;
        int ticks=bo.wheel/WHEEL_DELTA;bo.wheel%=WHEEL_DELTA;
        if(!ticks)return TRUE;
        boScroll(bo.scroll-ticks*3);
        bo.hover=boHit(p);barRedraw(w,bo.box);return TRUE;
    }
    if(msg==WM_LBUTTONDOWN){
        if(bo.editing&&!boFinishNumber(key!=BO_CANCEL&&key!=BO_RESET&&key!=BO_LINK))return TRUE;
        if(key==BO_NUMBER&&!bo.p.link){bo.editing=TRUE;barRedraw(w,bo.box);return TRUE;}
        bo.down=key;if(lb.raised)barRedraw(w,bo.box);
        if(key==BO_SCROLL)bo.grab=p.y>=bo.thumb.top&&p.y<bo.thumb.bottom?
            p.y-bo.thumb.top:(bo.thumb.bottom-bo.thumb.top)/2;
        boAdjust(w,p);
    }else if(msg==WM_MOUSEMOVE){
        if(bo.hover!=key){bo.hover=key;barRedraw(w,bo.box);}
        if(bo.down==BO_SCROLL||bo.down==BO_RADIUS)boAdjust(w,p);
    }else if(msg==WM_LBUTTONUP){
        int pressed=bo.down;
        if(pressed==BO_RADIUS&&!bo.p.link){boAdjust(w,p);sliderRelease(SL_BAR,FALSE);}
        bo.down=0;
        if(key&&key==pressed)boChange(w,key);
        else barRedraw(w,bo.box);
    }
    return TRUE;
}
static BOOL optionsKey(HWND w,UINT msg,WPARAM key){
    if(bo.consume){
        if(msg==WM_CHAR&&key==bo.consume)return TRUE;
        if((msg==WM_KEYUP||msg==WM_SYSKEYUP)&&key==bo.consume){bo.consume=0;return TRUE;}
        if((msg==WM_KEYDOWN||msg==WM_SYSKEYDOWN)&&key==bo.consume)return TRUE;
        if(msg==WM_KEYDOWN||msg==WM_SYSKEYDOWN)bo.consume=0;
    }
    if(!optionsVisible())return FALSE;
    if(bo.editing){
        if(msg==WM_CHAR){
            int n=lstrlenW(bo.number);
            if(key==VK_BACK&&n)bo.number[n-1]=0;
            else if(key>='0'&&key<='9'&&n<3){bo.number[n]=(WCHAR)key;bo.number[n+1]=0;}
        }else if(msg==WM_KEYDOWN){
            if(key==VK_RETURN||key==VK_ESCAPE){
                boFinishNumber(key==VK_RETURN);bo.consume=key;
            }else if(key==VK_UP||key==VK_DOWN){
                if(boFinishNumber(TRUE))bo.p.radius=max(0,min(20,bo.p.radius+(key==VK_UP?1:-1)));
            }
        }
        barRedraw(w,bo.box);return TRUE;
    }
    if(msg!=WM_KEYDOWN&&msg!=WM_SYSKEYDOWN)return TRUE;
    if(key==VK_RETURN||key==VK_ESCAPE){
        boChange(w,key==VK_RETURN?BO_APPLY:BO_CANCEL);
        if(!optionsVisible())bo.consume=key;
        return TRUE;
    }
    bo.hover=0;
    if(key==VK_HOME)boFocus(0);
    else if(key==VK_END)boFocus(LB_TOOLS-1);
    else if(key==VK_PRIOR||key==VK_NEXT)boFocus(bo.focus+bo.rows*(key==VK_NEXT?1:-1));
    else if(key==VK_UP||key==VK_DOWN)boFocus(bo.focus+(key==VK_DOWN?1:-1));
    else if(key==VK_SPACE||key==VK_LEFT||key==VK_RIGHT)
        boChange(w,BO_ROW+3*bo.focus+(key==VK_LEFT?1:key==VK_RIGHT?2:0));
    barRedraw(w,bo.box);return TRUE;
}
static void boText(HDC dc,RECT r,LPCWSTR text,COLORREF ink,UINT align,BOOL bold){
    HFONT f=bold?bo.heading:bo.body;
    SelectObject(dc,f?(HGDIOBJ)f:GetStockObject(DEFAULT_GUI_FONT));
    SetTextColor(dc,ink);
    DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER|DT_END_ELLIPSIS|align);
}
static COLORREF boInk(void){
    COLORREF c=shot.accent;
    return GetRValue(c)*299+GetGValue(c)*587+GetBValue(c)*114>150000?RGB(18,19,20):RGB(250,251,252);
}
static void boCheck(HDC dc,RECT r,BOOL on){
    int d=boPx(16),x=r.left+boPx(6),y=(r.top+r.bottom-d)/2;
    COLORREF fill=on?shot.accent:shot.paper,ink=on?boInk():shot.ink;
    smoothBoxStep(dc,x,y,d,d,min(boPx(5),lb.radius),fill,on?fill:mix(fill,ink,34),boPx(pixelStep));
    if(on&&!packDraw(dc,L"common/check",x+boPx(1),y+boPx(1),d-2*boPx(1),boInk())){
        RECT mark={x,y,x+d,y+d};boText(dc,mark,L"✓",ink,DT_CENTER,TRUE);
    }
}
static void optionsPaint(HDC dc,RECT clip){
    RECT tmp;
    if(!optionsVisible()||!IntersectRect(&tmp,&clip,&bo.box)||!RectVisible(dc,&bo.box))return;
    int saved=SaveDC(dc);if(!saved)return;
    SetBkMode(dc,TRANSPARENT);
    COLORREF bg=mix(shot.paper,shot.ink,3),line=mix(bg,shot.ink,16),muted=mix(bg,shot.ink,68);
    int radius=min(boPx(14),lb.radius),end=74+29*bo.rows;
    barBox(dc,bo.box,boPx(11),bg,mix(bg,shot.ink,29));
    boText(dc,boRect(14,5,260,29),bo.warning?boLabel(bo.warning):T(154),
        bo.warning?shot.accent:shot.ink,DT_LEFT,TRUE);
    WCHAR n[24];int count=0;
    for(int i=1;i<=LB_TOOLS;i++)if(bo.p.on[i])count++;
    StringCchPrintfW(n,ARRAYSIZE(n),L"%d / %d",count,LB_TOOLS);
    boText(dc,boRect(275,5,49,29),n,muted,DT_RIGHT,FALSE);
    for(int k=BO_ALL;k<=BO_APPLY;k++){
        RECT b=bo.key[k];BOOL hot=bo.hover==k||bo.down==k;
        if(k==BO_CONTRAST||k==BO_LINK){
            if(hot)barBox(dc,b,radius,line,line);
            boCheck(dc,b,k==BO_LINK?bo.p.link:bo.p.contrast);b.left+=boPx(30);
            boText(dc,b,boLabel(k),shot.ink,DT_LEFT,FALSE);
        }else if(k==BO_RADIUS){
            int val=bo.p.link?buttonRadius(&cfg):bo.p.radius;
            int cy=(b.top+b.bottom)/2;
            COLORREF active=bo.p.link?muted:shot.accent;
            boText(dc,boRect(16,end+68,108,28),boLabel(k),bo.p.link?muted:shot.ink,DT_LEFT,FALSE);
            sliderTrack(dc,b.left,b.right-1,cy,bo.scale,boPx(val),val,20,bg,shot.ink,active,hot&&!bo.p.link,shot.early,SL_BAR);
        }else if(k==BO_NUMBER){
            if(bo.editing)StringCchPrintfW(n,ARRAYSIZE(n),L"%s| %%",bo.number);
            else StringCchPrintfW(n,ARRAYSIZE(n),L"%d %%",radiusPercent(bo.p.link?buttonRadius(&cfg):bo.p.radius));
            if(!bo.p.link)barBox(dc,b,radius,mix(bg,shot.ink,6),bo.editing||hot?shot.accent:line);
            boText(dc,b,n,bo.p.link?muted:shot.ink,DT_CENTER,FALSE);
        }else{
            BOOL apply=k==BO_APPLY;
            COLORREF fill=apply?(hot?mix(shot.accent,boInk(),9):shot.accent):mix(bg,shot.ink,hot?14:6);
            barButton(dc,b,radius,fill,apply?fill:line,bo.down==k);
            boText(dc,b,boLabel(k),apply?boInk():shot.ink,DT_CENTER,FALSE);
        }
    }
    barBox(dc,bo.thumb,boPx(3),bo.hover==BO_SCROLL?muted:mix(bg,shot.ink,32),mix(bg,shot.ink,32));
    SetDCBrushColor(dc,line);aaBar(dc,bo.box.left+boPx(14),bo.box.top+boPx(end+4),boPx(310),max(1,boPx(1)));
    for(int i=bo.scroll;i<bo.scroll+bo.rows;i++){
        int id=bo.p.order[i],key=BO_ROW+3*i;
        RECT r=bo.key[key];
        if(bo.hover==key||i==bo.focus){
            COLORREF fill=i==bo.focus?mix(bg,shot.accent,17):mix(bg,shot.ink,10);
            barBox(dc,r,min(radius,boPx(6)),fill,fill);
        }
        boCheck(dc,r,bo.p.on[id]);
        int ic=boPx(16),x=r.left+boPx(31),y=(r.top+r.bottom-ic)/2;
        if(!packBlit(dc,35+id,-1,x,y,ic,shot.ink,bo.p.on[id]?255:148))
            packBlit(dc,35+id,1,x,y,ic,shot.ink,bo.p.on[id]?255:148);
        r.left+=boPx(55);r.right-=boPx(3);
        boText(dc,r,barLabel(id),bo.p.on[id]?shot.ink:muted,DT_LEFT,FALSE);
        for(int j=1;j<=2;j++){
            BOOL enabled=j==1?i>0:i<LB_TOOLS-1;
            RECT a=bo.key[key+j];
            if(enabled&&(lb.raised||bo.hover==key+j))barButton(dc,a,radius,bo.hover==key+j?line:mix(bg,shot.ink,5),line,bo.down==key+j);
            if(bo.arrows){
                SelectObject(dc,bo.arrows);SetTextColor(dc,enabled?shot.ink:line);
                DrawTextW(dc,j==1?L"\xE70E":L"\xE70D",-1,&a,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
            }else boText(dc,a,j==1?L"↑":L"↓",enabled?shot.ink:line,DT_CENTER,FALSE);
        }
    }
    RestoreDC(dc,saved);
}
