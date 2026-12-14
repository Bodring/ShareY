// Runtime icons. The resident native process reads bounded raster planes only.
// Source folders and SVG decoders stay off the hotkey path.
#define SYICON 48
#define SYMAX 64
typedef struct {LPCWSTR key;int label,legacy;LPCWSTR ru,en;} Role;
static const Role roles[]={
 {L"sharey/recent",73,11,NULL,NULL},{L"sharey/capture",58,0,NULL,NULL},{L"sharey/record",59,4,NULL,NULL},{L"sharey/eyedropper",18,6,NULL,NULL},
 {L"sharey/region",13,1,NULL,NULL},{L"sharey/hdr",74,2,NULL,NULL},{L"sharey/after-capture",75,15,NULL,NULL},{L"common/shortcuts",20,8,NULL,NULL},
 {L"common/folder-settings",76,7,NULL,NULL},{L"sharey/format",77,11,NULL,NULL},{L"common/appearance",78,16,NULL,NULL},{L"common/open-folder",60,7,NULL,NULL},
 {L"common/toggle-sidebar",0,-1,L"Боковая панель",L"Sidebar"},{L"common/back",87,-1,NULL,NULL},{L"common/forward",88,-1,NULL,NULL},
 {L"sharey/logo",0,-1,L"Логотип",L"Logo"},{L"common/menu",0,-1,L"Меню",L"Menu"},
 {L"common/minimize",92,-1,NULL,NULL},{L"common/maximize",93,-1,NULL,NULL},{L"common/restore",0,-1,L"Восстановить",L"Restore"},{L"common/close",94,-1,NULL,NULL},
 {L"sharey/tray",0,-1,L"Значок в трее",L"Tray icon"},{L"common/settings",62,9,NULL,NULL},{L"sharey/window",63,3,NULL,NULL},
 {L"common/exit",64,10,NULL,NULL},{L"sharey/capture-monitor",14,2,NULL,NULL},{L"sharey/capture-window",15,3,NULL,NULL},
 {L"sharey/record-gif",0,5,L"Запись GIF",L"GIF"},{L"sharey/record-stop",67,4,NULL,NULL},
 {L"common/refresh",111,-1,NULL,NULL},{L"common/open",112,11,NULL,NULL},{L"common/copy",0,15,L"Копировать файл",L"Copy file"},
 {L"common/copy-path",0,3,L"Копировать путь",L"Copy path"},{L"common/submenu",0,-1,L"Подменю",L"Submenu"},
 {L"common/dropdown",0,-1,L"Список",L"Dropdown"},{L"common/check",0,-1,L"Выбор",L"Check"},
 {L"sharey/tool-region-rectangle",0,-1,L"Выделение области",L"Region"},
 {L"sharey/tool-region-ellipse",0,-1,L"Овальная область",L"Ellipse region"},
 {L"sharey/tool-region-freehand",0,-1,L"Произвольная область",L"Freehand region"},
 {L"sharey/tool-select",0,-1,L"Выбор объекта",L"Select"},
 {L"sharey/tool-rectangle",0,-1,L"Прямоугольник",L"Rectangle"},{L"sharey/tool-ellipse",0,-1,L"Эллипс",L"Ellipse"},
 {L"sharey/tool-line",0,-1,L"Линия",L"Line"},{L"sharey/tool-arrow",0,-1,L"Стрелка",L"Arrow"},
 {L"sharey/tool-freehand",0,-1,L"Карандаш",L"Pencil"},{L"sharey/tool-text",0,-1,L"Текст",L"Text"},
 {L"sharey/tool-speech-balloon",0,-1,L"Текст на плашке",L"Speech balloon"},{L"sharey/tool-step",0,-1,L"Нумерация",L"Step"},
 {L"sharey/tool-image",0,-1,L"Изображение",L"Image"},{L"sharey/tool-clone",0,-1,L"Штамп",L"Clone"},
 {L"sharey/tool-emoji",0,-1,L"Эмодзи",L"Emoji"},{L"sharey/tool-cursor",0,-1,L"Курсор",L"Cursor"},
 {L"sharey/tool-highlight",0,-1,L"Маркер",L"Highlight"},{L"sharey/tool-smart-eraser",0,-1,L"Умный ластик",L"Smart eraser"},
 {L"sharey/tool-blur",0,-1,L"Размытие",L"Blur"},{L"sharey/tool-pixelate",0,-1,L"Пикселизация",L"Pixelate"},
 {L"sharey/tool-magnify",0,-1,L"Лупа",L"Magnify"},{L"sharey/tool-spotlight",0,-1,L"Подсветка",L"Spotlight"},
 {L"common/info",0,-1,L"О программе",L"About"}
};
#define NROLE ((int)ARRAYSIZE(roles))
_Static_assert(NROLE<=SYMAX,"icon limit");
// Slot 2 is the user's imported set. Slot 3 was retired in 0.5.7.
static const LPCWSTR iconFiles[]={L"Classic",L"Mono",L"Active",NULL,L"Pixelarticons",L"HackerNoon",L"Retro16",L"Optics"};
static LPCWSTR roleText(int i){
    if(currentLanguage>=2&&currentLanguage<6&&i>=36){
        static const LPCWSTR tools[][4]={
          {L"Rechteckiger Bereich",L"Área rectangular",L"Zone rectangulaire",L"矩形选区"},
          {L"Elliptischer Bereich",L"Área elíptica",L"Zone elliptique",L"椭圆选区"},
          {L"Freihandbereich",L"Área libre",L"Zone libre",L"自由选区"},
          {L"Auswählen",L"Seleccionar",L"Sélection",L"选择"},
          {L"Rechteck",L"Rectángulo",L"Rectangle",L"矩形"},
          {L"Ellipse",L"Elipse",L"Ellipse",L"椭圆"},
          {L"Linie",L"Línea",L"Ligne",L"线条"},
          {L"Pfeil",L"Flecha",L"Flèche",L"箭头"},
          {L"Stift",L"Lápiz",L"Crayon",L"画笔"},
          {L"Text",L"Texto",L"Texte",L"文字"},
          {L"Sprechblase",L"Bocadillo",L"Bulle de texte",L"气泡"},
          {L"Nummerierung",L"Numeración",L"Numérotation",L"编号"},
          {L"Bild",L"Imagen",L"Image",L"图像"},
          {L"Stempel",L"Clonar",L"Tampon",L"仿制图章"},
          {L"Emoji",L"Emoji",L"Émoji",L"表情"},
          {L"Mauszeiger",L"Cursor",L"Curseur",L"光标"},
          {L"Textmarker",L"Marcador",L"Surligneur",L"荧光笔"},
          {L"Intelligenter Radierer",L"Borrador inteligente",L"Gomme intelligente",L"智能橡皮擦"},
          {L"Weichzeichnen",L"Desenfocar",L"Flou",L"模糊"},
          {L"Verpixeln",L"Pixelar",L"Pixellisation",L"马赛克"},
          {L"Lupe",L"Lupa",L"Loupe",L"放大镜"},
          {L"Spotlicht",L"Foco",L"Projecteur",L"聚光灯"}
        };
        if(i-36<(int)ARRAYSIZE(tools))return tools[i-36][currentLanguage-2];
    }
    if(currentLanguage>=2&&currentLanguage<6){
        static const struct {int index;LPCWSTR text[4];} extras[]={
          {12,{L"Seitenleiste",L"Barra lateral",L"Panneau latéral",L"侧栏"}},
          {15,{L"Logo",L"Logotipo",L"Logo",L"标志"}},
          {16,{L"Menü",L"Menú",L"Menu",L"菜单"}},
          {19,{L"Wiederherstellen",L"Restaurar",L"Restaurer",L"还原"}},
          {21,{L"Infobereich",L"Bandeja",L"Zone de notification",L"托盘图标"}},
          {27,{L"GIF",L"GIF",L"GIF",L"GIF"}},
          {31,{L"Datei kopieren",L"Copiar archivo",L"Copier le fichier",L"复制文件"}},
          {32,{L"Pfad kopieren",L"Copiar ruta",L"Copier le chemin",L"复制路径"}},
          {33,{L"Untermenü",L"Submenú",L"Sous-menu",L"子菜单"}},
          {34,{L"Liste",L"Lista",L"Liste",L"列表"}},
          {35,{L"Auswahl",L"Selección",L"Sélection",L"选中"}}
        };
        for(unsigned j=0;j<ARRAYSIZE(extras);j++)if(extras[j].index==i)return extras[j].text[currentLanguage-2];
    }
    return roles[i].label?T(roles[i].label):currentLanguage?roles[i].en:roles[i].ru;
}
static int roleIndex(LPCWSTR key){
    for(int i=0;i<NROLE;i++)if(!lstrcmpW(roles[i].key,key))return i;
    return -1;
}
static LPCWSTR menuRole(const Entry *e){
    static const LPCWSTR commands[]={L"sharey/capture",L"sharey/record",L"sharey/eyedropper",L"common/open-folder",
      L"common/shortcuts",L"common/settings",L"sharey/window",L"common/exit",L"sharey/region",L"sharey/capture-monitor",
      L"sharey/capture-window",L"sharey/record",L"sharey/record-gif",L"sharey/record-stop"};
    if(e->id==SY_REPEAT||e->id==MULTI_REGION||e->id==SCROLL_REGION)return L"sharey/region";
    if(e->id==OPEN_PROJECT)return L"common/open";
    if(e->id==SY_OCR)return L"common/copy";
    if(e->id==CHOOSE_MONITOR)return L"sharey/capture-monitor";
    if(e->id==SHOT_DELAY)return L"common/settings";
    if(e->id==CANCEL_SHOT)return L"common/close";
    if(e->id==117)return L"common/settings";
    if(e->id==115)return L"sharey/after-capture";
    if(e->id==116)return L"sharey/capture-monitor";
    if(e->msg==112||(e->id==112&&e->msg==0))return L"common/open";
    if(e->id>=4000)return L"common/open-folder";
    if(e->id>=101&&e->id<=114)return commands[e->id-101];
    return e->id==300?L"common/open-folder":e->id==301?L"common/copy":L"common/copy-path";
}
typedef struct {const BYTE *view,*plane[SYMAX];BYTE channels[SYMAX];BOOL tried;} IconSource;
typedef struct {HBITMAP bmp;int role,px,mode;COLORREF ink;} IconTile;
static struct {
    WCHAR prefs[MAX_PATH],bin[MAX_PATH],root[MAX_PATH],profile[MAX_PATH],name[64];
    int mode,slot;
    IconSource src[ARRAYSIZE(iconFiles)];
    IconTile tiles[72];
    HICON customTray,originalTray;
} ip;
static void dropTiles(void){
    for(unsigned j=0;j<ARRAYSIZE(ip.src);j++)if(ip.src[j].view)UnmapViewOfFile(ip.src[j].view);
    ZeroMemory(ip.src,sizeof(ip.src));
    for(int i=0;i<(int)ARRAYSIZE(ip.tiles);i++)if(ip.tiles[i].bmp)DeleteObject(ip.tiles[i].bmp);
    ZeroMemory(ip.tiles,sizeof(ip.tiles));ip.slot=0;
}
static void mapSource(IconSource *s,LPCWSTR file){
    if(s->tried)return;
    s->tried=TRUE;
    HANDLE f=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return;
    LARGE_INTEGER len;
    if(!GetFileSizeEx(f,&len)||len.QuadPart<4||len.QuadPart>2097152){CloseHandle(f);return;}
    HANDLE mapping=CreateFileMappingW(f,NULL,PAGE_READONLY,0,0,NULL);CloseHandle(f);
    if(!mapping)return;
    const BYTE *buf=MapViewOfFile(mapping,FILE_MAP_READ,0,0,0);CloseHandle(mapping);
    if(!buf)return;
    s->view=buf;
    if(memcmp(buf,"SYI1",4))return;
    for(int cursor=4;cursor+52<=len.QuadPart;){
        const BYTE *p=buf+cursor;int n=p[48];cursor+=52;
        if((n!=1&&n!=4)||cursor+n*SYICON*SYICON>len.QuadPart||p[47])break;
        WCHAR k[48];if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(const char*)p,-1,k,48))break;
        int id=roleIndex(k);
        if(id>=0){s->plane[id]=buf+cursor;s->channels[id]=(BYTE)n;}
        cursor+=n*SYICON*SYICON;
    }
}
static void readPack(void){
    dropTiles();
    StringCchPrintfW(ip.prefs,MAX_PATH,L"%s\\icons.ini",dataDir);
    StringCchCopyW(ip.bin,MAX_PATH,engine);PathRemoveFileSpecW(ip.bin);
    StringCchCopyW(ip.root,MAX_PATH,ip.bin);PathRemoveFileSpecW(ip.root);PathAppendW(ip.root,L"IconPacks");
    StringCchPrintfW(ip.profile,MAX_PATH,L"%s\\IconPacks",dataDir);
    ip.mode=0;ip.name[0]=0;
    if(!fileExists(ip.prefs))return;
    ip.mode=(int)GetPrivateProfileIntW(L"UI",L"Mode",0,ip.prefs);
    if(ip.mode==3)ip.mode=4;
    if((unsigned)ip.mode>=ARRAYSIZE(iconFiles))ip.mode=0;
    if(ip.mode==2)GetPrivateProfileStringW(L"UI",L"Name",L"",ip.name,64,ip.prefs);
}
static BOOL savePackValue(LPCWSTR section,LPCWSTR key,LPCWSTR value){
    CreateDirectoryW(dataDir,NULL);
    HANDLE f=CreateFileW(ip.prefs,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f!=INVALID_HANDLE_VALUE){DWORD wr;WORD bom=0xfeff;WriteFile(f,&bom,2,&wr,NULL);CloseHandle(f);}
    return WritePrivateProfileStringW(section,key,value,ip.prefs);
}
static const BYTE *iconPlane(int id,int mode,int *n){
    WCHAR file[MAX_PATH];IconSource *s;
    if((unsigned)mode>=ARRAYSIZE(iconFiles)||!iconFiles[mode]||id<0||id>=NROLE||
       FAILED(StringCchPrintfW(file,MAX_PATH,L"%s\\%s.syi",mode==2?dataDir:ip.bin,iconFiles[mode])))return NULL;
    s=&ip.src[mode];
    mapSource(s,file);*n=s->channels[id];return s->plane[id];
}
static HBITMAP packBitmap(int id,int mode,int size,COLORREF ink){
    if(id<0||id>=NROLE||size<1||size>128)return NULL;
    if(mode<0)mode=ip.mode;
    if(mode>=4&&(id==15||id==21))return NULL; // Preserve original Y without mapping Classic.syi.
    for(int i=0;i<(int)ARRAYSIZE(ip.tiles);i++){
        IconTile *t=ip.tiles+i;
        if(t->bmp&&t->role==id&&t->mode==mode&&t->px==size&&t->ink==ink)return t->bmp;
    }
    int channels=0;
    const BYTE *plane=iconPlane(id,mode,&channels);
    BOOL pixel=mode>=4&&mode<=6&&plane&&size>=16;
    if(!plane&&mode>0)plane=iconPlane(id,0,&channels);
    if(!plane)return NULL;
    BITMAPINFO info={0};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=size;
    info.bmiHeader.biHeight=-size;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
    BYTE *out=NULL;
    HBITMAP bmp=CreateDIBSection(NULL,&info,DIB_RGB_COLORS,(void**)&out,NULL,0);
    if(!bmp||!out){if(bmp)DeleteObject(bmp);return NULL;}
    // Each pixel-art source cell occupies exactly 3 x 3 archive samples.
    // Nearest at normal and larger sizes; area coverage for tiny controls.
    if(pixel){
        for(int y=0;y<size;y++)for(int x=0;x<size;x++){
            int sy=((2*y+1)*8/size)*3+1,sx=((2*x+1)*8/size)*3+1;
            const BYTE *sample=plane+(sy*SYICON+sx)*channels;
            if(channels==4)CopyMemory(out,sample,4);
            else{
                int a=*sample;out[3]=*sample;out[0]=(BYTE)((GetBValue(ink)*a+127)/255);
                out[1]=(BYTE)((GetGValue(ink)*a+127)/255);out[2]=(BYTE)((GetRValue(ink)*a+127)/255);
            }
            out+=4;
        }
    }
    // Exact area downsample in integer coordinates. Source already premultiplied.
    else for(int y=0;y<size;y++)for(int x=0;x<size;x++){
        unsigned acc[4]={0};
        for(int sy=y*SYICON/size;sy*size<(y+1)*SYICON;sy++){
            int wy=min((sy+1)*size,(y+1)*SYICON)-max(sy*size,y*SYICON);
            for(int sx=x*SYICON/size;sx*size<(x+1)*SYICON;sx++){
                int wx=min((sx+1)*size,(x+1)*SYICON)-max(sx*size,x*SYICON);
                const BYTE *pixel=plane+(sy*SYICON+sx)*channels;
                for(int k=0;k<channels;k++)acc[k]+=pixel[k]*wx*wy;
            }
        }
        for(int k=0;k<channels;k++)out[k]=(BYTE)((acc[k]+SYICON*SYICON/2)/(SYICON*SYICON));
        if(channels==1){
            int a=out[0];out[3]=(BYTE)a;out[0]=(BYTE)((GetBValue(ink)*a+127)/255);
            out[1]=(BYTE)((GetGValue(ink)*a+127)/255);out[2]=(BYTE)((GetRValue(ink)*a+127)/255);
        }
        out+=4;
    }
    
    IconTile *slot=&ip.tiles[ip.slot++%ARRAYSIZE(ip.tiles)];if(slot->bmp)DeleteObject(slot->bmp);
    *slot=(IconTile){bmp,id,size,mode,ink};return bmp;
}
static BOOL packBlit(HDC dc,int id,int mode,int x,int y,int size,COLORREF ink,BYTE alpha){
    HBITMAP bitmap=packBitmap(id,mode,size,ink);if(!bitmap)return FALSE;
    HDC src=CreateCompatibleDC(dc);if(!src)return FALSE;
    HGDIOBJ old=SelectObject(src,bitmap);BLENDFUNCTION f={AC_SRC_OVER,0,alpha,AC_SRC_ALPHA};
    BOOL ok=AlphaBlend(dc,x,y,size,size,src,0,0,size,size,f);
    SelectObject(src,old);DeleteDC(src);return ok;
}
static BOOL packDraw(HDC dc,LPCWSTR key,int x,int y,int size,COLORREF ink){
    return packBlit(dc,roleIndex(key),-1,x,y,size,ink,255);
}
static void syncTrayPack(void){
    int size=GetSystemMetrics(SM_CXSMICON);
    HICON replaced=ip.customTray;ip.customTray=NULL;
    if(!ip.originalTray)ip.originalTray=tray.hIcon;
    if(ip.mode==2){
        HBITMAP icon=packBitmap(21,-1,size,RGB(240,240,240));
        if(icon){
            BYTE blank[2048]={0};HBITMAP mask=CreateBitmap(size,size,1,1,blank);
            ICONINFO info={TRUE,0,0,mask,icon};ip.customTray=CreateIconIndirect(&info);DeleteObject(mask);
        }
    }
    tray.hIcon=ip.customTray?ip.customTray:ip.originalTray;
    if(registered&&!testing)Shell_NotifyIconW(NIM_MODIFY,&tray);
    if(replaced)DestroyIcon(replaced);
}
