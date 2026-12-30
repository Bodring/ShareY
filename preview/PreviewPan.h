#pragma once

// The editor already owns mouse capture. Store the original camera rather than
// deltas so slow drags, clamping at an edge and Esc are lossless at every zoom.
static BOOL pvCanPan(void){
    return pvCanvasStage()&&editorUnobstructed()&&!measuring&&!scan.kind&&!footer.help&&
           !footer.down&&!footer.swallow&&!lb.drag&&(!shot.down||shot.review);
}
static BOOL pvPanKey(void){
    return pvCanPan()&&GetKeyState(VK_SPACE)<0&&GetKeyState(VK_CONTROL)>=0&&GetKeyState(VK_MENU)>=0;
}
static BOOL pvPanInput(HWND w,UINT message,POINT pt){
    if(!ed.dragView){
        if(message!=WM_LBUTTONDOWN||!pvPanKey()||barHit(pt)||markBarHit(pt)||editorBarHit(pt))return FALSE;
        ed.dragView=TRUE;ed.stopView=FALSE;
        ed.grabView=pt;ed.savedView=ed.pan;
        footer.focus=footer.hot=0;hoverBar(w,0);assistMove(w,pt,FALSE,FALSE);
        barRedraw(w,footer.band.area);
        if(w)SetCursor(LoadCursorW(NULL,IDC_SIZEALL));
        return TRUE;
    }
    if(!ed.stopView){
        int z=viewScale();
        int dx=ed.savedView.x-ed.pan.x+MulDiv(ed.grabView.x-pt.x,1,z);
        int dy=ed.savedView.y-ed.pan.y+MulDiv(ed.grabView.y-pt.y,1,z);
        if(dx||dy)changeView(w,z,pt,dx,dy);
    }
    if(message==WM_LBUTTONUP){
        ed.dragView=ed.stopView=FALSE;
        if(w)SendMessageW(w,WM_SETCURSOR,(WPARAM)w,MAKELPARAM(HTCLIENT,WM_MOUSEMOVE));
    }
    return TRUE;
}
static void pvPanUndo(HWND w){
    ed.pan=ed.savedView;ed.stopView=TRUE;
    barRedraw(w,lb.desktop);
}
