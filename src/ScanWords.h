#pragma once
enum {
    SW_MASK_COUNT, SW_MASK_NONE, SW_QR_DONE, SW_QR_NONE, SW_OPEN,
    SW_COPY, SW_COPIED, SW_CLOSE, SW_CLIP, SW_CHANGED,
    SW_SCAN, SW_FAILED, SW_SAFETY, SW_LIMIT, SW_MASKED,
    SW_UNSUPPORTED, SW_PICK, SW_LINK_FAIL, SW_SELECT
};
static LPCWSTR scanWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Скрыто элементов", L"Redacted items", L"Geschwärzte Elemente", L"Elementos ocultados", L"Éléments masqués", L"已打码项目"},
        {L"Чувствительные данные не найдены", L"No sensitive data found", L"Keine sensiblen Daten gefunden", L"No se encontraron datos sensibles", L"Aucune donnée sensible trouvée", L"未检测到敏感信息"},
        {L"QR-код скопирован", L"QR code copied", L"QR-Code kopiert", L"Código QR copiado", L"Code QR copié", L"二维码已复制"},
        {L"QR-код не найден.", L"No QR code found.", L"Kein QR-Code gefunden.", L"No se encontró código QR.", L"Aucun code QR trouvé.", L"未找到二维码。"},
        {L"Открыть ссылку", L"Open link", L"Link öffnen", L"Abrir enlace", L"Ouvrir le lien", L"打开链接"},
        {L"Скопировать", L"Copy", L"Kopieren", L"Copiar", L"Copier", L"复制"},
        {L"Скопировано", L"Copied", L"Kopiert", L"Copiado", L"Copié", L"已复制"},
        {L"Закрыть", L"Close", L"Schließen", L"Cerrar", L"Fermer", L"关闭"},
        {L"Не удалось записать результат в буфер обмена.", L"Could not write the result to the clipboard.", L"Ergebnis konnte nicht in die Zwischenablage kopiert werden.", L"No se pudo escribir el resultado en el portapapeles.", L"Impossible d’écrire le résultat dans le presse-papiers.", L"无法将结果写入剪贴板。"},
        {L"Буфер обмена изменился. Повторите копирование.", L"Clipboard changed. Copy again.", L"Zwischenablage wurde geändert. Bitte erneut kopieren.", L"El portapapeles cambió. Vuelve a copiar.", L"Le presse-papiers a changé. Veuillez recopier.", L"剪贴板已更改，请重新复制。"},
        {L"Сканирование…", L"Scanning…", L"Wird gescannt…", L"Escaneando…", L"Analyse…", L"正在扫描…"},
        {L"Не удалось прочитать область", L"Could not read this area", L"Bereich konnte nicht gelesen werden", L"No se pudo leer el área", L"Impossible de lire cette zone", L"无法读取此区域"},
        {L"Проверьте результат перед отправкой", L"Check the result before sharing", L"Vor dem Teilen Ergebnis prüfen", L"Revisa el resultado antes de compartir", L"Vérifiez le résultat avant de partager", L"分享前请检查结果"},
        {L"Слишком много элементов. Выберите меньшую область.", L"Too many items. Select a smaller area.", L"Zu viele Elemente. Kleineren Bereich wählen.", L"Demasiados elementos. Elige un área menor.", L"Trop d’éléments. Réduisez la zone.", L"项目过多，请选择较小的区域。"},
        {L"Часть кода скрыта. Выберите видимый QR-код.", L"Part of the code is hidden. Select a visible QR code.", L"Code teilweise verdeckt. Sichtbaren QR-Code wählen.", L"Parte del código está oculta. Elige un código QR visible.", L"Code en partie masqué. Sélectionnez un QR code visible.", L"二维码部分被遮挡，请选择可见的二维码。"},
        {L"QR-код не содержит поддерживаемого текста", L"No supported text in the QR code", L"Kein unterstützter Text im QR-Code", L"El código QR no tiene texto compatible", L"Le code QR ne contient pas de texte pris en charge", L"二维码中无支持的文本"},
        {L"Выберите код для копирования", L"Choose a code to copy", L"Code zum Kopieren wählen", L"Elige el código que quieres copiar", L"Choisissez un code à copier", L"选择要复制的二维码"},
        {L"Не удалось открыть ссылку", L"Could not open link", L"Link konnte nicht geöffnet werden", L"No se pudo abrir el enlace", L"Impossible d’ouvrir le lien", L"无法打开链接"},
        {L"Выделите область для сканирования", L"Select an area to scan", L"Bereich zum Scannen wählen", L"Elige el área que quieras escanear", L"Sélectionnez une zone à scanner", L"选择扫描区域"}
    };
    return labels[id][currentLanguage];
}
