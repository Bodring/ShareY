#pragma once
enum { VIDEO_ID=650, VIDEO_MP4_TAB=VIDEO_ID+VID_COUNT, VIDEO_GIF_TAB, VIDEO_ADV_TAB, VIDEO_RECOVER };
static int videoTab;
static void recPickEdges(HDC dc,RECT r);
static void recDropDashes(void);
static LPCWSTR videoLabel(int n){
    static const LPCWSTR names[][LANG_COUNT]={
        {L"Задержка перед стартом",L"Start delay",L"Startverzögerung",L"Retardo de inicio",L"Délai de démarrage",L"开始延迟"},
        {L"Указатель мыши",L"Mouse pointer",L"Mauszeiger",L"Puntero del ratón",L"Pointeur de la souris",L"鼠标指针"},
        {L"Пунктирная рамка",L"Dashed border",L"Gestrichelter Rahmen",L"Borde discontinuo",L"Cadre en pointillés",L"虚线边框"},
        {L"Затемнять экран вокруг области",L"Dim the rest of the screen",L"Übrigen Bildschirm abdunkeln",L"Oscurecer el resto de la pantalla",L"Assombrir le reste de l’écran",L"调暗录制区域以外的屏幕"},
        {L"Частота кадров",L"Frame rate",L"Bildrate",L"Fotogramas por segundo",L"Fréquence d’images",L"帧率"},
        {L"Качество видео",L"Video quality",L"Videoqualität",L"Calidad de vídeo",L"Qualité vidéo",L"视频质量"},
        {L"Частота кадров",L"Frame rate",L"Bildrate",L"Fotogramas por segundo",L"Fréquence d’images",L"帧率"},
        {L"Палитра GIF",L"GIF palette",L"GIF-Farbpalette",L"Paleta GIF",L"Palette GIF",L"GIF 调色板"},
        {L"Во время записи",L"While recording",L"Während der Aufnahme",L"Durante la grabación",L"Pendant l’enregistrement",L"录制时"},
        {L"Завершить и сохранить",L"Stop and save",L"Beenden und speichern",L"Detener y guardar",L"Arrêter et enregistrer",L"结束并保存"},
        {L"Отменить без сохранения",L"Discard recording",L"Aufnahme verwerfen",L"Descartar la grabación",L"Annuler sans enregistrer",L"取消且不保存"},
        {L"Видео MP4",L"MP4 video",L"MP4-Video",L"Vídeo MP4",L"Vidéo MP4",L"MP4 视频"},
        {L"Анимация GIF",L"Animated GIF",L"Animiertes GIF",L"GIF animado",L"GIF animé",L"GIF 动画"},
        {L"Чем ниже CRF, тем выше качество и больше файл",L"Lower CRF improves quality and increases file size",L"Niedriger CRF erhöht Qualität und Dateigröße",L"Un CRF bajo aumenta la calidad y el tamaño",L"Un CRF bas augmente la qualité et la taille",L"CRF 越低，质量越高，文件越大"},
        {L"Больше цветов для плавных переходов",L"More colors give smoother gradients",L"Mehr Farben für weichere Verläufe",L"Más colores para degradados más suaves",L"Plus de couleurs pour des dégradés plus lisses",L"更多颜色可使渐变更平滑"},
        {L"Сразу",L"Immediately",L"Sofort",L"De inmediato",L"Immédiatement",L"立即"},
        {L"Как на снимках",L"Match screenshots",L"Wie bei Screenshots",L"Como en las capturas",L"Comme les captures",L"与截图相同"},
        {L"Показывать",L"Show",L"Anzeigen",L"Mostrar",L"Afficher",L"显示"},
        {L"Скрывать",L"Hide",L"Ausblenden",L"Ocultar",L"Masquer",L"隐藏"},
        {L"Меньше файл",L"Smaller file",L"Kleinere Datei",L"Archivo más pequeño",L"Fichier plus petit",L"较小文件"},
        {L"Баланс",L"Balanced",L"Ausgewogen",L"Equilibrado",L"Équilibré",L"均衡"},
        {L"Выше качество",L"Higher quality",L"Höhere Qualität",L"Mayor calidad",L"Qualité supérieure",L"更高质量"},
        {L"%d с",L"%d s",L"%d s",L"%d s",L"%d s",L"%d 秒"},
        {L"%d кадр/с",L"%d fps",L"%d fps",L"%d fps",L"%d i/s",L"%d 帧/秒"},
        {L"До %d цветов",L"Up to %d colors",L"Bis zu %d Farben",L"Hasta %d colores",L"Jusqu’à %d couleurs",L"最多 %d 色"},
        {L"Свои",L"Custom",L"Benutzerdefiniert",L"Personalizado",L"Personnalisé",L"自定义"},
        {L"Сжатие",L"Compression",L"Komprimierung",L"Compresión",L"Compression",L"压缩"},
        {L"Ручная настройка",L"Manual settings",L"Manuelle Einstellungen",L"Ajustes manuales",L"Réglages manuels",L"手动设置"},
        {L"Максимальная ширина",L"Maximum width",L"Maximale Breite",L"Ancho máximo",L"Largeur maximale",L"最大宽度"},
        {L"Маленькие области не увеличиваются",L"Smaller regions are never enlarged",L"Kleinere Bereiche werden nicht vergrößert",L"No se amplían las áreas más pequeñas",L"Les petites zones ne sont pas agrandies",L"不会放大较小区域"},
        {L"Исходная ширина",L"Original width",L"Originalbreite",L"Ancho original",L"Largeur d’origine",L"原始宽度"},
        {L"До %d пкс",L"Up to %d px",L"Bis zu %d px",L"Hasta %d px",L"Jusqu’à %d px",L"最多 %d 像素"},
        {L"Пример",L"Example",L"Beispiel",L"Ejemplo",L"Exemple",L"示例"},
        {L"Кодек MP4",L"MP4 codec",L"MP4-Codec",L"Códec MP4",L"Codec MP4",L"MP4 编码器"},
        {L"Битрейт MP4",L"MP4 bitrate",L"MP4-Bitrate",L"Bitrate MP4",L"Débit MP4",L"MP4 码率"},
        {L"Микрофон",L"Microphone",L"Mikrofon",L"Micrófono",L"Microphone",L"麦克风"},
        {L"Системный звук",L"System audio",L"Systemton",L"Audio del sistema",L"Son du système",L"系统音频"},
        {L"%d Мбит/с",L"%d Mbps",L"%d Mbit/s",L"%d Mbps",L"%d Mbit/s",L"%d Mbps"},
        {L"По профилю (CRF)",L"Profile (CRF)",L"Profil (CRF)",L"Perfil (CRF)",L"Profil (CRF)",L"配置 (CRF)"},
        {L"Пауза",L"Pause",L"Pause",L"Pausa",L"Pause",L"暂停"},
        {L"Продолжить",L"Resume",L"Fortsetzen",L"Reanudar",L"Reprendre",L"继续"},
        {L"Обрезать копию…",L"Trim a copy…",L"Kopie kürzen…",L"Recortar copia…",L"Découper une copie…",L"剪辑副本…"},
        {L"Восстановить MP4…",L"Recover MP4…",L"MP4 wiederherstellen…",L"Recuperar MP4…",L"Récupérer MP4…",L"恢复 MP4…"},
        {L"Звук недоступен. Проверьте устройства и разрешения.",L"Audio unavailable. Check devices and permissions.",L"Audio nicht verfügbar. Geräte und Rechte prüfen.",L"Comprueba los dispositivos y permisos de audio.",L"Vérifiez les appareils et les autorisations audio.",L"请检查音频设备和权限。"},
        {L"Мало места на диске",L"Low disk space",L"Zu wenig Speicherplatz",L"Espacio insuficiente",L"Espace insuffisant",L"磁盘空间不足"},
        {L"Кодировщик HEVC недоступен",L"HEVC encoder unavailable",L"HEVC nicht verfügbar",L"HEVC no disponible",L"HEVC indisponible",L"HEVC 编码器不可用"},
        {L"Выбор CRF отключит ручной битрейт",L"Selecting CRF turns off manual bitrate",L"CRF deaktiviert die manuelle Bitrate",L"CRF desactiva el bitrate manual",L"Le CRF désactive le débit manuel",L"选择 CRF 会关闭手动码率"}
    };
    return names[n][currentLanguage];
}
static LPCWSTR videoTitle(int k){
    if(k>=VID_HEVC)return videoLabel(33+k-VID_HEVC);
    if(k>=VID_MP4_PRESET)return videoLabel(11+k-VID_MP4_PRESET);
    return videoLabel(k>=VID_MP4_WIDTH?28:k);
}
static LPCWSTR videoChoice(int k,int value,WCHAR buf[64]){
    if(k==VID_HEVC)return value?L"HEVC (H.265)":L"H.264";
    if(k==VID_BITRATE){
        if(!value)return videoLabel(38);
        StringCchPrintfW(buf,64,videoLabel(37),value);return buf;
    }
    if(k==VID_POINTER)return videoLabel(16+value);
    if(k==VID_DELAY&&!value)return videoLabel(15);
    if(k>=VID_MP4_PRESET)return videoLabel(value==VID_CUSTOM?25:19+value);
    if(k>=VID_MP4_WIDTH&&!value)return videoLabel(30);
    LPCWSTR fmt=k==VID_MP4_CRF?L"CRF %d":videoLabel(k>=VID_MP4_WIDTH?31:k==VID_DELAY?22:k==VID_GIF_COLORS?24:23);
    StringCchPrintfW(buf,64,fmt,value);
    return buf;
}
static void videoControls(void){
    // Logical order is also keyboard traversal order.
    for(int k=0;k<VID_MP4_FPS;k++)item(10,VIDEO_ID+k,videoTitle(k),0,0,206,32,-1);
    for(int k=VID_MP4_PRESET;k<=VID_GIF_PRESET;k++)item(10,VIDEO_ID+k,videoTitle(k),0,0,206,32,-1);
    item(10,VIDEO_MP4_TAB,L"MP4",0,0,99,32,-1);
    item(10,VIDEO_GIF_TAB,L"GIF",0,0,99,32,-1);
    item(10,VIDEO_ADV_TAB,L"MP4 +",0,0,99,32,-1);
    item(10,VIDEO_RECOVER,videoLabel(42),0,0,206,32,-1);
    for(int k=VID_HEVC;k<VID_COUNT;k++)item(10,VIDEO_ID+k,videoTitle(k),0,0,206,32,-1);
    for(int f=0;f<2;f++)for(int j=0;j<3;j++){
        int k=videoFields[f][j];item(10,VIDEO_ID+k,videoTitle(k),0,0,206,32,-1);
    }
}
static void videoEnter(void){
    SetDlgItemTextW(mainWnd,VIDEO_RECOVER,videoLabel(42));
    for(int k=0;k<VID_COUNT;k++)SetDlgItemTextW(mainWnd,VIDEO_ID+k,videoTitle(k));
}
static void videoLeave(void){if(!recordActive())recDropDashes();}
enum { VID_TOP_Y=112, VID_TAB_Y=524 };
static const int videoY[VID_COUNT]={204,244,284,324,563,655,563,655,603,603,407,459,562,600,638,676};
static BOOL videoPlace(int id,int *x,int *y,int *width,int *height){
    if(id==VIDEO_RECOVER){*x=ui.left;*y=VID_TAB_Y;*width=min(242,ui.right-ui.left-222);*height=32;return videoTab==2;}
    if(id>=VIDEO_MP4_TAB&&id<=VIDEO_ADV_TAB){
        *x=ui.right-206+(id-VIDEO_MP4_TAB)*70;*y=VID_TAB_Y;*width=66;*height=32;return TRUE;
    }
    int k=id-VIDEO_ID;if(k<0||k>=VID_COUNT)return FALSE;
    if(k>=VID_HEVC&&videoTab!=2)return FALSE;
    if(videoTab==2&&k>=VID_MP4_FPS&&k<VID_MP4_PRESET)return FALSE;
    if(k>=VID_MP4_FPS&&k<VID_MP4_PRESET&&k!=videoFields[videoTab][0]&&
        k!=videoFields[videoTab][1]&&k!=videoFields[videoTab][2])return FALSE;
    BOOL toggle=k==VID_FRAME||k==VID_SHADE||k==VID_MIC||k==VID_SOUND;
    *width=toggle?56:206;*height=toggle?30:32;
    int rowHeight=k>=VID_HEVC?38:k<=VID_MP4_FPS||k==VID_GIF_FPS?40:52;
    *x=ui.right-*width;*y=videoY[k]+(rowHeight-*height)/2;
    return TRUE;
}
// A tiny illustration painted in the page's own DC. No capture, timer or thumbnail.
static void videoExample(HDC d){
    const VideoPrefs *p=&ui.edit.video;
    int x=ui.right-206,y=VID_TOP_Y;
    RECT r={u(x+35),u(y+13),u(x+172),u(y+69)};
    int dim=videoValue(p,VID_SHADE);
    for(int pass=0;pass<=dim;pass++){
        int saved=SaveDC(d);
        if(pass)ExcludeClipRect(d,r.left,r.top,r.right,r.bottom);
        COLORREF paper=pass?mix(ui.fill,RGB(10,13,20),22):ui.fill;
        COLORREF line=mix(paper,ui.fg,pass?14:21);
        COLORREF accent=pass?mix(ui.accent,RGB(10,13,20),28):ui.accent;
        glyphBox(d,x,y,206,82,min(12,radiusFor(82)),paper,noOutline()?paper:pass?mix(paper,ui.fg,9):ui.edge);
        glyphBox(d,x+18,y+24,43,34,4,mix(paper,accent,54),mix(paper,accent,54));
        glyphBox(d,x+70,y+25,60,4,2,accent,accent);
        glyphBox(d,x+70,y+36,116,3,1,line,line);
        glyphBox(d,x+70,y+44,100,3,1,line,line);
        glyphBox(d,x+70,y+52,75,3,1,line,line);
        RestoreDC(d,saved);
    }
    if(videoValue(p,VID_FRAME))recPickEdges(d,r);
    if(videoPointer(p,ui.edit.v[CURSOR])){
        // This is a shared system cursor, not the annotation tool's icon.
        DrawIconEx(d,u(x+132),u(y+37),LoadCursorW(NULL,IDC_ARROW),u(27),u(27),0,NULL,DI_NORMAL);
    }
}
static void videoPaint(HDC d){
    int x=ui.left,width=ui.right-x-222;
    textAt(d,x,VID_TOP_Y,width,24,videoLabel(8),ui.heading,ui.fg,0);
    for(int i=0;i<2;i++){
        int y=VID_TOP_Y+28+24*i;
        textAt(d,x,y,46,21,i?L"Esc":L"Enter",ui.body,ui.accent,0);
        textAt(d,x+51,y,width-51,21,videoLabel(9+i),ui.body,ui.fg,0);
    }
    videoExample(d);divider(d,videoY[VID_DELAY]);
    for(int k=0;k<VID_MP4_FPS;k++)row(d,videoY[k],40,videoTitle(k),NULL,k==VID_FRAME||k==VID_SHADE||k==VID_MIC||k==VID_SOUND?66:218);
    section(d,378,videoLabel(26));
    for(int f=0;f<2;f++){
        WCHAR label[192],text[3][64];LPCWSTR item[3];
        for(int j=0;j<3;j++){
            int k=videoFields[f][j];
            item[j]=videoChoice(k,videoValue(&ui.edit.video,k),text[j]);
        }
        if(!f&&videoValue(&ui.edit.video,VID_BITRATE))item[2]=videoChoice(VID_BITRATE,videoValue(&ui.edit.video,VID_BITRATE),text[2]);
        StringCchPrintfW(label,ARRAYSIZE(label),L"%s   ·   %s   ·   %s",item[0],item[1],item[2]);
        row(d,videoY[VID_MP4_PRESET+f],52,videoLabel(11+f),label,218);
    }
    if(videoTab!=2)textAt(d,x,VID_TAB_Y,width,32,videoLabel(27),ui.heading,ui.fg,0);
    divider(d,videoY[VID_MP4_FPS]);
    if(videoTab==2){
        for(int k=VID_HEVC;k<VID_COUNT;k++)row(d,videoY[k],38,videoTitle(k),NULL,k>=VID_MIC?66:218);
        return;
    }
    row(d,videoY[VID_MP4_FPS],40,videoLabel(4),NULL,218);
    int limit=videoValue(&ui.edit.video,videoTab?VID_GIF_WIDTH:VID_MP4_WIDTH);
    WCHAR example[96];
    if(limit){
        // Mirror the Lanczos resize and even H.264 frame padding in recCodec.
        int height=MulDiv(2160,limit,3840);
        if(!videoTab)height+=height&1;
        StringCchPrintfW(example,ARRAYSIZE(example),L"%s   3840 × 2160   →   %d × %d",videoLabel(32),limit,height);
    }
    row(d,videoY[VID_MP4_WIDTH],52,videoLabel(28),limit?example:videoLabel(29),218);
    row(d,videoY[VID_MP4_CRF],52,videoLabel(videoTab?7:5),
        videoTab?videoLabel(14):videoValue(&ui.edit.video,VID_BITRATE)?videoLabel(46):videoLabel(13),218);
}
static BOOL videoDraw(HDC dc,int id,int w,int h,BOOL hover){
    if(id>=VIDEO_MP4_TAB&&id<=VIDEO_ADV_TAB){
        BOOL selected=videoTab==id-VIDEO_MP4_TAB;
        COLORREF fill=hover?ui.hi:ui.fill;
        buttonBox(dc,0,0,w,h,radiusFor(h),selected?mix(fill,ui.accent,15):fill,selected?ui.accent:ui.edge,selected);
        labelAt(dc,0,0,w,h,id==VIDEO_MP4_TAB?L"MP4":id==VIDEO_ADV_TAB?L"MP4 +":L"GIF",ui.fg,DT_CENTER);return TRUE;
    }
    if(id==VIDEO_RECOVER){
        buttonBox(dc,0,0,w,h,radiusFor(h),hover?ui.hi:ui.fill,ui.edge,FALSE);
        labelAt(dc,0,0,w,h,videoLabel(42),ui.fg,DT_CENTER);return TRUE;
    }
    int k=id-VIDEO_ID;if(k<0||k>=VID_COUNT)return FALSE;
    int v=videoValue(&ui.edit.video,k);
    if(k==VID_FRAME||k==VID_SHADE||k==VID_MIC||k==VID_SOUND){
        COLORREF track=v?ui.accent:hover?ui.dim:ui.edge,dot=v?ui.bg:ui.fg;
        box(dc,12,5,42,21,11,track,track);
        box(dc,v?36:15,8,15,15,8,dot,dot);
    }else{
        BOOL open=menuAnchor==GetDlgItem(mainWnd,id);
        buttonBox(dc,0,0,w,h,radiusFor(h),open?mix(ui.fill,ui.accent,9):hover?ui.hi:ui.fill,open?mix(ui.fill,ui.accent,57):ui.edge,open);
        WCHAR buf[64];textAt(dc,12,0,w-38,h,videoChoice(k,v,buf),ui.body,ui.fg,0);
        if(open||!packDraw(dc,L"common/dropdown",u(w-21),u((h-14)/2),u(14),ui.dim))
            textAt(dc,w-24,0,21,h,open?L"\xE70E":L"\xE70D",ui.symbol,open?ui.accent:ui.dim,DT_CENTER);
    }
    return TRUE;
}
static BOOL videoAction(HWND w,int id){
    if(id==VIDEO_RECOVER){movieDialog(NULL);return TRUE;}
    if(id>=VIDEO_MP4_TAB&&id<=VIDEO_ADV_TAB){
        videoTab=id-VIDEO_MP4_TAB;moveItems();return TRUE;
    }
    int k=id-VIDEO_ID;if(k<0||k>=VID_COUNT)return FALSE;
    int value=videoValue(&ui.edit.video,k);
    if(k==VID_FRAME||k==VID_SHADE||k==VID_MIC||k==VID_SOUND)value=!value;
    else{
        HWND anchor=GetDlgItem(w,id);
        HMENU menu=CreatePopupMenu();if(!menu)return TRUE;
        optionWidth=206;
        for(int i=0;i<videoMeta[k].count;i++){
            WCHAR buf[64];int candidate=videoMeta[k].values[i];
            StringCchCopyW(optionList[i].title,64,videoChoice(k,candidate,buf));
            optionList[i].face=optionList[i].theme=-1;optionList[i].checked=candidate==value;
            AppendMenuW(menu,MF_STRING,i+1,optionList[i].title);
        }
        RECT r;GetWindowRect(anchor,&r);
        int pick=(int)trackSheet(menu,SHEET_OPT,anchor,w,(POINT){r.right,r.bottom})-1;
        DestroyMenu(menu);
        if(!mainWnd||pick<0||pick>=videoMeta[k].count)return TRUE;
        value=videoMeta[k].values[pick];
    }
    if(k==VID_MP4_CRF&&ui.edit.video.value[VID_BITRATE]){
        videoChange(&ui.edit.video,VID_BITRATE,0);requestSave();moveItems();
    }
    if(value!=ui.edit.video.value[k]){
        videoChange(&ui.edit.video,k,value);
        if(k>=VID_MP4_PRESET&&k<=VID_GIF_PRESET)videoTab=k-VID_MP4_PRESET;
        requestSave();moveItems();
    }
    return TRUE;
}
