# Versioned hooks applied only to the isolated, staged sources.
for h in here.glob("Preview*.h"):
    shutil.copy2(h,src/h.name)
# Additional worker operations reuse the existing DPAPI store and delivery queue.
# 6 persists settings without enabling delivery. 7 enables the saved recipient.
patch("UploadUI.cs",
    ('if(action==1){','''if(action==1){
                int* counts=(int*)((byte*)p+15000);
                if(Directory.Exists(Jobs))foreach(string job in Directory.EnumerateFiles(Jobs)){
                    string ext=Path.GetExtension(job);
                    if(ext!=".job"&&ext!=".sending"&&ext!=".failed")continue;
                    try{using var item=Open(job,2);
                        if(item.ReadString()!=old.Id)counts[2]++;
                        else if(ext==".failed")counts[1]++;
                        else counts[0]++;
                    }catch{counts[2]++;}
                }'''),
    ('if(action!=2&&action!=3)return 9;', '''if(action==7){
                if(p[1]<1||p[1]>2||old.Address.Length==0||new string(address)!=old.Address||p[2]!=old.Kind||new string(user)!=old.User)return 9;
                old.Mode=(byte)p[1];Save(old);return 0;
            }
            if(action!=2&&action!=3&&action!=6)return 9;'''),
    ('if(action==2)Save(d);else TestDestination(d);','if(action==6){d.Mode=0;Save(d);}else if(action==2)Save(d);else TestDestination(d);'))
patch("quick.h",("guideUses<2","guideUses<1"))
# The clipboard-only workflow never creates a file merely because cloud storage was set.
# Suppress scheduled cleanups in tests; the dry-run path is still tested.
patch("CaptureLedger.h",("if(!testing&&alCleanupEnabled())","if(!testing&&!pvIsTest&&alCleanupEnabled())"),
      ("if(testing||!alCleanupEnabled())","if(testing||pvIsTest||!alCleanupEnabled())"))


# Reuse the original private worker protocol with pipes opened by the .NET shell.
patch("GalleryWorker.cpp",("static int dispatch(int argc,WCHAR **argv){",'''static int dispatch(int argc,WCHAR **argv){
    if(argc==3&&!wcscmp(argv[1],L"--preview-jobs")){
        HANDLE in=GetStdHandle(STD_INPUT_HANDLE),out=GetStdHandle(STD_OUTPUT_HANDLE);
        if(GetFileType(in)!=FILE_TYPE_PIPE||GetFileType(out)!=FILE_TYPE_PIPE)return 1;
        return run(in,out,argv[2]);
    }'''))
if "--test" in sys.argv:
    patch("LiteCapture.cs",('if(args.Length==1&&args[0]=="--deliver")',
          'if(args.Length==1&&args[0]=="--preview-queue-fixture")return Upload.PreviewFixture();\n        if(args.Length==1&&args[0]=="--deliver")'))
    patch("Upload.cs",("    public static string Pending",r'''    public static int PreviewFixture(){
        var d=Load();
        if(d.Kind!=0||d.Mode!=1||!Path.GetFullPath(d.Address).StartsWith(Home+@"\QA-out-",StringComparison.OrdinalIgnoreCase))return 3;
        string id=Plan(out bool temp);
        if(!temp||id!=d.Id)return 4;
        string path=Path.Combine(Pending,Guid.NewGuid().ToString("N")+".png");
        using(var sample=new System.Drawing.Bitmap(20,12))sample.Save(path,System.Drawing.Imaging.ImageFormat.Png);
        AfterSave(path,id,temp,"Queue-Test.png");
        return 0;
    }
    public static string Pending'''))


