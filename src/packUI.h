// In-process settings. New controls use the existing fonts, chrome and owner-drawn sheets.
enum {PK_FOLDER=440,PK_LIST,PK_SIZE,PK_HEAD,PK_LABELS,PK_COLORS,PK_PARENT,PK_MORE,PK_FONTS,PK_SHAPE,PK_ICONS,PK_EDITOR,PK_BASE,PK_END};
#define PK_TIMER 7090
static int iconNotice;
static HANDLE importProcess;
static WCHAR importName[64],importOutput[MAX_PATH];
static ULONGLONG importBegan;
static LPCWSTR P(int id){
    static const LPCWSTR labels[][6]={
        {L"Значки",L"Icons",L"Symbole",L"Iconos",L"Icônes",L"图标"},
        {L"Классические",L"Classic",L"Klassisch",L"Clásicos",L"Classiques",L"经典"},
        {L"Линейные",L"Outline",L"Kontur",L"Lineales",L"Contours",L"线性"},
        {L"Открыть папку значков",L"Open icons folder",L"Symbolordner öffnen",L"Abrir carpeta de iconos",L"Ouvrir le dossier des icônes",L"打开图标文件夹"},
        {L"Набор значков",L"Icon pack",L"Symbolpaket",L"Paquete de iconos",L"Pack d’icônes",L"图标包"},
        {L"Размер образцов значков",L"Icon sample size",L"Größe der Beispielsymbole",L"Tamaño de los ejemplos",L"Taille des exemples",L"示例图标大小"},
        {L"Навигация",L"Navigation",L"Navigation",L"Navegación",L"Navigation",L"导航"},
        {L"Подписи в боковой панели",L"Sidebar labels",L"Seitenleistenbeschriftung",L"Etiquetas laterales",L"Libellés du panneau latéral",L"侧栏标签"},
        {L"Цвета, шрифты и масштаб",L"Colors, fonts and scale",L"Farben, Schriften und Größe",L"Colores, fuentes y escala",L"Couleurs, polices et échelle",L"颜色、字体和缩放"},
        {L"Редактор",L"Editor",L"Editor",L"Editor",L"Éditeur",L"编辑器"},
        {L"Боковая панель",L"Sidebar",L"Seitenleiste",L"Panel lateral",L"Panneau latéral",L"侧栏"},
        {L"Шапка",L"Title bar",L"Titelleiste",L"Barra de título",L"Barre de titre",L"标题栏"},
        {L"Меню и трей",L"Menus and tray",L"Menüs und Infobereich",L"Menús y bandeja",L"Menus et zone de notification",L"菜单和托盘"},
        {L"Редактор области",L"Region editor",L"Bereichseditor",L"Editor de región",L"Éditeur de région",L"区域编辑器"},
        {L"Из набора",L"From pack",L"Aus dem Paket",L"Del paquete",L"Du pack",L"随图标包"},
        {L"Выбрать SVG или PNG…",L"Choose SVG or PNG…",L"SVG oder PNG wählen…",L"Elegir SVG o PNG…",L"Choisir un SVG ou PNG…",L"选择 SVG 或 PNG…"},
        {L"Сбросить замены",L"Reset overrides",L"Ersetzungen zurücksetzen",L"Restablecer cambios",L"Réinitialiser les icônes",L"重置替换"},
        {L"Назад",L"Back",L"Zurück",L"Atrás",L"Retour",L"返回"},
        {L"Автоматически",L"Automatic",L"Automatisch",L"Automática",L"Automatique",L"自动"},
        {L"Только логотип",L"Logo only",L"Nur Logo",L"Solo logotipo",L"Logo seul",L"仅标志"},
        {L"Только название",L"Name only",L"Nur Name",L"Solo nombre",L"Nom seul",L"仅名称"},
        {L"Название раздела",L"Page title",L"Seitentitel",L"Título de página",L"Titre de page",L"页面标题"},
        {L"Загрузка набора…",L"Loading icons…",L"Symbole laden…",L"Cargando…",L"Chargement…",L"加载中…"},
        {L"Не удалось прочитать значки. Проверьте формат и папку.",L"Could not read icons. Check the files and folder.",L"Symbole nicht lesbar. Dateien prüfen.",L"No se pudieron leer los iconos.",L"Impossible de lire les icônes.",L"无法读取图标，请检查文件。"},
        {L"Некоторые значки пропущены. Для них используется встроенный набор.",L"Unsupported icons were skipped. Built-in icons are used instead.",L"Einige Symbole wurden übersprungen.",L"Se omitieron algunos iconos.",L"Certaines icônes ont été ignorées.",L"已跳过部分图标。"},
        {L"Добавьте папку набора с подпапками common или sharey.",L"Add a pack folder containing common or sharey.",L"Paket mit common oder sharey hinzufügen.",L"Añada un paquete con common o sharey.",L"Ajoutez un dossier contenant common ou sharey.",L"请添加含 common 或 sharey 的目录。"},
        {L"Вернуть все значки выбранного набора?",L"Restore all icons of the selected pack?",L"Alle Symbole zurücksetzen?",L"¿Restablecer todos los iconos?",L"Rétablir toutes les icônes du pack ?",L"恢复所选图标包的全部图标？"},
        {L"Выбрать набор…",L"Choose pack…",L"Paket wählen…",L"Elegir paquete…",L"Choisir un pack…",L"选择图标包…"},
        {L"Дополнительно",L"More options",L"Weitere Optionen",L"Más opciones",L"Autres options",L"其他设置"},
        {L"Выбрать папку…",L"Browse for folder…",L"Ordner auswählen…",L"Elegir carpeta…",L"Choisir le dossier…",L"选择文件夹…"},
        {L"Высота и кнопки шапки",L"Title bar height and controls",L"Titelleistenhöhe und Tasten",L"Altura y botones de la barra",L"Hauteur et boutons du titre",L"标题栏高度和按钮"},
        {L"Уточнить выделение",L"Adjust selection",L"Auswahl anpassen",L"Ajustar selección",L"Ajuster la sélection",L"调整选区"},
        {L"Удерживайте пробел, когда отпускаете мышь. Затем двигайте рамку или её края.",L"Hold Space as you release the mouse, then drag the selection or its edges.",L"Beim Loslassen die Leertaste halten, dann Rahmen oder Ränder verschieben.",L"Mantén Espacio al soltar el ratón. Arrastra el marco o sus bordes.",L"Maintenez Espace en relâchant la souris, puis déplacez le cadre ou ses bords.",L"松开鼠标时按住空格键，然后拖动边框或边缘。"},
        {L"Повторить область",L"Reuse selection",L"Auswahl wiederholen",L"Reutilizar selección",L"Réutiliser la sélection",L"重复选区"},
        {L"R — вернуть рамку     ·     Enter — сохранить     ·     Esc — отменить",L"R — last selection     ·     Enter — capture     ·     Esc — cancel",L"R — letzte Auswahl     ·     Eingabe — aufnehmen     ·     Esc — abbrechen",L"R — última selección     ·     Intro — capturar     ·     Esc — cancelar",L"R — dernière sélection     ·     Entrée — capturer     ·     Échap — annuler",L"R 恢复上次选区     ·     回车截图     ·     Esc 取消"},
        {L"Раздел",L"Section",L"Bereich",L"Sección",L"Section",L"分组"},
        {L"Редактор выделения",L"Region editor",L"Auswahl-Editor",L"Editor de región",L"Éditeur de sélection",L"选区编辑器"},
        {L"Можно изменить границы и добавить разметку. Enter сохранит снимок.",L"Adjust the region or annotate it, then press Enter.",L"Auswahl anpassen, bearbeiten und mit Enter speichern.",L"Ajusta y edita la zona. Intro guarda la captura.",L"Ajustez la zone et annotez-la. Entrée pour enregistrer.",L"调整选区并添加标注，然后按回车保存。"},
        {L"Не хватает памяти для кадра. Закройте лишние окна и повторите снимок.",L"Not enough memory for the frame. Close unused windows and try again.",L"Nicht genug Speicher für die Aufnahme.",L"Memoria insuficiente para la captura.",L"Mémoire insuffisante pour la capture.",L"没有足够的内存进行截图。"},
        {L"Границы фиксируются при отпускании кнопки мыши.",L"Finish the capture when you release the mouse button.",L"Aufnahme bei Loslassen der Maustaste abschließen.",L"Captura al soltar el botón del ratón.",L"Capturer en relâchant le bouton de la souris.",L"松开鼠标时完成截图。"},
        {L"Не удалось сделать снимок панели.",L"Could not capture the toolbar.",L"Leiste konnte nicht aufgenommen werden.",L"No se pudo capturar la barra.",L"Impossible de capturer la barre.",L"无法截取工具栏。"},
        {L"Кнопки подтверждения и отмены",L"Confirm and cancel buttons",L"Bestätigen und Abbrechen",L"Botones de confirmar y cancelar",L"Boutons de validation et annulation",L"确认和取消按钮"},
        {L"При разметке",L"During annotation",L"Beim Markieren",L"Al anotar",L"À l’annotation",L"标注时显示"},
        {L"Галочка",L"Checkmark",L"Häkchen",L"Confirmar",L"Valider",L"确认"},
        {L"Крестик",L"Cross",L"Kreuz",L"Cancelar",L"Annuler",L"取消"},
        {L"Обе кнопки",L"Both buttons",L"Beide anzeigen",L"Ambos",L"Les deux",L"全部显示"},
        {L"Pixelarticons",L"Pixelarticons",L"Pixelarticons",L"Pixelarticons",L"Pixelarticons",L"Pixelarticons"},
        {L"HackerNoon",L"HackerNoon",L"HackerNoon",L"HackerNoon",L"HackerNoon",L"HackerNoon"},
        {L"Retro 16",L"Retro 16",L"Retro 16",L"Retro 16",L"Retro 16",L"Retro 16"},
        {L"Оптика",L"Optics",L"Optik",L"Óptica",L"Optique",L"光学"},
        {L"Windows · Segoe",L"Windows · Segoe",L"Windows · Segoe",L"Windows · Segoe",L"Windows · Segoe",L"Windows · Segoe"},
    };
    if(id==18&&!ui.edit.v[SIDEBAR_SLIM]){
        static const LPCWSTR both[]={L"Логотип и название",L"Logo and name",L"Logo und Name",L"Logo y nombre",L"Logo et nom",L"标志和名称"};
        return both[currentLanguage];
    }
    return labels[id][currentLanguage];
}
// Disk mode 2 belongs to imported packs. Menu positions are independent of disk IDs.
static const struct { int mode,title; } builtinPacks[]={{0,1},{1,2},{4,46},{5,47},{6,48},{7,49},{8,50}};
enum { PK_BUILTINS=ARRAYSIZE(builtinPacks), PK_CUSTOM_LIMIT=22 };
static int packBuiltinIndex(int mode){
    for(int i=0;i<PK_BUILTINS;i++)if(builtinPacks[i].mode==mode)return i;
    return -1;
}
enum {
    IW_EDITOR, IW_BASE, IW_SAME
};
static LPCWSTR iconWord(int id){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Значки редактора", L"Editor icons", L"Editor-Symbole", L"Iconos del editor", L"Icônes de l’éditeur", L"编辑器图标"},
        {L"Если значка нет в наборе", L"Missing icon fallback", L"Fehlende Symbole", L"Iconos ausentes", L"Icônes manquantes", L"缺失图标时使用"},
        {L"Как в основном окне", L"Match main window", L"Wie im Hauptfenster", L"Igual que la ventana", L"Comme la fenêtre", L"与主窗口一致"}
    };
    return labels[id][currentLanguage];
}
static int packOptionPreview(HDC dc,int index,int height){
    if(index<0||index>=PK_BUILTINS)return 12;
    // Keep the small original grid crisp. Never load an imported folder for a menu preview.
    static const int samples[]={1,11,44};
    for(int i=0;i<(int)ARRAYSIZE(samples);i++){
        int role=samples[i],x=12+i*23,y=(height-16)/2;
        if(!packBlit(dc,role,builtinPacks[index].mode,u(x),u(y),u(16),ui.fg,255)&&roles[role].legacy>=0)
            glyph(dc,roles[role].legacy,x,y);
    }
    return 86;
}
static LPCWSTR packTitle(int id){
    if(id==PK_EDITOR||id==PK_BASE){
        int k=packBuiltinIndex(id==PK_BASE?ip.fallback:ip.editor);
        return k<0?iconWord(IW_SAME):P(builtinPacks[k].title);
    }
    switch(id){
        case PK_FOLDER:return P(3);
        case PK_LIST:{
            int i=packBuiltinIndex(ip.mode);
            return i>=0?P(builtinPacks[i].title):ip.name[0]?ip.name:P(27);
        }
        case PK_COLORS:return appearanceWord(LOOK_COLOR_LABEL);
        case PK_FONTS:return appearanceWord(LOOK_FONT_LABEL);
        case PK_SHAPE:return appearanceWord(LOOK_SHAPE_LABEL);
        case PK_ICONS:return appearanceWord(LOOK_ICON_LABEL);
        case PK_LABELS:return P(7);
        case PK_HEAD:return P(18+(!ui.edit.v[SHOW_LOGO]?2:0)+(!ui.edit.v[SHOW_TITLE]?1:0));
        case PK_MORE:return appearanceWord(LOOK_BAR_LABEL);
    }
    return L"";
}
static const int lookLinks[]={PK_COLORS,PK_MORE,PK_FONTS,PK_SHAPE,PK_ICONS};
static void packControls(void){
    for(int i=0;i<(int)ARRAYSIZE(lookLinks);i++){
        int id=lookLinks[i];
        item(7,id,packTitle(id),304,324+i/2*104,330,92,-1);
    }
    item(7,RESETLOOK,T(137),786,66,190,30,-1);
    item(7,LOAD_LOOK,T(265),586,648,190,38,-1);
    item(7,SAVE_LOOK,T(264),786,648,190,38,-1);
    item(8,PK_HEAD,packTitle(PK_HEAD),741,549,235,32,-1);
    item(LOOK_ICONS,PK_LIST,packTitle(PK_LIST),710,317,266,32,-1);
    item(LOOK_ICONS,PK_LABELS,packTitle(PK_LABELS),920,435,56,30,-1);
    for(int i=0;i<2;i++)item(LOOK_ICONS,PK_EDITOR+i,iconWord(i),741,356+i*39,235,32,-1);
    item(LOOK_ICONS,PK_FOLDER,packTitle(PK_FOLDER),742,605,234,34,-1);
}
static void packLabels(void){
    for(int i=0;i<ui.n;i++)if(ui.items[i].id>=PK_FOLDER&&ui.items[i].id<PK_END){
        HWND b=ui.items[i].w;int id=ui.items[i].id;
        SetWindowTextW(b,id>=PK_EDITOR?iconWord(id-PK_EDITOR):packTitle(id));
        if(id==PK_LIST)EnableWindow(b,!importProcess);
    }
}
static void placePack(int id,int *x,int *width){
    for(int i=0;i<(int)ARRAYSIZE(lookLinks);i++)if(id==lookLinks[i]){
        int span=ui.right-ui.left,half=(span-12)/2;
        *x=ui.left+(i%2?half+12:0);
        *width=i==4?span:i%2?span-half-12:half;
        return;
    }
}
static void paintIcons(HDC d){
    int left=ui.left,right=ui.right,span=right-left;
    row(d,313,39,P(4),NULL,278);
    for(int i=0;i<2;i++)row(d,352+i*39,39,iconWord(i),NULL,250);
    row(d,430,39,P(7),NULL,72);
    box(d,left,487,span,98,radiusFor(24),ui.flat,ui.edge);
    drawRect(d,left+16,536,span-32,1,ui.line);
    const int samples[2][12]={
        {0,1,2,3,4,5,6,7,8,9,10,11},
        {36,39,40,41,42,43,44,45,46,47,52,53}
    };
    int start=left+min(166,span/4);
    int room=right-start-20,items=max(1,min(12,room/30));
    for(int line=0;line<2;line++){
        int cy=512+line*49,size=16;
        textAt(d,left+16,cy-22,start-left-24,22,P(line?9:10),ui.body,ui.fg,0);
        WCHAR value[24];
        StringCchPrintfW(value,24,L"%d %s",size,currentLanguage==0?L"пкс":currentLanguage==5?L"像素":L"px");
        textAt(d,left+16,cy+2,start-left-24,19,value,ui.number,ui.dim,0);
        for(int i=0;i<items;i++){
            int x=start+MulDiv(room-size,i,max(1,items-1));
            int code=samples[line][i];
            if(!packBlit(d,code,line?ip.editor:-1,u(x),u(cy-size/2),min(128,u(size)),ui.ink,255)){
                if(roles[code].legacy>=0)sizedGlyph(d,roles[code].legacy,x,cy-size/2,size);
                else packBlit(d,code,1,u(x),u(cy-size/2),min(128,u(size)),ui.fg,255);
            }
        }
    }
    if(iconNotice)textAt(d,left,600,span-246,45,P(iconNotice),ui.small,ui.dim,0);
}
static void appearanceLink(HDC dc,int id,int w,int h,BOOL over,double heat);
static void drawPackButton(HDC dc,int id,int w,int h,BOOL over,double heat,int slot){
    int r=min(10,radiusFor(h));COLORREF fill=slideMix(ui.fill,ui.hi,heat);
    LPCWSTR label=packTitle(id);
    if(id==PK_LABELS){
        drawSwitch(dc,slot,!ui.edit.v[SIDEBAR_SLIM],heat);return;
    }
    if(id==PK_LIST||id==PK_HEAD||id==PK_FOLDER||id>=PK_EDITOR){
        buttonBox(dc,0,0,w,h,r,fill,ui.edge,FALSE);
        if(id==PK_FOLDER){
            if(!packBlit(dc,11,-1,u(13),u((h-16)/2),u(16),ui.fg,255))glyph(dc,roles[11].legacy,13,(h-16)/2);
            textAt(dc,33,0,w-39,h,label,ui.body,ui.fg,DT_CENTER);
        }else{
            int x=id==PK_LIST?packOptionPreview(dc,packBuiltinIndex(ip.mode),h):12;
            textAt(dc,x,0,w-x-29,h,label,ui.body,ui.fg,0);
            if(!packDraw(dc,L"common/dropdown",u(w-23),u((h-14)/2),u(14),ui.dim))
                textAt(dc,w-27,0,23,h,L"\xE70D",ui.symbol,ui.dim,DT_CENTER);
        }
        return;
    }
    appearanceLink(dc,id,w,h,over,heat);
}
