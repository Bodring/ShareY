#pragma once
// Deliberately illustrative. No desktop readback, off-screen editor or idle timer.
static void captureSample(HDC d){
    int *s=ui.edit.v,x=ui.left,y=112,w=220,h=92;
    formCard(d,104,107);
    COLORREF base=mix(mix(ui.fill,ui.activePage,12),0,ui.edit.dimPercent/2),paper=mix(ui.fill,ui.fg,12),ink=mix(ui.fill,ui.fg,42);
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
        int cell=min(16,4+ui.edit.lensZoom/2),pad=ui.edit.lensGrid?1:0;
        int state=SaveDC(d);
        IntersectClipRect(d,u(x+176),u(t+9),u(x+209),u(t+42));
        for(int i=-3;i<=3;i++)for(int j=-3;j<=3;j++)
            drawRect(d,x+192+i*cell-cell/2,t+25+j*cell-cell/2,cell-pad,cell-pad,j==0||(j==1&&i<0)?ui.accent:paper);
        RestoreDC(d,state);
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
    int label=x+w+18,span=ui.right-label-2;
    textAt(d,label,y-1,span,25,workspaceWord(s[QUICK]?WS_TAKE:WS_ANNOTATE),ui.heading,ui.activePage,0);
    LPCWSTR caption=s[QUICK]?ui.edit.spaceText?formWord(FR_OCR):formWord(FR_DRAG):workspaceWord(WS_AREAEDIT);
    textAt(d,label,y+24,span,23,caption,span<360?ui.small:ui.body,ui.fg,0);
    WCHAR scale[46]={0},hint[168];
    if(s[MAGNIFIER])StringCchPrintfW(scale,46,L"M   %d×   ·   ",ui.edit.lensZoom);
    StringCchPrintfW(hint,168,L"%sH   %s   ·   %s",scale,formWord(FR_PANEL),formWord(FR_PRECISE));
    textAt(d,label,y+51,span,21,hint,ui.small,ui.dim,0);
    textAt(d,label,y+71,span,20,L"Shift   1:1     ·     Ctrl+T   OCR     ·     F1",ui.small,ui.dim,0);
}
static void paintRegionSettings(HDC d){
    captureSample(d);
    int l=ui.left,r=ui.right,span=r-l;
    formCard(d,215,164);
    const LPCWSTR titles[]={P(36),T(113),T(275),T(115)};
    const int gaps[]={min(190,span/3)+210,ui.edit.v[QUICK]?min(210,span/3)+80:70,
        min(210,span/3)+192,ui.edit.v[MAGNIFIER]?330:70};
    for(int i=0;i<4;i++){
        int top=215+i*41;
        if(i)formRule(d,top);
        labelAt(d,l,top,span-gaps[i],41,titles[i],ui.fg,0);
    }
    if(!regionAdvanced)return;
    formCard(d,431,280);
    const LPCWSTR fine[]={T(114),T(152),scenarioWord(SC_GUIDES),T(118),P(41),T(155),T(121)};
    for(int i=0;i<7;i++){
        int y=431+i*40,gap=i==2?span/2+68:i==4?214:i==5&&!ui.edit.v[TOOLBAR_LINKED]?174:i==6?(ui.edit.v[KEEP_WARM]?344:235):65;
        if(i)formRule(d,y);
        labelAt(d,l,y,span-gap,40,fine[i],ui.fg,0);
        if(i==2)labelAt(d,l+span/2+14,y,span/2-82,40,T(117),ui.fg,0);
        if(i==5&&!ui.edit.v[TOOLBAR_LINKED]){
            editBorder(d,r-160,y+4,78);textAt(d,r-78,y,18,40,L"%",ui.body,ui.dim,0);
        }
    }
}
static void outputSummary(const Settings *s,WCHAR buf[144],BOOL full){
    const int *v=s->v;
    LPCWSTR kind=v[FMT]==2?ST(10):v[FMT]==1?L"JPEG":L"PNG";
    StringCchCopyW(buf,144,deliveryLabel(s));
    if(!full){
        WCHAR details[56];StringCchPrintfW(details,56,L" · %s · %d%%",kind,v[EXPORT_SCALE]);
        StringCchCatW(buf,144,details);
    }
}
static void afterFlow(HDC d){
    Settings *s=&ui.edit;
    int x=ui.left,span=ui.right-x,y=146;
    textAt(d,x,108,span-202-(s->v[COPY]?min(180,span/3):0),30,workspaceWord(WS_SAMPLE),ui.heading,ui.fg,0);
    formCard(d,y,64);
    BOOL enabled[4]={s->v[SAVE],s->v[COPY],s->v[CAPTURE_SOUND],s->after.show};
    LPCWSTR label[4]={formWord(FR_FILE_ONLY),formWord(FR_BUFFER),workspaceWord(WS_SOUND),formWord(FR_THUMB)};
    LPCWSTR icon[3]={L"common/save",L"common/copy",NULL};
    WCHAR timeout[24],life[24],size[88],fmt[52];
    LPCWSTR format=s->v[FMT]==2?workspaceWord(WS_AUTO):s->v[FMT]?L"JPEG":L"PNG";
    StringCchPrintfW(fmt,52,L"%s · %d%%",format,s->v[EXPORT_SCALE]);
    StringCchPrintfW(size,88,L"%d px · %s",s->after.width,afterTitle(AFTER_SECONDS,s->after.seconds,life));
    LPCWSTR details[4]={fmt,s->after.clear?afterTitle(AFTER_CLEAR,s->after.interval,timeout):afterWord(AW_COPY),ST(15),size};
    for(int k=0;k<4;k++){
        int l=x+MulDiv(k,span+8,4),r=x+MulDiv(k+1,span+8,4)-8;
        COLORREF ink=enabled[k]?ui.activePage:mix(formFill(),ui.fg,38);
        if(k)drawRect(d,l-7,y+12,1,40,ui.edge);
        if(k<2)utilityIcon(d,icon[k],u(l+4),u(y+13),u(16),ink);
        else if(k==2)textAt(d,l+3,y+9,20,24,enabled[k]?L"\xE767":L"\xE74F",ui.symbol,ink,DT_CENTER);
        else{
            box(d,l+4,y+13,20,15,3,formFill(),ink);
            int corner=s->after.corner;
            drawRect(d,l+6+(corner%2?0:9),y+16+(corner<2?4:0),7,5,ink);
        }
        textAt(d,l+31,y+7,r-l-31,24,label[k],ui.body,enabled[k]?ui.fg:ui.dim,0);
        textAt(d,l+4,y+31,r-l-5,23,enabled[k]?details[k]:afterWord(AW_OFF),ui.small,enabled[k]?ui.dim:ink,0);
    }
}
static void paintAfterSettings(HDC d){
    int l=ui.left,r=ui.right,span=r-l,mid=l+span/2;
    afterFlow(d);formCard(d,219,235);
    for(int i=1;i<=4;i++)formRule(d,219+i*47);
    labelAt(d,l,220,span-270,22,storageWord(4),ui.fg,0);
    textAt(d,l,242,span-266,22,storageWord(storageFailed?5:!ui.edit.v[SAVE]?8:1+storageMode),ui.small,ui.dim,0);
    labelAt(d,l,267,span-264,22,T(124),ui.fg,0);
    textAt(d,l,289,span-264,22,ui.edit.fastPng&&ui.edit.v[COPY]?afterWord(AW_FAST):span<642?L"Ctrl + V":T(164),ui.small,ui.dim,0);
    labelAt(d,l,313,ui.edit.after.show?span-274-min(166,span-344):span-74,47,afterWord(AW_PREVIEW),ui.fg,0);
    if(ui.edit.after.show){
        int left=span-min(234,span*39/100)-min(188,span*30/100)-18;
        textAt(d,l,360,left,47,afterWord(AW_DOUBLE),ui.small,ui.dim,0);
    }else textAt(d,l,360,span,47,afterWord(AW_DRAG),ui.small,ui.dim,0);
    labelAt(d,l,407,mid-l-70,47,T(125),ui.fg,0);
    drawRect(d,mid,418,1,24,ui.line);
    labelAt(d,mid+15,407,r-mid-80,47,T(167),ui.fg,0);
    section(d,464,T(254));
    for(int j=0;j<3;j++){
        Settings example=ui.edit;WCHAR result[144],keys[24];
        restorePreset(&example,j);outputSummary(&example,result,FALSE);
        StringCchPrintfW(keys,24,L"Ctrl + %d",j+1);
        int top=493+59*j;
        editBorder(d,l,top+13,span-428);
        textAt(d,r-414,top+5,207,23,keys,ui.small,ui.dim,0);
        textAt(d,r-414,top+28,210,23,result,ui.small,ui.fg,0);
        divider(d,top+59);
    }
    if(profileMessage<0)textAt(d,l,677,span,25,ST(16),ui.small,ui.dim,0);
    else{
        WCHAR msg[128];StringCchPrintfW(msg,128,L"%s   ·   %d",T(profileMessage),profileSlot+1);
        textAt(d,l,677,span,25,msg,ui.small,ui.activePage,0);
    }
}
