#pragma once
// Use the same layout for the sample, hit testing and the insertion line.
typedef struct {int x,pitch,n,tool[LB_TOOLS];} BarStrip;
static struct {int tool,slot,origin;} barDrag;
static BarStrip barStrip(void){
    BarStrip b={0};
    for(int i=0;i<LB_TOOLS;i++)if(panel.on[panel.order[i]])b.tool[b.n++]=panel.order[i];
    b.pitch=min(ui.edit.v[COMPACT]?30:34,(ui.right-ui.left-16)/max(1,b.n));
    b.x=(ui.left+ui.right-b.pitch*b.n)/2;
    return b;
}
static int stripIndex(BarStrip b,int x,int y){
    if(y<108||y>=150||x<b.x||x>=b.x+b.n*b.pitch)return -1;
    return (x-b.x)/b.pitch;
}
static void stripDirty(void){
    RECT r={u(ui.left),u(107),u(ui.right),u(151)};InvalidateRect(mainWnd,&r,FALSE);
}
static void stripCancel(void){
    if(!barDrag.tool)return;
    barDrag.tool=0;
    if(GetCapture()==mainWnd)ReleaseCapture();
    stripDirty();
}
static void stripDrop(BarStrip b,int from,int to){
    if(from<0||to<0||from==to||from>=b.n||to>=b.n)return;
    int moving=b.tool[from],step=from<to?1:-1;
    for(int k=from;k!=to;k+=step)b.tool[k]=b.tool[k+step];
    b.tool[to]=moving;
    // Hidden tools keep their positions, even between two visible neighbors.
    BarPrefs next=panel;
    for(int i=0,k=0;i<LB_TOOLS;i++)if(panel.on[panel.order[i]])next.order[i]=b.tool[k++];
    panelWarning=0;
    if(barWrite(dataDir,&next))panel=next;else panelWarning=BO_FAILURE;
    moveItems();
}
static BOOL stripMouse(HWND w,UINT msg,LPARAM pos){
    if(msg==WM_CAPTURECHANGED||msg==WM_CANCELMODE){stripCancel();return FALSE;}
    if(msg!=WM_LBUTTONDOWN&&msg!=WM_LBUTTONUP&&msg!=WM_MOUSEMOVE)return FALSE;
    if(msg!=WM_LBUTTONDOWN&&!barDrag.tool)return FALSE;
    int x=logical(GET_X_LPARAM(pos)),y=logical(GET_Y_LPARAM(pos));
    BarStrip b=barStrip();int k=stripIndex(b,x,y);
    if(msg==WM_LBUTTONDOWN){
        if(k<0)return FALSE;
        SetCapture(w);if(GetCapture()!=w)return TRUE;
        barDrag.tool=b.tool[k];barDrag.slot=barDrag.origin=k;stripDirty();return TRUE;
    }
    int slot=y<92||y>166||x<b.x-20||x>b.x+b.pitch*b.n+20?-1:
        max(0,min(b.n-1,(x-b.x)/b.pitch));
    if(msg==WM_MOUSEMOVE){
        if(slot!=barDrag.slot){barDrag.slot=slot;stripDirty();}
        return TRUE;
    }
    int tool=barDrag.tool,from=barDrag.origin;stripCancel();
    if(slot>=0&&from<b.n&&b.tool[from]==tool){
        stripDrop(b,from,slot);
        SetFocus(GetDlgItem(w,BAR_TOOL+tool-1));
    }
    return TRUE;
}
