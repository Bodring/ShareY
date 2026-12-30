// Native profile and home windows. GDI paints the same measures and swatches as the prototype.
#include <commdlg.h>
#include "history.h"
#define MAINCLASS L"SXL_Main_2"
#define PAGE 200
#define NAME_FIELD 850
static BOOL nameField(int id){return id>=NAME_FIELD&&id<NAME_FIELD+3;}
#define OPT 300
#define FLD 354
#define BROWSE 358
#define APPLY 379
#define NAVBACK 380
#define NAVFORWARD 381
#define SIDEBAR_FOLD 409
#define SLIDE 4040
#define REFRESH_PANEL (WM_APP+47)
#define REFRESH_HISTORY (WM_APP+49)
#define COMMIT_EDIT (WM_APP+48)
#define HOME 359
#define PSLIDER (OPT+PIXEL_STEP)

#define PRESET 355
#define UNZOOM 356
#define RESETLOOK 357
#define MODEBTN 360
#define CAPSTYLE 900
#include "Scenarios.h"
#include "CommandWords.h"
static void workspaceEnter(int page);
static BOOL workspacePlace(int id,int *x,int *y,int *width,int *height);
static void workspacePaint(HDC dc);
static void workspaceDraw(HDC dc,int id,int w,int h,BOOL hover,double heat);
static void workspaceAction(int id);
static void workspaceUpdate(void);
static void workspaceRefreshNames(void);
static void workspaceLeave(void);
static void workspacePollThumbs(HWND w);
static void workspaceActivity(HWND w);
#include "AppearanceWords.h"
#include "ColorWords.h"
static BOOL canRevertInk(void),needsInkRepair(void);
static void paletteControls(void);
static void paletteLabels(void);
static SavedColors *myColors(void);
#define MINBTN 373
#define MAXBTN 374
#define CLOSEBTN 375
#define SHAPE 384
#define RSLIDER 387
enum { RAD_VALUE=388,PIX_VALUE };
#define THEME_SHAPE 909
#define WIDE 1120
#define TALL 808
static void runItem(HWND w,UINT cmd);
static void report(HWND w,LPCWSTR msg);
static void showNative(int page);
static void extraMenu(int group,HWND source);
static LPCWSTR P(int id);
#include "StudioWords.h"
#define DECLARE_PAGE(p) static void p##Controls(void); static void p##Paint(HDC); static void p##Enter(void);static void p##Leave(void); static BOOL p##Place(int,int*,int*,int*,int*);static BOOL p##Draw(HDC,int,int,int,BOOL);static BOOL p##Action(HWND,int)
enum { ABOUT_AUTHOR=870,ABOUT_FOLDER,ABOUT_LICENSES };
static const WCHAR aboutTelegram[]=L"https://t.me/bodr1ng";
static void aboutControls(void);static BOOL aboutPlace(int,int*,int*,int*,int*);static void aboutPaint(HDC);static BOOL aboutDraw(HDC,int,int,int,BOOL);static void aboutAction(HWND,int);static LPCWSTR aboutText(int);
static void generalControls(void);static void generalEnter(void);static BOOL generalPlace(int,int*,int*,int*,int*);static void generalPaint(HDC);static BOOL generalDraw(HDC,int,int,int,BOOL);
static void searchControls(void);static void searchEnter(void);static void searchLeave(void);
static void searchPaint(HDC);static BOOL searchDraw(HDC,int,int,int,BOOL);static BOOL searchPlace(int,int*,int*,int*,int*);
static void searchChanged(void);static void searchAction(HWND,int);
DECLARE_PAGE(hdr);DECLARE_PAGE(video);DECLARE_PAGE(file);
static void pageLeave(int tab){if(tab==2)hdrLeave();if(tab==5||tab==6)fileLeave();if(tab==10)videoLeave();if(tab==11)searchLeave();}
enum { BAR_PAGE=LOOK_THEMES+1,STORAGE_PAGE,CAPTURE_PAGE,RECORD_PAGE };
static BOOL workspacePage(int page){return page==CAPTURE_PAGE||page==RECORD_PAGE;}
static LPCWSTR storageWord(int i);
#define pages ((LPCWSTR[]){T(73),T(13),T(74),T(75),T(20),T(76),T(77),T(78),appearanceWord(LOOK_BAR_LABEL),appearanceWord(LOOK_COLOR_LABEL),ST(0),ST(1),ST(26),aboutText(0),appearanceWord(LOOK_FONT_LABEL),appearanceWord(LOOK_SHAPE_LABEL),appearanceWord(LOOK_ICON_LABEL),appearanceWord(LOOK_GALLERY),T(154),storageWord(9),T(58),T(59)})
typedef struct {HWND w;int tab,x,y,cx,cy,id,img,msg;} Item;
static struct {
    struct {RECT area[3];int page[3],count,hot,down;} crumb;
    BOOL switching,contrast,pressed,settingCorners,regionCorners,ownsClip;
    int cornerPref;
    SYWorkspaceLayout workspace;
    // Includes on-demand toolbar and storage controls, independent of visit order.
    Item items[512];int n,tab,unit,cw,ch,offset,left,right,rail,railScroll,hover,sampleFocus;
    HFONT body,number,title,heading,brand,small,symbol,crumbParent,crumbCurrent,label,labelSmall;
    COLORREF activePage,activeRail,activeBar,onAccent,ink,header;
    HBRUSH field;HWND tips;
    HICON brandMark;int brandPx;
    WCHAR version[36],windowTitle[64];
    COLORREF bg,fg,accent,side,fill,hi,line,dim,edge,flat;
    BOOL busy,round,saved,ready,modified,committing;
    int path[48],pos,count,marker,from,to;ULONGLONG started;
    Settings edit;
} ui;
static int u(int a){return MulDiv(a,ui.unit,9600);}
static int logical(int a){return MulDiv(a,9600,ui.unit);}
static int themeRadius(int theme){return theme==0||theme>6?8:2;}
static int buttonRadius(const Settings *s){
    if(s->v[RADIUS]>=0)return s->v[RADIUS];
    return s->v[STYLE]==2?8:s->v[STYLE]==0?themeRadius(s->v[THEME]):2;
}
enum { SHAPE_THEME=-1,SHAPE_CUSTOM,SHAPE_RECT,SHAPE_ROUND };
static int shapeIndex(const Settings *s){
    int radius=s->v[RADIUS];
    if(radius<0)return SHAPE_THEME;
    if(s->manualRadius||intermediateRadius(radius))return SHAPE_CUSTOM;
    return radius==0?SHAPE_RECT:SHAPE_ROUND;
}
static int shapeValue(int choice){
    if(choice==SHAPE_THEME)return -1;
    if(choice==SHAPE_RECT)return 0;
    if(choice==SHAPE_ROUND)return meta[RADIUS].max;
    if(shapeIndex(&ui.edit)==SHAPE_CUSTOM)return ui.edit.v[RADIUS];
    return ui.edit.savedRadius>=0?ui.edit.savedRadius:8;
}
static LPCWSTR shapeLabel(int choice){return choice==SHAPE_CUSTOM?appearanceWord(LOOK_CUSTOM):T(133+choice);}
static int sampleRadius=-1;
static int radiusFor(int h){return min(h/2,sampleRadius>=0?sampleRadius:buttonRadius(&ui.edit));}
static void drawRect(HDC d,int x,int y,int w,int h,COLORREF c){
    RECT r={u(x),u(y),u(x+w),u(y+h)};SetDCBrushColor(d,c);FillRect(d,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
#include "anti.h"
#include "ToolbarPrefs.h"
#include "Discovery.h"
static BOOL noOutline(void){return (mainWnd?ui.edit.fillOnly:cfg.fillOnly)&&!ui.contrast;}
// Glyphs and diagrams need their own strokes even when control borders are off.
static void paintBox(HDC d,int x,int y,int w,int h,int radius,COLORREF bg,COLORREF stroke,BOOL glyph){
    int left=u(x),top=u(y),width=u(x+w)-left,height=u(y+h)-top;
    int arc=radius>0&&radius*2+1>=min(w,h)?min(width,height)/2:u(radius);
    if(glyph?aaShape(d,left,top,width,height,arc,bg,stroke,1,FALSE):smoothBox(d,left,top,width,height,arc,bg,stroke))return;
    HGDIOBJ oldPen=SelectObject(d,GetStockObject(DC_PEN)),oldBrush=SelectObject(d,GetStockObject(DC_BRUSH));
    SetDCPenColor(d,stroke);SetDCBrushColor(d,bg);
    radius=max(0,min(radius,min(w,h)/2));
    if(!radius)Rectangle(d,u(x),u(y),u(x+w),u(y+h));
    else RoundRect(d,u(x),u(y),u(x+w),u(y+h),u(radius*2),u(radius*2));
    SelectObject(d,oldPen);SelectObject(d,oldBrush);
}
static void glyphBox(HDC d,int x,int y,int w,int h,int radius,COLORREF bg,COLORREF stroke){
    paintBox(d,x,y,w,h,radius,bg,stroke,TRUE);
}
static void box(HDC d,int x,int y,int w,int h,int radius,COLORREF bg,COLORREF stroke){
    paintBox(d,x,y,w,h,radius,bg,noOutline()?bg:stroke,FALSE);
}
#include "ButtonSurface.h"
#include "WindowCorners.h"
static void textAt(HDC d,int x,int y,int width,int height,LPCWSTR s,HFONT f,COLORREF color,UINT align){
    RECT r={u(x),u(y),u(x+width),u(y+height)};HFONT old=SelectObject(d,f);
    SetTextColor(d,color);SetBkMode(d,TRANSPARENT);
    DrawTextW(d,s,-1,&r,DT_NOPREFIX|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|align);
    SelectObject(d,old);
}
// Menu and setting titles keep their own typeface. Only shorten the type
// size when a long translation would consume the neighbouring control.
static void labelAt(HDC d,int x,int y,int w,int h,LPCWSTR s,COLORREF color,UINT align){
    HFONT face=ui.label?ui.label:ui.body;
    if(ui.labelSmall&&s){
        HFONT old=SelectObject(d,face);SIZE bounds={0};
        if(GetTextExtentPoint32W(d,s,lstrlenW(s),&bounds)&&bounds.cx>u(w)-1)face=ui.labelSmall;
        SelectObject(d,old);
    }
    textAt(d,x,y,w,h,s,face,color,align);
}
#include "wheel.h"
static void sizedGlyph(HDC d,int image,int x,int y,int n){
    if(image==16){paletteWheel(d,x,y,n);return;}
    HDC src=CreateCompatibleDC(d);HGDIOBJ old=SelectObject(src,icons[image]);BLENDFUNCTION b={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    AlphaBlend(d,u(x),u(y),u(n),u(n),src,0,0,32,32,b);
    SelectObject(src,old);DeleteDC(src);
}
static void glyph(HDC d,int image,int x,int y){sizedGlyph(d,image,x,y,16);}
// Main window and recording controls resolve the same user colours and corners.
// Detached controls also work when the main window has never been opened.
typedef struct {
    COLORREF bg,fg,accent,side,fill,edge,hi,dim,line,flat,ink,header;
    BOOL light;int radius;
} SurfaceStyle;
static COLORREF automaticSurface(COLORREF bg,COLORREF fg,BOOL light){
    return mix(bg,fg,light?5:6);
}
static SurfaceStyle surfaceForSide(const Settings *s,BOOL light){
    BOOL contrast=highContrast();
    SurfaceStyle p={.bg=paletteColor(s,0,light,contrast),.fg=paletteColor(s,1,light,contrast),
                    .accent=paletteColor(s,2,light,contrast),.light=light,.radius=buttonRadius(s)};
    p.side=contrast?p.bg:p.bg==0?RGB(8,8,8):mix(p.bg,RGB(0,0,0),p.light?2:6);
    p.fill=automaticSurface(p.bg,p.fg,p.light);p.edge=mix(p.bg,p.fg,p.light?16:14);
    ThemeRoles r=s->theme.side[light!=0];
    if(!contrast&&r.surface)p.fill=(COLORREF)(r.surface-1);
    p.header=s->theme.unified?p.bg:p.side;
    p.hi=mix(p.side,p.fg,p.light?10:7);p.dim=mix(p.bg,p.fg,72);
    p.ink=contrast?p.fg:r.mode==TINT_MUTED?p.dim:r.mode==TINT_ACCENT?p.accent:
        r.mode==TINT_CUSTOM&&r.tint?(COLORREF)(r.tint-1):p.fg;
    p.line=mix(p.bg,p.fg,p.light?12:11);p.flat=mix(p.bg,RGB(0,0,0),p.light?1:9);
    if(contrast){
        p.header=p.fill=p.flat=p.side=p.bg;
        p.line=p.edge=p.dim=p.ink=p.fg;
        p.hi=mix(p.bg,p.fg,16);
    }
    return p;
}
static SurfaceStyle surfaceStyle(const Settings *s){
    return surfaceForSide(s,lightMode(s));
}
#ifdef SY_M1_METRICS
#include "PreviewPanelPalette.h"
// Floating notifications and recording controls use the active M1 light
// surfaces. Keep their original dark colours and explicit user settings.
static SurfaceStyle detachedSurfaceStyle(const Settings *s){
    SurfaceStyle p=surfaceStyle(s);
    if(p.light&&!s->theme.side[1].surface&&p.fill!=p.bg){
        int lift=pvStyle.values[pvUI_text]?pvStyle.values[pvUI_lift]:pvRules[pvUI_lift].initial;
        PvPanelColors t=pvPanelTheme(p.bg,p.fg,p.fill,p.accent,lift,TRUE,FALSE);
        p.bg=t.paper;p.fill=t.card;
    }
    return p;
}
#else
#define detachedSurfaceStyle surfaceStyle
#endif
static double linearComponent(BYTE value){
    double c=value/255.;
    return c<=0.04045?c/12.92:pow((c+0.055)/1.055,2.4);
}
static double textLuminance(COLORREF c){
    return 0.2126*linearComponent(GetRValue(c))+0.7152*linearComponent(GetGValue(c))+0.0722*linearComponent(GetBValue(c));
}
// Resolve once per palette, never inside the paint loop. Preserve the exact
// accent whenever readable. Otherwise mix toward the more legible endpoint.
static COLORREF readableAccent(COLORREF accent,COLORREF paper){
    double b=textLuminance(paper)+.05;
    COLORREF end=b*b>=.0525?RGB(0,0,0):RGB(255,255,255);
    for(int i=0;i<100;i+=2){
        COLORREF c=mix(accent,end,i);double f=textLuminance(c)+.05;
        if(f>=4.5*b||b>=4.5*f)return c;
    }
    return end;
}
static COLORREF activeTitle(BOOL inBar){
    if(!ui.edit.v[ACCENT_TITLES])return ui.fg;
    return inBar?ui.activeBar:ui.activePage;
}
static void pixelGeometry(int step){
    pixelStep=step;
}
static void refreshRecordStyle(void);
static void refreshCards(void);
static LPCWSTR visibleThemeName(int id,BOOL light);
static SurfaceStyle currentSurface;
static void paintColors(SurfaceStyle p){
    ui.bg=p.bg;ui.fg=p.fg;ui.accent=p.accent;ui.ink=p.ink;ui.header=p.header;
    ui.side=p.side;ui.fill=p.fill;ui.edge=p.edge;ui.hi=p.hi;ui.dim=p.dim;ui.line=p.line;ui.flat=p.flat;
    ui.activePage=readableAccent(ui.accent,ui.bg);
    ui.onAccent=textLuminance(ui.activePage)>.17913?RGB(0,0,0):RGB(255,255,255);
    ui.activeBar=readableAccent(ui.accent,ui.header);
    ui.activeRail=readableAccent(ui.accent,mix(ui.side,ui.accent,13));
}
static void styleUI(void){
    syncPaletteSide(&ui.edit);
    BOOL light=ui.edit.side==1;
    BOOL switchSide=light!=currentSurface.light;
    currentSurface=surfaceForSide(&ui.edit,light);
    paintColors(currentSurface);
    ui.round=ui.edit.v[STYLE]==2||(ui.edit.v[STYLE]==0&&(ui.edit.v[THEME]==0||ui.edit.v[THEME]>6));
    if(switchSide&&mainWnd){
        for(int i=0;i<THEME_COUNT;i++)SetDlgItemTextW(mainWnd,THEME_TILE+i,visibleThemeName(themeAt(i,light),light));
    }
    pixelStep=ui.edit.v[PIXEL_STEP];pixelUiScale=ui.unit;
    ui.contrast=highContrast();
    if(mainWnd)windowCorners(mainWnd,IsZoomed(mainWnd));
    if(ui.field)DeleteObject(ui.field);ui.field=CreateSolidBrush(ui.fill);
    BOOL dark=!light;DwmSetWindowAttribute(mainWnd,20,&dark,sizeof(dark));
}
static LPCWSTR fontLabel(int id,WCHAR buf[64]){
    if(id==IMPORT_FACE)return ST(33);
    if(id<0)return ST(25);
    if(!isLocalFace(id))return appFaces[id];
    const LocalFace *f=&localFaces[id-FIRST_USER_FACE];
    if(f->weight==FW_NORMAL&&!f->italic)return f->family;
    StringCchPrintfW(buf,64,L"%s · %d%s",f->family,f->weight,f->italic?L" Italic":L"");
    return buf;
}
static HFONT appFontPx(int pixels,int weight,LPCWSTR name){
    // Correct for very different x-heights of the optional display faces.
    BOOL pixel=name==appFaces[24];
    if(pixel){
        // GNF uses a grid of 100 / 2048 em. Avoid a blurred edge at 100% DPI.
        pixels=MulDiv(pixels,20,16);
        weight=FW_NORMAL;
    }
    if(name==appFaces[19])pixels=MulDiv(pixels,12,13);
    if(name==appFaces[18])pixels=MulDiv(pixels,14,13);
    BOOL italic=FALSE;
    for(int i=0;i<localFaceCount;i++)if(name==localFaces[i].family){
        weight=localFaces[i].weight;italic=localFaces[i].italic;break;
    }
    return CreateFontW(-pixels,0,0,0,weight,italic,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,pixel&&pixels%20==0?NONANTIALIASED_QUALITY:CLEARTYPE_QUALITY,DEFAULT_PITCH,name);
}
static HFONT uiFont(int n,int weight,LPCWSTR name){
    return appFontPx(u(n),weight,name);
}
static int headingIndex(const Settings *s){
    return s->v[HEAD_FACE]<0?s->v[FACE_OPT]:s->v[HEAD_FACE];
}
static LPCWSTR headingFamily(void){return appFaces[headingIndex(&ui.edit)];}
// Use the same point grid for all setting names. The pixel-font compensation
// in appFontPx is for display text (page titles and samples) only.
static HFONT settingFontPx(int pixels,int face){
    if(!displayOnly(face))return appFontPx(pixels,FW_NORMAL,appFaces[face]);
    return CreateFontW(-pixels,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,appFaces[face]);
}
static HFONT settingFont(int n){
    int face=ui.edit.v[HEAD_FACE];
    return settingFontPx(u(n),face<0?ui.edit.v[FACE_OPT]:face);
}
// Windows may silently choose Arial for an unknown family, or synthesize
// bold instead of using the requested weight. Validate the realized face.
static HFONT headingFontPx(const Settings *s,int pixels){
    int face=headingIndex(s);
    if(isLocalFace(face)||displayOnly(face))return settingFontPx(pixels,face);
    LPCWSTR family=appFaces[face];
    WCHAR semi[LF_FACESIZE]={0};
    // Name ID 1 in IBMPlexSans-SemiBold.ttf is abbreviated for GDI.
    if(face==16)StringCchCopyW(semi,LF_FACESIZE,L"IBM Plex Sans SmBld");
    else if(FAILED(StringCchPrintfW(semi,LF_FACESIZE,L"%s Semibold",family)))semi[0]=0;
    HDC dc=GetDC(NULL);
    HFONT result=NULL;
    if(dc){
        for(int attempt=0;attempt<2;attempt++){
            LPCWSTR requested=attempt?family:semi;
            if(!*requested)continue;
            HFONT trial=appFontPx(pixels,FW_SEMIBOLD,requested);
            if(!trial)continue;
            HFONT old=SelectObject(dc,trial);WCHAR actual[LF_FACESIZE]={0};TEXTMETRICW tm={0};
            BOOL valid=old&&GetTextFaceW(dc,LF_FACESIZE,actual)&&
                !lstrcmpiW(actual,requested)&&GetTextMetricsW(dc,&tm)&&
                tm.tmWeight>FW_NORMAL&&tm.tmWeight<=FW_SEMIBOLD;
            if(old)SelectObject(dc,old);
            if(valid){result=trial;break;}
            DeleteObject(trial);
        }
        ReleaseDC(NULL,dc);
    }
    return result?result:settingFontPx(pixels,face);
}
static void makeCrumbFonts(int size){
    ui.crumbParent=uiFont(size,FW_NORMAL,headingFamily());
    ui.crumbCurrent=headingFontPx(&ui.edit,u(size));
}
#include "Crumbs.h"
static void deleteFonts(void){
    DeleteObject(ui.crumbParent);DeleteObject(ui.crumbCurrent);
    DeleteObject(ui.label);DeleteObject(ui.labelSmall);ui.label=ui.labelSmall=NULL;
    DeleteObject(ui.body);DeleteObject(ui.number);DeleteObject(ui.heading);DeleteObject(ui.brand);DeleteObject(ui.title);DeleteObject(ui.small);DeleteObject(ui.symbol);
}
static BOOL mouseNav(UINT m,WPARAM a,LPARAM b);
static void requestSave(void);
static void repaint(void);
static HWND menuAnchor;
static LPCWSTR videoLabel(int n);
static void movieDialog(LPCWSTR source){
    if(testing||recordActive())return;
    WCHAR args[MAX_PATH*2+100],path[MAX_PATH];
    if(FAILED(StringCchCopyW(path,MAX_PATH,source?source:cfg.folder))||wcschr(path,L'"'))return;
    if(!source)PathRemoveBackslashW(path);
    if(!alLocal(path)||(source&&!alSafeFile(path))||(!source&&!alSafeDir(path))) {report(mainWnd,T(207));return;}
    if(FAILED(StringCchPrintfW(args,ARRAYSIZE(args),L"\"%s\" %s \"%s%s\" %s",engine,
        source?L"--movie-trim":L"--movie-recover",path,PathIsRootW(path)?L"\\":L"",languageTags[currentLanguage])))return;
    STARTUPINFOW si={.cb=sizeof(si)};PROCESS_INFORMATION pi={0};
    if(!CreateProcessW(engine,args,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi)){report(mainWnd,T(207));return;}
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
}
#include "gallery.h"
#include "SliderDesign.h"
#include "GalleryPaint.h"
#include "GalleryInput.h"
#include "ControlMotion.h"
static struct {int value,saved;BOOL manual;} sliderStart;
static BOOL adjustSlider(int key,int value){
    int before=key==RADIUS?buttonRadius(&ui.edit):ui.edit.v[key];
    if(before==value)return FALSE;
    ui.edit.v[key]=value;
    if(key==PIXEL_STEP)pixelGeometry(value);
    else syncRadiusChoice(&ui.edit,TRUE);
    return TRUE;
}
static void radiusAt(HWND w,LPARAM p){
    RECT r;GetClientRect(w,&r);int span=max(1,r.right-2*u(10));
    int key=GetDlgCtrlID(w)==PSLIDER?PIXEL_STEP:RADIUS;
    int old=key==RADIUS?buttonRadius(&ui.edit):ui.edit.v[key];
    int value=sliderPoint(key==RADIUS?SL_RADIUS:SL_PIXEL,GET_X_LPARAM(p)-u(10),span,old,meta[key].max,u(10));
    if(adjustSlider(key,value))repaint();
    else InvalidateRect(w,NULL,FALSE);
}
static BOOL railMenu(HWND control,int id);
static BOOL defaultsMenu(HWND control,int id);
static void defaultsControls(void);
static BOOL defaultsDraw(HDC dc,int id,int w,int h,BOOL hover);
static BOOL shapeChoice(int id){return id>=SHAPE&&id<SHAPE+3;}
static BOOL sampleChoice(int id){return finishChoice(id)||captionChoice(id)||shapeChoice(id)||themeTile(id)||colorSlot(id);}
static BOOL previewTarget(int id);
static BOOL compareInput(HWND,UINT,WPARAM);
#define LOOK_BEFORE 946
static void invalidateChoiceSample(void){
    RECT sample={u(ui.left),u(110),u(ui.right),u(ui.tab==LOOK_SHAPE?710:ui.tab==LOOK_THEMES?364:ui.tab==8?188:307)};
    InvalidateRect(mainWnd,&sample,FALSE);
}
static LRESULT CALLBACK hoverProc(HWND w,UINT msg,WPARAM a,LPARAM b,UINT_PTR sub,DWORD_PTR ref){
    (void)ref;
    int id=GetDlgCtrlID(w);
    if((id==101||id==102)&&msg==WM_CONTEXTMENU){extraMenu(id,w);return 0;}
    // Do not focus the launcher and accidentally validate a half-entered field.
    if(id==OPEN_PALETTE&&(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONDBLCLK)){SetCapture(w);return 0;}
    if(id==OPEN_PALETTE&&msg==WM_LBUTTONUP&&GetCapture()==w){
        RECT r;GetClientRect(w,&r);ReleaseCapture();
        if(PtInRect(&r,(POINT){GET_X_LPARAM(b),GET_Y_LPARAM(b)}))openCommands(FALSE);
        return 0;
    }
    if((id==AL_FIND||id==AL_NAME)&&(msg==WM_PAINT||msg==WM_PRINT)&&GetFocus()!=w&&!GetWindowTextLengthW(w)){
        LRESULT result=DefSubclassProc(w,msg,a,b);
        HDC dc=msg==WM_PRINT?(HDC)a:GetDC(w);
        if(dc){
            RECT rect;GetClientRect(w,&rect);
            int saved=SaveDC(dc);
            textAt(dc,1,0,logical(rect.right)-2,logical(rect.bottom),gw(id==AL_FIND?GW_FIND:GW_CREATE),ui.small,ui.dim,0);
            RestoreDC(dc,saved);
            if(msg==WM_PAINT)ReleaseDC(w,dc);
        }
        return result;
    }
    if(msg==WM_ERASEBKGND&&(GetWindowLongPtrW(w,GWL_STYLE)&BS_TYPEMASK)==BS_OWNERDRAW&&GetWindowLongPtrW(w,GWLP_USERDATA)>0)return 1;
    if(id==LOOK_BEFORE&&compareInput(w,msg,a))return 0;
    if(msg==WM_LBUTTONDOWN&&(id==RAD_VALUE||id==PIX_VALUE||id==OPT+QUALITY||id==OPT+COMPRESSION)&&GetFocus()!=w){
        LRESULT result=DefSubclassProc(w,msg,a,b);
        SendMessageW(w,EM_SETSEL,0,-1);return result;
    }
    if(id==RSLIDER||id==PSLIDER){
        int key=id==PSLIDER?PIXEL_STEP:RADIUS;
        if(msg==WM_GETDLGCODE)return DLGC_WANTARROWS;
        if(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONDBLCLK){
            SetFocus(w);
            sliderStart.value=ui.edit.v[key];sliderStart.saved=ui.edit.savedRadius;sliderStart.manual=ui.edit.manualRadius;
            SetCapture(w);radiusAt(w,b);InvalidateRect(w,NULL,FALSE);return 0;
        }
        if(msg==WM_CAPTURECHANGED){sliderRelease(key==RADIUS?SL_RADIUS:SL_PIXEL,FALSE);InvalidateRect(w,NULL,FALSE);}
        if(msg==WM_CAPTURECHANGED&&(sliderStart.value!=ui.edit.v[key]||
           (key==RADIUS&&sliderStart.manual!=ui.edit.manualRadius)))requestSave();
        if(GetCapture()==w){
            if(msg==WM_MOUSEMOVE){radiusAt(w,b);return 0;}
            if(msg==WM_LBUTTONUP){radiusAt(w,b);ReleaseCapture();return 0;}
            if(msg==WM_CANCELMODE){
                ui.edit.v[key]=sliderStart.value;
                sliderRelease(key==RADIUS?SL_RADIUS:SL_PIXEL,TRUE);if(key==PIXEL_STEP)pixelGeometry(sliderStart.value);
                else {ui.edit.manualRadius=sliderStart.manual;ui.edit.savedRadius=sliderStart.saved;}
                ReleaseCapture();repaint();return 0;
            }
        }
        if(msg==WM_KEYDOWN){
            int r=key==PIXEL_STEP?ui.edit.v[key]:buttonRadius(&ui.edit);
            switch(a){
                case VK_HOME:r=0;break;case VK_END:r=meta[key].max;break;
                case VK_LEFT:case VK_DOWN:r=max(0,r-1);break;
                case VK_RIGHT:case VK_UP:r=min(meta[key].max,r+1);break;
                default:return DefSubclassProc(w,msg,a,b);
            }
            if(adjustSlider(key,r))requestSave();
            return 0;
        }
    }
    if(msg==WM_CONTEXTMENU&&(railMenu(w,id)||defaultsMenu(w,id)))return 0;
    if((sampleChoice(id)||previewTarget(id))&&msg==WM_SETFOCUS&&!(GetKeyState(VK_LBUTTON)&0x8000)){
        ui.sampleFocus=id;invalidateChoiceSample();
    }
    if(ui.sampleFocus&&((msg==WM_KILLFOCUS&&ui.sampleFocus==id)||msg==WM_MOUSEMOVE||msg==WM_LBUTTONDOWN)){
        ui.sampleFocus=0;invalidateChoiceSample();
    }
    if(sampleChoice(id)&&msg==WM_KEYDOWN){
        BOOL grid=captionChoice(id),palette=themeTile(id);
        int base=palette?THEME_TILE:grid?CAPSTYLE:colorSlot(id)?COLOR_USE:SHAPE,count=palette?THEME_COUNT:grid?9:3,step=grid||palette?3:1;
        int delta=a==VK_UP?-step:a==VK_DOWN?step:a==VK_LEFT?-1:a==VK_RIGHT?1:0;
        if(colorSlot(id)){
            count=0;while(count<SAVED_COLORS&&myColors()[count].name[0])count++;
            if(!count)return 0;
        }
        if(delta){SetFocus(GetDlgItem(mainWnd,base+(id-base+delta+count)%count));return 0;}
    }
    if(sampleChoice(id)&&msg==WM_GETDLGCODE)return DLGC_WANTARROWS;
    if(mouseNav(msg,a,b))return TRUE;
    if(msg==WM_MOUSEMOVE&&ui.hover!=id){
       TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,w,0};TrackMouseEvent(&t);
       if(previewTarget(id)||previewTarget(ui.hover)||sampleChoice(ui.hover)||sampleChoice(id))invalidateChoiceSample();
       ui.hover=id;InvalidateRect(w,NULL,FALSE);
    }else if(msg==WM_MOUSELEAVE){
       if(ui.hover==id){
           if(previewTarget(ui.hover)||sampleChoice(ui.hover))invalidateChoiceSample();
           ui.hover=0;
       }
       InvalidateRect(w,NULL,FALSE);
    }else if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,hoverProc,sub);
    return DefSubclassProc(w,msg,a,b);
}
static HWND item(int t,int id,LPCWSTR txt,int x,int y,int width,int height,int img){
    BOOL edit=img==-2; HWND c=CreateWindowExW(0,edit?L"EDIT":L"BUTTON",txt,
        WS_CHILD|WS_TABSTOP|(edit?ES_AUTOHSCROLL|((id==AL_FIND||id==AL_NAME||id==FLD||id==800||id==COLOR_NAME||t==STORAGE_PAGE||nameField(id))?ES_LEFT:ES_NUMBER|
            ((id==OPT+THRESHOLD||id==OPT+EXPORT_SCALE)?ES_RIGHT:ES_CENTER)):BS_OWNERDRAW),
        0,0,0,0,mainWnd,(HMENU)(INT_PTR)id,inst,NULL);
    if(!c)return NULL;
    if(ui.n>=(int)ARRAYSIZE(ui.items)){DestroyWindow(c);return NULL;}
    int msg=0;
    if(!edit)for(int i=1;i<MSG_COUNT;i++)if(txt==T(i)){msg=i;break;}
    ui.items[ui.n++]=(Item){c,t,x,y,width,height,id,img,msg};
    // Fixed array, no removals during the window's lifetime. One-based
    // slots leave zero for a control not yet registered with the owner.
    SetWindowLongPtrW(c,GWLP_USERDATA,ui.n);
    if(edit)SendMessageW(c,EM_SETLIMITTEXT,id==AL_FIND?95:id==AL_NAME?AL_NAME_LEN-1:id==FLD?MAX_PATH-2:id==800?90:id==COLOR_NAME?COLOR_NAME_LEN-1:nameField(id)?24:6,0);
    SetWindowSubclass(c,hoverProc,1,0);
    return c;
}
static void numberBox(int tab,int key,int x,int y,int width){
    WCHAR v[12];StringCchPrintfW(v,12,L"%d",cfg.v[key]);item(tab,OPT+key,v,x,y,width,21,-2);
}
static void toggle(int tab,int key,LPCWSTR s,int y){
    item(tab,OPT+key,s,920,y,56,30,-1);
}
#include "StorageUI.h"
#include "AfterUI.h"
#include "ToolbarUI.h"
#include "navigation.h"
#include "AccentUI.h"
static void formatHints(void);
static void hints(void){
    // Tooltips exist only for the lifetime of the main window.
    const struct{int id;LPCWSTR label;} targets[]={
        {OPEN_PALETTE,commandWord(CW_TIP)},{LOOK_BEFORE,appearanceWord(LOOK_HOLD_TIP)},{NAVBACK,T(87)},{NAVFORWARD,T(88)},{ABOUT_AUTHOR,aboutTelegram},
        {MINBTN,T(92)},{MAXBTN,T(93)},
        {CLOSEBTN,T(94)},{UNZOOM,T(95)},
        {BROWSE,T(99)},
        {MODEBTN,T(100)},{MODEBTN+1,T(101)},{MODEBTN+2,T(102)},
        {OPT+FRAME_RATIO,T(276)},
        {OPT+DETECT,T(149)},{OPT+MAGNIFIER,T(151)},{OPT+SHADOW,T(153)},
        {OPT+CURSOR,T(152)},{OPT+TOOLBAR_LINKED,T(155)},{OPT+COMPACT,T(156)},
        {OPT+SAVE,storageWord(4)},{OPT+COPY,T(164)},{OPT+CAPTURE_SOUND,T(166)},{OPT+ACTION_SOUND,T(168)},
        {OPT+QUICK,T(147)},{OPT+KEEP_WARM,T(145)}
    };
    ui.tips=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE,TOOLTIPS_CLASSW,NULL,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,
        CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,mainWnd,NULL,inst,NULL);
    navTips(TRUE);
    accentHints();
    if(!ui.tips)return;
    SendMessageW(ui.tips,TTM_SETDELAYTIME,TTDT_INITIAL,400);
    SendMessageW(ui.tips,TTM_SETMAXTIPWIDTH,0,u(420));
    for(int i=0;i<(int)ARRAYSIZE(targets);i++){
        TOOLINFOW info={0};info.cbSize=TTTOOLINFOW_V2_SIZE;info.hwnd=mainWnd;
        info.uFlags=TTF_IDISHWND|TTF_SUBCLASS;
        info.uId=(UINT_PTR)GetDlgItem(mainWnd,targets[i].id);
        info.lpszText=(LPWSTR)targets[i].label;
        if(info.uId)SendMessageW(ui.tips,TTM_ADDTOOLW,0,(LPARAM)&info);
    }
    formatHints();
}
static void endKeyEdit(void);
static void keyControls(void);
static void requestSave(void);
static BOOL applyPrefs(HWND w);
static void goHistory(int dir);
static BOOL mouseNav(UINT m,WPARAM a,LPARAM b);
#include "custom.h"
#include "FormSections.h"
#include "looks.h"
static BOOL saveChanged(void);
#include "Compare.h"
#include "format.h"
#include "SliderInput.h"
#include "packUI.h"
#include "AppearanceCompare.h"
static LPCWSTR activeThemeLabel(const Settings *s){
    static const LPCWSTR light[LANG_COUNT]={L"Светлая тема",L"Light theme",L"Helles Design",L"Tema claro",L"Thème clair",L"浅色主题"};
    static const LPCWSTR dark[LANG_COUNT]={L"Тёмная тема",L"Dark theme",L"Dunkles Design",L"Tema oscuro",L"Thème sombre",L"深色主题"};
    return (s->side==1?light:dark)[currentLanguage];
}
static LPCWSTR visibleThemeName(int id,BOOL light){
    LPCWSTR name=themes[id].name;
    if(light&&!lstrcmpW(name,L"One Dark"))return L"One Light";
    if(light&&!lstrcmpW(name,L"Tokyo Night"))return L"Tokyo Day";
    if(light&&!lstrcmpW(name,L"Rosé Pine"))return L"Rosé Pine Dawn";
    if(light&&!lstrcmpW(name,L"Kanagawa"))return L"Kanagawa Lotus";
    return name;
}
static void controls(void){
    LPCWSTR title[]={T(92),T(107),T(108)};
    for(int i=0;i<3;i++)item(-1,MINBTN+i,title[i],902+i*46,0,46,39,-1);
    railControls();
    item(-3,OPEN_PALETTE,commandWord(CW_TIP),0,0,74,28,-1);
    item(0,AL_FIND,L"",0,72,186,21,-2);
    item(0,AL_NAME,L"",0,72,186,21,-2);
    item(0,EMPTY_SHOT,commandWord(CW_CAPTURE),0,233,212,36,-1);
    item(0,EMPTY_SETTINGS,shortcutWord(KH_GALLERY),0,233,212,36,-1);
    toggle(1,QUICK,T(113),251);toggle(1,DETECT,T(114),331);toggle(1,MAGNIFIER,T(115),371);
    toggle(1,CURSOR,T(116),411);toggle(1,SHADOW,T(117),451);
    item(1,REGION_ADVANCED,workspaceWord(WS_FINE),0,387,240,38,-1);
    item(1,SMART_GUIDES,scenarioWord(SC_GUIDES),710,491,56,30,-1);
    item(1,BAR_OPEN,barWord(0),786,210,190,31,-1);
    toggle(1,COMPACT,T(118),529);
    item(1,OPT+FRAME_BUTTONS,P(41),770,568,206,32,-1);
    numberBox(1,TOOLBAR,822,613,66);
    hdrControls();videoControls();fileControls();searchControls();generalControls();aboutControls();
    item(1,OPT+WARM_SECONDS,T(120),817,664,99,32,-1);
    toggle(1,KEEP_WARM,T(121),665);
    toggle(1,TOOLBAR_LINKED,T(122),609);
    storeControls();
    item(3,STORAGE_OPEN,storageWord(0),721,194,180,32,-1);
    toggle(3,SAVE,storageWord(4),195);toggle(3,COPY,T(124),247);
    afterControls();
    toggle(3,CAPTURE_SOUND,T(125),381);toggle(3,ACTION_SOUND,T(126),418);
    for(int j=0;j<3;j++)item(3,NAME_FIELD+j,cfg.preset[j].name,314,511+j*62,178,21,-2);
    keyControls();
    formatControls();
    item(LOOK_FONTS,OPT+LANG_OPT,T(210),741,339,235,32,-1);
    item(LOOK_FONTS,OPT+FACE_OPT,ST(23),741,397,235,32,-1);
    item(LOOK_FONTS,OPT+HEAD_FACE,ST(24),741,455,235,32,-1);
    for(int i=0;i<2;i++)item(LOOK_SHAPE,FLAT_BUTTON+i,surfaceWord(i),628+178*i,590,170,38,-1);
    item(LOOK_SHAPE,FILL_SELECTION,surfaceWord(5),920,644,56,30,-1);
    item(LOOK_SHAPE,ROUND_WINDOW,surfaceWord(2),920,680,56,30,-1);
    item(LOOK_SHAPE,PRESET,T(132),752,338,85,32,-1);numberBox(LOOK_SHAPE,SCALE,851,344,64);
    item(LOOK_SHAPE,UNZOOM,L"↺",946,339,30,30,-1);
    item(LOOK_SHAPE,THEME_SHAPE,appearanceWord(LOOK_RESTORE),742,388,234,30,-1);
    for(int i=0;i<3;i++)item(LOOK_SHAPE,SHAPE+i,shapeLabel(i),304,425,216,40,-1);
    item(LOOK_SHAPE,RSLIDER,T(136),582,485,306,32,-1);
    item(LOOK_SHAPE,RAD_VALUE,L"",911,491,34,21,-2);
    item(LOOK_SHAPE,PSLIDER,ST(30),582,537,306,32,-1);
    item(LOOK_SHAPE,PIX_VALUE,L"",911,543,34,21,-2);
    item(9,MODEBTN,T(128),576,318,156,36,-1);
    item(9,MODEBTN+1,T(129),740,318,114,36,-1);
    item(9,MODEBTN+2,T(130),862,318,114,36,-1);
    item(9,OPEN_THEMES,appearanceWord(LOOK_GALLERY),565,368,166,32,-1);
    item(9,OPT+THEME,T(131),741,368,235,32,-1);
    for(int i=0;i<THEME_COUNT;i++){
        BOOL light=ui.edit.side==1;
        item(LOOK_THEMES,THEME_TILE+i,visibleThemeName(themeAt(i,light),light),304,376+i/3*56,216,48,-1);
    }
    for(int i=0;i<3;i++)item(9,OPT+ACCENT+i,T(216+i),304,446,216,48,-1);
    paletteControls();
    accentControls();
    toggle(9,ACCENT_TITLES,ST(29),582);
    item(7,LOOK_BEFORE,appearanceWord(LOOK_HOLD),884,66,92,30,-1);
    extraControls();packControls();defaultsControls();
}

