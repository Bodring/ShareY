#pragma once
// All coordinates are physical pixels relative to the frozen frame.
static HFONT mbFont(int height,LPCWSTR face,int weight){
    return CreateFontW(-max(8,mbPx(height)),0,0,0,weight,0,0,0,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
}
static void mbLine(HDC dc,RECT r,LPCWSTR text,HFONT f,COLORREF fg,UINT align,int baseline){
    HGDIOBJ prior=SelectObject(dc,f);SetTextColor(dc,fg);
    captionDraw(dc,r,text,align,baseline);
    SelectObject(dc,prior);
}
static void mbStr(HDC dc,RECT r,LPCWSTR text,HFONT f,COLORREF fg,UINT align){
    mbLine(dc,r,text,f,fg,align,0);
}
static int mbDigitBaseline(HDC dc,RECT r){
    if(!mbp.digitMid&&mbp.body){
        HGDIOBJ prior=SelectObject(dc,mbp.body);
        mbp.digitMid=captionMid(dc,L'0');
        SelectObject(dc,prior);
    }
    return mbp.digitMid>0?(r.bottom-r.top+mbp.digitMid)/2:0;
}
static void mbTextAt(HDC dc,int x,int y,int width,int height,LPCWSTR label,COLORREF color,UINT align){
    int l=mbp.pop.left,t=mbp.pop.top;
    RECT r={l+mbPx(x),t+mbPx(y),l+mbPx(x+width),t+mbPx(y+height)};
    mbStr(dc,r,label,mbp.body,color,align);
}
static void mbPill(HDC dc,RECT r,COLORREF fill,COLORREF edge){
    barBox(dc,r,barControlRadius(mbp.scale,(r.bottom-r.top)/2),fill,edge);
}
static void mbMark(HDC dc,COLORREF c,int x,int y,int width,int height){
    SetDCBrushColor(dc,c);aaBar(dc,x,y,width,height);
}
static void mbChecker(HDC dc,RECT r,int alpha,COLORREF ink){
    int size=max(2,mbPx(4));
    COLORREF light=mix(RGB(230,230,230),ink,MulDiv(alpha,100,255));
    COLORREF dark=mix(RGB(155,155,155),ink,MulDiv(alpha,100,255));
    mbMark(dc,light,r.left,r.top,r.right-r.left,r.bottom-r.top);
    if(alpha==255)return;
    for(int y=r.top,j=0;y<r.bottom;y+=size,j++)
        for(int x=r.left+(j&1)*size;x<r.right;x+=size*2)
            mbMark(dc,dark,x,y,min(size,r.right-x),min(size,r.bottom-y));
}
static void mbDash(HDC dc,RECT r,int dash,COLORREF ink){
    int w=mbPx(dash==2?3:dash==1?10:180),gap=mbPx(4),thick=max(1,mbPx(2));
    for(int x=r.left;x<r.right;x+=w+gap)
        mbMark(dc,ink,x,(r.top+r.bottom-thick)/2,min(w,r.right-x),thick);
}
static void mbThumb(HDC dc,int x,int y,COLORREF color){
    int radius=max(4,mbPx(6));
    smoothRing(dc,x,y,radius,1,RGB(24,24,24));
    smoothRing(dc,x,y,radius-1,max(1,mbPx(2)),RGB(254,254,254));
    smoothRing(dc,x,y,radius-1-max(1,mbPx(2)),radius,color);
}
static void mbSpectrum(HDC dc,COLORREF rgb){
    enum {W=220,H=151};
    RECT r=mbp.key[MBP_SV];
    if(!mbp.plane){mbp.plane=malloc(W*H*sizeof(DWORD));mbp.cachedHue=-1;}
    if(mbp.plane){
        if(mbp.cachedHue!=mbp.hue){
            DWORD *pixel=mbp.plane;
            COLORREF base=cdHSV(mbp.hue,1,1);
            for(int y=0;y<H;y++){
                double v=(double)(H-1-y)/(H-1);
                for(int x=0;x<W;x++){
                    double f=x*v/(W-1),white=v*255+.5;
                    *pixel++=((DWORD)(white-f*(255-GetRValue(base)))<<16)|
                        ((DWORD)(white-f*(255-GetGValue(base)))<<8)|(DWORD)(white-f*(255-GetBValue(base)));
                }
            }
            mbp.cachedHue=mbp.hue;
        }
        BITMAPINFO info={0};info.bmiHeader=(BITMAPINFOHEADER){
            .biSize=sizeof(BITMAPINFOHEADER),.biWidth=W,.biHeight=-H,.biPlanes=1,.biBitCount=32};
        StretchDIBits(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,0,0,W,H,mbp.plane,&info,DIB_RGB_COLORS,SRCCOPY);
    }
    mbThumb(dc,r.left+(int)(mbp.sat*(r.right-r.left-1)),r.top+(int)((1-mbp.val)*(r.bottom-r.top-1)),rgb);
    r=mbp.key[MBP_HUE];
    for(int i=0;i<r.bottom-r.top;i++)
        mbMark(dc,cdHSV(i*359./(r.bottom-r.top-1),1,1),r.left,r.top+i,r.right-r.left,1);
    mbThumb(dc,(r.left+r.right)/2,r.top+(int)(mbp.hue*(r.bottom-r.top-1)/359.),cdHSV(mbp.hue,1,1));
}
static void mbChannel(HDC dc,int key,COLORREF color,int alpha){
    RECT r=mbp.key[key];
    int shift=(key-MBP_R)*8,channel=key==MBP_A?alpha:(color>>shift)&255;
    WCHAR value[16];
    StringCchPrintfW(value,16,L"%c   %d",L"RGBA"[key-MBP_R],channel);
    mbLine(dc,(RECT){mbp.pop.left+mbPx(12),r.top,r.left-mbPx(4),r.bottom},value,mbp.body,shot.ink,DT_LEFT,mbDigitBaseline(dc,r));
    int x=r.left+mbPx(5),y=(r.top+r.bottom)/2,width=r.right-x-mbPx(5),h=max(2,mbPx(6));
    for(int i=0;i<width;i++){
        DWORD v=MulDiv(i,255,width-1);
        if(key==MBP_A){
            int weight=MulDiv(i,100,width-1);
            COLORREF light=mix(RGB(235,235,235),color,weight),dark=mix(RGB(130,130,130),color,weight);
            BOOL odd=(i/h)&1;
            mbMark(dc,odd?dark:light,x+i,y-h,1,h);
            mbMark(dc,odd?light:dark,x+i,y,1,h);
        }else mbMark(dc,(color&~(255u<<shift))|(v<<shift),x+i,y-h,1,h*2);
    }
    mbThumb(dc,x+MulDiv(channel,width-1,255),y,color);
}
static void mbDrawColors(HDC dc,MarkStyle *s,COLORREF bg,COLORREF fg,COLORREF accent){
    int c=mbp.menu,alpha=*mbInteger(s,c);
    COLORREF rgb=*mbColor(s,c),muted=mix(bg,fg,75),edge=mix(bg,fg,20);
    LPCWSTR words[]={mbLabel(MBP_SPECTRUM),mbLabel(MBP_PALETTE),mbLabel(MBP_CHANNELS)};
    RECT tab=mbp.key[MBP_SPECTRUM];
    HGDIOBJ old=SelectObject(dc,mbp.body);
    int baseline=captionGroup(dc,tab.bottom-tab.top,words,3);
    SelectObject(dc,old);
    for(int i=MBP_SPECTRUM;i<=MBP_CHANNELS;i++){
        RECT r=mbp.key[i];
        if(i==mbp.hover)mbPill(dc,r,mix(bg,fg,8),mix(bg,fg,8));
        mbLine(dc,r,mbLabel(i),mbp.body,i==mbp.tab?fg:muted,DT_CENTER,baseline);
        if(i==mbp.tab)mbMark(dc,accent,r.left+mbPx(3),r.bottom,r.right-r.left-mbPx(6),max(1,mbPx(2)));
    }
    if(mbp.tab==MBP_PALETTE){
        for(int j=0;j<42;j++){
            RECT r=mbp.key[MBP_ITEM+j];
            COLORREF color=mbSwatch(j);
            int rad=min(lb.radius,mbPx(6));
            barBox(dc,r,rad,color,color);
            if(rgb==color||mbp.hover==MBP_ITEM+j){
                COLORREF contrast=cdInk(color);
                InflateRect(&r,-1,-1);
                // Selection is state information even in borderless themes.
                smoothBoxStep(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,max(0,rad-1),color,contrast,barPixelStep());
                if(rgb==color){
                    InflateRect(&r,-1,-1);
                    smoothBoxStep(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,max(0,rad-2),color,contrast,barPixelStep());
                }
            }
        }
    }else if(mbp.tab==MBP_CHANNELS){
        for(int k=MBP_R;k<=MBP_B;k++)mbChannel(dc,k,rgb,alpha);
    }else mbSpectrum(dc,rgb);
    mbChannel(dc,MBP_A,rgb,alpha);
    for(int i=MBP_HEX;i<=MBP_SAMPLE;i++){
        BOOL active=i==mbp.hover||(i==MBP_SAMPLE&&mbp.sampler)||(i==MBP_HEX&&mbp.focus==i);
        if(i==MBP_HEX)mbPill(dc,mbp.key[i],mix(bg,fg,active?10:4),active?accent:edge);
        else barButton(dc,mbp.key[i],barControlRadius(mbp.scale,mbPx(12)),mix(bg,fg,active?10:4),active?accent:edge,mbp.pressed&&mbp.hover==i);
    }
    WCHAR code[16];
    if(mbp.focus==MBP_HEX)StringCchPrintfW(code,16,L"#%s|",mbp.input);
    else StringCchPrintfW(code,16,L"#%02X%02X%02X%02X",GetRValue(rgb),GetGValue(rgb),GetBValue(rgb),alpha);
    mbStr(dc,mbp.key[MBP_HEX],code,mbp.body,fg,DT_CENTER);
    mbStr(dc,mbp.key[MBP_CLEAR],mbLabel(MBP_LAST),mbp.body,fg,DT_CENTER);
    RECT sample=mbp.key[MBP_SAMPLE];
    int n=mbPx(16),x=(sample.left+sample.right-n)/2,y=(sample.top+sample.bottom-n)/2;
    int idx=roleIndex(L"sharey/eyedropper");
    if(idx<0||(!packBlit(dc,idx,ip.editor,x,y,n,fg,255)&&!packBlit(dc,idx,1,x,y,n,fg,255)))
        mbStr(dc,sample,L"⊕",mbp.symbol,fg,DT_CENTER);
    RECT strip={mbp.pop.left+mbPx(14),mbp.pop.top+mbPx(275),mbp.pop.right-mbPx(14),mbp.pop.top+mbPx(282)};
    mbChecker(dc,strip,alpha,rgb);
}
static void mbValueLabel(WCHAR text[32],int key,int number,BOOL raw){
    if(raw){StringCchPrintfW(text,32,L"%d",number);return;}
    if(key==MBP_STRENGTH&&mbp.tool==21)
        StringCchPrintfW(text,32,L"%d.%d×",1+number/10,number%10);
    else if(key==MBP_STRENGTH&&mbp.tool==22)
        StringCchPrintfW(text,32,L"%d%%",number*2);
    else if(key==MBP_OPACITY)
        StringCchPrintfW(text,32,L"%d%%",MulDiv(number,100,255));
    else StringCchPrintfW(text,32,key==MBP_RADIUS?L"◜ %d":L"%d px",number);
}
static void mbPointer(HDC dc,RECT b,int index,COLORREF ink){
    if(!index){mbStr(dc,b,L"↖",mbp.symbol,ink,DT_CENTER);return;}
    int side=mbPx(22);
    DrawIconEx(dc,(b.left+b.right-side)/2,(b.top+b.bottom-side)/2,markPointer(index),side,side,0,NULL,DI_NORMAL);
}
static void mbNumeric(HDC dc,MarkStyle *s,COLORREF bg,COLORREF ink,COLORREF accent){
    int m=mbp.menu,v=*mbInteger(s,m),lo=mbMinimum(m),hi=mbMaximum(m);
    mbTextAt(dc,12,7,133,24,m==MBP_STRENGTH?barLabel(mbp.tool):mbLabel(m),ink,DT_LEFT);
    for(int i=MBP_LESS;i<=MBP_VALUE;i++){
        BOOL hot=i==mbp.hover||i==mbp.focus;
        if(i==MBP_VALUE)mbPill(dc,mbp.key[i],mix(bg,ink,hot?10:4),hot?accent:mix(bg,ink,17));
        else barButton(dc,mbp.key[i],barControlRadius(mbp.scale,mbPx(12)),mix(bg,ink,hot?10:4),hot?accent:mix(bg,ink,17),mbp.pressed&&mbp.hover==i);
    }
    WCHAR txt[32];mbValueLabel(txt,m,v,TRUE);
    if(mbp.focus==MBP_VALUE)StringCchPrintfW(txt,32,L"%s|",mbp.input);
    mbLine(dc,mbp.key[MBP_VALUE],txt,mbp.body,ink,DT_CENTER,mbDigitBaseline(dc,mbp.key[MBP_VALUE]));
    mbStr(dc,mbp.key[MBP_LESS],L"−",mbp.body,ink,DT_CENTER);
    mbStr(dc,mbp.key[MBP_MORE],L"+",mbp.body,ink,DT_CENTER);
    RECT r=mbp.key[MBP_SLIDER];
    captureSlider(dc,r.left+mbPx(5),r.right-mbPx(5)-1,(r.bottom+r.top)/2,mbp.scale,
        mbClamp(v,lo,hi)-lo,hi-lo,bg,ink,accent,mbp.hover==MBP_SLIDER,SL_MARK);
    StringCchPrintfW(txt,32,L"%d – %d     ·     ←   →",lo,hi);
    mbTextAt(dc,10,66,202,22,txt,mix(bg,ink,70),DT_CENTER);
}
static void mbChoices(HDC dc,MarkStyle *s,COLORREF bg,COLORREF ink,COLORREF accent){
    int menu=mbp.menu;
    if(menu==MBP_FACE){
        mbTextAt(dc,13,7,159,24,mbp.input[0]?mbp.input:mbLabel(menu),ink,DT_LEFT);
        for(int i=MBP_PREV;i<=MBP_NEXT;i++){
            if(lb.raised||mbp.hover==i)barButton(dc,mbp.key[i],barControlRadius(mbp.scale,mbPx(12)),mix(bg,ink,mbp.hover==i?8:4),mix(bg,ink,8),mbp.pressed&&mbp.hover==i);
            mbStr(dc,mbp.key[i],i==MBP_PREV?L"↑":L"↓",mbp.body,ink,DT_CENTER);
        }
        if(mbp.total>MBP_ROWS){
            int height=mbPx(203),h=max(mbPx(12),height*MBP_ROWS/mbp.total);
            int y=mbPx(36)+MulDiv(mbp.scroll,height-h,mbp.total-MBP_ROWS);
            mbMark(dc,mix(bg,ink,35),mbp.pop.right-mbPx(6),mbp.pop.top+y,max(1,mbPx(2)),h);
        }
    }
    for(int i=0;i<42;i++){
        RECT r=mbp.key[MBP_ITEM+i];if(IsRectEmpty(&r))break;
        if(menu==MBP_FACE&&i+mbp.scroll>=mbp.total)break;
        BOOL active=menu==MBP_DASH?s->dash==i:menu==MBP_SYMBOL?(mbp.tool==16?s->pointer==i:!lstrcmpW(s->emoji,mbSymbols[i])):i+mbp.scroll==mbp.focus;
        BOOL hot=mbp.hover==MBP_ITEM+i;
        if(active||hot)barButton(dc,r,barControlRadius(mbp.scale,mbPx(12)),mix(bg,active?accent:ink,active?19:10),active?accent:mix(bg,ink,10),hot&&mbp.pressed);
        if(menu==MBP_DASH){InflateRect(&r,-mbPx(11),0);mbDash(dc,r,i,ink);}
        else if(menu==MBP_SYMBOL&&mbp.tool==16)mbPointer(dc,r,i,ink);
        else if(menu==MBP_SYMBOL)mbStr(dc,r,mbSymbols[i],mbp.symbol,ink,DT_CENTER);
        else{
            LPCWSTR face=mbp.faces[mbp.scroll+i];
            HFONT sample=mbFont(14,face,FW_NORMAL);
            r.left+=mbPx(7);r.right-=mbPx(5);
            // Some handwriting faces have taller line boxes than their
            // nominal size, especially at the minimum eight-pixel size.
            if(sample){
                HGDIOBJ prior=SelectObject(dc,sample);
                SIZE size={0};GetTextExtentPoint32W(dc,face,lstrlenW(face),&size);
                SelectObject(dc,prior);
                if(size.cy>r.bottom-r.top||size.cx>r.right-r.left){
                    DeleteObject(sample);sample=NULL;
                }
            }
            mbStr(dc,r,face,sample?sample:mbp.body,ink,DT_LEFT);
            if(sample)DeleteObject(sample);
        }
    }
}
static void markBarPaint(HDC dc,RECT clip,const MarkStyle *style){
    RECT hit;
    if(!style||IsRectEmpty(&mbp.box)||(!IntersectRect(&hit,&clip,&mbp.box)&&
        !IntersectRect(&hit,&clip,&mbp.pop)&&!IntersectRect(&hit,&clip,&mbp.tip)))return;
    MarkStyle local=*style;
    if(!mbp.body)mbp.body=captureFont(mbPx(13),CAP_POPUP);
    if(!mbp.bold)mbp.bold=headingFontPx(&cfg,max(8,mbPx(14)));
    if(!mbp.symbol)mbp.symbol=mbFont(19,L"Segoe UI Emoji",FW_NORMAL);
    int saved=SaveDC(dc);SetBkMode(dc,TRANSPARENT);
    COLORREF bg=capturePaper(),fg=shot.ink;
    if(abs(cdLum(fg)-cdLum(bg))<80)fg=cdInk(bg);
    COLORREF edge=captureEdge(bg),accent=abs(cdLum(shot.accent)-cdLum(bg))<45?fg:shot.accent;
    int radius=barSurfaceRadius(mbp.scale,mbPx(14));
    if(RectVisible(dc,&mbp.box)){
        barBox(dc,mbp.box,radius,bg,edge);
        for(int c=1;c<MBP_LAST;c++){
            RECT k=mbp.key[c];if(IsRectEmpty(&k))continue;
            BOOL selected=mbp.menu==c||(c==MBP_BOLD&&style->bold),hot=mbp.hover==c;
            COLORREF fill=mix(bg,selected?accent:fg,selected?22:hot?14:5);
            barButton(dc,k,min(lb.radius,(k.bottom-k.top)/2),fill,selected?accent:hot?mix(bg,fg,25):fill,hot&&mbp.pressed);
            if(c==MBP_BOLD){mbStr(dc,k,L"B",mbp.bold,fg,DT_CENTER);continue;}
            RECT a=k;a.right-=mbPx(12);a.left+=mbPx(4);
            if(mbIsColor(c)){
                int side=mbPx(17),x=(a.left+a.right-side)/2,y=(a.top+a.bottom-side)/2;
                COLORREF color=*mbColor(&local,c);int alpha=*mbInteger(&local,c);
                RECT tile={x,y,x+side,y+side};
                mbChecker(dc,tile,alpha,color);
                COLORREF contrast=cdInk(mix(RGB(192,192,192),color,MulDiv(alpha,100,255)));
                if(c==MBP_STROKE&&mbIsText())mbStr(dc,tile,L"A",mbp.bold,contrast,DT_CENTER);
                else if(c==MBP_OUTLINE||(c==MBP_STROKE&&mbp.tool!=17)){
                    InflateRect(&tile,-max(1,mbPx(3)),-max(1,mbPx(3)));
                    barBox(dc,tile,0,fill,contrast);
                }
            }else if(c==MBP_SYMBOL&&mbp.tool==16)mbPointer(dc,a,style->pointer,fg);
            else if(c==MBP_SYMBOL)mbStr(dc,a,style->emoji,mbp.symbol,fg,DT_CENTER);
            else if(c==MBP_DASH){InflateRect(&a,-mbPx(4),0);mbDash(dc,a,style->dash,fg);}
            else if(c==MBP_FACE)mbStr(dc,a,style->font,mbp.body,fg,DT_CENTER);
            else{
                WCHAR txt[32];mbValueLabel(txt,c,*mbInteger(&local,c),FALSE);
                mbStr(dc,a,txt,mbp.body,fg,DT_CENTER);
            }
            int x=k.right-mbPx(8),y=(k.top+k.bottom)/2;
            int d=max(2,mbPx(3));
            for(int t=0;t<d;t++)mbMark(dc,mix(bg,fg,75),x-d+t,y-d/2+t,(d-t)*2,1);
        }
    }
    if(mbp.menu&&RectVisible(dc,&mbp.pop)){
        barBox(dc,mbp.pop,radius,bg,edge);
        if(mbIsColor(mbp.menu))mbDrawColors(dc,&local,bg,fg,accent);
        else if(mbIsNumber(mbp.menu))mbNumeric(dc,&local,bg,fg,accent);
        else mbChoices(dc,&local,bg,fg,accent);
    }
    // The launch strip normally paints first. Keep its tooltip above the
    // properties strip if the two overlap at the current UI scale.
    if(!IsRectEmpty(&lb.tip)&&lb.font&&RectVisible(dc,&lb.tip)&&
       (IntersectRect(&hit,&lb.tip,&mbp.box)||IntersectRect(&hit,&lb.tip,&mbp.pop))){
        paintToolTip(dc,bg,edge);
    }
    if(!IsRectEmpty(&mbp.tip)&&RectVisible(dc,&mbp.tip)){
        barBox(dc,mbp.tip,radius,bg,edge);
        mbStr(dc,mbp.tip,mbp.help,mbp.body,fg,DT_CENTER);
    }
    RestoreDC(dc,saved);
}