# Preserve the three classic capture slots. Older slots without field masks
# restore their old full set, new ones only touch the selected groups.
patch("settings.h",
    ("BOOL custom;WCHAR name[25];} CapturePreset;", """BOOL custom;WCHAR name[25];int fields;} CapturePreset;
static int pvPresetField(int key){
    switch(key){
        case QUICK:return 1;
        case SAVE:case COPY:return 2;
        case FMT:case QUALITY:case COMPRESSION:case THRESHOLD:return 4;
        case CURSOR:return 8;
        case SHADOW:return 16;
        case HDR:return 32;
        case DETECT:case MAGNIFIER:case FRAME_RATIO:return 64;
        case EXPORT_SCALE:case EXPORT_FILTER:case SCALE_ALL:return 128;
        case CAPTURE_SOUND:case KEEP_WARM:case WARM_SECONDS:return 256;
        default:return 0;
    }
}"""),
    ("p->custom=TRUE;", "p->custom=TRUE;p->fields=511;"),
    ("next.v[k]=v;","if(!p->custom||!p->fields||(p->fields&pvPresetField(k)))next.v[k]=v;"),
    ("cleanProfileName(cfg.preset[j].name);", """cleanProfileName(cfg.preset[j].name);
       StringCchPrintfW(key,32,L"PresetMask%d",j+1);
       int fields=(int)GetPrivateProfileIntW(L"Lite",key,511,ini);
       if(cfg.preset[j].custom)cfg.preset[j].fields=fields>0&&fields<=511?fields:511;"""),
    ('WCHAR v[24];StringCchPrintfW(v,24,L"Preset%d=",j+1);',r'''WCHAR mask[40];StringCchPrintfW(mask,40,L"PresetMask%d=%d\r\n",j+1,s->preset[j].fields?s->preset[j].fields:511);
      if(FAILED(StringCchCatW(line,ARRAYSIZE(line),mask)))return FALSE;
      WCHAR v[24];StringCchPrintfW(v,24,L"Preset%d=",j+1);'''))


# A temporary bypass affects only hit-testing for automatic window selection.
# Leave all shortcuts in the annotation editor and text input untouched.
patch("FrameAssist.h",
    ("BOOL ready,deferred;", "BOOL ready,deferred,suspendSnap;"),
    ("||!nativeFrame()||!cfg.v[DETECT])return FALSE;","||!nativeFrame()||!cfg.v[DETECT]||assist.suspendSnap||GetKeyState(VK_MENU)<0)return FALSE;"),
    ("&&nativeFrame()&&cfg.v[DETECT];","&&nativeFrame()&&cfg.v[DETECT]&&!assist.suspendSnap&&GetKeyState(VK_MENU)>=0;"))
patch("quick.h",("if(measuring){rulerKey(w,m,a,b);return 0;}", """if(measuring){rulerKey(w,m,a,b);return 0;}
        if(m!=WM_CHAR&&a==VK_MENU&&inStudio()&&!inProject()&&!ed.text&&nativeFrame()){
            assist.suspendSnap=(m==WM_KEYDOWN||m==WM_SYSKEYDOWN);
            if(ed.mouseKnown&&!ed.action&&studioTool()==1&&!shot.down&&viewScale()==1){
                BOOL valid=!barHit(ed.mouse)&&!markBarHit(ed.mouse)&&!lb.press;
                assistMove(w,ed.mouse,valid,valid&&!ed.n);
            }
        }"""))
# Route per-browser setup to the same ownership check used in the classic
# connection dialog. Only a native confirmation can modify the current user key.
patch("LiteCapture.cs",('if(args.Length==1&&args[0]=="--deliver")',
      'if(args.Length==3&&args[0]=="--preview-browser")return BrowserSetup.Preview(args);\n        if(args.Length==1&&args[0]=="--deliver")'))
patch("BrowserSetup.cs",("    public static int Run(bool ru) {",r'''    public static int Preview(string[] args) {
        if(!Console.IsOutputRedirected)return 1;
        if(args[1]=="all"&&args[2]=="info"){
            var states=new string[Browsers.Length];
            for(int n=0;n<states.Length;n++){
                try{states[n]=Inspect(n,out _).ToString();}
                catch{states[n]="Error";}
            }
            Console.WriteLine(string.Join("|",states));return 0;
        }
        if(!int.TryParse(args[1],out int i)||(uint)i>=Browsers.Length)return 1;
        try {
            Status status=Inspect(i,out string owner);
            string action=args[2];
            if(action!="info"){
                bool remove=action=="disconnect";
                if(!(remove&&status==Status.Current||action=="connect"&&status==Status.Empty||
                     action=="switch"&&status==Status.Moved))return 2;
                int lang=GetPrivateProfileInt("Lite","LanguageId",0,Path.Combine(Root,"settings.ini"));
                string[] tags={"ru","en","de","es","fr","zh-CN"};
                Application.EnableVisualStyles();
                using var dialog=ShareYPreview.Shell.WorkerDialog.Connection(
                    tags[(uint)lang<tags.Length?lang:1],Browsers[i],status==Status.Moved?owner:null,
                    Host,remove,Screen.FromPoint(Control.MousePosition).WorkingArea);
                if(dialog.ShowDialog()==DialogResult.OK)
                    Apply(i,status,owner);
                status=Inspect(i,out _);
            }
            Console.WriteLine(status.ToString());return 0;
        }catch{return 3;}
    }

    public static int Run(bool ru) {'''))


