#pragma once
// Search UI strings and shortcut descriptions, never paths, history, or files.
// Store references to the same immutable translations used to paint each page.
enum { FIND_EDIT=800,FIND_FIRST=801,FIND_PREV=818,FIND_NEXT=819,FIND_MAX=160,FIND_PAGE=10 };
typedef struct {int page,id,score;LPCWSTR label,hint;} SearchHit;
typedef struct {WCHAR text[91];LPCWSTR words[46];int n;} SearchQuery;
typedef struct {SearchHit hits[FIND_MAX];int n,offset;BOOL empty;} SearchResults;
static SearchResults searchPage;
static BOOL atSettingsRoot(void){return ui.tab==11&&searchPage.empty;}
static int searchVideoFormat(int id){
    if(id==VIDEO_ID+VID_HEVC||id==VIDEO_ID+VID_BITRATE||id==VIDEO_ADV_TAB||id==VIDEO_RECOVER)return 2;
    for(int f=0;f<2;f++){
        if(id==VIDEO_ID+VID_MP4_PRESET+f||id==VIDEO_MP4_TAB+f)return f;
        for(unsigned j=0;j<ARRAYSIZE(videoFields[f]);j++)
            if(id==VIDEO_ID+videoFields[f][j])return f;
    }
    return -1;
}
static LPCWSTR searchText(int id){
    static const LPCWSTR words[][LANG_COUNT]={
        {L"Разделы настроек",L"Settings pages",L"Einstellungsseiten",L"Secciones de ajustes",L"Rubriques",L"设置分类"},
        {L"Результаты",L"Results",L"Ergebnisse",L"Resultados",L"Résultats",L"搜索结果"},
        {L"Ничего не найдено",L"No results",L"Keine Ergebnisse",L"Sin resultados",L"Aucun résultat",L"没有结果"},
        {L"Попробуйте «звук», «папка», «тема» или «GIF».",L"Try “sound”, “folder”, “theme” or “GIF”.",
         L"Versuche „Ton“, „Ordner“, „Design“ oder „GIF“.",L"Prueba «sonido», «carpeta», «tema» o «GIF».",
         L"Essayez « son », « dossier », « thème » ou « GIF ».",L"试试“声音”、“文件夹”、“主题”或“GIF”。"},
        {L"↑ ↓   выбрать       Enter   открыть",L"↑ ↓   select       Enter   open",L"↑ ↓   wählen       Enter   öffnen",
         L"↑ ↓   elegir       Enter   abrir",L"↑ ↓   choisir       Entrée   ouvrir",L"↑ ↓   选择       Enter   打开"}
    };
    return words[id][currentLanguage];
}
// Accent folding is limited to the languages this application ships with.
static void searchFold(WCHAR *s){
    CharLowerBuffW(s,(DWORD)wcslen(s));
    for(;*s;s++){
        switch(*s){
        case L'ё':*s=L'е';break;
        case L'à':case L'á':case L'â':case L'ä':*s=L'a';break;
        case L'ç':*s=L'c';break;
        case L'è':case L'é':case L'ê':case L'ë':*s=L'e';break;
        case L'í':case L'î':case L'ï':*s=L'i';break;
        case L'ñ':*s=L'n';break;
        case L'ó':case L'ô':case L'ö':*s=L'o';break;
        case L'ù':case L'ú':case L'û':case L'ü':*s=L'u';break;
        default:if(*s<=L' '||wcschr(L"+.,;:/\\-_()·«»'’",*s))*s=L' ';break;
        }
    }
}
static void searchOffer(const SearchQuery *q,int page,int id,LPCWSTR label,LPCWSTR hint,LPCWSTR tags){
    if(searchPage.n>=FIND_MAX)return;
    // Ordinary setting names should outrank shortcuts with the same name.
    int score=id>=KEY_BUTTON&&id<KEY_BUTTON+KEY_COUNT?-6:0;
    if(q->n){
        WCHAR name[128],terms[512],group[112];
        StringCchCopyW(name,ARRAYSIZE(name),label);
        StringCchPrintfW(terms,ARRAYSIZE(terms),L"%s %s",tags?tags:L"",hint?hint:L"");
        int format=page==10?searchVideoFormat(id):-1;
        StringCchCopyW(group,ARRAYSIZE(group),format>=0?videoLabel(11+format):pages[page]);
        searchFold(name);searchFold(terms);searchFold(group);
        for(int i=0;i<q->n;i++){
            LPCWSTR word=q->words[i],match=wcsstr(name,word);
            if(match)score+=match==name?(!wcscmp(name,word)?50:23):match[-1]==L' '?18:13;
            else if(wcsstr(terms,word))score+=9;
            else if(wcsstr(group,word)&&(q->n>1||page==10||page==4))score+=3;
            else return;
        }
    }
    int row=searchPage.n++;
    while(row&&searchPage.hits[row-1].score<score){
        searchPage.hits[row]=searchPage.hits[row-1];row--;
    }
    searchPage.hits[row]=(SearchHit){page,id,score,label,hint};
}
static void searchCollect(LPCWSTR phrase){
    SearchQuery query={0};
    StringCchCopyNW(query.text,ARRAYSIZE(query.text),phrase,90);searchFold(query.text);
    for(WCHAR *p=query.text;*p;){
        if(*p==L' '){p++;continue;}
        query.words[query.n++]=p;
        while(*p&&*p!=L' ')p++;
        if(*p)*p++=0;
    }
    searchPage.n=searchPage.offset=0;searchPage.empty=!query.n;
    // With an empty query, use a short page directory instead of arbitrary defaults.
    if(!query.n){
        const int ids[]={0,BAR_OPEN,OPT+HDR,OPT+SAVE,OPT+KEYS,FLD,OPT+FMT,PK_COLORS,CAPSTYLE,OPT+THEME,VIDEO_ID,0,GENERAL_ENABLED};
        const LPCWSTR captions[]={NULL,T(154),T(18),T(165),T(24),fileText(6),L"PNG, JPEG",P(4),T(235),T(131),videoLabel(4),NULL,ST(27)};
        const int order[]={12,1,2,3,4,5,6,10,7,9};
        for(unsigned i=0;i<ARRAYSIZE(order);i++){
            int page=order[i];searchOffer(&query,page,ids[page],pages[page],captions[page],NULL);
        }
        return;
    }
    // A title match leads to the page once, without repeating every one of its rows.
    for(int p=1;p<=12;p++)if(p!=8&&p!=9&&p!=11)searchOffer(&query,p,PAGE+p,pages[p],T(138),NULL);
    searchOffer(&query,13,PAGE+13,pages[13],aboutText(3),L"версия автор разработчик лицензии программа @bodr1ng telegram телеграм version about author licenses ShareY versión auteur autor 版本");
#define FIND(p,k,t,a) searchOffer(&query,p,k,t,NULL,a)
    searchOffer(&query,0,AL_OCR,gw(GW_OCR),gw(GW_OCR_HINT),L"распознавание скопировать текст из картинки снимка фото локально extract text screenshot");
    FIND(3,STORAGE_OPEN,storageWord(0),L"облачное хранилище облако автоматическая загрузка загрузить отправить отправка сервер синхронизация яндекс диск webdav nas smb cloud upload OneDrive Dropbox Nextcloud ownCloud HTTPS Google Гугл Диск Mail.ru Майл Mega Мега rclone");
    searchOffer(&query,0,AL_CLOUD,gw(GW_CLOUD),gw(GW_CLOUD_HINT),L"копировать в папку copy folder");
    FIND(12,GENERAL_IMPORT,iniWord(INI_IMPORT),L"ini macos windows настройки перенос import importar importer 导入");
    FIND(12,GENERAL_EXPORT,iniWord(INI_EXPORT),L"ini macos windows настройки перенос export exportar exporter 导出");
    FIND(12,GENERAL_TIPS,discovery(GUIDE_LABEL),L"подсказки обучение примеры помощь подсказка отключить tips hints examples help");
    FIND(12,GENERAL_ENABLED,ST(27),L"автозагрузка автозапуск при входе запуск трей startup tray autostart démarrage inicio automático 自动启动");
    FIND(1,BAR_OPEN,P(36),L"sharey editor разметка выделение скриншот toolbar");
    FIND(1,MEMORY_INFO,T(266),L"RAM memory ОЗУ память потребление");
    FIND(1,OPT+KEEP_WARM,T(121),L"speed warm память скорость задержка быстрый запуск");
    FIND(1,REGION_ADVANCED,workspaceWord(WS_FINE),formWord(FR_ADVANCED_TIP));
    FIND(1,LENS_ZOOM,afterWord(AW_ZOOM),L"zoom loupe magnification лупа масштаб");
    FIND(1,LENS_GRID,afterWord(AW_GRID),L"grid pixels сетка пикселей");
    FIND(1,SPACE_TEXT,afterWord(AW_SPACE),L"space ocr пробел текст");
    FIND(1,REGION_DIM,afterWord(AW_DIM),L"shade dim затемнение");
    FIND(1,AUTO_BAR,afterWord(AW_AUTO_BAR),L"панель auto bar");
    FIND(1,OPT+WARM_SECONDS,T(120),T(145));
    FIND(1,OPT+QUICK,T(113),P(37));
    FIND(1,OPT+FRAME_RATIO,T(275),L"ratio aspect square 1:1 квадрат соотношение сторон");
    FIND(1,OPT+DETECT,T(114),T(148));
    FIND(1,OPT+MAGNIFIER,T(115),T(151));
    FIND(1,OPT+CURSOR,T(152),T(116));
    FIND(1,OPT+SHADOW,T(117),T(153));
    FIND(BAR_PAGE,BAR_GROUP,barWord(0),L"порядок инструменты выделение toolbar tools");
    for(int i=0;i<LB_TOOLS;i++){
        WCHAR terms[256];
        StringCchPrintfW(terms,256,L"%s %s",barIds[i],toolAliases(i+1));
        searchOffer(&query,BAR_PAGE,BAR_TOOL+i,roleText(36+i),discovery(i+1),terms);
    }
    FIND(1,OPT+TOOLBAR_LINKED,T(155),T(154));
    FIND(1,OPT+TOOLBAR,T(157),L"размер панели инструментов toolbar scale");
    FIND(1,OPT+COMPACT,T(118),T(156));
    FIND(1,OPT+FRAME_BUTTONS,P(41),L"галочка крестик enter esc checkmark cancel");
    FIND(2,OPT+HDR,T(159),L"область снимок окно монитор экрана region screenshot display пересвет яркость sdr hdr monitor tone mapping цветокоррекция");
    FIND(2,HC_REFRESH,T(158),L"monitor display монитор экран hdr статус обновить");
    FIND(2,HC_PICK,T(18),L"color picker выбор цвета пипетка");
    FIND(2,HC_HEX,hdrT(H_FORMAT),L"пипетка HEX RGB HSL color picker");
    FIND(2,HC_RECENT,hdrT(H_HISTORY),L"история цветов history пипетка");
    FIND(3,OPT+SAVE,storageWord(4),L"автосохранение записать сохранение save export autosave");
    FIND(3,OPT+COPY,T(124),L"копия буфер clipboard ctrl v");
    FIND(3,OPT+CAPTURE_SOUND,T(125),T(165));
    FIND(3,OPT+ACTION_SOUND,T(167),T(168));
    FIND(3,AFTER_SHOW,afterWord(AW_PREVIEW),L"миниатюра закрепить перетащить preview pin drag");
    FIND(3,FAST_PNG,afterWord(AW_FAST),L"быстрый fast png");
    FIND(3,AFTER_DOUBLE,afterWord(AW_DOUBLE),L"миниатюра двойной щелчок preview double click");
    FIND(3,AFTER_COMPACT,afterWord(AW_COMPACT),L"миниатюра компакт preview hover");
    FIND(3,AFTER_CLEAR,afterWord(AW_CLEAR),L"очистка буфера таймер clipboard timeout");
    FIND(3,PROFILE_USE,T(254),L"профиль preset");
    for(int i=0;i<3;i++){
        WCHAR caption[100];
        const CapturePreset *slot=&ui.edit.preset[i];
        StringCchPrintfW(caption,100,L"Ctrl + %d %s",i+1,slot->name[0]?slot->name:slot->custom?T(259):T(260+i));
        searchOffer(&query,3,NAME_FIELD+i,ST(12),T(254),caption);
    }
    FIND(4,OPT+KEYS,T(20),L"комбинации сочетания хоткеи hotkeys shortcuts клавиатура");
    for(int i=0;i<KEY_COUNT;i++){
        WCHAR key[88],alias[180];int value=keyValue(&ui.edit,i);
        keyDescription(value,key,ARRAYSIZE(key));
        StringCchPrintfW(alias,ARRAYSIZE(alias),L"%s %s %s",key,
            (value&255)==VK_SNAPSHOT?L"prtsc prtscr printscreen print screen принтскрин":L"",
            i==6?L"ocr текст распознать":i==7?L"повтор область repeat region":i==4?L"гиф":i==3?L"mp4":L"");
        searchOffer(&query,4,KEY_BUTTON+i,keyName[i],T(20),alias);
    }
    FIND(4,KEY_RETRY,T(22),L"конфликт занято conflict retry");
    FIND(4,KEY_HELP,commandWord(CW_KEYS),L"f1 ctrl k ctrl f help shortcuts клавиши окна палитра команд");
    FIND(4,KEY_RESET,T(21),L"reset сброс");
    FIND(5,FLD,T(200),L"путь папка сохранения сохранить location path directory destination save folder");
    for(int k=0;k<FP_COUNT;k++)searchOffer(&query,5,FP_FIRST+k,fileText(k),k?fileText(6):T(171),
        k==FP_DIR?L"структура каталог год месяц день":k==FP_APP?L"процесс программа имя приложения шаблон process prefix":L"шаблон названия pattern template");
    FIND(5,FP_RESET,fileText(7),L"сброс reset");
    FIND(5,OPT+HISTORY_ON,T(250),L"галерея миниатюры история недавние gallery history thumbnails recent");
    FIND(6,OPT+FMT,T(178),L"png jpeg jpg формат качество");
    FIND(6,FORMAT_PICK,formWord(FR_PICKER),L"цвет пример hex rgb hsl пипетка picker color sample");
    FIND(6,OPT+THRESHOLD,T(180),L"лимит размер файла threshold");
    FIND(6,OPT+QUALITY,T(182),L"jpg quality compression");
    FIND(6,OPT+COMPRESSION,T(184),L"png compression");
    FIND(6,OPT+EXPORT_SCALE,T(222),L"увеличение разрешение размер снимка масштабирование scale export resolution zoom");
    FIND(6,OPT+EXPORT_FILTER,T(224),T(227));
    FIND(6,OPT+SCALE_ALL,T(229),T(222));
    FIND(LOOK_ICONS,PK_LIST,P(4),L"иконки иконка значки иконок пак иконпак pixelarticons hackernoon retro 16 icons icon pack svg png пиксельные пиксель пиксели pixel pixelart pixelated pixelig pixelados pixelisés 像素");
    FIND(LOOK_ICONS,PK_FOLDER,P(3),L"иконки icons");
    FIND(LOOK_ICONS,PK_LIST,P(49),L"Оптика Optics значки образец preview size");
    FIND(LOOK_ICONS,PK_LABELS,P(7),L"свернуть навигация sidebar ctrl b");
    FIND(8,PK_HEAD,appearanceWord(LOOK_CONTENT),P(11));
    FIND(7,PK_FONTS,packTitle(PK_FONTS),L"fonts");
    FIND(7,PK_SHAPE,packTitle(PK_SHAPE),L"scale shape");
    FIND(7,PK_ICONS,packTitle(PK_ICONS),L"icons sidebar");
    FIND(7,PK_MORE,packTitle(PK_MORE),T(232));
    FIND(7,PK_COLORS,packTitle(PK_COLORS),L"theme");
    FIND(8,CAPSTYLE+ui.edit.v[CAPTION_OPT],T(235),L"шапка macos windows кнопки стиль fluent gnome compact kde plasma mono minimal");
    FIND(8,OPT+HEAD_HEIGHT,T(236),P(11));
    FIND(8,OPT+HEAD_SIZE,T(237),P(11));
    FIND(8,OPT+HEAD_SIDE,T(238),P(11));
    FIND(8,OPT+SHOW_LOGO,T(239),L"иконка logo значок");
    FIND(8,OPT+SHOW_TITLE,T(240),L"заголовок имя sharey");
    FIND(8,OPT+HEAD_CENTER,T(241),P(11));
    FIND(8,RESET_TITLE,T(242),P(11));
    FIND(LOOK_FONTS,OPT+LANG_OPT,T(210),L"язык русский english language sprache idioma langue 语言");
    WCHAR fonts[448]=L"текст font шрифты загрузить добавить импорт import ttf otf";
    for(unsigned i=0;i<ARRAYSIZE(uiFaces);i++){
        if(!offeredFace(uiFaces[i],currentLanguage)||displayOnly(uiFaces[i]))continue;
        StringCchCatW(fonts,ARRAYSIZE(fonts),L" ");
        if(FAILED(StringCchCatW(fonts,ARRAYSIZE(fonts),appFaces[uiFaces[i]])))break;
    }
    FIND(LOOK_FONTS,OPT+FACE_OPT,ST(23),fonts);
    FIND(LOOK_FONTS,OPT+HEAD_FACE,ST(24),L"шрифт заголовка загрузить добавить импорт import ttf otf пиксельные GNF headings pixel font Schrift titres fuente 字体");
    FIND(9,OPT+ACCENT_TITLES,ST(29),L"акцентный цвет заголовков выделить выбранную вкладку крошки accent color title headings active section");
    FIND(LOOK_SHAPE,FILL_SELECTION,surfaceWord(5),L"обводка границы заливка пиксели border outline fill pixel");
    FIND(LOOK_SHAPE,ROUND_WINDOW,surfaceWord(2),L"углы окна скругление rounded window");
    FIND(LOOK_SHAPE,RAISED_BUTTON,surfaceWord(3),L"стиль кнопок плоские объемные рельеф градиент flat raised buttons");
    FIND(LOOK_SHAPE,PRESET,T(132),L"размер интерфейса шрифта dpi zoom scale alt 0");
    FIND(9,MODEBTN,T(187),L"темный темная светлая системная тема dark light system");
    FIND(9,OPT+THEME,T(131),L"оформление темы theme sharex chatgpt absolutely lobster");
    FIND(9,OPEN_THEMES,appearanceWord(LOOK_GALLERY),L"темы цвета gallery");
    FIND(9,COLOR_NAME,colorWord(COL_MINE),L"палитра своя палитра создать добавить сохранить custom colors save palette");
    FIND(9,ROLE_SURFACE,roleWord(RW_SURFACE),L"цвет карточка card surface");
    FIND(9,ROLE_MODE,roleWord(RW_MODE),L"иконки icon tint");
    FIND(8,ROLE_HEADER,roleWord(RW_HEADER),L"заголовок unified header");
    FIND(1,SMART_GUIDES,scenarioWord(SC_GUIDES),L"привязка направляющие snap smart guides");
    for(int i=0;i<3;i++)FIND(12,SCENARIO+i,scenarioWord(SC_CHAT+i),L"быстрые сценарии preset");
    for(int i=0;i<2;i++)FIND(LOOK_ICONS,PK_EDITOR+i,iconWord(i),L"значки редактора резерв editor icons fallback");
    FIND(9,COLOR_RESTORE,colorWord(COL_RESET),L"сброс цвета restore colours");
    for(int i=0;i<THEME_COUNT;i++){
        int family=themeAt(i,ui.edit.side==1);
        FIND(LOOK_THEMES,THEME_TILE+i,visibleThemeName(family,ui.edit.side==1),themes[family].name);
    }
    FIND(9,OPT+ACCENT,T(216),T(191));
    FIND(9,ACCENT_FIRST,accentLabel(),L"палитра цвета акцента по теме оттенки swatches palette accent colours colors");
    FIND(9,OPT+PAPER,T(217),T(192));
    FIND(9,OPT+INK,T(218),T(193));
    FIND(LOOK_SHAPE,SHAPE,T(196),L"кнопки круглые прямоугольные настраиваемые скругление button style custom");
    FIND(LOOK_SHAPE,THEME_SHAPE,appearanceWord(LOOK_RESTORE),L"по теме сброс theme shape");
    FIND(LOOK_SHAPE,RSLIDER,T(197),T(136));
    FIND(LOOK_SHAPE,OPT+PIXEL_STEP,ST(30),L"оформление границы пиксельный ретро кнопки обводки pixel step edges borders pixelart");
    FIND(7,RESETLOOK,T(137),L"reset сброс");
    FIND(7,SAVE_LOOK,T(264),L"сохранить export ini");
    FIND(7,LOAD_LOOK,T(265),L"загрузить import ini");
    static const LPCWSTR videoTags[]={
        [VID_DELAY]=L"запись видео таймер delay",[VID_POINTER]=L"курсор запись видео cursor",
        [VID_FRAME]=L"запись видео границы рамка border",[VID_SHADE]=L"запись видео затемнение dim",
        [VID_MP4_FPS]=L"видео запись fps фпс кадры",[VID_MP4_CRF]=L"видео запись crf",
        [VID_GIF_FPS]=L"гиф запись fps фпс кадры",[VID_GIF_COLORS]=L"гиф запись цвета цветов colors",
        [VID_MP4_WIDTH]=L"видео запись размер разрешение width",[VID_GIF_WIDTH]=L"гиф запись размер разрешение width",
        [VID_MP4_PRESET]=L"видео запись пресет сжатие preset compression",
        [VID_GIF_PRESET]=L"гиф запись пресет сжатие preset compression",
        [VID_HEVC]=L"кодек h264 hevc h265",[VID_BITRATE]=L"битрейт bitrate mbps",
        [VID_MIC]=L"микрофон звук microphone",[VID_SOUND]=L"системный звук loopback system audio"
    };
    _Static_assert(ARRAYSIZE(videoTags)==VID_COUNT,"Update recording search aliases for the new video options");
    for(unsigned k=0;k<ARRAYSIZE(videoTags);k++){
        int format=searchVideoFormat(VIDEO_ID+k);
        searchOffer(&query,10,VIDEO_ID+k,videoTitle(k),videoLabel(k>=VID_MP4_PRESET?26:format<0?8:11+format),videoTags[k]);
    }
    for(int f=0;f<2;f++)searchOffer(&query,10,VIDEO_MP4_TAB+f,videoLabel(27),videoLabel(11+f),videoLabel(25));
    searchOffer(&query,10,VIDEO_RINGS,recordWord(VW_CLICKS),videoLabel(8),L"запись видео курсор нажатия щелчки mouse clicks highlight");
    searchOffer(&query,10,VIDEO_RECOVER,videoLabel(42),videoLabel(8),L"recovery восстановить прерванную запись");
#undef FIND
    // Prefer a direct page match over a binding whose label is identical
    // (for instance "Capture region"). Also prioritize the image clipboard
    // over the color picker's format when searching for "Clipboard".
    for(int i=1;i<searchPage.n;i++){
        SearchHit hit=searchPage.hits[i];
        if(hit.id!=OPT+COPY&&hit.id!=BAR_OPEN)continue;
        WCHAR exact[112],input[91];
        StringCchCopyW(exact,112,hit.id==OPT+COPY?ST(8):pages[1]);
        StringCchCopyNW(input,91,phrase,90);searchFold(exact);searchFold(input);
        if(!wcscmp(input,exact)){
            MoveMemory(searchPage.hits+1,searchPage.hits,i*sizeof(hit));
            searchPage.hits[0]=hit;break;
        }
    }
}

