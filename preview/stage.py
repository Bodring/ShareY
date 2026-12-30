"""Assemble the Preview variant in a separate disposable build tree.

Only the copy is changed. A failed anchor aborts the build rather than falling
back to the profile, mutex or startup entry of the installed edition.
"""
from pathlib import Path
import sys, shutil, os, argparse
sys.dont_write_bytecode=True
from encoder_build import stage_encoder
from window_capture import legacy_component, prepare_window_capture
from pdf_capture import skip_pdf_component, prepare_pdf_capture
here=Path(__file__).resolve().parent
repo=here.parent
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('work',type=Path)
parser.add_argument('--test',action='store_true')
parser.add_argument('--encoder',type=Path)
parser.add_argument('--compact',action='store_true')
parser.add_argument('--packages',type=Path)
args=parser.parse_args()
work=args.work.resolve()
out=work/'run'
src=out/'src'
def copy_tree(origin, target, exclude=()):
    for f in origin.rglob('*'):
        if not f.is_file() or f.suffix.lower() in exclude:continue
        if origin.name=='engine' and f.name.lower()=='ffmpeg.exe':continue
        if args.compact and origin.name=='engine' and f.name!='libSkiaSharp.dll' and f.suffix.lower() in ('.exe','.dll','.json'):continue
        if origin.name=='engine' and (legacy_component(f.name) or skip_pdf_component(f.name)):continue
        dest=target/f.relative_to(origin)
        # Compiled helpers in the variant must never be replaced with stable binaries.
        if origin.name=='engine' and dest.is_file() and (f.suffix.lower()=='.syi' or f.name.lower() in {
            'litecapture.dll','galleryworker.exe','markpaint.dll','screencapture.dll','imageexport.dll','markproject.dll'}):continue
        if dest.is_file() and dest.stat().st_size==f.stat().st_size and dest.stat().st_mtime_ns==f.stat().st_mtime_ns:continue
        dest.parent.mkdir(exist_ok=True,parents=True)
        shutil.copy2(f,dest)
def patch(name,*edits):
    path=src/name
    s=path.read_text('utf-8-sig')
    for old,new in edits:
        if old not in s:raise ValueError(f'{name}: missing {old[:60]!r}')
        s=s.replace(old,new)
    path.write_text(s,'utf-8-sig')
for folder in ['src','shared','Fonts','IconPacks','licenses','Browser','engine']:
    copy_tree(repo/folder,out/folder,('.o','.exe','.pdb') if folder=='src' else ())
stage_encoder(work,repo/'engine/ffmpeg.exe',args.encoder)
for folder in ['docs/appearance']:
    copy_tree(repo/folder,out/folder)
shutil.copy2(repo/'LICENSE',out/'LICENSE')
shutil.copy2(here/'BrowserGuide.txt',out/'Browser/README.txt')
# Preview offers the same font menu in every translation. Keep both
# user choices when a profile is reloaded after a language change.
patch('UIFonts.h',('if(lang==5)return id==0||id==10;','(void)lang;if(id==10)return TRUE;'))
# Always use the profile next to this executable. No import, rename or migration
# of files belonging to an existing Windows installation.
p=src/'settings.h'
s=p.read_text('utf-8-sig')
s=s[:s.index('// On the first normal launch seed')]+s[s.index('static BOOL paths(void){'):]
a=s.index('       WCHAR appData[MAX_PATH];',s.index('static BOOL paths(void){'))
b=s.index('   }\n   if(FAILED(StringCchPrintfW(ini',a)
s=s[:a]+r'''       if(FAILED(StringCchCopyW(dataDir,MAX_PATH,engine))||
          !PathRemoveFileSpecW(dataDir)||!PathRemoveFileSpecW(dataDir)||!PathAppendW(dataDir,L"Data"))return FALSE;
'''+s[b:]
# An explicit Folder always wins. Keep existing libraries discoverable when
# upgrading a portable copy that still relies on the old default directory.
s=s.replace(r'StringCchCatW(folder,MAX_PATH,L"\\Screenshots");',r'''WCHAR legacy[MAX_PATH];
      if(SUCCEEDED(StringCchPrintfW(legacy,MAX_PATH,L"%s\\ShareY Preview 4",folder))&&PathIsDirectoryW(legacy))
          StringCchCopyW(folder,MAX_PATH,legacy);
      else StringCchCatW(folder,MAX_PATH,L"\\ShareY");''')
