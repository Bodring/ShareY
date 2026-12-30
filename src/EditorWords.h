#pragma once
enum {
    EW_SAVE_TITLE, EW_UNSAVED, EW_DISCARD, EW_BACK, EW_SAVE,
    EW_REVIEW, EW_SELECT, EW_REPEAT, EW_CONTINUE, EW_KEEP,
    EW_PROJECT, EW_EXPORT, EW_WARNING, EW_PNG_SAVED, EW_SAVED,
    EW_FAILED, EW_FAIL_PNG
};
static LPCWSTR editorWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Сохранить изменения?", L"Save changes?", L"Änderungen speichern?", L"¿Guardar cambios?", L"Enregistrer les modifications ?", L"保存更改？"},
        {L"В редакторе есть несохранённая разметка.", L"There are unsaved annotations in the editor.", L"Es gibt ungespeicherte Markierungen im Editor.", L"Hay anotaciones sin guardar en el editor.", L"Des annotations non enregistrées se trouvent dans l’éditeur.", L"编辑器中有未保存的标注。"},
        {L"Отбросить", L"Discard", L"Verwerfen", L"Descartar", L"Ignorer", L"放弃"},
        {L"Вернуться", L"Keep editing", L"Zurück", L"Volver", L"Revenir", L"返回编辑"},
        {L"Сохранить", L"Save", L"Speichern", L"Guardar", L"Enregistrer", L"保存"},
        {L"Enter — готово · Space — OCR · ←↑↓→ — 1 px · M — лупа · F1", L"Enter — Done · Space — OCR · ←↑↓→ — 1 px · M — Loupe · F1", L"Enter — Fertig · Leertaste — OCR · ←↑↓→ — 1 px · M — Lupe · F1", L"Enter — Listo · Espacio — OCR · ←↑↓→ — 1 px · M — Lupa · F1", L"Entrée — OK · Espace — OCR · ←↑↓→ — 1 px · M — Loupe · F1", L"Enter — 完成 · Space — OCR · ←↑↓→ — 1 px · M — 放大镜 · F1"},
        {L"Выделите область · Shift — квадрат · M — лупа · F1", L"Select a region · Shift — Square · M — Loupe · F1", L"Bereich wählen · Shift — Quadrat · M — Lupe · F1", L"Selecciona una región · Shift — Cuadrado · M — Lupa · F1", L"Sélectionnez une zone · Shift — Carré · M — Loupe · F1", L"选择区域 · Shift — 正方形 · M — 放大镜 · F1"},
        {L"Выделите область · R — предыдущая область · M — лупа · F1", L"Select a region · R — Previous region · M — Loupe · F1", L"Bereich wählen · R — Vorheriger Bereich · M — Lupe · F1", L"Selecciona una región · R — Región anterior · M — Lupa · F1", L"Sélectionnez une zone · R — Zone précédente · M — Loupe · F1", L"选择区域 · R — 上次区域 · M — 放大镜 · F1"},
        {L"Продолжить", L"Resume", L"Fortsetzen", L"Reanudar", L"Reprendre", L"继续"},
        {L"Сохранится проект со слоями. Готовый PNG можно экспортировать отдельно.", L"Save an editable project. A finished PNG can be exported separately.", L"Das Projekt wird mit Ebenen gespeichert. PNG separat exportieren.", L"Se guardará el proyecto con capas. El PNG puede exportarse por separado.", L"Le projet conservera ses calques. Le PNG peut être exporté séparément.", L"保存分层项目。可另外导出 PNG。"},
        {L"Сохранить проект со слоями", L"Save editable project", L"Projekt mit Ebenen speichern", L"Guardar proyecto con capas", L"Enregistrer avec les calques", L"保存分层项目"},
        {L"Экспорт готового изображения", L"Export finished image", L"Fertiges Bild exportieren", L"Exportar imagen final", L"Exporter l’image finale", L"导出成品图片"},
        {L"Проект содержит исходное изображение целиком, включая всё за рамкой и под разметкой. Для отправки экспортируйте готовое изображение. Сохранить проект?", L"The project includes the full original image, even outside the crop and under markup. Export a finished image for sharing. Save project?", L"Das Projekt enthält das gesamte Original, auch außerhalb des Zuschnitts und unter Markierungen. Zum Teilen das fertige Bild exportieren. Projekt speichern?", L"El proyecto incluye el original completo, incluso fuera del recorte y bajo las marcas. Para compartir, exporta la imagen final. ¿Guardar proyecto?", L"Le projet contient l’original entier, y compris hors du cadre et sous les annotations. Pour partager, exportez l’image finale. Enregistrer le projet ?", L"项目包含完整原图，包括裁剪区域之外和标注下方的内容。分享时请导出成品图片。保存项目？"},
        {L"PNG сохранён", L"PNG exported", L"PNG exportiert", L"PNG exportado", L"PNG exporté", L"PNG 已导出"},
        {L"Проект сохранён", L"Project saved", L"Projekt gespeichert", L"Proyecto guardado", L"Projet enregistré", L"项目已保存"},
        {L"Не удалось сохранить проект. Проверьте путь, свободное место, число слоёв и размер файла.", L"Could not save the project. Check the path, disk space, layer count and file size.", L"Projekt konnte nicht gespeichert werden. Pfad, freien Speicherplatz, Ebenenzahl und Dateigröße prüfen.", L"No se pudo guardar. Revisa la ruta, el espacio, las capas y el tamaño.", L"Échec de l’enregistrement. Vérifiez le chemin, l’espace, les calques et la taille.", L"无法保存项目，请检查路径、磁盘空间、图层数量和文件大小。"},
        {L"Не удалось сохранить PNG. Проверьте имя файла и размер изображения.", L"Could not export PNG. Check the file name and image dimensions.", L"PNG-Export fehlgeschlagen. Dateinamen und Bildgröße prüfen.", L"No se pudo exportar el PNG. Revisa el nombre y el tamaño.", L"Échec de l’export PNG. Vérifiez le nom du fichier et les dimensions.", L"无法导出 PNG，请检查文件名和图片大小。"}
    };
    return labels[id][currentLanguage];
}