patch('AfterPrefs.h',('width<=480&&width%20==0','width<=480'))
patch("AfterShot.h",
 ('BOOL pinned,over,busy;', 'BOOL pinned,over,busy,focused,waiting;'),
 ('if(c->pinned||c->over||c->busy||c->down||c->moving||!c->data->size)return;',
  'if(c->pinned||c->over||c->focused||c->waiting||c->busy||c->down||c->moving||!c->data->size)return;'),
 ('BOOL compact=cfg.after.compact&&!c->over','BOOL compact=cfg.after.compact&&!c->focused&&!c->over'),
 ('case WM_MOUSEACTIVATE:return MA_NOACTIVATE;', '''case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_SETFOCUS:case WM_KILLFOCUS:
        c->focused=msg==WM_SETFOCUS;
        c->hot=c->focused?CARD_COPY:0;cardSchedule(c);InvalidateRect(w,NULL,FALSE);return 0;
    case WM_KEYDOWN:
        if(a==VK_ESCAPE){if(!c->busy)DestroyWindow(w);return 0;}
        if(a==VK_RETURN||a==VK_SPACE){
            if(!c->busy&&c->hot>=CARD_COPY&&!(b&(1L<<30)))cardAction(c,c->hot);
            return 0;
        }
        if(a==VK_TAB||a==VK_RIGHT||a==VK_LEFT||a==VK_HOME||a==VK_END){
            int step=(a==VK_LEFT||(a==VK_TAB&&GetKeyState(VK_SHIFT)<0))?-1:1;
            int id=c->hot;
            if(a==VK_HOME)id=CARD_MOVE;
            if(a==VK_END)id=CARD_PIN+1;
            do{
                id+=step;if(id<CARD_COPY)id=CARD_CLOSE;else if(id>CARD_CLOSE)id=CARD_COPY;
            }while(IsRectEmpty(&c->box[id]));
            c->hot=id;InvalidateRect(w,NULL,FALSE);return 0;
        }
        break;'''),
 ('if(a==CARD_CLICK){KillTimer(w,CARD_CLICK);if(!c->busy)cardAction(c,CARD_EDIT);return 0;}',
  '''if(a==CARD_CLICK){
            KillTimer(w,CARD_CLICK);BOOL run=c->waiting;c->waiting=FALSE;
            if(run&&!c->busy)cardAction(c,CARD_EDIT);return 0;
        }'''),
 ('KillTimer(w,CARD_CLICK);cardAction(c,commands', 'KillTimer(w,CARD_CLICK);c->waiting=FALSE;cardAction(c,commands'),
 ('if(!cfg.after.doubleClick||!SetTimer(w,CARD_CLICK,GetDoubleClickTime(),NULL))cardAction(c,CARD_EDIT);',
  '''c->waiting=SetTimer(w,CARD_CLICK,GetDoubleClickTime(),NULL)!=0;
            if(c->waiting)cardSchedule(c);else cardAction(c,CARD_EDIT);'''),
 ('case WM_LBUTTONDOWN:\n        if(c->busy)return 0;', '''case WM_LBUTTONDOWN:
        if(c->busy)return 0;
        if(c->waiting){KillTimer(w,CARD_CLICK);c->waiting=FALSE;cardSchedule(c);}'''),
 ('case WM_MOUSELEAVE:c->over=FALSE;c->hot=0;', 'case WM_MOUSELEAVE:c->over=FALSE;c->hot=c->focused?CARD_COPY:0;'),
 ('if(!testing){\n        DWORD rounded=2;', 'if(!testing&&!pvIsTest){\n        DWORD rounded=2;'))


