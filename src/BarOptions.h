#pragma once
// Toolbar customization on the existing frozen surface. Edits are staged here,
// independently of document geometry, and committed only by Apply or Enter.
static struct {
    RECT box,key[BO_KEYS],track,thumb;
    HFONT body,heading,action,arrows;
    int width,pitch,top,pad,tab;
    int scale,scroll,rows,focus,hover,down,warning,wheel,grab,shift;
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
    if(bo.action)DeleteObject(bo.action);
    if(bo.arrows)DeleteObject(bo.arrows);
    ZeroMemory(&bo,sizeof(bo));
}
static int boPx(int n){return MulDiv(n,bo.scale,100);}
static int boLinkedRadius(void){
#ifdef SY_M1_METRICS
    if(pvStyle.values[pvUI_text]&&pvStyle.values[pvUI_buttonRound]>=0)
        return pvStyle.values[pvUI_buttonRound]/500;
#endif
    return buttonRadius(&cfg);
}
static RECT boRect(int x,int y,int w,int h){
    return (RECT){bo.box.left+boPx(x),bo.box.top+boPx(y),bo.box.left+boPx(x+w),bo.box.top+boPx(y+h)};
}
static void boRows(void){
    int w=bo.width,end=bo.top+bo.rows*bo.pitch;
    ZeroMemory(bo.key+BO_ROW,(BO_KEYS-BO_ROW)*sizeof(RECT));
    for(int i=0;i<bo.rows;i++){
        int id=BO_ROW+3*(bo.scroll+i),y=bo.top+i*bo.pitch;
        bo.key[id]=boRect(14,y,w-98,bo.pitch-1);
        bo.key[id+1]=boRect(w-83,y,30,bo.pitch-1);
        bo.key[id+2]=boRect(w-52,y,30,bo.pitch-1);
    }
    bo.key[BO_SCROLL]=boRect(w-22,bo.top,12,bo.rows*bo.pitch);
    bo.track=boRect(w-19,bo.top+2,4,bo.rows*bo.pitch-5);
    int h=bo.track.bottom-bo.track.top,t=max(boPx(12),MulDiv(h,bo.rows,LB_TOOLS));
    int thumbY=bo.track.top+MulDiv(bo.scroll,h-t,LB_TOOLS-bo.rows);
    bo.thumb=(RECT){bo.track.left,thumbY,bo.track.right,thumbY+t};
    int y=end+10+bo.pad,step=29+bo.pad;
    bo.key[BO_CONTRAST]=boRect(12,y,w-24,step);
    bo.key[BO_LINK]=boRect(12,y+step,w-24,step);
    bo.key[BO_RADIUS]=boRect(128,y+2*step,w-208,step);
    bo.key[BO_NUMBER]=boRect(w-76,y+2*step,56,step);
    int action=31+bo.pad,span=min(120,(w-34)/2);
    bo.key[BO_CANCEL]=boRect(w-22-2*span,end+105+5*bo.pad,span,action);
    bo.key[BO_APPLY]=boRect(w-14-span,end+105+5*bo.pad,span,action);
}
static int boHeight(void){return bo.top+bo.rows*bo.pitch+147+6*bo.pad;}
// Use the same rounded pixel coordinates as boRows. Prefer fewer visible
// rows to shrinking the text, and overlap the toolbar only as a last resort.
static BOOL boFit(int width,int room,int minimum,BOOL separate){
    for(bo.scale=lb.tipScale;bo.scale>=minimum;--bo.scale){
        if(boPx(338)>width)continue;
        int available=room-(separate?boPx(4):0);
        bo.width=min(398,MulDiv(width,100,bo.scale));
        if(boPx(bo.width)>width)bo.width--;
        for(bo.pad=5;bo.pad>=0;bo.pad--){
            bo.top=74+4*bo.pad;bo.pitch=29+bo.pad;
            for(bo.rows=9;bo.rows>=(minimum<55?2:3);--bo.rows)
                if(boPx(boHeight())<=available)return TRUE;
        }
    }
    return FALSE;
}
static void boRestoreBar(HWND w){
    if(bo.shift&&bo.shift==lb.propertyShift)barRoomForProperties(w,FALSE);
    bo.shift=0;
}
static void boOpen(HWND w,POINT p){
    boRestoreBar(w);
    optionsReset();
    int width=lb.work.right-lb.work.left-4,height=lb.work.bottom-lb.work.top-4;
    RECT stack=barStack();
    int above=stack.top-lb.work.top-2,below=lb.work.bottom-stack.bottom-2;
    if(!boFit(width,max(above,below),55,TRUE)){
        if(!lb.propertyShift&&IsRectEmpty(&mbp.box)){
            barRoomForProperties(w,TRUE);
            bo.shift=lb.propertyShift;
            stack=barStack();above=stack.top-lb.work.top-2;below=lb.work.bottom-stack.bottom-2;
        }
        if(!boFit(width,max(above,below),45,TRUE)){
            boRestoreBar(w);
            if(!boFit(width,height,45,FALSE)){optionsReset();return;}
            stack=barStack();above=stack.top-lb.work.top-2;below=lb.work.bottom-stack.bottom-2;
        }
    }
    int ww=boPx(bo.width),hh=boPx(boHeight());
    int x=max(lb.work.left+2,min(p.x-boPx(32),lb.work.right-ww-2));
    int y=stack.bottom+boPx(4);
    if(hh+boPx(4)>below&&above>below)y=stack.top-hh-boPx(4);
    y=max(lb.work.top+2,min(y,lb.work.bottom-hh-2));
    bo.box=(RECT){x,y,x+ww,y+hh};
    barRead(&bo.p);
    if(bo.p.link)bo.p.radius=boLinkedRadius();
    for(int i=0;i<LB_TOOLS;i++)if(bo.p.order[i]==studioTool())bo.focus=i;
    bo.scroll=max(0,min(bo.focus-bo.rows/2,LB_TOOLS-bo.rows));
    for(int j=0;j<3;j++){
        int x=14+j*(bo.width-22)/3;
        bo.key[BO_ALL+j]=boRect(x,37+2*bo.pad,14+(j+1)*(bo.width-22)/3-x-6,29+bo.pad);
    }
    boRows();mbClose(w);hoverBar(w,0);assistMove(w,p,FALSE,FALSE);
    bo.body=captureFont(boPx(13),CAP_POPUP);
    bo.action=captureFont(boPx(14),CAP_ACTION);
    bo.heading=headingFontPx(&cfg,boPx(16));
    bo.arrows=CreateFontW(-boPx(11),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe MDL2 Assets");
    barRedraw(w,lb.key[LB_SETTINGS]);barRedraw(w,bo.box);
}
static void boClose(HWND w){
    barRedraw(w,bo.box);boRestoreBar(w);optionsReset();
    barRedraw(w,lb.key[LB_SETTINGS]);
}
static void boApply(HWND w){
    if(!barRegion(&bo.p)){bo.warning=BO_MIN_REGION;return;}
    // Compute layout before touching disk. An unusually small monitor must
    // never leave the editor with a hidden or unreachable first toolbar.
    unsigned char saved[sizeof(lb)];memcpy(saved,&lb,sizeof(lb));
    RECT previous=lb.box,anchor=lb.box;int scale=lb.layoutScale;
    OffsetRect(&anchor,0,-lb.propertyShift);
    // Layout can discard fonts after a scale change. Keep the originals
    // valid until the preference write has succeeded or been rolled back.
    HFONT font=lb.font,zoom=lb.zoomFont;
    lb.font=lb.zoomFont=NULL;
    lb.count=0;lb.visible=FALSE;lb.contrast=bo.p.contrast;
    lb.radius=bo.p.link?buttonRadius(&cfg):bo.p.radius;
    lb.customRadius=!bo.p.link;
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
    if(font)DeleteObject(font);
    if(zoom)DeleteObject(zoom);
    bo.shift=0;
    if(!testing&&mainWnd)PostMessageW(mainWnd,REFRESH_PANEL,0,0);
    int width=lb.box.right-lb.box.left,height=lb.box.bottom-lb.box.top;
    int x=max(lb.work.left,min((anchor.left+anchor.right-width)/2,lb.work.right-width));
    int y=max(lb.work.top,min(anchor.top,lb.work.bottom-height));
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
    }else if(key==BO_LINK){
        bo.p.link=!bo.p.link;sliderReset(SL_BAR);
    }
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
        InflateRect(&r,-boPx(8),0);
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
        bo.tab=0;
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
// The list is one Tab stop. Arrows navigate and reorder its rows.
static void boNext(HWND w,BOOL back){
    static const int order[]={BO_ROW,BO_CONTRAST,BO_LINK,BO_RADIUS,BO_NUMBER,BO_CANCEL,BO_APPLY,BO_ALL,BO_BASIC,BO_RESET};
    int n=ARRAYSIZE(order),i=0;
    while(i<n&&order[i]!=bo.tab)i++;
    if(i==n)i=0;
    do{i=(i+(back?n-1:1))%n;}while(bo.p.link&&(order[i]==BO_RADIUS||order[i]==BO_NUMBER));
    bo.tab=order[i];bo.hover=0;
    if(bo.tab==BO_ROW)boFocus(bo.focus);
    barRedraw(w,bo.box);
}
static BOOL optionsKey(HWND w,UINT msg,WPARAM key){
    if(bo.consume){
        if(msg==WM_CHAR&&key==bo.consume)return TRUE;
        if((msg==WM_KEYUP||msg==WM_SYSKEYUP)&&key==bo.consume){bo.consume=0;return TRUE;}
        if((msg==WM_KEYDOWN||msg==WM_SYSKEYDOWN)&&key==bo.consume)return TRUE;
        if(msg==WM_KEYDOWN||msg==WM_SYSKEYDOWN)bo.consume=0;
    }
    if(!optionsVisible())return FALSE;
    if(msg==WM_KEYDOWN&&key==VK_TAB){
        if(!bo.editing||boFinishNumber(TRUE))boNext(w,GetKeyState(VK_SHIFT)<0);
        return TRUE;
    }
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
    if(bo.tab&&bo.tab!=BO_ROW&&key!=VK_ESCAPE){
        if(bo.tab==BO_RADIUS||bo.tab==BO_NUMBER){
            if(key==VK_RETURN||key==VK_SPACE){bo.tab=BO_NUMBER;bo.editing=TRUE;}
            else if(key==VK_HOME||key==VK_END)bo.p.radius=key==VK_HOME?0:20;
            else if(key==VK_RIGHT||key==VK_UP)bo.p.radius=min(20,bo.p.radius+1);
            else if(key==VK_LEFT||key==VK_DOWN)bo.p.radius=max(0,bo.p.radius-1);
        }else if(key==VK_SPACE||key==VK_RETURN){
            boChange(w,bo.tab);bo.consume=key;
        }
        if(optionsVisible())barRedraw(w,bo.box);
        return TRUE;
    }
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
    barFitCaption(dc,r,text,align);
}
static COLORREF boInk(void){
    COLORREF c=shot.accent;
    return GetRValue(c)*299+GetGValue(c)*587+GetBValue(c)*114>150000?RGB(18,19,20):RGB(250,251,252);
}
// The M1 type scale has an 8 px floor. On the smallest surfaces
// compact labels preserve that floor and keep the entire action visible.
static LPCWSTR boCaption(int key){
    if(bo.scale<55){
        static const LPCWSTR reset[]={L"Сброс",L"Reset",L"Standard",L"Restaurar",L"Réinitialiser",L"重置"};
        static const LPCWSTR contrast[]={L"Контрастные значки",L"High contrast icons",L"Hoher Symbolkontrast",L"Iconos de alto contraste",L"Icônes à fort contraste",L"增强图标对比度"};
        static const LPCWSTR selection[]={L"Нужен способ выделения",L"Keep a selection tool",L"Auswahlwerkzeug behalten",L"Conserva una selección",L"Gardez un outil de sélection",L"至少保留一种选区工具"};
        static const LPCWSTR failure[]={L"Ошибка сохранения",L"Could not save",L"Speichern fehlgeschlagen",L"No se pudo guardar",L"Échec de l’enregistrement",L"保存失败"};
        if(key==BO_RESET)return reset[currentLanguage];
        if(key==BO_CONTRAST)return contrast[currentLanguage];
        if(key==BO_MIN_REGION)return selection[currentLanguage];
        if(key==BO_FAILURE)return failure[currentLanguage];
        if(key==BO_RADIUS&&currentLanguage==1)return L"Radius";
        if(key==BO_APPLY&&currentLanguage==2)return L"OK";
    }
    return boLabel(key);
}
static void optionsPaint(HDC dc,RECT clip){
    RECT tmp;
    if(!optionsVisible()||!IntersectRect(&tmp,&clip,&bo.box)||!RectVisible(dc,&bo.box))return;
    int saved=SaveDC(dc);if(!saved)return;
    SetBkMode(dc,TRANSPARENT);
    COLORREF bg=capturePaper(),line=mix(bg,shot.ink,16),muted=mix(bg,shot.ink,68);
    int radius=barControlRadius(bo.scale,boPx(14));
    int w=bo.width,end=bo.top+bo.pitch*bo.rows;
    COLORREF card=captureSurface(TRUE),border=mix(card,shot.ink,8);
    barBox(dc,bo.box,barSurfaceRadius(bo.scale,boPx(14)),bg,captureEdge(bg));
    int counter=w-(bo.scale<55?71:64);
    int group=barSurfaceRadius(bo.scale,boPx(12));
    barBox(dc,boRect(10,bo.top-4,w-20,end-bo.top+8),group,card,border);
    barBox(dc,boRect(10,end+8+bo.pad,w-20,91+3*bo.pad),group,card,border);
    boText(dc,boRect(14,5+bo.pad,counter-15,29),bo.warning?boCaption(bo.warning):T(154),
        bo.warning?shot.accent:shot.ink,DT_LEFT,TRUE);
    WCHAR n[24];int count=0;
    for(int i=1;i<=LB_TOOLS;i++)if(bo.p.on[i])count++;
    StringCchPrintfW(n,ARRAYSIZE(n),bo.scale<55?L"%d/%d":L"%d / %d",count,LB_TOOLS);
    boText(dc,boRect(counter,5+bo.pad,w-14-counter,29),n,muted,DT_RIGHT,FALSE);
    const CaptureTints *tints=captureTints(card);
    int baseline=0;
    for(int k=BO_ALL;k<=BO_APPLY;k++){
        RECT b=bo.key[k];BOOL hot=bo.hover==k||bo.down==k;
        if(k==BO_CONTRAST||k==BO_LINK){
            if(hot)barBox(dc,b,radius,line,line);
            b.right-=boPx(8);b.left+=boPx(8);
            captureSwitch(dc,b,bo.scale,k==BO_LINK?bo.p.link:bo.p.contrast,hot,card,shot.ink,tints);
            b.right-=boPx(48);
            boText(dc,b,boCaption(k),shot.ink,DT_LEFT,FALSE);
        }else if(k==BO_RADIUS){
            int val=bo.p.link?boLinkedRadius():bo.p.radius;
            int cy=(b.top+b.bottom)/2;
            COLORREF active=bo.p.link?muted:shot.accent;
            boText(dc,boRect(20,end+68+3*bo.pad,106,29+bo.pad),boCaption(k),bo.p.link?muted:shot.ink,DT_LEFT,FALSE);
            InflateRect(&b,-boPx(8),0);
            captureSliderState(dc,b.left,b.right-1,cy,bo.scale,val,20,card,shot.ink,active,hot&&!bo.p.link,SL_BAR,bo.p.link);
        }else if(k==BO_NUMBER){
            if(bo.editing)StringCchPrintfW(n,ARRAYSIZE(n),bo.scale<55?L"%s|%%":L"%s| %%",bo.number);
            else StringCchPrintfW(n,ARRAYSIZE(n),L"%d %%",radiusPercent(bo.p.link?boLinkedRadius():bo.p.radius));
            if(!bo.p.link)barBox(dc,b,radius,mix(bg,shot.ink,6),bo.editing||hot?shot.accent:line);
            boText(dc,b,n,bo.p.link?muted:shot.ink,DT_CENTER,FALSE);
        }else{
            BOOL apply=k==BO_APPLY;
            COLORREF fill=apply?(hot?mix(shot.accent,boInk(),9):shot.accent):mix(bg,shot.ink,hot?14:6);
            barButton(dc,b,radius,fill,apply?fill:line,bo.down==k);
            SelectObject(dc,bo.action?bo.action:GetStockObject(DEFAULT_GUI_FONT));
            SetTextColor(dc,apply?boInk():shot.ink);
            // Adjacent actions share a baseline even with ascenders and descenders.
            if(k==BO_ALL||k==BO_CANCEL){
                LPCWSTR words[]={boCaption(k),boCaption(k+1),k==BO_ALL?boCaption(BO_RESET):NULL};
                baseline=captionGroup(dc,b.bottom-b.top,words,k==BO_ALL?3:2);
            }
            barFitLine(dc,b,boCaption(k),DT_CENTER,baseline);
        }
    }
    barBox(dc,bo.thumb,boPx(3),bo.hover==BO_SCROLL?muted:mix(bg,shot.ink,32),mix(bg,shot.ink,32));

    for(int i=bo.scroll;i<bo.scroll+bo.rows;i++){
        int id=bo.p.order[i],key=BO_ROW+3*i;
        RECT r=bo.key[key];
        BOOL focus=i==bo.focus&&(!bo.tab||bo.tab==BO_ROW);
        if((bo.hover>=key&&bo.hover<=key+2)||focus){
            COLORREF fill=focus?mix(bg,shot.accent,17):mix(bg,shot.ink,10);
            RECT row=r;row.right=bo.key[key+2].right;
            barBox(dc,row,min(radius,boPx(6)),fill,fill);
        }
        r.right-=boPx(4);
        captureSwitch(dc,r,bo.scale,bo.p.on[id],bo.hover==key,card,shot.ink,tints);
        int ic=captureIcon(bo.scale,boPx(20)),x=r.left+boPx(16)-ic/2,y=(r.top+r.bottom-ic)/2;
        if(!packBlit(dc,35+id,ip.editor,x,y,ic,shot.ink,bo.p.on[id]?255:148))
            packBlit(dc,35+id,1,x,y,ic,shot.ink,bo.p.on[id]?255:148);
        r.left+=boPx(34);r.right-=boPx(48);
        boText(dc,r,bo.scale<55&&id==3&&!currentLanguage?L"Область от руки":barLabel(id),bo.p.on[id]?shot.ink:muted,DT_LEFT,FALSE);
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
    if(bo.tab&&bo.tab!=BO_ROW){
        captureFocusMark(dc,bo.key[bo.tab],bo.scale,bo.tab==BO_APPLY?boInk():shot.accent);
    }
    RestoreDC(dc,saved);
}
