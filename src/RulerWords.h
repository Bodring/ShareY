#pragma once
enum {
    RW_HINT, RW_COPIED, RW_COPY_ERROR, RW_EDGE, RW_START,
    RW_ERROR, RW_PIN, RW_SHORT
};
static LPCWSTR rulerWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Линейка · Перетащите для замера · C — копировать · Enter — на снимок · Esc — выход", L"Ruler · Drag to measure · C — copy · Enter — stamp · Esc — exit", L"Lineal · Ziehen zum Messen · C — kopieren · Enter — einfügen · Esc — beenden", L"Regla · Arrastra para medir · C — copiar · Enter — fijar · Esc — salir", L"Règle · Glissez pour mesurer · C — copier · Entrée — placer · Échap — quitter", L"标尺 · 拖动测量 · C — 复制 · Enter — 标注 · Esc — 退出"},
        {L"Скопировано", L"Copied", L"Kopiert", L"Copiado", L"Copié", L"已复制"},
        {L"Не удалось записать результат в буфер обмена.", L"Could not write the result to the clipboard.", L"Ergebnis konnte nicht in die Zwischenablage kopiert werden.", L"No se pudo escribir el resultado en el portapapeles.", L"Impossible d’écrire le résultat dans le presse-papiers.", L"无法将结果写入剪贴板。"},
        {L"Между границами", L"Between edges", L"Zwischen Kanten", L"Entre bordes", L"Entre les bords", L"边缘间距"},
        {L"Потяните мышью для замера", L"Drag to measure", L"Ziehen zum Messen", L"Arrastra para medir", L"Glissez pour mesurer", L"拖动以测量"},
        {L"Не удалось добавить замер", L"Could not add measurement", L"Messung konnte nicht hinzugefügt werden", L"No se pudo añadir la medida", L"Impossible d’ajouter la mesure", L"无法添加测量"},
        {L"Enter — нанести замер", L"Enter to add measurement", L"Enter zum Einfügen", L"Enter para añadir la medida", L"Entrée pour annoter", L"Enter 标注测量"},
        {L"Перетащите · Shift 45° · C · Enter · Esc", L"Drag · Shift 45° · C · Enter · Esc", L"Ziehen · Shift 45° · C · Enter · Esc", L"Arrastrar · Shift 45° · C · Enter · Esc", L"Glisser · Maj 45° · C · Entrée · Échap", L"拖动 · Shift 45° · C · Enter · Esc"}
    };
    return labels[id][currentLanguage];
}
