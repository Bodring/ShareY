#pragma once
enum { INI_HEADER,INI_IMPORT,INI_EXPORT,INI_INVALID,INI_WRITE,INI_DONE,INI_CONFIRM };
static LPCWSTR iniWord(int index){
    static const LPCWSTR words[][LANG_COUNT]={
        {L"Общие параметры Windows и macOS",L"Shared Windows and macOS settings",L"Gemeinsame Einstellungen für Windows und macOS",L"Ajustes comunes de Windows y macOS",L"Réglages communs à Windows et macOS",L"Windows 和 macOS 共享设置"},
        {L"Импорт INI…",L"Import INI…",L"INI importieren…",L"Importar INI…",L"Importer INI…",L"导入 INI…"},
        {L"Экспорт INI…",L"Export INI…",L"INI exportieren…",L"Exportar INI…",L"Exporter INI…",L"导出 INI…"},
        {L"Не удалось прочитать настройки. Проверьте раздел [Lite] и значения полей. Настройки не изменены.",L"Could not read settings. Check the [Lite] section and field values. No changes were made.",L"Einstellungen nicht lesbar. Abschnitt [Lite] und Werte prüfen. Keine Änderungen.",L"No se pudieron leer los ajustes. Comprueba la sección [Lite] y los valores. No se aplicaron cambios.",L"Lecture impossible. Vérifiez la section [Lite] et les valeurs. Aucun réglage modifié.",L"无法读取设置。请检查 [Lite] 节和字段值。未更改设置。"},
        {L"Не удалось сохранить файл настроек.",L"Could not save the settings file.",L"Einstellungsdatei konnte nicht gespeichert werden.",L"No se pudo guardar el archivo de ajustes.",L"Impossible d’enregistrer le fichier de réglages.",L"无法保存设置文件。"},
        {L"Настройки импортированы",L"Settings imported",L"Einstellungen importiert",L"Ajustes importados",L"Réglages importés",L"已导入设置"},
        {L"Применить общие настройки из файла? Папки, сочетания клавиш и учётные данные останутся прежними.",L"Apply shared settings from this file? Folders, key combinations and credentials will be kept.",L"Gemeinsame Einstellungen übernehmen? Ordner, Tastenkombinationen und Anmeldedaten bleiben erhalten.",L"¿Aplicar ajustes compartidos? Se conservarán las carpetas, las combinaciones de teclas y las credenciales.",L"Appliquer les réglages communs ? Dossiers, combinaisons de touches et identifiants seront conservés.",L"要应用共享设置吗？将保留文件夹、组合键和凭据。"},
    };
    return words[index][currentLanguage];
}