static void repaint(void){
    syncShapeNumbers();
    RedrawWindow(mainWnd,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_NOERASE);
}
static void captionPosition(int,int*,int*,int*,int*);
static void moveItems(void){
    RECT r;GetClientRect(mainWnd,&r);
    ui.cw=logical(r.right);ui.ch=logical(r.bottom);
    railLayout();
    int dx=ui.right-976;
    HeadLayout bar=measureHeader();
    if(ui.tab==9||ui.tab==8)paletteLabels();
    HDWP pack=BeginDeferWindowPos(ui.n);
    for(int i=0;i<ui.n;i++){
        Item a=ui.items[i];int x=a.x,y=a.y,width=a.cx;
        BOOL visible=a.tab<0||a.tab==ui.tab;
        if(ui.tab==LOOK_THEMES&&a.id>=MODEBTN&&a.id<=MODEBTN+2){visible=TRUE;y=318;}
        if(visible&&a.id==ROLE_FIX)visible=!ui.contrast&&(canRevertInk()||needsInkRepair());
        if(a.id==SPACE_TEXT&&!ui.edit.v[QUICK])visible=FALSE;
        if((a.id==LENS_ZOOM||a.id==LENS_GRID)&&!ui.edit.v[MAGNIFIER])visible=FALSE;
        if((a.id==AFTER_DOUBLE||a.id==AFTER_COMPACT)&&!ui.edit.after.show)visible=FALSE;
        if((a.id==AFTER_CLEAR||a.id==FAST_PNG)&&!ui.edit.v[COPY])visible=FALSE;
        if(a.id>=AFTER_CORNER&&a.id<=AFTER_SECONDS&&!ui.edit.after.show)visible=FALSE;
        if(a.id==OPT+WARM_SECONDS&&!ui.edit.v[KEEP_WARM])visible=FALSE;
        if(a.id==OPT+TOOLBAR&&ui.edit.v[TOOLBAR_LINKED])visible=FALSE;
        if(headerChild(a.id)){
            customPosition(&a,bar,&x,&y);
            width=a.cx;ui.items[i].cx=a.cx;ui.items[i].cy=a.cy;
        }
        if(a.id==OPT+HEAD_CENTER&&!bar.showName)visible=FALSE;
        if(a.tab==-2){
            x=ui.rail==78?21:10;
            y=railButtonY(a.id);width=ui.rail-2*x;
            if(a.id>PAGE){visible=y>=0;ui.items[i].cy=a.cy=railHeight();}
            ui.items[i].cx=width;
        }
        if(a.tab>0){
            if(nameField(a.id)){x=ui.left+10;width=ui.right-ui.left-466;ui.items[i].cx=width;}
            else if(a.id==FLD){x=ui.left+10;width=ui.right-ui.left-76;}

            else x+=dx;
        }
        if(a.tab==3&&visible){visible=afterPlaceControl(a.id,&x,&y,&width,a.cy);ui.items[i].cx=width;}
        if(a.tab==1&&visible){visible=regionPlace(a.id,&x,&y,&width,&a.cy);ui.items[i].cx=width;ui.items[i].cy=a.cy;}
        if(workspacePage(a.tab)&&visible){
            visible=workspacePlace(a.id,&x,&y,&width,&a.cy);ui.items[i].cx=width;ui.items[i].cy=a.cy;
        }
        if(a.tab==STORAGE_PAGE&&visible){visible=storePlace(a.id,&x,&y,&width);ui.items[i].cx=width;}
        if(a.tab==BAR_PAGE&&visible){
            visible=barPlace(a.id,&x,&y,&width);ui.items[i].cx=width;
        }
        if(a.id==LOOK_BEFORE){
            visible=railPage(ui.tab)==7;
            x=ui.right-width-((ui.tab==7||ui.tab==8)?194:0);
        }
        if(visible&&(colorSlot(a.id)||eraseSlot(a.id)||roleButton(a.id)||(a.id>=OPT+ACCENT&&a.id<=OPT+INK))){
            BOOL erase=eraseSlot(a.id),saved=erase||colorSlot(a.id);
            int k=roleButton(a.id)?a.id-ROLE_SURFACE:erase?a.id-COLOR_ERASE:saved?a.id-COLOR_USE:(a.id-OPT-ACCENT+2)%3;
            if(saved&&!myColors()[k].name[0])visible=FALSE;
            int step=ui.right-ui.left+12;
            x=ui.left+MulDiv(step,k,3);width=ui.left+MulDiv(step,k+1,3)-12-x;
            if(erase){x+=width-30;width=30;}else if(saved)width-=30;
            ui.items[i].cx=width;
        }
        if(visible&&(shapeChoice(a.id)||themeTile(a.id))){
            int step=ui.right-ui.left+12,k=themeTile(a.id)?(a.id-THEME_TILE)%3:a.id-SHAPE;
            x=ui.left+MulDiv(step,k,3);width=ui.left+MulDiv(step,k+1,3)-12-x;
            ui.items[i].cx=width;
        }
        if(visible&&captionChoice(a.id)){
            captionPosition(a.id,&x,&y,&width,&a.cy);ui.items[i].cx=width;ui.items[i].cy=a.cy;
        }
        if(a.id>=PK_FOLDER&&a.id<PK_END&&visible){placePack(a.id,&x,&width);ui.items[i].cx=width;}
        if(visible&&(a.id==OPT+HDR||(a.id>=600&&a.id<750))){
            visible=(a.id<650?hdrPlace:a.id<700?videoPlace:filePlace)(a.id,&x,&y,&width,&a.cy);
            ui.items[i].cx=width;ui.items[i].cy=a.cy;
        }else if((a.tab==11||a.tab==12||a.tab==13)&&visible){
            visible=(a.tab==11?searchPlace:a.tab==12?generalPlace:aboutPlace)(a.id,&x,&y,&width,&a.cy);ui.items[i].cx=width;ui.items[i].cy=a.cy;
        }else if(a.tab==6&&visible){
            visible=placeFormat(a.id,&x,&y,&width);
            if(a.id==FMT_COMPARE)ui.items[i].cy=a.cy=sampleHeight();
            ui.items[i].cx=width;
        }
        if(a.id==KEY_HELP){x=ui.left;width=min(240,ui.right-ui.left-372);ui.items[i].cx=width;}
        if(a.id==EMPTY_SHOT||a.id==EMPTY_SETTINGS){
            visible=visible&&!al;
            x=ui.left+(a.id==EMPTY_SETTINGS?226:0);
        }
        if(a.id==AL_FIND||a.id==AL_NAME){
            alPlace(a.id,&x,&y,&width,&visible);
            ui.items[i].cx=width;
        }
        BOOL was=(GetWindowLongPtrW(a.w,GWL_STYLE)&WS_VISIBLE)!=0;
        if(!was&&!visible)continue;
        // Hide at the previous location. Never move a departing control back
        // to its creation-time placeholder or through the incoming layout.
        UINT flags=SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOREDRAW|SWP_NOCOPYBITS|(visible?SWP_SHOWWINDOW:SWP_HIDEWINDOW);
        if(!visible)flags|=SWP_NOMOVE|SWP_NOSIZE;
        if(was&&visible){
            RECT old;GetWindowRect(a.w,&old);MapWindowPoints(NULL,mainWnd,(POINT*)&old,2);
            if(old.left==u(x)&&old.top==u(y)&&old.right-old.left==u(width)&&old.bottom-old.top==u(a.cy))continue;
        }
        if(pack)pack=DeferWindowPos(pack,a.w,NULL,u(x),u(y),u(width),u(a.cy),flags);
        if(!pack)SetWindowPos(a.w,NULL,u(x),u(y),u(width),u(a.cy),flags);
    }
    if(pack)EndDeferWindowPos(pack);
    if(!ui.switching)repaint();
}
static void updateMarker(int page,BOOL animate){
    BOOL effects=FALSE;KillTimer(mainWnd,SLIDE);
    ui.from=ui.marker;ui.to=markerFor(page);
    if(animate&&ui.from>=0&&ui.to>=0&&!testing&&ui.from!=ui.to&&IsWindowVisible(mainWnd)&&
       SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&effects,0)&&effects){
        ui.started=GetTickCount64();
        if(SetTimer(mainWnd,SLIDE,15,NULL))return;
    }
    ui.marker=ui.to;
}
static void profileNames(void){
    BOOL busy=ui.busy;ui.busy=TRUE;
    for(int j=0;j<3;j++){
        CapturePreset *p=&ui.edit.preset[j];
        WCHAR name[50];StringCchPrintfW(name,50,L"%s %d",T(259),j+1);
        SetDlgItemTextW(mainWnd,NAME_FIELD+j,p->name[0]?p->name:p->custom?name:T(260+j));
    }
    ui.busy=busy;
}
static void enterPage(int page,BOOL push){
    if(page==1)guidePreview=smartGuides();
    if(!mainWnd||ui.switching||page<0||page>RECORD_PAGE)return;
    stripCancel();
    BOOL redraw=page!=ui.tab&&IsWindowVisible(mainWnd);
    ui.switching=TRUE;
    railReveal(page);
    updateMarker(page,ui.count&&page!=ui.tab);
    if(page==1||page==BAR_PAGE)barEnter(page);
    if(page!=CAPTURE_PAGE&&ui.tab==CAPTURE_PAGE)workspaceLeave();
    if(workspacePage(page))workspaceEnter(page);
    if(railPage(page)==7)packLabels();
    if(ui.tips)SendMessageW(ui.tips,TTM_POP,0,0);
    BOOL first=!ui.count,changed=page!=ui.tab;
    if(push&&(first||changed)){
        if(first)ui.pos=-1;
        if(ui.pos==47){MoveMemory(ui.path,ui.path+1,47*sizeof(int));ui.pos--;}
        ui.path[++ui.pos]=page;ui.count=ui.pos+1;
    }
    endKeyEdit();
    if(page==4)syncKeys();
    if(page==3){storageRefresh();SetDlgItemTextW(mainWnd,STORAGE_OPEN,storageWord(0));if(changed||first)profileNames();}
    if(page==0){
        if(first||changed)SetDlgItemTextW(mainWnd,AL_FIND,L"");
        if(redraw||IsWindowVisible(mainWnd))alEnter();
    }else if(ui.tab==0){alClose();ZeroMemory(&alResume,sizeof(alResume));}
    if(changed){
        resetSettingsSliders();clearMotion();pageLeave(ui.tab);
        if(ui.tab==STORAGE_PAGE)storeLeave();
        HWND compare=GetDlgItem(mainWnd,LOOK_BEFORE);
        if(beforeLook.held)compareInput(compare,WM_CANCELMODE,0);
        if(railPage(page)!=7)forgetLook();
    }
    ui.tab=page;ui.hover=ui.sampleFocus=0;profileMessage=-1;ZeroMemory(&ui.crumb,sizeof(ui.crumb));
    if((first||changed)&&page==STORAGE_PAGE)storeEnter();
    if(first||changed){if(page==2)hdrEnter();if(page==5||page==6)fileEnter();if(page==10)videoEnter();if(page==11)searchEnter();if(page==12)generalEnter();}
    EnableWindow(GetDlgItem(mainWnd,NAVBACK),ui.pos>0);
    EnableWindow(GetDlgItem(mainWnd,NAVFORWARD),ui.pos+1<ui.count);
    moveItems();
    if(railPage(page)==7&&!beforeLook.bitmap)rememberLook();
    ui.switching=FALSE;
    if(!testing&&changed&&IsWindowVisible(mainWnd)){
        SendMessageW(mainWnd,WM_CHANGEUISTATE,MAKEWPARAM(UIS_SET,UISF_HIDEFOCUS),0);
        SetFocus(railFocus(page));
    }
    repaint();
}
static void changePage(int page){enterPage(page,TRUE);}
static void crumbNavigate(int page){
    if(!page||!saveChanged())return;
    if(page==11){
        SetDlgItemTextW(mainWnd,800,L"");
        if(ui.tab==11){SetFocus(GetDlgItem(mainWnd,800));return;}
    }
    changePage(page);
}
static void goHistory(int dir){
    if(ui.pos+dir>=0&&ui.pos+dir<ui.count){
        ui.pos+=dir;enterPage(ui.path[ui.pos],FALSE);
    }
}
static BOOL mouseNav(UINT m,WPARAM a,LPARAM b){
    if(!ui.ready||ui.busy||ui.committing)return FALSE;
    if(m==WM_XBUTTONDOWN||m==WM_NCXBUTTONDOWN||m==WM_XBUTTONDBLCLK||m==WM_NCXBUTTONDBLCLK)return TRUE;
    if(m==WM_XBUTTONUP||m==WM_NCXBUTTONUP){
        goHistory(GET_XBUTTON_WPARAM(a)==XBUTTON1?-1:1);return TRUE;
    }
    if(m==WM_APPCOMMAND){
        int cmd=GET_APPCOMMAND_LPARAM(b);
        if(cmd==APPCOMMAND_BROWSER_BACKWARD||cmd==APPCOMMAND_BROWSER_FORWARD){
            goHistory(cmd==APPCOMMAND_BROWSER_BACKWARD?-1:1);return TRUE;
        }
    }
    return FALSE;
}
// Unshared, owned by this window. Request the physical size on every DPI
// or scale change; the resource loader uses the exact icon frame if present.
static void updateHeaderIcon(void){
    int px=u(20);
    if(ui.brandMark&&ui.brandPx==px)return;
    HICON next=(HICON)LoadImageW(inst,MAKEINTRESOURCEW(101),IMAGE_ICON,px,px,LR_DEFAULTCOLOR);
    if(ui.brandMark)DestroyIcon(ui.brandMark);
    ui.brandMark=next;
    ui.brandPx=px;
}
static void replaceFonts(void){
    HFONT old=ui.body,priorNumber=ui.number;ui.body=ui.number=NULL;deleteFonts();
    updateHeaderIcon();
    privateFont(ui.edit.v[FACE_OPT],TRUE);
    if(ui.edit.v[HEAD_FACE]>=0)privateFont(ui.edit.v[HEAD_FACE],TRUE);
    LPCWSTR family=appFaces[ui.edit.v[FACE_OPT]];
    ui.body=uiFont(14,FW_NORMAL,family);
    BOOL plex=ui.edit.v[FACE_OPT]==16;
    if(plex)privateFont(PLEX_MONO,TRUE);
    ui.number=uiFont(13,FW_NORMAL,plex?appFaces[PLEX_MONO]:family);
    ui.heading=headingFontPx(&ui.edit,u(15));
    ui.label=settingFont(14);
    ui.labelSmall=settingFont(12);
    ui.brand=uiFont(16,FW_SEMIBOLD,family);
    makeCrumbFonts(18);
    ui.small=uiFont(13,FW_NORMAL,family);
    ui.title=headingFontPx(&ui.edit,u(20));
    ui.symbol=uiFont(12,FW_NORMAL,L"Segoe MDL2 Assets");
    for(int i=0;i<ui.n;i++){
        Item a=ui.items[i];
        BOOL numeric=a.img==-2&&(GetWindowLongPtrW(a.w,GWL_STYLE)&ES_NUMBER);
        SendMessageW(a.w,WM_SETFONT,(WPARAM)(numeric?ui.number:ui.body),FALSE);
    }
    if(old)DeleteObject(old);
    if(priorNumber)DeleteObject(priorNumber);
}
static void layout(HWND w,int dpiNow,RECT *suggested){
    if(ui.busy)return;
    ui.busy=TRUE;
    RECT bounds;GetWindowRect(w,&bounds);if(suggested)bounds=*suggested;
    MONITORINFO mi={0};mi.cbSize=sizeof(mi);GetMonitorInfoW(MonitorFromRect(&bounds,MONITOR_DEFAULTTONEAREST),&mi);
    RECT area=mi.rcWork;
    ui.unit=dpiNow*ui.edit.v[SCALE];
    ui.unit=min(ui.unit,min(MulDiv(area.right-area.left-12,9600,700),MulDiv(area.bottom-area.top-12,9600,728)));
    ui.unit=max(5400,ui.unit);
    int width=min(u(WIDE),area.right-area.left-8),height=min(u(TALL),area.bottom-area.top-8);
    int x=(bounds.left+bounds.right-width)/2,y=(bounds.top+bounds.bottom-height)/2;
    x=max(area.left,min(area.right-width,x));y=max(area.top,min(area.bottom-height,y));
    replaceFonts();styleUI();
    if(!IsZoomed(w))SetWindowPos(w,NULL,x,y,width,height,SWP_NOACTIVATE|SWP_NOZORDER|SWP_FRAMECHANGED|SWP_NOCOPYBITS);
    ui.ready=TRUE;ui.busy=FALSE;moveItems();
}
static void divider(HDC d,int y){
    drawRect(d,ui.left,y,ui.right-ui.left,1,ui.line);
    if(!ui.round)drawRect(d,ui.left,y+1,ui.right-ui.left,1,mix(ui.bg,RGB(0,0,0),10));
}
static void section(HDC d,int y,LPCWSTR title){
    textAt(d,ui.left,y,ui.right-ui.left,24,title,ui.heading,ui.fg,0);divider(d,y+29);
}
static void row(HDC d,int y,int h,LPCWSTR title,LPCWSTR sub,int gap){
    int width=ui.right-ui.left-gap;
    labelAt(d,ui.left,y+(sub?(h==52?5:10):0),width,sub?20:h,title,ui.fg,0);
    if(sub)textAt(d,ui.left,y+(h==52?26:33),width,20,sub,ui.body,ui.dim,0);
    if(ui.tab!=4||(y!=112&&y!=314&&y!=427&&y!=541))divider(d,y+h);
}
static void editBorder(HDC d,int x,int y,int width){
    box(d,x,y,width,33,radiusFor(33),ui.fill,ui.edge);
}
#include "keyui.h"
#include "QuickPreview.h"
#include "CustomColors.h"
#include "AppearanceUI.h"
static void paintMain(HWND w,HDC d){
    (void)w;
    int W=ui.cw,H=ui.ch,X=ui.left,R=ui.right;
    int hh=ui.edit.v[HEAD_HEIGHT];
    // Always cover the physical client, including newly exposed margins and
    // the extra pixel sometimes lost in the logical DPI round trip.
    RECT client;GetClientRect(w,&client);
    SetDCBrushColor(d,ui.bg);FillRect(d,&client,(HBRUSH)GetStockObject(DC_BRUSH));
    drawRect(d,0,0,W,hh,ui.header);drawRect(d,0,hh,ui.rail,H-hh,ui.side);
    COLORREF seam=mix(ui.side,RGB(0,0,0),12);
    if(!ui.edit.theme.unified)drawRect(d,0,hh-1,W,1,seam);
    drawRect(d,ui.rail-1,hh,1,H-hh,seam);
    HeadLayout bar=measureHeader();
    drawHeaderText(d,bar);
    railChrome(d);
    if(workspacePage(ui.tab)){workspacePaint(d);return;}
    if(ui.tab){
        if(!titleInBar())drawCrumbs(d,X,R-2-(railPage(ui.tab)==7?96:0)-((ui.tab==7||ui.tab==8)?200:GetDlgItem(w,830+ui.tab)?168:0));
    }else{
        alPaint(d);return;
    }
    switch(ui.tab){
    case STORAGE_PAGE:storePaint(d);break;
    case BAR_PAGE:barPaint(d);break;
    case 1:paintRegionSettings(d);break;
    case 2:hdrPaint(d);break;
    case 10:videoPaint(d);break;
    case 11:searchPaint(d);break;
    case 12:generalPaint(d);break;
    case 13:aboutPaint(d);break;
    case 3:paintAfterSettings(d);break;
    case 4:paintKeys(d);break;
    case 5:filePaint(d);break;
    case 6:paintFormat(d);break;
    case 7:case 8:case 9:case LOOK_FONTS:case LOOK_SHAPE:case LOOK_ICONS:case LOOK_THEMES:appearancePaint(d);break;
    }
}

