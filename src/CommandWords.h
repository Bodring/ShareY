#pragma once
enum {
    CW_TITLE, CW_TIP, CW_EMPTY, CW_HELP, CW_LIGHT,
    CW_DARK, CW_MORE, CW_START, CW_CAPTURE, CW_LAST,
    CW_OPEN, CW_REVEAL, CW_EDIT, CW_DISABLED, CW_PAGE,
    CW_RECORD, CW_KEYS, CW_HELP2, CW_ON, CW_VIDEO,
    CW_QR, CW_UPDATE, CW_DELIVER_FILE, CW_DELIVER_CLIP, CW_DELIVER_BOTH
};
static LPCWSTR commandWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Поиск команд и настроек", L"Find commands and settings", L"Befehle und Einstellungen", L"Buscar comandos y ajustes", L"Commandes et réglages", L"搜索命令和设置"},
        {L"Палитра команд · Ctrl+K", L"Command palette · Ctrl+K", L"Befehlspalette · Ctrl+K", L"Paleta de comandos · Ctrl+K", L"Palette de commandes · Ctrl+K", L"命令面板 · Ctrl+K"},
        {L"Ничего не найдено", L"No matches", L"Keine Treffer", L"Sin resultados", L"Aucun résultat", L"未找到匹配项"},
        {L"↑↓ Выбрать     Enter Выполнить     Esc Закрыть", L"↑↓ Select     Enter Run     Esc Close", L"↑↓ Auswählen     Enter Ausführen     Esc Schließen", L"↑↓ Elegir     Intro Ejecutar     Esc Cerrar", L"↑↓ Choisir     Entrée Exécuter     Échap Fermer", L"↑↓ 选择    Enter 执行    Esc 关闭"},
        {L"Включить светлую тему", L"Use light theme", L"Helles Design aktivieren", L"Activar tema claro", L"Activer le thème clair", L"使用浅色主题"},
        {L"Включить тёмную тему", L"Use dark theme", L"Dunkles Design aktivieren", L"Activar tema oscuro", L"Activer le thème sombre", L"使用深色主题"},
        {L"Ещё режимы", L"More modes", L"Weitere Modi", L"Más modos", L"Autres modes", L"更多模式"},
        {L"Сделайте первый снимок", L"Take your first screenshot", L"Ersten Screenshot aufnehmen", L"Haz tu primera captura", L"Faites votre première capture", L"截取第一张屏幕截图"},
        {L"Снимок области", L"Capture region", L"Bereich aufnehmen", L"Capturar región", L"Capturer une zone", L"截取区域"},
        {L"Последний снимок", L"Last screenshot", L"Letzter Screenshot", L"Última captura", L"Dernière capture", L"最近截图"},
        {L"Открыть снимок", L"Open screenshot", L"Screenshot öffnen", L"Abrir captura", L"Ouvrir la capture", L"打开截图"},
        {L"Показать в папке", L"Show in folder", L"Im Ordner zeigen", L"Mostrar en carpeta", L"Afficher dans le dossier", L"在文件夹中显示"},
        {L"Разметить снимок", L"Annotate screenshot", L"Screenshot bearbeiten", L"Anotar captura", L"Annoter la capture", L"标注截图"},
        {L"Сначала завершите текущий сеанс", L"Finish the current session first", L"Zuerst die aktuelle Sitzung beenden", L"Termina la sesión actual", L"Terminez la session en cours", L"请先结束当前会话"},
        {L"Перейти в раздел", L"Go to section", L"Zum Bereich", L"Ir a sección", L"Ouvrir la rubrique", L"前往分区"},
        {L"Записать видео", L"Record video", L"Video aufnehmen", L"Grabar vídeo", L"Enregistrer une vidéo", L"录制视频"},
        {L"Клавиши окна", L"Window shortcuts", L"Fenstertasten", L"Teclas de ventana", L"Raccourcis de fenêtre", L"窗口快捷键"},
        {L"Поиск · История · Настройки · Справка", L"Search · History · Settings · Help", L"Suche · Verlauf · Einstellungen · Hilfe", L"Buscar · Historial · Ajustes · Ayuda", L"Recherche · Historique · Réglages · Aide", L"搜索 · 历史 · 设置 · 帮助"},
        {L"Назначено", L"Active", L"Aktiv", L"Activo", L"Actif", L"已分配"},
        {L"Начать запись GIF", L"Record GIF", L"GIF aufnehmen", L"Grabar GIF", L"Enregistrer un GIF", L"录制 GIF"},
        {L"Сканировать QR-код", L"Scan a QR code", L"QR-Code lesen", L"Escanear QR", L"Lire un code QR", L"扫描二维码"},
        {L"Проверить обновления", L"Check for updates", L"Nach Updates suchen", L"Buscar actualizaciones", L"Rechercher des mises à jour", L"检查更新"},
        {L"Только файл", L"File only", L"Nur Datei", L"Solo archivo", L"Fichier seul", L"仅文件"},
        {L"Только буфер", L"Clipboard only", L"Nur Zwischenablage", L"Solo portapapeles", L"Presse-papiers seul", L"仅剪贴板"},
        {L"Файл и буфер", L"File and clipboard", L"Datei und Ablage", L"Archivo y copia", L"Fichier et copie", L"文件和剪贴板"}
    };
    return labels[id][currentLanguage];
}
enum { OPEN_PALETTE=4260, MORE_CAPTURE, LAST_OPEN,LAST_REVEAL,LAST_EDIT,COMMAND_THEME,COMMAND_QR,COMMAND_UPDATE,KEY_HELP,EMPTY_SHOT,EMPTY_SETTINGS };
static void openCommands(BOOL more);
static BOOL commandsOpen(void);
static void dismissCommands(BOOL restore);
static void commandDispatch(int id);
static LPCWSTR deliveryLabel(const Settings *s){
    return commandWord(!s->v[SAVE]?CW_DELIVER_CLIP:s->v[COPY]?CW_DELIVER_BOTH:CW_DELIVER_FILE);
}

