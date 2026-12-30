#pragma once
// Only listed preferences participate. Folder, saved capture profiles,
// keyboard assignments, colour history and the other palette are never reset.
static const int resetPages[]={1,2,3,5,6,10};
static LPCWSTR defaultsLabel(int index){
    static const LPCWSTR names[][LANG_COUNT]={
        {L"Сбросить раздел",L"Reset section",L"Bereich zurücksetzen",L"Restablecer sección",L"Réinitialiser la section",L"重置此页"},
        {L"Сбросить параметр",L"Reset setting",L"Einstellung zurücksetzen",L"Restablecer ajuste",L"Réinitialiser ce réglage",L"重置此设置"},
        {L"Уже по умолчанию",L"Already at default",L"Bereits auf Standard",L"Ya es el valor predeterminado",L"Valeur par défaut déjà active",L"已是默认值"},
        {L"Вернуть настройки раздела «%s» к значениям по умолчанию?",L"Restore the default settings for “%s”?",
         L"Standardeinstellungen für „%s“ wiederherstellen?",L"¿Restablecer los ajustes de «%s»?",
         L"Restaurer les réglages par défaut de « %s » ?",L"恢复“%s”的默认设置吗？"},
        {L"Правила HDR для отдельных мониторов тоже сбросятся.",L"Per-monitor HDR rules will also be reset.",
         L"Auch die HDR-Regeln einzelner Monitore werden zurückgesetzt.",L"También se restablecerán las reglas HDR de cada pantalla.",
         L"Les règles HDR de chaque écran seront aussi réinitialisées.",L"每个显示器的 HDR 规则也将重置。"},
        {L"Сохранённые профили останутся без изменений.",L"Saved profiles will stay unchanged.",
         L"Gespeicherte Profile bleiben erhalten.",L"Los perfiles guardados no cambiarán.",
         L"Les profils enregistrés resteront inchangés.",L"已保存的配置不会改变。"},
        {L"Папка и файлы сохранятся. Галерея снова будет доступна.",L"Your folder and files will stay intact. The gallery will be enabled.",
         L"Ordner und Dateien bleiben erhalten. Die Galerie wird aktiviert.",L"Se conservarán la carpeta y los archivos. Se activará la galería.",
         L"Le dossier et les fichiers seront conservés. La galerie sera activée.",L"文件夹和文件不会更改，将启用图库。"}
    };
    return names[index][currentLanguage];
}
static BOOL defaultsPage(int page){
    for(size_t k=0;k<ARRAYSIZE(resetPages);k++)if(page==resetPages[k])return TRUE;
    return FALSE;
}
static void defaultsControls(void){
    for(size_t k=0;k<ARRAYSIZE(resetPages);k++){
        int page=resetPages[k];item(page,830+page,defaultsLabel(0),816,66,160,30,-1);
    }
}
static BOOL defaultsDraw(HDC dc,int id,int w,int h,BOOL hover){
    if(!defaultsPage(id-830))return FALSE;
    if(hover)buttonBox(dc,0,0,w,h,radiusFor(h),ui.fill,ui.edge,FALSE);
    textAt(dc,4,0,w-8,h,defaultsLabel(0),ui.small,ui.fg,DT_CENTER);
    return TRUE;
}

