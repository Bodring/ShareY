#pragma once
#include "Landscape.h"
// All hardware information is read on entry or explicit refresh. The example
// contains synthetic pixels only and its memory is released on leaving the page.
enum { HC_ON=600,HC_OFF,HC_DISPLAY,HC_REFRESH,HC_RULE,HC_PICK,HC_HEX,HC_RGB,HC_HSL,
       HC_CLEAR,HC_RECENT,HC_END=HC_RECENT+PICKED_COUNT };
enum { H_ON,H_OFF,H_UNKNOWN,H_SDR,H_HDR,H_ADV,H_DEFAULT,H_RULE,H_MULTI,H_AUTO_HINT,H_ON_HINT,H_OFF_HINT,
       H_DEMO,H_BEFORE,H_AFTER,H_FORMAT,H_HISTORY,H_EMPTY,H_CLEAR,H_SAMPLE,H_COPIED,H_LIMIT,H_NO_DEVICE,H_COUNT };
static LPCWSTR hdrT(int id){
    static const LPCWSTR labels[H_COUNT][LANG_COUNT]={
        {L"Вкл",L"On",L"Ein",L"Sí",L"Oui",L"开"},
        {L"Выкл",L"Off",L"Aus",L"No",L"Non",L"关"},
        {L"Статус HDR неизвестен",L"HDR status unknown",L"HDR-Status unbekannt",L"Estado HDR desconocido",L"État HDR inconnu",L"HDR 状态未知"},
        {L"HDR выключен",L"HDR off",L"HDR aus",L"HDR desactivado",L"HDR désactivé",L"HDR 已关闭"},
        {L"HDR включён",L"HDR on",L"HDR ein",L"HDR activado",L"HDR activé",L"HDR 已开启"},
        {L"Расширенный цвет · HDR не определён",L"Advanced color · HDR unknown",L"Erweiterte Farbe · HDR unbekannt",L"Color avanzado · HDR desconocido",L"Couleur avancée · HDR inconnu",L"高级颜色 · HDR 未知"},
        {L"Как для всех",L"Use global setting",L"Wie global",L"Usar ajuste general",L"Réglage global",L"使用全局设置"},
        {L"Для этого дисплея",L"For this display",L"Für diesen Bildschirm",L"Para esta pantalla",L"Pour cet écran",L"此显示器"},
        {L"Для области и окон на нескольких дисплеях действует общий режим.",L"Regions and windows across displays use the global setting.",L"Bereiche und übergreifende Fenster verwenden die globale Einstellung.",L"Las áreas y ventanas entre pantallas usan el ajuste general.",L"Les régions et les fenêtres sur plusieurs écrans utilisent le réglage global.",L"区域截图及跨显示器窗口使用全局设置。"},
        {L"Авто пропускает SDR. Если статус неизвестен, HDR проверит движок захвата.",L"Auto skips SDR. When status is unknown, the capture engine checks for HDR.",L"Auto überspringt SDR. Bei unklarem Status prüft die Aufnahme-Engine auf HDR.",L"Auto omite SDR. En caso de duda, el motor de captura comprueba el HDR.",L"Auto ignore le SDR. En cas de doute, le moteur de capture vérifie le HDR.",L"自动跳过 SDR。状态未知时由截图引擎检查 HDR。"},
        {L"Движок захвата всегда проверяет HDR и корректирует только HDR-изображение.",L"The capture engine always checks for HDR and corrects only HDR output.",L"Die Aufnahme-Engine prüft immer auf HDR und korrigiert nur HDR-Bilder.",L"El motor siempre verifica el HDR y solo corrige las imágenes HDR.",L"Le moteur vérifie toujours le HDR et ne corrige que les images HDR.",L"截图引擎始终检查 HDR，仅校正 HDR 画面。"},
        {L"Коррекция отключена на всех дисплеях. Светлые участки могут потерять детали.",L"Correction is off on all displays. Bright areas may lose detail.",L"Korrektur auf allen Bildschirmen aus. Helle Bereiche können Details verlieren.",L"Corrección desactivada en todas las pantallas. Las luces pueden perder detalle.",L"Correction désactivée sur tous les écrans. Les zones claires peuvent perdre des détails.",L"所有显示器的校正均已关闭。亮部可能丢失细节。"},
        {L"Пример коррекции HDR → SDR",L"HDR → SDR example",L"Beispiel für HDR → SDR",L"Ejemplo de HDR a SDR",L"Exemple de HDR vers SDR",L"HDR → SDR 示例"},
        {L"До",L"Before",L"Vorher",L"Antes",L"Avant",L"之前"},
        {L"После",L"After",L"Nachher",L"Después",L"Après",L"之后"},
        {L"Формат копирования",L"Clipboard format",L"Kopierformat",L"Formato de copia",L"Format de copie",L"复制格式"},
        {L"Последние цвета",L"Recent colors",L"Letzte Farben",L"Colores recientes",L"Couleurs récentes",L"最近使用的颜色"},
        {L"Здесь появятся цвета, выбранные пипеткой до выхода из ShareY.",L"Colors picked during this session will appear here.",L"Hier erscheinen die Farben dieser Sitzung.",L"Aquí se mostrarán los colores de esta sesión.",L"Les couleurs de cette session apparaîtront ici.",L"此处显示本次会话中选取的颜色。"},
        {L"Очистить",L"Clear",L"Leeren",L"Borrar",L"Effacer",L"清空"},
        {L"Выбрать цвет",L"Pick a color",L"Farbe wählen",L"Elegir color",L"Choisir une couleur",L"拾取颜色"},
        {L"Скопировано",L"Copied",L"Kopiert",L"Copiado",L"Copié",L"已复制"},
        {L"Заняты все 12 правил. Сбросить правила дисплеев?",L"All 12 rules are in use. Reset display rules?",L"Alle 12 Regeln belegt. Bildschirmregeln zurücksetzen?",L"Las 12 reglas están en uso. ¿Restablecerlas?",L"Les 12 règles sont utilisées. Les réinitialiser ?",L"已使用 12 条规则。重置显示器规则吗？"},
        {L"Дисплей не определён",L"Unknown display",L"Unbekannter Bildschirm",L"Pantalla desconocida",L"Écran inconnu",L"未知显示器"}
    };
    return labels[id][currentLanguage];
}
typedef struct { ULONGLONG key; WCHAR label[64]; int status; BOOL clone; } HdrMonitor;
static struct { HdrMonitor screens[24];int n,selected,copied;DWORD *scene; } hdrPage;
static HdrMonitor *hdrMonitor(void){return &hdrPage.screens[hdrPage.selected];}
static int hdrMode(void){return ui.edit.v[HDR]?ui.edit.hdr.force:HDR_OFF;}
static BOOL hdrCanAssign(void){
    HdrMonitor *view=hdrMonitor();
    return view->key&&!view->clone&&(hdrPage.n>1||hdrRule(&ui.edit.hdr,view->key)!=HDR_INHERIT);
}
static ULONGLONG hdrDisplayHash(LPCWSTR path){
    if(!*path)return 0;
    ULONGLONG hash=14695981039346656037ULL;
    for(int i=0;i<128&&path[i];i++)hash=(hash^path[i])*1099511628211ULL;
    return hash;
}
static int hdrStatus(DISPLAYCONFIG_PATH_TARGET_INFO target){
    // The newer request has an explicit active color mode (SDR / WCG / HDR).
    // Avoid requiring an SDK whose target minimum is Windows 11.
    struct {DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO color;DWORD active;} v2={0};
    v2.color.header=(DISPLAYCONFIG_DEVICE_INFO_HEADER){(DISPLAYCONFIG_DEVICE_INFO_TYPE)15,sizeof(v2),target.adapterId,target.id};
    if(!DisplayConfigGetDeviceInfo(&v2.color.header))
        return v2.active==2?H_HDR:v2.active<2?H_SDR:H_UNKNOWN;
    DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO v1={0};
    v1.header=(DISPLAYCONFIG_DEVICE_INFO_HEADER){DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO,sizeof(v1),target.adapterId,target.id};
    if(DisplayConfigGetDeviceInfo(&v1.header))return H_UNKNOWN;
    return v1.advancedColorEnabled?H_ADV:H_SDR;
}
static void hdrDetect(void){
    ULONGLONG selected=hdrMonitor()->key;
    ZeroMemory(hdrPage.screens,sizeof(hdrPage.screens));
    hdrPage.selected=hdrPage.n=0;
    hdrMonitor()->status=H_UNKNOWN;
    if(testing)return;
    for(int pass=0;pass<2;pass++){
        UINT32 n=0,m=0;
        if(GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&n,&m)||!n||n>64||!m||m>256)return;
        DISPLAYCONFIG_PATH_INFO *p=calloc(n,sizeof(*p));
        DISPLAYCONFIG_MODE_INFO *modes=calloc(m,sizeof(*modes));
        if(!p||!modes){free(p);free(modes);return;}
        LONG status=QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&n,p,&m,modes,NULL);
        if(!status&&n<=ARRAYSIZE(hdrPage.screens)){
            hdrPage.n=(int)n;
            for(UINT32 i=0;i<n;i++){
                HdrMonitor *view=&hdrPage.screens[i];
                DISPLAYCONFIG_PATH_TARGET_INFO target=p[i].targetInfo;
                DISPLAYCONFIG_TARGET_DEVICE_NAME dev={0};
                dev.header=(DISPLAYCONFIG_DEVICE_INFO_HEADER){DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME,sizeof(dev),target.adapterId,target.id};
                if(!DisplayConfigGetDeviceInfo(&dev.header))view->key=hdrDisplayHash(dev.monitorDevicePath);
                if(view->key&&view->key==selected)hdrPage.selected=(int)i;
                view->status=hdrStatus(target);
                StringCchPrintfW(view->label,64,L"%u  ·  %.52ls",i+1,*dev.monitorFriendlyDeviceName?dev.monitorFriendlyDeviceName:T(158));
                for(UINT32 j=0;j<i;j++)if(p[j].sourceInfo.id==p[i].sourceInfo.id&&
                    !memcmp(&p[i].sourceInfo.adapterId,&p[j].sourceInfo.adapterId,sizeof(LUID)))
                    view->clone=hdrPage.screens[j].clone=TRUE;
            }
        }
        free(p);free(modes);
        if(status!=ERROR_INSUFFICIENT_BUFFER)return;
    }
}
static LPCWSTR hdrChoice(int mode){return mode==HDR_AUTO?T(226):hdrT(mode==HDR_ON?H_ON:mode==HDR_OFF?H_OFF:H_DEFAULT);}
static LPCWSTR hdrLabel(int id,WCHAR value[PICKED_TEXT]){
    static LPCWSTR formats[]={L"HEX",L"RGB",L"HSL"};
    if(id==OPT+HDR)return T(226);
    if(id==HC_ON||id==HC_OFF)return hdrT(id==HC_ON?H_ON:H_OFF);
    if(id==HC_DISPLAY)return hdrPage.n?hdrMonitor()->label:hdrT(H_NO_DEVICE);
    if(id==HC_REFRESH)return T(111);
    if(id==HC_RULE)return hdrChoice(hdrRule(&ui.edit.hdr,hdrMonitor()->key));
    if(id==HC_PICK)return hdrT(H_SAMPLE);
    if(id==HC_CLEAR)return hdrT(H_CLEAR);
    if(id>=HC_HEX&&id<=HC_HSL)return formats[id-HC_HEX];
    if(id>=HC_RECENT&&id-HC_RECENT<recentColorCount){
        pickedString(recentColors[id-HC_RECENT],ui.edit.hdr.format,value);return value;
    }
    return L"";
}
static int hdrTop(void){return (hdrCanAssign()?294:244)+(hdrPage.n>1?22:0);}
static int hdrHeight(void){return max(124,min(228,ui.ch-hdrTop()-266));}
static int pickerOffset(void){return hdrTop()+hdrHeight()-102;}
static LRESULT CALLBACK hdrSwatchProc(HWND w,UINT msg,WPARAM a,LPARAM b,UINT_PTR id,DWORD_PTR ref){
    (void)ref;
    if((msg==WM_MOUSEMOVE&&ui.hover!=GetDlgCtrlID(w))||msg==WM_MOUSELEAVE){
        int y=pickerOffset()+314;
        RECT value={u(ui.left+342),u(y),u(ui.right),u(y+34)};
        InvalidateRect(mainWnd,&value,FALSE);
    }
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,hdrSwatchProc,id);
    return DefSubclassProc(w,msg,a,b);
}
static void hdrControls(void){
    compareControl(2,HDR_COMPARE,ST(19));
    item(2,HC_DISPLAY,T(158),0,0,236,32,-1);item(2,HC_REFRESH,T(111),0,0,110,32,-1);
    item(2,OPT+HDR,T(226),0,0,68,30,-1);
    for(int id=HC_ON;id<HC_END;id++)if(id!=HC_DISPLAY&&id!=HC_REFRESH){
        HWND child=item(2,id,L"",0,0,68,30,-1);
        if(id>=HC_RECENT&&child)SetWindowSubclass(child,hdrSwatchProc,2,0);
    }
}
static void hdrLabels(void){
    WCHAR title[PICKED_TEXT];
    for(int id=HC_ON;id<HC_END;id++)SetDlgItemTextW(mainWnd,id,hdrLabel(id,title));
}
static void hdrEnter(void){
    hdrDetect();hdrLabels();hdrPage.copied=-1;
    if(!hdrPage.scene)hdrPage.scene=landscape();
    SetDlgItemTextW(mainWnd,HDR_COMPARE,ST(19));
}
static void hdrLeave(void){
    free(hdrPage.scene);hdrPage.scene=NULL;hdrPage.copied=-1;
}
static void hdrHistoryChanged(void){
    if(mainWnd&&ui.tab==2){hdrPage.copied=-1;hdrLabels();moveItems();}
}
static BOOL hdrPlace(int id,int *x,int *y,int *width,int *height){
    int r=ui.right,left=ui.left,top=pickerOffset();
    if(id==HDR_COMPARE){*x=left;*y=hdrTop()+36;*width=r-left;*height=hdrHeight();return TRUE;}
    *height=32;
    if(id==HC_DISPLAY){*x=left;*width=236;*y=111;return hdrPage.n>1;}
    if(id==HC_REFRESH){*x=r-116;*width=116;*y=111;return TRUE;}
    if(id==OPT+HDR||id==HC_ON||id==HC_OFF){
        int choice=id==OPT+HDR?0:id==HC_ON?1:2;
        *x=r-218+choice*74;*width=70;*y=162;return TRUE;
    }
    if(id==HC_RULE){*x=r-218;*width=218;*y=212;return hdrCanAssign()&&ui.edit.v[HDR];}
    if(id==HC_PICK){*x=r-190;*width=190;*y=top+173;return TRUE;}
    if(id>=HC_HEX&&id<=HC_HSL){*x=r-218+(id-HC_HEX)*74;*width=70;*y=top+222;return TRUE;}
    if(id==HC_CLEAR){*x=r-105;*width=105;*y=top+275;return recentColorCount>0;}
    if(id>=HC_RECENT&&id<HC_END){
        *width=*height=34;*x=left+(id-HC_RECENT)*42;*y=top+314;
        return id-HC_RECENT<recentColorCount;
    }
    return FALSE;
}