s=s.replace('i==LANG_OPT?systemLanguage():','i==KEYS&&!testing?0:i==LANG_OPT?systemLanguage():')
s=s.replace('   readPrefs();currentLanguage=cfg.v[LANG_OPT];','''   if(testing)readPrefs();
   else if(!pvLoadPrefs())return FALSE;
   if(!testing&&!pvProfileExists()){
      if(pvIsTest)StringCchPrintfW(cfg.folder,MAX_PATH,L"%s\\\\QA",dataDir);
      cfg.v[KEYS]=0;cfg.v[CURSOR]=0;
      cfg.v[THEME]=14;cfg.v[MODE]=0;cfg.v[FMT]=2;cfg.v[QUALITY]=92;
      // The tray and UI test driver use a deterministic fixture.
      if(pvIsTest){cfg.v[LANG_OPT]=0;cfg.v[MODE]=2;}
      resetPaletteSide(&cfg);
      cfg.v[FACE_OPT]=11;cfg.v[HEAD_FACE]=11;syncPaletteSide(&cfg);
      if(!storePrefs(&cfg))return FALSE;
   }
   if(pvIsTest)cfg.v[KEYS]=0;\n   currentLanguage=cfg.v[LANG_OPT];''').replace('static BOOL paths(void){','static BOOL storePrefs(const Settings*);\nstatic BOOL paths(void){')
s=s.replace('static BOOL storePrefs(const Settings*);',
            'static BOOL pvLoadPrefs(void),pvProfileExists(void);\nstatic BOOL storePrefs(const Settings*);')
assert 'seedShareY' not in s and 'PathIsDirectoryW(legacy)' in s and 'else if(!pvLoadPrefs())' in s
p.write_text(s,'utf-8-sig')
for f in ['LiteCapture.cs','BrowserSetup.cs','Upload.cs']:
    patch(f,('Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"ShareY")',
             'Path.GetFullPath(Path.Combine(AppContext.BaseDirectory,"..","Data"))'))
patch('LiteCapture.cs',('folder=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyPictures),"Screenshots");','''{
            var pictures=Environment.GetFolderPath(Environment.SpecialFolder.MyPictures);
            var legacy=Path.Combine(pictures,"ShareY Preview 4");
            folder=Directory.Exists(legacy)?legacy:Path.Combine(pictures,"ShareY");
        }'''))
# Preserve the existing startup and single-instance keys across upgrades.
patch('GeneralUI.h',
      ('--page=0','--capture'),('key,NAME','key,L"ShareY Preview 4"'),
      ('generalRunKey,NAME','generalRunKey,L"ShareY Preview 4"'))
patch('tray.c',
 ('''        if(!testing&&guideUses!=guideLoaded){
            WCHAR n[8];StringCchPrintfW(n,8,L"%d",guideUses);
            if(CreateDirectoryW(dataDir,NULL)||GetLastError()==ERROR_ALREADY_EXISTS)
                WritePrivateProfileStringW(L"Lite",L"HoldHintUses",n,ini);
        }''','''        if(!testing&&guideUses!=guideLoaded)pvSaveHintUses();'''),
 ('    if(cmd==115||cmd==116){if(!openSource(cmd==116))report(w,T(68));return;}',
  '    if(cmd==115){if(!openSource(FALSE))report(w,T(68));return;}'),
 ('#define WINCLASS L"SXL_Tray_7_Native"','#define WINCLASS L"ShareY_Preview_4_TrayQA"' if args.test else '#define WINCLASS L"ShareY_Preview_4_Tray"'),
 ('#define NAME L"ShareY"','#define NAME L"ShareY"\n#include "PreviewDecl.h"'),
 ('ShareXLite_Menu_Windows_07','ShareY_Preview_104_SideBySide'+('_QA' if args.test else '')),
 ('static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){',
  '#include "PreviewCore.h"\nstatic LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){\n    if(m==PV_DISPATCH){pvDispatch();return 0;}\n    if(m==WM_TIMER&&a==PV_TIMER){pvTick();return 0;}'),
 ('case REOPEN:showNative(0);','case REOPEN:pvReopen();'),
 ('KillTimer(w,CLICK);showNative(0);','KillTimer(w,CLICK);pvReopen();'),
 ('case NIN_KEYSELECT:showNative(0);','case NIN_KEYSELECT:pvReopen();'),
 ('        if(!addIcon()){','        if(!pvIsTest&&!addIcon()){'),
 ('        syncKeys();alScheduleExpiry();','        syncKeys();alScheduleExpiry();\n        pvReady(w);'),
 ('    if(mutex)CloseHandle(mutex);return 0;\n}', '    if(mutex)CloseHandle(mutex);return 0;\n}'))
