#pragma once
// Failure codes are also the worker's exit status for quick copy.
enum { OCR_TITLE, OCR_LANGUAGE, OCR_READING, OCR_COPY, OCR_COPIED, OCR_CLOSE,
       OCR_EMPTY, OCR_FAILED, OCR_UNAVAILABLE, OCR_BUSY, OCR_NO_FILE, OCR_TIMEOUT, OCR_CHANGED };
static inline LPCWSTR ocrLabel(unsigned language,unsigned key){
    static const LPCWSTR labels[][6]={
        {L"Распознать текст",L"Recognize text",L"Text erkennen",L"Reconocer texto",L"Reconnaître le texte",L"识别文字"},
        {L"Язык текста",L"Text language",L"Textsprache",L"Idioma del texto",L"Langue du texte",L"文字语言"},
        {L"Распознавание…",L"Recognizing…",L"Erkennung…",L"Reconociendo…",L"Reconnaissance…",L"识别中…"},
        {L"Копировать текст",L"Copy text",L"Text kopieren",L"Copiar texto",L"Copier le texte",L"复制文字"},
        {L"Скопировано",L"Copied",L"Kopiert",L"Copiado",L"Copié",L"已复制"},
        {L"Закрыть",L"Close",L"Schließen",L"Cerrar",L"Fermer",L"关闭"},
        {L"Текст не найден. Попробуйте другой язык.",L"No text found. Try another language.",L"Kein Text gefunden. Andere Sprache versuchen.",L"No se encontró texto. Prueba otro idioma.",L"Aucun texte. Essayez une autre langue.",L"未找到文字，请尝试其他语言。"},
        {L"Не удалось распознать изображение.",L"Could not recognize the image.",L"Bild konnte nicht erkannt werden.",L"No se pudo reconocer la imagen.",L"Impossible de lire cette image.",L"无法识别图像。"},
        {L"Установите языковой пакет с распознаванием текста в параметрах Windows.",L"Install a language with OCR in Windows Settings.",L"Bitte eine Sprache mit OCR in Windows installieren.",L"Instala un idioma con OCR en Windows.",L"Installez une langue avec OCR dans Windows.",L"请在 Windows 设置中安装带 OCR 的语言包。"},
        {L"Буфер обмена занят.",L"Clipboard unavailable.",L"Zwischenablage nicht verfügbar.",L"Portapapeles no disponible.",L"Presse-papiers indisponible.",L"剪贴板不可用。"},
        {L"Сначала сохраните снимок на диск.",L"Save a screenshot to disk first.",L"Speichern Sie zuerst eine Aufnahme.",L"Primero guarda una captura.",L"Enregistrez d’abord une capture.",L"请先保存截图。"},
        {L"Время распознавания истекло.",L"Recognition timed out.",L"Zeitüberschreitung bei der Erkennung.",L"Se agotó el tiempo de reconocimiento.",L"Délai de reconnaissance dépassé.",L"识别超时。"},
        {L"Буфер обмена изменился. Повторите копирование.",L"Clipboard changed. Try copying again.",L"Zwischenablage geändert. Erneut kopieren.",L"El portapapeles cambió. Vuelve a copiar.",L"Presse-papiers modifié. Réessayez la copie.",L"剪贴板已更改。请重试。"},
    };
    return labels[key<=OCR_CHANGED?key:OCR_FAILED][language<6?language:1];
}