# Pipe-only requests. A clipboard-only shot is never materialized as a temporary
# file. Recognition returns text to the shell, which checks the clipboard version.
patch("GalleryWorker.cpp",("static int dispatch(int argc,WCHAR **argv){",r"""#include "PreviewPixelPipe.h"
static int dispatch(int argc,WCHAR **argv){
    if(argc==3&&!wcscmp(argv[1],L"--preview-scan")){
        HANDLE in=GetStdHandle(STD_INPUT_HANDLE),out=GetStdHandle(STD_OUTPUT_HANDLE);
        if(GetFileType(in)!=FILE_TYPE_PIPE||GetFileType(out)!=FILE_TYPE_PIPE)return 1;
        return previewScan(in,out,argv[2]);
    }
    if(argc==3&&!wcscmp(argv[1],L"--preview-read")){
        HANDLE in=GetStdHandle(STD_INPUT_HANDLE),out=GetStdHandle(STD_OUTPUT_HANDLE);
        if(GetFileType(in)!=FILE_TYPE_PIPE||GetFileType(out)!=FILE_TYPE_PIPE)return 1;
        return previewRead(in,out,argv[2]);
    }
    if(argc==9&&!wcscmp(argv[1],L"--preview-encode")){
        HANDLE in=GetStdHandle(STD_INPUT_HANDLE),out=GetStdHandle(STD_OUTPUT_HANDLE);
        if(GetFileType(in)!=FILE_TYPE_PIPE||GetFileType(out)!=FILE_TYPE_PIPE)return 1;
        return previewEncode(in,out,argv);
    }"""))


# The headless shell uses the same typed interchange and tools.ini transaction
# as the native settings panel, without constructing controls in a hidden page.
patch("SettingsTransfer.h",
      ("if(!commitSettings(w,next)){","if(!(w?commitSettings(w,next):storePrefs(&next))){"),
      ("    BOOL busy=ui.busy;ui.busy=TRUE;", """    if(!w){cfg=next;return TRUE;}
    BOOL busy=ui.busy;ui.busy=TRUE;"""))


patch("navigation.h",("drawRect(d,ui.rail-5,railStart()+span*ui.railScroll/count,3,span*slots/count,ui.dim);",
      "drawRect(d,ui.rail-8,railStart()+5+(span-10)*ui.railScroll/count,3,max(6,(span-10)*slots/count),ui.dim);"))


# A reset in the classic window and in the new quality pane must agree.
# An explicit quality in a profile or a transferred INI always takes precedence.
patch("../shared/Preferences.h",('{L"Quality",100,1,100}', '{L"Quality",92,1,100}'))

if "--test" in sys.argv:
    # Import/export moved into a disclosure. Verify both the closed state
    # and the real WM_COMMAND transition before exercising the historic test.
    patch("tests/workspace.c",("    changePage(12);",'''    changePage(12);
    assert(GetWindowLongW(GetDlgItem(mainWnd,GENERAL_TRANSFER),GWL_STYLE)&WS_VISIBLE);
    assert(!(GetWindowLongW(GetDlgItem(mainWnd,GENERAL_IMPORT),GWL_STYLE)&WS_VISIBLE));
    SendMessageW(mainWnd,WM_COMMAND,MAKEWPARAM(GENERAL_TRANSFER,BN_CLICKED),(LPARAM)GetDlgItem(mainWnd,GENERAL_TRANSFER));
    assert(GetWindowLongW(GetDlgItem(mainWnd,GENERAL_EXPORT),GWL_STYLE)&WS_VISIBLE);'''))