# Only Preview's own capture bytes are eligible for the last-result card.
# AF_PREVIEW is still set for older workers. New workers can omit the thumbnail
# and lend the early PNG section to the second synchronous notification. No new
# offsets, no change to the DIB/PNG publication or to a visible thumbnail.
patch('AfterShot.cs',
 ('AF_FAST_PNG=128, AF_LOGICAL=512,','AF_FAST_PNG=128, AF_DRAFT=256, AF_LOGICAL=512,'),
 ('AF_COMPOSITED=1024;', 'AF_COMPOSITED=1024, AF_CLIP_PNG=2048;'),
 ('static unsafe void SupplyPng(SKData png){', 'static unsafe IntPtr SupplyPng(SKData png,bool retain){'),
 ('''            Notify(Done+6);
        }finally{CloseHandle(section);}''','''            if(Notify(Done+6)!=1||!retain)return IntPtr.Zero;
            var result=section;section=IntPtr.Zero;
            return result;
        }finally{if(section!=IntPtr.Zero)CloseHandle(section);}'''),
 ('FileStream streamed=null){','FileStream streamed=null,bool raw=false,IntPtr reuse=default){'),
 ('        int pixels=w*h*4;', '''        if(raw)w=h=0;
        int pixels=w*h*4;'''),
 ('        IntPtr mapping=CreateFileMappingW(','''        // Oversized PNGs only need the existing "copied" notification.
        bool omit=raw&&length>64L*1024*1024;
        IntPtr mapping=omit?IntPtr.Zero:reuse!=IntPtr.Zero?reuse:CreateFileMappingW('''),
 ('if(mapping==IntPtr.Zero)throw','if(!omit&&mapping==IntPtr.Zero)throw'),
 ('''            view=MapViewOfFile(mapping,2,0,0,(UIntPtr)size);
            if(view==IntPtr.Zero)throw new IOException(NativeExport.SizeLimit);
            NativeExport.Thumbnail(image,view,w,h);
            if(streamed!=null)streamed.ReadExactly(new Span<byte>((byte*)view+pixels,(int)length));
            else CopyPixels(IntPtr.Add(view,pixels),png.Data,(UIntPtr)length);''','''            if(!omit&&reuse==IntPtr.Zero){
                view=MapViewOfFile(mapping,2,0,0,(UIntPtr)size);
                if(view==IntPtr.Zero)throw new IOException(NativeExport.SizeLimit);
                if(!raw)NativeExport.Thumbnail(image,view,w,h);
                if(streamed!=null)streamed.ReadExactly(new Span<byte>((byte*)view+pixels,(int)length));
                else CopyPixels(IntPtr.Add(view,pixels),png.Data,(UIntPtr)length);
            }'''),
 ('            CloseHandle(mapping);','            if(reuse==IntPtr.Zero&&mapping!=IntPtr.Zero)CloseHandle(mapping);'))
patch('LiteCapture.cs',
 ('        SKData png=null;', '''        bool raw=preview&&copy&&!save&&!testing&&(flags&(AF_CLIP_PNG|AF_TEXT_ONLY|AF_DRAFT))==AF_CLIP_PNG;
        IntPtr retained=IntPtr.Zero;
        SKData png=null;'''),
 ('ReadInt(12)==0)SupplyPng(png);','ReadInt(12)==0)retained=SupplyPng(png,raw&&png.Size<=64L*1024*1024);'),
 ('try{PublishPreview(image,png);}catch','try{PublishPreview(image,png,raw:raw,reuse:retained);}catch'),
 ('}finally{png?.Dispose();}', '}finally{if(retained!=IntPtr.Zero)CloseHandle(retained);png?.Dispose();}'))
# A 0 x 0 thumbnail is valid only for a private clip. Never pass such a
# payload to the visual card, OCR or drag/drop paths.
patch('ShotDrag.h',
 ('static ShotData *mapShotData(Session *s,HANDLE source){','''static BOOL pvBarePng(const Session *s){
    return (s->afterOptions&(AF_PREVIEW|AF_CLIP_PNG|AF_TEXT_ONLY|AF_DRAFT))==(AF_PREVIEW|AF_CLIP_PNG)&&
        !s->thumbWidth&&!s->thumbHeight;
}
static ShotData *mapShotData(Session *s,HANDLE source){'''),
 ('if(!w||!h||w>960||h>560||n<33||','if(((!w||!h)&&(!pvBarePng(s)||n>64u*1024*1024))||w>960||h>560||n<33||'))