// A zero control ID means the complete section. All aliases, including
// sliders and segmented buttons, refer to one underlying value.
static BOOL defaultsPatch(Settings *s,int page,int id){
    static const struct {int page,key;} keys[]={
        {1,KEEP_WARM},{1,WARM_SECONDS},{1,QUICK},{1,FRAME_RATIO},
        {1,DETECT},{1,MAGNIFIER},{1,CURSOR},{1,SHADOW},{1,TOOLBAR_LINKED},
        {1,COMPACT},{1,FRAME_BUTTONS},{1,TOOLBAR},
        {3,SAVE},{3,COPY},{3,CAPTURE_SOUND},{3,ACTION_SOUND},
        {5,HISTORY_ON},
        {6,FMT},{6,THRESHOLD},{6,QUALITY},{6,COMPRESSION},{6,EXPORT_SCALE},
        {6,EXPORT_FILTER},{6,SCALE_ALL},
        {8,HEAD_HEIGHT},{8,HEAD_SIZE},{8,SHOW_LOGO},{8,SHOW_TITLE},{8,HEAD_SIDE},{8,HEAD_CENTER},{8,CAPTION_OPT},
        {LOOK_SHAPE,PIXEL_STEP},{9,ACCENT_TITLES},{9,ACCENT},{9,PAPER},{9,INK},{LOOK_SHAPE,RADIUS}
    };
    if(!id&&!defaultsPage(page))return FALSE;
    if(page==1){
        if(!id||id==REGION_DIM)s->dimPercent=20;
        if(!id||id==AUTO_BAR)s->autoBar=1;
        if(!id||id==SPACE_TEXT)s->spaceText=0;
        if(id==REGION_DIM||id==AUTO_BAR||id==SPACE_TEXT)return TRUE;
        if(!id||id==LENS_ZOOM)s->lensZoom=8;
        if(!id||id==LENS_GRID)s->lensGrid=1;
        if(id==LENS_ZOOM||id==LENS_GRID)return TRUE;
    }
    if(page==3){
        AfterPrefs base=defaultAfter();
        if(!id||id==FAST_PNG)s->fastPng=0;
        if(id==FAST_PNG)return TRUE;
        if(!id)s->after=base;
        if(id==AFTER_COMPACT){s->after.compact=1;return TRUE;}
        if(id==AFTER_SHOW){s->after.show=0;return TRUE;}
        if(afterOption(id)){
            setAfterValue(&s->after,id,afterValue(&base,id));
            if(id==AFTER_CLEAR)s->after.interval=base.interval;
            return TRUE;
        }
    }
    if(page==2){
        if(!id){ZeroMemory(&s->hdr,sizeof(s->hdr));s->v[HDR]=meta[HDR].def;}
        else if(id==OPT+HDR||id==HC_ON||id==HC_OFF){s->v[HDR]=meta[HDR].def;s->hdr.force=0;}
        else if(id>=HC_HEX&&id<=HC_HSL)s->hdr.format=0;
        else if(id==HC_RULE&&hdrCanAssign())return hdrSetRule(&s->hdr,hdrMonitor()->key,HDR_INHERIT);
        else return FALSE;
        return TRUE;
    }
    if(page==10){
        VideoPrefs base;videoLoad(&base,NULL);
        if(!id){
            // Restore the active presets, but keep both saved Custom choices.
            CopyMemory(s->video.value,base.value,sizeof(base.value));
            return TRUE;
        }
        int k=id-VIDEO_ID;
        if(k>=VID_HEVC&&k<VID_COUNT){videoChange(&s->video,k,base.value[k]);return TRUE;}
        if(k<0||k>=VID_MP4_PRESET)return FALSE;
        if(k>=VID_MP4_FPS){
            int f=k==VID_GIF_FPS||k==VID_GIF_WIDTH||k==VID_GIF_COLORS;
            if(s->video.value[VID_MP4_PRESET+f]!=VID_CUSTOM)return FALSE;
        }
        if(s->video.value[k]!=base.value[k])videoChange(&s->video,k,base.value[k]);
        return TRUE;
    }
    if(page==5){
        if(!id)ZeroMemory(&s->file,sizeof(s->file));
        else if(id>=FP_FIRST&&id<FP_FIRST+FP_COUNT){s->file.part[id-FP_FIRST]=0;return TRUE;}
    }
    if(page==6){
        if(formatChoice(id)>=0)id=OPT+FMT;
        else if(id==FMT_QUALITY)id=OPT+QUALITY;
        else if(id==FMT_COMPRESSION)id=OPT+COMPRESSION;
        else if(id==OUT_PRESET)id=OPT+EXPORT_SCALE;
    }
    if(page==LOOK_SHAPE){
        if(!id||id==FILL_SELECTION)s->fillOnly=FALSE;
        if(!id||id==ROUND_WINDOW)s->roundWindow=TRUE;
        if(!id||finishChoice(id))s->raised=FALSE;
        if(id==FILL_SELECTION||id==ROUND_WINDOW||finishChoice(id))return TRUE;
    }
    if(page==8&&(!id||id==ROLE_HEADER)){s->theme.unified=0;if(id)return TRUE;}
    if(page==9){
        if(!id)*activeRoles(s)=(ThemeRoles){0};
        if(id==ROLE_SURFACE){activeRoles(s)->surface=0;return TRUE;}
        if(id==ROLE_TINT||id==ROLE_MODE){activeRoles(s)->mode=activeRoles(s)->tint=0;return TRUE;}
    }
    if(page==8&&captionChoice(id))id=OPT+CAPTION_OPT;
    if(page==9&&id>=ACCENT_FIRST&&id<=ACCENT_AUTO)id=OPT+ACCENT;
    if(page==LOOK_SHAPE&&(id==RSLIDER||(id>=SHAPE&&id<SHAPE+3)))id=OPT+RADIUS;
    BOOL supported=FALSE;
    for(size_t k=0;k<ARRAYSIZE(keys);k++)if(keys[k].page==page&&(!id||id==OPT+keys[k].key)){
        int value=keys[k].key;
        s->v[value]=meta[value].def;supported=TRUE;
        if(value==RADIUS){s->v[STYLE]=0;syncRadiusChoice(s,FALSE);}
    }
    return supported;
}