if "--test" in sys.argv:
    patch("tests/PdfChecks.cs",
      ("            doc.Close();",'''            var portrait=doc.BeginPage(90,120);
            portrait.Clear(SKColors.Blue);
            doc.EndPage();
            doc.Close();'''),
      ("        using var pdf=PdfSource.Open(file,1);",'''        using(var second=PdfSource.Open(file,2))
        using(var other=second.Preview(180,240)){
            var pixel=other.GetPixel(90,120);
            if(other.Width!=180||other.Height!=240||pixel.Red>4||pixel.Blue<250)throw new Exception("Wrong page");
        }
        foreach(int page in new[]{0,3}){
            try{using var wrong=PdfSource.Open(file,page);throw new Exception("Invalid page accepted");}
            catch(ArgumentOutOfRangeException){}
        }
        Console.WriteLine("S13-01 first and second pages, invalid page 0 and 3");
        using var pdf=PdfSource.Open(file,1);'''))
    shutil.copy2(here/'TestJpegCopy.cs',src/'tests/TestJpegCopy.cs')
    patch("compile-engine.ps1",(r'"$PSScriptRoot\tests\CaptureChecks.cs"',
          r'"$PSScriptRoot\tests\CaptureChecks.cs" "$PSScriptRoot\tests\TestJpegCopy.cs"'))
    patch("tests/CaptureChecks.cs",('                // Window and monitor captures both use WholePercent.',
          '                CheckJpegCopy(settings,Check);\n                // Window and monitor captures both use WholePercent.'))
    shutil.copy2(here/'EditorChecks.h',src/'tests/EditorChecks.h')
    patch("tests/editor.c",("int wmain(void){",'#include "EditorChecks.h"\nint wmain(void){'),
          ("loupe();viewAndSettings();","loupe();viewAndSettings();previewEditorChecks();"))
    shutil.copy2(here/'RouteTest.c',src/'tests/routes.c')
    patch("tests/capture.c",('#define wWinMain UnusedCaptureEntry','#include "PrivateClipboard.h"\n#define wWinMain UnusedCaptureEntry'))
    # Keep the image writer for synthetic worker/annotation fixtures only.
    fixture_api=(src/'test.h').read_text('utf-8-sig')
    writer=fixture_api[fixture_api.index("static void previewPixels"):fixture_api.index("static void preview(int n)")]
    patch("tray.c",('#include "SourceEditor.h"',writer+'#include "SourceEditor.h"'))
    # Keep the original capture integration test available, but the independent
    # geometry test must never start a worker or access the desktop clipboard.
    fixtures=(src/'tests/capture.c').read_text('utf-8-sig')
    prefix=fixtures[:fixtures.index("    cfg.after.show=cfg.after.clear=cfg.v[COPY]=TRUE;")]
    assert 'beginSession(' not in prefix and 'densityFixture();' in prefix
    (src/'tests/geometry.c').write_text(prefix+'    return 0;\n}\n','utf8')

# The automatic ledger keeps its existing folder and JPEG/PNG restrictions.
# A confirmed, manual gallery operation supplies the indexed root instead.
# Both use the same shell sink, which vetoes a permanent delete or replacement.
patch("CaptureLedger.h",
 ('static BOOL alIdentify(LPCWSTR path,AlRecord *r){','static BOOL alIdentifyAt(LPCWSTR path,AlRecord *r,LPCWSTR manualRoot){'),
 ('if(_wcsicmp(ext,L".png")&&_wcsicmp(ext,L".jpg")&&_wcsicmp(ext,L".jpeg"))return FALSE;', 'if(!manualRoot&&_wcsicmp(ext,L".png")&&_wcsicmp(ext,L".jpg")&&_wcsicmp(ext,L".jpeg"))return FALSE;'),
 ('if(!alSafeDir(cfg.folder)||!alSafeFile(path)', 'LPCWSTR source=manualRoot?manualRoot:cfg.folder;\n    if(!alSafeDir(source)||!alSafeFile(path)'),
 ('StringCchCopyW(root,MAX_PATH,cfg.folder)', 'StringCchCopyW(root,MAX_PATH,source)'),
 ('static BOOL alUnchanged(const AlRecord *record){', '''static BOOL alIdentify(LPCWSTR path,AlRecord *r){return alIdentifyAt(path,r,NULL);}
static BOOL alUnchangedAt(const AlRecord *record,LPCWSTR root){'''),
 ('if(!alIdentify(record->path,&current))', 'if(!alIdentifyAt(record->path,&current,root))'),
 ('static BOOL alEligible(', 'static BOOL alUnchanged(const AlRecord *r){return alUnchangedAt(r,NULL);}\nstatic BOOL alEligible('),
 ('BOOL recycled,manual; } AlGuard;', 'BOOL recycled,manual; LPCWSTR root; } AlGuard;'),
 ('g->manual?alUnchanged(g->record)', 'g->manual?alUnchangedAt(g->record,g->root)'),
 ('static BOOL alTrashChecked(const AlRecord *r,ULONGLONG now,BOOL manual){', 'static BOOL alTrashAt(const AlRecord *r,ULONGLONG now,BOOL manual,LPCWSTR root){'),
 ('AlGuard guard={{&methods},r,now,FALSE,manual};', 'AlGuard guard={{&methods},r,now,FALSE,manual,root};'),
 ('manual?alUnchanged(r):alEligible(r,now)', 'manual?alUnchangedAt(r,root):alEligible(r,now)'),
 ('static BOOL alTrash(const AlRecord *r,', 'static BOOL alTrashChecked(const AlRecord *r,ULONGLONG now,BOOL manual){return alTrashAt(r,now,manual,NULL);}\nstatic BOOL alTrash(const AlRecord *r,'))