patch('AfterShot.h',('static void prepareCard(Session *s){','static void prepareCard(Session *s){if(!cfg.after.show||(s->afterOptions&AF_CLIP_PNG))return;'))
patch('quick.h',
 ('BOOL forceEdit=entry->id==ANNOTATE_REGION','if(pvNotify&&!testing)pvPrevious=shotRevision(trayWnd);\n    BOOL forceEdit=entry->id==ANNOTATE_REGION'),
 ('(cfg.after.show?AF_PREVIEW:0)','(cfg.after.show?AF_PREVIEW:pvNotify&&!testing&&!cfg.v[SAVE]&&cfg.v[COPY]?(AF_PREVIEW|AF_CLIP_PNG):0)'),
 ('return (s->afterOptions&AF_PREVIEW)&&receivePreview(s);','return pvBarePng(s)||((s->afterOptions&AF_PREVIEW)&&receivePreview(s));'),
 ('if(measured&&!recentTimes.preview)', '''if(pvNotify&&!testing&&!cfg.v[SAVE]&&cfg.v[COPY]){
            DWORD revision=shotRevision(trayWnd);
            if(revision&&revision!=pvPrevious){
                ShotData *data=openShotData(s);
                if(data&&data->size<=64u*1024*1024)
                    pvNotify(PV_CLIP_BYTES,(int)data->size,(int)revision,(LPCWSTR)data->png);
                else pvEmit(PV_COPIED,0,(int)revision,L"");
                if(data)shotRelease(&data->object);
            }
        }
        if(measured&&!recentTimes.preview)'''),
 ('if(!testing)alRecordShot(latestShot);','''if(!testing){
                alRecordShot(latestShot);
                DWORD revision=cfg.v[COPY]&&pvNotify?shotRevision(trayWnd):0;
                pvEmit(PV_SHOT,0,revision==pvPrevious?0:(int)revision,latestShot);
            }'''))
# Keep the picker controls and formatter. Preview measures and paints its M1
# surface after the native fonts and capture palette have been defined.
picker=(src/'picker.h').read_text('utf-8-sig')
patch('picker.h',
 (picker[picker.index('static void updatePicker('):picker.index('static void finishPicker(')],'#include "PreviewPicker.h"\n'),
 ('updatePicker(w);COLORREF c=colorPick.color;', 'COLORREF c=pvPickConfirm(w);'),
 ('colorPick.hwnd=w;updatePicker(w);', 'pvPickStart(w);'),
 ('case WM_PAINT:paintPicker(w);return 0;', '''case WM_PAINT:paintPicker(w);return 0;
    case PV_PICK_READY:pvPickReady(w,a,(COLORREF)b);return 0;
    case WM_TIMER:if(a==PV_PICK_TIMER){updatePicker(w);return 0;}break;
    case WM_DISPLAYCHANGE:case WM_DPICHANGED:
        pvPick.placed=FALSE;return 0;'''),
 ('colorPick.hwnd=NULL;', 'pvChooseInk=FALSE;pvPickStop(w);colorPick.hwnd=NULL;'),
 ('BOOL ok=copyFormattedColor(w,c,cfg.hdr.format);', 'if(pvChooseInk){if(c!=CLR_INVALID)pvEmit(PV_COLOR,(int)c,1,L"");DestroyWindow(w);return;}BOOL ok=copyFormattedColor(w,c,cfg.hdr.format);'),
 ('rememberPickedColor(c);hdrHistoryChanged();','rememberPickedColor(c);pvEmit(PV_COLOR,(int)c,0,value);hdrHistoryChanged();'))
patch('quick.h',('return cfg.v[QUICK]&&!shot.forceEdit;', 'return (cfg.v[QUICK]||pvOnceQuick)&&!shot.forceEdit;'),
      ('#include "AfterShot.h"', '#include "AfterShot.h"\n#include "PreviewPickerPaint.h"'))
# M1 is the sole window for navigation. Workers and the standalone editor
# return before the tray loop. No alternate entry point creates MAINCLASS.
patch('tray.c',
 ('case WM_DESTROYCLIPBOARD:forgetEarlyClip();return 0;', '''case WM_DESTROYCLIPBOARD:forgetEarlyClip();return 0;
      case WM_CLIPBOARDUPDATE:pvUnwatchClip(w,TRUE);return 0;'''),
 ('closeFeedback();stopLatestOcr(w);alPollImage(TRUE);','pvUnwatchClip(w,FALSE);closeFeedback();stopLatestOcr(w);alPollImage(TRUE);'),
 ('    if(cmd==117){showNative(10);return;}', '    if(cmd==116||cmd==117){pvEmit(PV_SHOW,cmd,0,L"");return;}'),
 ('    if(cmd==105||cmd==106||cmd==107){showNative(cmd==105?4:cmd==106?7:0);return;}',
  '    if(cmd>=105&&cmd<=107){pvEmit(PV_SHOW,cmd,0,L"");return;}'),
 ('case REOPEN:pvReopen();','case REOPEN:if((a>=105&&a<=109)||a==116||a==117)pvEmit(PV_SHOW,(int)a,0,L"");else pvReopen();'),
 ('PostMessageW(other,REOPEN,0,0);','PostMessageW(other,REOPEN,!lstrcmpW(args,L"--settings")?106:!lstrcmpW(args,L"--gallery")?108:!lstrcmpW(args,L"--record")?109:!lstrcmpW(args,L"--browser")?116:!lstrcmpW(args,L"--capture")?107:0,0);'))
