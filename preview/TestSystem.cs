#if PREVIEW_TEST
using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private static void TestIniTargets(string qa,Action<bool,string> check){
        string root=Path.Combine(qa,"ini-"+Guid.NewGuid().ToString("N").Substring(0,12));
        string data=Path.Combine(root,"Other","Data"),themes=Path.Combine(data,"Themes");
        string installed=Path.Combine(root,"AppData","ShareY");
        string marker=Path.Combine(root,"Other","ShareY.Core.dll");
        string active=Path.Combine(data,"SETTINGS.INI"),personal=Path.Combine(themes,"settings.ini");
        string output=Path.Combine(root,"settings.ini"),profile=Path.Combine(root,"backup.ini");
        const string common="[Lite]\r\nQuality=91\r\n",theme="[ShareY.Appearance.v2]\r\nTheme=14\r\n";
        Directory.CreateDirectory(themes);
        try{
            LocalAsset.WriteText(active,common,false,false);
            LocalAsset.WriteText(active,theme,true,true);
            check(File.ReadAllText(active)==theme,"an unrelated Data folder is allowed");
            File.Delete(active);
            File.WriteAllText(marker,"fake marker for a portable copy");
            check(LocalAsset.ProfileLocation(Path.Combine(installed,"Settings.ini"),installed)&&
                LocalAsset.ProfileLocation(active,installed)&&!LocalAsset.ProfileLocation(personal,installed)&&
                !LocalAsset.ProfileLocation(output,installed),"identify installed and portable profile locations");
            void Protected(string file,bool appearance){
                byte[] saved=File.Exists(file)?File.ReadAllBytes(file):null;
                bool refused=false;
                try{LocalAsset.WriteText(file,appearance?theme:common,true,appearance);}
                catch(ApplicationException){refused=true;}
                check(refused&&(saved==null?!File.Exists(file):File.ReadAllBytes(file).SequenceEqual(saved)),
                    "protect settings during "+(appearance?"theme":"general")+" export");
            }
            Protected(active,true);Protected(active,false);
            File.WriteAllText(active,"",Encoding.UTF8);
            Protected(active,true);Protected(active,false);
            foreach(var encoding in new Encoding[]{new UTF8Encoding(false),Encoding.UTF8,Encoding.Unicode,Encoding.BigEndianUnicode,
                new UnicodeEncoding(false,false),new UnicodeEncoding(true,false)}){
                File.WriteAllText(profile,common,encoding);
                check(LocalAsset.CheckIniExport(profile,false),"ordinary existing INI can be selected");
                File.WriteAllText(profile,"; old profile\r\n[lItE]\r\nQuality=92\r\nFolder = C:\\QA\r\n",encoding);
                Protected(profile,true);Protected(profile,false);
            }
            LocalAsset.WriteText(personal,theme,false,true);
            LocalAsset.WriteText(personal,theme+"Accent=42\r\n",true,true);
            check(File.ReadAllText(personal)==theme+"Accent=42\r\n","settings is a valid personal theme name");
            LocalAsset.WriteText(output,common,false,false);
            bool denied=false;
            try{LocalAsset.WriteText(output,theme,false,true);}catch(IOException){denied=true;}
            check(denied&&File.ReadAllText(output)==common,"newly occupied path needs overwrite consent");
            LocalAsset.WriteText(output,common+"Copy=1\r\n",true,false);
            check(File.ReadAllText(output)==common+"Copy=1\r\n","confirmed numeric INI replacement");
            File.WriteAllText(output,common+";Folder=Test\r\n[Other]\r\nFolder=Test\r\n");
            LocalAsset.WriteText(output,theme,true,true);
            check(File.ReadAllText(output)==theme,"confirmed INI replacement outside a profile");
            denied=false;
            using(var locked=new FileStream(output,FileMode.Open,FileAccess.Read,FileShare.None)){
                try{LocalAsset.WriteText(output,common,true,false);}catch(IOException){denied=true;}
            }
            check(denied&&File.ReadAllText(output)==theme&&!Directory.EnumerateFiles(root,".sy-*").Any(),
                "locked INI preserved and temporary file removed");
        }finally{
            foreach(string file in new[]{active,personal,output,profile,marker})if(File.Exists(file))File.Delete(file);
            Directory.Delete(themes);Directory.Delete(data);Directory.Delete(Path.GetDirectoryName(data));Directory.Delete(root);
        }
    }
    private async Task TestSystem(Action<bool,string> check,Action<string> say,Action<string> snap,Action<string> click,
        Action<Keys> key,Func<Func<bool>,Task> until){
        if(!Program.Quiet||Value("Keys")!=0||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        string qa=Path.GetFullPath(Path.Combine(Program.Home,"..","qa"));
        TestIniTargets(qa,check);
        string export=Path.Combine(qa,Guid.NewGuid().ToString("N")+".ini");
        string import=Path.Combine(qa,Guid.NewGuid().ToString("N")+".ini");
        var before=new[]{"HDR","HDRForce","PickerFormat","HideCaptureTips","Quality","Compression","Save","Copy","PreviewWidth"}.Select(k=>(k,Value(k))).ToArray();
        string folder=catalog.Root;
        var old=Size;
        try{
            var negative=new Rectangle(-1920,-48,1920,1050);
            var fallback=new Rectangle(80,64,1080,780);
            check(FitToWorkArea(new Rectangle(2110,4,1000,510),negative,fallback)==fallback,"S01-07 disconnected monitor returns to initial display");
            check(FitToWorkArea(new Rectangle(-1500,9,1010,850),negative,fallback)==new Rectangle(-1500,9,1010,850),"saved negative monitor coordinates");
            check(FitToWorkArea(new Rectangle(-2500,19,2100,1500),negative,fallback)==negative,"oversized window fully visible after work area changes");
            Notice(T("Сохранено"));Refresh();
            check(notice==T("Сохранено")&&!statusRect.IsEmpty&&sheet.Contains(statusRect)&&statusRect.Bottom==sheet.Bottom-14,
                "S01-03 save confirmation stays inside the page without a footer");
            ToTray();check(!ready&&notice==""&&hintTimer==null,"S01-04 silent tray, feedback and timers released");
            Open();await until(()=>ready&&!refreshActive);
            Size=new Size(Px(1110),Px(790));Navigate("settings");await until(()=>!systemWaiting);Refresh();
            check(launchState==0&&residentBytes>0&&privateBytes>0&&lastTimings.Length==5,"native startup and memory diagnostics without registry writes");
            snap("general-1090");
            spots.Single(s=>s.id=="diagnostics").action();await until(()=>!systemWaiting);Refresh();
            var actualTimes=lastTimings;
            lastTimings=new long[5];
            Refresh();ScrollTo(maxScroll);Refresh();
            check(!HasTimes&&!DiagnosticsReport().Contains(T("Последний захват области"))&&content.Contains(spots.Single(s=>s.id=="copy-report").r),
                "no fictitious timings before a capture");
            snap("diagnostics-empty");
            lastTimings=new long[]{9300,18703,32481,0,42800};Refresh();ScrollTo(maxScroll);Refresh();
            spots.Single(s=>s.id=="copy-report").action();
            check(qaReport.StartsWith(BuildLabel)&&qaReport.Contains("DPI")&&qaReport.Contains(ElapsedText(1))&&!qaReport.Contains(T("Миниатюра"))&&
                  !qaReport.Contains("\\")&&!qaReport.Contains("@")&&!qaReport.Contains(Program.Profile),
                "diagnostic copy includes measured values only and no profile or paths");
            snap("diagnostics-main");
            var systemSize=Size;Size=MinimumSize;Refresh();ScrollTo(maxScroll);Refresh();
            check(content.Contains(spots.Single(s=>s.id=="copy-report").r)&&!spots.Single(s=>s.id=="timings-refresh").r.IntersectsWith(spots.Single(s=>s.id=="copy-report").r),
                "report actions on minimum settings surface");
            snap("diagnostics-small");
            lastTimings=actualTimes;Size=systemSize;diagnosticOpen=false;ScrollTo(0);Refresh();
            bool openAtStart=startupDetails;
            if(!startupDetails)spots.Single(s=>s.id=="launch-info").action();
            Refresh();
            check(spots.Any(s=>s.id=="refresh-launch")&&!spots.Any(s=>s.id=="replace-launch")&&launchState==0,
                "startup details do not start or register the application");
            startupDetails=openAtStart;Refresh();
            ChangeLaunch(true,false);await until(()=>!systemWaiting);
            check(launchState==1&&!startupWindow,"in-memory test Run value points to this ShareY in tray");
            ChangeLaunch(true,true);await until(()=>!systemWaiting);
            check(launchState==1&&startupWindow,"test Run value opens capture");
            QuerySystem(1);await until(()=>!systemWaiting);
            check(launchState==2&&otherPreview==@"C:\Preview 2\ShareY.exe","other ShareY copy detected without changing it");
            Refresh();check(spots.Any(s=>s.id=="replace-launch")&&!spots.Any(s=>s.id=="startup"),
                "only a conflict with another ShareY copy offers replacement");
            ChangeLaunch(true,false,"unknown");check(!systemWaiting&&launchState==2,"stale replacement refused");
            ChangeLaunch(true,false,otherPreview);await until(()=>!systemWaiting);
            check(launchState==1&&!startupWindow,"explicit correction in memory only");
            ChangeLaunch(false,false);await until(()=>!systemWaiting);
            check(launchState==0,"test Run value turned off");
            bool initial=mouseHints;ToggleHints();check(mouseHints!=initial&&!hintTimer.Enabled&&hoverHelp=="","independent pointer tips preference");ToggleHints();
            bool hide=Value("HideCaptureTips")!=0;Apply(("HideCaptureTips",hide?0:1));await until(()=>(Value("HideCaptureTips")!=0)!=hide);
            check(mouseHints==initial,"capture and window guidance independent");
            Apply(("PreviewWidth",371),("Compression",7));await until(()=>Value("PreviewWidth")==371&&Value("Compression")==7);
            qaIniFile=export;ManageIni(true);await until(()=>!iniPending);
            check(File.Exists(export),"numeric settings export");
            var body=File.ReadAllText(export);
            check(body.StartsWith("[Lite]")&&body.Contains("PreviewWidth=371")&&body.Contains("Compression=7")&&
                !new[]{"Folder","Key","Profile","Preset","Token","Account","Password","Start","ExpireDays"}.Any(s=>body.Contains(s)),"INI excludes account, path, shortcuts, profiles and startup");
            async Task Import(string source){
                File.WriteAllText(import,source,Encoding.Unicode);qaIniFile=import;ManageIni(false);await until(()=>!iniPending);
            }
            int beforeQ=Value("Quality"),beforeKey=Value("KeyRegion");
            await Import("[Lite]\r\nFolder=C:\\Demo\r\nQuality=53\r\nKeys=1\r\nKeyRegion=12\r\n[Login]\r\nName=Skipped\r\n");
            check(iniReady&&iniIgnored==4&&iniResult.Contains("Quality")&&Value("Quality")==beforeQ,"import preview reports four skipped fields before writing");
            CommitIni();await until(()=>!iniPending);
            check(Value("Quality")==53&&Value("Keys")==0&&Value("KeyRegion")==beforeKey&&catalog.Root==folder,"apply whitelisted field only");
            await Import("[Lite]\r\nQuality=60\r\nCopy=0\r\nSave=0\r\n");
            check(!iniReady&&Value("Quality")==53,"invalid output combination rejected atomically");
            await Import("[Lite]\nQuality=85\nQuality=100");
            check(!iniReady&&Value("Quality")==53,"duplicate numeric options rejected");
            await Import("[Lite]\nQuality=100\nPreviewWidth=303\nCompression=0\n");
            check(iniReady,"support arbitrary exact width and quality");
            CommitIni();await until(()=>!iniPending);
            check(Value("Quality")==100&&Value("PreviewWidth")==303&&Value("Compression")==0,"JPEG 100 and exact 303 retained");
            qaIniFile=export;ManageIni(false);await until(()=>!iniPending);
            check(iniReady,"read back portable INI");CommitIni();await until(()=>!iniPending);
            check(Value("Quality")==beforeQ&&Value("PreviewWidth")==371&&Value("Compression")==7,"round trip precision across native settings");
            Navigate("about");Refresh();
            check(BuildLabel.Contains(FileVersionInfo.GetVersionInfo(Application.ExecutablePath).ProductVersion)&&BuildLabel.Contains("x64"),"about reads version from executable");
            qaReport=null;spots.Single(s=>s.id=="copy-version").action();
            check(qaReport==BuildLabel&&buildName==Program.Caption&&buildNumber==Program.DisplayVersion&&buildNumber=="1.0.0","About copies exact build metadata without any machine identifiers");
            Size=MinimumSize;Refresh();snap("about-small");Size=systemSize;Refresh();
            foreach(string item in new[]{"author","program","data","fonts","icons","licenses"}){
                string expected=item=="author"?"https://t.me/bodr1ng":item=="program"?Program.Home:item=="data"?Program.Profile:
                    Path.Combine(Program.Home,item=="icons"?"IconPacks":item=="fonts"?"Fonts":"licenses");
                qaExternal=null;testLaunch=null;AboutAction(item);
                check(testLaunch!=null&&testLaunch.FileName==expected&&testLaunch.UseShellExecute&&testLaunch.Verb=="open"&&
                    qaExternal==expected&&(item=="author"||Directory.Exists(expected)),"S06-03/04 checked ShellExecute destination without launching "+item);
            }
            var licenses=CreditFiles();
            check(licenses.Length>30&&!licenses.Any(x=>x.IndexOf("webview",StringComparison.OrdinalIgnoreCase)>=0),"bundled component index "+licenses.Length+" files, no WebView");
            snap("about-1090");
            Navigate("colors");await until(()=>hdrScreens!=null);Refresh();
            check(hdrScreens.Length==2&&hdrScreens.Any(d=>d.state==2)&&hdrScreens.Any(d=>d.state==1),"synthetic HDR and SDR monitor list");
            var hdr=hdrScreens.Single(d=>d.state==2);
            string display=hdr.id;
            int previous=hdr.rule;
            Apply(("HDR",1),("HDRForce",0),("PickerFormat",2));await until(()=>Value("HDR")==1&&Value("PickerFormat")==2);
            hdrScreens=null;Program.Send(Op.Hdr,2,text:display);await until(()=>hdrScreens!=null);
            check(hdrScreens.Single(d=>d.id==display).rule==2&&hdrScreens.Single(d=>d.state==1).rule==3,"one rule changes only the specified display");
            hdrScreens=null;Program.Send(Op.Hdr,previous,text:display);await until(()=>hdrScreens!=null);
            check(hdrScreens.Single(d=>d.id==display).rule==previous,"inheritance restored after rule test");
            if(keepPicked)RetainPicked(false);
            Program.Send(Op.Colors,1,text:"#16DBA2,#831529,#00FF00,#0000FF,#FF0000,#FFFFFF,#0FAA33,#003394");
            await until(()=>picked.Length==8);
            check(picked[0]=="#16DBA2"&&picked[7]=="#003394"&&!File.Exists(PickedFile),"eight native swatches kept for the session");
            check(PickText("#FF0000",2)=="hsl(0, 100%, 50%)"&&PickText("#007FFF",1)=="rgb(0, 127, 255)"&&
                PickText("#000000",2)=="hsl(0, 0%, 0%)","HEX/RGB/HSL formatting matches picker rounding");
            RetainPicked(true);check(File.Exists(PickedFile),"optional local history");picked=Array.Empty<string>();LoadPicked();
            await until(()=>picked.Length==8);
            RetainPicked(false);check(!File.Exists(PickedFile),"disable persistence removes local swatches");
            noticeTimer.Stop();notice="";Refresh();snap("colors-1090");
            check(!spots.Any(s=>s.id=="hdr-compare")&&spots.Count(s=>s.id.StartsWith("hdr-monitor-"))==2,
                "S10-07 selectable display states replace simulated brightness");
            ScrollTo(maxScroll);Refresh();snap("colors-panel");
            int sdrIndex=Array.FindIndex(hdrScreens,d=>d.state==1);
            spots.Single(s=>s.id=="hdr-monitor-"+sdrIndex).action();Refresh();
            check(spots.Single(s=>s.id=="screens").name.Contains("SDR")&&RuleText(hdrScreens[sdrIndex],0).Contains("SDR")&&
                Value("HDR")==1&&Value("HDRForce")==0,"S10-06 SDR monitor needs no correction on auto, switching displays leaves settings intact");
            string chosenDisplay=selectedHdr;
            hdrScreens=null;QueryColorPage();await until(()=>hdrScreens!=null);Refresh();
            check(selectedHdr==chosenDisplay,"S10-07 preserve the selected monitor across display refresh");
            snap("colors-sdr");
            Program.Send(Op.Colors,1);await until(()=>picked.Length==0);
            check(!File.Exists(PickedFile),"clear shared colour history");
        }finally{
            qaIniFile=null;
            if(File.Exists(export))File.Delete(export);
            if(File.Exists(import))File.Delete(import);
            Apply(before);await until(()=>before.All(v=>Value(v.k)==v.Item2));Navigate("label");Size=old;Refresh();
        }
    }
 }
}
#endif
