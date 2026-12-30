#pragma once
enum {
    SC_TITLE, SC_CHAT, SC_DOCS, SC_DEMO, SC_CHAT_INFO,
    SC_DOCS_INFO, SC_DEMO_INFO, SC_GUIDES, SC_WRITES, SC_POINTER,
    SC_RINGS, SC_DETAILS, SC_INI, SC_HINT, SC_CHAT_SUB,
    SC_DOCS_SUB, SC_DEMO_SUB
};
static LPCWSTR scenarioWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Быстрые сценарии", L"Quick presets", L"Schnellprofile", L"Ajustes rápidos", L"Préréglages rapides", L"快速预设"},
        {L"Для чатов и багов", L"Chats and bugs", L"Chats und Fehler", L"Chats y errores", L"Chats et bugs", L"聊天与反馈"},
        {L"Для документации", L"Documentation", L"Dokumentation", L"Documentación", L"Documentation", L"文档"},
        {L"Для демо и видео", L"Demos and video", L"Demos und Video", L"Demos y vídeo", L"Démos et vidéo", L"演示与视频"},
        {L"Авто · файл и буфер", L"Auto · file and clipboard", L"Auto · Datei und Ablage", L"Auto · archivo y copia", L"Auto · fichier et copie", L"自动 · 文件和剪贴板"},
        {L"PNG · лупа и привязка", L"PNG · loupe and snap", L"PNG · Lupe und Raster", L"PNG · lupa y guías", L"PNG · loupe et repères", L"PNG · 放大镜和吸附"},
        {L"MP4 60 fps · GIF 12 fps", L"MP4 60 fps · GIF 12 fps", L"MP4 60 fps · GIF 12 fps", L"MP4 60 fps · GIF 12 fps", L"MP4 60 fps · GIF 12 fps", L"MP4 60 fps · GIF 12 fps"},
        {L"Умные направляющие", L"Smart guides", L"Intelligente Hilfslinien", L"Guías inteligentes", L"Repères dynamiques", L"智能参考线"},
        {L"Теперь снимки будут сохраняться в папке и копироваться в буфер. Применить?", L"Screenshots will now be saved to disk and copied to the clipboard. Apply?", L"Screenshots werden auf dem Datenträger und in der Zwischenablage gespeichert. Anwenden?", L"Las capturas se guardarán en disco y en el portapapeles. ¿Aplicar?", L"Les captures seront enregistrées sur disque et copiées dans le presse-papiers. Appliquer ?", L"截图将同时保存到磁盘和剪贴板。是否应用？"},
        {L"Курсор записи отключён вручную", L"Recording pointer explicitly off", L"Aufnahmezeiger ausgeschaltet", L"Cursor de grabación desactivado", L"Curseur désactivé pour la capture", L"录制指针已手动关闭"},
        {L"Подсвечивать щелчки", L"Highlight clicks", L"Klicks hervorheben", L"Resaltar clics", L"Afficher les clics", L"高亮点击"},
        {L"Путь и состояние", L"Location and status", L"Pfad und Status", L"Ruta y estado", L"Chemin et état", L"路径和状态"},
        {L"Перенос настроек", L"Transfer settings", L"Einstellungen übertragen", L"Transferir ajustes", L"Transférer les réglages", L"传输设置"},
        {L"Личные профили сохранятся", L"Personal profiles are kept", L"Eigene Profile bleiben erhalten", L"Se conservan los perfiles", L"Profils personnels conservés", L"保留个人配置"},
        {L"Сразу · эскиз · щелчки", L"Instant · preview · clicks", L"Sofort · Vorschau · Klicks", L"Rápido · vista · clics", L"Immédiat · aperçu · clics", L"立即 · 预览 · 点击"},
        {L"Редактор · файл и буфер", L"Edit · file and clipboard", L"Editor · Datei und Ablage", L"Editar · archivo y copia", L"Éditer · fichier et copie", L"编辑 · 文件和剪贴板"},
        {L"Курсор и щелчки", L"Pointer and clicks", L"Zeiger und Klicks", L"Cursor y clics", L"Pointeur et clics", L"指针和点击"}
    };
    return labels[id][currentLanguage];
}

enum { SCENARIO=4240,GENERAL_DETAILS=4243,GENERAL_TRANSFER,SMART_GUIDES,CLICK_RINGS };
static BOOL generalDetails,transferDetails,guidePreview;
static BOOL isScenario(int id){return id>=SCENARIO&&id<SCENARIO+3;}
static void scenarioApply(HWND w,int choice);
static void scenarioSettings(Settings *s,int choice){
    if(choice==0||choice==1){
        s->v[QUICK]=choice==0;s->v[COPY]=s->v[SAVE]=1;
        s->v[FMT]=choice==0?2:0;
        if(choice==0)s->after.show=TRUE;
        else s->v[MAGNIFIER]=1;
    }else if(choice==2){
        s->v[CURSOR]=1;
        videoChange(&s->video,VID_MP4_PRESET,VID_HIGH);
        videoChange(&s->video,VID_GIF_PRESET,VID_BALANCED);
    }
    if(choice==0||choice==2)s->clickRings=TRUE;
}