static void drawModeButton(HDC dc,int mode,int w,int h,COLORREF fill){
    BOOL selected=ui.edit.v[MODE]==mode;
    buttonBox(dc,0,0,w,h,radiusFor(h),selected?mix(fill,ui.accent,15):fill,selected?ui.accent:ui.edge,selected);
    LPCWSTR label=T(128+mode);
    // Keep the full label when a wider font leaves no room for the miniature.
    SIZE size={0};
    HGDIOBJ old=SelectObject(dc,ui.body);
    GetTextExtentPoint32W(dc,label,lstrlenW(label),&size);
    SelectObject(dc,old);
    int width=logical(size.cx)+3;
    if(width+28>w-16){
        textAt(dc,5,0,w-10,h,label,ui.body,ui.fg,DT_CENTER);
        return;
    }
    int x=(w-width-28)/2,y=(h-16)/2;
    for(int side=0;side<(mode?1:2);side++){
        BOOL light=mode==1||(!mode&&!side);
        int saved=SaveDC(dc);
        if(!mode)IntersectClipRect(dc,u(x+10*side),0,u(x+10*(side+1)),u(h));
        COLORREF paper=light?RGB(252,252,253):RGB(35,37,41);
        COLORREF line=light?RGB(139,145,154):RGB(177,184,195);
        glyphBox(dc,x,y,20,16,3,paper,mix(paper,line,58));
        drawRect(dc,x+4,y+5,12,2,line);
        drawRect(dc,x+4,y+9,8,2,line);
        RestoreDC(dc,saved);
    }
    textAt(dc,x+28,0,width,h,label,ui.body,ui.fg,DT_CENTER);
}
static void themeSample(HDC dc,int x,int height,COLORREF bg,COLORREF fg,COLORREF accent){
    int y=(height-22)/2;
    box(dc,x,y,22,22,radiusFor(22),bg,ui.edge);
    textAt(dc,x,y,22,18,L"Aa",ui.small,fg,DT_CENTER);
    drawRect(dc,x+6,y+17,10,2,accent);
}
// Present only the finished control or damaged window region. No persistent
// back buffer, and no second desktop-sized bitmap during a full capture.
typedef struct { HDC dc; HBITMAP bitmap; HGDIOBJ old; } PaintBuffer;
static HDC beginBuffer(PaintBuffer *buf,HDC dst,RECT r){
    int width=r.right-r.left,height=r.bottom-r.top;
    if(width<=0||height<=0)return dst;
    buf->dc=CreateCompatibleDC(dst);
    if(buf->dc)buf->bitmap=CreateCompatibleBitmap(dst,width,height);
    if(buf->bitmap)buf->old=SelectObject(buf->dc,buf->bitmap);
    if(!buf->old)return dst;
    SetViewportOrgEx(buf->dc,-r.left,-r.top,NULL);
    IntersectClipRect(buf->dc,r.left,r.top,r.right,r.bottom);
    return buf->dc;
}
static void freePaintBuffer(PaintBuffer *buf){
    if(buf->old)SelectObject(buf->dc,buf->old);
    if(buf->bitmap)DeleteObject(buf->bitmap);
    if(buf->dc)DeleteDC(buf->dc);
}
static void endBuffer(PaintBuffer *buf,HDC dst,RECT r){
    if(buf->old)BitBlt(dst,r.left,r.top,r.right-r.left,r.bottom-r.top,buf->dc,r.left,r.top,SRCCOPY);
    freePaintBuffer(buf);
}
static void drawButton(DRAWITEMSTRUCT *d){
    HWND c=d->hwndItem;HDC dc=d->hDC;
    LONG_PTR slot=GetWindowLongPtrW(c,GWLP_USERDATA);
    if(slot<1||slot>ui.n||ui.items[slot-1].w!=c)return;
    PaintBuffer buf={0};dc=beginBuffer(&buf,dc,d->rcItem);
    Item item=ui.items[slot-1];int id=item.id;
    int w=item.cx,h=item.cy,img=item.img;
    BOOL wasPressed=ui.pressed;ui.pressed=(d->itemState&ODS_SELECTED)!=0;
    BOOL nav=item.tab==-2,hover=c==menuAnchor||id==ui.hover||(d->itemState&ODS_SELECTED);
    double heat=controlMotion((int)slot-1,FALSE,hover);
    COLORREF fill=slideMix(ui.fill,ui.hi,heat);
    if(d->itemState&ODS_SELECTED)fill=mix(fill,RGB(0,0,0),8);
    WCHAR title[160];GetWindowTextW(c,title,160);
    int saved=SaveDC(dc);int curve=radiusFor(h);
    BOOL onCard=insideForm(item.tab,id);
    if(onCard)fill=slideMix(mix(formFill(),ui.fg,ui.edit.side==1?8:7),ui.hi,heat);
    drawRect(dc,0,0,w+1,h+1,item.tab==-2?ui.side:item.tab<0?ui.header:onCard?formFill():ui.bg);
    if(id==REGION_ADVANCED)foldButton(dc,w,h,workspaceWord(WS_FINE),regionAdvanced?formWord(FR_HIDE):formWord(FR_ADVANCED_TIP),regionAdvanced,hover);
    else if(workspacePage(item.tab))workspaceDraw(dc,id,w,h,hover,heat);
    else if(item.tab==STORAGE_PAGE)storeDraw(dc,id,w,h,title,heat);
    else if(item.tab==BAR_PAGE)barDraw(dc,id,w,h,hover);
    else if(id==LOOK_BEFORE){
        buttonBox(dc,0,0,w,h,curve,beforeLook.held?mix(ui.bg,ui.accent,14):fill,beforeLook.held?ui.activePage:ui.edge,beforeLook.held);
        textAt(dc,7,0,19,h,L"\xE7B3",ui.symbol,ui.activePage,DT_CENTER);
        textAt(dc,26,0,w-30,h,appearanceWord(LOOK_HOLD),ui.body,ui.fg,DT_CENTER);
    }
    else if((id==OPT+HDR||(id>=600&&id<650))&&hdrDraw(dc,id,w,h,hover)){}
    else if(id==VIDEO_RINGS)drawSwitch(dc,(int)slot-1,ui.edit.clickRings,heat);
    else if(id==650+VID_FRAME||id==650+VID_SHADE||id==650+VID_SOUND||id==650+VID_MIC)
        drawSwitch(dc,(int)slot-1,videoValue(&ui.edit.video,id-650),heat);
    else if(id>=650&&id<700&&videoDraw(dc,id,w,h,hover)){}
    else if(id>=831&&id<=840&&defaultsDraw(dc,id,w,h,hover)){}
    else if(id==SMART_GUIDES)drawSwitch(dc,(int)slot-1,guidePreview,heat);
    else if(item.tab==12&&generalDraw(dc,id,w,h,hover)){}
    else if(id>=ABOUT_AUTHOR&&id<=ABOUT_LICENSES&&aboutDraw(dc,id,w,h,hover)){}
    else if(id>=800&&id<820&&searchDraw(dc,id,w,h,hover)){}
    else if(id>=700&&id<750&&fileDraw(dc,id,w,h,hover)){}
    else if(id>=PK_FOLDER&&id<PK_END)drawPackButton(dc,id,w,h,hover,heat,(int)slot-1);
    else if(drawKey(dc,id,w,h,hover)){}
    else if(item.tab==6&&drawFormat(dc,id,w,h,title,hover)){}
    else if(captionChoice(id))drawCaptionChoice(dc,id-CAPSTYLE,w,h,hover);
    else if(themeTile(id))drawThemeTile(dc,id-THEME_TILE,w,h,hover);
    else if(id==OPEN_THEMES){
        buttonBox(dc,0,0,w,h,curve,fill,hover?ui.activePage:ui.edge,FALSE);
        for(int i=0;i<4;i++)box(dc,13+i%2*8,9+i/2*8,6,6,1,ui.activePage,ui.activePage);
        textAt(dc,30,0,w-33,h,appearanceWord(LOOK_GALLERY),ui.body,ui.fg,DT_CENTER);
    }
    else if(id==OPEN_PALETTE){
        buttonBox(dc,0,0,w,h,radiusFor(16),hover?ui.hi:ui.header,hover?ui.activeBar:ui.edge,FALSE);
        textAt(dc,4,0,18,h,L"\xE721",ui.symbol,hover?ui.activeBar:ui.ink,DT_CENTER);
        textAt(dc,22,0,w-26,h,L"Ctrl+K",ui.small,ui.fg,DT_CENTER);
    }else if(item.tab==-3){
        drawNavButton(dc,id,w,h,hover,IsWindowEnabled(c));
    }else if(item.tab==-1){
        paintCaption(dc,id,w,h,hover);
    }else if(id>=ACCENT_FIRST&&id<=ACCENT_AUTO){
        drawAccent(dc,id,w,h,hover);
    }else if(id==LOAD_LOOK||id==SAVE_LOOK){
        drawThemeTransfer(dc,id,w,h,hover);
    }else if(id==THEME_SHAPE){
        BOOL automatic=shapeIndex(&ui.edit)==SHAPE_THEME;
        if(hover&&!automatic)buttonBox(dc,0,0,w,h,curve,ui.fill,ui.edge,FALSE);
        textAt(dc,4,0,w-10,h,appearanceWord(automatic?LOOK_AUTO:LOOK_RESTORE),ui.small,automatic?ui.dim:ui.activePage,DT_RIGHT);
    }else if(finishChoice(id)){
        BOOL raised=id==RAISED_BUTTON,active=raised==ui.edit.raised;
        surfaceBox(dc,0,0,w,h,curve,active?mix(fill,ui.activePage,noOutline()?22:12):fill,active?ui.activePage:hover?ui.dim:ui.edge,raised,ui.pressed);
        if(active)textAt(dc,7,0,20,h,L"\xE73E",ui.symbol,ui.activePage,DT_CENTER);
        textAt(dc,17,0,w-34,h,surfaceWord(raised),ui.body,active?ui.activePage:ui.fg,DT_CENTER);
    }else if(id>=REGION_DIM&&id<=SPACE_TEXT){
        WCHAR value[80];
        if(id==REGION_DIM)StringCchPrintfW(value,80,L"%s  %d%%",afterWord(AW_DIM),ui.edit.dimPercent);
        else StringCchPrintfW(value,80,L"%s  %s",(id==AUTO_BAR?ui.edit.autoBar:id==SPACE_TEXT?ui.edit.spaceText:ui.edit.fastPng)?L"✓":L"○",afterWord(AW_DIM+id-REGION_DIM));
        buttonBox(dc,0,0,w,h,curve,hover?ui.hi:fill,hover?ui.activePage:ui.edge,FALSE);
        if(id==REGION_DIM){
            int pos=12+MulDiv(w-24,ui.edit.dimPercent,90);
            textAt(dc,2,0,w-4,h-8,value,ui.small,ui.fg,DT_CENTER);
            drawRect(dc,12,h-8,w-24,2,ui.edge);
            if(pos>12)drawRect(dc,12,h-8,pos-12,2,ui.activePage);
            glyphBox(dc,pos-4,h-11,8,8,4,ui.activePage,ui.activePage);
        }else textAt(dc,2,0,w-4,h,value,ui.body,ui.fg,DT_CENTER);
    }else if(id==LENS_ZOOM||id==LENS_GRID||id==AFTER_COMPACT){
        WCHAR value[80];
        if(id==LENS_ZOOM)StringCchPrintfW(value,80,L"%d×",ui.edit.lensZoom);
        else StringCchPrintfW(value,80,L"%s  %s",(id==LENS_GRID?ui.edit.lensGrid:ui.edit.after.compact)?L"✓":L"○",afterWord(id==LENS_GRID?AW_GRID:AW_COMPACT));
        buttonBox(dc,0,0,w,h,curve,hover?ui.hi:fill,hover?ui.activePage:ui.edge,FALSE);
        textAt(dc,0,0,w,h,value,ui.body,ui.fg,DT_CENTER);
    }else if(id==AFTER_SHOW){
        drawSwitch(dc,(int)slot-1,ui.edit.after.show,heat);
    }else if(id==FILL_SELECTION){
        drawSwitch(dc,(int)slot-1,ui.edit.fillOnly,heat);
    }else if(id==ROUND_WINDOW){
        drawSwitch(dc,(int)slot-1,ui.edit.roundWindow,heat);
    }else if(shapeChoice(id)){
        drawShapeChoice(dc,id-SHAPE,w,h,hover);
    }else if(id==RSLIDER||id==PSLIDER){
        int r=id==PSLIDER?ui.edit.v[PIXEL_STEP]:buttonRadius(&ui.edit);
        sliderTrack(dc,u(10),u(w)-u(10),u(16),ui.unit/96,u(buttonRadius(&ui.edit)),r,
                    id==PSLIDER?meta[PIXEL_STEP].max:meta[RADIUS].max,ui.bg,ui.fg,ui.accent,hover,c,
                    id==PSLIDER?SL_PIXEL:SL_RADIUS);
    }else if(nav){
        drawRailButton(dc,c,id,img,h,title,hover,heat);
    }else if(id>=MODEBTN&&id<=MODEBTN+2){
        drawModeButton(dc,id-MODEBTN,w,h,fill);
    }else if((id>=OPT&&id<=OPT+KEYS)||id==OPT+CAPTURE_SOUND||id==OPT+ACTION_SOUND||id==OPT+TOOLBAR_LINKED||id==OPT+KEEP_WARM||isExtraToggle(id)){
        drawSwitch(dc,(int)slot-1,ui.edit.v[id-OPT],heat);
    }else if(id==ROLE_HEADER){
        drawSwitch(dc,(int)slot-1,ui.edit.theme.unified,heat);
    }else if(id==ROLE_FIX||id==ROLE_MODE){
        drawColorAction(dc,id,w,h,hover);
    }else if(id==ROLE_SURFACE||id==ROLE_TINT||id==OPT+ACCENT||id==OPT+PAPER||id==OPT+INK){
        drawCustomColor(dc,id,w,h,hover);
    }else if(id==COLOR_SAVE||id==COLOR_RESTORE||colorSlot(id)||eraseSlot(id)){
        drawColorAction(dc,id,w,h,hover);
    }else if(id==OPT+THEME||id==OPT+WARM_SECONDS||id==OPT+LANG_OPT||(id==OPT+FACE_OPT||id==OPT+HEAD_FACE)||id==PRESET||isExtraOption(id)||afterOption(id)){
        buttonBox(dc,0,0,w,h,curve,c==menuAnchor?mix(ui.fill,ui.accent,9):fill,c==menuAnchor?mix(ui.fill,ui.accent,57):ui.edge,c==menuAnchor);
        LPCWSTR str;WCHAR val[24],name[64];int left=12;
        if(id==OPT+THEME){
            str=paletteTitle();left=38;
            themeSample(dc,8,h,ui.bg,ui.fg,ui.accent);
        }
        else if(id==OPT+LANG_OPT)str=nativeNames[ui.edit.v[LANG_OPT]];
        else if(id==OPT+FACE_OPT||id==OPT+HEAD_FACE)str=fontLabel(ui.edit.v[id-OPT],name);
        else if(afterOption(id)){
            str=afterTitle(id,afterValue(&ui.edit.after,id),val);
            if(id==AFTER_CLEAR){StringCchPrintfW(name,64,L"%s  ·  %s",afterWord(AW_CLEAR),str);str=name;}
        }
        else if(isExtraOption(id))str=customText(id,ui.edit.v[id==OUT_PRESET?EXPORT_SCALE:id-OPT],val);
        else if(id==OPT+WARM_SECONDS){StringCchPrintfW(val,24,T(199),ui.edit.v[WARM_SECONDS]);str=ui.edit.v[WARM_SECONDS]?val:T(226);}
        else{StringCchPrintfW(val,24,L"%d%%",ui.edit.v[SCALE]);str=val;}
        BOOL value=id==PRESET||id==OPT+HEAD_HEIGHT||id==OPT+HEAD_SIZE||id==OUT_PRESET;
        textAt(dc,left,0,w-left-24,h,str,value?ui.number:ui.body,ui.fg,0);
        if(c==menuAnchor||!packDraw(dc,L"common/dropdown",u(w-21),u((h-14)/2),u(14),ui.dim))textAt(dc,w-24,0,21,h,c==menuAnchor?L"\xE70E":L"\xE70D",ui.symbol,c==menuAnchor?ui.accent:ui.dim,DT_CENTER);
    }else{
        if((id!=RESETLOOK&&id!=RESET_TITLE&&id!=MEMORY_INFO)||hover)buttonBox(dc,0,0,w,h,curve,fill,ui.edge,FALSE);
        if(img>=0)glyph(dc,img,15,(h-16)/2);
        textAt(dc,img>=0?36:0,0,w-(img>=0?36:0),h,title,(id==RESETLOOK||id==RESET_TITLE||(id>=PROFILE_USE&&id<=PROFILE_STORE+2))?ui.small:ui.body,ui.fg,DT_CENTER);
    }
    if(GetCapture()!=c&&(d->itemState&ODS_FOCUS)&&!(d->itemState&ODS_NOFOCUSRECT)){RECT f=d->rcItem;InflateRect(&f,-2,-2);DrawFocusRect(dc,&f);}
    ui.pressed=wasPressed;
    RestoreDC(dc,saved);endBuffer(&buf,d->hDC,d->rcItem);
}
static BOOL alPickFolder(HWND w,WCHAR *result){
    *result=0;
    HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    IFileOpenDialog *pick=NULL;
    if(SUCCEEDED(CoCreateInstance(&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOpenDialog,(void**)&pick))){
        IFileOpenDialog_SetOptions(pick,FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT|FOS_PATHMUSTEXIST);
        IFileOpenDialog_SetTitle(pick,T(200));
        WCHAR p[MAX_PATH];GetDlgItemTextW(w,FLD,p,MAX_PATH);
        IShellItem *item=NULL;
        if(SUCCEEDED(SHCreateItemFromParsingName(p,NULL,&IID_IShellItem,(void**)&item))){
           IFileOpenDialog_SetFolder(pick,item);IShellItem_Release(item);
        }
        if(SUCCEEDED(IFileOpenDialog_Show(pick,w))&&SUCCEEDED(IFileOpenDialog_GetResult(pick,&item))){
            LPWSTR str=NULL;
            if(SUCCEEDED(IShellItem_GetDisplayName(item,SIGDN_FILESYSPATH,&str))){
                if(wcslen(str)<MAX_PATH-1)wcscpy(result,str);
                else report(w,T(201));
                CoTaskMemFree(str);
            }
            IShellItem_Release(item);
        }
        IFileOpenDialog_Release(pick);
    }else report(w,T(202));
    if(SUCCEEDED(init))CoUninitialize();
    return *result!=0;
}
static void browse(HWND w){
    WCHAR result[MAX_PATH];if(alPickFolder(w,result)&&mainWnd==w)SetDlgItemTextW(w,FLD,result);
}


