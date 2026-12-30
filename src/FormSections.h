#pragma once
enum { REGION_ADVANCED=4830,FORMAT_PICK,VIDEO_RINGS=670 };
static BOOL regionAdvanced;
enum {
    FR_RELEASE, FR_OCR, FR_MOVE, FR_PANEL, FR_THUMB,
    FR_BUFFER, FR_STORE, FR_RETAIN, FR_QUALITY, FR_SWITCH,
    FR_PICKER, FR_DIM, FR_SELECTED, FR_TOOLS, FR_OUTPUT,
    FR_ACTIVATE, FR_FOOT, FR_LIGHT, FR_DARK, FR_FILE,
    FR_CLIP, FR_DRAG, FR_PRECISE, FR_HIDE, FR_TAP,
    FR_TIME, FR_NEXT, FR_LIVE, FR_PIXEL, FR_FILE_ONLY,
    FR_ADVANCED_TIP, FR_AUTO
};
static LPCWSTR formWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Отпустите мышь — снимок готов", L"Release mouse — capture is saved", L"Loslassen — Aufnahme fertig", L"Suelta el ratón — captura lista", L"Relâchez — capture enregistrée", L"松开鼠标即完成截图"},
        {L"Пробел при отпускании → OCR", L"Release with Space → OCR", L"Leertaste beim Loslassen → OCR", L"Espacio al soltar → OCR", L"Espace au relâchement → OCR", L"松开时按空格 → OCR"},
        {L"Точный сдвиг на уровне пикселя", L"Pixel-level cursor nudge", L"Pixelgenaue Verschiebung", L"Ajuste píxel a píxel", L"Déplacement au pixel près", L"像素级微调"},
        {L"Панель", L"Bar", L"Leiste", L"Barra", L"Barre", L"工具栏"},
        {L"Миниатюра", L"Preview", L"Vorschau", L"Vista previa", L"Aperçu", L"预览"},
        {L"Буфер", L"Clipboard", L"Zwischenablage", L"Portapapeles", L"Presse-papiers", L"剪贴板"},
        {L"Папка расширения", L"Extension folder", L"Erweiterungsordner", L"Carpeta de la extensión", L"Dossier de l’extension", L"扩展文件夹"},
        {L"Хранение", L"Storage", L"Speicher", L"Almacenamiento", L"Stockage", L"存储"},
        {L"Качество JPEG", L"JPEG quality", L"JPEG-Qualität", L"Calidad JPEG", L"Qualité JPEG", L"JPEG 质量"},
        {L"Переход на JPEG", L"Switch to JPEG", L"Zu JPEG wechseln", L"Cambiar a JPEG", L"Passer en JPEG", L"切换到 JPEG"},
        {L"Пипетка", L"Color picker", L"Pipette", L"Cuentagotas", L"Pipette", L"取色器"},
        {L"Затемнение", L"Dimming", L"Abdunklung", L"Oscurecimiento", L"Assombrissement", L"变暗程度"},
        {L"Выделение", L"Selection", L"Auswahl", L"Selección", L"Sélection", L"区域选择"},
        {L"Редактор", L"Editor", L"Editor", L"Editor", L"Éditeur", L"编辑器"},
        {L"Результат снимка", L"Capture output", L"Aufnahmeziel", L"Resultado de captura", L"Résultat de la capture", L"截图结果"},
        {L"Быстрый снимок · Удерживайте пробел для разметки", L"Quick capture · Hold Space to annotate", L"Schnellaufnahme · Leertaste zum Markieren halten", L"Captura rápida · Mantén pulsado Espacio para anotar", L"Capture rapide · Maintenez Espace pour annoter", L"快速截图 · 按住空格键进行标注"},
        {L"Тонкая настройка", L"Fine-tuning", L"Feinabstimmung", L"Ajustes finos", L"Réglages avancés", L"精细调整"},
        {L"Светлый", L"Light", L"Hell", L"Claro", L"Clair", L"浅色"},
        {L"Тёмный", L"Dark", L"Dunkel", L"Oscuro", L"Sombre", L"深色"},
        {L"Сохранять файл", L"Save file", L"Datei speichern", L"Guardar archivo", L"Enregistrer le fichier", L"保存文件"},
        {L"Копировать изображение", L"Copy image", L"Bild kopieren", L"Copiar imagen", L"Copier l’image", L"复制图像"},
        {L"Отпустите для снимка · Пробел для разметки", L"Release to capture. Hold Space to edit.", L"Loslassen für Aufnahme. Leertaste zum Bearbeiten.", L"Suelta para capturar. Espacio para editar.", L"Relâcher pour capturer. Espace pour annoter.", L"松开即可截图，按住空格可编辑。"},
        {L"Стрелки · 1 px", L"Arrows · 1 px", L"Pfeile · 1 px", L"Flechas · 1 px", L"Flèches · 1 px", L"方向键 · 1 px"},
        {L"Свернуть", L"Collapse", L"Einklappen", L"Contraer", L"Réduire", L"收起"},
        {L"Щелчки мыши", L"Mouse clicks", L"Mausklicks", L"Clics del ratón", L"Clics de souris", L"鼠标点击"},
        {L"Пока открыта ShareY", L"While ShareY is open", L"Solange ShareY läuft", L"Mientras ShareY esté abierto", L"Pendant l’utilisation de ShareY", L"ShareY 运行期间"},
        {L"Следующая запись", L"Next recording", L"Nächste Aufnahme", L"Siguiente grabación", L"Prochain enregistrement", L"下次录制"},
        {L"Сейчас", L"Live", L"Jetzt", L"Ahora", L"En cours", L"当前"},
        {L"пкс", L"px", L"px", L"px", L"px", L"像素"},
        {L"Файл", L"File", L"Datei", L"Archivo", L"Fichier", L"文件"},
        {L"Курсор, тень, направляющие и панель", L"Pointer, shadow, guides and toolbar", L"Zeiger, Schatten, Hilfslinien und Leiste", L"Cursor, sombra, guías y barra", L"Curseur, ombre, guides et barre", L"指针、阴影、参考线和工具栏"},
        {L"PNG до %d КБ, затем JPEG %d%%", L"PNG up to %d KB, then JPEG %d%%", L"PNG bis %d KB, dann JPEG %d%%", L"PNG hasta %d kB, después JPEG %d%%", L"PNG jusqu’à %d ko, puis JPEG %d%%", L"PNG 不超过 %d KB，超出时 JPEG %d%%"}
    };
    return labels[id][currentLanguage];
}