# A typed bitrate belongs to the manual preset. A suggested preset can
# temporarily replace it without discarding the last manual choice.
patch("../shared/Recording.h",("int value[VID_COUNT],custom[2][3];","int value[VID_COUNT],custom[2][3],customBitrate;"))
patch("VideoPrefs.h",
    ("p->value[k]=given[k]?value:videoMeta[k].def;",'''p->value[k]=given[k]?value:videoMeta[k].def;
    }
    int manualRate=file?(int)GetPrivateProfileIntW(L"Lite",L"CustomBitrate",0,file):0;
    p->customBitrate=videoAllowed(VID_BITRATE,manualRate)?manualRate:0;
    if(p->value[VID_BITRATE]){
        p->value[VID_MP4_PRESET]=VID_CUSTOM;
        p->customBitrate=p->value[VID_BITRATE];'''),
    ("static BOOL videoStore(const VideoPrefs *p,WCHAR *line,size_t cap){",r'''static BOOL videoStore(const VideoPrefs *p,WCHAR *line,size_t cap){
    WCHAR rate[48];
    if(FAILED(StringCchPrintfW(rate,ARRAYSIZE(rate),L"CustomBitrate=%d\r\n",p->customBitrate))||
       FAILED(StringCchCatW(line,cap,rate)))return FALSE;'''))
patch("../shared/SettingsINI.h",
    ("case FMT:case QUALITY:case THRESHOLD:case CAPTURE_SOUND:", "case FMT:case QUALITY:case COMPRESSION:case THRESHOLD:case CAPTURE_SOUND:"),
    ("case SY_INI_WIDTH:return v>=280&&v<=480&&v%20==0;", "case SY_INI_WIDTH:return v>=280&&v<=480;"))
# Exercise the same cold and warm worker lifetimes in the synthetic fixture.
patch("CaptureSession.cs",('if(!testing&&!Flag("KeepWarm"))break;', 'if(!Flag("KeepWarm"))break;'))

# Keep the shell's read-only handle alive while OCR opens the same image.
patch("GalleryWorker.cpp",
    ('#include "SecretBoxes.h"', '#include "SecretBoxes.h"\nstatic bool previewSharedRead=false;'),
    ('    else check(CreateRandomAccessStreamOnFile(request.path,GENERIC_READ,iidRandomStream,', '''    else if(previewSharedRead){
        ComPtr<IStream> shared;
        check(SHCreateStreamOnFileEx(request.path,STGM_READ|STGM_SHARE_DENY_WRITE,
                                     FILE_ATTRIBUTE_NORMAL,FALSE,nullptr,&shared));
        check(CreateRandomAccessStreamOverStream(shared.Get(),BSOS_DEFAULT,iidRandomStream,
                                                reinterpret_cast<void**>(input.GetAddressOf())));
    }
    else check(CreateRandomAccessStreamOnFile(request.path,GENERIC_READ,iidRandomStream,'''),
    ('        return run(in,out,argv[2]);', '        previewSharedRead=true;\n        return run(in,out,argv[2]);'))
# QR results stay in the native dialog until the user explicitly asks to copy.
patch("ScanWords.h",
      ('SW_LINK_FAIL, SW_SELECT', 'SW_LINK_FAIL, SW_SELECT, SW_PREVIEW'),
      ('L"选择扫描区域"}', '''L"选择扫描区域"},
        {L"Проверьте содержимое QR-кода", L"Review the QR code", L"QR-Code prüfen", L"Revisa el código QR", L"Vérifiez le QR code", L"请检查二维码内容"}'''))
