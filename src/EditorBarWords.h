#pragma once
enum {
    EH_KEYS, EH_HELP, EH_MOVE, EH_ORDER, EH_HISTORY,
    EH_PANEL, EH_RULER, EH_PRIVACY, EH_HIDDEN, EH_QR,
    EH_TEXT, EH_QR_TITLE, EH_PROJECT, EH_DONE, EH_UNDO,
    EH_REDO, EH_CLOSE, EH_SCAN, EH_ANNOTATE, EH_COUNT,
    EH_KEY_GRID, EH_FRAME_MOVE, EH_SELECTED, EH_OCR_KEY, EH_SELECT,
    EH_COMMIT, EH_ZOOM, EH_DIMENSIONS, EH_LOCK, EH_TIPS,
    EH_ROTATE, EH_BACK, EH_INFO, EH_STAGE, EH_PROJECT_KEYS,
    EH_PX, EH_SCAN_KEYS, EH_BOX
};
static LPCWSTR editorBarWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Горячие клавиши", L"Hotkeys", L"Tastenkürzel", L"Atajos de teclado", L"Raccourcis", L"快捷键"},
        {L"Инструменты", L"Tools", L"Werkzeuge", L"Herramientas", L"Outils", L"工具"},
        {L"Точный сдвиг на уровне пикселя", L"Pixel-level cursor nudge", L"Pixelgenaue Verschiebung", L"Ajuste píxel a píxel", L"Déplacement au pixel près", L"像素级微调"},
        {L"Порядок слоёв", L"Layer order", L"Ebenenreihenfolge", L"Orden de capas", L"Ordre des calques", L"图层顺序"},
        {L"Отменить / Повторить", L"Undo / Redo", L"Rückgängig / Wiederholen", L"Deshacer / Rehacer", L"Annuler / Rétablir", L"撤销 / 重做"},
        {L"Скрыть панель", L"Hide toolbar", L"Leiste ausblenden", L"Ocultar barra", L"Masquer la barre", L"隐藏工具栏"},
        {L"Линейка", L"Ruler", L"Lineal", L"Regla", L"Règle", L"标尺"},
        {L"Скрыть секреты (OCR)", L"Redact secrets (OCR)", L"Geheimnisse schwärzen (OCR)", L"Ocultar secretos (OCR)", L"Masquer les secrets (OCR)", L"隐藏敏感信息 (OCR)"},
        {L"Скрыть", L"Redact", L"Schwärzen", L"Ocultar", L"Masquer", L"打码"},
        {L"QR-код", L"QR Code", L"QR-Code", L"Código QR", L"Code QR", L"二维码"},
        {L"Текст (OCR)", L"Text (OCR)", L"Text (OCR)", L"Texto (OCR)", L"Texte (OCR)", L"文字 (OCR)"},
        {L"Сканировать QR-код области", L"Scan QR code from region", L"QR-Code im Bereich scannen", L"Escanear código QR de región", L"Scanner un code QR de zone", L"扫描区域二维码"},
        {L"Проект…", L"Project…", L"Projekt…", L"Proyecto…", L"Projet…", L"项目…"},
        {L"Готово", L"Done", L"Fertig", L"Listo", L"Terminé", L"完成"},
        {L"Отменить", L"Undo", L"Rückgängig", L"Deshacer", L"Annuler", L"撤销"},
        {L"Повторить", L"Retry", L"Erneut", L"Reintentar", L"Réessayer", L"重试"},
        {L"Закрыть", L"Close", L"Schließen", L"Cerrar", L"Fermer", L"关闭"},
        {L"Распознать текст…", L"Recognize text…", L"Text erkennen…", L"Reconocer texto…", L"Reconnaître le texte…", L"识别文字…"},
        {L"Разметка", L"Annotate", L"Markieren", L"Anotar", L"Annoter", L"标注"},
        {L"Объектов", L"Objects", L"Objekte", L"Objetos", L"Objets", L"对象"},
        {L"Лупа на время снимка", L"Toggle loupe for this shot", L"Lupe für diese Aufnahme", L"Lupa para esta captura", L"Loupe pour cette capture", L"本次截图切换放大镜"},
        {L"Границы рамки", L"Crop edges", L"Rahmenkanten", L"Bordes del marco", L"Bords du cadre", L"裁剪边界"},
        {L"Сдвиг на 10 пикселей", L"Move by 10 pixels", L"Um 10 Pixel verschieben", L"Mover 10 píxeles", L"Déplacer de 10 pixels", L"移动 10 像素"},
        {L"Пробел", L"Space", L"Leertaste", L"Espacio", L"Espace", L"空格"},
        {L"Выделите область", L"Select a region", L"Bereich auswählen", L"Selecciona una región", L"Sélectionnez une zone", L"选择区域"},
        {L"Enter — готово · ←↑↓→ — 1 px · F1", L"Enter to finish · ←↑↓→ 1 px · F1", L"Enter fertig · ←↑↓→ 1 px · F1", L"Enter listo · ←↑↓→ 1 px · F1", L"Entrée terminer · ←↑↓→ 1 px · F1", L"Enter 完成 · ←↑↓→ 1 像素 · F1"},
        {L"Масштаб холста", L"Canvas zoom", L"Ansichtszoom", L"Zoom del lienzo", L"Zoom du canevas", L"画布缩放"},
        {L"Размер результата", L"Output size", L"Ausgabegröße", L"Tamaño de salida", L"Dimensions de sortie", L"输出尺寸"},
        {L"Заблокировать слой", L"Lock layer", L"Ebene sperren", L"Bloquear capa", L"Verrouiller le calque", L"锁定图层"},
        {L"Отпустите для снимка · Пробел для разметки", L"Release to capture · Space for markup", L"Loslassen für Aufnahme · Leertaste zum Markieren", L"Suelta para capturar · Espacio para anotar", L"Relâchez pour capturer · Espace pour annoter", L"松开截图 · 空格标注"},
        {L"Повернуть с шагом 15°", L"Rotate in 15° steps", L"In 15°-Schritten drehen", L"Girar en pasos de 15°", L"Tourner par pas de 15°", L"每次旋转 15°"},
        {L"Вернуться в редактор", L"Back to editor", L"Zurück zum Editor", L"Volver al editor", L"Revenir à l’éditeur", L"返回编辑器"},
        {L"Справка", L"Help", L"Hilfe", L"Ayuda", L"Aide", L"帮助"},
        {L"Выберите область · F1", L"Select a region · F1", L"Bereich auswählen · F1", L"Selecciona una región · F1", L"Sélectionnez une zone · F1", L"选择区域 · F1"},
        {L"Ctrl+S — проект · Ctrl+E — PNG · F1", L"Ctrl+S project · Ctrl+E PNG · F1", L"Ctrl+S Projekt · Ctrl+E PNG · F1", L"Ctrl+S proyecto · Ctrl+E PNG · F1", L"Ctrl+S projet · Ctrl+E PNG · F1", L"Ctrl+S 项目 · Ctrl+E PNG · F1"},
        {L"пкс", L"px", L"px", L"px", L"px", L"像素"},
        {L"Enter — готово · Пробел — OCR · ←↑↓→ — 1 px · F1", L"Enter to finish · Space for OCR · ←↑↓→ 1 px · F1", L"Enter fertig · Leertaste OCR · ←↑↓→ 1 px · F1", L"Enter listo · Espacio OCR · ←↑↓→ 1 px · F1", L"Entrée terminer · Espace OCR · ←↑↓→ 1 px · F1", L"Enter 完成 · 空格 OCR · ←↑↓→ 1 像素 · F1"},
        {L"Кадрирование", L"Crop", L"Zuschneiden", L"Recortar", L"Recadrer", L"裁剪"}
    };
    return labels[id][currentLanguage];
}
