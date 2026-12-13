#pragma once
#define STORAGE_OPEN 427
static int storageMode;
static BOOL storageFailed;
static LPCWSTR storageWord(int i){
    static const LPCWSTR words[][6]={
        {L"Облако и сервер…",L"Cloud and server…",L"Cloud und Server…",L"Nube y servidor…",L"Cloud et serveur…",L"云与服务器…"},
        {L"На компьютере",L"Computer only",L"Nur Computer",L"Solo ordenador",L"Ordinateur uniquement",L"仅本机"},
        {L"Только в облаке или на сервере",L"Cloud or server only",L"Nur Cloud oder Server",L"Solo nube o servidor",L"Cloud ou serveur uniquement",L"仅云或服务器"},
        {L"На компьютере и в облаке",L"Computer and cloud",L"Computer und Cloud",L"Ordenador y nube",L"Ordinateur et cloud",L"本机和云"},
        {L"Сохранять снимки",L"Save screenshots",L"Screenshots speichern",L"Guardar capturas",L"Enregistrer les captures",L"保存截图"},
        {L"Проверьте отправку",L"Check uploads",L"Uploads prüfen",L"Revisa las subidas",L"Vérifier les envois",L"检查上传"},
        {L"Облако",L"Cloud",L"Cloud",L"Nube",L"Cloud",L"云"},
        {L"Файл и облако",L"File and cloud",L"Datei und Cloud",L"Archivo y nube",L"Fichier et cloud",L"文件和云"},
        {L"Сохранение выключено",L"Saving off",L"Speichern aus",L"Guardado desactivado",L"Enregistrement désactivé",L"保存已关闭"},
        {L"Облако и сервер",L"Cloud and server",L"Cloud und Server",L"Nube y servidor",L"Cloud et serveur",L"云与服务器"},
        {L"Куда сохранять снимки",L"Save screenshots to",L"Speicherort",L"Guardar capturas en",L"Enregistrer dans",L"保存截图至"},
        {L"На компьютере",L"Computer",L"Computer",L"Ordenador",L"Ordinateur",L"本机"},
        {L"В облаке",L"Cloud",L"Cloud",L"Nube",L"Cloud",L"云端"},
        {L"В обоих местах",L"Both locations",L"Beide Orte",L"Ambos destinos",L"Les deux",L"两者"},
        {L"Папка снимков",L"Screenshots folder",L"Screenshot-Ordner",L"Carpeta de capturas",L"Dossier de captures",L"截图文件夹"},
        {L"Без копии в галерее",L"No gallery copy",L"Ohne Galerie",L"Sin copia local",L"Sans copie locale",L"不加入图库"},
        {L"Оригинал и копия",L"Original and copy",L"Original und Kopie",L"Original y copia",L"Original et copie",L"原件和副本"},
        {L"Хранилище",L"Storage",L"Speicher",L"Destino",L"Stockage",L"存储"},
        {L"Папка / NAS",L"Folder / NAS",L"Ordner / NAS",L"Carpeta / NAS",L"Dossier / NAS",L"文件夹 / NAS"},
        {L"Яндекс Диск",L"Yandex Disk",L"Yandex Disk",L"Yandex Disk",L"Yandex Disk",L"Yandex Disk"},
        {L"WebDAV",L"WebDAV",L"WebDAV",L"WebDAV",L"WebDAV",L"WebDAV"},
        {L"Свой сервер",L"Custom server",L"Eigener Server",L"Servidor propio",L"Mon serveur",L"自定义服务器"},
        {L"Папка для копий",L"Destination folder",L"Zielordner",L"Carpeta de destino",L"Dossier cible",L"目标文件夹"},
        {L"Адрес существующей папки",L"Existing folder URL",L"Ordner-URL",L"URL de la carpeta",L"URL du dossier",L"现有文件夹网址"},
        {L"Адрес загрузки HTTPS",L"HTTPS upload URL",L"HTTPS-Upload-URL",L"URL HTTPS",L"URL HTTPS",L"HTTPS 上传地址"},
        {L"Логин",L"Username",L"Benutzername",L"Usuario",L"Identifiant",L"用户名"},
        {L"Пароль приложения",L"App password",L"App-Passwort",L"Contraseña de aplicación",L"Mot de passe d'application",L"应用密码"},
        {L"Токен Bearer (если нужен)",L"Bearer token (optional)",L"Bearer-Token (optional)",L"Token Bearer (opcional)",L"Jeton Bearer (facultatif)",L"Bearer 令牌（可选）"},
        {L"Отправить тестовый PNG",L"Send test PNG",L"Test-PNG senden",L"Enviar PNG de prueba",L"Envoyer un PNG test",L"发送测试 PNG"},
        {L"Сохранить",L"Save",L"Speichern",L"Guardar",L"Enregistrer",L"保存"},
        {L"Отключить и забыть",L"Disconnect and forget",L"Verbindung löschen",L"Desconectar",L"Déconnecter",L"删除连接"},
        {L"Повторить",L"Retry",L"Erneut",L"Reintentar",L"Réessayer",L"重试"},
        {L"Открыть очередь",L"Open queue",L"Warteschlange",L"Abrir cola",L"Ouvrir la file",L"打开队列"},
        {L"Снимки останутся на компьютере. Отправка выключена.",L"Screenshots stay on this computer. Uploads are off.",L"Bilder bleiben lokal. Uploads aus.",L"Capturas locales. Subidas desactivadas.",L"Envoi désactivé. Les captures restent sur ce PC.",L"仅在本机保存，关闭上传。"},
        {L"Временная копия удалится после подтверждения от хранилища.",L"Temporary file removed once storage confirms delivery.",L"Temporäre Kopie bis zum Versand.",L"Copia temporal hasta el envío.",L"Copie temporaire jusqu'à l'envoi.",L"上传确认后移除临时文件。"},
        {L"Новые PNG и JPEG сохранятся в папке снимков и отправятся автоматически.",L"New PNG and JPEG files are saved locally and uploaded automatically.",L"Neue PNG- und JPEG-Dateien werden lokal und online gespeichert.",L"Se guardarán y subirán PNG y JPEG nuevos.",L"Enregistrement local et envoi automatique des nouveaux PNG et JPEG.",L"自动保存并上传新 PNG 和 JPEG。"},
        {L"Папка на диске, сетевой путь или папка клиента облака. Синхронизацию выполняет клиент.",L"Local or network folder. Cloud folders are synced by the desktop app.",L"Lokaler oder Netzwerkordner. Cloud-App synchronisiert.",L"Carpeta local o de red. La aplicación sincroniza la nube.",L"Dossier local ou réseau. Le client cloud gère la synchronisation.",L"本机或网络文件夹，云盘由客户端同步。"},
        {L"Нужны доступ к WebDAV по тарифу Яндекс 360 и пароль приложения «Файлы WebDAV».",L"Requires WebDAV access and a Yandex 360 app password.",L"Yandex 360 mit WebDAV und App-Passwort erforderlich.",L"Necesitas Yandex 360 con WebDAV y contraseña de aplicación.",L"Nécessite Yandex 360 avec WebDAV et mot de passe d'application.",L"需要支持 WebDAV 的 Yandex 360 套餐和应用密码。"},
        {L"Nextcloud, ownCloud, NAS. Вставьте адрес WebDAV из настроек файлов вашего облака.",L"Nextcloud, ownCloud, NAS. Paste the WebDAV URL from your file settings.",L"Nextcloud, ownCloud, NAS. WebDAV-Adresse aus Dateieinstellungen.",L"Nextcloud, ownCloud, NAS. Pega la dirección WebDAV.",L"Nextcloud, ownCloud, NAS. Collez l'adresse WebDAV.",L"从文件设置粘贴 WebDAV 地址。"},
        {L"HTTPS POST   ·   multipart/form-data   ·   file   ·   Authorization: Bearer",L"HTTPS POST   ·   multipart/form-data   ·   file   ·   Authorization: Bearer",L"HTTPS POST   ·   multipart/form-data   ·   file   ·   Authorization: Bearer",L"HTTPS POST   ·   multipart/form-data   ·   file   ·   Authorization: Bearer",L"HTTPS POST   ·   multipart/form-data   ·   file   ·   Authorization: Bearer",L"HTTPS POST   ·   multipart/form-data   ·   file   ·   Authorization: Bearer"},
        {L"Включите «Сохранять снимки» в разделе «После захвата».",L"Enable saving in After capture.",L"Speichern nach der Aufnahme aktivieren.",L"Activa guardar tras la captura.",L"Activez l'enregistrement après capture.",L"请开启截图后保存文件。"},
        {L"Отправлять все новые снимки в это хранилище?",L"Send all new screenshots to this destination?",L"Alle neuen Screenshots hierhin senden?",L"¿Enviar todas las capturas nuevas aquí?",L"Envoyer toutes les nouvelles captures ici ?",L"发送所有新截图到此位置？"},
        {L"Отключить отправку и удалить данные подключения?",L"Disconnect and remove saved credentials?",L"Verbindung entfernen?",L"¿Eliminar conexión?",L"Supprimer la connexion ?",L"删除连接？"},
        {L"Повторить отправку? При потере ответа сервера возможны дубликаты.",L"Retry? A lost response can cause duplicates.",L"Erneut senden? Duplikate möglich.",L"¿Reintentar? Puede haber duplicados.",L"Réessayer ? Doublons possibles.",L"重试？可能产生重复项。"},
        {L"Проверьте адрес и данные доступа.",L"Check address and credentials.",L"Adresse und Zugangsdaten prüfen.",L"Comprueba dirección y credenciales.",L"Vérifiez l'adresse et les identifiants.",L"检查地址和凭据。"},
        {L"Тестовый PNG отправлен. Проверьте его в хранилище.",L"Test PNG sent. Check your storage.",L"Test-PNG gesendet.",L"PNG de prueba enviado.",L"PNG de test envoyé.",L"已发送测试 PNG。"},
        {L"Отправлено",L"Sent",L"Gesendet",L"Enviado",L"Envoyé",L"已发送"},
        {L"В очереди",L"Queued",L"Wartet",L"En cola",L"En attente",L"等待中"},
        {L"Проверьте сеть и права на запись в папку.",L"Check connection and write access.",L"Netzwerk und Schreibrechte prüfen.",L"Comprueba red y permisos.",L"Vérifiez le réseau et les autorisations.",L"检查网络和写入权限。"},
        {L"Сохранён",L"Saved",L"Gespeichert",L"Guardado",L"Enregistré",L"已保存"},
        {L"Последняя отправка",L"Last upload",L"Letzter Upload",L"Último envío",L"Dernier envoi",L"最近上传"},
        {L"Обзор…",L"Browse…",L"Wählen…",L"Examinar…",L"Parcourir…",L"浏览…"},
        {L"Сохранено",L"Saved",L"Gespeichert",L"Guardado",L"Enregistré",L"已保存"},
        {L"Ожидание ответа…",L"Waiting for response…",L"Bitte warten…",L"Esperando…",L"En attente…",L"等待响应…"},
        {L"Отправлено. Осталась временная копия.",L"Sent. Temporary file retained.",L"Gesendet. Kopie behalten.",L"Enviado. Copia retenida.",L"Envoyé. Copie conservée.",L"已发送，保留临时文件。"},
        {L"Облако Mail",L"Mail Cloud",L"Mail Cloud",L"Mail Cloud",L"Mail Cloud",L"Mail 云盘"},
        {L"Google Диск",L"Google Drive",L"Google Drive",L"Google Drive",L"Google Drive",L"Google 云端硬盘"},
        {L"Укажите полный адрес почты Mail и пароль для внешнего приложения.",L"Use your full Mail address and an app password.",L"Mail-Adresse und App-Passwort angeben.",L"Correo completo y contraseña de aplicación.",L"Adresse Mail complète et mot de passe d'application.",L"输入完整邮箱和应用密码。"},
        {L"Укажите папку клиента. Для загрузки без папки выберите rclone.",L"Pick a sync folder. For direct uploads choose rclone.",L"Sync-Ordner wählen. Direkt mit rclone.",L"Elige una carpeta sincronizada o usa rclone.",L"Choisissez un dossier synchronisé ou rclone.",L"选择同步文件夹或使用 rclone。"},
        {L"Сначала подключите облако в rclone config. Укажите путь вида drive:Screenshots.",L"Run rclone config first. Example path: drive:Screenshots.",L"Zuerst rclone config ausführen. Beispiel drive:Screenshots.",L"Configura rclone config. Ejemplo drive:Screenshots.",L"Configurer avec rclone config. Exemple drive:Screenshots.",L"使用 rclone config 配置，例如 drive:Screenshots。"},
        {L"Подключение и папка в rclone",L"Remote and folder",L"Remote und Ordner",L"Remoto y carpeta",L"Connexion et dossier",L"远程名称和文件夹"},
        {L"Программа rclone.exe",L"Path to rclone.exe",L"Pfad zu rclone.exe",L"Ruta a rclone.exe",L"Chemin de rclone.exe",L"rclone.exe 路径"},
        {L"Синхронизацией управляет приложение облака. В его папке останется копия.",L"The sync app keeps a copy in its folder.",L"Lokale Kopie im Sync-Ordner.",L"Se conserva una copia sincronizada.",L"Une copie reste dans le dossier synchronisé.",L"同步文件夹中会保留副本。"},
    };
    return words[i][currentLanguage];
}
// Read only the mode and result on entry or when returning from setup.
// Credentials and requests stay in the on-demand worker.
static int storageByte(LPCWSTR name){
    WCHAR path[MAX_PATH];BYTE b=0;DWORD n;
    if(FAILED(StringCchPrintfW(path,MAX_PATH,L"%s\\%s",dataDir,name)))return 0;
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
    if(h==INVALID_HANDLE_VALUE)return 0;
    ReadFile(h,&b,1,&n,NULL);CloseHandle(h);return b;
}
static void storageRefresh(void){
    int mode=storageByte(L"upload.bin");
    storageMode=mode<=2?mode:0;
    storageFailed=mode>2||(mode&&storageByte(L"upload.status")>='3');
}

