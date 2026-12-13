#pragma once
// 1..22 match the native drawing tool ids. Also used by settings search.
enum { GUIDE_LABEL=LB_TOOLS+1, GUIDE_EXPLAIN, GUIDE_HOLD, GUIDE_ENTER, GUIDE_REPEAT,
       GUIDE_STAR, GUIDE_UNSTAR, GUIDE_PATHS, GUIDE_OPEN, GUIDE_MORE, GUIDE_SHOT, GUIDE_FILES, GUIDE_FIND, GUIDE_DRAG };
static LPCWSTR discovery(int id){
    static const LPCWSTR lines[][LANG_COUNT]={
        {L"Потяните мышью, чтобы выбрать часть экрана",L"Drag to select part of the screen",L"Bereich mit der Maus aufziehen",L"Arrastra para seleccionar una zona",L"Faites glisser pour choisir une zone",L"拖动选择屏幕区域"},
        {L"Выделите область в форме овала",L"Drag to capture an oval area",L"Ovalen Bereich aufziehen",L"Arrastra para capturar un óvalo",L"Tracez une zone ovale",L"拖动选择椭圆区域"},
        {L"Обведите нужный фрагмент от руки",L"Draw around the part you want",L"Bereich frei umzeichnen",L"Dibuja el contorno de la zona",L"Tracez le contour à main levée",L"沿目标边缘画出选区"},
        {L"Перетащите объект. Ctrl + D создаст копию",L"Drag an object. Ctrl + D duplicates it",L"Objekt ziehen. Ctrl + D dupliziert es",L"Arrastra el objeto. Ctrl + D lo duplica",L"Déplacez un objet. Ctrl + D le duplique",L"拖动对象，Ctrl + D 创建副本"},
        {L"Обведите деталь. С Shift получится квадрат",L"Frame a detail. Hold Shift for a square",L"Mit Shift ein Quadrat zeichnen",L"Con Shift dibujas un cuadrado",L"Maintenez Shift pour tracer un carré",L"按住 Shift 绘制正方形"},
        {L"Обведите деталь. С Shift получится круг",L"Circle a detail. Hold Shift for a circle",L"Mit Shift einen Kreis zeichnen",L"Con Shift dibujas un círculo",L"Maintenez Shift pour tracer un cercle",L"按住 Shift 绘制正圆"},
        {L"С Shift линия идёт с шагом 45°",L"Hold Shift to snap to 45° angles",L"Mit Shift in 45°-Schritten zeichnen",L"Shift ajusta el ángulo cada 45°",L"Shift règle l’angle par pas de 45°",L"按住 Shift 每 45° 对齐"},
        {L"Удерживайте Shift для шага в 45°",L"Drag towards the target. Shift snaps the angle",L"Zum Ziel ziehen. Shift rastet den Winkel ein",L"Arrastra al destino. Shift ajusta el ángulo",L"Visez un détail. Shift ajuste l’angle",L"拖向目标，按 Shift 对齐角度"},
        {L"Рисуйте от руки поверх снимка",L"Draw freehand on the capture",L"Freihändig auf dem Bild zeichnen",L"Dibuja a mano sobre la captura",L"Dessinez à main levée sur la capture",L"在截图上自由绘制"},
        {L"Щёлкните там, где нужна подпись",L"Click where you want a caption",L"Für Beschriftung ins Bild klicken",L"Haz clic para añadir un texto",L"Cliquez pour placer le texte",L"单击添加文字"},
        {L"Добавьте подпись на цветном фоне",L"Add a caption on a colored background",L"Text mit farbigem Hintergrund einfügen",L"Añade texto sobre un fondo de color",L"Ajoutez du texte sur un fond coloré",L"添加带有色背景的文字"},
        {L"Каждый щелчок добавляет следующий номер",L"Click in order to number each step",L"Schritte der Reihe nach anklicken",L"Haz clic en orden para numerar los pasos",L"Cliquez dans l’ordre pour numéroter les étapes",L"依次单击即可自动编号"},
        {L"Щёлкните для выбора файла или нажмите Ctrl + V",L"Click to choose a file or press Ctrl + V",L"Datei wählen oder Ctrl + V drücken",L"Elige un archivo o pulsa Ctrl + V",L"Choisissez un fichier ou faites Ctrl + V",L"单击选择文件或按 Ctrl + V"},
        {L"Выберите образец и закрасьте им участок",L"Pick a source, then drag over the destination",L"Quelle wählen, dann über das Ziel ziehen",L"Elige el origen y arrastra sobre el destino",L"Choisissez la source puis tracez la zone cible",L"先选择源点，再拖动涂抹目标区域"},
        {L"Щёлкните, чтобы поставить эмодзи",L"Click to place an emoji",L"Emoji per Klick einfügen",L"Haz clic para añadir un emoji",L"Cliquez pour placer un émoji",L"单击放置表情"},
        {L"Покажите, куда нажать на снимке",L"Show where to click on the capture",L"Klickposition im Bild zeigen",L"Indica dónde hacer clic",L"Montrez où cliquer sur la capture",L"标出应单击的位置"},
        {L"Выделите важную строку цветом",L"Highlight a line of text in color",L"Eine Textzeile farbig markieren",L"Resalta una línea de texto",L"Surlignez une ligne de texte",L"用颜色突出显示一行文字"},
        {L"Закрасьте лишнюю деталь цветом фона",L"Paint over a detail with the background color",L"Detail mit Hintergrundfarbe überdecken",L"Cubre un detalle con el color del fondo",L"Recouvrez un détail avec la couleur du fond",L"用背景色覆盖多余细节"},
        {L"Смягчите детали на выбранном участке",L"Soften details in the selected area",L"Details im Bereich weichzeichnen",L"Suaviza los detalles de la zona",L"Atténuez les détails de la zone",L"柔化所选区域内的细节"},
        {L"Превратите фрагмент в мозаику",L"Turn the selected area into a mosaic",L"Bereich als Mosaik darstellen",L"Aplica un mosaico a la zona",L"Appliquez une mosaïque à la zone",L"将局部变为马赛克"},
        {L"Увеличьте текст или значок на снимке",L"Enlarge small text or an icon",L"Kleinen Text oder ein Symbol vergrößern",L"Amplía un texto o icono pequeño",L"Agrandissez un texte ou une icône",L"放大小字或图标"},
        {L"Оставьте деталь яркой и затемните остальное",L"Keep a detail bright and dim the rest",L"Bereich betonen und Umgebung abdunkeln",L"Destaca una zona y oscurece el resto",L"Mettez une zone en lumière et assombrissez le reste",L"突出目标区域，调暗周围部分"},
        {L"Пояснения при захвате",L"Capture tips",L"Aufnahmetipps",L"Consejos de captura",L"Conseils de capture",L"截图提示"},
        {L"Подсказки у рамки и примеры инструментов при наведении",L"Selection hints and tool examples on hover",L"Hinweise am Rahmen und Werkzeugbeispiele",L"Ayuda en el marco y ejemplos al pasar el puntero",L"Aide à la sélection et exemples au survol",L"选区提示和工具悬停示例"},
        {L"Удерживайте пробел для разметки",L"Hold Space on release to annotate",L"Beim Loslassen Leertaste für Markierungen halten",L"Mantén Espacio al soltar para anotar",L"Maintenez Espace en relâchant pour annoter",L"松开鼠标时按住空格以标注"},
        {L"Enter — готово",L"Enter to finish",L"Enter zum Bestätigen",L"Intro para terminar",L"Entrée pour terminer",L"回车确认"},
        {L"R — предыдущая область",L"R for previous area",L"R für letzten Bereich",L"R para la zona anterior",L"R pour la zone précédente",L"R 恢复上次选区"},
        {L"Добавить выбранные в избранное",L"Favorite all",L"Alle zu Favoriten",L"Marcar todos como favoritos",L"Tout ajouter aux favoris",L"全部加入收藏"},
        {L"Убрать выбранные из избранного",L"Remove selection from favorites",L"Aus Favoriten entfernen",L"Quitar selección de favoritos",L"Retirer la sélection des favoris",L"从收藏中移除所选项"},
        {L"Копировать пути",L"Copy paths",L"Pfade kopieren",L"Copiar rutas",L"Copier les chemins",L"复制路径"},
        {L"Открыть файл",L"Open file",L"Datei öffnen",L"Abrir archivo",L"Ouvrir le fichier",L"打开文件"},
        {L"Ещё действия",L"More actions",L"Weitere Aktionen",L"Más acciones",L"Autres actions",L"更多操作"},
        {L"Выделить область",L"Capture a region",L"Bereich aufnehmen",L"Capturar una región",L"Capturer une zone",L"截取区域"},
        {L"Копировать файлы",L"Copy files",L"Dateien kopieren",L"Copiar archivos",L"Copier les fichiers",L"复制文件"},
        {L"Настройка или задача, например «убрать надпись»",L"Setting or task, e.g. “remove text”",L"Einstellung oder Werkzeug, z. B. „Text“",L"Ajuste o herramienta, por ejemplo «Texto»",L"Réglage ou outil, par exemple « Texte »",L"搜索设置或工具，例如“文字”"},
        {L"Перетаскивайте значки вверху",L"Drag the icons above",L"Symbole oben ziehen",L"Arrastra los iconos de arriba",L"Déplacez les icônes en haut",L"拖动上方图标"},
    };
    _Static_assert(ARRAYSIZE(lines)==GUIDE_DRAG,"Update localized help for new tools");
    return id>=1&&id<=GUIDE_DRAG?lines[id-1][currentLanguage]:L"";
}
static LPCWSTR toolKey(int id){
    switch(id){
    case 1:return L"S";case 4:return L"V";case 8:return L"A";case 9:return L"P";
    case 10:return L"T";case 18:return L"E";case 19:return L"B";default:return L"";
    }
}

