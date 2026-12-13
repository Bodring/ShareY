#pragma once
// The two shape fields edit local units. A focused field may have a partial
// draft. Repainting the page must not overwrite it before Enter or blur.
static int shapeDraft;
static BOOL syncingShape;
static int shapeFieldAt(POINT p){
    if(ui.tab!=LOOK_SHAPE||p.x<u(ui.right-78)||p.x>=u(ui.right))return 0;
    if(p.y>=u(485)&&p.y<u(518))return RAD_VALUE;
    if(p.y>=u(537)&&p.y<u(570))return PIX_VALUE;
    return 0;
}
static void setShapeNumber(int id,int n){
    syncingShape=TRUE;SetDlgItemInt(mainWnd,id,n,FALSE);syncingShape=FALSE;
}
static int shapeNumber(int id){
    return id==RAD_VALUE?radiusPercent(buttonRadius(&ui.edit)):ui.edit.v[PIXEL_STEP];
}
static void syncShapeNumbers(void){
    if(ui.tab!=LOOK_SHAPE||!mainWnd)return;
    for(int id=RAD_VALUE;id<=PIX_VALUE;id++){
        if(id==shapeDraft)continue;
        BOOL ok;int v=(int)GetDlgItemInt(mainWnd,id,&ok,FALSE),wanted=shapeNumber(id);
        if(!ok||v!=wanted)setShapeNumber(id,wanted);
    }
}
static void finishShapeNumber(int id,BOOL accept,BOOL blur){
    HWND field=GetDlgItem(mainWnd,id);
    int limit=id==RAD_VALUE?100:meta[PIXEL_STEP].max;
    BOOL ok;int value=(int)GetDlgItemInt(mainWnd,id,&ok,FALSE);
    WCHAR text[16];GetWindowTextW(field,text,ARRAYSIZE(text));
    ok=ok&&value>=0&&value<=limit&&!text[wcsspn(text,L"0123456789")];
    if(accept&&!ok&&!blur){
        if(!testing)MessageBeep(MB_ICONWARNING);
        SendMessageW(field,EM_SETSEL,0,-1);return;
    }
    shapeDraft=0;
    if(accept&&ok&&adjustSlider(id==RAD_VALUE?RADIUS:PIXEL_STEP,id==RAD_VALUE?percentRadius(value):value))
        requestSave();
    setShapeNumber(id,shapeNumber(id));
    if(!blur)SendMessageW(field,EM_SETSEL,0,-1);
}
static BOOL sliderWheel(WPARAM keys,LPARAM pos){
    if(!mainWnd||!ui.ready||ui.busy||ui.switching||GetCapture()||(GET_KEYSTATE_WPARAM(keys)&(MK_CONTROL|MK_SHIFT)))return FALSE;
    if(ui.tab!=LOOK_SHAPE&&ui.tab!=6)return FALSE;
    POINT pt={GET_X_LPARAM(pos),GET_Y_LPARAM(pos)};
    const int track[]={RSLIDER,PSLIDER,FMT_QUALITY,FMT_COMPRESSION};
    const int field[]={RAD_VALUE,PIX_VALUE,OPT+QUALITY,OPT+COMPRESSION};
    const int key[]={RADIUS,PIXEL_STEP,QUALITY,COMPRESSION};
    for(int slot=0;slot<4;slot++){
        HWND w=GetDlgItem(mainWnd,track[slot]);
        if(!(GetWindowLongPtrW(w,GWL_STYLE)&WS_VISIBLE))continue;
        RECT r,number;GetWindowRect(w,&r);GetWindowRect(GetDlgItem(mainWnd,field[slot]),&number);
        r.right=number.right+u(slot<2?34:8);
        if(!PtInRect(&r,pt))continue;
        int steps=sliderNotches(slot,GET_WHEEL_DELTA_WPARAM(keys));
        if(!steps)return TRUE;
        if(shapeDraft)finishShapeNumber(shapeDraft,TRUE,TRUE);
        int k=key[slot],old=slot<2?(slot?ui.edit.v[PIXEL_STEP]:buttonRadius(&ui.edit)):formatValue(k);
        int next=max(meta[k].min,min(meta[k].max,old+steps));
        if(next!=old){
            if(slot<2)adjustSlider(k,next);else setFormatValue(k,next);
            requestSave();
        }
        if(GetFocus()==GetDlgItem(mainWnd,field[slot]))SendDlgItemMessageW(mainWnd,field[slot],EM_SETSEL,0,-1);
        return TRUE;
    }
    return FALSE;
}