static void hdrPaint(HDC d){
    int l=ui.left,r=ui.right,width=r-l,top=hdrTop(),mode=hdrMode();
    HdrMonitor *view=hdrMonitor();
    if(hdrPage.n<2){
        WCHAR value[PICKED_TEXT];
        textAt(d,l,111,236,32,hdrLabel(HC_DISPLAY,value),ui.body,ui.fg,0);
    }
    int status=view->status?view->status:H_UNKNOWN;
    textAt(d,l+239,111,width-373,32,hdrT(status),ui.body,status==H_HDR?ui.accent:ui.dim,DT_RIGHT);
    divider(d,151);
    row(d,152,52,T(159),NULL,228);
    if(hdrCanAssign()){
        row(d,204,47,hdrT(H_RULE),NULL,230);
        if(!ui.edit.v[HDR])textAt(d,r-220,204,220,47,hdrT(H_OFF),ui.body,ui.dim,DT_RIGHT);
    }
    int note=hdrCanAssign()?257:210;
    textAt(d,l,note,width,21,hdrT(H_AUTO_HINT+mode),ui.small,ui.dim,0);
    if(hdrPage.n>1)textAt(d,l,note+21,width,21,hdrT(H_MULTI),ui.small,ui.dim,0);
    textAt(d,l,top+4,width*53/100,24,hdrT(H_DEMO),ui.heading,ui.fg,0);
    textAt(d,l+width*53/100,top+4,width*47/100,24,ST(19),ui.small,ui.dim,DT_RIGHT);
    top=pickerOffset();
    textAt(d,l,top+143,width,20,ST(20),ui.small,ui.dim,0);
    textAt(d,l,top+173,width-210,32,T(18),ui.heading,ui.fg,0);divider(d,top+211);
    row(d,top+212,53,hdrT(H_FORMAT),NULL,230);
    labelAt(d,l,top+275,width-120,32,hdrT(H_HISTORY),ui.fg,0);
    if(!recentColorCount)textAt(d,l,top+307,width,27,hdrT(H_EMPTY),ui.small,ui.dim,0);
    else{
        int i=ui.hover-HC_RECENT;
        if(i<0||i>=recentColorCount)i=hdrPage.copied;
        if(i>=0&&i<recentColorCount){
            WCHAR color[PICKED_TEXT],message[80];
            pickedString(recentColors[i],ui.edit.hdr.format,color);
            StringCchPrintfW(message,80,L"%s  %s",i==hdrPage.copied?hdrT(H_COPIED):L"",color);
            textAt(d,l+342,top+314,width-342,34,message,ui.body,ui.fg,DT_RIGHT);
        }
    }
}
static BOOL hdrDraw(HDC dc,int id,int w,int h,BOOL hover){
    if(id==HDR_COMPARE){
        compareDraw(dc,id,w,h,hdrPage.scene,hdrPage.scene?hdrPage.scene+HC_WIDTH*HC_HEIGHT:NULL,HC_WIDTH,HC_HEIGHT);return TRUE;
    }
    if(id!=OPT+HDR&&(id<HC_ON||id>=HC_END))return FALSE;
    if(id>=HC_RECENT){
        if(id-HC_RECENT<recentColorCount){
            COLORREF c=recentColors[id-HC_RECENT];
            buttonBox(dc,0,0,w,h,radiusFor(h),c,hover?ui.accent:mix(c,ui.fg,22),FALSE);
            if(id-HC_RECENT==hdrPage.copied){
                int light=GetRValue(c)*3+GetGValue(c)*6+GetBValue(c);
                textAt(dc,0,0,w,h,L"\xE73E",ui.symbol,light>=1400?RGB(0,0,0):RGB(255,255,255),DT_CENTER);
            }
        }
        return TRUE;
    }
    BOOL combo=id==HC_DISPLAY||id==HC_RULE;
    BOOL selected=id==OPT+HDR?hdrMode()==HDR_AUTO:id==HC_ON?hdrMode()==HDR_ON:
        id==HC_OFF?hdrMode()==HDR_OFF:id>=HC_HEX&&id<=HC_HSL&&ui.edit.hdr.format==id-HC_HEX;
    COLORREF fill=selected?mix(ui.fill,ui.accent,17):hover?ui.hi:ui.fill;
    buttonBox(dc,0,0,w,h,radiusFor(h),fill,selected?mix(ui.fill,ui.accent,72):ui.edge,selected);
    WCHAR value[PICKED_TEXT];
    LPCWSTR label=hdrLabel(id,value);
    if(combo){
        textAt(dc,12,0,w-41,h,label,ui.body,ui.fg,0);
        textAt(dc,w-28,0,22,h,menuAnchor==GetDlgItem(mainWnd,id)?L"\xE70E":L"\xE70D",ui.symbol,ui.dim,DT_CENTER);
    }else if(id==HC_PICK||id==HC_REFRESH){
        if(id==HC_PICK){if(!packDraw(dc,L"sharey/eyedropper",u(13),u((h-16)/2),u(16),ui.fg))glyph(dc,6,13,(h-16)/2);}
        else textAt(dc,8,0,20,h,L"\xE72C",ui.symbol,ui.dim,DT_CENTER);
        textAt(dc,29,0,w-34,h,label,ui.body,ui.fg,DT_CENTER);
    }else textAt(dc,0,0,w,h,label,ui.body,ui.fg,DT_CENTER);
    return TRUE;
}
static int hdrChoose(HWND w,int id){
    HMENU menu=CreatePopupMenu();if(!menu)return -1;
    BOOL display=id==HC_DISPLAY;
    int count=display?hdrPage.n:4,selected=display?hdrPage.selected:hdrRule(&ui.edit.hdr,hdrMonitor()->key);
    optionWidth=display?280:218;
    for(int i=0;i<count;i++){
        LPCWSTR label=display?hdrPage.screens[i].label:hdrChoice((i+3)%4);
        StringCchCopyW(optionList[i].title,64,label);
        optionList[i].theme=optionList[i].face=-1;
        optionList[i].checked=(display?i:(i+3)%4)==selected;
        AppendMenuW(menu,MF_STRING,(UINT)i+1,label);
    }
    HWND anchor=GetDlgItem(w,id);RECT r;GetWindowRect(anchor,&r);
    int pick=(int)trackSheet(menu,SHEET_OPT,anchor,w,(POINT){r.right,r.bottom})-1;
    DestroyMenu(menu);
    if(!mainWnd||ui.tab!=2||pick<0||pick>=count)return -1;
    return display?pick:(pick+3)%4;
}
static BOOL hdrAction(HWND w,int id){
    if(id!=OPT+HDR&&(id<HC_ON||id>=HC_END))return FALSE;
    if(id==HC_PICK){if(!testing)pickColor(w);return TRUE;}
    if(id==HC_CLEAR){clearPickedColors();return TRUE;}
    if(id>=HC_RECENT){
        int index=id-HC_RECENT;
        if(index<recentColorCount&&!testing){
            if(copyFormattedColor(w,recentColors[index],ui.edit.hdr.format)){
                hdrPage.copied=index;repaint();
            }else report(w,T(42));
        }
        return TRUE;
    }
    BOOL save=TRUE;
    if(id==HC_REFRESH){hdrDetect();save=FALSE;}
    else if(id==HC_DISPLAY||id==HC_RULE){
        if(testing)return TRUE;
        int pick=hdrChoose(w,id);if(pick<0)return TRUE;
        if(id==HC_DISPLAY){hdrPage.selected=pick;save=FALSE;}
        else if(!hdrSetRule(&ui.edit.hdr,hdrMonitor()->key,pick)){
            if(MessageBoxW(w,hdrT(H_LIMIT),NAME,MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return TRUE;
            ui.edit.hdr.count=0;ZeroMemory(ui.edit.hdr.rules,sizeof(ui.edit.hdr.rules));
            hdrSetRule(&ui.edit.hdr,hdrMonitor()->key,pick);
        }
    }else if(id>=HC_HEX&&id<=HC_HSL)ui.edit.hdr.format=id-HC_HEX;
    else{
        ui.edit.v[HDR]=id!=HC_OFF;
        if(id!=HC_OFF)ui.edit.hdr.force=id==HC_ON;
    }
    hdrPage.copied=-1;hdrLabels();if(save)requestSave();
    moveItems();return TRUE;
}