static LPCWSTR toolAliases(int tool){
    switch(tool){
    case 1:return L"рамка обрезать выделить часть экрана обрезка crop capture region frame";
    case 2:return L"круг круглый снимок circle round";
    case 3:return L"контур обвести от руки lasso";
    case 4:return L"передвинуть переместить объект скопировать дубликат move duplicate";
    case 5:return L"квадрат обвести рамка square frame";
    case 6:return L"круг обвести circle";
    case 7:return L"подчеркнуть черта underline";
    case 8:return L"показать куда нажать указать указатель point click";
    case 9:return L"нарисовать от руки рисовать draw";
    case 10:case 11:return L"подписать написать надпись добавить текст комментарий caption label";
    case 12:return L"пронумеровать шаги цифры инструкция порядок steps numbers guide";
    case 13:return L"вставить картинку логотип фото paste picture logo";
    case 14:return L"ретушь клонировать скопировать фрагмент duplicate part retouch";
    case 15:return L"смайл смайлик smile";
    case 16:return L"указатель мыши показать клик mouse click";
    case 17:return L"выделить текст цветом маркером highlight text";
    case 18:return L"стереть удалить убрать надпись объект лишнее ретушь erase remove text";
    case 19:return L"размыть фон лицо замылить blur face";
    case 20:return L"пиксели мозаика лицо mosaic pixelate";
    case 21:return L"увеличение увеличить мелкий текст zoom enlarge";
    case 22:return L"затемнение затемнить фон внимание фокус spotlight dim background";
    default:return L"";
    }
}
