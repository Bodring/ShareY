// Settings shared with the short-lived capture worker. No files written before Apply.
#include <dwmapi.h>
#include <uxtheme.h>
#include <commctrl.h>
#include <stdio.h>
#include <shlwapi.h>
#include <windowsx.h>
#include <shobjidl.h>
#include "palette.h"
#include "UIFonts.h"
static LPCWSTR appFaces[FIRST_USER_FACE+USER_FACE_COUNT]={L"Segoe UI",L"Segoe UI Variable Text",L"Arial",L"Calibri",L"Candara",L"Tahoma",L"Verdana",L"Trebuchet MS",L"Georgia",L"Consolas",L"Microsoft YaHei UI",L"Inter",L"Roboto",L"Open Sans",L"Noto Sans",L"PT Sans",L"IBM Plex Sans",L"Aptos",L"Ubuntu Mono",L"JetBrains Mono",L"Pixelify Sans",L"Tiny5",L"Comic Sans MS",L"",L"GNF",L"IBM Plex Mono"};
#define SY_THEME_COUNT ARRAYSIZE(themes)
#define SY_LANG_COUNT LANG_COUNT
#define SY_FACE_COUNT FIRST_USER_FACE
#define SY_KEY_PREFS KEY_PREFS
#include "../shared/Commands.h"
#include "../shared/Preferences.h"
#include "../shared/Adjustments.h"
#include "AfterPrefs.h"
typedef struct {int values[ARRAYSIZE(profileKeys)];BOOL custom;WCHAR name[25];} CapturePreset;
static void cleanProfileName(WCHAR *s){
    for(WCHAR *p=s;*p;p++)if(*p<32)*p=L' ';
    StrTrimW(s,L" \t\"'");
    int n=lstrlenW(s);if(n&&IS_HIGH_SURROGATE(s[n-1]))s[n-1]=0;
}
#include "HdrPrefs.h"
#include "VideoPrefs.h"
#include "FilePrefs.h"
#include "SavedColors.h"
#include "RailPrefs.h"
typedef struct Settings {int v[NSET];HdrPrefs hdr;VideoPrefs video;FilePrefs file;WCHAR folder[MAX_PATH];CapturePreset preset[3];int side;BOOL hasOther;int other[4];
    // The worker still reads the resolved Radius. Only the local UI needs
    // the last slider position and whether a preset or the slider set it.
    RailPrefs rail;
    ColorLibrary colors;
    ThemeExtras theme;
    int savedRadius;
    int extraKeys[2],captureDelay;
    AfterPrefs after;
    int lensZoom,lensGrid,dimPercent,autoBar,fastPng,spaceText;
    BOOL manualRadius,hideTips,roundWindow,raised,fillOnly,clickRings;
} Settings;
static ThemeRoles *activeRoles(Settings *s){return &s->theme.side[s->side==1];}
enum { LEGACY_KEYS=BIND_PICK-BIND_REGION+1 };
_Static_assert(LEGACY_KEYS==6 && KEY_COUNT==LEGACY_KEYS+2,"Check shortcut migration");
static int keyDefault(int i){
    return i<LEGACY_KEYS?meta[BIND_REGION+i].def:KEY_COMBO(i==LEGACY_KEYS?'5':'8',MOD_CONTROL|MOD_SHIFT);
}
static int keyValue(const Settings *s,int i){
    return i<LEGACY_KEYS?s->v[BIND_REGION+i]:s->extraKeys[i-LEGACY_KEYS];
}
static void setKeyValue(Settings *s,int i,int value){
    if(i<LEGACY_KEYS)s->v[BIND_REGION+i]=value;
    else s->extraKeys[i-LEGACY_KEYS]=value;
}
static void loadExtraKeys(Settings *s,LPCWSTR path){
    s->captureDelay=syCaptureDelay((int)GetPrivateProfileIntW(L"Lite",L"CaptureDelay",0,path));
    for(int i=LEGACY_KEYS;i<KEY_COUNT;i++){
        int v=(int)GetPrivateProfileIntW(L"Lite",i==LEGACY_KEYS?L"KeyOCR":L"KeyRepeat",keyDefault(i),path);
        if((unsigned)v>4095)v=0;
        // Never take a combination already assigned in the user's old profile.
        for(int j=0;j<i;j++)if(v==keyValue(s,j))v=0;
        setKeyValue(s,i,v);
    }
}
static BOOL intermediateRadius(int n){return n>0&&n<meta[RADIUS].max;}
static void syncRadiusChoice(Settings *s,BOOL manual){
    int n=s->v[RADIUS];
    s->manualRadius=n>=0&&(manual||intermediateRadius(n));
    if(s->manualRadius)s->savedRadius=n;
}
#include "PaletteMode.h"
static void capturePreset(CapturePreset *p,const Settings *s){
   for(int i=0;i<(int)ARRAYSIZE(profileKeys);i++)p->values[i]=s->v[profileKeys[i]];
   p->custom=TRUE;
}
static BOOL restorePreset(Settings *s,int index){
   if(index<0||index>2)return FALSE;
   CapturePreset *p=&s->preset[index];Settings next=*s;
   for(int i=0;i<(int)ARRAYSIZE(profileKeys);i++){
       int k=profileKeys[i],v=p->custom?p->values[i]:syProfileDefault(index,k);
       if(v<meta[k].min||v>meta[k].max)return FALSE;
       next.v[k]=v;
   }
   if(!next.v[COPY]&&!next.v[SAVE])return FALSE;
   *s=next;return TRUE;
}
static Settings cfg;
// Each selection cue is shown in at most two capture sessions.
static int guideUses,guideLoaded;
static int expireDays;
static WCHAR ini[MAX_PATH],dataDir[MAX_PATH],engine[MAX_PATH];
static BOOL testing;
static HWND trayWnd,mainWnd;
static HANDLE worker;
static int rawActions;
static BOOL dirExists(LPCWSTR p){DWORD a=GetFileAttributesW(p);return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY);}
static int languageForWindowsUI(LANGID language){
   switch(PRIMARYLANGID(language)){
   case LANG_RUSSIAN:return 0;
   case LANG_GERMAN:return 2;
   case LANG_SPANISH:return 3;
   case LANG_FRENCH:return 4;
   case LANG_CHINESE:return 5;
   default:return 1;
   }
}
static int systemLanguage(void){return languageForWindowsUI(GetUserDefaultUILanguage());}
#ifndef SHAREY_PIXEL_STEP_DEFINED
#define SHAREY_PIXEL_STEP_DEFINED
static int pixelStep;
#endif
#include "LocalFonts.h"
static void styleFile(WCHAR path[MAX_PATH]){StringCchPrintfW(path,MAX_PATH,L"%s\\native-tools.ini",dataDir);}
static BOOL smartGuides(void){
    WCHAR path[MAX_PATH];styleFile(path);
    return GetPrivateProfileIntW(L"editor",L"SmartGuides",0,path)==1;
}
static BOOL writeGuides(BOOL enabled){
    WCHAR path[MAX_PATH];styleFile(path);
    if(!CreateDirectoryW(dataDir,NULL)&&GetLastError()!=ERROR_ALREADY_EXISTS)return FALSE;
    return WritePrivateProfileStringW(L"editor",L"SmartGuides",enabled?L"1":L"0",path);
}
#include "Loupe.h"
static void readPrefs(void){
   WCHAR sections[512];
   GetPrivateProfileStringW(L"Lite",L"SidebarSections",L"",sections,ARRAYSIZE(sections),ini);
   cfg.rail=railParse(sections,GetPrivateProfileIntW(L"Lite",L"SidebarDensity",0,ini));
   WCHAR folder[MAX_PATH]=L"";
   int days=GetPrivateProfileIntW(L"Lite",L"ExpireDays",0,ini);
   expireDays=days==7||days==30||days==90?days:0;
   cfg.roundWindow=GetPrivateProfileIntW(L"Lite",L"RoundedWindow",1,ini)!=0;
   cfg.fillOnly=GetPrivateProfileIntW(L"Lite",L"FillOnly",0,ini)==1;
   cfg.raised=GetPrivateProfileIntW(L"Lite",L"RaisedButtons",0,ini)==1;
   cfg.clickRings=GetPrivateProfileIntW(L"Lite",L"ClickRings",0,ini)==1;
   cfg.hideTips=!!GetPrivateProfileIntW(L"Lite",L"HideCaptureTips",0,ini);
   UINT uses=GetPrivateProfileIntW(L"Lite",L"HoldHintUses",0,ini);
   guideLoaded=guideUses=(int)min(2u,uses);
   ZeroMemory(cfg.preset,sizeof(cfg.preset));
   for(int j=0;j<3;j++){
       WCHAR key[16],spec[256];StringCchPrintfW(key,16,L"Preset%d",j+1);
       if(!GetPrivateProfileStringW(L"Lite",key,L"",spec,ARRAYSIZE(spec),ini))continue;
       WCHAR *pos=spec,*end;CapturePreset p={0};
       for(int i=0;i<(int)ARRAYSIZE(profileKeys);i++){
           int k=profileKeys[i];long v=wcstol(pos,&end,10);
           if(end==pos||*end!=L','||v<meta[k].min||v>meta[k].max)break;
           p.values[i]=k==RESERVED_EDITOR?1:(int)v;pos=end+1;
           if(i+1==(int)ARRAYSIZE(profileKeys)&&!*pos){p.custom=TRUE;cfg.preset[j]=p;}
       }
   }
   for(int j=0;j<3;j++){
       WCHAR key[32];StringCchPrintfW(key,32,L"ProfileName%d",j+1);
       GetPrivateProfileStringW(L"Lite",key,L"",cfg.preset[j].name,25,ini);cleanProfileName(cfg.preset[j].name);
   }
   {
      SHGetFolderPathW(NULL,CSIDL_MYPICTURES,NULL,SHGFP_TYPE_CURRENT,folder);
      StringCchCatW(folder,MAX_PATH,L"\\Screenshots");
   }
   GetPrivateProfileStringW(L"Lite",L"Folder",folder,cfg.folder,MAX_PATH,ini);
   for(int i=0;i<NSET;i++){
       if(i==RESERVED_EDITOR){cfg.v[i]=1;continue;}
       int n=(int)GetPrivateProfileIntW(L"Lite",meta[i].key,i==LANG_OPT?systemLanguage():i==TOOLBAR_LINKED?(cfg.v[TOOLBAR]==100):meta[i].def,ini);
       cfg.v[i]=(n<meta[i].min||n>meta[i].max)?meta[i].def:n;
   }
   loadExtraKeys(&cfg,ini);
   cfg.after=readAfter(ini);
   int zoom=GetPrivateProfileIntW(L"Lite",L"LoupeZoom",8,ini);
   cfg.lensZoom=loupeSteps[loupeIndex(zoom)];
   cfg.lensGrid=GetPrivateProfileIntW(L"Lite",L"LoupeGrid",1,ini)==1;
   unsigned dim=GetPrivateProfileIntW(L"Lite",L"RegionDim",20,ini);
   cfg.dimPercent=dim<=90?(int)dim:20;
   cfg.spaceText=GetPrivateProfileIntW(L"Lite",L"SpaceText",0,ini)==1;
   cfg.autoBar=GetPrivateProfileIntW(L"Lite",L"AutoMoveToolbar",1,ini)==1;
   cfg.fastPng=GetPrivateProfileIntW(L"Lite",L"FastCopyPng",0,ini)==1;
   readColors(&cfg.colors,ini);
   readRoles(&cfg.theme,ini);
   int saved=(int)GetPrivateProfileIntW(L"Lite",L"LastCustomRadius",-1,ini);
   cfg.savedRadius=(saved>=0&&saved<=meta[RADIUS].max)?saved:-1;
   syncRadiusChoice(&cfg,saved==cfg.v[RADIUS]&&GetPrivateProfileIntW(L"Lite",L"ManualRadius",0,ini)==1);
   readLocalFaces(&cfg);
   if(displayOnly(cfg.v[FACE_OPT])||!offeredFace(cfg.v[FACE_OPT],cfg.v[LANG_OPT]))cfg.v[FACE_OPT]=0;
   if(!offeredFace(cfg.v[HEAD_FACE],cfg.v[LANG_OPT]))cfg.v[HEAD_FACE]=-1;
   pixelStep=cfg.v[PIXEL_STEP];
   loadPaletteSide(&cfg,ini);
   hdrLoad(&cfg.hdr,ini);videoLoad(&cfg.video,ini);fileLoad(&cfg.file,ini);
}
static BOOL faceAvailable(HDC dc,int i){
    if(!offeredFace(i,currentLanguage))return FALSE;
    if(i==0)return TRUE;
    if(!dc)return FALSE;
    if(isLocalFace(i))return activateLocalFace(i);
   privateFont(i,TRUE);
    HFONT font=CreateFontW(-14,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,0,0,appFaces[i]);
    if(!font)return FALSE;
    HFONT previous=SelectObject(dc,font);
    WCHAR actual[LF_FACESIZE]={0};
    BOOL found=previous&&GetTextFaceW(dc,LF_FACESIZE,actual)&&!lstrcmpiW(appFaces[i],actual);
    if(previous)SelectObject(dc,previous);
    DeleteObject(font);return found;
}
// On the first normal launch seed a separate ShareY profile from Lite.
static void seedShareY(LPCWSTR appData,LPCWSTR target){
   WCHAR source[MAX_PATH],from[MAX_PATH],to[MAX_PATH];
   if(dirExists(target)||FAILED(StringCchPrintfW(source,MAX_PATH,L"%s\\ShareX-Lite",appData)))return;
   DWORD attr=GetFileAttributesW(source);
   if(attr==INVALID_FILE_ATTRIBUTES||!(attr&FILE_ATTRIBUTE_DIRECTORY)||(attr&FILE_ATTRIBUTE_REPARSE_POINT))return;
   if(!CreateDirectoryW(target,NULL))return;
   LPCWSTR files[]={L"settings.ini",L"editor.json",L"tools.ini"};
   for(int i=0;i<3;i++){
       if(FAILED(StringCchPrintfW(from,MAX_PATH,L"%s\\%s",source,files[i]))||
          FAILED(StringCchPrintfW(to,MAX_PATH,L"%s\\%s",target,files[i])))continue;
       WIN32_FILE_ATTRIBUTE_DATA file;
       if(!GetFileAttributesExW(from,GetFileExInfoStandard,&file)||
           (file.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))||
           file.nFileSizeHigh||file.nFileSizeLow>4u*1024u*1024u)continue;
       if(CopyFileW(from,to,TRUE)&&(file.dwFileAttributes&FILE_ATTRIBUTE_READONLY))
           SetFileAttributesW(to,FILE_ATTRIBUTE_NORMAL);
   }
}
static BOOL paths(void){
   DWORD count=GetModuleFileNameW(NULL,engine,MAX_PATH); if(!count||count>=MAX_PATH)return FALSE;
   WCHAR *p=wcsrchr(engine,L'\\'); if(!p)return FALSE;p[1]=0;
   if(FAILED(StringCchCatW(engine,MAX_PATH,L"engine\\LiteCapture.exe")))return FALSE;
   if(testing){
       if(!GetFullPathNameW(L"tray-test-profile",MAX_PATH,dataDir,NULL))return FALSE;
   }else {
       WCHAR appData[MAX_PATH];
       if(FAILED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA,NULL,SHGFP_TYPE_CURRENT,appData)))return FALSE;
       if(FAILED(StringCchPrintfW(dataDir,MAX_PATH,L"%s\\ShareY",appData)))return FALSE;
       seedShareY(appData,dataDir);
   }
   if(FAILED(StringCchPrintfW(ini,MAX_PATH,L"%s\\settings.ini",dataDir)))return FALSE;
   readPrefs();currentLanguage=cfg.v[LANG_OPT];
   if(cfg.v[FACE_OPT]||cfg.v[HEAD_FACE]>=0){
       HDC dc=GetDC(NULL);if(!faceAvailable(dc,cfg.v[FACE_OPT]))cfg.v[FACE_OPT]=0;
       if(cfg.v[HEAD_FACE]>=0&&!faceAvailable(dc,cfg.v[HEAD_FACE]))cfg.v[HEAD_FACE]=-1;
       ReleaseDC(NULL,dc);
   }
   return TRUE;
}
static BOOL storePrefs(const Settings* s){
   WCHAR tmp[MAX_PATH],line[12288];DWORD n;
   if(FAILED(StringCchPrintfW(tmp,MAX_PATH,L"%s.tmp",ini)))return FALSE;
   if(!CreateDirectoryW(dataDir,NULL)&&GetLastError()!=ERROR_ALREADY_EXISTS)return FALSE;
   if(FAILED(StringCchPrintfW(line,ARRAYSIZE(line),L"\xFEFF[Lite]\r\nFolder=%s\r\nExpireDays=%d\r\n",s->folder,expireDays)))return FALSE;
   for(int i=0;i<NSET;i++){
       if(i==RESERVED_EDITOR)continue;
       int v=s->v[i];
       if((i==FACE_OPT||i==HEAD_FACE)&&isLocalFace(v))v=meta[i].def;
       WCHAR key[64];StringCchPrintfW(key,64,L"%s=%d\r\n",meta[i].key,v);
       if(FAILED(StringCchCatW(line,ARRAYSIZE(line),key)))return FALSE;
   }
   if(!railWrite(&s->rail,line,ARRAYSIZE(line)))return FALSE;
   WCHAR lens[160];
   StringCchPrintfW(lens,160,L"LoupeZoom=%d\r\nLoupeGrid=%d\r\nRegionDim=%d\r\nAutoMoveToolbar=%d\r\nFastCopyPng=%d\r\nSpaceText=%d\r\n",
        s->lensZoom,!!s->lensGrid,s->dimPercent,!!s->autoBar,!!s->fastPng,!!s->spaceText);
   if(FAILED(StringCchCatW(line,ARRAYSIZE(line),lens)))return FALSE;
   if(!writeAfter(&s->after,line,ARRAYSIZE(line)))return FALSE;
   WCHAR capture[100];
   if(FAILED(StringCchPrintfW(capture,ARRAYSIZE(capture),L"KeyOCR=%d\r\nKeyRepeat=%d\r\nCaptureDelay=%d\r\n",
       s->extraKeys[0],s->extraKeys[1],syCaptureDelay(s->captureDelay)))||
       FAILED(StringCchCatW(line,ARRAYSIZE(line),capture)))return FALSE;
   if(s->clickRings&&FAILED(StringCchCatW(line,ARRAYSIZE(line),L"ClickRings=1\r\n")))return FALSE;
   WCHAR guidance[128];
   StringCchPrintfW(guidance,128,L"FillOnly=%d\r\nRaisedButtons=%d\r\nRoundedWindow=%d\r\nHideCaptureTips=%d\r\nHoldHintUses=%d\r\n",!!s->fillOnly,!!s->raised,!!s->roundWindow,!!s->hideTips,guideUses);
   if(FAILED(StringCchCatW(line,ARRAYSIZE(line),guidance)))return FALSE;
   WCHAR shape[80];
   if(FAILED(StringCchPrintfW(shape,ARRAYSIZE(shape),L"LastCustomRadius=%d\r\nManualRadius=%d\r\n",s->savedRadius,!!s->manualRadius))||
      FAILED(StringCchCatW(line,ARRAYSIZE(line),shape)))return FALSE;
   for(int j=0;j<3;j++)if(s->preset[j].custom){
      WCHAR v[24];StringCchPrintfW(v,24,L"Preset%d=",j+1);
      if(FAILED(StringCchCatW(line,ARRAYSIZE(line),v)))return FALSE;
      for(int i=0;i<(int)ARRAYSIZE(profileKeys);i++){
         StringCchPrintfW(v,24,L"%d,",s->preset[j].values[i]);
         if(FAILED(StringCchCatW(line,ARRAYSIZE(line),v)))return FALSE;
      }
      if(FAILED(StringCchCatW(line,ARRAYSIZE(line),L"\r\n")))return FALSE;
   }
   for(int j=0;j<3;j++)if(s->preset[j].name[0]){
       WCHAR pair[64];StringCchPrintfW(pair,64,L"ProfileName%d=%s\r\n",j+1,s->preset[j].name);
       if(FAILED(StringCchCatW(line,ARRAYSIZE(line),pair)))return FALSE;
   }
   if(!appendPaletteSide(s,line,ARRAYSIZE(line))||!hdrStore(&s->hdr,line,ARRAYSIZE(line))||
      !videoStore(&s->video,line,ARRAYSIZE(line))||!fileStore(&s->file,line,ARRAYSIZE(line)))return FALSE;
   if(!appendRoles(s->theme,line,ARRAYSIZE(line))||!appendColors(&s->colors,line,ARRAYSIZE(line)))return FALSE;
   if(!writeLocalFaces(s,line,ARRAYSIZE(line)))return FALSE;
   WCHAR faceLine[160];
   if(FAILED(StringCchPrintfW(faceLine,ARRAYSIZE(faceLine),L"Language=%s\r\nInterfaceFont=%s\r\n",languageTags[s->v[LANG_OPT]],appFaces[s->v[FACE_OPT]]))||
      FAILED(StringCchCatW(line,ARRAYSIZE(line),faceLine)))return FALSE;
   HANDLE f=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
   if(f==INVALID_HANDLE_VALUE)return FALSE;
   DWORD len=(DWORD)(wcslen(line)*sizeof(WCHAR));
   BOOL ok=WriteFile(f,line,len,&n,NULL)&&n==len;CloseHandle(f);
   // A short-lived reader can deny replacement. Keep the original intact
   // until the complete temporary file can be renamed (at most 60 ms retry).
   if(ok)for(unsigned attempt=0;attempt<5;attempt++){
       if(MoveFileExW(tmp,ini,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
           WritePrivateProfileStringW(NULL,NULL,NULL,ini);return TRUE;
       }
       DWORD error=GetLastError();
       if(attempt==4||(error!=ERROR_SHARING_VIOLATION&&error!=ERROR_LOCK_VIOLATION&&error!=ERROR_ACCESS_DENIED))break;
       Sleep(4u<<attempt);
   }
   DeleteFileW(tmp);return FALSE;
}
static COLORREF mix(COLORREF a,COLORREF b,int q){
#define BLENDCOMP(k) ((k(a)*(100-q)+k(b)*q)/100)
   return RGB(BLENDCOMP(GetRValue),BLENDCOMP(GetGValue),BLENDCOMP(GetBValue));
#undef BLENDCOMP
}

#ifdef PARITY_CHECK
static BOOL testHighContrast;
#endif
static BOOL highContrast(void){
#ifdef PARITY_CHECK
   if(testHighContrast)return TRUE;
#endif
   HIGHCONTRASTW hc={0};hc.cbSize=sizeof(hc);SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0);
   return !!(hc.dwFlags&HCF_HIGHCONTRASTON);
}
static COLORREF paletteColor(const Settings *pref,int key,BOOL light,BOOL contrast){
   if(contrast)return GetSysColor(key==0?COLOR_WINDOW:key==1?COLOR_WINDOWTEXT:COLOR_HOTLIGHT);
   BOOL swap=pref->side&&pref->side!=(light?1:2);
   int custom=swap?(pref->hasOther?pref->other[key+1]:16777216):pref->v[paletteKeys[key+1]];
   return custom==16777216?themes[themeForSide(pref,light)].c[light?1:0][key]:(COLORREF)custom;
}
static COLORREF colorOf(const Settings *pref,int key){
   return paletteColor(pref,key,lightMode(pref),highContrast());
}

static COLORREF tone(int key){return colorOf(&cfg,key);}