enum { STORE_MODE=4700, STORE_KIND=4703, STORE_ADDR=4713, STORE_USER, STORE_PASS, STORE_PICK,
       STORE_TEST,STORE_SAVE,STORE_REMOVE,STORE_RETRY,STORE_PENDING,STORE_FOLDER,STORE_LAST,STORE_TIMER=4750 };
typedef struct {
    int op,mode,kind,flags,last;
    WCHAR address[2049],user[257],secret[4097];
} StorageExchange;
_Static_assert(sizeof(StorageExchange)<=16384,"storage exchange");
static struct {
    int mode,kind,flags,op,status;
    BOOL editing,dirty;
    HANDLE process;
    StorageExchange *exchange;
} storage;
static void section(HDC,int,LPCWSTR);
static void editBorder(HDC,int,int,int);
static void storeEnd(void){
    if(storage.process)CloseHandle(storage.process);
    if(storage.exchange)UnmapViewOfFile(storage.exchange);
    storage.process=NULL;storage.exchange=NULL;storage.op=0;
    KillTimer(mainWnd,STORE_TIMER);
}
static void storeControls(void){
    for(int i=STORE_MODE;i<STORE_LAST;i++){
        BOOL field=i>=STORE_ADDR&&i<=STORE_PASS;
        HWND w=item(STORAGE_PAGE,i,L"",0,0,120,field?21:i<STORE_KIND?72:33,field?-2:-1);
        if(field)SendMessageW(w,EM_SETLIMITTEXT,i==STORE_ADDR?2048:i==STORE_USER?256:4096,0);
        if(i==STORE_PASS)SendMessageW(w,EM_SETPASSWORDCHAR,0x25cf,0);
    }
}
static BOOL storeFolderKind(int k){return k==0||(k>=5&&k<=8);}
static LPCWSTR storeKindName(int k){
    static const LPCWSTR extra[]={L"OneDrive",L"Dropbox",L"MEGA",L"rclone"};
    return k<4?storageWord(18+k):k<=5?storageWord(51+k):extra[k-6];
}
static BOOL storePlace(int id,int *x,int *y,int *width){
    int l=ui.left,r=ui.right,w=r-l;
    BOOL on=storage.mode!=0,folder=storeFolderKind(storage.kind),dav=storage.kind==1||storage.kind==2||storage.kind==4,remote=storage.kind==9;
    if(id<STORE_ADDR){
        static const int slot[]={6,0,7,8,1,2,3,4,5,9};
        int n=id<STORE_KIND?3:5,index=n==3?id-STORE_MODE:slot[id-STORE_KIND],j=index%n;
        *x=l+(w+8)*j/n;*width=l+(w+8)*(j+1)/n-8-*x;*y=n==3?149:305+40*(index/n);
        return n==3||on;
    }
    int split=(l+r)/2,actions=!on?372:folder?510:576;
    switch(id){
        case STORE_ADDR:*x=l+10;*y=455;*width=w-20-(folder?116:0);return on;
        case STORE_PICK:*x=r-106;*y=remote?518:449;*width=106;return on&&(folder||remote);
        case STORE_USER:*x=l+10;*y=524;*width=remote?w-136:w/2-26;return on&&(dav||remote);
        case STORE_PASS:*x=(dav?split+6:l)+10;*y=524;*width=r-*x-10;return on&&(dav||storage.kind==3);
        case STORE_TEST:*x=l;*y=actions;*width=210;return on;
        case STORE_RETRY:*x=r-118;*y=actions+91;*width=118;return on&&!storage.dirty&&(storage.flags&2);
        case STORE_PENDING:*x=r-312;*y=actions+91;*width=184;return !!(storage.flags&4);
        case STORE_REMOVE:*x=l;*y=actions+91;*width=200;return !!(storage.flags&8);
        case STORE_SAVE:*x=r-164;*y=actions;*width=164;return on||storageMode||storage.dirty;
        case STORE_FOLDER:*x=r-176;*y=307;*width=176;return !on;
    }
    return FALSE;
}
static void storeLabels(void){
    SendDlgItemMessageW(mainWnd,STORE_USER,EM_SETREADONLY,storage.kind==9,0);
    int labels[]={51,28,29,30,31,32,0};
    for(int i=STORE_MODE;i<STORE_LAST;i++){
        HWND c=GetDlgItem(mainWnd,i);
        if(i<STORE_ADDR)SetWindowTextW(c,i<STORE_KIND?storageWord(11+i-STORE_MODE):storeKindName(i-STORE_KIND));
        if(i>STORE_PASS)SetWindowTextW(c,i==STORE_FOLDER?pages[5]:storageWord(labels[i-STORE_PICK]));
        EnableWindow(c,!storage.op);
    }
}
static void storeUpdate(void){
    storeLabels();moveItems();repaint();
}
static void storeStart(int op){
    if(testing||storage.op)return;
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,FALSE};
    HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,16384,NULL);
    StorageExchange *s=map?MapViewOfFile(map,FILE_MAP_WRITE,0,0,16384):NULL;
    if(!s){if(map)CloseHandle(map);storage.status=9;storeUpdate();return;}
    s->op=op;s->mode=storage.mode;s->kind=storage.kind;s->flags=storage.flags;
    if(op==2||op==3){
        GetDlgItemTextW(mainWnd,STORE_ADDR,s->address,2049);
        if(s->kind==1||s->kind==2||s->kind==4||s->kind==9)GetDlgItemTextW(mainWnd,STORE_USER,s->user,257);
        if(s->kind)GetDlgItemTextW(mainWnd,STORE_PASS,s->secret,4097);
    }
    WCHAR cmd[MAX_PATH+100];
    StringCchPrintfW(cmd,ARRAYSIZE(cmd),L"\"%s\" --storage %llu",engine,(unsigned long long)(UINT_PTR)map);
    STARTUPINFOEXW si={0};si.StartupInfo.cb=sizeof(si);
    PROCESS_INFORMATION pi={0};SIZE_T size=0;BOOL ok=FALSE;
    InitializeProcThreadAttributeList(NULL,1,0,&size);
    si.lpAttributeList=HeapAlloc(GetProcessHeap(),0,size);
    if(si.lpAttributeList&&InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size)){
        ok=SetTimer(mainWnd,STORE_TIMER,60,NULL)&&SetHandleInformation(map,HANDLE_FLAG_INHERIT,HANDLE_FLAG_INHERIT)&&
           UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&map,sizeof(map),NULL,NULL)&&
           CreateProcessW(engine,cmd,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,NULL,NULL,&si.StartupInfo,&pi);
        DeleteProcThreadAttributeList(si.lpAttributeList);
    }
    if(si.lpAttributeList)HeapFree(GetProcessHeap(),0,si.lpAttributeList);
    CloseHandle(map);
    if(ok){
        CloseHandle(pi.hThread);storage.exchange=s;storage.process=pi.hProcess;storage.op=op;
    }else{KillTimer(mainWnd,STORE_TIMER);UnmapViewOfFile(s);storage.status=9;}
    storeUpdate();
}
static void storeLeave(void){
    storeEnd();
    SetDlgItemTextW(mainWnd,STORE_PASS,L"");SetDlgItemTextW(mainWnd,STORE_USER,L"");SetDlgItemTextW(mainWnd,STORE_ADDR,L"");
    ZeroMemory(&storage,sizeof(storage));
}
static void storeEnter(void){
    storageRefresh();storage.mode=storageMode;
    storeLabels();
    WCHAR cfgPath[MAX_PATH];StringCchPrintfW(cfgPath,MAX_PATH,L"%s\\upload.bin",dataDir);
    if(fileExists(cfgPath)){storage.flags=8;storeStart(1);}
}
static void storeFinish(void){
    if(!storage.process||WaitForSingleObject(storage.process,0)==WAIT_TIMEOUT)return;
    DWORD code=9;GetExitCodeProcess(storage.process,&code);
    int op=storage.op;StorageExchange *s=storage.exchange;
    if(!code&&op==1&&s->mode>=0&&s->mode<=2&&s->kind>=0&&s->kind<=9){
        storage.mode=s->mode;storage.kind=s->kind;storage.flags=s->flags;storage.status=s->last;
        storage.editing=TRUE;
        SetDlgItemTextW(mainWnd,STORE_ADDR,s->address);SetDlgItemTextW(mainWnd,STORE_USER,s->user);
        storage.editing=FALSE;
    }else storage.status=code?(int)code:op==3?-1:2;
    storeEnd();
    if(!code&&(op==2||op==4||op==5)){changePage(3);return;}
    storeUpdate();
}
static void storeBrowse(void){
    if(storage.kind==9){
        WCHAR path[MAX_PATH]={0};
        OPENFILENAMEW of={.lStructSize=sizeof(of),.hwndOwner=mainWnd,.lpstrFilter=L"rclone.exe\0rclone.exe\0\0",
            .lpstrFile=path,.nMaxFile=MAX_PATH,.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT};
        if(GetOpenFileNameW(&of)){
            if(lstrlenW(path)>256||lstrcmpiW(PathFindFileNameW(path),L"rclone.exe")||PathIsUNCW(path))report(mainWnd,storageWord(44));
            else SetDlgItemTextW(mainWnd,STORE_USER,path);
        }
        return;
    }
    HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    IFileOpenDialog *pick=NULL;
    if(FAILED(CoCreateInstance(&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOpenDialog,(void**)&pick))){if(SUCCEEDED(init))CoUninitialize();report(mainWnd,T(202));return;}
    IFileOpenDialog_SetOptions(pick,FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_DONTADDTORECENT);
    IShellItem *folder=NULL;WCHAR *path=NULL;
    if(SUCCEEDED(IFileOpenDialog_Show(pick,mainWnd))&&SUCCEEDED(IFileOpenDialog_GetResult(pick,&folder))){
        if(SUCCEEDED(IShellItem_GetDisplayName(folder,SIGDN_FILESYSPATH,&path))){
            SetDlgItemTextW(mainWnd,STORE_ADDR,path);CoTaskMemFree(path);
        }
        IShellItem_Release(folder);
    }
    IFileOpenDialog_Release(pick);if(SUCCEEDED(init))CoUninitialize();
}

