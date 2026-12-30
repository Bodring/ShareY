#pragma once
#include "EditorBarWords.h"
static struct {
    RECT box,key[LB_BODY],tip,desktop,work;
    int radius,step,gap,icon,hover,press,prior,tipScale;
    BOOL visible,drag,contrast,raised,hidden,manual,customRadius;
    int fade,layoutScale;
    BOOL inspect,inspectDrag,escHeld;
    POINT copyStart,copyEnd;
    POINT grab;
    HFONT font,zoomFont;
    WCHAR heading[160];LPCWSTR detail;int lineHeight;BOOL swatch;
    int order[LB_TOOLS],count;
    int dividerOffset[LB_BODY];
    int propertyShift;
    ULONGLONG clickTime;
    POINT click;
} lb;
static int captureMonitorScale(RECT bounds,UINT dpi){
    if(lb.visible&&lb.layoutScale&&EqualRect(&bounds,&lb.work))return lb.tipScale;
    return min(240,captureScale(dpi));
}
static void endLaunchBar(void){
    if(shot.early&&lb.visible)KillTimer(shot.early,BAR_TOOLTIP);
    if(lb.font)DeleteObject(lb.font);
    if(lb.zoomFont)DeleteObject(lb.zoomFont);
    ZeroMemory(&lb,sizeof(lb));
}
static void readBarLayout(void){
    BarPrefs p;barRead(&p);lb.raised=cfg.raised&&!highContrast();lb.radius=p.radius;lb.contrast=p.contrast;lb.count=0;
    lb.customRadius=!p.link;
    for(int i=0;i<LB_TOOLS;i++)if(p.on[p.order[i]])lb.order[lb.count++]=p.order[i];
}
static int barSurfaceRadius(int scale,int limit){
    if(lb.customRadius)return min(limit,MulDiv(lb.radius,scale,max(1,lb.tipScale)));
    return captureRadius(scale,limit);
}
static int barControlRadius(int scale,int limit){
    return lb.customRadius?barSurfaceRadius(scale,limit):captureControlRadius(scale,limit);
}
// Selection, drawing, labels, inserts, effects, scale/settings, history, confirmation.
static int barGroup(int id){
    if(id==LB_MOVE)return 0;
    if(id<=LB_TOOLS)return id<=4?1:id<=9?2:id<=12?3:id<=16?4:5;
    if(id==LB_SCALE||id==LB_SETTINGS)return 6;
    return id==LB_OK||id==LB_CANCEL?8:7;
}
static void arrangeLaunchBar(RECT bounds,int scale){
    int compact=cfg.v[COMPACT],step,gap,extra,cols,rows,height;
    int maxWidth=bounds.right-bounds.left-4;
    int room=bounds.bottom-bounds.top,requested=scale;
    if(maxWidth<88||room<32)return;
    int actions=cfg.v[FRAME_BUTTONS];
    if(!actions&&(inProject()||shot.review||!autoCompleteShot()||shot.ctl->tool>3))actions=3;
    BOOL scaling=shot.decision!=NULL;
    int wanted=renderSource?(compact?76:88):(compact?88:100);
    BOOL history=scaling&&shot.ctl->cmd!=SCROLL_REGION;
    int count=lb.count+1+scaling+3*history+!!(actions&1)+!!(actions&2);
    // Keep the configured scale unless wrapped rows would crowd out the
    // property menus. Never persist the constrained size as a preference.
    int budget=scaling&&room>=220?min(room/3,room-170):room;
    int baseStep=captureStep(compact);
    for(scale=min(scale,100*min(maxWidth,room)/baseStep);;scale--){
        gap=max(2,MulDiv(4,scale,100));
        step=max(16,MulDiv(baseStep,scale,100));
        gap=min(gap,(maxWidth-64)/2);
        step=min(step,(maxWidth-2*gap)/4);
        gap=min(gap,step/4);
        extra=scaling?min(maxWidth-2*gap-2*step,max(56,MulDiv(wanted,scale,100))-step):0;
        // Use the short zoom caption before adding a row just for Settings.
        int overflow=count*step+extra+2*gap-maxWidth;
        if(history&&overflow>0&&overflow<=step&&overflow<=extra)extra-=overflow;
        cols=min(count,(maxWidth-2*gap-extra)/step);
        if(cols<1)return;
        rows=(count+cols-1)/cols;
        if(rows>1)cols=(count+rows-1)/rows;
        height=rows*step+2*gap;
        if(height<=budget||scale<=40)break;
    }
    if(height>room)return;
    lb.layoutScale=requested;lb.propertyShift=0;
    int tipScale=max(75,min(240,scale));
    if(lb.tipScale!=tipScale){
        if(lb.font){DeleteObject(lb.font);lb.font=NULL;}
        if(lb.zoomFont){DeleteObject(lb.zoomFont);lb.zoomFont=NULL;}
    }
    int slot=lb.count+1,ids[LB_BODY],cuts[LB_BODY+1]={0},ends[LB_BODY+1]={0};
    // Custom interleaved tools stay together instead of drawing a rule
    // between every pair. Fixed commands still form their own groups.
    BOOL grouped=TRUE;
    for(int j=1;j<lb.count;j++)
        if(barGroup(lb.order[j])<barGroup(lb.order[j-1]))grouped=FALSE;
    for(int j=0;j<count;j++){
        int id=j==0?LB_MOVE:j<slot?lb.order[j-1]:scaling&&j==slot?LB_SCALE:
               history&&j==slot+1?LB_SETTINGS:history&&j==slot+2?LB_UNDO:history&&j==slot+3?LB_REDO:
               j==count-1&&(actions&2)?LB_CANCEL:LB_OK;
        ids[j]=id;
        BOOL split=j>1&&(grouped||id>LB_TOOLS)&&barGroup(ids[j-1])!=barGroup(id);
        cuts[j+1]=cuts[j]+split;
    }
    for(int line=1;line<=rows;line++)ends[line]=min(count,line*cols);
    int spacing=MulDiv(compact?6:10,scale,100),available=maxWidth-2*gap;
    // Balance a wrapped pair at a group boundary if both lines fit.
    if(rows==2){
        int best=INT_MAX;
        for(int j=2;j<count;j++)if(cuts[j+1]!=cuts[j]){
            int a=j*step+(slot<j?extra:0)+cuts[j]*spacing;
            int b=(count-j)*step+(slot>=j?extra:0)+(cuts[count]-cuts[j+1])*spacing;
            if(max(a,b)<=available&&abs(a-b)<best){best=abs(a-b);ends[1]=j;}
        }
    }
    // Preserve hit targets and the original number of rows on narrow screens.
    int widths[LB_BODY],rules[LB_BODY],width=0;
    for(int line=0;line<rows;line++){
        int start=ends[line],end=ends[line+1];
        widths[line]=(end-start)*step+(start<=slot&&slot<end?extra:0);
        rules[line]=cuts[end]-cuts[start+1];
        if(rules[line])spacing=min(spacing,(available-widths[line])/rules[line]);
    }
    if(spacing<4)spacing=0;
    for(int line=0;line<rows;line++){
        widths[line]+=rules[line]*spacing;
        width=max(width,widths[line]+2*gap);
    }
    int x=bounds.left+(bounds.right-bounds.left-width)/2,y=bounds.top;
    lb.box=(RECT){x,y,x+width,y+height};lb.step=step;lb.gap=gap;
    lb.icon=captureIcon(scale,step-2*gap);
    lb.radius=min(step/2,MulDiv(lb.radius,scale,100));
    lb.tipScale=tipScale;lb.work=bounds;
    int inset=max(1,gap/3);
    ZeroMemory(lb.key,sizeof(lb.key));
    ZeroMemory(lb.dividerOffset,sizeof(lb.dividerOffset));
    for(int line=0;line<rows;line++){
        int tx=x+(width-widths[line])/2,ty=y+gap+line*step;
        for(int j=ends[line];j<ends[line+1];j++){
            int id=ids[j],span=step+(id==LB_SCALE?extra:0);
            if(spacing&&j>ends[line]&&cuts[j+1]!=cuts[j]){
                tx+=spacing;lb.dividerOffset[id]=inset+(spacing+1)/2;
            }
            lb.key[id]=(RECT){tx+inset,ty+inset,tx+span-inset,ty+step-inset};
            tx+=span;
        }
    }
    lb.visible=TRUE;
}
static void beginLaunchBar(void){
    endLaunchBar();readBarLayout();
    Session *s=shot.ctl;
    // A scrolling series always uses an unmarked rectangle, even when the
    // user hid that tool in their normal capture toolbar.
    if(s->cmd==SCROLL_REGION){
        lb.count=1;lb.order[0]=1;s->tool=1;
    }else if(shot.decision&&!s->tool&&!shot.down){
        int region=0;
        for(int i=0;i<lb.count;i++)if(lb.order[i]<=3&&(!region||lb.order[i]==1))region=lb.order[i];
        if(region>1)s->tool=region;
    }
    RECT bounds={0,0,s->width,s->height};lb.desktop=bounds;
    if(inProject())bounds=projectView;
    UINT dx=96,dy=96;
    if(!testing){
        POINT p;GetCursorPos(&p);
        HMONITOR monitor=windowArea()?MonitorFromWindow((HWND)(INT_PTR)s->target,MONITOR_DEFAULTTONEAREST):
                         MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST);
        MONITORINFO info={.cbSize=sizeof(info)};
        if(GetMonitorInfoW(monitor,&info)){
            OffsetRect(&info.rcMonitor,-s->left,-s->top);
            RECT visible;
            if(IntersectRect(&visible,&info.rcMonitor,&bounds))bounds=visible;
            if(FAILED(GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&dx,&dy)))dx=96;
        }
    }
    arrangeLaunchBar(bounds,captureScale(dx));
}
static void barRedraw(HWND w,RECT rect){
    if(inProject()&&EqualRect(&rect,&lb.desktop))rect=projectView;
    if(w&&!IsRectEmpty(&rect))InvalidateRect(w,&rect,FALSE);
}
static void updateSizeButton(HWND w){barRedraw(w,lb.key[LB_SCALE]);}
static void barRoomForProperties(HWND w,BOOL enable){
    int dy=-lb.propertyShift;
    if(enable){
        int above=lb.box.top-lb.work.top,below=lb.work.bottom-lb.box.bottom;
        if(lb.drag||max(above,below)>=180)return;
        // Temporarily clear one side of a manually positioned toolbar.
        // Returning to a tool without properties restores its exact anchor.
        dy=above>below?min(below,180-above):-min(above,180-below);
    }
    if(!dy)return;
    barRedraw(w,lb.box);
    OffsetRect(&lb.box,0,dy);
    for(int i=1;i<LB_BODY;i++)if(!IsRectEmpty(&lb.key[i]))OffsetRect(&lb.key[i],0,dy);
    lb.propertyShift+=dy;
    barRedraw(w,lb.box);
}
static BOOL historyAvailable(int id);
static void redrawBarConfirm(HWND w){
    if(!lb.visible)return;
    if(!cfg.v[FRAME_BUTTONS]&&shot.ctl){
        BOOL show=inProject()||shot.review||!autoCompleteShot()||shot.ctl->tool>3;
        if(show==IsRectEmpty(&lb.key[LB_OK])){
            RECT old=lb.box;int radius=lb.radius;
            arrangeLaunchBar(lb.work,lb.layoutScale);
            lb.radius=radius;
            int dx=max(lb.work.left-lb.box.left,min(old.left-lb.box.left,lb.work.right-lb.box.right));
            int dy=max(lb.work.top-lb.box.top,min(old.top-lb.box.top,lb.work.bottom-lb.box.bottom));
            if(!lb.manual)dx=dy=0;
            OffsetRect(&lb.box,dx,dy);
            for(int i=1;i<LB_BODY;i++)if(!IsRectEmpty(&lb.key[i]))OffsetRect(&lb.key[i],dx,dy);
            barRedraw(w,old);barRedraw(w,lb.box);
        }
    }
    if(shot.review&&cfg.autoBar&&!lb.manual&&!inProject()&&lb.visible){
        RECT area=selectionRect(),overlap;
        int clearance=max(14,MulDiv(8,shot.tagScale,100));
        InflateRect(&area,clearance,clearance);
        if(IntersectRect(&overlap,&lb.box,&area)){
            int h=lb.box.bottom-lb.box.top,width=lb.box.right-lb.box.left;
            int reserve=shot.mark.active?shot.mark.tag.bottom-shot.mark.tag.top+lb.gap:0;
            int below=lb.work.bottom-area.bottom,above=area.top-lb.work.top;
            int dx=0,dy=0;
            // Keep the dimensions next to the crop, then the tools. A tall
            // crop can leave space at the side even when neither end fits.
            if(below>=h)dy=area.bottom+(below>=h+reserve?reserve:0)-lb.box.top;
            else if(above>=h)dy=area.top-(above>=h+reserve?reserve:0)-lb.box.bottom;
            else if(area.right+width<=lb.work.right)dx=area.right-lb.box.left;
            else if(area.left-width>=lb.work.left)dx=area.left-lb.box.right;
            if(dx||dy){
                barRedraw(w,lb.box);OffsetRect(&lb.box,dx,dy);
                for(int i=1;i<LB_BODY;i++)if(!IsRectEmpty(&lb.key[i]))OffsetRect(&lb.key[i],dx,dy);
                barRedraw(w,lb.box);
            }
        }
    }
    refreshSelectionTag(w);
    barRedraw(w,lb.key[LB_OK]);
}
static void barProximity(HWND w,POINT p,BOOL moving){
    RECT r=lb.box;
    int dx=max(0,max(r.left-p.x,p.x-r.right)),dy=max(0,max(r.top-p.y,p.y-r.bottom));
    int fade=moving?max(0,255-MulDiv(max(dx,dy),255,max(1,lb.step*2))):0;
    if(fade!=lb.fade){lb.fade=fade;barRedraw(w,r);}
}
static int barHit(POINT p){
    if(!lb.visible||lb.hidden||lb.fade||!PtInRect(&lb.box,p))return 0;
    for(int id=1;id<LB_BODY;id++)if(PtInRect(&lb.key[id],p))return id;
    return LB_BODY;
}
static BOOL barCursor(void){
    if(!lb.visible)return FALSE;
    POINT p;if(!GetCursorPos(&p))return FALSE;
    int i=lb.drag?LB_MOVE:barHit(framePoint(p));
    if(!i)return FALSE;
    SetCursor(LoadCursorW(NULL,i==LB_MOVE?IDC_SIZEALL:i==LB_BODY?IDC_ARROW:IDC_HAND));return TRUE;
}
static LPCWSTR scaleTip(void);
static LPCWSTR barLabel(int id){
    if(id==LB_SETTINGS)return barWord(0);
    if(id==LB_SCALE)return scaleTip();
    if(id==LB_UNDO)return editorBarWord(EH_UNDO);
    if(id==LB_REDO)return editorBarWord(EH_REDO);
    if(id>0&&id<=LB_TOOLS)return roleText(35+id);
    if(id==LB_MOVE&&shot.ctl&&shot.ctl->cmd==SCROLL_REGION)return captureLabel(PLAIN_SCROLL);
    if(id==LB_MOVE){
        static const WCHAR *const labels[LANG_COUNT]={L"Правая кнопка — настроить панель",L"Right-click to customize",
            L"Rechtsklick zum Anpassen",L"Clic derecho para personalizar",L"Clic droit pour personnaliser",L"右键自定义工具栏"};
        return labels[currentLanguage];
    }
    if(id==LB_OK)return editorBarWord(EH_DONE);
    if(id==LB_CANCEL)return boLabel(BO_CANCEL);
    return L"";
}
static void barBox(HDC,RECT,int,COLORREF,COLORREF);
// Measure the realised face, including the M1 text scale. A fixed-size
// control only needs a smaller font if its particular translation overflows.
// A negative baseline leaves an already aligned rectangle unchanged.
static void barFitLine(HDC dc,RECT r,LPCWSTR text,UINT align,int baseline){
    RECT measure={0};
    UINT flags=DT_SINGLELINE|DT_NOPREFIX;
    DrawTextW(dc,text,-1,&measure,flags|DT_CALCRECT);
    int w=r.right-r.left,h=r.bottom-r.top;
    HFONT original=GetCurrentObject(dc,OBJ_FONT),fit=NULL;
    LOGFONTW lf;
    if(w>0&&h>0&&(measure.right>w||measure.bottom>h)&&GetObjectW(original,sizeof(lf),&lf)){
        int size=abs(lf.lfHeight);
        while(size>8&&(measure.right>w||measure.bottom>h)){
            int target=min(size*w/max(1,measure.right),size*h/max(1,measure.bottom));
            size=max(8,min(size-1,target));lf.lfHeight=-size;
            HFONT next=CreateFontIndirectW(&lf);
            if(!next)break;
            SelectObject(dc,next);
            if(fit)DeleteObject(fit);
            fit=next;SetRectEmpty(&measure);
            DrawTextW(dc,text,-1,&measure,flags|DT_CALCRECT);
        }
    }
    if(baseline<0)DrawTextW(dc,text,-1,&r,flags|DT_VCENTER|DT_END_ELLIPSIS|align);
    else captionDraw(dc,r,text,align,baseline);
    if(fit){SelectObject(dc,original);DeleteObject(fit);}
}
static void barFitCaption(HDC dc,RECT r,LPCWSTR text,UINT align){
    barFitLine(dc,r,text,align,0);
}
static RECT barStack(void);
#include "ToolExamples.h"
static void hoverBar(HWND w,int hit){
    if(lb.hover==hit)return;
    if(w)KillTimer(w,BAR_TOOLTIP);
    barRedraw(w,lb.tip);SetRectEmpty(&lb.tip);
    if(lb.hover>0&&lb.hover<LB_BODY)barRedraw(w,lb.key[lb.hover]);
    lb.hover=hit;
    if(hit>0&&hit<LB_BODY)barRedraw(w,lb.key[hit]);
    if(w&&barLabel(hit)[0])SetTimer(w,BAR_TOOLTIP,350,NULL);
}
static void barMove(HWND w,POINT p){
    lb.propertyShift=0;
    RECT r=lb.box;
    int dx=max(lb.work.left-r.left,min(p.x-lb.grab.x-r.left,lb.work.right-r.right));
    int dy=max(lb.work.top-r.top,min(p.y-lb.grab.y-r.top,lb.work.bottom-r.bottom));
    if(!dx&&!dy)return;
    lb.manual=TRUE;
    barRedraw(w,r);OffsetRect(&lb.box,dx,dy);
    for(int i=1;i<LB_BODY;i++)if(!IsRectEmpty(&lb.key[i]))OffsetRect(&lb.key[i],dx,dy);
    barRedraw(w,lb.box);
}
static void barSymbol(HDC dc,int id,RECT k,COLORREF ink){
    int cx=(k.left+k.right)/2,cy=(k.top+k.bottom)/2,n=lb.icon;
    if(id<=LB_TOOLS||id==LB_SETTINGS){
        int role=id==LB_SETTINGS?roleIndex(L"common/settings"):35+id;
        if(!packBlit(dc,role,ip.editor,cx-n/2,cy-n/2,n,ink,255))
            packBlit(dc,role,1,cx-n/2,cy-n/2,n,ink,255);
        return;
    }
    if(id==LB_MOVE){
        int g=max(2,n/5);
        for(int x=-1;x<=1;x+=2)for(int y=-1;y<=1;y++)
            smoothBox(dc,cx+x*g/2-g/4,cy+y*g-g/4,max(2,g/2),max(2,g/2),g/3,ink,ink);
        return;
    }
    // The classic set does not supply all shell controls.
    LPCWSTR role=id==LB_UNDO?L"common/undo":id==LB_REDO?L"common/redo":id==LB_OK?L"common/check":L"common/close";
    BYTE alpha=historyAvailable(id)?255:82;
    if(!packBlitRaw(dc,roleIndex(role),1,cx-n/2,cy-n/2,n,ink,alpha)){
        RECT area=k;SetTextColor(dc,ink);SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,id==LB_UNDO?L"↶":id==LB_REDO?L"↷":id==LB_OK?L"✓":L"×",-1,&area,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    }
}
static void barBox(HDC dc,RECT b,int radius,COLORREF bg,COLORREF edge){
    smoothBoxStep(dc,b.left,b.top,b.right-b.left,b.bottom-b.top,radius,bg,noOutline()?bg:edge,MulDiv(pixelStep,lb.tipScale,100));
}
static int barPixelStep(void){return pixelStep?max(1,MulDiv(pixelStep,lb.tipScale,100)):0;}
static int barButtonRadius(int width,int height,int fallback){
#ifdef SY_M1_METRICS
    if(!lb.customRadius)return pvButtonRadius(&pvStyle,width,height,fallback);
#endif
    return fallback;
}
static void barButton(HDC dc,RECT r,int radius,COLORREF face,COLORREF edge,BOOL down){
    radius=barButtonRadius(r.right-r.left,r.bottom-r.top,radius);
    if(!lb.raised||!relief(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,radius,barPixelStep(),face,edge,down))
        barBox(dc,r,radius,face,edge);
}
// Rasterize the common surface once per paint, even with every tool enabled.
static void barRestingKeys(HDC dc,COLORREF face,COLORREF edge,int active){
    POINT pos[LB_BODY];int count=0,side=0;
    for(int i=1;i<LB_BODY;i++){
        if(i==LB_SCALE||i==LB_MOVE||i==active||i==lb.hover||i==lb.press)continue;
        RECT r=lb.key[i];if(IsRectEmpty(&r)||!RectVisible(dc,&r))continue;
        side=r.right-r.left;pos[count++]=(POINT){r.left,r.top};
    }
    int radius=barButtonRadius(side,side,lb.radius);
    if(count&&!reliefRun(dc,pos,count,side,side,radius,barPixelStep(),face,edge,FALSE))
        for(int i=0;i<count;i++)smoothBoxStep(dc,pos[i].x,pos[i].y,side,side,radius,face,noOutline()?face:edge,barPixelStep());
}
static void barContrast(HDC dc,int i,RECT k,COLORREF ink,COLORREF bg){
    if(!lb.contrast||i>LB_TOOLS)return;
    COLORREF plate=barPlate(i,lb.icon,ink,bg);if(plate==CLR_INVALID)return;
    int cx=(k.left+k.right)/2,cy=(k.top+k.bottom)/2,sz=min(lb.icon+4,lb.step-3);
    smoothBoxStep(dc,cx-sz/2,cy-sz/2,sz,sz,min(sz/2,lb.radius),plate,plate,MulDiv(pixelStep,lb.tipScale,100));
}
static void scaleButtonPaint(HDC dc,RECT r,COLORREF bg);
static void scaleOpen(HWND w);
static BOOL optionsVisible(void);
static void paintSolidBar(HDC dc,RECT clip){
    if(!lb.visible||!shot.haveFrame||!shot.ctl)return;
    COLORREF bg=capturePaper(),line=captureEdge(bg);
    RECT overlap;
    if(IntersectRect(&overlap,&clip,&lb.box)&&RectVisible(dc,&lb.box)){
        barBox(dc,lb.box,barSurfaceRadius(lb.tipScale,lb.step/2),bg,line);
        int active=shot.ctl->tool?shot.ctl->tool:1;
        COLORREF rest=lb.raised?mix(bg,shot.ink,4):bg;
        if(lb.raised)barRestingKeys(dc,rest,mix(bg,shot.ink,11),active);
        for(int i=1;i<LB_BODY;i++){
            RECT k=lb.key[i];
            if(lb.dividerOffset[i]){
                int x=k.left-lb.dividerOffset[i],y=(k.top+k.bottom-lb.icon)/2;
                captureDivider(dc,x,y,lb.icon,lb.tipScale,bg);
            }
            if(IsRectEmpty(&k)||!RectVisible(dc,&k))continue;
            if(i==LB_SCALE){scaleButtonPaint(dc,k,bg);continue;}
            BOOL selected=i==active,hot=i==lb.hover||i==lb.press||(i==LB_SETTINGS&&optionsVisible());
            COLORREF ink=shot.ink,button=i==LB_MOVE?bg:rest;
            if(selected||hot){
                COLORREF fill=i==LB_CANCEL?RGB(198,51,47):selected?shot.accent:mix(bg,ink,13);
                if(i==LB_CANCEL)ink=RGB(255,255,255);
                else if(selected)ink=(GetRValue(fill)*299+GetGValue(fill)*587+GetBValue(fill)*114>150000)?RGB(20,24,31):RGB(250,251,252);
                button=fill;
                BOOL outlined=selected&&(lb.raised||(ip.editor==0&&!noOutline()));
                if(outlined){
                    fill=mix(bg,shot.accent,19);ink=abs(cdLum(shot.accent)-cdLum(fill))>78?shot.accent:shot.ink;
                    button=fill;
                }
                barButton(dc,k,lb.radius,fill,outlined?shot.accent:fill,i==lb.press);
            }else if(i==LB_OK)ink=shot.mark.review?shot.accent:mix(bg,ink,32);
            barContrast(dc,i,k,ink,button);barSymbol(dc,i,k,ink);
        }
    }
    if(!IsRectEmpty(&lb.tip)&&RectVisible(dc,&lb.tip)){
        paintToolTip(dc,bg,line);
    }
}

