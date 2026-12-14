#pragma once
enum { AFTER_SHOW=4800,AFTER_CORNER,AFTER_WIDTH,AFTER_SECONDS,AFTER_CLEAR };
enum { AW_PREVIEW,AW_CORNER,AW_WIDTH,AW_DISMISS,AW_CLEAR,AW_OFF,AW_BR,AW_BL,AW_TR,AW_TL,
       AW_PIN,AW_UNPIN,AW_COPY,AW_SAVE,AW_CLOSE,AW_DRAG,AW_SAVE_FAILED,AW_BUSY,AW_MOVE,AW_TIMER_FAILED };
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
        {L"Перетащите снимок в другое приложение",L"Drag the image to another app",L"Bild in eine andere App ziehen",L"Arrastra a otra aplicación",L"Glisser dans une autre application",L"拖至其他应用"},
        {L"Не удалось сохранить PNG.",L"Could not save the PNG.",L"PNG konnte nicht gespeichert werden.",L"No se pudo guardar el PNG.",L"Échec de sauvegarde du PNG.",L"无法保存 PNG。"},
        {L"Не удалось скопировать снимок.",L"Cannot copy screenshot.",L"Kopieren fehlgeschlagen.",L"Error al copiar.",L"Échec de la copie.",L"无法复制截图。"},
        {L"Переместить миниатюру",L"Move preview",L"Vorschau verschieben",L"Mover miniatura",L"Déplacer la miniature",L"移动缩略图"},
        {L"Снимок скопирован, но таймер очистки недоступен.",L"Copied, but the clear timer is unavailable.",L"Kopiert, aber Timer nicht verfügbar.",L"Copiado, pero el temporizador no está disponible.",L"Copié, mais minuteur indisponible.",L"已复制，无法启动清除计时器。"}
    };
    return labels[key][currentLanguage];
}
static BOOL afterOption(int id){return id>=AFTER_CORNER&&id<=AFTER_CLEAR;}
static int afterValue(const AfterPrefs *a,int id){
    if(id==AFTER_CORNER)return a->corner;
    if(id==AFTER_WIDTH)return a->width;
    if(id==AFTER_SECONDS)return a->seconds;
    return a->clear?a->interval:0;
}
static void setAfterValue(AfterPrefs *a,int id,int value){
    if(id==AFTER_CORNER)a->corner=value;
    if(id==AFTER_WIDTH)a->width=value;
    if(id==AFTER_SECONDS)a->seconds=value;
    if(id==AFTER_CLEAR){a->clear=afterInterval(value)!=0;if(a->clear)a->interval=value;}
}
static LPCWSTR afterTitle(int id,int value,WCHAR *buf){
    if(id==AFTER_CORNER)return afterWord(AW_BR+value);
    if(!value)return afterWord(AW_OFF);
    if(id==AFTER_WIDTH)StringCchPrintfW(buf,24,L"%d px",value);
    else StringCchPrintfW(buf,24,T(199),value);
    return buf;
}
static void afterControls(void){
    item(3,AFTER_SHOW,afterWord(AW_PREVIEW),920,299,56,30,-1);
    item(3,AFTER_CORNER,afterWord(AW_CORNER),546,298,166,32,-1);
    item(3,AFTER_WIDTH,afterWord(AW_WIDTH),720,298,96,32,-1);
    item(3,AFTER_SECONDS,afterWord(AW_DISMISS),824,298,82,32,-1);
    item(3,AFTER_CLEAR,afterWord(AW_CLEAR),720,246,186,32,-1);
}
static void afterLabels(void){
    for(int i=0;i<=AFTER_CLEAR-AFTER_SHOW;i++)SetDlgItemTextW(mainWnd,AFTER_SHOW+i,afterWord(i));
}
static void syncAfterActions(void);
