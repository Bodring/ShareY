#pragma once
enum { COLOR_NAME=960, COLOR_SAVE, COLOR_RESTORE, COLOR_USE=965, COLOR_ERASE=970 };
static BOOL colorSlot(int id){return id>=COLOR_USE&&id<COLOR_USE+SAVED_COLORS;}
static BOOL eraseSlot(int id){return id>=COLOR_ERASE&&id<COLOR_ERASE+SAVED_COLORS;}
enum { COL_OWN,COL_RESET,COL_MINE,COL_NAME,COL_SAVE,COL_HINT,COL_PALETTE,COL_DELETE,COL_REPLACE,COL_FULL,COL_REMOVE,COL_RATIO,COL_ADJUST };
static LPCWSTR colorWord(int key){
    static const LPCWSTR names[][LANG_COUNT]={
        {L"Своя палитра",L"Custom palette",L"Eigene Farben",L"Paleta personal",L"Palette personnelle",L"自定义配色"},
        {L"Вернуть цвета темы",L"Restore theme colours",L"Designfarben zurücksetzen",L"Restaurar colores",L"Rétablir les couleurs",L"恢复主题颜色"},
        {L"Мои палитры",L"My palettes",L"Meine Paletten",L"Mis paletas",L"Mes palettes",L"我的配色"},
        {L"Название",L"Name",L"Name",L"Nombre",L"Nom",L"名称"},
        {L"Сохранить",L"Save",L"Speichern",L"Guardar",L"Enregistrer",L"保存"},
        {L"Выберите цвета выше и сохраните их здесь. Для каждого режима есть три места.",L"Choose colours above and save them here. Each mode has three slots.",L"Oben Farben auswählen und hier speichern. Drei Plätze pro Modus.",L"Elige los colores de arriba y guárdalos aquí. Tres espacios por modo.",L"Choisissez vos couleurs puis enregistrez-les ici. Trois places par mode.",L"选择上方的颜色并保存在此处。每种模式可保存三组。"},
        {L"Палитра",L"Palette",L"Palette",L"Paleta",L"Palette",L"配色"},
        {L"Удалить палитру «%s»? Цвета окна останутся прежними.",L"Delete “%s”? Current colours will stay in place.",L"„%s“ löschen? Die aktuellen Farben bleiben erhalten.",L"¿Eliminar «%s»? Los colores actuales se conservarán.",L"Supprimer « %s » ? Les couleurs actuelles seront conservées.",L"删除“%s”？当前颜色将保留。"},
        {L"Заменить цвета палитры «%s» текущими?",L"Replace the colours of “%s”?",L"Farben von „%s“ ersetzen?",L"¿Sustituir los colores de «%s»?",L"Remplacer les couleurs de « %s » ?",L"替换“%s”的颜色？"},
        {L"Три места заняты. Введите имя существующей палитры для замены или удалите одну из палитр.",L"All three slots are full. Enter an existing name to replace it or delete a palette.",L"Alle Plätze sind belegt. Zum Ersetzen einen vorhandenen Namen eingeben oder eine Palette löschen.",L"No hay espacio. Usa un nombre existente o elimina una paleta.",L"Utilisez un nom existant ou supprimez une palette.",L"已满。输入已有名称以替换，或删除一个配色。"},
        {L"Удалить палитру",L"Delete palette",L"Palette löschen",L"Eliminar paleta",L"Supprimer la palette",L"删除配色"},
        {L"Контраст текста",L"Text contrast",L"Textkontrast",L"Contraste del texto",L"Contraste du texte",L"文字对比度"},
        {L"Слабый контраст",L"Low contrast",L"Geringer Kontrast",L"Contraste bajo",L"Contraste faible",L"对比度低"}
    };
    return names[key][currentLanguage];
}

enum { ROLE_SURFACE=4200,ROLE_TINT,ROLE_MODE,ROLE_FIX,ROLE_HEADER };
static BOOL roleButton(int id){return id>=ROLE_SURFACE&&id<=ROLE_MODE;}
enum {
    RW_SURFACE, RW_TINT, RW_MODE, RW_TEXT, RW_MUTED,
    RW_ACCENT, RW_OWN, RW_FIX, RW_UNDO, RW_HEADER,
    RW_AUTO, RW_AA
};
static LPCWSTR roleWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Поверхность", L"Surface", L"Fläche", L"Superficie", L"Surface", L"表面"},
        {L"Линии значков", L"Icon strokes", L"Symbolfarbe", L"Trazo de iconos", L"Trait des icônes", L"图标描边"},
        {L"Цвет значков", L"Icon tint", L"Symbolton", L"Color de iconos", L"Teinte des icônes", L"图标颜色"},
        {L"Как текст", L"Match text", L"Wie Text", L"Como el texto", L"Comme le texte", L"跟随文本"},
        {L"Приглушённый", L"Muted", L"Gedämpft", L"Atenuado", L"Atténué", L"柔和"},
        {L"Акцент", L"Accent", L"Akzent", L"Acento", L"Accent", L"强调色"},
        {L"Свой", L"Custom", L"Eigene Farbe", L"Personalizado", L"Personnalisé", L"自定义"},
        {L"Поправить", L"Fix contrast", L"Korrigieren", L"Corregir", L"Corriger", L"修正"},
        {L"Отменить", L"Undo", L"Rückgängig", L"Deshacer", L"Annuler", L"撤销"},
        {L"Единый фон окна и шапки", L"Match title bar to window", L"Einheitlicher Hintergrund", L"Unificar fondo y título", L"Fond du titre identique", L"标题栏与窗口同色"},
        {L"Авто", L"Auto", L"Auto", L"Auto", L"Auto", L"自动"},
        {L"Контраст", L"Contrast", L"Kontrast", L"Contraste", L"Contraste", L"对比度"}
    };
    return labels[id][currentLanguage];
}