static COLORREF formFill(void){return ui.contrast?ui.bg:ui.fill;}
static void formCard(HDC d,int y,int height){
    COLORREF bg=formFill();
    box(d,ui.left-11,y,ui.right-ui.left+22,height,radiusFor(24),bg,ui.contrast?ui.fg:bg);
}
static void formRule(HDC d,int y){
    drawRect(d,ui.left,y,ui.right-ui.left,1,ui.line);
}
static void foldButton(HDC d,int w,int h,LPCWSTR title,LPCWSTR note,BOOL open,BOOL hover){
    COLORREF bg=hover?ui.hi:formFill();
    buttonBox(d,0,0,w,h,radiusFor(h),bg,ui.contrast?ui.fg:hover?ui.activePage:bg,FALSE);
    int span=min(w-36,alLabelWidth(d,ui.heading,title)+13);
    textAt(d,12,0,span,h,title,ui.heading,hover||open?ui.activePage:ui.fg,0);
    if(note&&w-span>100)textAt(d,span+16,0,w-span-58,h,note,ui.small,ui.dim,DT_RIGHT);
    textAt(d,w-31,0,24,h,open?L"\xE70E":L"\xE70D",ui.symbol,ui.ink,DT_CENTER);
}
static BOOL regionFine(int id){
    return id==MEMORY_INFO||id==OPT+DETECT||id==OPT+CURSOR||id==OPT+SHADOW||id==SMART_GUIDES||id==OPT+COMPACT||
        id==OPT+FRAME_BUTTONS||id==OPT+TOOLBAR_LINKED||id==OPT+TOOLBAR||id==OPT+KEEP_WARM||id==OPT+WARM_SECONDS;
}
static BOOL regionPlace(int id,int *x,int *y,int *width,int *height){
    if(!regionAdvanced&&regionFine(id))return FALSE;
    int r=ui.right,span=r-ui.left,row=-1;
    switch(id){
    case BAR_OPEN:case AUTO_BAR:row=0;break;
    case OPT+QUICK:case SPACE_TEXT:row=1;break;
    case OPT+FRAME_RATIO:case REGION_DIM:row=2;break;
    case OPT+MAGNIFIER:case LENS_ZOOM:case LENS_GRID:row=3;break;
    case REGION_ADVANCED:*x=ui.left-11;*width=span+22;*y=387;*height=38;return TRUE;
    case OPT+DETECT:row=4;break;
    case OPT+CURSOR:row=5;break;
    case OPT+SHADOW:case SMART_GUIDES:row=6;break;
    case OPT+COMPACT:row=7;break;
    case OPT+FRAME_BUTTONS:row=8;break;
    case OPT+TOOLBAR_LINKED:case OPT+TOOLBAR:row=9;break;
    case MEMORY_INFO:case OPT+KEEP_WARM:case OPT+WARM_SECONDS:row=10;break;
    default:return TRUE;
    }
    if(id==AUTO_BAR){*width=min(190,span/3);*x=r-202-*width;}
    if(id==SPACE_TEXT){*width=min(210,span/3);*x=r-70-*width;}
    if(id==REGION_DIM){*width=min(210,span/3);*x=r-182-*width;}
    if(id==SMART_GUIDES)*x=ui.left+span/2-62;
    if(id==OPT+WARM_SECONDS)*x=r-172;
    if(id==MEMORY_INFO){*width=min(158,span/3);*x=r-(ui.edit.v[KEEP_WARM]?180:72)-*width;}
    *y=row<4?215+41*row+(41-*height)/2:431+(row-4)*40+(40-*height)/2;
    return TRUE;
}
static BOOL insideForm(int page,int id){
    if(page==1)return id!=REGION_ADVANCED&&id!=831;
    if(page==3)return id==STORAGE_OPEN||id==OPT+SAVE||id==OPT+COPY||id==AFTER_SHOW||
        id==OPT+ACTION_SOUND||id==OPT+CAPTURE_SOUND||(id>=AFTER_CORNER&&id<=AFTER_COMPACT);
    if(page==4)return id==OPT+KEYS||(id>=510&&id<=517)||(id>=520&&id<528);
    if(page==10)return (id>=650&&id<650+VID_COUNT)||id==VIDEO_RINGS;
    if(page==12)return id==860||id==864;
    return FALSE;
}

