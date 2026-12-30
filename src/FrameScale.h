#pragma once
// The export scale belongs to this capture, never to the editor zoom or
// toolbar layout. Drawing, preview and hit tests all use source pixels.
static const int scaleSteps[]={100,150,200,300,400,800};
static int scaleCount(void){return windowArea()?densityCount():6;}
static int scaleOption(int i){return windowArea()?densityPercent(i):scaleSteps[i];}
static struct {
    RECT box,key[6];
    int unit,wide,fontSize,shift,hover,pressed,wheel,focus;
    BOOL swallow;
    HFONT font,title,small;
    WCHAR sample[32];
    int inkCenter;
} zoomPick;

static LPCWSTR renderHeading(void){
    static const LPCWSTR web[]={L"Рендеринг страницы",L"Render web page",L"Webseite rendern",L"Renderizar página",L"Rendu de la page",L"网页渲染"};
    static const LPCWSTR pdf[]={L"Рендеринг PDF",L"Render PDF",L"PDF rendern",L"Renderizar PDF",L"Rendu PDF",L"PDF 渲染"};
    return (renderSource==2?pdf:web)[currentLanguage];
}
static LPCWSTR scaleTip(void){
    if(windowArea()){
        static const LPCWSTR original[]={L"Исходное разрешение",L"Original resolution",L"Originalauflösung",L"Resolución original",L"Résolution originale",L"原始分辨率"};
        if(nativeDensity()){
            static const LPCWSTR native[]={L"1× по DPI · Alt + 2 все пиксели",L"1× logical · Alt + 2 native pixels",
                L"1× logisch · Alt + 2 Originalpixel",L"1× lógico · Alt + 2 píxeles reales",L"1× logique · Alt + 2 pixels natifs",L"1× 逻辑大小 · Alt + 2 原始像素"};
            return native[currentLanguage];
        }
        return denseReady()?L"HiDPI · Alt + 1 / 2":original[currentLanguage];
    }
    if(renderSource)return renderHeading();
    static const LPCWSTR tips[LANG_COUNT]={
        L"Интерполяция · Alt + колесо",L"Resampling · Alt + wheel",
        L"Bildgröße · Alt + Mausrad",L"Escala de la captura · Alt + rueda",
        L"Échelle de capture · Alt + molette",L"导出缩放 · Alt + 滚轮"};
    return tips[currentLanguage];
}
static LPCWSTR scaleHeading(void){
    static const LPCWSTR labels[LANG_COUNT]={L"Интерполяция",L"Resampling",L"Interpolation",
        L"Interpolación",L"Interpolation",L"插值"};
    return windowArea()?scaleOrigin():renderSource?renderHeading():labels[currentLanguage];
}
static LPCWSTR scaleHint(BOOL large){
    static const LPCWSTR hints[2][LANG_COUNT]={
        {L"Только для этого снимка",L"Only for this capture",L"Nur für diese Aufnahme",
         L"Solo para esta captura",L"Pour cette capture uniquement",L"仅对本次截图生效"},
        {L"Уменьшите область или масштаб",L"Choose a smaller size",L"Kleinere Größe wählen",
         L"Elige un tamaño menor",L"Réduisez la taille",L"请减小区域或缩放比例"}
    };
    if(!large&&windowArea())return scaleTip();
    if(!large&&!renderSource){
        static const LPCWSTR desktop[LANG_COUNT]={L"Новых деталей не появится",L"No additional detail",L"Keine zusätzlichen Details",
            L"Sin detalles adicionales",L"Pas de détails supplémentaires",L"不会增加新细节"};
        return desktop[currentLanguage];
    }
    return hints[!!large][currentLanguage];
}
static void scaleName(WCHAR out[16],int n){
    WCHAR sep=currentLanguage==1||currentLanguage==5?L'.':L',';
    if(n%10)StringCchPrintfW(out,16,L"%d%c%02d×",n/100,sep,n%100);
    else if(n%100)StringCchPrintfW(out,16,L"%d%c%d×",n/100,sep,n%100/10);
    else StringCchPrintfW(out,16,L"%d×",n/100);
}
static void scaleReset(void){
    if(zoomPick.font)DeleteObject(zoomPick.font);
    if(zoomPick.title)DeleteObject(zoomPick.title);
    if(zoomPick.small)DeleteObject(zoomPick.small);
    ZeroMemory(&zoomPick,sizeof(zoomPick));
}
static BOOL scaleVisible(void){return !IsRectEmpty(&zoomPick.box);}
static void closeScale(HWND w){
    barRedraw(w,zoomPick.box);barRedraw(w,lb.key[LB_SCALE]);
    SetRectEmpty(&zoomPick.box);
    zoomPick.pressed=zoomPick.hover=zoomPick.focus=0;
    if(zoomPick.shift&&zoomPick.shift==lb.propertyShift)barRoomForProperties(w,FALSE);
    zoomPick.shift=0;
}
static int scalePixel(int px){return MulDiv(px,zoomPick.unit,100);}
static int scaleWide(int px){return MulDiv(px,zoomPick.wide,100);}
static HFONT scaleFont(int size,BOOL title){
    return title?headingFontPx(&cfg,max(8,size)):captureFont(size,CAP_POPUP);
}
static void scaleText(HDC dc,RECT r,HFONT f,COLORREF ink,LPCWSTR caption,UINT align){
    HGDIOBJ prior=SelectObject(dc,f?f:GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,ink);
    barFitCaption(dc,r,caption,align);
    SelectObject(dc,prior);
}
// DrawText centres the line box, including space below the baseline.
// Align the visible letters instead. Dimension changes reuse digit metrics.
static int scaleInkOffset(HDC dc,LPCWSTR caption,int height){
    LPCWSTR sample=caption[0]>=L'0'&&caption[0]<=L'9'?L"0123456789":caption;
    TEXTMETRICW tm;
    if(!GetTextMetricsW(dc,&tm)||tm.tmHeight>height)return 0;
    if(lstrcmpW(zoomPick.sample,sample)){
        MAT2 identity={.eM11={0,1},.eM22={0,1}};
        int top=tm.tmHeight,bottom=0;
        for(LPCWSTR p=sample;*p;p++){
            GLYPHMETRICS glyph;
            if(GetGlyphOutlineW(dc,*p,GGO_METRICS,&glyph,0,NULL,&identity)==GDI_ERROR||!glyph.gmBlackBoxY)continue;
            int y=tm.tmAscent-glyph.gmptGlyphOrigin.y;
            top=min(top,y);bottom=max(bottom,y+(int)glyph.gmBlackBoxY);
        }
        // A descender (e.g. р in Экран) occupies only a small part of the
        // caption. Give it half weight so it cannot lift the entire line.
        int descent=max(0,bottom-tm.tmAscent);
        zoomPick.inkCenter=top<bottom?top+bottom-(descent+1)/2:tm.tmHeight;
        StringCchCopyW(zoomPick.sample,ARRAYSIZE(zoomPick.sample),sample);
    }
    int margin=(height-tm.tmHeight)/2;
    return max(-margin,min(margin,(height-zoomPick.inkCenter)/2-margin));
}
static void scaleButtonPaint(HDC dc,RECT k,COLORREF bg){
    int saved=SaveDC(dc);
    int n=currentPercent();
    BOOL hot=lb.hover==LB_SCALE||lb.press==LB_SCALE||scaleVisible();
    COLORREF fill=mix(bg,hot?shot.accent:shot.ink,hot?18:6);
    COLORREF accent=abs(cdLum(shot.accent)-cdLum(fill))>87?shot.accent:mix(shot.ink,shot.accent,42);
    COLORREF color=hot||n!=100?accent:shot.ink;
    barButton(dc,k,lb.radius,fill,hot?mix(fill,accent,52):mix(fill,shot.ink,12),lb.press==LB_SCALE);
    int size=MulDiv(cfg.v[COMPACT]?12:13,lb.tipScale,100);
    // The narrow layout can show just the factor. Shorten the caption
    // before shrinking its text below the toolbar's action size.
    size=max(8,min(size,min((k.bottom-k.top)*2/3,(k.right-k.left)*13/56)));
    if(!zoomPick.font||zoomPick.fontSize!=size){
        if(zoomPick.font)DeleteObject(zoomPick.font);
        zoomPick.font=captureFont(size,CAP_ACTION);zoomPick.fontSize=size;
        zoomPick.sample[0]=0;
    }
    WCHAR factor[16],value[32];scaleName(factor,n);
    StringCchPrintfW(value,ARRAYSIZE(value),L"%s %s",scaleOrigin(),factor);
    if(shot.review&&shot.mark.active){
        RECT area=selectionRect();
        StringCchPrintfW(value,ARRAYSIZE(value),L"%d × %d",outputEdge(area.right-area.left,n),outputEdge(area.bottom-area.top,n));
    }
    // Centre the label and chevron as one group. Keep a real inset even
    // when the button is square or the caption changes with the selection.
    int width=k.right-k.left,height=k.bottom-k.top;
    int inset=max(3,min(height/3,MulDiv(cfg.v[COMPACT]?6:8,lb.tipScale,100)));
    int side=min(height,max(8,MulDiv(14,lb.tipScale,100)));
    int gap=max(2,MulDiv(5,lb.tipScale,100));
    int room=width-2*inset-side-gap;
    SIZE extent={0};HGDIOBJ old=SelectObject(dc,zoomPick.font?zoomPick.font:GetStockObject(DEFAULT_GUI_FONT));
    GetTextExtentPoint32W(dc,value,lstrlenW(value),&extent);
    if(extent.cx+2>width||(!inProject()&&!(shot.review&&shot.mark.active)&&extent.cx>room)){
        StringCchCopyW(value,ARRAYSIZE(value),factor);
        GetTextExtentPoint32W(dc,value,lstrlenW(value),&extent);
    }
    int dy=scaleInkOffset(dc,value,height);
    SelectObject(dc,old);
    BOOL arrow=extent.cx<=room;
    // The outline chevron has transparent side bearings of about 1/5 em.
    int dx=arrow?min((room-extent.cx)/2,(side+5)/10):0;
    RECT label=k;
    if(arrow)label.right-=side+gap;
    OffsetRect(&label,dx,dy);
    // The toolbar label already has a stable axis from scaleInkOffset.
    SelectObject(dc,zoomPick.font?zoomPick.font:GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    barFitLine(dc,label,value,DT_CENTER,-1);
    SelectObject(dc,old);
    if(arrow){
        int x=k.left+(width-extent.cx-gap-side)/2+extent.cx+gap+dx;
        int y=k.top+(height-side)/2;
        if(!utilityIcon(dc,L"common/dropdown",x,y,side,color)){
            int cx=x+side/2,cy=y+side/2,d=max(2,side/4);
            HPEN pen=CreatePen(PS_SOLID,max(1,side/12),color);
            if(pen){
                HGDIOBJ prev=SelectObject(dc,pen);
                MoveToEx(dc,cx-d,cy-d/2,NULL);LineTo(dc,cx,cy+d/2);LineTo(dc,cx+d+1,cy-d/2-1);
                SelectObject(dc,prev);DeleteObject(pen);
            }
        }
    }
    RestoreDC(dc,saved);
}
static LPCWSTR scaleEdition(void){
    static WCHAR edition[40];
    if(!edition[0]){
        ULONGLONG build=trayBuild(NULL);
        if(build){WCHAR version[32];buildLabel(build,version);StringCchPrintfW(edition,40,L"v%s",version);}
    }
    return edition;
}
static void scaleOpen(HWND w){
    if(scaleVisible()){closeScale(w);return;}
    if(!inStudio()||ed.action||ed.modal||optionsVisible()||shot.grip)return;
    mbClose(w);hoverBar(w,0);assistMove(w,shot.pointer,FALSE,FALSE);
    RECT r=lb.work;
    int roomX=r.right-r.left-4,roomY=r.bottom-r.top-4;
    int panelHeight=renderSource||windowArea()?166:186;
    int fitX=roomX*100/244;
    int unit=min(lb.tipScale,min(fitX,roomY*100/panelHeight));
    if(unit<45)return;
    // Leave the toolbar usable even when it floats in the middle of a
    // small display. Preserve horizontal space for labels at the font floor.
    RECT stack=barStack();
    int freeY=max(stack.top-r.top,r.bottom-stack.bottom);
    if(freeY<150&&!lb.propertyShift&&IsRectEmpty(&mbp.box)){
        barRoomForProperties(w,TRUE);
        zoomPick.shift=lb.propertyShift;
        stack=barStack();
        freeY=max(stack.top-r.top,r.bottom-stack.bottom);
    }
    RECT a=lb.key[LB_SCALE];
    unit=min(unit,(freeY-2)*100/(panelHeight+4));
    if(unit<1){closeScale(w);return;}
    zoomPick.wide=min(fitX,max(unit,75));
    if(unit!=zoomPick.unit){
        if(zoomPick.title)DeleteObject(zoomPick.title);
        if(zoomPick.small)DeleteObject(zoomPick.small);
        zoomPick.unit=unit;zoomPick.title=scaleFont(scalePixel(13),TRUE);
        zoomPick.small=scaleFont(scalePixel(12),FALSE);
    }
    // Widen before shrinking any individual caption. Leave enough room
    // for both the translated heading and the full build label.
    HDC measure=CreateCompatibleDC(NULL);
    if(measure){
        RECT title={0},version={0};
        HGDIOBJ previous=SelectObject(measure,zoomPick.title);
        DrawTextW(measure,scaleHeading(),-1,&title,DT_SINGLELINE|DT_NOPREFIX|DT_CALCRECT);
        SelectObject(measure,zoomPick.small);
        DrawTextW(measure,scaleEdition(),-1,&version,DT_SINGLELINE|DT_NOPREFIX|DT_CALCRECT);
        SelectObject(measure,previous);DeleteDC(measure);
        int required=title.right+version.right+scalePixel(27)+2;
        zoomPick.wide=min(fitX,max(zoomPick.wide,(required*100+243)/244));
    }
    int width=scaleWide(244),h=scalePixel(panelHeight),gap=scalePixel(4);
    int x=max(r.left+1,min(r.right-width-1,a.right-width));
    int y=stack.bottom+gap;
    if(y+h>=r.bottom)y=stack.top-h-gap;
    y=max(r.top+1,min(r.bottom-h-1,y));
    zoomPick.box=(RECT){x,y,x+width,y+h};
    for(int i=0;i<scaleCount();i++){
        int ox=10+76*(i%3),oy=60+37*(i/3);
        zoomPick.key[i]=(RECT){x+scaleWide(ox),y+scalePixel(oy),x+scaleWide(ox+72),y+scalePixel(oy+32)};
    }
    barRedraw(w,zoomPick.box);barRedraw(w,a);
}
static void scaleChoose(HWND w,int value){
    if(value<100||value>800)return;
    if(windowArea()){
        if(value==200)value=scaleOption(scaleCount()-1);
        int i=0;while(i<scaleCount()&&scaleOption(i)!=value)i++;
        if(i==scaleCount())return;
    }
    if(scaleVisible())closeScale(w);
    if(value==currentPercent())return;
    ed.scale=value;
    if(w&&!renderSource&&value>100&&!testing&&!denseReady()){
        static const LPCWSTR prompt[]={L"Экран · увеличение без новых деталей",L"Screen · resampling without new detail",
            L"Bild · keine neuen Details",L"Pantalla · sin más detalle",L"Écran · sans détails supplémentaires",L"屏幕 · 不会增加新细节"};
        studioNotice(prompt[currentLanguage]);
    }
    invalidateMark(w);
    barRedraw(w,lb.key[LB_SCALE]);
}
static int scaleStep(int value,BOOL up){
    if(up){for(int i=0;i<scaleCount();i++)if(scaleOption(i)>value)return scaleOption(i);return scaleOption(scaleCount()-1);}
    for(int i=scaleCount()-1;i>=0;i--)if(scaleOption(i)<value)return scaleOption(i);
    return 100;
}
static BOOL scaleWheel(HWND w,POINT pt,int delta){
    if(!inStudio()||lb.press||ed.action||ed.modal||shot.grip||lb.inspect||mbp.menu||optionsVisible())return FALSE;
    if(scaleVisible())return TRUE;
    if(!PtInRect(&lb.key[LB_SCALE],pt)||GetKeyState(VK_MENU)>=0||GetKeyState(VK_CONTROL)<0||
       GetKeyState(VK_SHIFT)<0)return FALSE;
    int steps=wheelTicks(&zoomPick.wheel,delta);
    for(int i=0;i<abs(steps);i++)scaleChoose(w,scaleStep(currentPercent(),steps>0));
    return TRUE;
}
static int scaleHit(POINT p){
    if(scaleVisible())for(int i=0;i<scaleCount();i++)if(PtInRect(&zoomPick.key[i],p))return i+1;
    return 0;
}
static BOOL scaleMouse(HWND w,UINT msg,POINT p){
    if(zoomPick.swallow){
        if(msg==WM_LBUTTONUP){zoomPick.swallow=FALSE;return TRUE;}
        if(msg==WM_LBUTTONDOWN)zoomPick.swallow=FALSE;
    }
    if(!scaleVisible())return FALSE;
    int hit=scaleHit(p);
    if(msg==WM_RBUTTONDOWN){closeScale(w);return TRUE;}
    if(msg==WM_LBUTTONDOWN&&!PtInRect(&zoomPick.box,p)){
        int tool=barHit(p);
        closeScale(w);
        if(tool&&tool!=LB_SCALE&&tool!=LB_BODY&&barHit(p)==tool)return FALSE;
        zoomPick.swallow=TRUE;return TRUE;
    }
    if(msg==WM_LBUTTONDOWN)zoomPick.pressed=hit;
    if(msg==WM_LBUTTONUP){
        int down=zoomPick.pressed;zoomPick.pressed=0;
        if(hit&&hit==down){scaleChoose(w,scaleOption(hit-1));return TRUE;}
    }
    if(zoomPick.hover!=hit||zoomPick.focus||msg!=WM_MOUSEMOVE){
        zoomPick.hover=hit;zoomPick.focus=0;barRedraw(w,zoomPick.box);
    }
    return TRUE;
}
static BOOL scaleKey(HWND w,UINT msg,WPARAM key,LPARAM flags){
    if(!inStudio()||!scaleVisible())return FALSE;
    if(msg!=WM_KEYDOWN&&msg!=WM_SYSKEYDOWN)return TRUE;
    if(key==VK_ESCAPE){closeScale(w);return TRUE;}
    int at=zoomPick.focus?zoomPick.focus:zoomPick.hover;
    if(!at)for(int i=0;i<scaleCount();i++)if(scaleOption(i)==currentPercent())at=i+1;
    if(key==VK_RETURN||key==VK_SPACE){
        if(!(flags&(1L<<30))){if(at)scaleChoose(w,scaleOption(at-1));else closeScale(w);}return TRUE;
    }
    int delta=key==VK_LEFT?-1:key==VK_RIGHT?1:key==VK_UP?-3:key==VK_DOWN?3:
        key==VK_TAB?(GetKeyState(VK_SHIFT)<0?-1:1):0;
    if(delta){
        zoomPick.focus=1+(at-1+delta+scaleCount()*4)%scaleCount();zoomPick.hover=0;barRedraw(w,zoomPick.box);
    }
    return TRUE;
}
static void scalePaint(HDC dc,RECT clip){
    RECT b=zoomPick.box,intersect;
    if(!IntersectRect(&intersect,&b,&clip)||!RectVisible(dc,&b))return;
    int saved=SaveDC(dc),left=b.left+scalePixel(12),right=b.right-scalePixel(12);
    COLORREF paper=capturePaper(),fg=shot.ink,dim=mix(paper,fg,76);
    barBox(dc,b,barSurfaceRadius(zoomPick.unit,scalePixel(14)),paper,captureEdge(paper));
    RECT line={left,b.top+scalePixel(6),right,b.top+scalePixel(31)};
    // At the eight-pixel font minimum reserve a full line for each label.
    BOOL tight=zoomPick.unit<50;
    if(tight){line.top=b.top+1;line.bottom=line.top+11;}
    LPCWSTR edition=scaleEdition();
    if(edition[0]){
        SIZE size={0};
        HGDIOBJ prior=SelectObject(dc,zoomPick.small?zoomPick.small:GetStockObject(DEFAULT_GUI_FONT));
        GetTextExtentPoint32W(dc,edition,lstrlenW(edition),&size);
        SelectObject(dc,prior);
        RECT side=line;side.left=right-min(size.cx+1,scaleWide(102));
        scaleText(dc,side,zoomPick.small,dim,edition,DT_RIGHT);
        line.right=side.left-scalePixel(3);
    }
    scaleText(dc,line,zoomPick.title,fg,scaleHeading(),0);
    line.right=right;
    int focus=zoomPick.focus?zoomPick.focus:zoomPick.hover;
    int n=focus?scaleOption(focus-1):currentPercent();
    BOOL tooLarge=FALSE;WCHAR report[96];
    if((shot.review&&shot.mark.active)||inProject()){
        RECT area=shot.review?selectionRect():lb.desktop;LONG w=area.right-area.left,h=area.bottom-area.top;
        INT64 x=outputEdge(w,n),y=outputEdge(h,n);
        tooLarge=!exportFits(area,n);
        StringCchPrintfW(report,96,L"%ld × %ld  →  %lld × %lld",w,h,x,y);
    }else {
        LPCWSTR wheel=wcschr(scaleTip(),L'·');
        if(windowArea())StringCchPrintfW(report,96,L"%d × %d",outputEdge(shot.ctl->width,n),outputEdge(shot.ctl->height,n));
        else StringCchPrintfW(report,96,L"Alt + 1–8  %s",wheel?wheel:L"·  24 MP");
    }
    line.top=b.top+scalePixel(29);line.bottom=b.top+scalePixel(54);
    if(tight){line.top=b.top+12;line.bottom=line.top+11;}
    scaleText(dc,line,zoomPick.small,dim,report,0);
    for(int i=0;i<scaleCount();i++){
        RECT r=zoomPick.key[i];
        BOOL active=scaleOption(i)==currentPercent(),hot=focus==i+1;
        COLORREF bg=active?(lb.raised?mix(paper,shot.accent,19):shot.accent):mix(paper,fg,hot?14:6);
        COLORREF ink=active&&!lb.raised?cdInk(bg):fg;
        if(active&&hot)bg=mix(bg,ink,8);
        barButton(dc,r,barControlRadius(zoomPick.unit,(r.bottom-r.top)/2),bg,hot||(active&&lb.raised)?shot.accent:active?bg:mix(bg,fg,10),zoomPick.pressed==i+1);
        WCHAR name[16];scaleName(name,scaleOption(i));
        scaleText(dc,r,zoomPick.unit<lb.tipScale?zoomPick.small:zoomPick.font,ink,name,DT_CENTER);
        if(zoomPick.focus==i+1)captureFocusMark(dc,r,zoomPick.unit,ink);
    }
    line.top=b.top+scalePixel(133);line.bottom=b.top+scalePixel(159);
    if(tight){line.bottom=b.bottom-(renderSource||windowArea()||inProject()?2:13);line.top=line.bottom-11;}
    scaleText(dc,line,zoomPick.small,tooLarge?fg:dim,scaleHint(tooLarge),0);
    if(!renderSource&&!windowArea()){
        line.top=b.top+scalePixel(155);line.bottom=b.bottom-scalePixel(6);
        if(tight){line.bottom=b.bottom-2;line.top=line.bottom-11;}
        static const LPCWSTR link[]={L"Рендеринг Web · Alt + Shift + Y",L"Web render · Alt + Shift + Y",
            L"Web-Rendering · Alt + Shift + Y",L"Render web · Alt + Shift + Y",
            L"Rendu web · Alt + Shift + Y",L"网页渲染 · Alt + Shift + Y"};
        scaleText(dc,line,zoomPick.small,dim,link[currentLanguage],0);
    }
    RestoreDC(dc,saved);
}