static void zoomTo(int z){
    ui.edit.v[SCALE]=z;
    SetDlgItemInt(mainWnd,OPT+SCALE,z,FALSE);layout(mainWnd,GetDpiForWindow(mainWnd),NULL);
}
static void themeChanged(void){
    *activeRoles(&ui.edit)=(ThemeRoles){0};
    ui.edit.v[PAPER]=ui.edit.v[INK]=ui.edit.v[ACCENT]=16777216;
    styleUI();repaint();
}
static struct {WCHAR title[64];BOOL checked,light;int theme,face;} optionList[UI_OPTIONS];
_Static_assert(ARRAYSIZE(themes)<=ARRAYSIZE(optionList),"Theme list exceeds menu capacity");
static int optionWidth;
static void drawOption(DRAWITEMSTRUCT *d){
    int n=(int)d->itemID-1;if(n<0||n>=(int)ARRAYSIZE(optionList))return;
    RECT r=d->rcItem;HDC dc=d->hDC;int saved=SaveDC(dc);
    SetViewportOrgEx(dc,r.left,r.top,NULL);
    int width=logical(r.right-r.left),height=logical(r.bottom-r.top);
    BOOL active=(d->itemState&ODS_SELECTED)!=0;
    drawRect(dc,0,0,width+1,height+1,ui.fill);
    if(active)box(dc,1,1,width-2,height-2,radiusFor(height),ui.hi,ui.hi);
    int x=12;int theme=optionList[n].theme;
    if(optionList[n].face==-2)x=packOptionPreview(dc,n,height);
    else if(optionList[n].face==-1&&optionList[0].face==-2){
        if(packBlit(dc,11,-1,u(12),u((height-16)/2),u(16),ui.fg,255))x=36;
    }
    if(optionList[n].face==IMPORT_FACE){
        drawRect(dc,9,0,width-18,1,ui.line);
        textAt(dc,10,0,18,height,L"+",ui.body,ui.fg,DT_CENTER);x=34;
    }
    if(theme>=0){
        const COLORREF *palette=themes[theme].c[optionList[n].light?1:0];
        themeSample(dc,7,height,palette[0],palette[1],palette[2]);
        x=38;
    }
    int face=optionList[n].face;
    BOOL ready=face>=0&&(!isLocalFace(face)||localFaces[face-FIRST_USER_FACE].resource);
    HFONT sample=ready?uiFont(13,FW_NORMAL,appFaces[face]):NULL;
    textAt(dc,x,0,width-x-(sample?88:30),height,optionList[n].title,sample?sample:ui.label,ui.fg,0);
    if(sample)textAt(dc,width-84,0,54,height,currentLanguage==0?L"Аа 123":currentLanguage==5?L"文字 12":L"Aa 123",sample,ui.dim,DT_CENTER);
    if(sample){int index=optionList[n].face;if(index==18||index==24||index==22)drawRect(dc,10,0,width-20,1,ui.line);DeleteObject(sample);}
    if(optionList[n].checked&&!packDraw(dc,L"common/check",u(width-23),u((height-14)/2),u(14),ui.fg))textAt(dc,width-28,0,24,height,L"\xE73E",ui.symbol,ui.fg,DT_CENTER);
    RestoreDC(dc,saved);
}
#include "sheet.h"
// Reuse the owner's DPI-aware, keyboard-navigable option sheet.
static int settingMenu(int id,LPCWSTR const *titles,int count,int current){
    HWND button=GetDlgItem(mainWnd,id);
    if(!button||count<1||count>UI_OPTIONS)return -1;
    HMENU menu=CreatePopupMenu();if(!menu)return -1;
    RECT r;GetWindowRect(button,&r);
    optionWidth=max(180,logical(r.right-r.left));
    for(int i=0;i<count;i++){
        StringCchCopyW(optionList[i].title,64,titles[i]);
        optionList[i].face=optionList[i].theme=-1;optionList[i].checked=i==current;
        MENUITEMINFOW e={.cbSize=sizeof(e),.fMask=MIIM_STRING|MIIM_ID|MIIM_FTYPE|MIIM_DATA,
            .fType=MFT_OWNERDRAW,.wID=(UINT)i+1,.dwItemData=(ULONG_PTR)i+1,.dwTypeData=optionList[i].title};
        InsertMenuItemW(menu,(UINT)-1,TRUE,&e);
    }
    int pick=(int)trackSheet(menu,SHEET_OPT,button,mainWnd,(POINT){r.right,r.bottom})-1;
    DestroyMenu(menu);return mainWnd&&pick>=0&&pick<count?pick:-1;
}
static int chooseLocalFont(HWND w){
    WCHAR file[MAX_PATH]={0};
    OPENFILENAMEW o={0};o.lStructSize=sizeof(o);o.hwndOwner=w;
    o.lpstrFilter=L"TrueType / OpenType (*.ttf, *.otf)\0*.ttf;*.otf\0\0";
    o.lpstrTitle=ST(33);o.lpstrFile=file;o.nMaxFile=ARRAYSIZE(file);
    o.Flags=OFN_PATHMUSTEXIST|OFN_FILEMUSTEXIST|OFN_EXPLORER|OFN_HIDEREADONLY|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    if(!GetOpenFileNameW(&o)||!w||w!=mainWnd||ui.tab!=LOOK_FONTS)return -1;
    int face=importLocalFace(file);
    if(face<0)report(w,ST(33-face));
    return face;
}
static BOOL pickOption(int id){
    const int scales[]={75,90,100,110,125,150,175,200},times[]={0,3,5,10,20},factors[]={100,125,150,200,250,300,400,600,800},
        heights[]={28,32,36,40,44,48,54},sizes[]={12,14,16,18,20,22,24};
    BOOL fontChoice=id==OPT+FACE_OPT||id==OPT+HEAD_FACE;
    int fonts[ARRAYSIZE(appFaces)+1],nFonts=0;
    if(fontChoice){
        HDC dc=GetDC(mainWnd);
        if(id==OPT+HEAD_FACE)fonts[nFonts++]=-1;
        for(int i=0;i<(int)ARRAYSIZE(uiFaces);i++){
            int face=uiFaces[i];
            if(displayOnly(face)&&id!=OPT+HEAD_FACE)continue;
            if(faceAvailable(dc,face))fonts[nFonts++]=face;
        }
        ReleaseDC(mainWnd,dc);
        scanLocalFaces();
        int first=nFonts;
        for(int j=0;j<localFaceCount;j++){
            int at=nFonts++;
            while(at>first&&lstrcmpiW(appFaces[fonts[at-1]],localFaces[j].family)>0){
                fonts[at]=fonts[at-1];at--;
            }
            fonts[at]=FIRST_USER_FACE+j;
        }
        fonts[nFonts++]=IMPORT_FACE;
    }
    const int *presets=fontChoice?fonts:id==PRESET?scales:id==OPT+WARM_SECONDS?times:NULL;
    int count=id==OPT+LANG_OPT?LANG_COUNT:fontChoice?nFonts:id==PRESET?(int)ARRAYSIZE(scales):presets?(int)ARRAYSIZE(times):3;
    int themeIds[ARRAYSIZE(themes)];
    BOOL light=FALSE;
    if(id==OPT+THEME){
        // Keep menu positions independent of the persisted theme IDs.
        light=lightMode(&ui.edit);count=0;
        BOOL found=FALSE;
        for(int i=0;i<THEME_COUNT;i++){
            int family=themeAt(i,light);
            if(family==ui.edit.v[THEME])found=TRUE;
            themeIds[count++]=family;
        }
        if(!found)themeIds[count++]=ui.edit.v[THEME];
        _Static_assert(THEME_COUNT+1<=ARRAYSIZE(themes),"Reserve a slot for a legacy theme");
    }
    if(id==OUT_PRESET){presets=factors;count=ARRAYSIZE(factors);}
    if(id==OPT+HEAD_HEIGHT){presets=heights;count=ARRAYSIZE(heights);}
    if(id==OPT+HEAD_SIZE){presets=sizes;count=ARRAYSIZE(sizes);}
    if(id==OPT+EXPORT_FILTER||id==OPT+FRAME_BUTTONS)count=4;
    if(id==OPT+FRAME_RATIO)count=5;
    int afterValues[29];
    if(afterOption(id)){
        count=id==AFTER_DOUBLE?5:id==AFTER_CLEAR?6:id==AFTER_CORNER?4:id==AFTER_WIDTH?11:29;
        for(int i=0;i<count;i++)afterValues[i]=id==AFTER_CLEAR?syClipboardInterval(i-1):
            (id==AFTER_DOUBLE||id==AFTER_CORNER)?i:id==AFTER_WIDTH?280+i*20:i+2;
        presets=afterValues;
    }
    if(!count||count>(int)ARRAYSIZE(optionList)){releaseUnusedFonts(cfg.v[FACE_OPT],cfg.v[HEAD_FACE]);return FALSE;}
    HMENU menu=CreatePopupMenu();if(!menu){releaseUnusedFonts(cfg.v[FACE_OPT],cfg.v[HEAD_FACE]);return FALSE;}
    int current=afterOption(id)?afterValue(&ui.edit.after,id):id==OPT+THEME?themeFor(&ui.edit):ui.edit.v[id==OUT_PRESET?EXPORT_SCALE:id==PRESET?SCALE:id-OPT];
    optionWidth=id==AFTER_DOUBLE?240:id==AFTER_CORNER?186:(id==OPT+THEME||id==OPT+LANG_OPT||fontChoice)?235:presets?104:248;
    MENUINFO mi={0};mi.cbSize=sizeof(mi);mi.fMask=MIM_BACKGROUND;mi.hbrBack=ui.field;
    SetMenuInfo(menu,&mi);
    for(int i=0;i<count;i++){
        int value=id==OPT+THEME?themeIds[i]:presets?presets[i]:i;
        WCHAR str[64];if(presets&&!fontChoice)StringCchPrintfW(str,18,id==PRESET?L"%d%%":T(199),presets[i]);
        LPCWSTR title=id==OPT+LANG_OPT?nativeNames[i]:fontChoice?fontLabel(fonts[i],str):id==OPT+THEME?visibleThemeName(value,light):presets?str:L"";
        if(afterOption(id))title=afterTitle(id,value,str);
        if(isExtraOption(id))title=customText(id,presets?presets[i]:i,str);
        if(id==OPT+WARM_SECONDS&&!presets[i])title=T(226);
        StringCchCopyW(optionList[i].title,64,title);
        optionList[i].face=fontChoice?fonts[i]:-1;
        optionList[i].theme=id==OPT+THEME?value:-1;optionList[i].light=light;optionList[i].checked=value==current&&(id!=OPT+THEME||!customPalette());
        MENUITEMINFOW entry={0};entry.cbSize=sizeof(entry);
        entry.fMask=MIIM_STRING|MIIM_ID|MIIM_FTYPE|MIIM_DATA;entry.fType=MFT_OWNERDRAW;
        entry.wID=i+1;entry.dwItemData=(ULONG_PTR)(i+1);entry.dwTypeData=optionList[i].title;
        InsertMenuItemW(menu,(UINT)-1,TRUE,&entry);
    }
    RECT r;GetWindowRect(GetDlgItem(mainWnd,id),&r);
    int pick=(int)trackSheet(menu,SHEET_OPT,GetDlgItem(mainWnd,id),mainWnd,(POINT){r.right,r.bottom})-1;
    DestroyMenu(menu);
    if(fontChoice&&(!mainWnd||pick<0||pick>=count))releaseUnusedFonts(cfg.v[FACE_OPT],cfg.v[HEAD_FACE]);
    if(!mainWnd||pick<0||pick>=count)return FALSE;
    if(fontChoice){
        int chosen=fonts[pick];
        if(chosen==IMPORT_FACE){
            releaseUnusedFonts(cfg.v[FACE_OPT],cfg.v[HEAD_FACE]);
            chosen=chooseLocalFont(mainWnd);
            if(chosen<0)return FALSE;
        }
        if(isLocalFace(chosen)&&!activateLocalFace(chosen)){
            releaseUnusedFonts(cfg.v[FACE_OPT],cfg.v[HEAD_FACE]);
            report(mainWnd,ST(38));return FALSE;
        }
        fonts[pick]=chosen;
    }
    if(id==OPT+THEME){
        // A system theme change may have invalidated the open menu.
        if(light!=lightMode(&ui.edit)||(themeIds[pick]==themeFor(&ui.edit)&&!customPalette()))return FALSE;
        ui.edit.v[THEME]=themeIds[pick];themeChanged();
    }else if(afterOption(id)){
        setAfterValue(&ui.edit.after,id,presets[pick]);repaint();
    }else if(id==PRESET)zoomTo(presets[pick]);
    else if(id==OUT_PRESET){SetDlgItemInt(mainWnd,OPT+EXPORT_SCALE,presets[pick],FALSE);}
    else if(id==OPT+HEAD_SIZE||id==OPT+HEAD_HEIGHT){
        ui.edit.v[id-OPT]=presets[pick];moveItems();
    }
    else {
        ui.edit.v[id-OPT]=presets?presets[pick]:pick;
        styleUI();repaint();
    }
    return TRUE;
}
#include "color_dialog.h"
static void action(HWND w,int id);
#include "HdrUI.h"
#include "VideoUI.h"
#include "FileUI.h"
#include "GeneralUI.h"
#include "AboutUI.h"
#include "SearchUI.h"
#include "DefaultsUI.h"
static BOOL commitSettings(HWND w,Settings next);
static BOOL applyPrefs(HWND w){
    Settings next=ui.edit;
    if(displayOnly(next.v[FACE_OPT])||!offeredFace(next.v[FACE_OPT],next.v[LANG_OPT]))next.v[FACE_OPT]=0;
    if(!offeredFace(next.v[HEAD_FACE],next.v[LANG_OPT]))next.v[HEAD_FACE]=-1;
    syncPaletteSide(&next);
    GetDlgItemTextW(w,FLD,next.folder,MAX_PATH);
    if(!((next.folder[0]&&next.folder[1]==L':'&&next.folder[2]==L'\\')||PathIsUNCW(next.folder))||
       wcspbrk(next.folder,L"\"<>|?*\r\n")||fileExists(next.folder)){
        changePage(5);report(w,T(203));return FALSE;
    }
    for(int idx=QUALITY;idx<=SCALE+1;idx++){
        int i=idx>SCALE?EXPORT_SCALE:idx;
        BOOL ok=FALSE;int v=(int)GetDlgItemInt(w,OPT+i,&ok,FALSE);
        if(!ok||v<meta[i].min||v>meta[i].max){
            // Discard unfinished edits after switching to a mode that hides them.
            if(!(GetWindowLongPtrW(GetDlgItem(w,OPT+i),GWL_STYLE)&WS_VISIBLE)){
                SetDlgItemInt(w,OPT+i,next.v[i],FALSE);
                continue;
            }
            WCHAR msg[128];StringCchPrintfW(msg,128,T(204),meta[i].min,meta[i].max);
            changePage(i==SCALE?LOOK_SHAPE:i==TOOLBAR?1:6);report(w,msg);SetFocus(GetDlgItem(w,OPT+i));return FALSE;
        }
        next.v[i]=v;
    }
    if(!next.v[SAVE]&&!next.v[COPY]){
        changePage(3);report(w,T(205));return FALSE;
    }
    return commitSettings(w,next);
}
static BOOL commitSettings(HWND w,Settings next){
    BOOL resized=cfg.v[SCALE]!=next.v[SCALE];
    if(!storePrefs(&next)){
        report(w,T(206));return FALSE;
    }
    BOOL languageChanged=next.v[LANG_OPT]!=cfg.v[LANG_OPT],fontChanged=next.v[FACE_OPT]!=cfg.v[FACE_OPT]||next.v[HEAD_FACE]!=cfg.v[HEAD_FACE];
    BOOL newTimeout=next.v[WARM_SECONDS]!=cfg.v[WARM_SECONDS]||next.v[QUICK]!=cfg.v[QUICK];
    BOOL recStyleChanged=memcmp(&cfg.theme,&next.theme,sizeof(next.theme))||cfg.fillOnly!=next.fillOnly||cfg.raised!=next.raised||resized||fontChanged||languageChanged||cfg.v[THEME]!=next.v[THEME]||
        cfg.v[MODE]!=next.v[MODE]||cfg.v[STYLE]!=next.v[STYLE]||cfg.v[RADIUS]!=next.v[RADIUS]||cfg.v[PIXEL_STEP]!=next.v[PIXEL_STEP]||
        cfg.v[PAPER]!=next.v[PAPER]||cfg.v[INK]!=next.v[INK]||cfg.v[ACCENT]!=next.v[ACCENT]||
        cfg.v[COMPACT]!=next.v[COMPACT]||cfg.v[TOOLBAR_LINKED]!=next.v[TOOLBAR_LINKED]||
        cfg.v[TOOLBAR]!=next.v[TOOLBAR];
    cfg=ui.edit=next;alScheduleExpiry();ui.modified=FALSE;ui.saved=TRUE;
    syncAfterActions();
    if(!cfg.v[KEEP_WARM]||newTimeout||languageChanged||fontChanged)quitIdle();
    if(languageChanged){
        currentLanguage=cfg.v[LANG_OPT];afterLabels();generalEnter();videoEnter();
        SetDlgItemTextW(w,OPEN_PALETTE,commandWord(CW_TIP));workspaceRefreshNames();
        SetDlgItemTextW(w,FORMAT_PICK,formWord(FR_PICKER));
        SetDlgItemTextW(w,REGION_ADVANCED,workspaceWord(WS_FINE));
        SetDlgItemTextW(w,KEY_HELP,commandWord(CW_KEYS));
        SetDlgItemTextW(w,EMPTY_SHOT,commandWord(CW_CAPTURE));SetDlgItemTextW(w,EMPTY_SETTINGS,shortcutWord(KH_GALLERY));
        for(int id=BAR_OPEN;id<BAR_END;id++)SetDlgItemTextW(w,id,barCaption(id));
        SetDlgItemTextW(w,LOOK_BEFORE,appearanceWord(LOOK_HOLD));
        SetDlgItemTextW(w,OPEN_THEMES,appearanceWord(LOOK_GALLERY));
        SetDlgItemTextW(w,FILL_SELECTION,surfaceWord(5));
        for(int i=0;i<3;i++)SetDlgItemTextW(w,FLAT_BUTTON+i,surfaceWord(i));
        SetDlgItemTextW(w,SHAPE,shapeLabel(SHAPE_CUSTOM));
        SetDlgItemTextW(w,THEME_SHAPE,appearanceWord(LOOK_RESTORE));
        SetDlgItemTextW(w,OPT+FACE_OPT,ST(23));SetDlgItemTextW(w,OPT+HEAD_FACE,ST(24));
        SetDlgItemTextW(w,OPT+ACCENT_TITLES,ST(29));SetDlgItemTextW(w,PSLIDER,ST(30));
        for(int n=0;n<2;n++)SetDlgItemTextW(mainWnd,PAGE+10+n,ST(n));
        SetDlgItemTextW(mainWnd,PAGE+12,ST(26));SetDlgItemTextW(mainWnd,PAGE+13,aboutText(0));
        for(int i=0;i<ui.n;i++){
            Item a=ui.items[i];
            if(a.msg)SetWindowTextW(a.w,T(a.msg));
        }
        if(ui.tips)DestroyWindow(ui.tips);
        ui.tips=NULL;hints();packLabels();endKeyEdit();
        for(int i=0;i<9;i++){WCHAR name[20];SetDlgItemTextW(w,CAPSTYLE+i,customText(OPT+CAPTION_OPT,i,name));}
        setVersionTip();
        if(registered&&!testing)Shell_NotifyIconW(NIM_MODIFY,&tray);
    }
    syncKeys();
    if(recStyleChanged){refreshRecordStyle();refreshCards();refreshFeedback();}
    if(resized)layout(w,GetDpiForWindow(w),NULL);
    else if(fontChanged){
        // A new typeface should not resize or reposition the window.
        replaceFonts();moveItems();
    }else repaint();
    releaseUnusedFonts(cfg.v[FACE_OPT],cfg.v[HEAD_FACE]);
    return TRUE;
}
// Keep the native editor's existing guide preference and roll it back if
// the atomic settings.ini replacement fails. Personal profile slots stay intact.
static void scenarioApply(HWND w,int choice){
    if(choice<0||choice>2||!w||!saveChanged())return;
    Settings next=ui.edit;
    if(choice<2&&!next.v[SAVE]&&!testing&&MessageBoxW(w,scenarioWord(SC_WRITES),
        scenarioWord(SC_CHAT+choice),MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
    if(w!=mainWnd)return;
    scenarioSettings(&next,choice);
    BOOL guideChange=choice==1&&!smartGuides();
    if(guideChange&&!writeGuides(TRUE)){report(w,T(206));return;}
    if(!commitSettings(w,next)){
        if(guideChange&&!writeGuides(FALSE))report(w,scenarioWord(SC_GUIDES));
        return;
    }
    guidePreview=smartGuides();moveItems();
    BOOL overridden=choice==2&&!videoPointer(&next.video,next.v[CURSOR]);
    feedback(scenarioWord(SC_CHAT+choice),overridden?scenarioWord(SC_POINTER):noticeWord(NT_APPLIED),
             choice==2?10:choice==1?1:3,overridden);
}
static BOOL saveChanged(void){
    if(!mainWnd||!ui.ready||!ui.modified||ui.committing)return TRUE;
    ui.committing=TRUE;
    BOOL ok=applyPrefs(mainWnd);
    ui.committing=FALSE;
    return ok;
}
static void requestSave(void){
    ui.modified=TRUE;ui.saved=FALSE;
    saveChanged();
}
static void useProfile(HWND w,int index,BOOL store){
    if(index<0||index>2||!saveChanged())return;
    if(store){
        if(!testing&&MessageBoxW(w,T(258),T(254),MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
        capturePreset(&ui.edit.preset[index],&ui.edit);profileNames();
    }else{
        if(!restorePreset(&ui.edit,index)){report(w,T(206));return;}
        for(int i=QUALITY;i<=THRESHOLD;i++)SetDlgItemInt(w,OPT+i,ui.edit.v[i],FALSE);
        SetDlgItemInt(w,OPT+EXPORT_SCALE,ui.edit.v[EXPORT_SCALE],FALSE);
    }
    profileSlot=index;profileMessage=store?273:272;
    if(!applyPrefs(w)){profileMessage=-1;return;}
    moveItems();
}
static void action(HWND w,int id);
#include "packCommands.h"
#include "RailMenu.h"
#include "SettingsTransfer.h"
static void action(HWND w,int id){
    if(id>=4300&&id<4400){workspaceAction(id);return;}
    if(id==FORMAT_PICK){
        LPCWSTR formats[]={L"HEX",L"RGB",L"HSL"};int pick=settingMenu(id,formats,3,ui.edit.hdr.format);
        if(pick>=0&&pick<=2&&ui.edit.hdr.format!=pick){
            ui.edit.hdr.format=pick;requestSave();repaint();
        }
        return;
    }
    if(id==REGION_ADVANCED){
        if(saveChanged()){regionAdvanced=!regionAdvanced;moveItems();repaint();}return;
    }
    if(id==EMPTY_SHOT){runItem(trayWnd,SY_REGION);return;}
    if(id==EMPTY_SETTINGS){changePage(5);SetFocus(GetDlgItem(w,OPT+HISTORY_ON));return;}
    if(id==OPEN_PALETTE){openCommands(FALSE);return;}
    if(id==BAR_OPEN){changePage(BAR_PAGE);return;}
    if(id>=BAR_GROUP&&id<BAR_END){barChange(id,0);return;}
    if((id==OPT+HDR||(id>=600&&id<650))&&hdrAction(w,id))return;
    if(id>=650&&id<700&&videoAction(w,id))return;
    if(id>=831&&id<=840){defaultsAction(w,id);return;}
    if(id==SMART_GUIDES){
        if(writeGuides(!guidePreview)){guidePreview=!guidePreview;repaint();}else report(w,T(206));return;
    }
    if(isScenario(id)){scenarioApply(w,id-SCENARIO);return;}
    if(id==GENERAL_DETAILS){generalDetails=!generalDetails;moveItems();return;}
    if(id==GENERAL_TRANSFER){transferDetails=!transferDetails;moveItems();return;}
    if(id==GENERAL_IMPORT||id==GENERAL_EXPORT){transferSettings(w,id==GENERAL_EXPORT);return;}
    if(id==GENERAL_TIPS){ui.edit.hideTips=!ui.edit.hideTips;repaint();requestSave();return;}
    if(id>=860&&id<=863){generalAction(w,id);return;}
    if(id>=ABOUT_AUTHOR&&id<=ABOUT_LICENSES){aboutAction(w,id);return;}
    if(id>=800&&id<820){searchAction(w,id);return;}
    if(id>=700&&id<750&&fileAction(w,id))return;
    if(id>=PK_FOLDER&&id<PK_END){packAction(w,id);return;}
    if(formatAction(id))return;
    if(keyAction(id))return;
    if(id==IDCANCEL)return;
    if(id==CLOSEBTN){if(saveChanged())DestroyWindow(w);return;}
    if(id==NAVBACK||id==NAVFORWARD){goHistory(id==NAVBACK?-1:1);return;}
    if(id==SIDEBAR_FOLD){
        if(syWorkspaceLayout(ui.cw,240,0,0).autoCompact){railMenu(GetDlgItem(w,id),id);return;}
        if(!saveChanged())return;
        if(ui.tips)SendMessageW(ui.tips,TTM_POP,0,0);
        ui.edit.v[SIDEBAR_SLIM]=!ui.edit.v[SIDEBAR_SLIM];
        if(!applyPrefs(w))ui.edit.v[SIDEBAR_SLIM]=cfg.v[SIDEBAR_SLIM];
        navTips(FALSE);moveItems();return;
    }
    if(id==MINBTN){ShowWindow(w,SW_MINIMIZE);return;}
    if(id==MAXBTN){ShowWindow(w,IsZoomed(w)?SW_RESTORE:SW_MAXIMIZE);return;}
    if(id==101||id==102){if(saveChanged())changePage(id==101?CAPTURE_PAGE:RECORD_PAGE);return;}
    if((id>=PAGE&&id<=PAGE+7)||id==PAGE+10||id==PAGE+11||id==PAGE+12||id==PAGE+13){changePage(id-PAGE);return;}
    if(id==120||id==121||id==HOME){changePage(id==120?3:id==121?1:0);return;}
    if(id==SAVE_LOOK){if(saveChanged())saveLook(w,&cfg);return;}
    if(id==LOAD_LOOK){
        if(!saveChanged())return;
        Settings next=ui.edit;
        if(!loadLook(w,&next))return;
        ui.edit=next;
        SetDlgItemInt(w,OPT+SCALE,ui.edit.v[SCALE],FALSE);
        SetDlgItemInt(w,OPT+TOOLBAR,ui.edit.v[TOOLBAR],FALSE);
        if(!applyPrefs(w)){
            ui.edit=cfg;
            SetDlgItemInt(w,OPT+SCALE,cfg.v[SCALE],FALSE);
            SetDlgItemInt(w,OPT+TOOLBAR,cfg.v[TOOLBAR],FALSE);
        }
        styleUI();moveItems();return;
    }
    if(id==LENS_ZOOM||id==LENS_GRID||id==AFTER_COMPACT){
        if(id==LENS_ZOOM)ui.edit.lensZoom=loupeStep(ui.edit.lensZoom,1,TRUE);
        else if(id==LENS_GRID)ui.edit.lensGrid=!ui.edit.lensGrid;
        else ui.edit.after.compact=!ui.edit.after.compact;
        repaint();requestSave();return;
    }
    if(id>=REGION_DIM&&id<=SPACE_TEXT){
        if(id==REGION_DIM)ui.edit.dimPercent=(ui.edit.dimPercent+1)%91;
        else if(id==SPACE_TEXT)ui.edit.spaceText=!ui.edit.spaceText;
        else if(id==AUTO_BAR)ui.edit.autoBar=!ui.edit.autoBar;
        else ui.edit.fastPng=!ui.edit.fastPng;
        repaint();requestSave();return;
    }
    if(id==AFTER_SAMPLE){if(saveChanged()&&!sampleCard())report(w,T(68));return;}
    if(id==AFTER_SHOW){ui.edit.after.show=!ui.edit.after.show;moveItems();requestSave();return;}
    if(id==STORAGE_OPEN){if(saveChanged())changePage(STORAGE_PAGE);return;}
    if(id>=STORE_MODE&&id<STORE_LAST){storeAction(id);return;}
    if(id==MEMORY_INFO){memoryInfo(w);return;}
    if(id>=PROFILE_USE&&id<PROFILE_USE+3){useProfile(w,id-PROFILE_USE,FALSE);return;}
    if(id>=PROFILE_STORE&&id<PROFILE_STORE+3){useProfile(w,id-PROFILE_STORE,TRUE);return;}
    if(id==RESET_TITLE){resetHeader();packLabels();moveItems();requestSave();return;}
    if(id==APPLY){applyPrefs(w);return;}
    if(id>=103&&id<=108){runItem(trayWnd,id);return;}
    if(id==ROLE_HEADER){ui.edit.theme.unified=!ui.edit.theme.unified;styleUI();requestSave();return;}
    if(id==ROLE_MODE){
        LPCWSTR options[]={roleWord(RW_TEXT),roleWord(RW_MUTED),roleWord(RW_ACCENT),roleWord(RW_OWN)};
        int pick=settingMenu(id,options,4,activeRoles(&ui.edit)->mode);
        if(pick>=0){
            ThemeRoles *r=activeRoles(&ui.edit);
            if(pick==TINT_CUSTOM&&!r->tint)colorDialog(ROLE_TINT);
            else r->mode=pick;
            styleUI();moveItems();requestSave();
        }
        return;
    }
    if(id==ROLE_SURFACE||id==ROLE_TINT){colorDialog(id);if(mainWnd){moveItems();requestSave();}return;}
    if(id==ROLE_FIX||id==COLOR_RESTORE||id==COLOR_SAVE||colorSlot(id)||eraseSlot(id)){colorAction(w,id);return;}
    if(finishChoice(id)||id==ROUND_WINDOW||id==FILL_SELECTION){
        if(id==ROUND_WINDOW){ui.edit.roundWindow=!ui.edit.roundWindow;windowCorners(w,IsZoomed(w));}
        else if(id==FILL_SELECTION)ui.edit.fillOnly=!ui.edit.fillOnly;
        else ui.edit.raised=id==RAISED_BUTTON;
        repaint();requestSave();return;
    }
    if(id==OPEN_THEMES){changePage(LOOK_THEMES);return;}
    if(themeTile(id)){
        if(ui.tab!=LOOK_THEMES)return;
        int choice=themeAt(id-THEME_TILE,ui.edit.side==1);
        if((choice==ui.edit.v[THEME]&&!customPalette())||lightMode(&ui.edit)!=(ui.edit.side==1))return;
        ui.edit.v[THEME]=choice;themeChanged();
    }
    else if(captionChoice(id)){
        if(ui.edit.v[CAPTION_OPT]==id-CAPSTYLE)return;
        selectCaption(ui.edit.v,id-CAPSTYLE);moveItems();
    }
    else if(id>=MODEBTN&&id<=MODEBTN+2){
        if(ui.edit.v[MODE]==id-MODEBTN)return;
        ui.edit.v[MODE]=id-MODEBTN;styleUI();moveItems();
    }
    else if((id>=OPT&&id<=OPT+KEYS)||id==OPT+CAPTURE_SOUND||id==OPT+ACTION_SOUND||id==OPT+TOOLBAR_LINKED||id==OPT+KEEP_WARM||isExtraToggle(id)){
        int k=id-OPT;
        if((k==COPY||k==SAVE)&&ui.edit.v[k]&&!ui.edit.v[k==COPY?SAVE:COPY]){report(w,T(208));return;}
        ui.edit.v[k]=!ui.edit.v[k];if(k==SHOW_LOGO||k==SHOW_TITLE)packLabels();if(k==COPY||k==MAGNIFIER||k==TOOLBAR_LINKED||k==KEEP_WARM||k==QUICK||isExtraToggle(id))moveItems();else repaint();}
    else if(id==OPT+THEME||id==OPT+WARM_SECONDS||id==OPT+LANG_OPT||(id==OPT+FACE_OPT||id==OPT+HEAD_FACE)||id==PRESET||isExtraOption(id)||afterOption(id)){
        if(!pickOption(id))return;
    }
    else if(id>=ACCENT_FIRST&&id<=ACCENT_AUTO){
        int value=(int)accentValue(id);
        if(ui.edit.v[ACCENT]==value)return;
        ui.edit.v[ACCENT]=value;styleUI();repaint();
    }
    else if(id==OPT+ACCENT||id==OPT+PAPER||id==OPT+INK)colorDialog(id-OPT);
    else if(id==UNZOOM)zoomTo(100);
    else if(shapeChoice(id)||id==THEME_SHAPE){
        int choice=id==THEME_SHAPE?SHAPE_THEME:id-SHAPE;
        ui.edit.v[RADIUS]=shapeValue(choice);
        syncRadiusChoice(&ui.edit,choice==SHAPE_CUSTOM);
        ui.edit.v[STYLE]=0;styleUI();repaint();
    }
    else if(id==RESETLOOK){ui.edit.fillOnly=FALSE;ui.edit.roundWindow=TRUE;ui.edit.raised=FALSE;resetPaletteSide(&ui.edit);ui.edit.theme=(ThemeExtras){0};ui.edit.v[FACE_OPT]=0;ui.edit.v[HEAD_FACE]=-1;ui.edit.v[ACCENT_TITLES]=0;ui.edit.v[PIXEL_STEP]=0;resetHeader();ui.edit.v[RADIUS]=-1;ui.edit.manualRadius=FALSE;ui.edit.savedRadius=-1;ui.edit.v[MODE]=2;ui.edit.v[THEME]=1;ui.edit.v[STYLE]=0;themeChanged();zoomTo(100);}
    else if(id==BROWSE)browse(w);
    else return;
    if(mainWnd){
        if(ui.tab==9)moveItems();
        requestSave();
    }
}
static BOOL navMessage(MSG *msg){
    if(msg->hwnd!=mainWnd&&!IsChild(mainWnd,msg->hwnd))return FALSE;
    if(msg->message==WM_MOUSEWHEEL)return railWheel(msg->wParam,msg->lParam)||alWheel(msg->wParam,msg->lParam)||sliderWheel(msg->wParam,msg->lParam);
    if(msg->message!=WM_KEYDOWN&&msg->message!=WM_SYSKEYDOWN)return FALSE;
    UINT k=(UINT)msg->wParam;BOOL alt=GetKeyState(VK_MENU)<0,ctrl=GetKeyState(VK_CONTROL)<0;
    if(ctrl&&!alt&&GetKeyState(VK_SHIFT)>=0&&(k=='K'||k==VK_OEM_COMMA)){
        if(!(msg->lParam&(1L<<30))){
            if(k=='K')openCommands(FALSE);
            else if(saveChanged())changePage(12);
        }
        return TRUE;
    }
    if(!alt&&!ctrl&&k==VK_F1){
        if(!(msg->lParam&(1L<<30))&&saveChanged()){
            if(ui.tab==4)keyAction(KEY_HELP);else{keyHelp=TRUE;changePage(4);}
            SetFocus(GetDlgItem(mainWnd,KEY_HELP));
        }
        return TRUE;
    }
    if(barDrag.tool){if(k==VK_ESCAPE)stripCancel();return TRUE;}
    int source=GetDlgCtrlID(msg->hwnd);
    if((source==RAD_VALUE||source==PIX_VALUE)&&(k==VK_RETURN||k==VK_ESCAPE)){
        finishShapeNumber(source,k==VK_RETURN,FALSE);return TRUE;
    }
    if(!alt&&!ctrl&&(source==RSLIDER||source==PSLIDER||formatSlider(source))){
        int id=source==RSLIDER?RAD_VALUE:source==PSLIDER?PIX_VALUE:source==FMT_QUALITY?OPT+QUALITY:OPT+COMPRESSION;
        int digit=(k>='0'&&k<='9')?(int)k-'0':(k>=VK_NUMPAD0&&k<=VK_NUMPAD9)?(int)k-VK_NUMPAD0:-1;
        if(digit>=0||k==VK_RETURN){
            HWND field=GetDlgItem(mainWnd,id);SetFocus(field);SendMessageW(field,EM_SETSEL,0,-1);
            if(digit>=0)SendMessageW(field,WM_CHAR,'0'+digit,0);
            return TRUE;
        }
    }
    if(ctrl&&!alt&&k=='B'&&GetKeyState(VK_SHIFT)<0){
        if(!(msg->lParam&(1L<<30)))railMenu(GetDlgItem(mainWnd,SIDEBAR_FOLD),SIDEBAR_FOLD);
        return TRUE;
    }
    if(!ctrl&&!alt&&source>=PAGE&&source<=PAGE+13&&(k==VK_UP||k==VK_DOWN)){
        changePage(railNext(source-PAGE,k==VK_UP?-1:1));return TRUE;
    }
    if(galleryKey(msg,GetDlgCtrlID(msg->hwnd)))return TRUE;
    if(GetDlgCtrlID(msg->hwnd)==COLOR_NAME&&(k==VK_ESCAPE||k==VK_RETURN)){
        if(k==VK_RETURN)colorAction(mainWnd,COLOR_SAVE);else SetDlgItemTextW(mainWnd,COLOR_NAME,L"");
        return TRUE;
    }
    if(nameField(GetDlgCtrlID(msg->hwnd))&&(k==VK_ESCAPE||k==VK_RETURN)){
        if(k==VK_ESCAPE)profileNames();
        SetFocus(railFocus(3));return TRUE;
    }
    if((GetDlgCtrlID(msg->hwnd)==HDR_COMPARE||GetDlgCtrlID(msg->hwnd)==FMT_COMPARE)&&k==VK_RETURN){moveSplit(msg->hwnd,50);return TRUE;}
    if(ctrl&&!alt&&k=='F'){
        if(!saveChanged())return TRUE;
        changePage(11);SetFocus(GetDlgItem(mainWnd,800));SendDlgItemMessageW(mainWnd,800,EM_SETSEL,0,-1);return TRUE;
    }
    if(ui.tab==11&&k==VK_ESCAPE){if(ui.pos>0)goHistory(-1);else changePage(7);return TRUE;}
    if(ctrl&&!alt&&k=='B'&&GetKeyState(VK_SHIFT)>=0){
        if(!(msg->lParam&(1L<<30)))action(mainWnd,SIDEBAR_FOLD);
        return TRUE;
    }
    if(ui.tab==0&&(k==VK_F5||(ctrl&&k=='R'))){changePage(0);return TRUE;}
    if(alt&&(k==VK_UP||k==VK_HOME)){
        if(!(msg->lParam&(1L<<30)))crumbNavigate(k==VK_HOME?11:crumbParentPage(ui.tab));
        return TRUE;
    }
    if(alt&&k=='0'){zoomTo(100);requestSave();return TRUE;}
    if((alt&&(k==VK_LEFT||k==VK_RIGHT))||k==VK_BROWSER_BACK||k==VK_BROWSER_FORWARD){
        goHistory((k==VK_LEFT||k==VK_BROWSER_BACK)?-1:1);return TRUE;
    }
    if(ctrl&&k==VK_TAB){changePage(railNext(ui.tab,GetKeyState(VK_SHIFT)<0?-1:1));return TRUE;}
    if(ctrl&&!alt&&k>='1'&&k<='3'&&GetKeyState(VK_SHIFT)>=0){
        if(!(msg->lParam&(1L<<30))){changePage(3);useProfile(mainWnd,k-'1',FALSE);}return TRUE;}
    if(ctrl&&k=='S'){requestSave();return TRUE;}
    if(k==VK_ESCAPE){
        if(beforeLook.held){compareInput(GetDlgItem(mainWnd,LOOK_BEFORE),WM_CANCELMODE,0);return TRUE;}
        HWND drag=GetCapture();
        if(drag&&(drag==GetDlgItem(mainWnd,RSLIDER)||GetDlgCtrlID(drag)==PSLIDER||GetDlgCtrlID(drag)==HDR_COMPARE||GetDlgCtrlID(drag)==FMT_COMPARE||formatSlider(GetDlgCtrlID(drag)))){
            SendMessageW(drag,WM_CANCELMODE,0,0);return TRUE;
        }
        if(ui.modified){
            int id=GetDlgCtrlID(GetFocus());
            if(id==FLD)SetDlgItemTextW(mainWnd,id,cfg.folder);
            else if((id>=OPT+QUALITY&&id<=OPT+SCALE)||id==OPT+EXPORT_SCALE)SetDlgItemInt(mainWnd,id,cfg.v[id-OPT],FALSE);
            ui.modified=FALSE;repaint();return TRUE;
        }
        // Escape in the main window never dismisses it or changes the active page.
        return TRUE;
    }
    return FALSE;
}
// Paint the invalid area to a temporary surface. Neither background clears
// nor intermediate thumbnail/overlay passes reach the window.
static void alPresent(HWND w,HDC dst,RECT r){
    if(IsRectEmpty(&r))return;
    PaintBuffer buf={0};HDC dc=beginBuffer(&buf,dst,r);
    if(!ui.tab&&al&&r.left>=u(ui.rail)&&r.top>=u(ui.edit.v[HEAD_HEIGHT])){
        SetDCBrushColor(dc,ui.bg);
        FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
        alPaint(dc);
    }else paintMain(w,dc);
    endBuffer(&buf,dst,r);
}
static LRESULT CALLBACK mainProc(HWND w,UINT m,WPARAM a,LPARAM b){
    if(mouseNav(m,a,b))return TRUE;
    if(ui.ready&&ui.tab==BAR_PAGE&&stripMouse(w,m,b))return 0;
    if(!ui.tab&&ui.ready&&al&&((m>=WM_MOUSEFIRST&&m<=WM_RBUTTONUP)||m==WM_MOUSELEAVE||m==WM_CAPTURECHANGED)&&alMouse(m,b))return 0;
    switch(m){
    case AL_READY:alAccept();return 0;
    case WM_ACTIVATE:
        if(LOWORD(a)!=WA_INACTIVE)rememberActive((HWND)b);
        if(LOWORD(a)!=WA_INACTIVE&&ui.ready&&workspacePage(ui.tab)&&!commandsOpen()&&!ui.switching)workspaceUpdate();
        if(LOWORD(a)!=WA_INACTIVE&&ui.ready&&ui.tab==3){storageRefresh();repaint();}break;
    case WM_SHOWWINDOW:
        if(a&&ui.ready&&ui.tab==3)storageRefresh();
        if(ui.ready&&!ui.tab&&!ui.switching){
            if(!a)alSuspend();else if(!al&&!IsIconic(w)){alEnter();moveItems();}
        }break;
    case WM_MOUSEWHEEL:if(railWheel(a,b)||alWheel(a,b)||sliderWheel(a,b))return 0;break;
    case WM_NCCALCSIZE:return 0;
    case WM_SETCURSOR:if((HWND)a==w&&LOWORD(b)==HTCLIENT){
        POINT p;GetCursorPos(&p);ScreenToClient(w,&p);
        if(ui.tab==BAR_PAGE&&(barDrag.tool||stripIndex(barStrip(),logical(p.x),logical(p.y))>=0)){
            SetCursor(LoadCursorW(NULL,barDrag.tool?IDC_SIZEWE:IDC_HAND));return TRUE;
        }
        if(shapeFieldAt(p)){SetCursor(LoadCursorW(NULL,IDC_IBEAM));return TRUE;}
        if((al&&alAt((POINT){logical(p.x),logical(p.y)}).id)||crumbAt(p)){SetCursor(LoadCursorW(NULL,IDC_HAND));return TRUE;}
    }break;
    case WM_MOUSEMOVE:
        crumbHover(w,crumbAt((POINT){GET_X_LPARAM(b),GET_Y_LPARAM(b)}));break;
    case WM_MOUSELEAVE:crumbHover(w,0);break;
    case WM_LBUTTONDOWN:{
        int field=shapeFieldAt((POINT){GET_X_LPARAM(b),GET_Y_LPARAM(b)});
        if(field){
            HWND edit=GetDlgItem(w,field);SetFocus(edit);SendMessageW(edit,EM_SETSEL,0,-1);return 0;
        }
        int target=crumbAt((POINT){GET_X_LPARAM(b),GET_Y_LPARAM(b)});
        if(target){ui.crumb.down=target;SetCapture(w);return 0;}
    }break;
    case WM_CAPTURECHANGED:ui.crumb.down=0;break;
    case WM_LBUTTONUP:if(ui.crumb.down){
        int target=ui.crumb.down;
        BOOL inside=target==crumbAt((POINT){GET_X_LPARAM(b),GET_Y_LPARAM(b)});
        ReleaseCapture();if(inside)crumbNavigate(target);return 0;
    }break;
    case WM_NCHITTEST:if(ui.ready){
        POINT pt={GET_X_LPARAM(b),GET_Y_LPARAM(b)};ScreenToClient(w,&pt);
        int x=logical(pt.x),y=logical(pt.y);
        if(!IsZoomed(w)){
            if(y<4)return x<6?HTTOPLEFT:x>=ui.cw-6?HTTOPRIGHT:HTTOP;
            if(y>=ui.ch-4)return x<6?HTBOTTOMLEFT:x>=ui.cw-6?HTBOTTOMRIGHT:HTBOTTOM;
            if(x<4)return HTLEFT;if(x>=ui.cw-4)return HTRIGHT;
        }
        if(crumbAt(pt))return HTCLIENT;
        if(y<ui.edit.v[HEAD_HEIGHT]){
            HWND over=ChildWindowFromPointEx(w,pt,CWP_SKIPINVISIBLE|CWP_SKIPTRANSPARENT);
            if(over&&over!=w)return HTCLIENT;
            return HTCAPTION;
        }
        return HTCLIENT;
    }break;
    case WM_GETMINMAXINFO:if(ui.unit){
        MINMAXINFO *p=(MINMAXINFO*)b;p->ptMinTrackSize=(POINT){u(700),u(728)};
        MONITORINFO mi={0};mi.cbSize=sizeof(mi);GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&mi);
        p->ptMaxPosition=(POINT){mi.rcWork.left-mi.rcMonitor.left,mi.rcWork.top-mi.rcMonitor.top};
        p->ptMaxSize=(POINT){mi.rcWork.right-mi.rcWork.left,mi.rcWork.bottom-mi.rcWork.top};
        return 0;
    }break;
    case WM_EXITSIZEMOVE:
        if(ui.ready&&!IsIconic(w))repaint();
        return 0;
    case WM_SIZE:
        if(w==mainWnd&&a!=SIZE_MINIMIZED)windowCorners(w,a==SIZE_MAXIMIZED||IsZoomed(w));
        if(ui.ready&&!ui.busy){
        if(a==SIZE_MINIMIZED)alSuspend();
        else{if(!ui.tab&&!al&&!ui.switching&&IsWindowVisible(w))alEnter();moveItems();}
    }return 0;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);
        if(ui.ready){
            alPresent(w,dc,ps.rcPaint);
        }else{
            FillRect(dc,&ps.rcPaint,GetSysColorBrush(COLOR_WINDOW));
        }
        EndPaint(w,&ps);return 0;
    }
    case WM_ERASEBKGND:return 1;
    case WM_CTLCOLORBTN:SetBkColor((HDC)a,ui.bg);return (LRESULT)ui.field;
    case WM_TIMECHANGE:alDayTick(TRUE);return 0;
    case WM_TIMER:
        if(a==AL_DAY_TIMER){alDayTick(FALSE);return 0;}
        if(a==7713){workspacePollThumbs(w);return 0;}
        if(a==7711){workspaceActivity(w);return 0;}if(a==AL_LOOKUP||a==AL_CONVERT){alJobTick((UINT)a);return 0;}if(a==STORE_TIMER){storeFinish();return 0;}if(a==AL_COPY_NOTICE){alClearCopy();alRedraw();return 0;}if(a==CONTROL_TIMER){controlFrame();return 0;}if(fileTimer(w,a))return 0;if(a==SLIDE){
        int ms=(int)min(130ull,GetTickCount64()-ui.started);
        int before=ui.marker;
        ui.marker=ui.to+MulDiv(ui.from-ui.to,(130-ms)*(130-ms),130*130);
        if(ms==130)KillTimer(w,SLIDE);
        RECT rr={u(2),u(min(before,ui.marker)+5),u(11)+1,u(max(before,ui.marker)+29)};
        InvalidateRect(w,&rr,FALSE);return 0;
    }break;
    case REFRESH_PANEL:
        if(ui.ready&&(ui.tab==1||ui.tab==BAR_PAGE)){barEnter(ui.tab);moveItems();}
        return 0;
    case REFRESH_HISTORY:
        if(al&&!ui.tab&&ui.ready&&IsWindowVisible(w)&&!IsIconic(w)){
            GetLocalTime(&al->captured);al->captureQueued=TRUE;alSchedule();
        }
        return 0;
    case WM_APP+136:
        if(ui.ready&&workspacePage(ui.tab))workspaceUpdate();
        else if(ui.ready&&ui.tab==10)repaint();
        return 0;
    case COMMIT_EDIT:if(!commandsOpen())saveChanged();return 0;
    case WM_PRINTCLIENT:if(ui.ready)paintMain(w,(HDC)a);return 0;
    case WM_MEASUREITEM:{
        MEASUREITEMSTRUCT *ms=(MEASUREITEMSTRUCT*)b;
        if(ms->CtlType==ODT_MENU){ms->itemHeight=u(32);ms->itemWidth=u(optionWidth);return TRUE;}break;
    }
    case WM_DRAWITEM:
        if(ui.ready&&((DRAWITEMSTRUCT*)b)->CtlType==ODT_MENU){drawOption((DRAWITEMSTRUCT*)b);return TRUE;}
        if(ui.ready&&((DRAWITEMSTRUCT*)b)->CtlType==ODT_BUTTON){drawButton((DRAWITEMSTRUCT*)b);return TRUE;}break;
    case WM_CTLCOLORSTATIC:if(GetDlgCtrlID((HWND)b)!=STORE_USER)break;
    case WM_CTLCOLOREDIT:SetTextColor((HDC)a,ui.fg);SetBkColor((HDC)a,ui.fill);return (LRESULT)ui.field;
    case WM_COMMAND:
        if(HIWORD(a)==EN_KILLFOCUS&&commandsOpen())return 0;
        if(LOWORD(a)==AL_FIND||LOWORD(a)==AL_NAME){
            if(al&&LOWORD(a)==AL_FIND&&HIWORD(a)==EN_CHANGE){
                alReadQuery();alReset();
            }
            if(HIWORD(a)==EN_SETFOCUS||HIWORD(a)==EN_KILLFOCUS){
                InvalidateRect((HWND)b,NULL,TRUE);
                if(al&&HIWORD(a)==EN_SETFOCUS)al->calendar=0;
                alRedraw();
            }
            return 0;
        }
        if(LOWORD(a)==RAD_VALUE||LOWORD(a)==PIX_VALUE){
            int id=LOWORD(a);
            if(HIWORD(a)==EN_SETFOCUS||HIWORD(a)==EN_KILLFOCUS){
                int top=id==RAD_VALUE?485:537;
                RECT rect={u(ui.right-78),u(top),u(ui.right),u(top+33)};
                InvalidateRect(w,&rect,FALSE);
            }
            if(HIWORD(a)==EN_CHANGE&&GetFocus()==(HWND)b&&!ui.busy&&!syncingShape)shapeDraft=id;
            if(HIWORD(a)==EN_KILLFOCUS&&shapeDraft==id&&ui.ready&&!ui.busy)finishShapeNumber(id,TRUE,TRUE);
            return 0;
        }
        if(LOWORD(a)>=STORE_ADDR&&LOWORD(a)<=STORE_PASS){if(HIWORD(a)==EN_CHANGE)storeEdit(LOWORD(a));return 0;}
        if(LOWORD(a)==COLOR_NAME)return 0;
        if(nameField(LOWORD(a))){
            if(HIWORD(a)==EN_KILLFOCUS&&ui.ready&&!ui.busy&&!ui.committing){
                int i=LOWORD(a)-NAME_FIELD;WCHAR name[25],old[50];GetDlgItemTextW(w,LOWORD(a),name,25);
                cleanProfileName(name);
                CapturePreset *p=&ui.edit.preset[i];
                if(p->custom)StringCchPrintfW(old,50,L"%s %d",T(259),i+1);
                else StringCchCopyW(old,50,T(260+i));
                if(!lstrcmpW(name,old))name[0]=0;
                if(lstrcmpW(name,p->name)){StringCchCopyW(p->name,25,name);requestSave();}
                profileNames();
            }
            return 0;
        }
        if(LOWORD(a)==800){if(HIWORD(a)==EN_CHANGE&&ui.ready&&!ui.busy)searchChanged();return 0;}
        if(HIWORD(a)==EN_CHANGE&&ui.ready&&!ui.busy){
            ui.modified=TRUE;ui.saved=FALSE;formatEditChanged(LOWORD(a));
            if(ui.tab==6&&(LOWORD(a)==OPT+QUALITY||LOWORD(a)==OPT+COMPRESSION))sampleQueue();
            else InvalidateRect(w,NULL,FALSE);
        }
        if(HIWORD(a)==EN_KILLFOCUS&&ui.ready&&ui.modified&&!ui.busy&&!ui.committing){
            int focus=GetDlgCtrlID(GetFocus());
            if(ui.tab!=6||GetKeyState(VK_LBUTTON)>=0||(formatChoice(focus)<0&&focus!=FMT_DETAIL))
                PostMessageW(w,COMMIT_EDIT,0,0);
        }
        if(HIWORD(a)==BN_CLICKED&&ui.ready)action(w,LOWORD(a));
        return 0;
    case WM_DPICHANGED:dismissCommands(FALSE);if(ui.ready)layout(w,HIWORD(a),(RECT*)b);return 0;
    case WM_THEMECHANGED:case WM_SETTINGCHANGE:
        if(ui.ready&&(!ui.edit.v[MODE]||m==WM_THEMECHANGED||a==SPI_SETHIGHCONTRAST)){
            dismissCommands(FALSE);
            // Refresh the current side without generating a settings write.
            if(!cfg.v[MODE])syncPaletteSide(&cfg);
            styleUI();moveItems();
        }
        break;
    case WM_CLOSE:if(saveChanged())DestroyWindow(w);return 0;
    case WM_NCDESTROY:
        KillTimer(w,7711);dismissCommands(FALSE);storeEnd();ZeroMemory(&storage,sizeof(storage));
        pageLeave(ui.tab);
        workspaceLeave();forgetLook();clearMotion();endKeyEdit();shapeDraft=0;resetSettingsSliders();KillTimer(w,SLIDE);alClose();ZeroMemory(&alResume,sizeof(alResume));deleteFonts();DeleteObject(ui.field);
        if(ui.brandMark)DestroyIcon(ui.brandMark);
        releaseUnusedFonts(cfg.v[FACE_OPT],cfg.v[HEAD_FACE]);dropTiles();ZeroMemory(&ui,sizeof(ui));mainWnd=NULL;break;
    }
    return DefWindowProcW(w,m,a,b);
}
static void showNative(int page){
    if(!testing)rememberActive(GetForegroundWindow());
    if(!page&&recordActive())page=RECORD_PAGE;
    if(!mainWnd){
        POINT pt;GetCursorPos(&pt);MONITORINFO mon={0};mon.cbSize=sizeof(mon);
        GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mon);RECT r=mon.rcWork;
        ULONGLONG version=trayBuild(NULL);
        if(version){
            WCHAR number[32];buildLabel(version,number);
            StringCchPrintfW(ui.version,ARRAYSIZE(ui.version),L"v%s",number);
        }
        StringCchPrintfW(ui.windowTitle,ARRAYSIZE(ui.windowTitle),L"%s%s%s",NAME,ui.version[0]?L" ":L"",ui.version);
        mainWnd=CreateWindowExW((testing?WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED:0),MAINCLASS,ui.windowTitle,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
              (r.left+r.right)/2-200,(r.top+r.bottom)/2-150,400,300,NULL,NULL,inst,NULL);
        if(!mainWnd){report(trayWnd,T(209));return;}
        if(testing)SetLayeredWindowAttributes(mainWnd,0,0,LWA_ALPHA);
        ui.tab=page;ui.edit=cfg;controls();railTabOrder();layout(mainWnd,GetDpiForWindow(mainWnd),NULL);hints();
    }
    changePage(page);
    if(!testing){
        ShowWindow(mainWnd,IsIconic(mainWnd)?SW_RESTORE:SW_SHOW);SetForegroundWindow(mainWnd);
        SendMessageW(mainWnd,WM_CHANGEUISTATE,MAKEWPARAM(UIS_SET,UISF_HIDEFOCUS),0);
        SetFocus(railFocus(page));
    }
}

