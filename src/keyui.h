#pragma once
// The edit mode only observes messages addressed to the currently focused button.
#define KEY_BUTTON 510
#define KEY_RESET 518
#define KEY_RETRY 519
#define KEY_RESTORE 520
static void requestSave(void);
static BOOL keyHelp;
static int keyEditing=-1,keyResetHint=-1;
static WCHAR keyError[152];
enum { KEY_ROW_HEIGHT=37, KEY_NOTE_Y=626 };
static const int keyTop[KEY_COUNT]={203,240,277,390,427,504,541,314};
static LPCWSTR bindingText(int index){
    static const LPCWSTR labels[][LANG_COUNT]={
        {L"Снимки экрана",L"Screenshots",L"Bildschirmfotos",L"Capturas de pantalla",L"Captures d’écran",L"屏幕截图"},
        {L"Инструменты",L"Tools",L"Werkzeuge",L"Herramientas",L"Outils",L"工具"},
        {L"Вернуть для «%s» сочетание %s",L"Reset “%s” to %s",L"„%s“ auf %s zurücksetzen",L"Restablecer «%s» a %s",L"Rétablir %s avec le raccourci %s",L"将“%s”还原为 %s"},
        {L"Сочетание %s занято. Текущее назначение сохранено.",L"%s is in use. Your current shortcut was kept.",
         L"%s ist belegt. Das bisherige Kürzel bleibt erhalten.",L"%s está en uso. Se mantiene el atajo actual.",
         L"%s est déjà utilisé. Le raccourci actuel est conservé.",L"%s 已被占用。已保留当前快捷键。"}
    };
    return labels[index][currentLanguage];
}
static void endKeyEdit(void){
    keyEditing=keyResetHint=-1;keyError[0]=0;
}
static LRESULT CALLBACK bindingFocus(HWND w,UINT msg,WPARAM a,LPARAM b,UINT_PTR sub,DWORD_PTR data){
    if(msg==WM_KILLFOCUS&&keyEditing==(int)data){
        endKeyEdit();
        if(mainWnd&&ui.ready)repaint();
    }
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,bindingFocus,sub);
    return DefSubclassProc(w,msg,a,b);
}
static LRESULT CALLBACK resetFocus(HWND w,UINT msg,WPARAM a,LPARAM b,UINT_PTR sub,DWORD_PTR data){
    if(msg==WM_MOUSEMOVE||msg==WM_SETFOCUS||msg==WM_MOUSELEAVE||msg==WM_KILLFOCUS){
        int old=keyResetHint;
        if(msg==WM_MOUSEMOVE||msg==WM_SETFOCUS)keyResetHint=(int)data;
        else if(old==(int)data)keyResetHint=-1;
        if(old!=keyResetHint&&mainWnd&&ui.ready&&ui.tab==4){
            RECT note={u(ui.left),u(KEY_NOTE_Y-3),u(ui.right),u(KEY_NOTE_Y+86)};
            InvalidateRect(mainWnd,&note,FALSE);
        }
    }
    if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,resetFocus,sub);
    return DefSubclassProc(w,msg,a,b);
}
static void updateKeyReset(int i){
    HWND button=GetDlgItem(mainWnd,KEY_RESTORE+i);
    if(!button)return;
    BOOL changed=keyValue(&ui.edit,i)!=keyDefault(i);
    if(!changed&&GetFocus()==button)SetFocus(GetDlgItem(mainWnd,KEY_BUTTON+i));
    if(!!IsWindowEnabled(button)!=changed)EnableWindow(button,changed);
    WCHAR shortcut[96],title[180];
    keyDescription(keyDefault(i),shortcut,ARRAYSIZE(shortcut));
    StringCchPrintfW(title,ARRAYSIZE(title),bindingText(2),keyName[i],shortcut);
    SetWindowTextW(button,title);
}
static void keyControls(void){
    toggle(4,KEYS,T(20),123);
    static const int order[KEY_COUNT]={0,1,2,7,3,4,5,6};
    for(int j=0;j<KEY_COUNT;j++){
        int i=order[j];
        int y=keyTop[i]+(KEY_ROW_HEIGHT-32)/2;
        HWND button=item(4,KEY_BUTTON+i,keyName[i],746,y,230,32,-1);
        if(button)SetWindowSubclass(button,bindingFocus,2,(DWORD_PTR)i);
        HWND reset=item(4,KEY_RESTORE+i,L"",706,y,32,32,-1);
        if(reset)SetWindowSubclass(reset,resetFocus,3,(DWORD_PTR)i);
        updateKeyReset(i);
    }
    item(4,KEY_HELP,commandWord(CW_KEYS),304,585,225,34,-1);
    item(4,KEY_RESET,T(21),614,585,186,34,-1);
    item(4,KEY_RETRY,T(22),808,585,168,34,-1);
}
static int keyState(int i,unsigned conflicts){
    int value=keyValue(&ui.edit,i);
    return i==keyEditing?27:!value?28:!ui.edit.v[KEYS]?29:
        value!=keyValue(&cfg,i)||!cfg.v[KEYS]?30:conflicts&(1u<<i)?31:26;
}
static LPCWSTR keyStatus(int state){
    return state==31?shortcutWord(KH_TAKEN):state==30?shortcutWord(KH_WAIT):
        state==27?shortcutWord(KH_WRITING):T(state);
}
static void keyAccessibleName(int i,LPCWSTR status){
    WCHAR key[96],title[300],present[300];
    keyDescription(keyValue(&ui.edit,i),key,ARRAYSIZE(key));
    StringCchPrintfW(title,ARRAYSIZE(title),L"%s · %s · %s",keyName[i],key,status);
    GetDlgItemTextW(mainWnd,KEY_BUTTON+i,present,ARRAYSIZE(present));
    if(lstrcmpW(present,title))SetDlgItemTextW(mainWnd,KEY_BUTTON+i,title);
}
static void paintWindowKeys(HDC d){
    static const LPCWSTR keys[]={L"Ctrl+K",L"Ctrl+F",L"Ctrl+Shift+F",L"Ctrl+,",
        L"Alt+← / →",L"Ctrl+B",L"Ctrl+Shift+B",L"F1 / ?"};
    int span=(ui.right-ui.left+12)/2;
    for(int i=0;i<8;i++){
        int x=ui.left+span*(i/4),y=KEY_NOTE_Y+(i%4)*21;
        textAt(d,x,y,105,21,keys[i],ui.number,ui.activePage,0);
        textAt(d,x+107,y,span-117,21,shortcutWord(KH_PALETTE+i),ui.small,ui.fg,0);
    }
}
static void paintKeys(HDC d){
    static unsigned labels=LANG_COUNT;
    if(labels!=currentLanguage){
        labels=currentLanguage;
        for(int i=0;i<KEY_COUNT;i++)updateKeyReset(i);
    }
    formCard(d,112,52);formCard(d,203,148);formCard(d,390,74);formCard(d,504,74);
    row(d,112,52,T(24),T(25),80);
    section(d,172,bindingText(0));
    section(d,358,T(59));
    section(d,472,bindingText(1));
    unsigned conflicts=keyConflicts();
    COLORREF warning=ui.edit.side==1?RGB(154,74,4):RGB(255,184,110);
    int l=ui.left,r=ui.right;
    for(int i=0;i<KEY_COUNT;i++){
        int state=keyState(i,conflicts);
        LPCWSTR status=keyStatus(state);
        keyAccessibleName(i,status);
        COLORREF fg=state==31?warning:state==27||state==30?ui.activePage:ui.dim;
        COLORREF dot=state==26?(ui.contrast?ui.fg:ui.edit.side==1?RGB(18,118,83):RGB(86,209,158)):fg;
        int y=keyTop[i],gap=min(425,326+(r-l)/7);
        row(d,y,KEY_ROW_HEIGHT,keyName[i],NULL,gap);
        box(d,r-280,y+(KEY_ROW_HEIGHT-8)/2,8,8,4,state==28||state==29?ui.bg:dot,dot);
        textAt(d,r-gap+3,y,gap-290,KEY_ROW_HEIGHT,status,ui.small,fg,DT_RIGHT);
    }
    if(keyHelp&&!keyError[0]&&keyEditing<0&&keyResetHint<0){paintWindowKeys(d);return;}
    LPCWSTR note;WCHAR help[180];
    if(keyError[0])note=keyError;
    else if(keyEditing>=0)note=T(32);
    else if(keyResetHint>=0&&GetDlgItemTextW(mainWnd,KEY_RESTORE+keyResetHint,help,ARRAYSIZE(help)))note=help;
    else if(conflicts&&ui.edit.v[KEYS])note=T(33);
    else note=T(34);
    textAt(d,l,KEY_NOTE_Y,r-l,25,note,ui.body,keyError[0]?warning:ui.dim,0);
    textAt(d,l,KEY_NOTE_Y+28,r-l,25,T(36),ui.small,ui.dim,0);
    textAt(d,l,KEY_NOTE_Y+54,r-l,25,T(35),ui.small,ui.dim,0);
}
static BOOL drawKey(HDC d,int id,int w,int h,BOOL hover){
    if(id==KEY_HELP){
        buttonBox(d,0,0,w,h,radiusFor(h),hover?ui.hi:keyHelp?mix(ui.bg,ui.accent,13):ui.fill,
            keyHelp?ui.activePage:ui.edge,keyHelp);
        textAt(d,11,0,w-34,h,commandWord(CW_KEYS),ui.body,keyHelp?ui.activePage:ui.fg,0);
        textAt(d,w-29,0,24,h,keyHelp?L"\xE70E":L"\xE70D",ui.symbol,ui.ink,DT_CENTER);return TRUE;
    }
    if(id>=KEY_RESTORE&&id<KEY_RESTORE+KEY_COUNT){
        int index=id-KEY_RESTORE;
        if(keyValue(&ui.edit,index)==keyDefault(index))return TRUE;
        BOOL hot=hover||GetFocus()==GetDlgItem(mainWnd,id);
        if(hot)buttonBox(d,0,0,w,h,radiusFor(h),ui.hi,ui.edge,FALSE);
        if(!packDraw(d,L"common/refresh",u(9),u(9),u(14),hot?ui.accent:ui.dim))
            textAt(d,0,0,w,h,L"\xE72C",ui.symbol,hot?ui.accent:ui.dim,DT_CENTER);
        return TRUE;
    }
    if(id<KEY_BUTTON||id>KEY_RETRY)return FALSE;
    WCHAR value[96];
    BOOL active=keyEditing>=0&&id==KEY_BUTTON+keyEditing;
    if(id<KEY_RESET){
        if(active)StringCchCopyW(value,ARRAYSIZE(value),T(37));
        else keyDescription(keyValue(&ui.edit,id-KEY_BUTTON),value,ARRAYSIZE(value));
    }else GetDlgItemTextW(mainWnd,id,value,ARRAYSIZE(value));
    buttonBox(d,0,0,w,h,radiusFor(h),hover||active?ui.hi:ui.fill,active?ui.accent:ui.edge,active);
    textAt(d,5,0,w-10,h,value,ui.number,active?ui.accent:ui.fg,DT_CENTER);
    return TRUE;
}
static BOOL canResetKey(int i,int value){
    if(!cfg.v[KEYS]||!ui.edit.v[KEYS]||boundKeys[i]==value)return TRUE;
    if(testing)return !(keyFakeBlocked&(1u<<i));
    // Probe the replacement before releasing the user's working assignment.
    if(!trayWnd||!RegisterHotKey(trayWnd,KEY_ID+KEY_COUNT,((UINT)value>>8)|MOD_NOREPEAT,value&255))return FALSE;
    UnregisterHotKey(trayWnd,KEY_ID+KEY_COUNT);return TRUE;
}
static void resetOneKey(int i){
    int prior=keyValue(&ui.edit,i),value=keyDefault(i);
    if(prior==value)return;
    int duplicate=keyDuplicate(&ui.edit,i,value);
    if(duplicate>=0){
        StringCchPrintfW(keyError,ARRAYSIZE(keyError),T(39),keyName[duplicate]);return;
    }
    if(canResetKey(i,value)){
        setKeyValue(&ui.edit,i,value);requestSave();
        if(!cfg.v[KEYS]||boundKeys[i]==value){updateKeyReset(i);return;}
        // Another application could have claimed the shortcut during save.
        setKeyValue(&ui.edit,i,prior);requestSave();
    }
    WCHAR shortcut[96];keyDescription(value,shortcut,ARRAYSIZE(shortcut));
    StringCchPrintfW(keyError,ARRAYSIZE(keyError),bindingText(3),shortcut);
}
static BOOL keyAction(int id){
    if(id==KEY_HELP){endKeyEdit();keyHelp=!keyHelp;repaint();return TRUE;}
    if(id>=KEY_RESTORE&&id<KEY_RESTORE+KEY_COUNT){
        endKeyEdit();resetOneKey(id-KEY_RESTORE);repaint();return TRUE;
    }
    if(id<KEY_BUTTON||id>KEY_RETRY)return FALSE;
    int old=keyEditing;endKeyEdit();
    if(id==KEY_RETRY)syncKeys();
    else if(id==KEY_RESET){
        for(int i=0;i<KEY_COUNT;i++)setKeyValue(&ui.edit,i,keyDefault(i));
        requestSave();
        for(int i=0;i<KEY_COUNT;i++)updateKeyReset(i);
    }else if(old!=id-KEY_BUTTON){
        SetFocus(GetDlgItem(mainWnd,id));keyEditing=id-KEY_BUTTON;
    }
    repaint();return TRUE;
}
static void assignBinding(int value){
    int index=keyEditing;
    if(index<0||index>=KEY_COUNT)return;
    int conflict=keyDuplicate(&ui.edit,index,value);
    if(value&&!keyValid(value)){
        StringCchCopyW(keyError,ARRAYSIZE(keyError),T(38));
    }else if(conflict>=0){
        StringCchPrintfW(keyError,ARRAYSIZE(keyError),T(39),keyName[conflict]);
    }else{
        endKeyEdit();setKeyValue(&ui.edit,index,value);
        requestSave();updateKeyReset(index);
    }
    repaint();
}
static BOOL keyMessage(const MSG *msg){
    if(colorPick.hwnd&&msg->hwnd==colorPick.hwnd&&msg->message==WM_KEYDOWN){
        if(msg->wParam==VK_ESCAPE||msg->wParam==VK_RETURN){
            SendMessageW(colorPick.hwnd,msg->message,msg->wParam,msg->lParam);return TRUE;
        }
    }
    if(keyEditing<0)return FALSE;
    if(!mainWnd||ui.tab!=4||GetFocus()!=GetDlgItem(mainWnd,KEY_BUTTON+keyEditing)){
        endKeyEdit();return FALSE;
    }
    if(msg->message!=WM_KEYDOWN&&msg->message!=WM_SYSKEYDOWN&&
       msg->message!=WM_KEYUP&&msg->message!=WM_SYSKEYUP)return FALSE;
    if(msg->hwnd!=GetFocus())return FALSE;
    UINT vk=(UINT)msg->wParam;
    if(vk==VK_TAB){endKeyEdit();repaint();return FALSE;}
    if(keyModifier(vk))return TRUE;
    // Print Screen is delivered as a release on some keyboards.
    BOOL up=msg->message==WM_KEYUP||msg->message==WM_SYSKEYUP;
    if((up&&vk!=VK_SNAPSHOT)||(!up&&(msg->lParam&(1L<<30))))return TRUE;
    if(vk==VK_ESCAPE){endKeyEdit();repaint();return TRUE;}
    if(vk==VK_BACK){assignBinding(0);return TRUE;}
    UINT mods=0;
    if(GetKeyState(VK_CONTROL)&0x8000)mods|=MOD_CONTROL;
    if(GetKeyState(VK_SHIFT)&0x8000)mods|=MOD_SHIFT;
    if(GetKeyState(VK_MENU)&0x8000)mods|=MOD_ALT;
    if((GetKeyState(VK_LWIN)|GetKeyState(VK_RWIN))&0x8000)mods|=MOD_WIN;
    assignBinding(KEY_COMBO(vk,mods));return TRUE;
}
static void dispatchKey(HWND w,WPARAM a,LPARAM b){
    UINT cmd=keyCommandFromEvent(a,b);
    if(!cmd)return;
    if(keyEditing>=0&&mainWnd&&ui.tab==4&&GetFocus()==GetDlgItem(mainWnd,KEY_BUTTON+keyEditing)){
        assignBinding(KEY_COMBO(HIWORD(b),LOWORD(b)));return;
    }
    if(colorPick.hwnd){DestroyWindow(colorPick.hwnd);if(cmd==103)return;}
    runItem(w,cmd);
}