static BOOL afterPlaceControl(int id,int *x,int *y,int *width,int height){
    int l=ui.left,r=ui.right,span=r-l,row;
    int mid=l+span/2;
    switch(id){
    case OPT+SAVE:case STORAGE_OPEN:row=0;break;
    case OPT+COPY:case AFTER_CLEAR:row=1;break;
    case AFTER_SHOW:case AFTER_CORNER:case AFTER_WIDTH:case AFTER_SECONDS:row=2;break;
    case AFTER_COMPACT:case AFTER_DOUBLE:row=3;break;
    case OPT+CAPTURE_SOUND:case OPT+ACTION_SOUND:row=4;break;
    case FAST_PNG:*x=r-min(180,span/3);*width=r-*x;*y=107;return TRUE;
    case AFTER_SAMPLE:*x=r-(ui.edit.v[COPY]?min(180,span/3)+8:0)-min(184,span/3);*width=min(184,span/3);*y=106;return TRUE;
    default:
        for(int k=0;k<3;k++){
            int top=493+k*59;
            if(id==PROFILE_USE+k||id==PROFILE_STORE+k){*y=top+13;return TRUE;}
            if(id==NAME_FIELD+k){*x=l+10;*width=span-448;*y=top+19;return TRUE;}
        }
        return TRUE;
    }
    if(id==OPT+CAPTURE_SOUND)*x=mid-67;
    if(id==AFTER_CORNER){*width=min(166,span-344);*x=r-264-*width;}
    if(id==AFTER_COMPACT){*width=min(234,span*39/100);*x=r-*width;}
    if(id==AFTER_DOUBLE){
        int right=r-min(234,span*39/100)-8;
        *width=min(188,span*30/100);*x=right-*width;
    }
    *y=219+row*47+(47-height)/2;return TRUE;
}