static LPCWSTR searchHint(const SearchHit *hit,WCHAR text[128]){
    if(searchPage.empty||!hit->page)return hit->hint;
    if(hit->id>=NAME_FIELD&&hit->id<NAME_FIELD+3){
        int slot=hit->id-NAME_FIELD;
        StringCchPrintfW(text,128,L"%s   ·   Ctrl + %d",T(254),slot+1);return text;
    }
    if(hit->page==4&&hit->id>=KEY_BUTTON&&hit->id<KEY_BUTTON+KEY_COUNT){
        WCHAR shortcut[88];
        keyDescription(keyValue(&ui.edit,hit->id-KEY_BUTTON),shortcut,ARRAYSIZE(shortcut));
        StringCchPrintfW(text,128,L"%s   ·   %s",T(20),shortcut);return text;
    }
    if(hit->page==10&&hit->id>=VIDEO_ID+VID_MP4_FPS)return hit->hint;
    if(hit->page==BAR_PAGE&&hit->hint)return hit->hint;
    if(hit->page==13)return ui.version;
    return pages[hit->page];
}
static void searchNames(void){
    for(int i=0;i<FIND_PAGE;i++){
        WCHAR caption[256]={0},hint[128];
        int index=searchPage.offset+i;
        if(index<searchPage.n){
            SearchHit *hit=&searchPage.hits[index];
            StringCchPrintfW(caption,ARRAYSIZE(caption),L"%s — %s",hit->label,searchHint(hit,hint));
        }
        SetDlgItemTextW(mainWnd,FIND_FIRST+i,caption);
    }
}
static void searchChanged(void){
    if(ui.tab!=11)return;
    WCHAR phrase[91];
    GetDlgItemTextW(mainWnd,FIND_EDIT,phrase,ARRAYSIZE(phrase));
    searchCollect(phrase);searchNames();moveItems();
}
static void searchEnter(void){
    WCHAR phrase[91];
    GetDlgItemTextW(mainWnd,FIND_EDIT,phrase,ARRAYSIZE(phrase));
    searchCollect(phrase);searchNames();
    SendDlgItemMessageW(mainWnd,FIND_EDIT,EM_SETSEL,0,-1);
}
static void searchLeave(void){
    // Keep the edit's text for Back and Forward. It is never saved to disk.
    searchPage.n=searchPage.offset=0;
}
static void searchGoTo(int index){
    if(index<0||index>=searchPage.n)return;
    int offset=index/FIND_PAGE*FIND_PAGE;
    if(offset!=searchPage.offset){
        searchPage.offset=offset;searchNames();moveItems();
    }
    SetFocus(GetDlgItem(mainWnd,FIND_FIRST+index-offset));
}
static LRESULT CALLBACK searchKeys(HWND w,UINT m,WPARAM a,LPARAM b,UINT_PTR sub,DWORD_PTR data){
    (void)data;
    int id=GetDlgCtrlID(w);
    if(id==FIND_EDIT&&(m==WM_PAINT||m==WM_PRINT)&&!GetWindowTextLengthW(w)){
        LRESULT result=DefSubclassProc(w,m,a,b);HDC dc=m==WM_PRINT?(HDC)a:GetDC(w);
        if(dc){RECT r;GetClientRect(w,&r);int saved=SaveDC(dc);
            textAt(dc,4,0,logical(r.right)-8,logical(r.bottom),discovery(GUIDE_FIND),ui.small,ui.dim,0);
            RestoreDC(dc,saved);if(m==WM_PAINT)ReleaseDC(w,dc);
        }
        return result;
    }
    if(m==WM_GETDLGCODE)return DLGC_WANTARROWS|DefSubclassProc(w,m,a,b);
    if(m==WM_SETFOCUS||m==WM_KILLFOCUS){
        if(mainWnd&&id==FIND_EDIT){
            RECT field={u(ui.left),u(111),u(ui.right),u(153)};
            InvalidateRect(mainWnd,&field,FALSE);
        }
        if(!ui.busy&&mainWnd&&ui.tab==11&&id!=FIND_EDIT)InvalidateRect(w,NULL,FALSE);
    }
    if(m==WM_KEYDOWN&&ui.tab==11){
        int line=id==FIND_EDIT?-1:id>=FIND_PREV?0:id-FIND_FIRST;
        if(id==FIND_EDIT&&GetKeyState(VK_CONTROL)<0&&a=='A'){
            SendMessageW(w,EM_SETSEL,0,-1);return 0;
        }
        if(a==VK_UP||a==VK_DOWN||a==VK_PRIOR||a==VK_NEXT){
            int next=searchPage.offset+line+(a==VK_UP?-1:a==VK_DOWN?1:a==VK_NEXT?FIND_PAGE:-FIND_PAGE);
            if(line<0&&a==VK_UP)next=-1;
            if(next<0)SetFocus(GetDlgItem(mainWnd,FIND_EDIT));
            else searchGoTo(min(searchPage.n-1,next));
            return 0;
        }
    }
    if(m==WM_MOUSEWHEEL&&ui.tab==11&&searchPage.n>FIND_PAGE){
        int offset=searchPage.offset+(GET_WHEEL_DELTA_WPARAM(a)<0?FIND_PAGE:-FIND_PAGE);
        if(offset>=0&&offset<searchPage.n){
            BOOL edit=GetFocus()==GetDlgItem(mainWnd,FIND_EDIT);
            searchPage.offset=offset;searchNames();moveItems();
            if(!edit)searchGoTo(offset);
        }
        return 0;
    }
    if(m==WM_NCDESTROY)RemoveWindowSubclass(w,searchKeys,sub);
    return DefSubclassProc(w,m,a,b);
}
static void searchControls(void){
    for(int id=FIND_EDIT;id<=FIND_NEXT;id++){
        if(id>=FIND_FIRST+FIND_PAGE&&id<FIND_PREV)continue;
        BOOL edit=id==FIND_EDIT;
        HWND child=item(11,id,id==FIND_PREV?T(109):id==FIND_NEXT?T(110):L"",0,0,420,edit?21:40,edit?-2:-1);
        if(child)SetWindowSubclass(child,searchKeys,2,0);
    }
}
static BOOL searchPlace(int id,int *x,int *y,int *width,int *height){
    if(id==FIND_EDIT){
        *x=ui.left+37;*y=122;*width=ui.right-*x-79;*height=21;return TRUE;
    }
    if(id==FIND_PREV||id==FIND_NEXT){
        *x=ui.right-(id==FIND_PREV?70:33);*y=159;*width=33;*height=30;
        return id==FIND_PREV?searchPage.offset>0:searchPage.n>searchPage.offset+FIND_PAGE;
    }
    int line=id-FIND_FIRST;
    if(line<0||line>=FIND_PAGE||searchPage.offset+line>=searchPage.n)return FALSE;
    *x=ui.left;*y=197+line*48;*width=ui.right-ui.left;*height=44;
    return TRUE;
}
static void searchPaint(HDC dc){
    int x=ui.left,w=ui.right-x;
    BOOL focus=GetFocus()==GetDlgItem(mainWnd,FIND_EDIT);
    box(dc,x,112,w,39,radiusFor(39),ui.fill,focus?mix(ui.edge,ui.accent,72):ui.edge);
    textAt(dc,x+8,112,24,39,L"\xE721",ui.symbol,ui.dim,DT_CENTER);
    textAt(dc,ui.right-70,112,59,39,L"Ctrl + F",ui.small,ui.dim,DT_RIGHT);
    if(!searchPage.n){
        textAt(dc,x,188,w,28,searchText(2),ui.heading,ui.fg,DT_CENTER);
        textAt(dc,x,218,w,26,searchText(3),ui.body,ui.dim,DT_CENTER);
        return;
    }
    WCHAR caption[112];
    if(searchPage.empty)StringCchCopyW(caption,112,searchText(0));
    else if(searchPage.n<=FIND_PAGE)StringCchPrintfW(caption,112,L"%s   ·   %d",searchText(1),searchPage.n);
    else StringCchPrintfW(caption,112,L"%s   ·   %d–%d / %d",searchText(1),searchPage.offset+1,
                           min(searchPage.offset+FIND_PAGE,searchPage.n),searchPage.n);
    textAt(dc,x,159,w-90,30,caption,ui.small,ui.dim,0);
    int gap=searchPage.n>FIND_PAGE?88:0;
    textAt(dc,x+w-gap-257,159,257,30,searchText(4),ui.small,ui.dim,DT_RIGHT);
    divider(dc,192);
    for(int i=1;i<min(FIND_PAGE,searchPage.n-searchPage.offset);i++)divider(dc,195+i*48);
}
static BOOL searchDraw(HDC dc,int id,int w,int h,BOOL hover){
    BOOL focused=GetFocus()==GetDlgItem(mainWnd,id);
    if(id==FIND_PREV||id==FIND_NEXT){
        buttonBox(dc,0,0,w,h,radiusFor(h),hover?ui.hi:ui.fill,ui.edge,FALSE);
        textAt(dc,0,0,w,h,id==FIND_PREV?L"\xE76B":L"\xE76C",ui.symbol,ui.fg,DT_CENTER);return TRUE;
    }
    int index=searchPage.offset+id-FIND_FIRST;
    if(id<FIND_FIRST||index>=searchPage.n)return FALSE;
    SearchHit *hit=searchPage.hits+index;
    if(hover||focused)buttonBox(dc,0,0,w,h,radiusFor(h),focused?mix(ui.fill,ui.accent,12):ui.fill,focused?mix(ui.fill,ui.accent,48):ui.fill,FALSE);
    LPCWSTR icon=railIcon(PAGE+railPage(hit->page));
    if(hit->page==BAR_PAGE&&hit->id>=BAR_TOOL&&hit->id<BAR_END)
        barIcon(dc,hit->id-BAR_TOOL+1,10,(h-16)/2,16,TRUE);
    else if(!icon||!packDraw(dc,icon,u(10),u((h-16)/2),u(16),ui.fg)){
        int role=icon?roleIndex(icon):-1,legacy=role>=0?roles[role].legacy:-1;
        if(legacy==16||(legacy>=0&&legacy<(int)ARRAYSIZE(icons)&&icons[legacy]))glyph(dc,legacy,10,(h-16)/2);
        else textAt(dc,5,0,26,h,L"\xE713",ui.symbol,ui.dim,DT_CENTER);
    }
    WCHAR buffer[128];
    LPCWSTR detail=searchHint(hit,buffer);
    if((!hit->page||hit->page==BAR_PAGE)&&hit->hint){
        LPCWSTR key=hit->page?toolKey(hit->id-BAR_TOOL+1):L"";
        int room=*key?54:0;
        labelAt(dc,38,1,w-76-room,h/2,hit->label,ui.fg,0);
        if(*key)textAt(dc,w-78,0,42,h,key,ui.number,ui.dim,DT_RIGHT);
        textAt(dc,38,h/2-1,w-76,h/2,detail,ui.small,ui.dim,0);
        textAt(dc,w-26,0,22,h,L"\xE76C",ui.symbol,hover?ui.accent:ui.dim,DT_CENTER);
        return TRUE;
    }
    int info=min(w*45/100,hit->page==4?280:220);
    labelAt(dc,38,0,w-76-info,h,hit->label,ui.fg,0);
    textAt(dc,w-30-info,0,info,h,detail,ui.small,ui.dim,DT_RIGHT);
    textAt(dc,w-26,0,22,h,L"\xE76C",ui.symbol,hover?ui.accent:ui.dim,DT_CENTER);
    return TRUE;
}
static void showSearchHit(HWND w,SearchHit hit);
static void searchAction(HWND w,int id){
    if(ui.tab!=11)return;
    if(id==FIND_NEXT||id==FIND_PREV){
        searchGoTo(searchPage.offset+(id==FIND_NEXT?FIND_PAGE:-FIND_PAGE));return;
    }
    int index=searchPage.offset+(id==FIND_EDIT?0:id-FIND_FIRST);
    if(index<0||index>=searchPage.n)return;
    showSearchHit(w,searchPage.hits[index]);
}
static void showSearchHit(HWND w,SearchHit hit){
    if(hit.id==KEY_HELP)keyHelp=TRUE;
    if(hit.page==1&&(regionFine(hit.id)||hit.id==REGION_ADVANCED))regionAdvanced=TRUE;
    if(hit.page==12&&(hit.id==GENERAL_IMPORT||hit.id==GENERAL_EXPORT))transferDetails=TRUE;
    if(hit.page==10){
        int format=searchVideoFormat(hit.id);
        if(format>=0){videoTab=format;videoDetails=TRUE;}
    }
    // Reveal nested choices when possible. Never change a preference to show
    // a hidden control; take focus to its enabling option instead.
    if((hit.id==OPT+QUALITY||hit.id==OPT+COMPRESSION)&&ui.edit.v[FMT]==2)formatExpanded=TRUE;
    int fallback=0;
    switch(hit.id){
        case AFTER_DOUBLE:case AFTER_COMPACT:fallback=AFTER_SHOW;break;
        case LENS_GRID:case LENS_ZOOM:fallback=OPT+MAGNIFIER;break;
        case SPACE_TEXT:fallback=OPT+QUICK;break;
        case AFTER_CLEAR:case FAST_PNG:fallback=OPT+COPY;break;
        case OPT+WARM_SECONDS:fallback=OPT+KEEP_WARM;break;
        case OPT+FRAME_RATIO:fallback=BAR_OPEN;break;
        case OPT+TOOLBAR:fallback=OPT+TOOLBAR_LINKED;break;
        case HC_RECENT:fallback=HC_PICK;break;
        case OPT+QUALITY:fallback=FMT_JPEG;break;
        case OPT+COMPRESSION:fallback=FMT_PNG;break;
        case OPT+THRESHOLD:fallback=OPT+FMT;break;
        case OPT+EXPORT_FILTER:case OPT+SCALE_ALL:fallback=OPT+EXPORT_SCALE;break;
        case OPT+HEAD_CENTER:fallback=OPT+SHOW_TITLE;break;
    }
    changePage(hit.page);
    HWND target=GetDlgItem(w,hit.id);
    if(!target||!(GetWindowLongPtrW(target,GWL_STYLE)&WS_VISIBLE)||!IsWindowEnabled(target))
        target=GetDlgItem(w,fallback?fallback:PAGE+railPage(hit.page));
    if(target&&!testing){
        SendMessageW(w,WM_CHANGEUISTATE,MAKEWPARAM(UIS_CLEAR,UISF_HIDEFOCUS),0);
        SetFocus(target);
    }
}

