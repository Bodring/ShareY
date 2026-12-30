#pragma once
static void mbChooseFace(int index){
    if(!mbp.total)return;
    mbp.focus=mbClamp(index,0,mbp.total-1);
    if(mbp.focus<mbp.scroll)mbp.scroll=mbp.focus;
    if(mbp.focus>=mbp.scroll+MBP_ROWS)mbp.scroll=mbp.focus-MBP_ROWS+1;
}
static void mbScroll(int distance){
    mbp.scroll=mbClamp(mbp.scroll+distance,0,max(0,mbp.total-MBP_ROWS));
    mbChooseFace(mbClamp(mbp.focus,mbp.scroll,mbp.scroll+MBP_ROWS-1));
}
static void mbAdjust(MarkStyle *s,int id,int delta){
    int *dst=mbInteger(s,id);
    *dst=mbClamp(*dst+delta,mbMinimum(id),mbMaximum(id));
}
static void mbDragTo(POINT p,MarkStyle *s){
    int c=mbp.drag,m=mbp.menu;
    RECT r=mbp.key[c];
    BOOL strip=c!=MBP_SV&&c!=MBP_HUE;
    if(strip)InflateRect(&r,-mbPx(5),0);
    double x=cdClamp((p.x-r.left)/(double)max(1,r.right-r.left-1));
    double y=cdClamp((p.y-r.top)/(double)max(1,r.bottom-r.top-1));
    int value=(int)(x*255+.5);
    if(c==MBP_SLIDER){
        int lo=mbMinimum(m),hi=mbMaximum(m);
        int *dst=mbInteger(s,m);
        *dst=lo+sliderPoint(SL_MARK,p.x-r.left,r.right-r.left-1,mbClamp(*dst,lo,hi)-lo,hi-lo,mbPx(8));
    }else if(c==MBP_A)*mbInteger(s,m)=value;
    else if(c==MBP_SV||c==MBP_HUE){
        if(c==MBP_SV){mbp.sat=x;mbp.val=1-y;}
        else mbp.hue=y*359.;
        *mbColor(s,m)=cdHSV(mbp.hue,mbp.sat,mbp.val);
        if(!*mbInteger(s,m))*mbInteger(s,m)=255;
    }else if(c>=MBP_R&&c<=MBP_B){
        COLORREF *color=mbColor(s,m);int shift=(c-MBP_R)*8;
        *color=(*color&~(255u<<shift))|((DWORD)value<<shift);mbFromRGB(*color);
        if(!*mbInteger(s,m))*mbInteger(s,m)=255;
    }
}
static BOOL mbCommitInput(MarkStyle *s){
    if(mbp.focus==MBP_HEX&&mbIsColor(mbp.menu)){
        int n=lstrlenW(mbp.input);COLORREF color;
        if(!n)return TRUE;
        if(n==8){
            if(!iswxdigit(mbp.input[6])||!iswxdigit(mbp.input[7]))return FALSE;
            int alpha=(int)wcstol(mbp.input+6,NULL,16);
            WCHAR rgb[7];StringCchCopyNW(rgb,7,mbp.input,6);
            if(!cdParse(rgb,&color))return FALSE;
            *mbInteger(s,mbp.menu)=alpha;
        }else{
            if(!cdParse(mbp.input,&color))return FALSE;
            if(!*mbInteger(s,mbp.menu))*mbInteger(s,mbp.menu)=255;
        }
        *mbColor(s,mbp.menu)=color;mbFromRGB(color);
    }else if(mbp.focus==MBP_VALUE&&mbIsNumber(mbp.menu)&&mbp.input[0]){
        int v=(int)wcstol(mbp.input,NULL,10);
        *mbInteger(s,mbp.menu)=mbClamp(v,mbMinimum(mbp.menu),mbMaximum(mbp.menu));
    }
    return TRUE;
}
static BOOL mbPasteHex(HWND w){
    // Reading is limited to a user-initiated paste in the open color field.
    if(!w||testing||!OpenClipboard(w))return FALSE;
    HANDLE h=GetClipboardData(CF_UNICODETEXT);
    LPCWSTR str=h?GlobalLock(h):NULL;
    if(str){
        size_t cap=GlobalSize(h)/sizeof(WCHAR),pos=0;int n=0;
        if(pos<cap&&str[pos]==L'#')pos++;
        WCHAR digits[9]={0};
        while(pos<cap&&n<8&&iswxdigit(str[pos]))digits[n++]=towupper(str[pos++]);
        if((n==8||n==6||n==3)&&pos<cap&&!str[pos]){
            mbp.focus=MBP_HEX;StringCchCopyW(mbp.input,ARRAYSIZE(mbp.input),digits);
        }
        GlobalUnlock(h);
    }
    CloseClipboard();return TRUE;
}
static BOOL markBarKey(HWND w,UINT msg,WPARAM key,MarkStyle *s){
    if(!mbp.menu||!s)return FALSE;
    int m=mbp.menu;
    if(msg==WM_KEYDOWN){
        mbClearHelp(w);
        if(key=='V'&&mbIsColor(m)&&GetKeyState(VK_CONTROL)<0){
            mbPasteHex(w);mbCommitInput(s);mbRefresh(w);return TRUE;
        }
        if(key==VK_ESCAPE){
            if(mbp.sampler){mbp.sampler=FALSE;mbRefresh(w);}
            else mbClose(w);
            return TRUE;
        }
        if(key==VK_RETURN){
            if(m==MBP_FACE&&mbp.total)StringCchCopyW(s->font,LF_FACESIZE,mbp.faces[mbp.focus]);
            else if(!mbCommitInput(s))return TRUE;
            mbClose(w);return TRUE;
        }
        int step=(key==VK_UP||key==VK_RIGHT)-(key==VK_DOWN||key==VK_LEFT);
        if(m==MBP_FACE){
            if(key==VK_UP||key==VK_DOWN)mbChooseFace(mbp.focus-step);
            else if(key==VK_PRIOR||key==VK_NEXT)mbChooseFace(mbp.focus+(key==VK_PRIOR?-MBP_ROWS:MBP_ROWS));
            else if(key==VK_HOME||key==VK_END)mbChooseFace(key==VK_HOME?0:mbp.total-1);
        }else if(mbIsNumber(m)&&step){mbAdjust(s,m,step);mbp.focus=0;mbp.input[0]=0;}
        else if(mbIsColor(m)&&step)mbAdjust(s,m,step);
        mbRefresh(w);return TRUE;
    }
    if(msg!=WM_CHAR)return FALSE;
    int n=lstrlenW(mbp.input);
    if(key==VK_BACK&&n)mbp.input[--n]=0;
    else if(key>=32&&key<65536){
        if(mbIsColor(m)&&iswxdigit((WCHAR)key)&&n<8){
            mbp.focus=MBP_HEX;mbp.input[n++]=towupper((WCHAR)key);
        }else if(mbIsNumber(m)&&key>='0'&&key<='9'&&n<3){
            mbp.focus=MBP_VALUE;mbp.input[n++]=(WCHAR)key;
        }else if(m==MBP_FACE&&n<LF_FACESIZE-1)mbp.input[n++]=(WCHAR)key;
        mbp.input[n]=0;
    }
    if(mbp.focus==MBP_HEX&&(n==3||n==6||n==8)){
        mbCommitInput(s);
    }
    if(m==MBP_FACE&&n>0)for(int i=0;i<mbp.total;i++){
        if(lstrlenW(mbp.faces[i])<n)continue;
        if(CompareStringOrdinal(mbp.input,n,mbp.faces[i],n,TRUE)==CSTR_EQUAL){mbChooseFace(i);break;}
    }
    mbRefresh(w);return TRUE;
}
static void mbActivate(HWND w,int id,MarkStyle *s){
    int menu=mbp.menu;
    if(id>0&&id<MBP_LAST){
        if(id==MBP_BOLD){s->bold=!s->bold;mbClose(w);}
        else if(id==menu)mbClose(w);
        else mbOpen(w,id,s);
        return;
    }
    if(!menu)return;
    if(id==MBP_HEX||id==MBP_VALUE){
        mbp.focus=id;mbp.input[0]=0;return;
    }
    if(menu!=MBP_FACE){mbp.focus=0;mbp.input[0]=0;}
    if(id==MBP_LESS||id==MBP_MORE)mbAdjust(s,menu,id==MBP_LESS?-1:1);
    else if(id==MBP_PREV||id==MBP_NEXT)mbScroll(id==MBP_PREV?-MBP_ROWS:MBP_ROWS);
    else if(id>=MBP_SPECTRUM&&id<=MBP_CHANNELS){
        mbp.tab=id;mbOpen(w,menu,s);
    }else if(id==MBP_SAMPLE)mbp.sampler=TRUE;
    else if(id==MBP_CLEAR){*mbInteger(s,menu)=0;mbClose(w);}
    else if(id>=MBP_ITEM){
        int j=id-MBP_ITEM;
        if(menu==MBP_FACE){
            if(j+mbp.scroll>=mbp.total)return;
            StringCchCopyW(s->font,LF_FACESIZE,mbp.faces[j+mbp.scroll]);
        }else if(menu==MBP_DASH)s->dash=j;
        else if(menu==MBP_SYMBOL&&mbp.tool==16)s->pointer=j;
        else if(menu==MBP_SYMBOL)StringCchCopyW(s->emoji,ARRAYSIZE(s->emoji),mbSymbols[j]);
        else if(mbIsColor(menu)){
            *mbColor(s,menu)=mbSwatch(j);
            if(!*mbInteger(s,menu))*mbInteger(s,menu)=255;
        }
        mbClose(w);
    }
}
static POINT viewPoint(POINT p);
static BOOL markBarMouse(HWND w,UINT msg,POINT p,int wheel,MarkStyle *s){
    if(!s||IsRectEmpty(&mbp.box))return FALSE;
    if(msg==WM_RBUTTONDOWN&&mbp.menu){mbClose(w);return TRUE;}
    if(msg==WM_LBUTTONUP&&mbp.pressed){
        if(mbp.drag){
            mbDragTo(p,s);
            if(mbp.drag==MBP_SLIDER)sliderRelease(SL_MARK,FALSE);
            mbRefresh(w);
        }
        mbp.pressed=FALSE;mbp.drag=0;if(lb.raised)mbRefresh(w);return TRUE;
    }
    if(mbp.sampler){
        if(msg==WM_LBUTTONDOWN){
            mbp.pressed=TRUE;
            p=viewPoint(p);
            if(shot.bgra&&shot.ctl&&p.x>=0&&p.y>=0&&p.x<shot.ctl->width&&p.y<shot.ctl->height){
                DWORD value=((const DWORD*)shot.bgra)[(size_t)p.y*shot.ctl->width+p.x];
                *mbColor(s,mbp.menu)=RGB(value>>16,value>>8,value);
                if(!*mbInteger(s,mbp.menu))*mbInteger(s,mbp.menu)=255;
            }
            mbClose(w);
        }
        return TRUE;
    }
    int hit=mbHit(p);
    if(hit&&lb.hover)hoverBar(w,0);
    if(msg==WM_MOUSEMOVE){
        if(mbp.drag){mbDragTo(p,s);mbRefresh(w);return TRUE;}
        if(mbp.hover!=hit){
            mbClearHelp(w);mbp.hover=hit;mbRefresh(w);
            if(w&&hit&&!mbp.pressed&&SetTimer(w,MBP_TOOLTIP,350,mbTipReady))mbp.timerWindow=w;
        }
        return hit||mbp.pressed;
    }
    if(msg==WM_MOUSEWHEEL){
        mbClearHelp(w);
        int step=wheel>0?1:wheel<0?-1:0;
        if(mbp.menu==MBP_FACE)mbScroll(-3*step);
        else if(mbIsNumber(mbp.menu)){
            step=sliderNotches(SL_MARK,wheel);
            if(step){mbp.focus=0;mbp.input[0]=0;mbAdjust(s,mbp.menu,step);}
        }
        else if(mbIsNumber(hit))mbAdjust(s,hit,step);
        else if(mbIsColor(mbp.menu))mbAdjust(s,mbp.menu,step*8);
        else if(!mbp.menu&&!hit)return FALSE;
        mbRefresh(w);return TRUE;
    }
    if(msg==WM_LBUTTONDOWN){
        mbClearHelp(w);
        if(!hit){
            if(!mbp.menu)return FALSE;
            mbClose(w);
            // Single click to switch to a different tool in the main strip.
            if(barHit(p))return FALSE;
            mbp.pressed=TRUE;return TRUE;
        }
        mbp.pressed=TRUE;
        if(hit==MBP_SLIDER||(hit>=MBP_SV&&hit<=MBP_A)){
            mbp.focus=0;mbp.input[0]=0;
            mbp.drag=hit;mbDragTo(p,s);
        }else mbActivate(w,hit,s);
        mbRefresh(w);return TRUE;
    }
    return hit!=0;
}
