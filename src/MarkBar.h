#pragma once
// Inline native properties. One geometry table for drawing and hit-testing.
// No child windows or modal loop. The parent owns history and style persistence.
#include "MarkGeometry.h"
#include "../shared/Tools.h"
#include <stdlib.h>
enum {
    MBP_STROKE=1, MBP_FILL, MBP_OUTLINE, MBP_WIDTH, MBP_RADIUS, MBP_DASH,
    MBP_FACE, MBP_SIZE, MBP_BOLD, MBP_SYMBOL, MBP_STRENGTH, MBP_OPACITY,
    MBP_LAST, MBP_SPECTRUM, MBP_PALETTE, MBP_CHANNELS, MBP_SV, MBP_HUE,
    MBP_R, MBP_G, MBP_B, MBP_A, MBP_HEX, MBP_CLEAR, MBP_SAMPLE,
    MBP_SLIDER, MBP_LESS, MBP_MORE, MBP_VALUE, MBP_PREV, MBP_NEXT,
    MBP_PANEL, MBP_ITEM, MBP_LIMIT=MBP_ITEM+42
};
enum {MBP_ROWS=7, MBP_TOOLTIP=6609};
typedef WCHAR MbFace[LF_FACESIZE];
static struct {
    int tool,scale,menu,tab,hover,drag,scroll,focus,total;
    BOOL sampler,pressed;
    RECT box,pop,key[MBP_LIMIT],tip;
    HWND timerWindow;
    WCHAR help[64];
    HFONT body,symbol,bold;
    int digitMid;
    MbFace *faces;
    DWORD *plane;
    double hue,sat,val,cachedHue;
    WCHAR input[LF_FACESIZE];
} mbp;
#include "../shared/MarkPalette.h"
static COLORREF mbSwatch(int index){
    DWORD c=mbColors[index];return RGB(c>>16,c>>8,c);
}
static LPCWSTR mbLabel(int key){
    static LPCWSTR const names[][LANG_COUNT]={
        {L"",L"",L"",L"",L"",L""},
        {L"Цвет",L"Color",L"Farbe",L"Color",L"Couleur",L"颜色"},
        {L"Заливка",L"Fill",L"Füllung",L"Relleno",L"Fond",L"填充"},
        {L"Обводка",L"Outline",L"Kontur",L"Contorno",L"Contour",L"描边"},
        {L"Толщина",L"Width",L"Stärke",L"Grosor",L"Épaisseur",L"线宽"},
        {L"Скругление",L"Radius",L"Radius",L"Radio",L"Rayon",L"圆角"},
        {L"Линия",L"Line",L"Linie",L"Línea",L"Ligne",L"线型"},
        {L"Шрифт",L"Font",L"Schrift",L"Fuente",L"Police",L"字体"},
        {L"Размер",L"Size",L"Größe",L"Tamaño",L"Taille",L"大小"},
        {L"Жирный",L"Bold",L"Fett",L"Negrita",L"Gras",L"粗体"},
        {L"Эмодзи",L"Emoji",L"Emoji",L"Emoji",L"Emoji",L"表情"},
        {L"Эффект",L"Effect",L"Effekt",L"Efecto",L"Effet",L"效果"},
        {L"Непрозрачность",L"Opacity",L"Deckkraft",L"Opacidad",L"Opacité",L"不透明度"},
        {L"Прозрачно",L"Transparent",L"Transparent",L"Transparente",L"Transparent",L"透明"},
        {L"Спектр",L"Spectrum",L"Spektrum",L"Espectro",L"Spectre",L"光谱"},
        {L"Палитра",L"Palette",L"Palette",L"Paleta",L"Palette",L"色板"},
        {L"Каналы",L"Channels",L"Kanäle",L"Canales",L"Canaux",L"通道"}
    };
    return names[key][currentLanguage];
}
static int mbPx(int n){return MulDiv(n,mbp.scale,100);}
static int mbClamp(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
static BOOL mbIsColor(int c){return c>=MBP_STROKE&&c<=MBP_OUTLINE;}
static BOOL mbIsText(void){return mbp.tool>=10&&mbp.tool<=12;}
static BOOL mbIsNumber(int c){
    return c==MBP_WIDTH||c==MBP_RADIUS||c==MBP_SIZE||c==MBP_STRENGTH||c==MBP_OPACITY;
}
static int mbMaximum(int c){
    switch(c){
        case MBP_WIDTH:return 40;
        case MBP_SIZE:return 384;
        case MBP_RADIUS:return 200;
        case MBP_STRENGTH:return 50;
        default:return 255;
    }
}
static int mbMinimum(int c){
    return c==MBP_SIZE?8:c==MBP_STRENGTH?1:c==MBP_WIDTH&&!mbIsText()&&mbp.tool>=7&&mbp.tool<=9?1:0;
}
static int *mbInteger(MarkStyle *s,int c){
    switch(c){
        case MBP_WIDTH:return &s->width;
        case MBP_RADIUS:return &s->radius;
        case MBP_SIZE:return &s->size;
        case MBP_STRENGTH:return &s->amount;
        case MBP_FILL:return &s->fillAlpha;
        case MBP_OUTLINE:return &s->outlineAlpha;
        default:return &s->alpha;
    }
}
static COLORREF *mbColor(MarkStyle *s,int c){
    return c==MBP_FILL?&s->fill:c==MBP_OUTLINE?&s->outline:&s->stroke;
}
static void mbFromRGB(COLORREF c){
    SxlColor hsv={0};cdFromRGB(&hsv,c);
    if(hsv.sat>0)mbp.hue=hsv.hue;
    mbp.sat=hsv.sat;mbp.val=hsv.val;
}
static int CALLBACK mbEnumFace(const LOGFONTW *lf,const TEXTMETRICW *tm,DWORD type,LPARAM unused){
    (void)tm;(void)unused;
    if(!lf->lfFaceName[0]||lf->lfFaceName[0]==L'@'||!(type&TRUETYPE_FONTTYPE))return 1;
    StringCchCopyW(mbp.faces[mbp.total++],LF_FACESIZE,lf->lfFaceName);
    return mbp.total<2048;
}
static int mbFaceOrder(const void *a,const void *b){return lstrcmpiW(a,b);}
static void mbGetFaces(void){
    if(mbp.faces)return;
    mbp.faces=calloc(2048,sizeof(MbFace));
    if(!mbp.faces)return;
    HDC scratch=CreateCompatibleDC(NULL);
    if(scratch){
        LOGFONTW lf={.lfCharSet=DEFAULT_CHARSET};
        EnumFontFamiliesExW(scratch,&lf,mbEnumFace,0,0);DeleteDC(scratch);
    }
    if(!mbp.total)for(int j=0;j<FIRST_USER_FACE;j++)if(*appFaces[j])
        StringCchCopyW(mbp.faces[mbp.total++],LF_FACESIZE,appFaces[j]);
    qsort(mbp.faces,mbp.total,sizeof(MbFace),mbFaceOrder);
    int unique=1;
    for(int j=1;j<mbp.total;j++)if(lstrcmpiW(mbp.faces[j],mbp.faces[unique-1])){
        if(j!=unique)memcpy(mbp.faces[unique],mbp.faces[j],sizeof(MbFace));
        unique++;
    }
    mbp.total=unique;
}
static void mbForgetFonts(void){
    if(mbp.body)DeleteObject(mbp.body);
    if(mbp.bold)DeleteObject(mbp.bold);
    if(mbp.symbol)DeleteObject(mbp.symbol);
    mbp.body=mbp.bold=mbp.symbol=NULL;mbp.digitMid=0;
}
static void mbClearHelp(HWND w){
    if(mbp.timerWindow){KillTimer(mbp.timerWindow,MBP_TOOLTIP);mbp.timerWindow=NULL;}
    barRedraw(w,mbp.tip);SetRectEmpty(&mbp.tip);mbp.help[0]=0;
}
static void markBarReset(void){
    sliderReset(SL_MARK);
    mbClearHelp(NULL);
    mbForgetFonts();free(mbp.faces);free(mbp.plane);
    ZeroMemory(&mbp,sizeof(mbp));
}
static void mbRefresh(HWND w){
    barRedraw(w,mbp.box);barRedraw(w,mbp.pop);
}
// The scale picker and toolbar settings can open while a tool still has
// properties. Reserve both rows even when their horizontal spans differ.
static RECT barStack(void){
    RECT bounds;
    UnionRect(&bounds,&lb.box,&mbp.box);
    return bounds;
}
static RECT tagObstacle(void){
    return lb.visible&&!lb.hidden&&!inProject()&&viewScale()==1?barStack():(RECT){0};
}
static void mbClose(HWND w){
    sliderReset(SL_MARK);
    mbClearHelp(w);mbRefresh(w);
    mbp.menu=mbp.hover=mbp.drag=mbp.focus=0;
    mbp.sampler=FALSE;mbp.input[0]=0;
    SetRectEmpty(&mbp.pop);
    ZeroMemory(&mbp.key[MBP_LAST],sizeof(RECT)*(MBP_LIMIT-MBP_LAST));
}
static void mbPopupSize(int key,int *width,int *height){
    *width=222;*height=98;
    if(mbIsColor(key)){*width=268;*height=292;}
    else if(key==MBP_FACE){*width=238;*height=247;}
    else if(key==MBP_DASH){*width=132;*height=100;}
    else if(key==MBP_SYMBOL){*width=226;*height=mbp.tool==16?86:261;}
}
static void markBarLayout(HWND w,int tool,BOOL systemPointer){
    mbClose(w);mbp.pressed=FALSE;
    barRoomForProperties(w,FALSE);
    SetRectEmpty(&mbp.box);ZeroMemory(mbp.key,sizeof(mbp.key));
    mbp.tool=tool;
    if(!lb.visible||tool<5||tool>22||tool==18)return;
    int ids[12],count=0,wide=10;
    static const int sizes[]={0,44,44,44,61,63,54,113,64,28,48,80,72};
    unsigned props=tool==16&&systemPointer?0:syToolProperties(tool);
    if(props&SY_INK)ids[count++]=MBP_STROKE;
    if(props&SY_OUTLINE)ids[count++]=MBP_OUTLINE;
    if(props&SY_FILL)ids[count++]=MBP_FILL;
    if(props&SY_WIDTH)ids[count++]=MBP_WIDTH;
    if(props&SY_RADIUS)ids[count++]=MBP_RADIUS;
    if(props&SY_DASH)ids[count++]=MBP_DASH;
    if(props&SY_FONT){
        ids[count++]=MBP_FACE;ids[count++]=MBP_SIZE;ids[count++]=MBP_BOLD;
    }
    if(tool==16||props&SY_SYMBOL){ids[count++]=MBP_SYMBOL;ids[count++]=MBP_SIZE;}
    if(props&SY_OPACITY)ids[count++]=MBP_OPACITY;
    if(props&SY_STRENGTH)ids[count++]=MBP_STRENGTH;
    if(!count)return;
    barRoomForProperties(w,TRUE);
    for(int j=0;j<count;j++)wide+=sizes[ids[j]]+3;
    int room=lb.work.right-lb.work.left;
    int ceiling=(lb.work.bottom-lb.work.top-2)*100/332;
    int scale=min(ceiling,min(lb.tipScale,room*100/max(268,wide)));
    if(scale<42)return;
    if(scale!=mbp.scale){mbForgetFonts();mbp.scale=scale;}
    int width=mbPx(wide-3),height=mbPx(36),space=max(1,mbPx(2));
    int x=mbClamp((lb.box.left+lb.box.right-width)/2,lb.work.left,lb.work.right-width);
    int y=lb.box.bottom+space;
    int need=height+mbPx(295);
    if(y+height>lb.work.bottom||(y+need>lb.work.bottom&&lb.box.top-space-need>=lb.work.top))
        y=lb.box.top-space-height;
    if(y<lb.work.top)return;
    mbp.box=(RECT){x,y,x+width,y+height};
    int at=5;
    for(int j=0;j<count;j++){
        int id=ids[j];mbp.key[id]=(RECT){x+mbPx(at),y+mbPx(4),x+mbPx(at+sizes[id]),y+mbPx(32)};
        at+=sizes[id]+3;
    }
    barRedraw(w,mbp.box);
}
static void mbPlace(int key,int x,int y,int width,int height){
    int l=mbp.pop.left,t=mbp.pop.top;
    mbp.key[key]=(RECT){l+mbPx(x),t+mbPx(y),l+mbPx(x+width),t+mbPx(y+height)};
}
static void mbOpen(HWND w,int key,MarkStyle *s){
    mbClose(w);
    mbp.menu=key;
    int width,height;
    mbPopupSize(key,&width,&height);
    if(mbIsColor(key)){
        if(!mbp.tab)mbp.tab=MBP_PALETTE;
        mbFromRGB(*mbColor(s,key));
    }else if(key==MBP_FACE){
        mbGetFaces();mbp.scroll=mbp.focus=0;
        for(int i=0;i<mbp.total;i++)if(!lstrcmpiW(s->font,mbp.faces[i])){mbp.focus=i;break;}
        mbp.scroll=mbClamp(mbp.focus-2,0,max(0,mbp.total-MBP_ROWS));
    }
    RECT anchor=mbp.key[key];
    int x=mbClamp((anchor.left+anchor.right-mbPx(width))/2,lb.work.left,lb.work.right-mbPx(width));
    int y=mbp.box.bottom+mbPx(3);
    if(y+mbPx(height)>lb.work.bottom||mbp.box.bottom<=lb.box.top)
        y=mbp.box.top-mbPx(height+3);
    if(y<lb.work.top){
        // If the toolbar was dragged to the exact middle of a small monitor,
        // place the popup beside the button instead of clipping its footer.
        y=mbClamp(y,lb.work.top,lb.work.bottom-mbPx(height));
        if(y+mbPx(height)>mbp.box.top){
            if(mbp.box.left-mbPx(width+2)>=lb.work.left)x=mbp.box.left-mbPx(width+2);
            else if(mbp.box.right+mbPx(width+2)<=lb.work.right)x=mbp.box.right+mbPx(2);
        }
    }
    mbp.pop=(RECT){x,y,x+mbPx(width),y+mbPx(height)};
    if(mbIsColor(key)){
        for(int i=0;i<3;i++)mbPlace(MBP_SPECTRUM+i,10+i*83,9,81,26);
        if(mbp.tab==MBP_PALETTE)
            for(int i=0;i<42;i++)mbPlace(MBP_ITEM+i,10+i%6*42,45+i/6*22,38,19);
        else if(mbp.tab==MBP_CHANNELS)
            for(int i=0;i<3;i++)mbPlace(MBP_R+i,68,55+48*i,190,22);
        else{mbPlace(MBP_SV,10,45,220,151);mbPlace(MBP_HUE,239,45,19,151);}
        mbPlace(MBP_A,68,207,190,19);
        mbPlace(MBP_HEX,10,240,102,29);mbPlace(MBP_SAMPLE,118,240,30,29);
        mbPlace(MBP_CLEAR,154,240,104,29);
    }else if(key==MBP_FACE){
        mbPlace(MBP_PREV,178,7,25,24);mbPlace(MBP_NEXT,205,7,25,24);
        for(int i=0;i<MBP_ROWS;i++)mbPlace(MBP_ITEM+i,7,36+29*i,224,28);
    }else if(key==MBP_SYMBOL){
        for(int i=0;i<(mbp.tool==16?12:42);i++)mbPlace(MBP_ITEM+i,8+i%6*35,8+i/6*35,34,34);
    }else if(key==MBP_DASH){
        for(int i=0;i<3;i++)mbPlace(MBP_ITEM+i,7,6+i*30,118,28);
    }else{
        mbPlace(MBP_LESS,9,36,28,25);mbPlace(MBP_MORE,185,36,28,25);
        mbPlace(MBP_SLIDER,45,36,132,25);mbPlace(MBP_VALUE,150,7,63,24);
    }
    mbRefresh(w);
}
static int mbHit(POINT p){
    BOOL popup=PtInRect(&mbp.pop,p);
    if(!popup&&!PtInRect(&mbp.box,p))return 0;
    for(int i=popup?MBP_LAST:1;i<(popup?MBP_LIMIT:MBP_LAST);i++)
        if(PtInRect(&mbp.key[i],p))return i;
    return MBP_PANEL;
}
static BOOL markBarHit(POINT p){return mbp.sampler||mbp.drag||mbHit(p)!=0;}
static void mbShowHelp(HWND w){
    int k=mbp.hover;
    if(!k||!mbp.body||mbp.drag||mbp.pressed||mbp.sampler)return;
    LPCWSTR caption=NULL;
    if(k==MBP_STRENGTH&&mbp.tool==22){
        static LPCWSTR const light[LANG_COUNT]={L"Затемнение для всех подсветок",L"Dimming for all spotlights",L"Abdunklung für alle Spotlights",L"Atenuación de todos los focos",L"Assombrissement de tous les projecteurs",L"所有聚光区域的调暗程度"};
        caption=light[currentLanguage];
    }else if(k<MBP_LAST)caption=k==MBP_STRENGTH||(k==MBP_SYMBOL&&mbp.tool==16)?barLabel(mbp.tool):mbLabel(k);
    else if(k==MBP_SAMPLE)caption=T(18);
    else if(k==MBP_HEX)caption=L"#RRGGBBAA   ·   Enter";
    else if(k==MBP_VALUE)caption=L"0–9   ·   Enter";
    if(caption)StringCchCopyW(mbp.help,ARRAYSIZE(mbp.help),caption);
    else if(k>=MBP_ITEM&&mbIsColor(mbp.menu)&&mbp.tab==MBP_PALETTE){
        int index=k-MBP_ITEM;
        if(index==21)StringCchCopyW(mbp.help,ARRAYSIZE(mbp.help),L"Cadet Blue");
        else StringCchPrintfW(mbp.help,ARRAYSIZE(mbp.help),L"#%06X",(unsigned)mbColors[index]);
    }else return;
    HDC dc=CreateCompatibleDC(NULL);if(!dc)return;
    HFONT old=SelectObject(dc,mbp.body);SIZE sz={0};
    GetTextExtentPoint32W(dc,mbp.help,lstrlenW(mbp.help),&sz);SelectObject(dc,old);DeleteDC(dc);
    RECT anchor=mbp.key[k];
    int width=sz.cx+mbPx(26),height=sz.cy+mbPx(14);
    int x=mbClamp((anchor.left+anchor.right-width)/2,lb.work.left,lb.work.right-width);
    int y=anchor.bottom+mbPx(7);
    if(y+height>lb.work.bottom)y=anchor.top-height-mbPx(7);
    mbp.tip=(RECT){x,y,x+width,y+height};barRedraw(w,mbp.tip);
}
static void CALLBACK mbTipReady(HWND w,UINT msg,UINT_PTR id,DWORD tick){
    (void)msg;(void)tick;
    if(!w||mbp.timerWindow!=w)return;
    KillTimer(w,id);mbp.timerWindow=NULL;mbShowHelp(w);
}
#include "MarkBarPaint.h"
#include "MarkBarInput.h"