patch('RecentMenu.h',('if(!mainWnd||saveChanged())showNative(4);','pvEmit(PV_SHOW,105,0,L"");'))
patch('Toast.h',
 ('if(target>=0&&(!mainWnd||saveChanged()))showNative(target);','if(target>=0)pvEmit(PV_SHOW,200+target,0,L"");'),
 ('if(!title||!title[0]||!trayWnd)return;', '''if(!title||!title[0]||!trayWnd)return;
    // Only actionable warnings need a top-level window. The picker
    // already sends PV_COLOR, including the actual selected value.
    if(!warning){
        if(page!=2)pvEmit(PV_STATUS,0,0,title);
        return;
    }'''))
def trim(file,start,end,replacement=""):
    path=src/file
    t=path.read_text("utf-8-sig")
    a=t.index(start)
    b=t.index(end,a) if end else len(t)
    path.write_text(t[:a]+replacement+t[b:],"utf-8-sig")
trim('tray.c','    BOOL probe=!lstrcmpW(args,','    HANDLE mutex=NULL;', '    if(!pvNotify)return 2;\n')
trim('tray.c','    wc.style=CS_DBLCLKS;wc.lpfnWndProc=mainProc;', '        if(!pvIsTest&&!addIcon()', '    setVersionTip();\n    {\n')
trim('tray.c','        if(!lstrcmpW(args,L"--settings"))showNative', '        MSG msg;')
trim('tray.c','            if(mainWnd&&navMessage(&msg))', '            TranslateMessage(&msg);DispatchMessageW(&msg);')
trim('ui.h','static void showNative(int page){',None)
patch('ui.h',('static void showNative(int page);',''))
# Retain the standalone engine fixtures, without compiling the obsolete UI self-tests.
trim('tray.c','static BOOL checkMenu(HMENU m){', '#include "SourceEditor.h"')
patch('quick.h', ('static void previewPixels(int n,const DWORD *pixels,int stride,RECT crop);',''),
                ('                previewPixels(720+testFramePass,pixels,s->width,lb.box);',''))
patch('record.h',
 ('if(!testing)rememberOutput(rec.output);','if(!testing){rememberOutput(rec.output);pvEmit(PV_SHOT,rec.gif?2:1,0,rec.output);}'),
 ('static void recNotify(void){','static void recNotify(void){pvRefresh();'),
 ('if(a==REC_KEY_ESC&&rec.keyEsc&&HIWORD(b)==VK_ESCAPE)recCancel();','if(a==REC_KEY_ESC&&rec.keyEsc&&HIWORD(b)==VK_ESCAPE)pvDiscard();'),
 ('if(a==VK_ESCAPE)recCancel();','if(a==VK_ESCAPE)pvDiscard();'),
 ('else if(down==REC_DISCARD_ACTION)recCancel();','else if(down==REC_DISCARD_ACTION)pvDiscard();'),
 ('static void recCancel(void){recEnd(TRUE);}', '''static void recCancel(void){recEnd(TRUE);}
#ifndef PV_ASK_DISCARD
#define PV_ASK_DISCARD MessageBoxW
#endif
static void pvDiscard(void){
    static const LPCWSTR ask[LANG_COUNT]={
        L"Отменить запись? Записанное видео не сохранится.",
        L"Discard this recording? The video will not be saved.",
        L"Aufnahme verwerfen? Das Video wird nicht gespeichert.",
        L"¿Descartar la grabación? El vídeo no se guardará.",
        L"Abandonner l’enregistrement ? La vidéo ne sera pas sauvegardée.",
        L"要放弃录制吗？录制的视频将不会保存。"};
    static BOOL confirming;
    if(confirming||!rec.panel||rec.state==REC_SAVING)return;
    if(rec.state!=REC_LIVE){recCancel();return;}
    HWND panel=rec.panel;
    confirming=TRUE;
    int answer=PV_ASK_DISCARD(panel,ask[currentLanguage],NAME,MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2|MB_TOPMOST);
    confirming=FALSE;
    if(answer==IDYES&&rec.panel==panel&&rec.state==REC_LIVE)recCancel();
}'''))
# Preserve the read-only editor mapping, with an optional bounded initial tool.
# The original four-argument path is retained for thumbnails and native callers.
patch('OpenMappedShot.h',
 ('static BOOL editMappedShot(LPCWSTR exe,HANDLE input,DWORD offset,DWORD length){',
  'static BOOL editMappedTool(LPCWSTR exe,HANDLE input,DWORD offset,DWORD length,DWORD tool,UINT64 source,UINT64 version){\n    if(tool>2)return FALSE;'),
 ('--edit-shot %llu %lu %lu",exe,','--edit-shot %llu %lu %lu %lu %llu %llu",exe,'),
 ('(UINT64)(UINT_PTR)section,offset,length))','(UINT64)(UINT_PTR)section,offset,length,tool,source,version))'),
 ('free(si.lpAttributeList);CloseHandle(section);return ok;\n}',
  'free(si.lpAttributeList);CloseHandle(section);return ok;\n}\nstatic BOOL editMappedShot(LPCWSTR exe,HANDLE input,DWORD offset,DWORD length){return editMappedTool(exe,input,offset,length,0,0,0);}\n'))
