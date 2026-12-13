#pragma once
// Tool IDs stay attached to their buttons when the user moves a row.
enum { BAR_OPEN=1100, BAR_GROUP, BAR_PRESET=BAR_GROUP+4, BAR_CONTRAST=BAR_PRESET+3,
       BAR_LINK,BAR_MINUS,BAR_PLUS,BAR_TOOL,BAR_END=BAR_TOOL+LB_TOOLS };
static const int groupStart[]={5,10,13,17,LB_TOOLS+1};
static LPCWSTR barWord(int i){
    static const LPCWSTR words[][LANG_COUNT]={
        {L"Настроить панель",L"Customize toolbar",L"Leiste anpassen",L"Personalizar barra",L"Configurer la barre",L"自定义工具栏"},
        {L"Рисование",L"Drawing",L"Zeichnen",L"Dibujo",L"Dessin",L"绘图"},
        {L"Подписи",L"Labels",L"Beschriftung",L"Etiquetas",L"Annotations",L"标注"},
        {L"Вставка",L"Insert",L"Einfügen",L"Insertar",L"Insertion",L"插入"},
        {L"Эффекты",L"Effects",L"Effekte",L"Efectos",L"Effets",L"效果"},
        {L"Инструменты",L"Tools",L"Werkzeuge",L"Herramientas",L"Outils",L"工具"},
        {L"Порядок инструментов",L"Tool order",L"Reihenfolge",L"Orden",L"Ordre des outils",L"工具顺序"}
    };
    return words[i][currentLanguage];
}
static BarPrefs panel;
static int panelWarning;
static int barPosition(int id){
    for(int i=0;i<LB_TOOLS;i++)if(panel.order[i]==id)return i;
    return -1;
}
static int groupState(int k){
    int n=0;
    for(int i=groupStart[k];i<groupStart[k+1];i++)n+=!!panel.on[i];
    return !n?0:n==groupStart[k+1]-groupStart[k]?1:2;
}
static LPCWSTR barCaption(int id){
    if(id>=BAR_TOOL)return roleText(36+id-BAR_TOOL);
    if(id>=BAR_MINUS)return id==BAR_MINUS?L"−":L"+";
    if(id>=BAR_CONTRAST)return boLabel(id==BAR_LINK?BO_LINK:BO_CONTRAST);
    if(id>=BAR_PRESET)return boLabel(BO_ALL+id-BAR_PRESET);
    return barWord(id-BAR_OPEN);
}
static void barChange(int id,int direction){
    BarPrefs old=panel;
    panelWarning=0;
    if(id>=BAR_TOOL){
        int tool=id-BAR_TOOL+1;
        if(direction){
            int i=barPosition(tool),j=i+direction;
            if(i<0||j<0||j>=LB_TOOLS)return;
            panel.order[i]=panel.order[j];panel.order[j]=tool;
        }else panel.on[tool]=!panel.on[tool];
    }else if(id>=BAR_MINUS)panel.radius=max(0,min(20,panel.radius+(id==BAR_MINUS?-1:1)));
    else if(id==BAR_LINK)panel.link=!panel.link;
    else if(id==BAR_CONTRAST)panel.contrast=!panel.contrast;
    else if(id>=BAR_PRESET)barPreset(&panel,BO_ALL+id-BAR_PRESET);
    else{
        int k=id-BAR_GROUP;BOOL on=groupState(k)!=1;
        for(int i=groupStart[k];i<groupStart[k+1];i++)panel.on[i]=on;
    }
    if(!barRegion(&panel))panelWarning=BO_MIN_REGION;
    else if(memcmp(&old,&panel,sizeof(panel))&&!barWrite(dataDir,&panel))panelWarning=BO_FAILURE;
    if(panelWarning)panel=old;
    moveItems();
}
static int barArrow(HWND w,LPARAM b){
    RECT r;GetClientRect(w,&r);
    POINT p={GET_X_LPARAM(b),GET_Y_LPARAM(b)};
    if(!PtInRect(&r,p))return 0;
    int right=logical(r.right-p.x);
    return right<=28?1:right<=56?-1:0;
}
static LRESULT CALLBACK barRowProc(HWND w,UINT msg,WPARAM a,LPARAM b,UINT_PTR sub,DWORD_PTR ref){
    int id=GetDlgCtrlID(w);
    if(msg==WM_SETFOCUS||msg==WM_KILLFOCUS){
        RECT r={u(ui.left),u(107),u(ui.right),u(151)};InvalidateRect(mainWnd,&r,FALSE);
    }
    if(msg==WM_GETDLGCODE)return DLGC_WANTARROWS;
    if(msg==WM_KEYDOWN&&(a==VK_UP||a==VK_DOWN)){
        int step=a==VK_UP?-1:1,i=barPosition(id-BAR_TOOL+1)+step;
        if(GetKeyState(VK_CONTROL)<0)barChange(id,step);
        else if(i>=0&&i<LB_TOOLS)SetFocus(GetDlgItem(mainWnd,BAR_TOOL+panel.order[i]-1));
        return 0;
    }
    if(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONDBLCLK){
        int arrow=barArrow(w,b);
        if(arrow){
            SetFocus(w);SetCapture(w);SetWindowSubclass(w,barRowProc,sub,arrow+2);
            return 0;
        }
    }
    if(ref&&msg==WM_LBUTTONUP){
        ReleaseCapture();
        if(barArrow(w,b)==(int)ref-2)barChange(id,(int)ref-2);
        return 0;
    }
    if(msg==WM_CAPTURECHANGED&&ref)SetWindowSubclass(w,barRowProc,sub,0);
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,barRowProc,sub);
    return DefSubclassProc(w,msg,a,b);
}
static void barEnter(int page){
    barRead(&panel);panelWarning=0;
    if(page!=BAR_PAGE||GetDlgItem(mainWnd,BAR_GROUP))return;
    for(int id=BAR_GROUP;id<BAR_END;id++){
        HWND w=item(BAR_PAGE,id,barCaption(id),0,0,100,id>=BAR_TOOL?30:32,-1);
        if(id>=BAR_TOOL)SetWindowSubclass(w,barRowProc,2,0);
    }
}
static BOOL barPlace(int id,int *x,int *y,int *w){
    int l=ui.left,r=ui.right,half=(r-l-16)/2;
    if(id>=BAR_TOOL){
        int i=barPosition(id-BAR_TOOL+1);
        *x=l+i/11*(half+16);*w=half;*y=259+(i%11)*32;
    }else if(id>=BAR_MINUS){
        *w=32;*x=r-(id==BAR_MINUS?116:32);*y=668;return !panel.link;
    }else if(id>=BAR_CONTRAST){
        *x=l+(id-BAR_CONTRAST)*(half+16);*w=half;*y=624;
    }else if(id>=BAR_PRESET){
        int k=id-BAR_PRESET;
        *x=r-332+k*114;*w=104;*y=214;
    }else{
        int k=id-BAR_GROUP;
        *x=l+MulDiv(r-l+8,k,4);*w=l+MulDiv(r-l+8,k+1,4)-8-*x;*y=165;
    }
    return TRUE;
}
// Check actual ink coverage, including custom packs. Only add a contrasting
// backing to icons which would otherwise vanish against this particular button.
static COLORREF barPlate(int i,int icon,COLORREF ink,COLORREF bg){
    HBITMAP image=packBitmap(35+i,-1,icon,ink);
    BITMAP bm;
    if(!image||!GetObjectW(image,sizeof(bm),&bm)||!bm.bmBits||bm.bmBitsPixel!=32)return CLR_INVALID;
    int bgLum=(299*GetRValue(bg)+587*GetGValue(bg)+114*GetBValue(bg))/1000;
    const BYTE *p=bm.bmBits;int n=0,ok=0,lum=0;
    for(int j=0;j<icon*icon;j++,p+=4){
        if(p[3]<140)continue;
        int v=(p[2]*299+p[1]*587+p[0]*114)*255/(1000*p[3]);
        n++;lum+=v;if(abs(v-bgLum)>=47)ok++;
    }
    if(n<2||ok*5>=n)return CLR_INVALID;
    return mix(bg,lum/n>128?RGB(0,0,0):RGB(255,255,255),48);
}
static void barIcon(HDC d,int id,int x,int y,int size,BOOL on){
    COLORREF ink=ui.fg;
    if(!packBlit(d,35+id,-1,u(x),u(y),u(size),ink,on?255:116))
        packBlit(d,35+id,1,u(x),u(y),u(size),ink,on?255:116);
}
#include "ToolbarDrag.h"
static void barPaint(HDC d){
    BarStrip b=barStrip();
    int l=ui.left,r=ui.right,n=b.n,pitch=b.pitch,x=b.x;
    int focused=GetDlgCtrlID(GetFocus());
    int rad=panel.link?buttonRadius(&ui.edit):panel.radius;
    box(d,x-8,108,pitch*n+16,42,rad,ui.side,ui.edge);
    for(int i=0;i<LB_TOOLS;i++){
        int id=panel.order[i];if(!panel.on[id])continue;
        BOOL active=id==barDrag.tool||(!barDrag.tool&&focused==BAR_TOOL+id-1);
        int side=min(30,pitch-3),bx=x+(pitch-side)/2,by=129-side/2;
        int glyph=min(ui.edit.v[COMPACT]?16:18,side-6);
        int left=bx+(side-glyph)/2,top=by+(side-glyph)/2;
        if(active||ui.edit.raised)
            surfaceBox(d,bx,by,side,side,min(side/2,rad),active?mix(ui.side,ui.activePage,22):ui.fill,active?ui.activePage:ui.edge,ui.edit.raised,id==barDrag.tool);
        COLORREF plate=panel.contrast?barPlate(id,u(glyph),ui.fg,ui.side):CLR_INVALID;
        if(plate!=CLR_INVALID)box(d,left-2,top-2,glyph+4,glyph+4,min(glyph/2+2,rad),plate,plate);
        barIcon(d,id,left,top,glyph,TRUE);x+=pitch;
    }
    if(barDrag.tool&&barDrag.slot>=0&&barDrag.slot!=barDrag.origin){
        int at=barDrag.slot+(barDrag.slot>barDrag.origin);
        drawRect(d,b.x+at*pitch-1,114,2,30,ui.activePage);
    }
    WCHAR label[96];
    StringCchPrintfW(label,96,L"%s   %d / %d",barWord(5),n,LB_TOOLS);
    textAt(d,l,214,r-l-338,32,label,ui.heading,ui.fg,0);
    drawRect(d,l,616,r-l,1,ui.line);
    StringCchPrintfW(label,96,L"%s    Ctrl + ↑ / ↓",discovery(GUIDE_DRAG));
    textAt(d,l,668,(r-l)/2,32,panelWarning?boLabel(panelWarning):label,ui.small,panelWarning?ui.activePage:ui.dim,0);
    if(!panel.link){
        textAt(d,(l+r)/2,668,(r-l)/2-128,32,boLabel(BO_RADIUS),ui.body,ui.dim,DT_RIGHT);
        StringCchPrintfW(label,96,L"%d",panel.radius);
        textAt(d,r-84,668,52,32,label,ui.body,ui.fg,DT_CENTER);
    }
}
static void barDraw(HDC d,int id,int w,int h,BOOL hover){
    LPCWSTR label=barCaption(id);
    if(id>=BAR_TOOL){
        int tool=id-BAR_TOOL+1,i=barPosition(tool);
        BOOL on=panel.on[tool],focus=GetFocus()==GetDlgItem(mainWnd,id);
        if(hover||focus)buttonBox(d,0,0,w,h,radiusFor(h),ui.fill,focus?ui.activePage:ui.fill,FALSE);
        if(on)textAt(d,6,0,18,h,L"\xE73E",ui.symbol,ui.activePage,DT_CENTER);
        else box(d,9,9,12,12,3,noOutline()?mix(ui.bg,ui.fg,20):ui.bg,ui.edge);
        barIcon(d,tool,32,7,16,on);
        textAt(d,58,0,w-116,h,label,ui.body,on?ui.fg:ui.dim,0);
        if(!hover&&!focus&&on&&*toolKey(tool))textAt(d,w-47,0,36,h,toolKey(tool),ui.number,ui.dim,DT_CENTER);
        if(hover||focus){
            if(i>0)textAt(d,w-56,0,28,h,L"\xE70E",ui.symbol,ui.fg,DT_CENTER);
            if(i<LB_TOOLS-1)textAt(d,w-28,0,28,h,L"\xE70D",ui.symbol,ui.fg,DT_CENTER);
        }
        return;
    }
    int state=id<BAR_PRESET?groupState(id-BAR_GROUP):id==BAR_CONTRAST?panel.contrast:id==BAR_LINK?panel.link:0;
    COLORREF fill=state?mix(ui.bg,ui.accent,hover?19:11):hover?ui.hi:ui.fill;
    buttonBox(d,0,0,w,h,radiusFor(h),fill,hover?ui.activePage:state?mix(ui.bg,ui.accent,36):ui.edge,state);
    int inset=(id<BAR_PRESET||id==BAR_CONTRAST||id==BAR_LINK)?28:0;
    if(state)textAt(d,7,0,20,h,state==1?L"\xE73E":L"\xE738",ui.symbol,ui.activePage,DT_CENTER);
    else if(inset)box(d,11,10,12,12,3,noOutline()?mix(ui.bg,ui.fg,20):ui.bg,ui.edge);
    textAt(d,inset+3,0,w-inset-6,h,label,ui.body,state?ui.activePage:ui.fg,inset?0:DT_CENTER);
}
