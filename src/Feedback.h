#pragma once
enum {
    NT_COPY, NT_FILES, NT_PATH, NT_TEXT, NT_COLOR,
    NT_SAVE, NT_APPLIED, NT_OPEN, NT_BUSY, NT_RETRY,
    NT_LINK, NT_NOFILE, NT_SETTINGS, NT_ERROR
};
static LPCWSTR noticeWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Скопировано", L"Copied", L"Kopiert", L"Copiado", L"Copié", L"已复制"},
        {L"Файлы скопированы", L"Files copied", L"Dateien kopiert", L"Archivos copiados", L"Fichiers copiés", L"文件已复制"},
        {L"Пути скопированы", L"Paths copied", L"Pfade kopiert", L"Rutas copiadas", L"Chemins copiés", L"路径已复制"},
        {L"Текст скопирован", L"Text copied", L"Text kopiert", L"Texto copiado", L"Texte copié", L"文字已复制"},
        {L"Цвет скопирован", L"Colour copied", L"Farbe kopiert", L"Color copiado", L"Couleur copiée", L"颜色已复制"},
        {L"Файл сохранён", L"File saved", L"Datei gespeichert", L"Archivo guardado", L"Fichier enregistré", L"文件已保存"},
        {L"Сценарий применён", L"Preset applied", L"Vorgabe angewendet", L"Ajuste aplicado", L"Préréglage appliqué", L"预设已应用"},
        {L"Открыть", L"Open", L"Öffnen", L"Abrir", L"Ouvrir", L"打开"},
        {L"Буфер обмена занят", L"Clipboard is busy", L"Zwischenablage belegt", L"Portapapeles ocupado", L"Presse-papiers occupé", L"剪贴板正忙"},
        {L"Повторите операцию", L"Try again", L"Erneut versuchen", L"Inténtalo de nuevo", L"Réessayez", L"请重试"},
        {L"Ссылка скопирована", L"Link copied", L"Link kopiert", L"Enlace copiado", L"Lien copié", L"链接已复制"},
        {L"Файл недоступен", L"File unavailable", L"Datei nicht verfügbar", L"Archivo no disponible", L"Fichier indisponible", L"文件不可用"},
        {L"Настройки", L"Settings", L"Einstellungen", L"Ajustes", L"Réglages", L"设置"},
        {L"Не удалось выполнить действие", L"Action failed", L"Aktion fehlgeschlagen", L"Error al ejecutar la acción", L"Échec de l’action", L"操作失败"}
    };
    return labels[id][currentLanguage];
}
static void feedback(LPCWSTR title,LPCWSTR detail,int page,BOOL warning);
static void closeFeedback(void);
static void refreshFeedback(void);