patch('ProjectEditor.h',
 ('static HGLOBAL cardBase;', 'static HGLOBAL cardBase;\nstatic DWORD cardTool;'),
 ('if(swscanf(args,L"--edit-shot %llu %lu %lu",&handle,&offset,&length)!=3||!handle||',
  'cardTool=0;\n    if(swscanf(args,L"--edit-shot %llu %lu %lu %lu",&handle,&offset,&length,&cardTool)<3||cardTool>2||!handle||'),
 ('if(ok)ok=ed.exportFile(path,z.c.pixels,w,h,scale);',
  'if(ok)ok=ed.exportFile(path,z.c.pixels,w,h,scale);\n    if(ok&&cardBase)pvEmit(PV_EDIT_SAVED,0,0,path);'),
 ('static int runProject(LPCWSTR file){',
  """static void startCardTool(HWND w){
    DWORD tool=cardTool;cardTool=0;
    if(tool==1)rulerBegin(w);
    if(tool==2)scanStart(w,SCAN_REDACT);
}
static int runProject(LPCWSTR file){"""),
 ('InvalidateRect(w,NULL,FALSE);UpdateWindow(w);\n            MSG msg;',
  'InvalidateRect(w,NULL,FALSE);UpdateWindow(w);\n            if(cardBase)startCardTool(w);\n            MSG msg;'))
# RCDATA 104 supplies the opt-in after-shot sample without reading the desktop.
product='1.0.0'
patch('tray.rc',('0,9,0,2','1,0,0,0'),('0.9.0',product))
patch('WindowsVersion.cs',('Build = "0.9.0.2"','Build = "1.0.0.0"'),
      ('[assembly: AssemblyFileVersion(WindowsVersion.Build)]','''[assembly: AssemblyFileVersion(WindowsVersion.Product)]
[assembly: AssemblyProduct("ShareY")]
[assembly: AssemblyTitle("ShareY Capture")]'''),
      ('Product = "0.9.0"','Product = "'+product+'"'))
patch("VersionCheck.h",('if(high==9&&low==2)', 'if(high==65536&&low>0&&low<=4){StringCchPrintfW(text,32,L"1.0.0 Preview %u",(unsigned)LOWORD(low));return;}if(high==9&&low==2)'))
exec(compile((here/'variant.py').read_bytes(),'variant.py','exec'))
# Keep the shared serializer and the classic test profile, replace only the
# way Preview saves the generated data. Include all extras from variant.py.
p=src/'settings.h'
s=p.read_text('utf-8-sig')
a=s.index('static BOOL storePrefs(const Settings* s){')
prepare=s.index('   if(FAILED(StringCchPrintfW(tmp',a)
b=s.index('   if(FAILED(StringCchPrintfW(line,ARRAYSIZE(line),L"\\xFEFF[Lite]',a)
c=s.index('   HANDLE f=CreateFileW(tmp,GENERIC_WRITE',b)
fmt='static BOOL pvFormatPrefs(const Settings* s,WCHAR *line,size_t capacity){\n'
fmt+=s[b:c].replace('ARRAYSIZE(line)','capacity')+'   return TRUE;\n}\n'
s=s[:a]+fmt+'#include "PreviewPrefs.h"\n'+s[a:prepare]+'''   if(!pvFormatPrefs(s,line,ARRAYSIZE(line)))return FALSE;
   if(!testing)return pvStorePrefs(line,TRUE);
'''+s[prepare:b]+s[c:]
p.write_text(s,'utf-8-sig')
exec(compile((here/'editor-variant.py').read_bytes(),'editor-variant.py','exec'))
# Build only the Preview variant against the shared M1 font schema. Actual
# annotation text, capture coordinates, symbols and exported pixels are unchanged.
exec(compile((here/'native-metrics.py').read_bytes(),'native-metrics.py','exec'))
for header in ['InterfaceNative.h','PreviewWorkerFonts.h']:
    shutil.copy2(here/header,src/header)