patch("EditorScan.h",
      ('''        else if(GetClipboardSequenceNumber()!=scan.sequence)scan.message=scanWord(SW_CHANGED);
        else scan.message=scanWord(copyNativeTextAt(w,reply->codes[0].text,TRUE,scan.sequence)?SW_QR_DONE:SW_CLIP);''',
       '        else scan.message=scanWord(SW_PREVIEW);'))

# Space keeps capture and OCR semantics on the frame, enters text normally,
# and temporarily grabs the camera in a document or zoomed review.
patch('MarkScene.h',('int zoom,wheel;POINT pan,mouse;', 'BOOL dragView,stopView;POINT grabView,savedView;int zoom,wheel;POINT pan,mouse;'))
patch('EditorBar.h',
    ('static BOOL spaceReadsArea(void){','''static BOOL pvCanvasStage(void){return inProject()||(shot.review&&viewScale()>1);}
static LPCWSTR pvPanLabel(void){
    static const LPCWSTR words[LANG_COUNT]={L"Перетащить холст",L"Pan canvas",L"Leinwand verschieben",L"Mover lienzo",L"Déplacer le canevas",L"拖动画布"};
    return words[currentLanguage];
}
static BOOL spaceReadsArea(void){'''),
    ('return canReadArea()&&shot.review&&editorUnobstructed()', 'return !pvCanvasStage()&&canReadArea()&&shot.review&&editorUnobstructed()'),
    ('if(inProject())return editorBarWord(EH_PROJECT_KEYS);','''if(pvCanvasStage()&&!ed.text){
        static const LPCWSTR hint[LANG_COUNT]={L"Пробел + мышь — сдвиг холста · F1",L"Space + drag to pan · F1",L"Leertaste + ziehen · F1",L"Espacio + arrastrar · F1",L"Espace + glisser · F1",L"空格 + 拖动画布 · F1"};
        return hint[currentLanguage];
    }
    if(inProject())return editorBarWord(EH_PROJECT_KEYS);'''))
patch('EditorHelp.h',
    ('if(rulerAllowed())rows[n++]=', 'if(pvCanvasStage())rows[n++]=(EditorShortcut){L"Space",pvPanLabel()};\n    if(rulerAllowed())rows[n++]='),
    ('if(canReadArea())rows[n++]=', 'if(!pvCanvasStage()&&canReadArea())rows[n++]='))
patch('quick.h',
    ('static LRESULT earlyMessage(HWND w,UINT m,WPARAM a,LPARAM b){', '#include "PreviewPan.h"\nstatic LRESULT earlyMessage(HWND w,UINT m,WPARAM a,LPARAM b){'),
    ('if(scan.kind&&scanMessage(w,m,a,b))', '''if(m==WM_CANCELMODE||m==WM_KILLFOCUS||m==WM_DISPLAYCHANGE||
       (m==WM_CAPTURECHANGED&&GetCapture()!=w))ed.dragView=ed.stopView=FALSE;
    if(ed.dragView){
        if(m==WM_SETCURSOR){SetCursor(LoadCursorW(NULL,IDC_SIZEALL));return TRUE;}
        if(m==WM_RBUTTONDOWN||(m==WM_KEYDOWN&&a==VK_ESCAPE)){pvPanUndo(w);return 0;}
        if(m==WM_MOUSEWHEEL||m==WM_CHAR||m==WM_KEYDOWN||m==WM_KEYUP)return 0;
    }
    if(scan.kind&&scanMessage(w,m,a,b))'''),
    ('if(inStudio()&&editorBarKey(w,m,a,b))return 0;', '''if(inStudio()&&editorBarKey(w,m,a,b))return 0;
        if(a==VK_SPACE&&pvCanPan()&&(m==WM_KEYDOWN||m==WM_KEYUP)&&GetKeyState(VK_CONTROL)>=0){
            SendMessageW(w,WM_SETCURSOR,(WPARAM)w,MAKELPARAM(HTCLIENT,WM_MOUSEMOVE));return 0;
        }'''),
    ('if(inStudio()&&ed.pick.count){', 'if(pvPanKey()){SetCursor(LoadCursorW(NULL,IDC_HAND));return TRUE;}\n        if(inStudio()&&ed.pick.count){'),
    ('if(rulerMouse(w,m,local)||editorBarMouse(w,m,local))', 'if(pvPanInput(w,m,local)||rulerMouse(w,m,local)||editorBarMouse(w,m,local))'))


