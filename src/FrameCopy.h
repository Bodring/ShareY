#pragma once
// Capture the native editor itself only on a second, explicit capture command.
// Recompose the current view into the requested rect. The source frame and
// editable selection are immutable and the temporary mapping has no file.
static RECT copyBounds(void){
    return (RECT){min(lb.copyStart.x,lb.copyEnd.x), min(lb.copyStart.y,lb.copyEnd.y),
                  max(lb.copyStart.x,lb.copyEnd.x), max(lb.copyStart.y,lb.copyEnd.y)};
}
static BOOL renderCopy(RECT rect,UINT command){
    Session *s=shot.ctl;
    DWORD size=syScreenRectBytes(rect.left,rect.top,rect.right,rect.bottom);
    if(!s||s->reserved||!shot.decision||!shot.bgra||!size||rect.left==LONG_MIN||rect.top==LONG_MIN)return FALSE;
    int width=rect.right-rect.left,height=rect.bottom-rect.top;
    HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,size,NULL);
    if(!map)return FALSE;
    BITMAPINFO bi=shot.header;bi.bmiHeader.biWidth=width;bi.bmiHeader.biHeight=-height;
    void *target=NULL;
    HDC dc=CreateCompatibleDC(NULL);
    HBITMAP image=dc?CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&target,map,0):NULL;
    HANDLE remote=NULL;
    if(image&&target){
        HGDIOBJ old=SelectObject(dc,image);
        BOOL was=shot.drawn;shot.drawn=FALSE;
        if(old&&old!=HGDI_ERROR&&SetViewportOrgEx(dc,-rect.left,-rect.top,NULL)){
            studioPaint(dc,rect);
            if(GdiFlush()&&shot.drawn)DuplicateHandle(GetCurrentProcess(),map,worker,&remote,0,FALSE,DUPLICATE_SAME_ACCESS);
        }
        shot.drawn=was;if(old&&old!=HGDI_ERROR)SelectObject(dc,old);
    }
    if(dc)DeleteDC(dc);if(image)DeleteObject(image);CloseHandle(map);
    if(!remote)return FALSE;
    s->panelWidth=width;s->panelHeight=height;s->panelFrame=(INT64)(INT_PTR)remote;
    InterlockedExchange(&s->reserved,(LONG)command);SetEvent(shot.decision);
    return TRUE;
}
static void dirtyCopy(HWND w){
    if(!lb.inspectDrag||!w)return;
    SelectionMark mark={.area=copyBounds(),.active=TRUE};
    RECT bands[5];int n=markBands(&mark,bands);
    for(int i=1;i<n;i++)barRedraw(w,bands[i]);
}
static void cancelInspect(HWND w){
    dirtyCopy(w);lb.inspect=lb.inspectDrag=FALSE;
    barRedraw(w,lb.box);
}
static void copyGuide(HDC dc){
    if(!lb.inspect)return;
    RECT area=lb.inspectDrag?copyBounds():lb.box;
    HBRUSH ink=(HBRUSH)GetStockObject(DC_BRUSH);
    SetDCBrushColor(dc,RGB(20,20,20));FrameRect(dc,&area,ink);
    InflateRect(&area,-1,-1);SetDCBrushColor(dc,shot.accent);FrameRect(dc,&area,ink);
}
static void copyInput(HWND w,UINT m,POINT p){
    if(m==WM_LBUTTONDOWN){
        lb.copyStart=lb.copyEnd=p;lb.inspectDrag=TRUE;
        barRedraw(w,lb.box);return;
    }
    if(!lb.inspectDrag)return;
    dirtyCopy(w);lb.copyEnd=p;dirtyCopy(w);
    if(m==WM_LBUTTONUP){
        RECT area=copyBounds();cancelInspect(w);
        if(area.right-area.left>=3&&area.bottom-area.top>=3&&!renderCopy(area,109))
            report(w,P(40));
    }
}
static BOOL inspectFrame(UINT command){
    if(lb.press||shot.grip||lb.inspect||shot.ctl->reserved)return FALSE;
    if(command==109){
        lb.inspect=TRUE;if(shot.early)KillTimer(shot.early,BAR_TOOLTIP);
        barRedraw(shot.early,lb.box);return TRUE;
    }
    if(testing)return renderCopy(lb.work,110);
    CaptureDisplay target;RECT desktop=virtualDesktop(),frame=frameDesktop(),r,clipped;
    return displayAtPointer(&target)&&EqualRect(&desktop,&frame)&&!shot.ctl->layoutChanged&&
        singleDisplayBounds(desktop,target.info.rcMonitor,GetSystemMetrics(SM_CMONITORS),&r)&&
        IntersectRect(&clipped,&r,&lb.desktop)&&EqualRect(&r,&clipped)&&renderCopy(r,SY_MONITOR);
}
