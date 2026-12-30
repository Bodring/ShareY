#pragma once
enum {
    VW_CLICKS, VW_SILENT, VW_PROFILES, VW_DISCARD, VW_SAVE,
    VW_BOTH, VW_DIM, VW_FRAME, VW_HIDDEN, VW_DISCARD_PROMPT,
    VW_PREPARE, VW_WAIT, VW_MUTE, VW_HIDE, VW_KEYS
};
static LPCWSTR recordWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Подсветка кликов мыши", L"Highlight mouse clicks", L"Mausklicks hervorheben", L"Resaltar clics del ratón", L"Surligner les clics de souris", L"高亮鼠标点击"},
        {L"GIF без звука", L"Silent GIF", L"GIF ohne Ton", L"GIF sin sonido", L"GIF sans son", L"无声 GIF"},
        {L"Профили записи", L"Recording presets", L"Aufnahmeprofile", L"Perfiles de grabación", L"Profils d’enregistrement", L"录制预设"},
        {L"Отменить запись", L"Discard recording", L"Aufnahme verwerfen", L"Descartar grabación", L"Supprimer l’enregistrement", L"放弃录制"},
        {L"Сохранение записи…", L"Saving recording…", L"Aufnahme wird gespeichert…", L"Guardando grabación…", L"Enregistrement en cours…", L"正在保存录制内容…"},
        {L"Микрофон и система", L"Mic and system", L"Mikrofon und System", L"Micrófono y sistema", L"Micro et système", L"麦克风和系统"},
        {L"Затемнение", L"Dimming", L"Abdunkeln", L"Atenuar", L"Assombrir", L"暗化"},
        {L"Рамка", L"Border", L"Rahmen", L"Borde", L"Cadre", L"边框"},
        {L"без курсора", L"no cursor", L"ohne Zeiger", L"sin cursor", L"sans curseur", L"无指针"},
        {L"Завершить запись без сохранения? Все её части будут удалены.", L"Discard this recording and delete all its segments?", L"Aufnahme verwerfen und alle ihre Teile löschen?", L"¿Descartar la grabación y eliminar todos sus segmentos?", L"Abandonner cet enregistrement et supprimer toutes ses parties ?", L"放弃此录制并删除全部片段？"},
        {L"Подготовка записи", L"Preparing recording", L"Aufnahme vorbereiten", L"Preparando grabación", L"Préparation de l’enregistrement", L"正在准备录制"},
        {L"До старта", L"Starting in", L"Start in", L"Comienza en", L"Début dans", L"倒计时"},
        {L"Звук MP4", L"MP4 audio", L"MP4-Ton", L"Audio MP4", L"Audio du MP4", L"MP4 声音"},
        {L"без кликов", L"no clicks", L"ohne Klicks", L"sin clics", L"sans clics", L"无点击"},
        {L"Enter — сохранить    Esc — отменить", L"Enter to save    Esc to cancel", L"Enter speichert    Esc bricht ab", L"Enter guarda    Esc cancela", L"Entrée pour enregistrer    Échap pour annuler", L"Enter 保存    Esc 取消"}
    };
    return labels[id][currentLanguage];
}
