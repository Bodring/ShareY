#pragma once
// Deliberately illustrative. No desktop readback, off-screen editor or idle timer.
static void captureSample(HDC d){
    int *s=ui.edit.v,x=ui.left,y=108,w=220,h=92;
    COLORREF base=mix(ui.bg,ui.fg,6),paper=mix(base,ui.fg,12),ink=mix(base,ui.fg,42);
    glyphBox(d,x,y,w,h,9,base,noOutline()?base:ui.line);
    int ratio=s[FRAME_RATIO];
    const int ww[]={112,53,72,96,30};
    int width=ww[ratio],height=54,b=x+99-width/2,t=y+30;
    if(s[SHADOW])glyphBox(d,x+26,t+6,155,51,4,mix(base,0,27),mix(base,0,27));
    glyphBox(d,x+23,t+3,155,50,4,mix(base,ui.fg,4),s[DETECT]?ink:paper);
    glyphBox(d,b,t,width,height,0,paper,ui.accent);
    for(int j=0;j<3;j++)drawRect(d,b+6,t+12+9*j,MulDiv(width-12,9-j*2,10),3,ink);
    drawRect(d,b+6,t+40,min(26,width-12),6,ui.accent);
    for(int j=0;j<width;j+=8)for(int k=0;k<2;k++)drawRect(d,b+j,t+k*(height-1),min(4,width-j),1,ui.fg);
    for(int j=0;j<height;j+=8)for(int k=0;k<2;k++)drawRect(d,b+k*(width-1),t+j,1,min(4,height-j),ui.fg);
    if(s[MAGNIFIER]){
        glyphBox(d,x+173,t+6,39,39,5,ui.bg,ui.edge);
        for(int i=0;i<4;i++)for(int j=0;j<4;j++)
            drawRect(d,x+176+i*8,t+9+j*8,7,7,j==1||(j==3&&i<2)?ui.accent:paper);
    }
    if(s[CURSOR])DrawIconEx(d,u(b+width-9),u(t+height-12),LoadCursorW(NULL,IDC_ARROW),u(19),u(19),0,NULL,DI_NORMAL);
    int flags=s[FRAME_BUTTONS];if(!flags&&!s[QUICK])flags=3;
    int step=s[COMPACT]?17:21;
    if(!s[TOOLBAR_LINKED])step=max(15,min(25,MulDiv(step,s[TOOLBAR],100)));
    int tools[5],count=0;
    for(int i=0;i<LB_TOOLS&&count<5;i++)if(panel.on[panel.order[i]])tools[count++]=panel.order[i];
    int n=count+!!(flags&1)+!!(flags&2),left=x+(w-step*n)/2;
    glyphBox(d,left-4,y+4,step*n+8,23,radiusFor(20),ui.side,noOutline()?ui.side:ui.edge);
    for(int i=0;i<count;i++){
        int xx=left+i*step+(step-14)/2;
        if(!i||ui.edit.raised){
            COLORREF face=i?ui.fill:ui.hi;
            glyphBox(d,xx-1,y+7,16,16,radiusFor(16),face,i&&!noOutline()?ui.edge:face);
        }
        barIcon(d,tools[i],xx,y+8,14,TRUE);
    }
    int index=count;
    for(int i=0;i<2;i++)if(flags&(1<<i))
        textAt(d,left+step*index++,y+4,step,23,i?L"\xE711":L"\xE73E",ui.symbol,i?ui.fg:ui.accent,DT_CENTER);
    int label=x+w+22,span=ui.right-label;
    textAt(d,label,y+5,span,24,ST(s[QUICK]?3:4),ui.heading,ui.fg,0);
    static const LPCWSTR guide[]={L"M — лупа    H — панель    Ctrl + T — текст",L"M · Loupe    H · Toolbar    Ctrl + T · OCR",
        L"M · Lupe    H · Leiste    Ctrl + T · OCR",L"M · Lupa    H · Barra    Ctrl + T · OCR",
        L"M · Loupe    H · Barre    Ctrl + T · OCR",L"M · 放大镜    H · 工具栏    Ctrl + T · 文字"};
    textAt(d,label,y+34,span,21,s[QUICK]&&ui.edit.spaceText?afterWord(AW_SPACE):ST(s[QUICK]?5:6),ui.body,ui.dim,0);
    textAt(d,label,y+59,span,21,guide[currentLanguage],ui.small,ui.dim,0);
}
static void outputSummary(const Settings *s,WCHAR buf[144],BOOL full){
    const int *v=s->v;
    LPCWSTR kind=v[FMT]==2?ST(10):v[FMT]==1?L"JPEG":L"PNG";
    StringCchPrintfW(buf,144,L"%s%s%s",v[SAVE]?(storageMode?storageWord(5+storageMode):ST(9)):L"",v[SAVE]&&v[COPY]?L" + ":L"",v[COPY]?(currentLanguage==0&&v[SAVE]?L"в буфер":ST(8)):L"");
    if(!full){
        WCHAR details[56];StringCchPrintfW(details,56,L"   ·   %s   ·   %d%%",kind,v[EXPORT_SCALE]);
        StringCchCatW(buf,144,details);
    }
}
static void afterSample(HDC d){
    int x=ui.left,w=ui.right-x;
    WCHAR summary[144];outputSummary(&ui.edit,summary,TRUE);
    textAt(d,x,109,w-218,30,T(162),ui.heading,ui.fg,0);
    int y=146;
    glyph(d,0,x,y+6);
    textAt(d,x+24,y,94,28,ST(11),ui.body,ui.dim,0);
    textAt(d,x+119,y,25,28,L"\xE72A",ui.symbol,ui.dim,0);
    int r=x+w-(ui.edit.v[COPY]?264:0);
    if(ui.edit.v[CAPTURE_SOUND]&&r-x>560){
        int sx=r-158;
        textAt(d,sx-30,y,25,28,L"\xE72A",ui.symbol,ui.dim,0);
        textAt(d,sx,y,22,28,L"\xE767",ui.symbol,ui.accent,0);
        textAt(d,sx+23,y,135,28,ST(15),ui.body,ui.fg,0);
        r=sx-40;
    }
    textAt(d,x+154,y,r-x-154,28,summary,ui.body,ui.accent,0);
    divider(d,184);
}