patch('ui.h',
      ('static HFONT appFontPx(int pixels,int weight,LPCWSTR name){',
       'static HFONT pvRawFont(int pixels,int weight,LPCWSTR name){'),
      ('return appFontPx(pixels,FW_NORMAL,appFaces[face]);','return pvRawFont(pixels,FW_NORMAL,appFaces[face]);'),
      ('static HFONT headingFontPx(const Settings *s,int pixels){\n    int face=headingIndex(s);',
       'static HFONT pvHeavy(int face,int pixels){'),
      ('HFONT trial=appFontPx(pixels,FW_SEMIBOLD,requested);','HFONT trial=pvRawFont(pixels,FW_SEMIBOLD,requested);'),
      ('static void makeCrumbFonts(int size){','''static HFONT headingFontPx(const Settings *s,int pixels){
    int face=headingIndex(s);
    pixels=pvFontPixels(&pvStyle,pixels,pvUI_label);
    return pvStyle.values[pvUI_labelWeight]==40000?settingFontPx(pixels,face):pvHeavy(face,pixels);
}
static HFONT appFontPx(int pixels,int weight,LPCWSTR name){
    if(name!=appFaces[cfg.v[FACE_OPT]])return pvRawFont(pixels,weight,name);
    int size=pvFontPixels(&pvStyle,pixels,pvUI_body);
    if(weight==FW_NORMAL&&pvStyle.values[pvUI_bodyWeight]==60000)return pvHeavy(cfg.v[FACE_OPT],size);
    return pvRawFont(size,weight,name);
}
static void makeCrumbFonts(int size){'''))
# The same vetted private face loader is linked into the short-lived .NET
# worker. The stable edition and its user profile are never touched.
import re
shared=['Typeface.cs','InterfaceValues.cs','InterfaceChrome.cs','DesktopText.cs','DesktopButton.cs','DialogChrome.cs','DialogScroll.cs','WorkerDialogs.cs']
for name in shared+['InterfaceSpec.txt','InterfaceDefault.txt']:
    shutil.copy2(here/name,src/name)
# Keep profile IDs, including aliases, in exactly the same order as the shell.
palette=[row for row in (src/'palette.h').read_text('utf-8-sig').splitlines() if 'L"' in row]
rows=[re.findall(r'0x[0-9a-fA-F]{6}',row) for row in palette]
assert 'L"Linear"' in palette[14] and all(len(row)==6 for row in rows)
colors=[colour for row in rows for colour in row]
(src/'WorkerPalette.cs').write_text('namespace ShareYPreview {internal static class WorkerPalette {internal static readonly int[] Colors={'+','.join(colors)+'};}}','utf8')
worker=' '.join('"$PSScriptRoot\\'+n+'"' for n in shared+['WorkerPalette.cs'])
worker+=r' "/resource:$PSScriptRoot\InterfaceSpec.txt,ShareY.Interface" "/resource:$PSScriptRoot\InterfaceDefault.txt,ShareY.InterfaceDefault"'
patch('compile-engine.ps1',(r'@refs "$PSScriptRoot\WindowsVersion.cs"',
      r'/define:PREVIEW_ENGINE @refs '+worker+r' "$PSScriptRoot\WindowsVersion.cs"'))
patch('BrowserSetup.cs',('using var font=new Font("Segoe UI",10);','using var faces=new ShareYPreview.Shell.DialogFonts(true);\n        var font=faces.Text;'),
      ('using var heading=new Font("Segoe UI Semibold",11);','var heading=faces.Title;'),
      ('AutoSize=false,Font=bold?heading:font','AutoSize=false,UseCompatibleTextRendering=bold,Font=bold?heading:font'))
# Replace only the presentation of these two prompts. PDF lifetime, capture
# limits, tray cancellation and foreground handoff stay in the worker.
patch('RenderSource.cs',('PdfSource.Pick(ru)','PdfSource.Pick(Pref("Language","ru"))'))
patch('PdfSource.cs',('PdfSource Pick(bool ru=true)','PdfSource Pick(string language)'),
      ('Title=ru?"ShareY — Выберите документ":"ShareY — Select a document"',
       'Title=ShareYPreview.Shell.WorkerDialog.DocumentTitle(language)'))
trim('PdfSource.cs','                using var dialog=new Form {','            }\n            return input;',
'''                using var dialog=ShareYPreview.Shell.WorkerDialog.Pdf(language,pages,Screen.FromPoint(Control.MousePosition).WorkingArea);
                if(dialog.ShowDialog()!=DialogResult.OK){input.Dispose();return null;}
                if(dialog.PageNumber!=1)input.SelectPage(dialog.PageNumber);
''')
trim('CaptureSeries.cs','        using var dialog=new Form{Text=$"ShareY','        using var timer=new System.Windows.Forms.Timer',
'''        using var dialog=ShareYPreview.Shell.WorkerDialog.Series(Pref("Language","ru"),scrolling,
            next,hint,parts.Count,parts.Width,parts.Height,parts.Percent,Screen.FromRectangle(SessionArea()).WorkingArea);
''')
patch('MovieTools.cs',('using var dialog=new Form{',
      'using var faces=new ShareYPreview.Shell.DialogFonts();\n        using var dialog=new Form{Font=faces.Text,'))
