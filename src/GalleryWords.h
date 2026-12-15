#pragma once
enum { GJ_OPTIONS,GJ_TEXT,GJ_NAME,GJ_EXPORT,GJ_OFF,GJ_DAYS,GJ_CONFIRM,GJ_ERRORS };
static LPCWSTR gj(int key){
    static const WCHAR *const words[][6]={
        {L"Поиск и хранение",L"Search and retention",L"Suche und Aufbewahrung",L"Búsqueda y conservación",L"Recherche et conservation",L"搜索和保留"},
        {L"Искать и по тексту (OCR)",L"Include text (OCR)",L"Auch Text suchen (OCR)",L"Incluir texto (OCR)",L"Inclure le texte (OCR)",L"包含文字 (OCR)"},
        {L"Искать только по имени",L"File names only",L"Nur Dateinamen",L"Solo nombres",L"Noms uniquement",L"仅文件名"},
        {L"Экспорт копий…",L"Export copies…",L"Kopien exportieren…",L"Exportar copias…",L"Exporter des copies…",L"导出副本…"},
        {L"Автоочистка выключена",L"Auto cleanup off",L"Bereinigung aus",L"Limpieza desactivada",L"Nettoyage désactivé",L"关闭自动清理"},
        {L"В Корзину через %d дн.",L"Recycle after %d days",L"Nach %d Tagen in den Papierkorb",L"Papelera tras %d días",L"Corbeille après %d jours",L"%d 天后移至回收站"},
        {L"Перемещать снимки ShareY в Корзину через %d дн.? Только для снимков, сохранённых с включённой очисткой. Избранное и изменённые файлы останутся.",
         L"Recycle ShareY captures after %d days? Only captures saved with cleanup enabled qualify. Favorites and modified files are kept.",
         L"Aufnahmen nach %d Tagen in den Papierkorb? Nur bei aktiver Bereinigung gespeicherte Bilder. Favoriten und geänderte Dateien bleiben.",
         L"¿Enviar a la papelera tras %d días? Solo capturas con limpieza activa. Se conservan favoritos y archivos modificados.",
         L"Placer les captures dans la corbeille après %d jours ? Seulement celles enregistrées avec le nettoyage actif. Favoris et fichiers modifiés conservés.",
         L"%d 天后移至回收站？仅适用于启用清理时保存的截图。保留收藏和修改过的文件。"},
        {L"Ошибок",L"Errors",L"Fehler",L"Errores",L"Erreurs",L"错误"}
    };
    return words[key][currentLanguage];
}
enum { GW_ALL,GW_FAV,GW_SETS,GW_ANY,GW_PIC,GW_GIF,GW_VID,GW_FIND,GW_WAIT,GW_NONE,GW_STAR,GW_UNSTAR,GW_ADD,GW_CREATE,GW_REMOVE,GW_DROP,GW_CONFIRM,GW_SAVE,GW_OPEN,GW_FOLDER,GW_DISCONNECT,GW_ERR,GW_HINT,GW_ACROSS,GW_EMPTY,GW_BROWSE,GW_TITLE,GW_ON,GW_RELOAD,
       GW_SEND,GW_CLOUD,GW_PICK,GW_SYNC,GW_COPIED,GW_INCOMPLETE,GW_COPY,GW_MANY,GW_CLIP,GW_SELECT,GW_UNSELECT,GW_OCR,GW_TEXT,GW_LOCAL,GW_OCR_HINT,GW_CLOUD_HINT };
