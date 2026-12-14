#pragma once
enum { COUNTDOWN_KEY=734 };
enum { CHOOSE_MONITOR=118, MULTI_REGION, SCROLL_REGION, SHOT_DELAY, CANCEL_SHOT, NO_REGION, DISPLAY_CHANGED, NO_DELAY, PLAIN_SCROLL };
static LPCWSTR captureLabel(UINT cmd){
    static const LPCWSTR text[][LANG_COUNT]={
        {L"Выбрать монитор…",L"Choose monitor…",L"Monitor auswählen…",L"Elegir monitor…",L"Choisir un écran…",L"选择显示器…"},
        {L"Несколько областей",L"Multiple regions",L"Mehrere Bereiche",L"Varias regiones",L"Plusieurs zones",L"多个区域"},
        {L"Снимок с прокруткой",L"Scrolling capture",L"Scrollaufnahme",L"Captura con desplazamiento",L"Capture avec défilement",L"滚动截图"},
        {L"Задержка снимка…",L"Capture delay…",L"Aufnahmeverzögerung…",L"Retardo de captura…",L"Délai de capture…",L"截图延迟…"},
        {L"Отменить отсчёт",L"Cancel countdown",L"Countdown abbrechen",L"Cancelar cuenta atrás",L"Annuler le décompte",L"取消倒计时"},
        {L"Сначала сделайте прямоугольный снимок области.",L"Capture a rectangular region first.",L"Zuerst einen rechteckigen Bereich aufnehmen.",L"Primero captura una región rectangular.",L"Capturez d’abord une zone rectangulaire.",L"请先截取矩形区域。"},
        {L"Изменилась конфигурация мониторов. Выберите область заново.",L"Display layout changed. Select again.",L"Bildschirme geändert. Erneut auswählen.",L"Las pantallas cambiaron. Vuelve a seleccionar.",L"Écrans modifiés. Sélectionnez à nouveau.",L"显示器配置已更改，请重新选择。"},
        {L"Без задержки",L"No delay",L"Ohne Verzögerung",L"Sin retardo",L"Sans délai",L"无延迟"},
        {L"Для прокрутки выделите прямоугольник без разметки",L"Select a plain rectangle for scrolling",L"Rechteck ohne Markierungen wählen",L"Selecciona un rectángulo sin marcas",L"Sélectionnez un rectangle sans annotation",L"滚动截图请选择无标注的矩形"},
        {L"Скопировать текст последнего снимка",L"Copy text from last screenshot",L"Text der letzten Aufnahme kopieren",L"Copiar texto de la última captura",L"Copier le texte de la dernière capture",L"复制上次截图的文字"},
        {L"Повторить область",L"Repeat region",L"Bereich erneut aufnehmen",L"Repetir región",L"Répéter la zone",L"重复截取区域"}
    };
    return text[cmd==SY_OCR?9:cmd==SY_REPEAT?10:cmd-CHOOSE_MONITOR][currentLanguage];
}