static void defaultsCommit(HWND w,int page,int id){
    if(!w||w!=mainWnd||ui.tab!=page||ui.busy||ui.committing||!saveChanged()||ui.tab!=page)return;
    // Commit the explicit patch alone. Never re-read an unrelated edit box
    // or replace a user's current folder with the initial one.
    Settings next=cfg;
    if(!defaultsPatch(&next,page,id)||!memcmp(&next,&cfg,sizeof(next)))return;
    if(!storePrefs(&next)){report(w,T(206));return;}
    BOOL timeout=next.v[KEEP_WARM]!=cfg.v[KEEP_WARM]||next.v[WARM_SECONDS]!=cfg.v[WARM_SECONDS]||
                 next.v[QUICK]!=cfg.v[QUICK];
    BOOL panel=next.v[TOOLBAR]!=cfg.v[TOOLBAR]||next.v[COMPACT]!=cfg.v[COMPACT]||
               next.v[TOOLBAR_LINKED]!=cfg.v[TOOLBAR_LINKED]||page==9||page==LOOK_SHAPE;
    ui.busy=TRUE;
    const int edits[]={QUALITY,COMPRESSION,THRESHOLD,TOOLBAR,EXPORT_SCALE};
    for(size_t k=0;k<ARRAYSIZE(edits);k++){
        int key=edits[k];
        if(next.v[key]!=cfg.v[key])SetDlgItemInt(w,OPT+key,next.v[key],FALSE);
    }
    cfg=ui.edit=next;ui.busy=FALSE;ui.saved=TRUE;ui.modified=FALSE;
    if(timeout)quitIdle();
    if(page==2){hdrPage.copied=-1;hdrLabels();}
    if(page==3){profileMessage=-1;syncAfterActions();}
    if(page==6&&!id)formatInfo=0;
    if(page==9||page==LOOK_SHAPE)styleUI();
    if(panel)refreshRecordStyle();
    moveItems();
}

static BOOL defaultsMenu(HWND control,int id){
    if(!mainWnd||!control||ui.busy||ui.committing||menuAnchor||GetCapture())return FALSE;
    int page=ui.tab;
    // Preserve the standard edit menus for text and numeric input.
    if(id==FLD||(id>=OPT+QUALITY&&id<=OPT+SCALE)||id==OPT+EXPORT_SCALE)return FALSE;
    Settings probe=ui.edit;
    if(!defaultsPatch(&probe,page,id))return FALSE;
    BOOL changed=memcmp(&probe,&ui.edit,sizeof(probe))!=0;
    LPCWSTR label=defaultsLabel(changed?1:2);
    HWND owner=mainWnd;
    int selected=packMenu(id,&label,1,changed?-1:0,256);
    if(selected==0&&changed&&owner==mainWnd&&IsWindow(control))defaultsCommit(owner,page,id);
    return TRUE;
}
static void defaultsAction(HWND w,int id){
    int page=id-830;
    if(!w||w!=mainWnd||page!=ui.tab||!defaultsPage(page))return;
    WCHAR prompt[512];
    StringCchPrintfW(prompt,ARRAYSIZE(prompt),defaultsLabel(3),pages[page]);
    if(page==2||page==3||page==5||page==10){
        StringCchCatW(prompt,ARRAYSIZE(prompt),L"\n\n");
        StringCchCatW(prompt,ARRAYSIZE(prompt),defaultsLabel(page==2?4:page==5?6:5));
    }
    if(!testing&&MessageBoxW(w,prompt,defaultsLabel(0),MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
    defaultsCommit(w,page,0);
}
