#pragma once
// Native export controls. Coordinates are logical and relative to ui.right.
// A single row plan drives both child HWND positions and background painting.
enum { FMT_PNG=420,FMT_JPEG,FMT_DETAIL,FMT_QUALITY,FMT_COMPRESSION,FMT_QINFO,FMT_CINFO };
static BOOL formatExpanded;
static int formatInfo;
static void moveItems(void);
static void divider(HDC dc,int y);
static void section(HDC dc,int y,LPCWSTR title);
static void row(HDC dc,int y,int h,LPCWSTR title,LPCWSTR sub,int gap);
static void editBorder(HDC dc,int x,int y,int width);

typedef struct {
    LPCWSTR file,threshold,kb,details,size,scale,all,note;
} FormatLabels;
static const FormatLabels exportLabels[LANG_COUNT]={
    {L"Сохранение",L"Перейти на JPEG, если PNG больше",L"КБ",L"Качество и сжатие",
     L"Размер снимка",L"Масштаб области",L"Увеличивать также окна и мониторы",L"Для рендеринга откройте «Захват» → PDF или браузер."},
    {L"Saving",L"Switch to JPEG if the PNG exceeds",L"KB",L"Quality and compression",
     L"Image size",L"Region scale",L"Also enlarge windows and monitors",L"For a new render, choose PDF or browser under Capture."},
    {L"Speichern",L"Zu JPEG wechseln bei PNG-Dateien größer als",L"KB",L"Qualität und Komprimierung",
     L"Bildgröße",L"Skalierung des Bereichs",L"Auch Fenster und Bildschirme vergrößern",L"Durch Vergrößern entstehen keine neuen Details."},
    {L"Guardado",L"Usar JPEG si el PNG supera",L"KB",L"Calidad y compresión",
     L"Tamaño de imagen",L"Escala del área",L"Ampliar también ventanas y monitores",L"Ampliar una captura no añade detalles."},
    {L"Enregistrement",L"Passer au JPEG si le PNG dépasse",L"Ko",L"Qualité et compression",
     L"Taille de l’image",L"Échelle de la zone",L"Agrandir aussi les fenêtres et les écrans",L"L’agrandissement d’une capture n’ajoute aucun détail."},
    {L"保存",L"PNG 大于此值时改用 JPEG",L"KB",L"质量与压缩",
     L"图像尺寸",L"区域缩放比例",L"同时放大窗口和显示器截图",L"放大已截取的图像无法增加细节。"}
};
typedef struct {int first,threshold,details,quality,compression,sample,height,size,scale,filter,all;} FormatRows;
static FormatRows formatRows(void){
    int mode=ui.edit.v[FMT];
    FormatRows p={.first=132};
#ifdef SIDEBAR_FOLD
    if(titleInBar())p.first=ui.edit.v[HEAD_HEIGHT]+62;
#endif
    int y=p.first+56;
    if(mode==2){p.threshold=y;y+=48;p.details=y;y+=48;}
    if(mode==1||(mode==2&&formatExpanded)){p.quality=y;y+=48;}
    if(mode==0||(mode==2&&formatExpanded)){p.compression=y;y+=48;}
    // Reserve the visible rows below the comparison before fitting the photo.
    // Even at 728 logical pixels the expanded Auto page keeps its last hint.
    int tail=ui.edit.v[EXPORT_SCALE]>100?3*48+26:48;
    p.sample=y+10;
    p.height=max(82,min(144,ui.ch-p.sample-12-29-tail-46));
    p.size=p.sample+p.height+42;p.scale=p.size+29;
    if(ui.edit.v[EXPORT_SCALE]>100){p.filter=p.scale+48;p.all=p.filter+48;}
    return p;
}
static int sampleHeight(void){return formatRows().height;}
static int formatChoice(int id){
    return id==OPT+FMT?2:id==FMT_PNG?0:id==FMT_JPEG?1:-1;
}
static BOOL formatSlider(int id){return id==FMT_QUALITY||id==FMT_COMPRESSION;}
static int formatValue(int key){
    BOOL ok;int value=(int)GetDlgItemInt(mainWnd,OPT+key,&ok,FALSE);
    return ok&&value>=meta[key].min&&value<=meta[key].max?value:ui.edit.v[key];
}
#include "FormatSample.h"
static void setFormatValue(int key,int value){
    BOOL old=ui.busy;ui.busy=TRUE;
    SetDlgItemInt(mainWnd,OPT+key,value,FALSE);
    ui.busy=old;
    sampleQueue();
    InvalidateRect(GetDlgItem(mainWnd,key==QUALITY?FMT_QUALITY:FMT_COMPRESSION),NULL,FALSE);
}
static void formatDrag(HWND w,int key,LPARAM pos){
    RECT r;GetClientRect(w,&r);
    int span=max(1,r.right-2*u(10));
    int offset=GET_X_LPARAM(pos)-u(10);
    int value=meta[key].min+sliderPoint(key==QUALITY?SL_QUALITY:SL_COMPRESSION,offset,span,
        formatValue(key)-meta[key].min,meta[key].max-meta[key].min,u(8));
    if(value!=formatValue(key))setFormatValue(key,value);else InvalidateRect(w,NULL,FALSE);
}
static LRESULT CALLBACK formatSliderProc(HWND w,UINT m,WPARAM a,LPARAM b,UINT_PTR id,DWORD_PTR data){
    static int origin;
    int key=(int)data;
    if(m==WM_GETDLGCODE)return DLGC_WANTARROWS;
    if(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK){
        SetFocus(w);origin=formatValue(key);SetCapture(w);formatDrag(w,key,b);InvalidateRect(w,NULL,FALSE);return 0;
    }
    if(m==WM_CAPTURECHANGED){sliderRelease(key==QUALITY?SL_QUALITY:SL_COMPRESSION,FALSE);if(formatValue(key)!=origin)requestSave();InvalidateRect(w,NULL,FALSE);}
    if(GetCapture()==w){
        if(m==WM_MOUSEMOVE){formatDrag(w,key,b);return 0;}
        if(m==WM_LBUTTONUP){formatDrag(w,key,b);ReleaseCapture();return 0;}
        if(m==WM_CANCELMODE){sliderRelease(key==QUALITY?SL_QUALITY:SL_COMPRESSION,TRUE);setFormatValue(key,origin);ReleaseCapture();return 0;}
    }
    if(m==WM_KEYDOWN){
        int value=formatValue(key),step=key==QUALITY?10:1;
        switch(a){
        case VK_HOME:value=meta[key].min;break;case VK_END:value=meta[key].max;break;
        case VK_LEFT:case VK_DOWN:--value;break;case VK_RIGHT:case VK_UP:++value;break;
        case VK_PRIOR:value+=step;break;case VK_NEXT:value-=step;break;
        default:return DefSubclassProc(w,m,a,b);
        }
        value=max(meta[key].min,min(meta[key].max,value));
        if(value!=formatValue(key)){setFormatValue(key,value);requestSave();}
        return 0;
    }
    if(m==WM_NCDESTROY)RemoveWindowSubclass(w,formatSliderProc,id);
    return DefSubclassProc(w,m,a,b);
}
static void formatControls(void){
    item(6,FORMAT_PICK,formWord(FR_PICKER),0,0,300,32,-1);
    formatExpanded=FALSE;formatInfo=0;
    item(6,OPT+FMT,T(226),0,0,64,28,-1);
    item(6,FMT_PNG,L"PNG",0,0,64,28,-1);
    item(6,FMT_JPEG,L"JPEG",0,0,64,28,-1);
    numberBox(6,THRESHOLD,871,0,72);
    item(6,FMT_DETAIL,exportLabels[currentLanguage].details,0,0,0,40,-1);
    item(6,FMT_QINFO,T(183),0,0,22,22,-1);
    HWND q=item(6,FMT_QUALITY,T(182),602,0,306,32,-1);
    SetWindowSubclass(q,formatSliderProc,2,QUALITY);
    numberBox(6,QUALITY,924,0,44);
    item(6,FMT_CINFO,T(185),0,0,22,22,-1);
    HWND c=item(6,FMT_COMPRESSION,T(184),602,0,306,32,-1);
    SetWindowSubclass(c,formatSliderProc,2,COMPRESSION);
    numberBox(6,COMPRESSION,924,0,44);
    compareControl(6,FMT_COMPARE,sampleText(0));
}
static void formatHints(void){
    SetDlgItemTextW(mainWnd,FMT_DETAIL,exportLabels[currentLanguage].details);
    SetDlgItemTextW(mainWnd,FMT_COMPARE,sampleText(0));
    const int pairs[][2]={{FMT_QINFO,183},{FMT_CINFO,185},{OPT+FMT,86},{FMT_PNG,179},{OPT+THRESHOLD,180},{FMT_QUALITY,183},
                          {OPT+QUALITY,183},{FMT_COMPRESSION,185},{OPT+COMPRESSION,185},
                          {OUT_PRESET,223},{OPT+EXPORT_SCALE,223},{OPT+EXPORT_FILTER,225},{OPT+SCALE_ALL,230}};
    for(int i=0;i<(int)ARRAYSIZE(pairs);i++){
        TOOLINFOW tip={0};tip.cbSize=TTTOOLINFOW_V2_SIZE;tip.hwnd=mainWnd;
        tip.uFlags=TTF_IDISHWND|TTF_SUBCLASS;
        tip.uId=(UINT_PTR)GetDlgItem(mainWnd,pairs[i][0]);
        tip.lpszText=(LPWSTR)T(pairs[i][1]);
        if(tip.uId)SendMessageW(ui.tips,TTM_ADDTOOLW,0,(LPARAM)&tip);
    }
}
static int formatSliderWidth(void){
    return min(306,max(200,ui.right-ui.left-368));
}
static BOOL placeFormat(int id,int *x,int *y,int *width){
    FormatRows p=formatRows();int line;
    switch(id){
    case FORMAT_PICK:*x=ui.left;*y=p.sample+p.height+6;*width=ui.right-ui.left;return TRUE;
    case FMT_COMPARE:*x=ui.left;*y=p.sample;*width=SAMPLE_W;return TRUE;
    case OPT+FMT:case FMT_PNG:case FMT_JPEG:
        *x=ui.right-200+(id==OPT+FMT?0:id==FMT_PNG?66:132);
        *y=p.first+14;return TRUE;
    case OPT+THRESHOLD:line=p.threshold;*y=line+14;break;
    case FMT_DETAIL:line=p.details;*x=ui.left;*width=ui.right-ui.left;*y=line+4;break;
    case FMT_QINFO:case FMT_CINFO:{
        line=id==FMT_QINFO?p.quality:p.compression;
        if(!line)return FALSE;
        LPCWSTR label=T(id==FMT_QINFO?182:184);
        HDC dc=GetDC(mainWnd);SIZE extent={0};
        if(!dc)return FALSE;
        HFONT prev=SelectObject(dc,ui.body);
        GetTextExtentPoint32W(dc,label,lstrlenW(label),&extent);
        SelectObject(dc,prev);ReleaseDC(mainWnd,dc);
        *x=ui.left+logical(extent.cx)+3;*y=line+(formatInfo==id?1:13);
        break;
    }
    case FMT_QUALITY:case FMT_COMPRESSION:
        line=id==FMT_QUALITY?p.quality:p.compression;
        *width=formatSliderWidth();*x=ui.right-68-*width;*y=line+8;break;
    case OPT+QUALITY:case OPT+COMPRESSION:line=id==OPT+QUALITY?p.quality:p.compression;*y=line+14;break;
    case OPT+EXPORT_SCALE:line=p.scale;*x=ui.right-107;*width=52;*y=line+14;break;
    case OUT_PRESET:line=p.scale;*x=ui.right-34;*width=34;*y=line+8;break;
    case OPT+EXPORT_FILTER:line=p.filter;*x=ui.right-204;*width=204;*y=line+8;break;
    case OPT+SCALE_ALL:line=p.all;*y=line+9;break;
    default:return TRUE;
    }
    return line!=0;
}
// Owner-drawn buttons have rectangular HWNDs. Their corners can intersect
// the outer border. Repaint the exact same parent arc in each child's clip,
// translating AFTER DPI rounding so fractional scales cannot shift the seam.
static void formatTrack(HDC dc,int childLeft,int childTop){
    int y=formatRows().first+10,x=ui.right-204;
    int left=u(x),top=u(y),width=u(ui.right)-left,height=u(y+36)-top;
    int radius=radiusFor(36);
    smoothBox(dc,left-childLeft,top-childTop,width,height,
              radius==18?height/2:u(radius),ui.side,noOutline()?ui.side:ui.edge);
}
static void formatLevelRow(HDC dc,int top,int label,int info){
    int gap=76+formatSliderWidth();
    if(formatInfo==info){
        textAt(dc,ui.left,top+2,ui.right-ui.left-gap,20,T(label),ui.body,ui.fg,0);
        textAt(dc,ui.left,top+23,ui.right-ui.left-gap,21,T(label+1),ui.small,ui.dim,0);
        divider(dc,top+48);
    }else row(dc,top,48,T(label),NULL,gap);
    editBorder(dc,ui.right-60,top+8,60);
}
static void paintFormat(HDC dc){
    const FormatLabels *t=&exportLabels[currentLanguage];
    const int r=ui.right,x=ui.left;
    FormatRows p=formatRows();
    section(dc,p.first-29,t->file);
    WCHAR note[120];int format=ui.edit.v[FMT];
    if(format==2)StringCchPrintfW(note,120,formWord(FR_AUTO),formatValue(THRESHOLD),formatValue(QUALITY));
    else if(format==1)StringCchPrintfW(note,120,L"%s · %d%%",workspaceWord(WS_JPEG),formatValue(QUALITY));
    else StringCchCopyW(note,120,workspaceWord(WS_PNG));
    row(dc,p.first,56,T(178),note,220);
    formatTrack(dc,0,0);
    if(p.threshold){
        row(dc,p.threshold,48,t->threshold,NULL,134);
        editBorder(dc,r-114,p.threshold+8,114);
        textAt(dc,r-32,p.threshold,26,48,t->kb,ui.small,ui.dim,DT_CENTER);
        divider(dc,p.details+48);
    }
    if(p.quality)formatLevelRow(dc,p.quality,182,FMT_QINFO);
    if(p.compression)formatLevelRow(dc,p.compression,184,FMT_CINFO);
    samplePaint(dc,p.sample);
    section(dc,p.size,t->size);
    row(dc,p.scale,48,t->scale,NULL,130);
    editBorder(dc,r-114,p.scale+8,114);
    textAt(dc,r-55,p.scale,20,48,L"%",ui.small,ui.dim,DT_CENTER);
    if(p.filter){
        row(dc,p.filter,48,T(224),NULL,220);
        row(dc,p.all,48,t->all,NULL,74);
        textAt(dc,x,p.all+52,r-x,22,t->note,ui.small,ui.dim,0);
    }
}
static BOOL drawFormat(HDC dc,int id,int w,int h,LPCWSTR title,BOOL hover){
    if(id==FORMAT_PICK){
        WCHAR current[PICKED_TEXT];int fmt=ui.edit.hdr.format;
        pickedString(RGB(59,130,246),fmt,current);
        buttonBox(dc,0,0,w,h,radiusFor(h),hover?ui.hi:ui.fill,hover?ui.activePage:ui.fill,FALSE);
        box(dc,10,7,18,18,4,RGB(59,130,246),ui.edge);
        textAt(dc,38,0,w/3,h,formWord(FR_PICKER),ui.body,ui.fg,0);
        textAt(dc,w/3+40,0,w-w/3-137,h,current,ui.number,ui.fg,DT_RIGHT);
        textAt(dc,w-91,0,58,h,fmt==2?L"HSL":fmt?L"RGB":L"HEX",ui.small,ui.activePage,DT_RIGHT);
        textAt(dc,w-28,0,25,h,L"\xE70D",ui.symbol,ui.dim,DT_CENTER);return TRUE;
    }
    if(id==FMT_COMPARE){
        const SampleOutput *s=sampleJob.preview;
        if(s)compareDraw(dc,FMT_COMPARE,w,h,s->image[0],s->image[1],SAMPLE_W,SAMPLE_H);
        else{
            buttonBox(dc,0,0,w,h,radiusFor(h),ui.fill,ui.edge,FALSE);
            textAt(dc,0,0,w,h,L"\xEB9F",ui.symbol,ui.dim,DT_CENTER);
        }
        return TRUE;
    }
    const int choice=formatChoice(id);
    if(choice>=0){
        BOOL selected=choice==ui.edit.v[FMT];
        int x=0,y=0,width=w;
        placeFormat(id,&x,&y,&width);
        formatTrack(dc,u(x),u(y));
        if(selected||hover||ui.edit.raised)buttonBox(dc,0,0,w,h,radiusFor(h),selected?mix(ui.fill,ui.accent,18):hover?ui.hi:ui.fill,
                              selected?mix(ui.fill,ui.accent,68):hover?ui.hi:ui.edge,selected);
        textAt(dc,0,0,w,h,title,ui.body,ui.fg,DT_CENTER);
    }else if(id==FMT_DETAIL){
        if(hover)buttonBox(dc,0,0,w,h,radiusFor(h),ui.fill,ui.fill,FALSE);
        textAt(dc,0,0,w-195,h,title,ui.body,ui.fg,0);
        if(!formatExpanded){
            WCHAR detail[48];
            StringCchPrintfW(detail,48,L"JPEG %d%%  ·  PNG %d",ui.edit.v[QUALITY],ui.edit.v[COMPRESSION]);
            textAt(dc,w-184,0,156,h,detail,ui.small,ui.dim,DT_RIGHT);
        }
        textAt(dc,w-20,0,20,h,formatExpanded?L"\xE70E":L"\xE70D",ui.symbol,ui.dim,DT_CENTER);
    }else if(id==FMT_QINFO||id==FMT_CINFO){
        textAt(dc,0,0,w,h,L"\xE946",ui.symbol,hover||formatInfo==id?ui.accent:ui.dim,DT_CENTER);
    }else if(formatSlider(id)){
        int key=id==FMT_QUALITY?QUALITY:COMPRESSION,v=formatValue(key);
        sliderTrack(dc,u(10),u(w)-u(10),u(16),ui.unit/96,u(buttonRadius(&ui.edit)),v-meta[key].min,meta[key].max-meta[key].min,
                    ui.bg,ui.fg,ui.accent,hover,GetDlgItem(mainWnd,id),key==QUALITY?SL_QUALITY:SL_COMPRESSION);
    }else if(id==OUT_PRESET){
        // Clip the right edge of the same field that contains the editable percentage.
        box(dc,w-114,0,114,h,radiusFor(h),ui.fill,ui.edge);
        if(hover)box(dc,3,4,25,25,radiusFor(25),ui.hi,ui.hi);
        textAt(dc,3,0,25,h,menuAnchor==GetDlgItem(mainWnd,id)?L"\xE70E":L"\xE70D",ui.symbol,ui.dim,DT_CENTER);
    }else return FALSE;
    return TRUE;
}
static BOOL formatAction(int id){
    int choice=formatChoice(id);
    if(choice>=0){
        ui.edit.v[FMT]=choice;
        moveItems();requestSave();
    }else if(id==FMT_QINFO||id==FMT_CINFO){
        formatInfo=formatInfo==id?0:id;
        if(ui.tips)SendMessageW(ui.tips,TTM_POP,0,0);
        moveItems();
    }else if(id==FMT_DETAIL){
        formatExpanded=!formatExpanded;
        moveItems();saveChanged();
    }else return FALSE;
    return TRUE;
}
static void formatEditChanged(int id){
    if(id==OPT+QUALITY||id==OPT+COMPRESSION){
        InvalidateRect(GetDlgItem(mainWnd,id==OPT+QUALITY?FMT_QUALITY:FMT_COMPRESSION),NULL,FALSE);
    }else if(id==OPT+EXPORT_SCALE&&ui.tab==6){
        int value=formatValue(EXPORT_SCALE);
        BOOL changed=(ui.edit.v[EXPORT_SCALE]>100)!=(value>100);
        ui.edit.v[EXPORT_SCALE]=value;
        if(changed)moveItems();
    }
}