enum {
    KH_PALETTE, KH_LOCAL, KH_GLOBAL, KH_SETTINGS, KH_HISTORY,
    KH_RAIL, KH_PANEL, KH_EDITOR, KH_WAIT, KH_TAKEN,
    KH_WRITING, KH_GALLERY, KH_FAILED
};
static LPCWSTR shortcutWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Команды", L"Commands", L"Befehle", L"Comandos", L"Commandes", L"命令"},
        {L"Поиск здесь", L"Find here", L"Hier suchen", L"Buscar aquí", L"Rechercher ici", L"本页搜索"},
        {L"Найти настройку", L"Find setting", L"Option suchen", L"Buscar ajuste", L"Chercher un réglage", L"查找设置"},
        {L"Общие", L"General", L"Allgemein", L"General", L"Général", L"通用"},
        {L"Назад и вперёд", L"Back and forward", L"Zurück und vor", L"Atrás y adelante", L"Précédent et suivant", L"前进和后退"},
        {L"Боковая панель", L"Sidebar", L"Seitenleiste", L"Panel lateral", L"Volet latéral", L"侧边栏"},
        {L"Меню панели", L"Sidebar menu", L"Seitenmenü", L"Menú lateral", L"Menu latéral", L"侧栏菜单"},
        {L"Подсказки редактора", L"Editor help", L"Editorhilfe", L"Ayuda de edición", L"Aide de l’éditeur", L"编辑器帮助"},
        {L"Ждёт применения", L"Pending", L"Ausstehend", L"Pendiente", L"En attente", L"待应用"},
        {L"Занято", L"In use", L"Belegt", L"En uso", L"Indisponible", L"已占用"},
        {L"Ввод", L"Listening", L"Eingabe", L"Grabando", L"Saisie", L"正在输入"},
        {L"Настройки истории", L"History settings", L"Verlauf einstellen", L"Ajustes de historial", L"Options de l’historique", L"历史设置"},
        {L"Не удалось прочитать историю", L"Can't read history", L"Verlauf nicht lesbar", L"No se leyó el historial", L"Historique inaccessible", L"无法读取历史记录"}
    };
    return labels[id][currentLanguage];
}