static void storeEdit(int id){
    if(storage.editing||storage.op||ui.tab!=STORAGE_PAGE)return;
    storage.editing=TRUE;
    if(id!=STORE_PASS){
        storage.flags&=~1;SetDlgItemTextW(mainWnd,STORE_PASS,L"");
    }
    storage.status=0;
    if(!storage.dirty){storage.dirty=TRUE;moveItems();}
    storage.editing=FALSE;
    InvalidateRect(mainWnd,NULL,FALSE);
}
static void storeAction(int id){
    if(ui.tab!=STORAGE_PAGE||storage.op)return;
    if(id==STORE_FOLDER){changePage(5);return;}
    if(id<STORE_ADDR){
        if(id<STORE_KIND)storage.mode=id-STORE_MODE;
        else if(storage.kind!=id-STORE_KIND){
            storage.kind=id-STORE_KIND;
            storage.flags&=~1;
            SetDlgItemTextW(mainWnd,STORE_ADDR,storage.kind==1?L"https://webdav.yandex.ru/":storage.kind==4?L"https://webdav.cloud.mail.ru/":L"");
            SetDlgItemTextW(mainWnd,STORE_USER,L"");SetDlgItemTextW(mainWnd,STORE_PASS,L"");
            if(storage.kind==6){WCHAR dir[MAX_PATH];DWORD n=GetEnvironmentVariableW(L"OneDrive",dir,MAX_PATH);if(n&&n<MAX_PATH)SetDlgItemTextW(mainWnd,STORE_ADDR,dir);}
        }else return;
        storage.dirty=TRUE;storage.status=0;storeUpdate();return;
    }
    if(id==STORE_PICK){storeBrowse();return;}
    if(id==STORE_PENDING){
        WCHAR path[MAX_PATH];StringCchPrintfW(path,MAX_PATH,L"%s\\uploads\\pending",dataDir);
        if(!testing&&PathIsDirectoryW(path))ShellExecuteW(mainWnd,L"open",path,NULL,NULL,SW_SHOWNORMAL);
        return;
    }
    if(testing)return;
    if(id==STORE_SAVE||id==STORE_TEST){
        if(storage.mode&&!GetWindowTextLengthW(GetDlgItem(mainWnd,STORE_ADDR))){storage.status=11;storeUpdate();return;}
        if(storage.mode&&id==STORE_SAVE){
            WCHAR address[2049],prompt[2304];GetDlgItemTextW(mainWnd,STORE_ADDR,address,2049);
            StringCchPrintfW(prompt,ARRAYSIZE(prompt),L"%s\n\n%s",storageWord(41),address);
            if(MessageBoxW(mainWnd,prompt,storageWord(9),MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
        }
        storeStart(id==STORE_SAVE?2:3);
    }else if(id==STORE_REMOVE||id==STORE_RETRY){
        if(MessageBoxW(mainWnd,storageWord(id==STORE_REMOVE?42:43),storageWord(9),MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES)
            storeStart(id==STORE_REMOVE?4:5);
    }
}
static void storePaint(HDC d){
    int l=ui.left,r=ui.right,w=r-l,split=(l+r)/2,k=storage.kind;
    section(d,110,storageWord(10));
    textAt(d,l,228,w,27,storageWord(33+storage.mode),ui.body,ui.dim,0);
    if(!storage.mode){
        section(d,267,storageWord(14));
        textAt(d,l,307,w-194,33,ui.edit.folder,ui.body,ui.fg,0);
    }else{
        section(d,267,storageWord(17));
        BOOL folder=storeFolderKind(k);
        textAt(d,l,382,w,26,storageWord(k<4?36+k:k==4?57:k==9?59:58),ui.small,ui.dim,0);
        labelAt(d,l,419,w,24,storageWord(folder?22:k==3?24:k==9?60:23),ui.fg,0);
        editBorder(d,l,449,w-(folder?116:0));
        if(k==9){
            labelAt(d,l,489,w,24,storageWord(61),ui.fg,0);
            editBorder(d,l,518,w-116);
        }else if(!folder){
            int x=k==3?l:split+6;
            if(k!=3){labelAt(d,l,489,w/2-6,24,storageWord(25),ui.fg,0);editBorder(d,l,518,w/2-6);}
            labelAt(d,x,489,r-x-94,24,storageWord(k==3?27:26),ui.fg,0);
            if((storage.flags&1)&&!GetWindowTextLengthW(GetDlgItem(mainWnd,STORE_PASS)))
                textAt(d,r-94,489,94,24,storageWord(49),ui.small,ui.activePage,DT_RIGHT);
            editBorder(d,x,518,r-x);
        }
    }
    int s=storage.status,below=!storage.mode?414:storeFolderKind(k)?551:615;
    LPCWSTR msg=storage.op?storageWord(53):s==-1?storageWord(45):s==1?storageWord(46):s==2?storageWord(47):
        s==10?storageWord(54):s==11||s==401||s==403?storageWord(44):s?storageWord(48):NULL;
    if(msg){
        WCHAR line[192];if(s>=300&&s<=599&&!storage.op){StringCchPrintfW(line,192,L"%s   ·   HTTP %d",msg,s);msg=line;}
        textAt(d,l,below,w,22,msg,ui.body,ui.activePage,0);
    }
    if(!msg&&storage.mode&&k>=5&&k<=8)textAt(d,l,below,w,22,storageWord(62),ui.small,ui.dim,0);
    if(!ui.edit.v[SAVE])textAt(d,l,below+22,w,22,storageWord(40),ui.small,ui.dim,0);
}
static void storeDraw(HDC d,int id,int w,int h,LPCWSTR title,double heat){
    BOOL card=id<STORE_KIND;
    BOOL selected=card?storage.mode==id-STORE_MODE:id<STORE_ADDR?storage.kind==id-STORE_KIND:id==STORE_SAVE;
    COLORREF base=slideMix(ui.fill,ui.hi,heat);
    COLORREF bg=selected?mix(base,ui.activePage,16):base;
    COLORREF ink=storage.op?ui.dim:ui.fg;
    buttonBox(d,0,0,w,h,radiusFor(h),bg,selected?ui.activePage:ui.edge,selected);
    if(card){
        int k=id-STORE_MODE;
        LPCWSTR key=k==0?L"common/open-folder":k==1?L"common/refresh":L"common/copy";
        if(!packDraw(d,key,u(15),u(27),u(18),selected?ui.activePage:ink)){
            if(k==1)textAt(d,11,0,25,h,L"\xE753",ui.symbol,selected?ui.activePage:ink,DT_CENTER);
            else sizedGlyph(d,k?15:7,15,27,18);
        }
        labelAt(d,43,10,w-53,25,title,selected&&!storage.op?ui.activePage:ink,0);
        textAt(d,43,35,w-52,22,storageWord(14+k),ui.small,ui.dim,0);
    }else labelAt(d,6,0,w-12,h,title,ink,DT_CENTER);
}
