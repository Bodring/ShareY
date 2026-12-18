#pragma once
enum { AFTER_SHOW=4800,AFTER_CORNER,AFTER_WIDTH,AFTER_SECONDS,AFTER_CLEAR,AFTER_DOUBLE,AFTER_COMPACT,LENS_ZOOM,LENS_GRID,AFTER_SAMPLE,REGION_DIM,AUTO_BAR,FAST_PNG,SPACE_TEXT };
static BOOL sampleCard(void);
enum { AW_PREVIEW,AW_CORNER,AW_WIDTH,AW_DISMISS,AW_CLEAR,AW_OFF,AW_BR,AW_BL,AW_TR,AW_TL,
       AW_PIN,AW_UNPIN,AW_COPY,AW_SAVE,AW_CLOSE,AW_DRAG,AW_SAVE_FAILED,AW_BUSY,AW_MOVE,AW_TIMER_FAILED,AW_EDIT,AW_TEXT,AW_COMPACT,AW_DOUBLE,AW_ZOOM,AW_GRID,AW_EXAMPLE,AW_TRASH,AW_TRASH_CONFIRM,AW_CHANGED,AW_DIM,AW_AUTO_BAR,AW_FAST,AW_SPACE };
static LPCWSTR afterWord(int key){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Миниатюра снимка",L"Screenshot preview",L"Vorschau",L"Miniatura",L"Miniature",L"截图缩略图"},
        {L"Расположение",L"Position",L"Position",L"Posición",L"Position",L"位置"},
        {L"Ширина",L"Width",L"Breite",L"Ancho",L"Largeur",L"宽度"},
        {L"Скрывать через",L"Hide after",L"Ausblenden nach",L"Ocultar tras",L"Masquer après",L"隐藏延迟"},
        {L"Очистка",L"Clear after",L"Löschen",L"Borrar",L"Effacer",L"清除"},
        {L"Выкл.",L"Off",L"Aus",L"No",L"Non",L"关闭"},
        {L"Справа внизу",L"Bottom right",L"Unten rechts",L"Abajo derecha",L"En bas à droite",L"右下"},
        {L"Слева внизу",L"Bottom left",L"Unten links",L"Abajo izquierda",L"En bas à gauche",L"左下"},
        {L"Справа вверху",L"Top right",L"Oben rechts",L"Arriba derecha",L"En haut à droite",L"右上"},
        {L"Слева вверху",L"Top left",L"Oben links",L"Arriba izquierda",L"En haut à gauche",L"左上"},
        {L"Закрепить",L"Pin",L"Anheften",L"Fijar",L"Épingler",L"置顶"},
        {L"Открепить",L"Unpin",L"Lösen",L"Soltar",L"Détacher",L"取消置顶"},
        {L"Копировать",L"Copy",L"Kopieren",L"Copiar",L"Copier",L"复制"},
        {L"Сохранить как…",L"Save as…",L"Speichern unter…",L"Guardar como…",L"Enregistrer sous…",L"另存为…"},
        {L"Закрыть",L"Close",L"Schließen",L"Cerrar",L"Fermer",L"关闭"},
        {L"Щелчок — разметка, перетаскивание — в другое приложение",L"Click to annotate or drag to another app",L"Bild in eine andere App ziehen",L"Arrastra a otra aplicación",L"Glisser dans une autre application",L"拖至其他应用"},
        {L"Не удалось сохранить PNG.",L"Could not save the PNG.",L"PNG konnte nicht gespeichert werden.",L"No se pudo guardar el PNG.",L"Échec de sauvegarde du PNG.",L"无法保存 PNG。"},
        {L"Не удалось скопировать снимок.",L"Cannot copy screenshot.",L"Kopieren fehlgeschlagen.",L"Error al copiar.",L"Échec de la copie.",L"无法复制截图。"},
        {L"Переместить миниатюру",L"Move preview",L"Vorschau verschieben",L"Mover miniatura",L"Déplacer la miniature",L"移动缩略图"},
        {L"Снимок скопирован, но таймер очистки недоступен.",L"Copied, but the clear timer is unavailable.",L"Kopiert, aber Timer nicht verfügbar.",L"Copiado, pero el temporizador no está disponible.",L"Copié, mais minuteur indisponible.",L"已复制，无法启动清除计时器。"},
        {L"Разметить",L"Annotate",L"Markieren",L"Anotar",L"Annoter",L"标注"},
        {L"Скопировать текст",L"Copy text",L"Text kopieren",L"Copiar texto",L"Copier le texte",L"复制文字"},
        {L"При наведении",L"On hover",L"Bei Mauszeiger",L"Al pasar",L"Au survol",L"悬停显示"},
        {L"Двойной щелчок",L"Double-click",L"Doppelklick",L"Doble clic",L"Double-clic",L"双击"},
        {L"Увеличение",L"Magnification",L"Vergrößerung",L"Aumento",L"Grossissement",L"放大倍率"},
        {L"Сетка",L"Grid",L"Raster",L"Cuadrícula",L"Grille",L"网格"},
        {L"Показать пример",L"Show sample",L"Beispiel anzeigen",L"Ver ejemplo",L"Voir un exemple",L"显示示例"},
        {L"В корзину",L"Recycle",L"In den Papierkorb",L"A la papelera",L"Corbeille",L"移到回收站"},
        {L"Переместить снимок в корзину?",L"Move screenshot to the Recycle Bin?",L"Bild in den Papierkorb verschieben?",L"¿Mover la captura a la papelera?",L"Déplacer la capture dans la corbeille ?",L"将截图移到回收站？"},
        {L"Файл изменён или корзина недоступна.",L"File changed or Recycle Bin unavailable.",L"Datei geändert oder Papierkorb nicht verfügbar.",L"Archivo cambiado o papelera no disponible.",L"Fichier modifié ou corbeille indisponible.",L"文件已更改或回收站不可用。"},
        {L"Затемнение",L"Dimming",L"Abdunklung",L"Oscurecer",L"Assombrir",L"暗化"},
        {L"Автосдвиг",L"Auto-move",L"Auto-Position",L"Automático",L"Dépl. auto",L"自动移动"},
        {L"Быстрый PNG · тест",L"Fast PNG · beta",L"PNG schnell · Test",L"PNG rápido · beta",L"PNG rapide · bêta",L"快速 PNG · 测试"},
        {L"Пробел → OCR",L"Space → OCR",L"Leertaste → OCR",L"Espacio → OCR",L"Espace → OCR",L"空格 → OCR"}
    };
    return labels[key][currentLanguage];
}
static BOOL afterOption(int id){return id>=AFTER_CORNER&&id<=AFTER_DOUBLE;}
static int afterValue(const AfterPrefs *a,int id){
    if(id==AFTER_DOUBLE)return a->doubleClick;
    if(id==AFTER_CORNER)return a->corner;
    if(id==AFTER_WIDTH)return a->width;
    if(id==AFTER_SECONDS)return a->seconds;
    return a->clear?a->interval:0;
}
static void setAfterValue(AfterPrefs *a,int id,int value){
    if(id==AFTER_DOUBLE)a->doubleClick=value;
    if(id==AFTER_CORNER)a->corner=value;
    if(id==AFTER_WIDTH)a->width=value;
    if(id==AFTER_SECONDS)a->seconds=value;
    if(id==AFTER_CLEAR){a->clear=afterInterval(value)!=0;if(a->clear)a->interval=value;}
}
static LPCWSTR afterTitle(int id,int value,WCHAR *buf){
    if(id==AFTER_DOUBLE){
        static const int actions[]={AW_EDIT,AW_COPY,AW_SAVE,AW_TEXT,AW_PIN};
        return afterWord(actions[value]);
    }
    if(id==AFTER_CORNER)return afterWord(AW_BR+value);
    if(!value)return afterWord(AW_OFF);
    if(id==AFTER_WIDTH)StringCchPrintfW(buf,24,L"%d px",value);
    else StringCchPrintfW(buf,24,T(199),value);
    return buf;
}
static LRESULT CALLBACK dimControl(HWND w,UINT msg,WPARAM key,LPARAM pos,UINT_PTR id,DWORD_PTR data){
    (void)data;
    int value=ui.edit.dimPercent;
    if(msg==WM_GETDLGCODE)return DLGC_WANTARROWS;
    if(msg==WM_LBUTTONDOWN){SetFocus(w);SetCapture(w);}
    if(msg==WM_LBUTTONDOWN||(msg==WM_MOUSEMOVE&&GetCapture()==w)){
        RECT r;GetClientRect(w,&r);
        int left=u(12),length=max(1,r.right-u(24));
        value=MulDiv(GET_X_LPARAM(pos)-left,90,length);
    }else if(msg==WM_LBUTTONUP&&GetCapture()==w){ReleaseCapture();return 0;}
    else if(msg==WM_CAPTURECHANGED){if(ui.ready&&!ui.busy)requestSave();return 0;}
    else if(msg==WM_KEYDOWN&&(key==VK_LEFT||key==VK_DOWN||key==VK_UP||key==VK_RIGHT||key==VK_HOME||key==VK_END))
        value=key==VK_HOME?0:key==VK_END?90:value+((key==VK_LEFT||key==VK_DOWN)?-1:1);
    else{
        if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,dimControl,id);
        return DefSubclassProc(w,msg,key,pos);
    }
    value=max(0,min(90,value));
    if(ui.edit.dimPercent!=value){
        ui.edit.dimPercent=value;InvalidateRect(w,NULL,FALSE);
        if(GetCapture()!=w)requestSave();
    }
    return 0;
}
static void afterControls(void){
    HWND dim=item(1,REGION_DIM,afterWord(AW_DIM),580,290,212,32,-1);
    if(dim)SetWindowSubclass(dim,dimControl,3,0);
    item(1,SPACE_TEXT,afterWord(AW_SPACE),716,250,190,32,-1);
    item(1,AUTO_BAR,afterWord(AW_AUTO_BAR),584,210,190,31,-1);
    item(3,FAST_PNG,afterWord(AW_FAST),726,146,250,30,-1);
    item(1,LENS_ZOOM,afterWord(AW_ZOOM),654,370,94,32,-1);
    item(1,LENS_GRID,afterWord(AW_GRID),756,370,150,32,-1);
    item(3,AFTER_SAMPLE,afterWord(AW_EXAMPLE),766,107,210,32,-1);
    item(3,AFTER_DOUBLE,afterWord(AW_DOUBLE),444,341,220,32,-1);
    item(3,AFTER_COMPACT,afterWord(AW_COMPACT),708,341,268,32,-1);
    item(3,AFTER_SHOW,afterWord(AW_PREVIEW),920,299,56,30,-1);
    item(3,AFTER_CORNER,afterWord(AW_CORNER),546,298,166,32,-1);
    item(3,AFTER_WIDTH,afterWord(AW_WIDTH),720,298,96,32,-1);
    item(3,AFTER_SECONDS,afterWord(AW_DISMISS),824,298,82,32,-1);
    item(3,AFTER_CLEAR,afterWord(AW_CLEAR),720,246,186,32,-1);
}
static void afterLabels(void){
    for(int i=0;i<4;i++)SetDlgItemTextW(mainWnd,REGION_DIM+i,afterWord(AW_DIM+i));
    SetDlgItemTextW(mainWnd,AFTER_SAMPLE,afterWord(AW_EXAMPLE));
    for(int i=0;i<4;i++)SetDlgItemTextW(mainWnd,AFTER_DOUBLE+i,afterWord(i==0?AW_DOUBLE:i==1?AW_COMPACT:i==2?AW_ZOOM:AW_GRID));
    for(int i=0;i<=AFTER_CLEAR-AFTER_SHOW;i++)SetDlgItemTextW(mainWnd,AFTER_SHOW+i,afterWord(i));
}
static void syncAfterActions(void);