static LPCWSTR gw(int key){
    static LPCWSTR const strings[][LANG_COUNT]={
        {L"Все снимки",L"All captures",L"Alle Aufnahmen",L"Capturas",L"Captures",L"全部截图"},
        {L"Избранное",L"Favorites",L"Favoriten",L"Favoritos",L"Favoris",L"收藏"},
        {L"Подборки",L"Collections",L"Sammlungen",L"Colecciones",L"Collections",L"合集"},
        {L"Все",L"All",L"Alle",L"Todo",L"Tout",L"全部"},
        {L"Изображения",L"Images",L"Bilder",L"Imágenes",L"Images",L"图片"},
        {L"GIF",L"GIF",L"GIF",L"GIF",L"GIF",L"GIF"},
        {L"Видео",L"Video",L"Video",L"Vídeo",L"Vidéo",L"视频"},
        {L"Имя или приложение",L"Find name or app",L"Name oder App suchen",L"Buscar nombre o app",L"Nom ou application",L"搜索文件名或应用"},
        {L"Загрузка…",L"Loading…",L"Laden…",L"Cargando…",L"Chargement…",L"加载中…"},
        {L"Ничего не найдено",L"No results",L"Keine Ergebnisse",L"Sin resultados",L"Aucun résultat",L"无结果"},
        {L"Добавить в избранное",L"Add to favorites",L"Als Favorit markieren",L"Añadir a favoritos",L"Ajouter aux favoris",L"加入收藏"},
        {L"Убрать из избранного",L"Remove from favorites",L"Aus Favoriten entfernen",L"Quitar de favoritos",L"Retirer des favoris",L"取消收藏"},
        {L"В подборку",L"Add to collection",L"Zur Sammlung",L"Añadir a colección",L"À la collection",L"加入合集"},
        {L"Новая подборка",L"New collection",L"Neue Sammlung",L"Nueva colección",L"Nouvelle collection",L"新建合集"},
        {L"Убрать из подборки",L"Remove from collection",L"Aus Sammlung entfernen",L"Quitar de colección",L"Retirer de la collection",L"移出合集"},
        {L"Удалить подборку",L"Delete collection",L"Sammlung löschen",L"Eliminar colección",L"Supprimer la collection",L"删除合集"},
        {L"Удалить подборку? Файлы останутся на диске.",L"Delete collection? Files stay on disk.",L"Sammlung löschen? Dateien bleiben erhalten.",L"¿Eliminar colección? Se conservan los archivos.",L"Supprimer la collection ? Les fichiers seront conservés.",L"删除合集？文件将保留。"},
        {L"Создать",L"Create",L"Erstellen",L"Crear",L"Créer",L"创建"},
        {L"В хронологии",L"Show in timeline",L"In der Zeitleiste",L"Ver en cronología",L"Voir la chronologie",L"在时间线上显示"},
        {L"Подключить папку…",L"Add folder…",L"Ordner hinzufügen…",L"Añadir carpeta…",L"Ajouter un dossier…",L"添加文件夹…"},
        {L"Отключить папку",L"Disconnect folder",L"Ordner trennen",L"Desconectar carpeta",L"Déconnecter le dossier",L"断开文件夹"},
        {L"Проверьте локальный путь и доступ к профилю галереи.",L"Check the local path and gallery profile permissions.",L"Lokalen Pfad und Profilzugriff prüfen.",L"Comprueba la ruta local y el acceso al perfil.",L"Vérifiez le chemin et l’accès au profil.",L"请检查本地路径和图库权限。"},
        {L"Отметьте снимок звёздочкой или нажмите F",L"Click the star on a capture or press F",L"Mit Stern oder F markieren",L"Marca con estrella o pulsa F",L"Cliquez sur l’étoile ou appuyez sur F",L"点击星标或按 F"},
        {L"Выбрано",L"Selected",L"Ausgewählt",L"Selección",L"Sélection",L"已选择"},
        {L"Выделите снимки и добавьте их в подборку",L"Select captures and add them to a collection",L"Aufnahmen auswählen und zur Sammlung hinzufügen",L"Selecciona capturas para añadirlas a una colección",L"Sélectionnez des captures pour créer une collection",L"选择截图并添加至合集"},
        {L"Перейти к дате",L"Go to date",L"Zum Datum",L"Ir a fecha",L"Aller à la date",L"转到日期"},
        {L"Галерея",L"Gallery",L"Galerie",L"Galería",L"Galerie",L"图库"},
        {L"Показывать галерею",L"Show gallery",L"Galerie anzeigen",L"Mostrar galería",L"Afficher la galerie",L"显示图库"},
        {L"Обновить галерею",L"Refresh gallery",L"Galerie aktualisieren",L"Actualizar galería",L"Actualiser la galerie",L"刷新图库"},
        {L"В папку…",L"To folder…",L"In Ordner…",L"A carpeta…",L"Dossier…",L"到文件夹…"},
        {L"Копировать в папку…",L"Copy to folder…",L"In Ordner kopieren…",L"Copiar a carpeta…",L"Copier vers un dossier…",L"复制到文件夹…"},
        {L"Выберите папку для копий",L"Choose a folder for the copies",L"Zielordner für Kopien wählen",L"Elige una carpeta para las copias",L"Choisissez un dossier pour les copies",L"选择副本存放位置"},
        {L"Выберите папку облачного приложения или сетевой диск. За синхронизацию отвечает приложение облака.",L"Choose a cloud folder or a network drive. Your cloud app handles synchronization.",L"Cloud-Ordner oder Netzlaufwerk wählen. Die Cloud-App synchronisiert die Dateien.",L"Elige una carpeta de nube o unidad de red. La aplicación de nube sincroniza los archivos.",L"Choisissez un dossier cloud ou un lecteur réseau. Votre application cloud assure la synchronisation.",L"选择云盘文件夹或网络驱动器。云盘应用负责同步。"},
        {L"Скопировано",L"Copied",L"Kopiert",L"Copiados",L"Copiés",L"已复制"},
        {L"Копирование не завершено. Проверьте файлы в выбранной папке.",L"Copy incomplete. Check the selected folder.",L"Kopie unvollständig. Bitte den Zielordner prüfen.",L"Copia incompleta. Revisa la carpeta elegida.",L"Copie incomplète. Vérifiez le dossier sélectionné.",L"复制未完成。请检查所选文件夹。"},
        {L"Скопировать",L"Copy here",L"Hierher kopieren",L"Copiar aquí",L"Copier ici",L"复制到这里"},
        {L"Проверьте размер и количество файлов перед копированием.",L"Check the total size and file count before copying.",L"Bitte Größe und Dateianzahl vor dem Kopieren prüfen.",L"Comprueba el tamaño y el número de archivos antes de copiar.",L"Vérifiez la taille et le nombre de fichiers avant de copier.",L"复制前请确认文件总大小和数量。"},
        {L"Копировать",L"Copy",L"Kopieren",L"Copiar",L"Copier",L"复制"},
        {L"Выделить",L"Select",L"Auswählen",L"Seleccionar",L"Sélectionner",L"选择"},
        {L"Снять выделение",L"Deselect",L"Auswahl aufheben",L"Deseleccionar",L"Désélectionner",L"取消选择"},
        {L"Распознать текст (OCR)…",L"Recognize text (OCR)…",L"Text erkennen (OCR)…",L"Reconocer texto (OCR)…",L"Reconnaître le texte (OCR)…",L"识别文字 (OCR)…"},
        {L"Текст (OCR)",L"Text (OCR)",L"Text (OCR)",L"Texto (OCR)",L"Texte (OCR)",L"文字 (OCR)"},
        {L"Распознать текст на компьютере",L"Recognize text on this PC",L"Text auf diesem PC erkennen",L"Reconocer texto en este equipo",L"Reconnaître le texte sur ce PC",L"在本机识别文字"},
        {L"Галерея  ›  Отметьте снимок галочкой и нажмите «Текст (OCR)»",L"Gallery  ›  Check an image and choose Text (OCR)",L"Galerie  ›  Bild markieren und Text (OCR) wählen",L"Galería  ›  Marca una imagen y pulsa Texto (OCR)",L"Galerie  ›  Cochez une image et choisissez Texte (OCR)",L"图库  ›  勾选一张图片并点击文字 (OCR)"},
        {L"Галерея  ›  Отметьте файлы и нажмите «В папку…»",L"Gallery  ›  Check files and choose To folder…",L"Galerie  ›  Dateien markieren und In Ordner… wählen",L"Galería  ›  Marca archivos y pulsa A carpeta…",L"Galerie  ›  Cochez les fichiers et choisissez Dossier…",L"图库  ›  勾选文件并点击到文件夹…"},
    };
    return strings[key][currentLanguage<LANG_COUNT?currentLanguage:1];
}
static LPCWSTR alPeriodName(int index){
    static const LPCWSTR labels[][6]={
        {L"Всё время",L"All dates",L"Alle Zeiträume",L"Todo el tiempo",L"Toutes les dates",L"所有日期"},
        {L"Сегодня",L"Today",L"Heute",L"Hoy",L"Aujourd'hui",L"今天"},
        {L"Последние 7 дней",L"Last 7 days",L"Letzte 7 Tage",L"Últimos 7 días",L"7 derniers jours",L"最近 7 天"},
        {L"Последние 30 дней",L"Last 30 days",L"Letzte 30 Tage",L"Últimos 30 días",L"30 derniers jours",L"最近 30 天"},
        {L"Сбросить фильтры",L"Reset filters",L"Filter zurücksetzen",L"Restablecer filtros",L"Réinitialiser les filtres",L"重置筛选条件"}
    };
    return labels[index][currentLanguage<LANG_COUNT?currentLanguage:1];
}
static void alDateLabel(WCHAR *out,int cap,int date,BOOL month){
    SYSTEMTIME st={0};st.wYear=date/10000;st.wMonth=(date/100)%100;st.wDay=max(1,date%100);
    LPCWSTR locale=languageTags[currentLanguage];
    if(!GetDateFormatEx(locale,0,&st,month?L"MMMM yyyy":date%100?L"d MMMM yyyy, dddd":L"MMMM yyyy",out,cap,NULL))
        StringCchPrintfW(out,cap,L"%04d-%02d",st.wYear,st.wMonth);
    CharUpperBuffW(out,1);
}
