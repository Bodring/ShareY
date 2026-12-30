#pragma once
// Use a small synthetic swatch. No capture pixels, image resources or timers.
static int examplePx(int n){
    // Keep a complete word readable even when the toolbar wraps at high DPI.
    int scale=min(lb.tipScale,MulDiv(lb.work.right-lb.work.left,100,155));
    return MulDiv(n,scale,100);
}
static void sampleRect(HDC d,int x,int y,int w,int h,COLORREF color){
    RECT r={x,y,x+w,y+h};SetDCBrushColor(d,color);
    FillRect(d,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
static void toolExample(HDC d,int tool,RECT r,COLORREF bg,COLORREF ink){
    int h=r.bottom-r.top,half=(r.right-r.left)/2,g=max(1,h/16),side=half-3*g;
    COLORREF paper=mix(bg,ink,10),line=mix(paper,ink,75);
    COLORREF accent=shot.accent;
    for(int pass=0;pass<2;pass++){
        int x=r.left+pass*(half+3*g),y=r.top;
        sampleRect(d,x,y,side,h,paper);
        if(tool==21){
            HFONT old=SelectObject(d,pass&&lb.zoomFont?lb.zoomFont:lb.font);
            RECT text={x,y,x+side,y+h};SetTextColor(d,ink);
            DrawTextW(d,L"Aa",-1,&text,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            SelectObject(d,old);continue;
        }
        int w=side*3/4,left=x+(side-w)/2;
        for(int j=-1;j<=1;j++){
            int top=y+h/2+j*h/4-g;
            if(pass&&tool==18&&!j)continue;
            if(pass&&tool==20&&!j){
                for(int k=0;k<12;k++)for(int v=0;v<2;v++)
                    sampleRect(d,left+k*w/12,top+(v-1)*2*g+g,(k+1)*w/12-k*w/12,2*g,mix(paper,line,15+(k*31+v*41)%80));
                continue;
            }
            if(pass&&tool==19&&!j){
                for(int k=-3;k<=3;k++)sampleRect(d,left,top+g+k*g,w,g,mix(paper,line,50-abs(k)*15));
                continue;
            }
            if(pass&&tool==17&&!j)sampleRect(d,left-2*g,top-2*g,w+4*g,6*g,mix(paper,accent,64));
            if(pass&&tool==22&&j)sampleRect(d,x,top-3*g,side,8*g,mix(paper,RGB(0,0,0),53));
            int height=2*g;
            COLORREF mark=pass&&tool==22&&j?mix(line,RGB(0,0,0),53):line;
            sampleRect(d,left,top,w/3,height,pass&&tool==14&&!j?accent:mark);
            sampleRect(d,left+w*2/5,top,w*(j==1?3:5)/10,height,mark);
            if(tool==14&&j==-1)sampleRect(d,left,top,w/3,height,accent);
        }
    }
    int m=r.left+half,mid=r.top+h/2;
    int arrow=2*g;
    for(int k=-arrow;k<=arrow;k++)sampleRect(d,m+g-abs(k),mid+k,max(1,g*2/3),1,ink);
}
static void barTip(HWND w){
    KillTimer(w,BAR_TOOLTIP);
    if(!lb.visible||!barLabel(lb.hover)[0]||lb.press)return;
    if(!lb.font)lb.font=appFontPx(examplePx(13),FW_NORMAL,appFaces[cfg.v[FACE_OPT]]);
    if(!lb.font)return;
    HDC dc=GetDC(w);if(!dc)return;
    HFONT prev=SelectObject(dc,lb.font);
    int i=lb.hover,g=examplePx(8),space=lb.work.right-lb.work.left;
    RECT stack=barStack();
    int below=lb.work.bottom-stack.bottom-lb.gap,above=stack.top-lb.work.top-lb.gap;
    BOOL tool=i>0&&i<=LB_TOOLS&&shot.decision;
    LPCWSTR key=tool?toolKey(i):i==LB_UNDO?L"Ctrl + Z":i==LB_REDO?L"Ctrl + Y":
        i==LB_OK?L"Enter":i==LB_CANCEL?L"Esc":L"";
    StringCchPrintfW(lb.heading,ARRAYSIZE(lb.heading),L"%s%s%s",barLabel(i),*key?L"    ·    ":L"",key);
    SIZE size={0};GetTextExtentPoint32W(dc,lb.heading,lstrlenW(lb.heading),&size);
    if(size.cx+2*g>space&&*key){
        StringCchPrintfW(lb.heading,ARRAYSIZE(lb.heading),L"%s · %s",barLabel(i),key);
        GetTextExtentPoint32W(dc,lb.heading,lstrlenW(lb.heading),&size);
    }
    lb.lineHeight=size.cy;
    if(size.cx+2*g>space){
        RECT title={0,0,space-2*g,0};
        DrawTextW(dc,lb.heading,-1,&title,DT_NOPREFIX|DT_WORDBREAK|DT_CALCRECT);
        lb.lineHeight=title.bottom;
    }
    int width=min(space,size.cx+2*g),height=lb.lineHeight+2*g;
    lb.detail=NULL;lb.swatch=FALSE;
    if(tool&&!cfg.hideTips&&space>=examplePx(180)){
        LPCWSTR text=discovery(i);RECT desktop=frameDesktop();
        if(i==1&&!shot.down&&!renderSource&&!IsRectEmpty(&lastRegion)&&EqualRect(&lastDesktop,&desktop))text=discovery(GUIDE_REPEAT);
        RECT row={0,0,min(space-2*g,examplePx(290)),0};
        DrawTextW(dc,text,-1,&row,DT_NOPREFIX|DT_WORDBREAK|DT_CALCRECT);
        if(row.right<=space-2*g&&height+row.bottom+g/2<=max(above,below)){
            lb.detail=text;width=max(width,row.right+2*g);height+=row.bottom+g/2;
            if((i==14||i>=17)&&height+6*g<=max(above,below)){
                width=max(width,examplePx(180));height+=6*g;lb.swatch=TRUE;
                if(i==21&&!lb.zoomFont)lb.zoomFont=headingFontPx(&cfg,examplePx(26));
            }
        }
    }
    SelectObject(dc,prev);ReleaseDC(w,dc);
    // A wrapped title can still fit beside a centred toolbar if the
    // top and bottom padding are reduced. Keep the whole line box.
    if(height>max(above,below)){
        if(max(above,below)<lb.lineHeight+2)return;
        height=max(above,below);
    }
    RECT k=lb.key[i];int x=max(lb.work.left,min(lb.work.right-width,(k.left+k.right-width)/2));
    int y=height<=below?stack.bottom+lb.gap:stack.top-height-lb.gap;
    lb.tip=(RECT){x,y,x+width,y+height};barRedraw(w,lb.tip);
}
static void paintToolTip(HDC d,COLORREF bg,COLORREF edge){
    int saved=SaveDC(d);if(!saved)return;
    int g=examplePx(8);
    barBox(d,lb.tip,min(lb.radius,g),bg,edge);
    SelectObject(d,lb.font);SetBkMode(d,TRANSPARENT);SetTextColor(d,shot.ink);
    int pad=lb.detail?g:(lb.tip.bottom-lb.tip.top-lb.lineHeight)/2;
    RECT title=lb.tip;InflateRect(&title,-g,-pad);title.bottom=title.top+lb.lineHeight;
    DrawTextW(d,lb.heading,-1,&title,DT_WORDBREAK|DT_NOPREFIX|(lb.detail?DT_LEFT:DT_CENTER));
    if(lb.detail){
        RECT body={title.left,title.bottom+g/2,title.right,lb.tip.bottom-g};
        if(lb.swatch){
            RECT swatch={body.left,body.bottom-5*g,body.right,body.bottom};
            toolExample(d,lb.hover,swatch,bg,shot.ink);body.bottom-=6*g;
        }
        SetTextColor(d,mix(bg,shot.ink,80));DrawTextW(d,lb.detail,-1,&body,DT_NOPREFIX|DT_WORDBREAK);
    }
    RestoreDC(d,saved);
}
