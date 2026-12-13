#pragma once
enum { LOOK_FONTS=14,LOOK_SHAPE,LOOK_ICONS,LOOK_THEMES };
enum { LOOK_COLOR_LABEL,LOOK_BAR_LABEL,LOOK_FONT_LABEL,LOOK_SHAPE_LABEL,LOOK_ICON_LABEL,
       LOOK_CONTENT,LOOK_SAMPLE,LOOK_HOVER,LOOK_NORMAL,LOOK_POINT,LOOK_ACTIVE,LOOK_DIGITS,LOOK_WITH_TEXT,LOOK_NO_TEXT,LOOK_CUSTOM,LOOK_AUTO,LOOK_RESTORE,LOOK_GALLERY,LOOK_COMPARE,LOOK_USE,LOOK_VALUES,LOOK_HOLD,LOOK_HOLD_TIP };
static LPCWSTR appearanceWord(int index){
    static const LPCWSTR words[][LANG_COUNT]={
        {L"Тема и цвета",L"Theme and colours",L"Design und Farben",L"Tema y colores",L"Thème et couleurs",L"主题和颜色"},
        {L"Шапка окна",L"Title bar",L"Titelleiste",L"Barra de título",L"Barre de titre",L"标题栏"},
        {L"Язык и шрифты",L"Language and fonts",L"Sprache und Schrift",L"Idioma y fuentes",L"Langue et polices",L"语言和字体"},
        {L"Масштаб и форма",L"Scale and shape",L"Größe und Form",L"Escala y forma",L"Échelle et forme",L"缩放和形状"},
        {L"Значки и боковая панель",L"Icons and sidebar",L"Symbole und Seitenleiste",L"Iconos y barra lateral",L"Icônes et volet latéral",L"图标和侧栏"},
        {L"Содержимое шапки",L"Title bar content",L"Inhalt der Titelleiste",L"Contenido de la barra",L"Contenu du titre",L"标题栏内容"},
        {L"Как выглядят кнопки",L"Button examples",L"Beispiele für Schaltflächen",L"Ejemplos de botones",L"Exemples de boutons",L"按钮示例"},
        {L"Наведите для просмотра. Нажмите для выбора.",L"Hover to preview. Click to apply.",L"Zeigen für Vorschau, klicken zum Übernehmen.",L"Pasa el ratón para ver y pulsa para elegir.",L"Survolez pour voir, cliquez pour appliquer.",L"悬停预览，点击应用。"},
        {L"Обычная",L"Default",L"Normal",L"Normal",L"Normal",L"默认"},
        {L"При наведении",L"Hover",L"Bei Mauszeiger",L"Al pasar el ratón",L"Au survol",L"悬停"},
        {L"Выбранная",L"Selected",L"Ausgewählt",L"Seleccionado",L"Sélectionné",L"已选择"},
        {L"Аа Бб Вв Ёё  ·  Aa Bb Cc  ·  0123456789",L"Aa Bb Cc Dd Ee  ·  0123456789",L"Aa Ää Öö Üü ß  ·  0123456789",L"Aa Ññ Áá Éé  ·  0123456789",L"Aa Àà Éé Çç Œœ  ·  0123456789",L"屏幕截图  ·  Aa Bb Cc  ·  0123456789"},
        {L"С подписями",L"With labels",L"Mit Beschriftung",L"Con etiquetas",L"Avec libellés",L"显示标签"},
        {L"Без подписей",L"Icons only",L"Nur Symbole",L"Solo iconos",L"Icônes seules",L"仅图标"},
        {L"Настраиваемые",L"Custom",L"Benutzerdefiniert",L"Personalizados",L"Personnalisés",L"自定义"},
        {L"Форма из темы",L"Using theme shape",L"Form des Designs",L"Forma del tema",L"Forme du thème",L"使用主题形状"},
        {L"Вернуть форму из темы",L"Restore theme shape",L"Designform wiederherstellen",L"Restaurar forma del tema",L"Rétablir la forme du thème",L"恢复主题形状"},
        {L"Галерея тем",L"Theme gallery",L"Designgalerie",L"Galería de temas",L"Galerie de thèmes",L"主题库"},
        {L"Наведите, чтобы примерить тему",L"Hover to preview a theme",L"Vorschau per Mauszeiger",L"Pasa el cursor para probar",L"Survolez pour voir le thème",L"悬停预览主题"},
        {L"Нажмите, чтобы применить",L"Click to apply",L"Zum Anwenden klicken",L"Pulsa para aplicar",L"Cliquez pour appliquer",L"点击应用"},
        {L"Значения",L"Values",L"Werte",L"Valores",L"Valeurs",L"数值"},
        {L"До",L"Before",L"Vorher",L"Antes",L"Avant",L"之前"},
        {L"Удерживайте кнопку или пробел, чтобы увидеть исходный вид",L"Hold this button or Space to see the initial appearance",L"Gedrückt halten oder Leertaste für die ursprüngliche Ansicht",L"Mantén pulsado o usa Espacio para ver el aspecto inicial",L"Maintenez ce bouton ou Espace pour voir le style initial",L"按住按钮或空格键查看原始外观"}
    };
    return words[index][currentLanguage];
}
static BOOL appearanceChild(int page){
    return page==8||page==9||(page>=LOOK_FONTS&&page<=LOOK_THEMES);
}
enum { OPEN_THEMES=910, THEME_TILE=911 };
static BOOL themeTile(int id){return id>=THEME_TILE&&id<THEME_TILE+THEME_COUNT;}
static BOOL captionChoice(int id){return id>=CAPSTYLE&&id<CAPSTYLE+9;}