static void paintLaunchBar(HDC dc,RECT clip){
    if(lb.hidden||lb.fade==255)return;
    if(!lb.fade){paintSolidBar(dc,clip);return;}
    RECT r;if(!IntersectRect(&r,&lb.box,&clip)||!RectVisible(dc,&r))return;
    int x=r.left,y=r.top,w=r.right-x,h=r.bottom-y;
    HDC tmp=CreateCompatibleDC(dc);
    HBITMAP bmp=tmp?CreateCompatibleBitmap(dc,w,h):NULL;
    if(bmp){
        HGDIOBJ old=SelectObject(tmp,bmp);
        SetViewportOrgEx(tmp,-x,-y,NULL);
        BitBlt(tmp,x,y,w,h,dc,x,y,SRCCOPY);
        paintSolidBar(tmp,r);
        BLENDFUNCTION blend={AC_SRC_OVER,0,(BYTE)(255-lb.fade),0};
        AlphaBlend(dc,x,y,w,h,tmp,x,y,w,h,blend);
        SelectObject(tmp,old);DeleteObject(bmp);
    }
    if(tmp)DeleteDC(tmp);
}
static void barResume(int phase){
    InterlockedExchange(&shot.ctl->phase,phase);
}
static void studioChoose(HWND w,int id);
static BOOL inStudio(void);
static void undoMark(HWND w,BOOL redo);
static void boOpen(HWND w,POINT p);
static void barChoose(HWND w,int i){
    if(i==LB_SETTINGS&&inStudio()){
        RECT key=lb.key[i];barResume(lb.prior);
        boOpen(w,(POINT){(key.left+key.right)/2,key.bottom});return;
    }
    if(i==LB_UNDO||i==LB_REDO){barResume(lb.prior);if(historyAvailable(i))undoMark(w,i==LB_REDO);barRedraw(w,lb.key[i]);return;}
    if(i==LB_SCALE&&inStudio()){barResume(lb.prior);scaleOpen(w);return;}
    if(i==LB_CANCEL){cancelEarly();return;}
    if(i==LB_OK&&inProject()){barResume(lb.prior);saveDocument(w,TRUE);return;}
    if(i==LB_OK&&shot.review){dragDone();return;}
    if(i>=1&&i<=LB_TOOLS){
        if(inStudio()){barResume(shot.review?DRAGGING:PRESENTED);studioChoose(w,i);return;}
    }
    barResume(lb.prior);
    barRedraw(w,lb.box);
}
static BOOL barKey(HWND w,WPARAM key){
    if(!lb.visible||lb.hidden||lb.press)return FALSE;
    if(key==VK_RETURN&&inProject()&&!lb.hover){saveDocument(w,TRUE);return TRUE;}
    if(key==VK_RETURN&&shot.review&&lb.hover!=LB_SETTINGS){dragDone();return TRUE;}
    if(key==VK_TAB){
        int buttons[LB_BODY],count=0,pos=-1;
        for(int i=0;i<lb.count;i++)buttons[count++]=lb.order[i];
        int extra[]={LB_SCALE,LB_SETTINGS,LB_UNDO,LB_REDO,LB_OK,LB_CANCEL};
        for(unsigned i=0;i<ARRAYSIZE(extra);i++)if(!IsRectEmpty(&lb.key[extra[i]]))buttons[count++]=extra[i];
        if(!count)return FALSE;
        for(int i=0;i<count;i++)if(buttons[i]==lb.hover)pos=i;
        BOOL back=GetKeyState(VK_SHIFT)<0;
        int next=pos<0?(back?count-1:0):(pos+(back?count-1:1))%count;
        hoverBar(w,buttons[next]);if(w)barTip(w);return TRUE;
    }
    if((key==VK_SPACE||key==VK_RETURN)&&lb.hover>0&&lb.hover<LB_BODY&&lb.hover!=LB_MOVE&&
       !IsRectEmpty(&lb.key[lb.hover])&&(!shot.down||shot.review)){
        lb.prior=shot.ctl->phase;barChoose(w,lb.hover);return TRUE;
    }
    return FALSE;
}
static BOOL launchInput(HWND w,UINT msg,POINT p){
    if(!lb.visible||!shot.ctl||shot.grip||(shot.down&&!shot.review))return FALSE;
    Session *s=shot.ctl;
    int hit=barHit(p);
    if(lb.press){
        if(lb.drag)barMove(w,p);
        if(msg==WM_LBUTTONUP){
            int was=lb.press;lb.press=0;lb.drag=FALSE;
            barChoose(w,was==hit?was:0);
        }
        return TRUE;
    }
    if(msg==WM_MOUSEMOVE)hoverBar(w,hit);
    if(msg==WM_LBUTTONDOWN)hoverBar(w,0);
    if(hit){
        if(msg==WM_LBUTTONDOWN){
            lb.press=hit;lb.prior=InterlockedExchange(&s->phase,DRAGGING);
            lb.drag=hit==LB_MOVE;
            lb.grab=(POINT){p.x-lb.box.left,p.y-lb.box.top};
            barRedraw(w,lb.box);
        }
        return TRUE;
    }
    if(msg==WM_LBUTTONDOWN&&shot.review&&(!inStudio()||s->tool<=3)&&gripAt(selectionRect(),viewPoint(p))==GRIP_MOVE){
        ULONGLONG now=GetTickCount64();
        if(lb.clickTime&&now-lb.clickTime<=GetDoubleClickTime()&&
           abs(p.x-lb.click.x)<=GetSystemMetrics(SM_CXDOUBLECLK)&&
           abs(p.y-lb.click.y)<=GetSystemMetrics(SM_CYDOUBLECLK)){dragDone();return TRUE;}
        lb.clickTime=now;lb.click=p;
    }
    return FALSE;
}