if "--test" in sys.argv:
    # The old single-QR fixture expected an implicit copy. Exercise the native
    # explicit commands with the private clipboard and a changed sequence.
    scan_case=(src/'tests/editor-scan.h').read_text('utf-8-sig')
    begin=scan_case.index("    board.replaceBeforeLock=TRUE;scanStart(w,SCAN_QR);")
    end=scan_case.index("    fixture.afterOptions=0;",begin)
    patch("tests/editor-scan.h",
       (scan_case[begin:end],'''    DWORD sequence=board.sequence;
    board.busy=TRUE;scanStart(w,SCAN_QR);finishScan(w,TRUE);
    CHECK(scan.count==1&&scan.message==scanWord(SW_PREVIEW)&&board.sequence==sequence);
    testing=FALSE;scanAction(w,SCN_COPY);testing=TRUE;
    CHECK(scan.message==scanWord(SW_CLIP)&&board.sequence==sequence);
    board.busy=FALSE;verifyBoard(w,example);scanDismiss(w,FALSE);
    scanStart(w,SCAN_QR);board.sequence++;finishScan(w,TRUE);
    CHECK(scan.message==scanWord(SW_PREVIEW)&&board.sequence==sequence+1);scanDismiss(w,FALSE);
    scanStart(w,SCAN_QR);finishScan(w,TRUE);
    CHECK(scan.message==scanWord(SW_PREVIEW)&&!scan.link&&scan.count==1&&board.sequence==sequence+1);
    testing=FALSE;scanAction(w,SCN_COPY);testing=TRUE;
    CHECK(scan.message==scanWord(SW_QR_DONE)&&board.sequence>sequence+1);
    verifyBoard(w,example);scanDismiss(w,FALSE);
    puts("S32-03 single QR preview leaves clipboard untouched, busy and changed clipboard, explicit copy OK");
'''),
       ('modifiers=MOD_CONTROL|MOD_SHIFT;\n    CHECK(editorBarKey(w,WM_KEYDOWN,\'B\',0));',
        '''cardTool=1;startCardTool(w);CHECK(measuring&&!cardTool);rulerEnd(w);
    cardTool=2;startCardTool(w);CHECK(scan.kind==SCAN_REDACT&&!cardTool);scanDismiss(w,FALSE);
    startCardTool(w);CHECK(!scan.kind&&!measuring);
    puts("Mapped editor opens ruler and redaction on the current project, once only");
    modifiers=MOD_CONTROL|MOD_SHIFT;
    CHECK(editorBarKey(w,WM_KEYDOWN,'B',0));'''))
    patch("tests/projects.c",
      ('#define wWinMain UnusedProjectEntry','#include "PrivateClipboard.h"\n#define wWinMain UnusedProjectEntry'),
      ('static Session session;', '''static Session session;
static int linkCount;
static void WINAPI savedCopy(int type,int a,int b,LPCWSTR file){
    CHECK(type==PV_EDIT_SAVED&&!a&&!b&&file&&!wcscmp(file,L"linked.png"));
    linkCount++;
}'''),
      ('nativeProject();compatibleMasks(args[1]);stopEarly();', '''nativeProject();compatibleMasks(args[1]);
    pvNotify=savedCopy;
    CHECK(exportDocument(L"unlinked.png")&&!linkCount);
    cardBase=GlobalAlloc(GMEM_MOVEABLE,16);CHECK(cardBase);
    CHECK(writeDocument(L"linked.sharey")&&!linkCount);
    CHECK(exportDocument(L"linked.png")&&linkCount==1);
    GlobalFree(cardBase);cardBase=NULL;pvNotify=NULL;
    puts("S18-09 mapped PNG export emits exactly one link event, project save emits none");
    stopEarly();'''))
