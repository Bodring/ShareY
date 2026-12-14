#pragma once
enum { MC_ALIGN=1,MC_FRONT=9,MC_FORWARD,MC_BACKWARD,MC_BACK,MC_DUP,MC_DELETE,MC_LOCK,MC_UNLOCK,
       MC_SAMPLE,MC_PASTE,MC_SAVE,MC_APPLY,MC_RESET,MC_GUIDES,MC_SAVE_FILE,MC_PNG };
static void editCommand(HWND w,int command){
    if(command>=MC_ALIGN&&command<MC_FRONT)alignPick(w,command-MC_ALIGN);
    else if(command>=MC_FRONT&&command<=MC_BACK)
        orderPick(w,command<=MC_FORWARD,command==MC_FRONT||command==MC_BACK);
    else switch(command){
        case MC_DUP:duplicatePick(w,12,12);break;
        case MC_DELETE:removeSelected(w);break;
        case MC_LOCK:case MC_UNLOCK:lockPick(w,command==MC_UNLOCK);break;
        case MC_SAMPLE:copyMarkStyle();break;
        case MC_PASTE:case MC_APPLY:applyMarkStyle(command==MC_APPLY);break;
        case MC_SAVE:saveMarkStyle();break;
        case MC_RESET:resetAngle(w);break;
        case MC_SAVE_FILE:case MC_PNG:saveDocument(w,command==MC_PNG);break;
        case MC_GUIDES:ed.guides=!ed.guides;ed.changedStyles|=1;break;
    }
}
static LPCWSTR editLabel(int cmd){
    static LPCWSTR const titles[][LANG_COUNT]={
        [MC_DUP]={L"Дублировать\tCtrl+D",L"Duplicate\tCtrl+D",L"Duplizieren\tCtrl+D",L"Duplicar\tCtrl+D",L"Dupliquer\tCtrl+D",L"创建副本\tCtrl+D"},
        [MC_DELETE]={L"Удалить\tDel",L"Delete\tDel",L"Löschen\tDel",L"Eliminar\tDel",L"Supprimer\tDel",L"删除\tDel"},
        [MC_RESET]={L"Сбросить поворот",L"Reset rotation",L"Drehung zurücksetzen",L"Restablecer rotación",L"Réinitialiser la rotation",L"重置旋转"},
        [MC_FRONT]={L"На передний план\tCtrl+Shift+]",L"Bring to front\tCtrl+Shift+]",L"In den Vordergrund\tCtrl+Shift+]",L"Traer al frente\tCtrl+Shift+]",L"Mettre au premier plan\tCtrl+Shift+]",L"置于顶层\tCtrl+Shift+]"},
        [MC_FORWARD]={L"На слой вперёд\tCtrl+]",L"Bring forward\tCtrl+]",L"Eine Ebene nach vorn\tCtrl+]",L"Traer hacia delante\tCtrl+]",L"Avancer d'un plan\tCtrl+]",L"上移一层\tCtrl+]"},
        [MC_BACKWARD]={L"На слой назад\tCtrl+[",L"Send backward\tCtrl+[",L"Eine Ebene nach hinten\tCtrl+[",L"Enviar hacia atrás\tCtrl+[",L"Reculer d'un plan\tCtrl+[",L"下移一层\tCtrl+["},
        [MC_BACK]={L"На задний план\tCtrl+Shift+[",L"Send to back\tCtrl+Shift+[",L"In den Hintergrund\tCtrl+Shift+[",L"Enviar al fondo\tCtrl+Shift+[",L"Mettre à l'arrière-plan\tCtrl+Shift+[",L"置于底层\tCtrl+Shift+["},
        [1]={L"По левому краю",L"Align left",L"Links ausrichten",L"Alinear a la izquierda",L"Aligner à gauche",L"左对齐"},
        [2]={L"По центру по горизонтали",L"Center horizontally",L"Horizontal zentrieren",L"Centrar horizontalmente",L"Centrer horizontalement",L"水平居中"},
        [3]={L"По правому краю",L"Align right",L"Rechts ausrichten",L"Alinear a la derecha",L"Aligner à droite",L"右对齐"},
        [4]={L"По верхнему краю",L"Align top",L"Oben ausrichten",L"Alinear arriba",L"Aligner en haut",L"顶端对齐"},
        [5]={L"По центру по вертикали",L"Center vertically",L"Vertikal zentrieren",L"Centrar verticalmente",L"Centrer verticalement",L"垂直居中"},
        [6]={L"По нижнему краю",L"Align bottom",L"Unten ausrichten",L"Alinear abajo",L"Aligner en bas",L"底端对齐"},
        [7]={L"Равные интервалы по горизонтали",L"Distribute horizontally",L"Horizontal verteilen",L"Distribuir horizontalmente",L"Répartir horizontalement",L"水平分布"},
        [8]={L"Равные интервалы по вертикали",L"Distribute vertically",L"Vertikal verteilen",L"Distribuir verticalmente",L"Répartir verticalement",L"垂直分布"},
        [MC_SAMPLE]={L"Копировать стиль\tCtrl+Alt+C",L"Copy style\tCtrl+Alt+C",L"Stil kopieren\tCtrl+Alt+C",L"Copiar estilo\tCtrl+Alt+C",L"Copier le style\tCtrl+Alt+C",L"复制样式\tCtrl+Alt+C"},
        [MC_PASTE]={L"Применить стиль\tCtrl+Alt+V",L"Paste style\tCtrl+Alt+V",L"Stil einfügen\tCtrl+Alt+V",L"Pegar estilo\tCtrl+Alt+V",L"Coller le style\tCtrl+Alt+V",L"粘贴样式\tCtrl+Alt+V"},
        [MC_SAVE]={L"Запомнить стиль инструмента",L"Save tool preset",L"Werkzeugstil speichern",L"Guardar estilo de herramienta",L"Enregistrer le style de l'outil",L"保存工具样式"},
        [MC_APPLY]={L"Применить сохранённый стиль",L"Apply tool preset",L"Gespeicherten Stil anwenden",L"Aplicar estilo guardado",L"Appliquer le style enregistré",L"应用已保存的样式"},
        [MC_LOCK]={L"Заблокировать\tCtrl+L",L"Lock\tCtrl+L",L"Sperren\tCtrl+L",L"Bloquear\tCtrl+L",L"Verrouiller\tCtrl+L",L"锁定\tCtrl+L"},
        [MC_UNLOCK]={L"Разблокировать все\tCtrl+Shift+L",L"Unlock all\tCtrl+Shift+L",L"Alle entsperren\tCtrl+Shift+L",L"Desbloquear todo\tCtrl+Shift+L",L"Tout déverrouiller\tCtrl+Shift+L",L"全部解锁\tCtrl+Shift+L"},
        [MC_GUIDES]={L"Умные направляющие",L"Smart guides",L"Intelligente Hilfslinien",L"Guías inteligentes",L"Repères commentés",L"智能参考线"}
    };
    return titles[cmd][currentLanguage];
}
static void editItem(HMENU menu,int cmd,BOOL enabled){
    AppendMenuW(menu,MF_STRING|(enabled?0:MF_GRAYED),cmd,editLabel(cmd));
}
static HMENU editMenu(void){
    HMENU menu=CreatePopupMenu();if(!menu)return NULL;
    BOOL locked=FALSE;
    for(int i=0;i<ed.n;i++)locked|=ed.list[i].locked;
    Mark *m=focusedMark();BOOL layer=ed.pick.count&&(!m||isLayer(m));
    if(ed.pick.count){
        editItem(menu,MC_DUP,ed.n+ed.pick.count<=MAX_MARKS);
        editItem(menu,MC_DELETE,TRUE);
        editItem(menu,MC_RESET,pickAngle()!=0);
        AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    }
    if(layer){
        for(int i=MC_FRONT;i<=MC_BACK;i++)editItem(menu,i,TRUE);
        AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    }
    if(ed.pick.count>1){
        for(int i=MC_ALIGN;i<MC_FRONT;i++)editItem(menu,i,i<=6||ed.pick.count>=3);
        AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    }
    if(m){
        editItem(menu,MC_SAMPLE,TRUE);
        editItem(menu,MC_PASTE,ed.hasSample);
        editItem(menu,MC_SAVE,TRUE);
        editItem(menu,MC_APPLY,ed.savedStyles&(1u<<m->tool));
        AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    }
    if(layer)editItem(menu,MC_LOCK,TRUE);
    editItem(menu,MC_UNLOCK,locked);
    AppendMenuW(menu,MF_STRING|(ed.guides?MF_CHECKED:0),MC_GUIDES,editLabel(MC_GUIDES));
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING,MC_SAVE_FILE,currentLanguage?L"Save editable project…\tCtrl+S":L"Сохранить проект со слоями…\tCtrl+S");
    if(inProject())AppendMenuW(menu,MF_STRING,MC_PNG,currentLanguage?L"Export PNG…\tCtrl+E":L"Экспортировать PNG…\tCtrl+E");
    return menu;
}
static BOOL markContext(HWND w,POINT p){
    if(!inStudio()||ed.action||shot.grip||(shot.down&&!shot.review)||ed.modal)return FALSE;
    if(!inProject()&&studioTool()!=4&&!ed.pick.count&&!hitObject(p)&&!lockedAt(p))return FALSE;
    leaveText(w,FALSE);
    int pos=pickGrip(p)?0:hitObject(p);
    if(pos&&!ed.pick.mask[pos-1])setFocusMark(w,pos);
    if(!studioPrepare())return TRUE;
    HMENU menu=editMenu();if(!menu)return TRUE;
    POINT at;GetCursorPos(&at);ed.modal=TRUE;
    if(GetCapture()==w)ReleaseCapture();
    int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,at.x,at.y,0,w,NULL);
    DestroyMenu(menu);
    if(w==shot.early){
        SetForegroundWindow(w);SetFocus(w);SetCapture(w);ed.modal=FALSE;
        if(cmd)editCommand(w,cmd);
    }
    return TRUE;
}