for name,call,target in [('BrowserSetup.cs','win.ShowDialog();','win'),('MovieTools.cs','Application.Run(dialog);','dialog')]:
    patch(name,('new Button{','new ShareYPreview.Shell.DesktopButton(faces.Colors){'),(call,'faces.Apply('+target+');'+call))
patch('MovieTools.cs',('AutoEllipsis=true,Text=recover','UseMnemonic=false,Text=recover'))
exec(compile((here/'native-panels.py').read_bytes(),'native-panels.py','exec'))
exec(compile((here/'tray-variant.py').read_bytes(),'tray-variant.py','exec'))
patch('ViewerDraw.h',('HFONT body=nullptr,strong=nullptr','PreviewWorkerFonts workerFaces{true};\n    HFONT body=nullptr,strong=nullptr'),
      ('auto face=*request.face?request.face:L"Segoe UI";\n        body=font(14,FW_NORMAL,face);strong=font(14,FW_SEMIBOLD,face);\n        small=font(13,FW_NORMAL,face);',
       'body=workerFaces.make(px(14));strong=workerFaces.make(px(14),true);\n        small=workerFaces.make(px(13),false,pvUI_caption);'))
for f in ['PreviewDecl.h','PreviewCore.h','PreviewPicker.h','PreviewPan.h','Native.c','PreviewImage.c','PreviewBlur.h','PreviewCatalog.h','PreviewMedia.c','Preview.manifest']:
    if (here/f).is_file():shutil.copy2(here/f,src/f)
# Include the shell's manifest only in the executable, never in the DLL.
(src/'preview.rc').write_text((src/'tray.rc').read_text('utf-8-sig')+'\n1 24 "Preview.manifest"\n','utf8')
version=(src/'tray.rc').read_text('utf-8-sig').split('1 VERSIONINFO',1)[1]
(src/'core.rc').write_text('1 VERSIONINFO'+version.replace('FILETYPE 0x1L','FILETYPE 0x2L')
    .replace('"InternalName", "ShareY','"InternalName", "ShareY.Core')
    .replace('"FileDescription", "ShareY','"FileDescription", "ShareY Core')
    .replace('ShareY.exe','ShareY.Core.dll'),'utf8')
print('Staged',out)

builder=src/'build.ps1'
code=builder.read_text('utf-8-sig')
builder.write_text(code[:code.index(' clang -std=c17')]+'} finally {Pop-Location}\n','utf-8-sig')
prepare_pdf_capture(src,patch,trim)
# Build every first-party translation unit (including the QR decoder)
# with the same CFG and stack checks, also when a fixture rebuilds a worker.
for name in ('build.ps1','build-gallery.ps1'):
    script=src/name
    code=script.read_text('utf-8-sig')
    def protect(line):
        if not line.lstrip().startswith(('clang ','clang++ ')):return line
        flags=' -mguard=cf'
        if ' -ffunction-sections' not in line:flags+=' -ffunction-sections'
        if ' -fdata-sections' not in line:flags+=' -fdata-sections'
        if ' -c ' not in line and '-Wl,--gc-sections' not in line:flags+=" '-Wl,--gc-sections'"
        if ' -fstack-protector-strong' not in line:flags+=' -fstack-protector-strong'
        return line.replace(' -O2 ', ' -O2'+flags+' ',1)
    script.write_text('\n'.join(map(protect,code.splitlines()))+'\n','utf-8-sig')
patch('compile-engine.ps1',('/optimize+','/optimize+ /deterministic+ /highentropyva+'))
prepare_window_capture(src,patch)
if args.compact:
    from framework_worker import stage
    stage(src,args.packages)
if not args.test:
    # Ship only live capture routes. Classic and QA still compile their probes.
    patch('compile-engine.ps1',
          ('/define:PREVIEW_ENGINE','/define:PREVIEW_ENGINE,PREVIEW_SHIPPING'),
          (r' "$PSScriptRoot\tests\CaptureChecks.cs"',''))
    patch('build-gallery.ps1',('clang++ -DSHAREY_SCAN','clang++ -DPREVIEW_SHIPPING -DSHAREY_SCAN'))
    # Browser setup in Preview always uses the settings page and explicit consent.
    trim('BrowserSetup.cs','    public static int Run(bool ru) {',None,'}\n')
    trim('tray.c','    if(!lstrcmpW(args,L"--render-tab")','    if(!pvNotify)return 2;',
         '''    if(!lstrcmpW(args,L"--render-tab")||!lstrcmpW(args,L"--render-page")){
        renderSource=!lstrcmpW(args,L"--render-page")?2:1;
        if(!paths()||!loadIcons())return 2;
        readPack();
        return runSourceEditor(0);
    }
    if(!lstrcmpW(args,L"--pdf"))return paths()&&openSource(FALSE)?0:2;
''')
