#if PREVIEW_TEST
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Windows.Forms;
using System.Runtime.InteropServices;
using System.Diagnostics;
using System.Threading.Tasks;
using System.Collections.Generic;
using System.Text;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private readonly Dictionary<string,long> cost=new Dictionary<string,long>();
    private bool profilePainting;
    private long paintStamp,paintAllocated;
    private long paintCount,paintCost,baseBytes,navBytes,pageBytes,finishBytes,artBytes;
    private bool countBytes;
    [Conditional("PREVIEW_TEST")] private void PaintStage(string stage){
        if(countBytes){
            long nowBytes=GC.GetAllocatedBytesForCurrentThread();
            long delta=nowBytes-paintAllocated;
            switch(stage){
                case "art":artBytes+=delta;break;
                case "base":baseBytes+=delta;break;
                case "nav":navBytes+=delta;break;
                case "page":pageBytes+=delta;break;
                case "finish":finishBytes+=delta;break;
                case "copy":paintCount++;break;
            }
            if(stage!=null)paintCost+=delta;
            paintAllocated=nowBytes;
        }
        if(!profilePainting)return;
        long now=Stopwatch.GetTimestamp();
        if(stage!=null){
            cost.TryGetValue(stage,out var ticks);
            cost[stage]=ticks+now-paintStamp;
        }
        paintStamp=Stopwatch.GetTimestamp();
    }
    private uint fakeSequence=42;
    private int testAction;
    private string testTarget,testRevealed;
    private IntPtr testMonitor;
    [DllImport("user32.dll")] private static extern bool PrintWindow(IntPtr h,IntPtr dc,uint flags);
    [DllImport("kernel32.dll")] private static extern bool K32GetProcessMemoryInfo(IntPtr h,[In,Out] ulong[] memory,int cb);
    [DllImport("user32.dll")] private static extern bool EnumChildWindows(IntPtr h,Enumerate visitor,IntPtr l);
    [DllImport("user32.dll")] private static extern bool GetClientRect(IntPtr h,out Rectangle bounds);
    [DllImport("user32.dll",EntryPoint="SendMessageW",CharSet=CharSet.Unicode)] private static extern IntPtr ReadLabel(IntPtr h,int msg,IntPtr a,StringBuilder text);
    [DllImport("user32.dll",EntryPoint="SendMessageW")] private static extern IntPtr TypeChar(IntPtr h,int msg,IntPtr a,IntPtr b);
    [DllImport("user32.dll")] private static extern int GetGuiResources(IntPtr h,int kind);
    [DllImport("kernel32.dll")] private static extern bool GetProcessHandleCount(IntPtr h,out uint total);
    private static uint HandleTotal(Process p){
        if(!GetProcessHandleCount(p.Handle,out uint count))throw new IOException();
        return count;
    }
    private async void Smoke(){
        string dir=Path.GetFullPath(Path.Combine(Program.Home,"..","qa"));
        Directory.CreateDirectory(dir);
        string log=Path.Combine(dir,"steps.txt");
        File.WriteAllText(log,"");
        void Say(string line)=>File.AppendAllText(log,line+"\n",Encoding.UTF8);
        void Check(bool ok,string what){
            if(!ok)throw new Exception(what);
            Say("OK "+what);
        }
        void Snap(string name){
            Refresh();
            Say("Frame "+Width+"x"+Height+" client "+ClientSize+" logical "+logicalW+"x"+logicalH+" inset "+(logicalW-sheet.Right));
            Check(Math.Abs(logicalW-Unit(ClientSize.Width))<=1&&sheet.Right<=logicalW,"client bounds");
            using(var img=new Bitmap(ClientSize.Width,ClientSize.Height,PixelFormat.Format24bppRgb))
            using(var g=Graphics.FromImage(img)){
                IntPtr dc=g.GetHdc();bool ok;
                // Ask the owner to paint the client synchronously. Reading
                // the last composited frame can lag a rapid page switch.
                try{ok=PrintWindow(Handle,dc,1);}finally{g.ReleaseHdc(dc);}
                Check(ok,"PrintWindow "+name+" "+img.Width+"x"+img.Height);
                using(var current=new Bitmap(img.Width,img.Height,PixelFormat.Format24bppRgb)){
                    using(var paint=Graphics.FromImage(current))surface.Draw(paint,ClientRectangle);
                    var children=Controls.Cast<Control>().Where(v=>v.Visible).Select(v=>v.Bounds).ToArray();
                    int compared=0;
                    bool varied=false;
                    int background=current.GetPixel(0,0).ToArgb();
                    for(int y=7;y<img.Height;y+=13)
                        for(int x=4;x<img.Width;x+=11){
                            bool child=false;
                            foreach(var rect in children)if(rect.Contains(x,y)){child=true;break;}
                            if(child)continue;
                            if(current.GetPixel(x,y).ToArgb()!=img.GetPixel(x,y).ToArgb())
                                throw new InvalidDataException($"Stale client capture {name} on {page} at {x},{y}");
                            varied|=current.GetPixel(x,y).ToArgb()!=background;
                            compared++;
                        }
                    Check(varied&&compared>1000,$"Frame matches current surface {name} page={page} samples={compared}");
                }
                img.Save(Path.Combine(dir,name+".png"),ImageFormat.Png);
            }
        }
        void Key(Keys key){Message msg=Message.Create(Handle,0x100,(IntPtr)key,IntPtr.Zero);ProcessCmdKey(ref msg,key);}
        void Click(string id){
            Refresh();var s=spots.First(p=>p.id==id);var r=D(s.r);
            var arg=new MouseEventArgs(MouseButtons.Left,1,r.X+r.Width/2,r.Y+r.Height/2,0);
            OnMouseDown(arg);OnMouseUp(arg);Refresh();
        }
        async Task Until(Func<bool> test){
            for(int i=0;i<150&&!test();i++)await Task.Delay(50);
            if(!test())throw new TimeoutException();
        }
        try{
            await Until(()=>ready&&!refreshActive);
            // The user's cursor may be on a portrait monitor. Starting a
            // wide fixture there can move the window to a different DPI
            // halfway through its first resize. Anchor the test host only.
            var workArea=Screen.AllScreens.OrderByDescending(m=>m.WorkingArea.Width).First().WorkingArea;
            Location=new Point(workArea.Left+12,workArea.Top+12);
            await Task.Delay(120);SetMinimum();Refresh();
            Say("DPI "+GetDpiForWindow(Handle)+" monitors "+Screen.AllScreens.Length+" root "+catalog.Root+" count "+files.Count);
            string fixtureHash=Environment.GetEnvironmentVariable("SHAREY_QA_TOOL_SHA");
            Check(page=="label"&&sheet.Right==logicalW-rim&&Value("Keys")==0&&catalog.Root==Path.Combine(Program.Profile,"QA"),"S01 isolated profile, M1, hotkeys off");
            Check((int)Op.Editor==4&&(int)Op.Action==1&&(int)Op.Bar==21&&(int)Op.Look==22&&(int)Event.Status==24&&(int)Event.Look==22,"native ABI");
            string iconsFixture=Environment.GetEnvironmentVariable("SHAREY_QA_ICONS");
            if(!string.IsNullOrEmpty(iconsFixture)){
                if(!new[]{"normal","missing","corrupt","partial"}.Contains(iconsFixture)||!Program.Quiet)
                    throw new InvalidOperationException();
                bool backup=iconsFixture!="normal";
                void CheckClassic(string phase){
                    Check(packStreams.Count==1&&glyphs.Count>=60&&
                          (packStreams[0].BaseStream is MemoryStream)==backup&&
                          glyphs.Values.All(v=>v.input==packStreams[0]),
                          "icon source "+iconsFixture+" "+phase+" backup="+backup+" keys="+glyphs.Count);
                    foreach(var key in new[]{"logo","toggle-sidebar","settings","recent","minimize","close","record","capture"}){
                        using(var item=Glyph(key,24)){
                            Check(item!=null&&item.Width==24&&Enumerable.Range(0,576).Any(i=>item.GetPixel(i%24,i/24).A!=0),
                                  "visible icon "+key+" "+phase);
                        }
                    }
                }
                CheckClassic("startup");
                Size=new Size(Px(798),Px(646));await Task.Delay(250);Refresh();
                Snap("icons-"+iconsFixture);
                var baseline=pack;
                try{
                    pack=8;SyncIcons(null);
                    CheckClassic("damaged overlay");
                    pack=2;SyncIcons(null);
                    CheckClassic("missing user pack");
                }finally{pack=baseline;SyncIcons(null);}
                ToTray();
                Check(glyphs.Count==0&&packStreams.Count==0&&icons.Count==0,"icon buffers and streams released in tray");
                Open();await Until(()=>!refreshActive);Refresh();
                CheckClassic("reopened");Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_DESKTOP")=="1"){
                await TestDesktop(Check,Say,Snap,Key,Until,dir);Say("DONE");return;
            }
            var frameRequest=Environment.GetEnvironmentVariable("SHAREY_QA_FRAMES");
            var languageRequest=Environment.GetEnvironmentVariable("SHAREY_QA_LANGUAGES");
            if(!string.IsNullOrEmpty(frameRequest)||!string.IsNullOrEmpty(languageRequest)){
                var requested=Environment.GetEnvironmentVariable("SHAREY_QA_FRAME_MODE");
                int target=string.Equals(requested,"Light",StringComparison.OrdinalIgnoreCase)?1:
                    string.Equals(requested,"Dark",StringComparison.OrdinalIgnoreCase)?2:-1,prior=Value("Mode");
                bool change=target>=0&&prior!=target;
                try{
                    if(change){Apply(("Mode",target));await Until(()=>Value("Mode")==target&&c.light==(target==1));Refresh();}
                    void VisualFrame(string name){
                        if(target>=0&&c.light!=(target==1))throw new InvalidDataException("Unexpected colour mode on "+name);
                        Snap(name);
                    }
                    Say("Visual check "+(c.light?"Light":"Dark"));
                    if(!string.IsNullOrEmpty(frameRequest))await TestFrames(frameRequest,Check,Say,VisualFrame,Until);
                    else await TestLocales(Check,Say,VisualFrame,Key,Until,dir);
                }finally{
                    if(change){Apply(("Mode",prior));await Until(()=>Value("Mode")==prior);}
                }
                Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_CATALOG")=="1"){
                await Task.Run(()=>{TestCatalog(Check,Say);TestGalleryScale(Check,Say);});Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_CLIP")=="1"){
                Check(Program.TrayProbePassed,"10,000 native updates leave the tray dormant and retain the last paused recording state");
                Check(Program.ImageProbePassed,"64 copied image events use one pending delivery, overwritten bytes erased");
                Check(Program.HoldProbePassed,"tray keeps only its own current capture and erases it before opening on replacement");
                Check(clipboardFile=="synthetic-tray.png"&&clipboardSequence==fakeSequence,
                    "first catalog mount retains the file and clipboard association received in the tray");
                fakeSequence++;CheckClipboard();
                Check(clipboardFile==null&&clipboardSequence==0,"tray association goes away on clipboard change");
                Check(Program.ReservedStack>=4L*1024*1024,"native STA stack reserve covers the standalone editor budget");
                Say("Tray stack reserve="+Program.ReservedStack+", 64 queued 128 KiB images allocated="+Program.ProbeAllocated);
                await TestMemoryImage(Check,Say,Snap,Click,Until);Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_ACCESS_PROBE")=="1"){
                Size=new Size(Px(1110),Px(790));Navigate("gallery");Refresh();await Until(()=>!refreshActive&&pendingPictures.Count==0);
                using(var process=Process.GetCurrentProcess()){
                    string signal=Path.Combine(dir,"access-"+process.Id);
                    if(File.Exists(signal+".done")||File.Exists(signal+".hwnd"))throw new IOException();
                    var watch=Stopwatch.StartNew();
                    var windows=new List<WeakReference>();
                    var seen=0;
                    Form last=null;
                    long baseline=GC.GetAllocatedBytesForCurrentThread();
                    void Report(string state){
                        var stats=new ulong[12];stats[0]=96;
                        if(!K32GetProcessMemoryInfo(process.Handle,stats,96))throw new IOException();
                        long now=GC.GetAllocatedBytesForCurrentThread();
                        Say($"{state} ms={watch.ElapsedMilliseconds} privateWS={stats[10]} privateBytes={stats[9]} handles={HandleTotal(process)} gdi={GetGuiResources(process.Handle,0)} user={GetGuiResources(process.Handle,1)} managed={GC.GetTotalMemory(false)} gen0={GC.CollectionCount(0)} gen1={GC.CollectionCount(1)} gen2={GC.CollectionCount(2)} alloc={now-baseline} visited={seen} forms={windows.Count(v=>v.IsAlive)} accessible={ActionAccessible.Instances}");
                        baseline=GC.GetAllocatedBytesForCurrentThread();
                    }
                    Report("Before");
                    File.WriteAllText(signal+".hwnd",Handle.ToInt64().ToString());
                    long logAfter=1000;
                    while(!File.Exists(signal+".done")&&watch.ElapsedMilliseconds<300000){
                        await Task.Delay(75);
                        var viewer=Application.OpenForms.OfType<PhotoViewer>().FirstOrDefault();
                        if(viewer!=null&&last!=viewer){seen++;windows.Add(new WeakReference(viewer));}
                        last=viewer;
                        if(watch.ElapsedMilliseconds>=logAfter){Report("Sample");logAfter+=1000;}
                    }
                    Check(File.Exists(signal+".done"),"probe client finished");
                    last=null;
                    await Task.Delay(2500);
                    Report("Settled");
                    GC.Collect();GC.WaitForPendingFinalizers();GC.Collect();
                    Report("Diagnostic");
                    File.Delete(signal+".hwnd");File.Delete(signal+".done");
                }
                Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_VIEWER_STRESS")=="1"){
                Size=new Size(Px(1110),Px(790));Navigate("gallery");Refresh();await Until(()=>!refreshActive&&pendingPictures.Count==0);
                await ExerciseViews(600,Check,Say);Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_TEXT")=="1"){
                foreach(int width in new[]{1110,610}){
                    Size=new Size(Px(width),Px(width==610?540:790));
                    foreach(string next in new[]{"label","gallery","region","record","settings"}){
                        Navigate(next);Refresh();await Until(()=>!refreshActive&&pendingPictures.Count==0);await Task.Delay(140);
                        standardText=true;Snap("reference-"+next+"-"+width);
                        standardText=false;Snap("direct-"+next+"-"+width);
                    }
                }
                Say("DONE");return;
            }
            int.TryParse(Environment.GetEnvironmentVariable("SHAREY_QA_CYCLES"),out int navigationCycles);
            bool paintingCost=navigationCycles==8;
            if(paintingCost||navigationCycles==120||navigationCycles==500){
                Size=new Size(Px(1110),Px(790));
                using(var process=Process.GetCurrentProcess()){
                    long initialAllocation=GC.GetAllocatedBytesForCurrentThread();
                    countBytes=paintingCost;
                    void ReadCycle(int i,string state){
                        if(paintingCost){
                            long bytes=GC.GetAllocatedBytesForCurrentThread();
                            Say($"{state} {i} alloc={bytes-initialAllocation} paints={paintCount} paint={paintCost} base={baseBytes} nav={navBytes} page={pageBytes} finish={finishBytes} art={artBytes} cacheBytes={pictureBytes}");
                            paintCount=paintCost=baseBytes=navBytes=pageBytes=finishBytes=artBytes=0;initialAllocation=GC.GetAllocatedBytesForCurrentThread();
                            return;
                        }
                        process.Refresh();var stats=new ulong[12];stats[0]=96;
                        if(!K32GetProcessMemoryInfo(process.Handle,stats,96))throw new IOException();
                        Say($"{state} {i} privateWS={stats[10]} privateBytes={stats[9]} handles={HandleTotal(process)} gdi={GetGuiResources(process.Handle,0)} user={GetGuiResources(process.Handle,1)} managed={GC.GetTotalMemory(false)} gen0={GC.CollectionCount(0)} gen2={GC.CollectionCount(2)} cached={pictureBytes} scans={catalog.ScanCount}");
                    }
                    for(int i=1;i<=navigationCycles;i++){
                        Navigate("gallery");Refresh();await untilCycle();ReadCycle(i,"Gallery");
                        if(files.Count!=1250||briefList)throw new Exception("incomplete catalogue");
                        Navigate("label");Refresh();await untilCycle();ReadCycle(i,"Capture");
                        if(pictureBytes>512*1024||!paintedTiles.IsEmpty||tileTimer?.Enabled==true)throw new Exception("retained thumbnails or tile timer");
                    }
                    async Task untilCycle(){
                        await Until(()=>!refreshActive&&pendingPictures.Count==0);
                        await Task.Delay(60);Refresh();
                        await Until(()=>pendingPictures.Count==0);
                    }
                    if(paintingCost){Say("DONE");return;}
                    ToTray();await Task.Delay(5000);ReadCycle(navigationCycles,"Tray");
                    Open();Navigate("gallery");Refresh();await untilCycle();ReadCycle(navigationCycles,"Reopen");
                }
                Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_CLOUD")=="1"){
                await TestCloud(Check,Say,Snap,Until);Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_REC")=="1"){
                await TestRecording(Check,Say,Snap,Click,Key,Until,dir);Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_WINDOW")=="1"){
                await TestWindowOptions(Check,Say,Snap,Click,Key,Until,dir);Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_LOOK")=="1"){
                Size=new Size(Px(1110),Px(790));Refresh();
                await TestAppearance(Check,Say,Snap,Click,Key,Until,dir);Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_PLAYER")=="1"){
                Navigate("gallery");await Until(()=>!refreshActive&&pendingPictures.Count==0);
                Check(files.Any(f=>f.Type=="gif")&&files.Any(f=>f.Type=="mp4"),"both player fixtures available");
                await TestPlayer(Check,Say);Say("DONE");return;
            }
            if(!string.IsNullOrEmpty(fixtureHash)){
                const string id="text-stats",cmd="tool.text-stats";
                OptionalTool Sample(string hash)=>new OptionalTool(id,new Dictionary<string,string>{
                    {"en","Text statistics"},{"version","1.0.0"},{"sha256",hash}
                });
                using(var locked=VerifyTool(ToolRoot,Sample(fixtureHash))){
                    bool blocked=false;
                    try{using(VerifyTool(ToolRoot,Sample(new string('0',64)))){}}
                    catch(InvalidDataException){blocked=true;}
                    Check(blocked,"changed tool digest rejected");
                    Size=new Size(Px(1110),Px(790));
                    await Task.Delay(450);Refresh();
                    Check(openTools.Count==0&&openingTools.Count==0,"no worker at startup");
                    Check(features.Quick[0]==cmd&&features.Navigation[1]=="gallery"&&spots.Any(s=>s.id=="nav-"+cmd),
                        "package registered on quick row and reordered sidebar");
                    Check(features.Layout.Frame==2&&sheet.Right==logicalW-rim&&layout.Dense&&visibleSettings[1]=="look"&&
                        !visibleSettings.Contains("browser"),"layout v2 legacy M2 loads on M1 with density and custom section order");
                    Check(!File.Exists(LayoutFile)&&!File.Exists(FramePath),"preset does not overwrite user preferences");
                    var projectOrder=layout.Encode();
                    var localOrder=SidebarLayout.Read(this,"1\n0\nlabel,record,picker,gallery\nsettings,browser,look,-about,help");
                    Check(localOrder.Settings.Count(id=>id=="about")==1&&!localOrder.Hidden.Contains("about")&&!localOrder.Settings.Contains("help"),"merge visible Help with hidden About in previous layout");
                    SaveNavigation(localOrder);LoadNavigation();
                    Check(!layout.Dense&&visibleSettings[1]=="look"&&!layout.Settings.Contains("browser")&&visibleMain[4]==cmd,"old browser shortcut removed, user ordering and installed tool preserved");
                    SaveNavigation(null,true);Refresh();
                    Check(layout.Encode()==projectOrder&&!File.Exists(LayoutFile),"reset restores preset, not factory order");
                    Snap("module-layout");
                    Key(Keys.Control|Keys.K);search.Text="Статистика";Refresh();
                    Check(spots.Any(s=>s.id=="result-0"&&s.name=="Статистика текста"),"search finds installed command");
                    ClearSearch();Refresh();
                    void Memory(Process process,string state){
                        var data=new ulong[12];data[0]=96;
                        if(!K32GetProcessMemoryInfo(process.Handle,data,96))throw new Exception("memory");
                        Say($"{state} privateWS={data[10]} privateBytes={data[9]} handles={HandleTotal(process)} gdi={GetGuiResources(process.Handle,0)} user={GetGuiResources(process.Handle,1)} managed={GC.GetTotalMemory(false)} gen0={GC.CollectionCount(0)} gen2={GC.CollectionCount(2)}");
                    }
                    using(var self=Process.GetCurrentProcess())Memory(self,"host ready");
                    Click(cmd);
                    try{
                        await Until(()=>{
                            if(!openTools.TryGetValue(id,out var p)||p.HasExited)return false;
                            p.Refresh();return p.MainWindowHandle!=IntPtr.Zero;
                        });
                        var job=openTools[id];int child=job.Id;
                        await Task.Delay(400);job.Refresh();
                        IntPtr form=job.MainWindowHandle;
                        Check(GetWindowThreadProcessId(form,out int owner)!=0&&owner==child&&job.MainWindowTitle=="Статистика текста","launched localized module");
                        Click("nav-"+cmd);await Task.Delay(300);
                        Check(openTools.Count==1&&openTools[id].Id==child,"one instance on repeated activation");
                        IntPtr field=IntPtr.Zero;
                        EnumChildWindows(form,(h,l)=>{
                            var type=new StringBuilder(150);
                            GetClassName(h,type,type.Capacity);
                            if(type.ToString().IndexOf(".EDIT.",StringComparison.OrdinalIgnoreCase)>=0&&
                                GetWindowThreadProcessId(h,out int p)!=0&&p==child)field=h;
                            return true;
                        },IntPtr.Zero);
                        Check(field!=IntPtr.Zero,"found text entry in owned module");
                        foreach(char ch in "ShareY Release 1\rТекст и числа 2026")
                            TypeChar(field,0x102,(IntPtr)ch,IntPtr.Zero);
                        await Task.Delay(450);
                        var content=new StringBuilder(80);
                        ReadLabel(field,13,(IntPtr)content.Capacity,content);
                        Check(content.ToString()=="ShareY Release 1\r\nТекст и числа 2026","Cyrillic and CRLF preserved");
                        var counts=new HashSet<string>();
                        EnumChildWindows(form,(h,l)=>{
                            if(GetWindowThreadProcessId(h,out int p)!=0&&p==child){
                                var txt=new StringBuilder(80);
                                ReadLabel(h,13,(IntPtr)txt.Capacity,txt);
                                int n;
                                if(int.TryParse(txt.ToString(),out n))counts.Add(txt.ToString());
                            }
                            return true;
                        },IntPtr.Zero);
                        Say("Counts "+string.Join(",",counts));
                        Check(counts.SetEquals(new[]{"34","29","7","2"}),"synthetic text without clipboard, all four counts");
                        Check(GetClientRect(form,out var workerRect)&&workerRect.Width>150&&workerRect.Height>150,"worker window bounds");
                        using(var img=new Bitmap(workerRect.Width,workerRect.Height,PixelFormat.Format24bppRgb))
                        using(var g=Graphics.FromImage(img)){
                            IntPtr dc=g.GetHdc();bool ok;
                            try{ok=PrintWindow(form,dc,3);}finally{g.ReleaseHdc(dc);}
                            Check(ok,"PrintWindow module-example");
                            img.Save(Path.Combine(dir,"module-example.png"),ImageFormat.Png);
                        }
                        Memory(job,"worker open");
                        using(var self=Process.GetCurrentProcess())Memory(self,"host during");
                    }finally{
                        if(openTools.TryGetValue(id,out var worker)&&!worker.HasExited)worker.CloseMainWindow();
                    }
                    await Until(()=>openTools.Count==0&&openingTools.Count==0);
                    await Task.Delay(500);
                    using(var self=Process.GetCurrentProcess())Memory(self,"host closed worker");
                    Check(openTools.Count==0,"worker exited and handle released");
                    int.TryParse(Environment.GetEnvironmentVariable("SHAREY_QA_TOOL_CYCLES"),out int cycles);
                    bool stress=cycles==100||cycles==300||cycles==1000;
                    if(!stress)cycles=5;
                    var released=new List<WeakReference>();
                    async Task WaitForTool(int iteration,bool visible){
                        int child=0;IntPtr window=IntPtr.Zero;
                        try{
                            await Until(()=>{
                                if(!visible)return openTools.Count==0&&openingTools.Count==0;
                                if(!openTools.TryGetValue(id,out var p))return false;
                                child=p.Id;
                                if(p.HasExited)return false;
                                p.Refresh();window=p.MainWindowHandle;
                                return window!=IntPtr.Zero&&GetWindowThreadProcessId(window,out int owner)!=0&&owner==child&&
                                    p.MainWindowTitle=="Статистика текста";
                            });
                        }catch(TimeoutException){
                            bool present=openTools.TryGetValue(id,out var p);
                            var info=present?"pid="+p.Id+" exited="+p.HasExited:"none";
                            throw new TimeoutException($"Module #{iteration} waiting for {(visible?"window":"exit")}: seenPid={child} handle={window} opening={openingTools.Count} tracked={openTools.Count} last={info} page={page} ready={ready}");
                        }
                    }
                    for(int i=2;i<=cycles;i++){
                        Click(cmd);
                        try{
                            if(!openingTools.Contains(id)&&!openTools.ContainsKey(id))
                                throw new Exception($"Module #{i} click did not dispatch on {page}, ready={ready}");
                            await WaitForTool(i,true);
                            await Task.Delay(stress?75:250);
                        }finally{
                            if(openTools.TryGetValue(id,out var next)&&!next.HasExited){
                                released.Add(new WeakReference(next));next.Refresh();
                                if(!next.CloseMainWindow())throw new Exception($"Module #{i} rejected WM_CLOSE");
                            }
                        }
                        await WaitForTool(i,false);
                        await Task.Delay(stress?100:500);
                        using(var self=Process.GetCurrentProcess())Memory(self,"host closed #"+i);
                    }
                    Check(openTools.Count==0,cycles+" tool opens and exits");
                    if(stress){
                        await Task.Delay(5000);
                        using(var self=Process.GetCurrentProcess())Memory(self,"host idle after");
                        if(cycles==1000){
                            await Task.Delay(25000);
                            Check(openTools.Count==0&&openingTools.Count==0,"no work at 30 s");
                            using(var self=Process.GetCurrentProcess())Memory(self,"host idle 30s");
                        }
                        ToTray();await Task.Delay(5000);
                        using(var self=Process.GetCurrentProcess())Memory(self,"host tray after");
                        if(cycles==1000){
                            await Task.Delay(55000);
                            Check(openTools.Count==0&&openingTools.Count==0,"no work in tray at 60 s");
                            using(var self=Process.GetCurrentProcess())Memory(self,"host tray 60s");
                        }
                        // Diagnostic only, strictly outside the measurement window.
                        GC.Collect();GC.WaitForPendingFinalizers();GC.Collect();await Task.Delay(850);
                        using(var self=Process.GetCurrentProcess())Memory(self,"diagnostic after finalizers");
                        int retained=released.Count(r=>r.IsAlive);
                        Check(retained<=1,"module process references released, remaining "+retained+" of "+released.Count);
                    }
                }
                Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_UNDO")=="1"){
                await TestUndo(Check,Say,Snap,Click,Key,Until);Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_NAV")=="1"){
                await TestNavigation(Check,Say,Snap,Click,Key,Until);Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_SYSTEM")=="1"){
                await TestSystem(Check,Say,Snap,Click,Key,Until);Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_SETTINGS")=="1"){
                await TestSettings(Check,Say,Snap,Click,Key,Until);Say("DONE");return;
            }
            await TestDeferred(Check,Until);
            if(Environment.GetEnvironmentVariable("SHAREY_QA_GALLERY")=="1"){
                Size=new Size(Px(1110),Px(790));Navigate("gallery");Refresh();
                await Until(()=>!refreshActive&&pendingPictures.Count==0);
                Refresh();await TestGallery(Check,Say,Snap,Click,Key,Until);Say("DONE");return;
            }
            if(Environment.GetEnvironmentVariable("SHAREY_QA_DEFER")=="1"){Say("DONE");return;}
            foreach(int width in new[]{1090,778,590}){
                Size=new Size(Px(width+20),Px(width==1090?790:width==778?646:540));
                await Task.Delay(260);Refresh();
                if(files.Count>0)await Until(()=>latest!=null&&pictures.ContainsKey(latest.Id));
                Snap("capture-"+width);
                Check(Math.Abs(searchRect.Left*2+searchRect.Width-logicalW)<=1,"centered search");
                Check(spots.All(s=>s.r.Width>0&&s.r.Left>=0&&s.r.Right<=logicalW&&s.name.Length>0),"geometry and accessible names");
                Check(AccessibilityObject.GetChildCount()==spots.Count&&Enumerable.Range(0,spots.Count).All(i=>!string.IsNullOrEmpty(AccessibilityObject.GetChild(i).Name)),"MSAA tree");
                Check(!spots.First(s=>s.id=="monitor").r.IntersectsWith(spots.First(s=>s.id=="displays").r),"separate monitor menu");
                Check(!spots.First(s=>s.id=="window").r.IntersectsWith(spots.First(s=>s.id=="windows").r),"separate window menu");
            }
            Check(maxScroll>0&&track.Right==sheet.Right-6,"6 px inset without arrows");
            Key(Keys.End);Refresh();Check(scroll==maxScroll&&thumb.Bottom==track.Bottom,"scroll end");
            Key(Keys.Home);
            Size=new Size(Px(1110),Px(790));await Task.Delay(120);Refresh();
            var toggle=spots.First(s=>s.id=="collapse").r;
            Click("collapse");await Until(()=>slim);Refresh();
            Check(toggle==spots.First(s=>s.id=="collapse").r,"toggle position");
            Click("collapse");await Until(()=>!slim);Refresh();
            var area=D(spots.First(s=>s.id=="area").r);
            OnMouseMove(new MouseEventArgs(MouseButtons.None,0,area.Left+50,area.Top+45,0));
            Check(hoverId=="area","area hover");
            OnMouseLeave(EventArgs.Empty);
            foreach(var pair in new[]{("area",109),("window",111),("monitor",110),("ocr",1003),("qr",1007),("annotate",1006)}){
                Click(pair.Item1);Check(testAction==pair.Item2,"button "+pair.Item1+" -> "+pair.Item2);
                if(testAction==110)Check(testMonitor!=IntPtr.Zero&&monitors.ContainsKey(testTarget),"one physical display handle");
            }
            foreach(var screen in screensNow){
                selectedDisplay=screen.DeviceName;
                Click("monitor");Check(testTarget==screen.DeviceName&&testMonitor!=IntPtr.Zero,"explicit display "+screen.DeviceName);
            }
            selectedDisplay="pointer";
            foreach(var pair in new[]{(104,"folder"),(115,"PDF"),(116,"browser settings"),(1002,"editor"),(112,"MP4"),(113,"GIF")}){
                Run(pair.Item1);Check(testAction==pair.Item1,"route "+pair.Item2);
            }
            var connections=await ReadBrowserStates();
            for(int i=0;i<browsers.Length;i++){
                string state=await BrowserConnection(i,"info");
                Check(state!="Error"&&state==connections[i],"read-only browser batch matches individual query "+browsers[i]);
            }
            await Task.Run(()=>TestCatalog(Check,Say));
            Apply(("Cursor",1),("CaptureDelay",3),("Format",1),("Save",1),("Copy",0));
            await Until(()=>Value("Cursor")==1&&Value("CaptureDelay")==3&&Value("Format")==1&&Value("Copy")==0);
            Check(ReadOptions()["Cursor"]=="1","settings persisted via Win32");
            Apply(("Cursor",0),("CaptureDelay",0),("Format",2),("Save",1),("Copy",1));
            await Until(()=>Value("Cursor")==0&&Value("CaptureDelay")==0&&Value("Format")==2&&Value("Copy")==1);
            foreach(var screen in new[]{("settings",106),("video",117),("video",210),("binds",105),("record",109),("gallery",108),("label",107)}){
                OnNative(Event.Show,screen.Item2,0,"");Check(page==screen.Item1,"native route "+screen.Item2);
            }
            Refresh();
            bool rejected=false;
            try{await RunCommand(110,"missing-screen");}catch(ApplicationException){rejected=true;}
            Check(rejected,"missing display rejected");
            rejected=false;try{await RunCommand(111,"closed-window");}catch(ApplicationException){rejected=true;}
            Check(rejected,"stale window rejected");
            focusId=null;Key(Keys.Tab);Key(Keys.Tab);Check(focusId=="search","Tab reaches search");Key(Keys.Escape);Key(Keys.Control|Keys.K);
            search.Text="Галерея";Refresh();Key(Keys.Enter);Refresh();Check(page=="gallery","Ctrl+K and Enter");
            await Until(()=>!refreshActive&&pendingPictures.Count==0);Snap("gallery");
            if(files.Count>0){
                Check(pictureBytes<=ImageBudget&&wantedPictures.Count>0&&wantedPictures.Keys.All(id=>
                    pictures.TryGetValue(id,out var visible)&&visible.image!=null),"gallery decoders and byte limit");
                var frames=new List<double>();
                for(int j=0;j<30;j++){
                    var elapsedFrame=Stopwatch.StartNew();Refresh();frames.Add(elapsedFrame.Elapsed.TotalMilliseconds);
                }
                frames.Sort();Say($"Gallery repaint n=30 median={frames[15]:F2} ms p95={frames[28]:F2} ms");
                Say($"Visible tiles={wantedPictures.Count} cacheBytes={pictureBytes} jobs={pendingPictures.Count}");
                for(int i=0;i<16;i++){
                    ScrollTo(maxScroll*(i%2==0?i+1:16-i)/17);Refresh();
                    Check(pendingPictures.Count<=ParallelImages,"scroll concurrency "+i);
                }
                ScrollTo(0);Refresh();
                await Until(()=>pendingPictures.Count==0);
                Check(pictureBytes<=ImageBudget&&wantedPictures.Keys.All(id=>pictures.ContainsKey(id)),"stale thumbnails cancelled and cache bounded after scroll");
            }
            if(files.Count>0){
                await TestGallery(Check,Say,Snap,Click,Key,Until);
                var original=files.First(f=>f.Type==null);Validate(original);
                var id=original.Id;
                using(var image=ReadBitmap(original))Check(image.Width==original.Width&&image.Height==original.Height,"open original via validated stream");
                Check(catalog.Find(id)==original&&original.SameFile(),"catalog identity");
            }
            if(files.Count>0){
                await TestPlayer(Check,Say);
                await TestViewer(Check,Say,Until,dir);
                string requested=Environment.GetEnvironmentVariable("SHAREY_QA_VIEWS");
                await ExerciseViews(requested=="200"?200:requested=="50"?50:10,Check,Say);
            }
            Key(Keys.Escape);Key(Keys.F1);Refresh();Check(page=="about"&&spots.Any(s=>s.id=="binds")&&spots.Any(s=>s.id=="author"),"Escape and F1 open combined Help and About");
            Key(Keys.Escape);Refresh();
            Click("nav-settings");Click("look");await Until(()=>look!=null&&!lookPending);Refresh();Check(page=="look","appearance navigation");Snap("appearance");
            Key(Keys.Escape);Refresh();
            await TestAppearance(Check,Say,Snap,Click,Key,Until,dir);
            await TestRecording(Check,Say,Snap,Click,Key,Until,dir);
            await TestCloud(Check,Say,Snap,Until);
            for(int i=1;i<=6;i++){
                int lang=i%6;Apply(("LanguageId",lang));await Until(()=>language==lang);Refresh();
                Check(lang==0||T("Захват")!="Захват","language "+lang);
            }
            Rectangle saved=Bounds;
            foreach(var monitor in Screen.AllScreens){
                Location=new Point(monitor.WorkingArea.Left+30,monitor.WorkingArea.Top+30);
                await Task.Delay(350);SetMinimum();Refresh();
                Say("Display "+monitor.DeviceName+" "+monitor.Bounds+" dpi="+GetDpiForWindow(Handle)+" scale="+scale);
                double monitorZoom=GetDpiForWindow(Handle)/96d;
                Check(Screen.FromHandle(Handle).DeviceName==monitor.DeviceName&&requestedZoom==100&&Math.Abs(baseScale-monitorZoom)<.001,"per-monitor DPI");
                Check(Math.Abs(scale-monitorZoom*.96)<.001&&Px(100)==Math.Round(monitorZoom*96),"M1 density applied once, independently of monitor DPI");
                Size=new Size(Px(798),Px(646));await Task.Delay(140);Refresh();
                Snap("monitor-"+Array.IndexOf(Screen.AllScreens,monitor));
                if(GetDpiForWindow(Handle)==96){
                    foreach(int width in new[]{1090,778,590}){
                        Size=new Size(width+20,width==1090?790:width==778?646:540);
                        await Task.Delay(130);Refresh();
                        Check(ClientSize.Width==width+20,"M1 client width at 96 DPI");
                        Check(page=="label","capture page before M1 reference");
                        Snap("m1-"+width);
                        Navigate("gallery");Refresh();await Until(()=>pendingPictures.Count==0);
                        Check(spots.All(s=>s.r.Left>=0&&s.r.Right<=logicalW&&s.name.Length>0),"gallery geometry at "+width);
                        Check(page=="gallery","gallery page before M1 reference");Snap("m1-gallery-"+width);
                        Navigate("record");Refresh();await Until(()=>pendingPictures.Count==0);
                        Check(page=="record","record page before M1 reference");Snap("m1-record-"+width);
                        Navigate("video");Refresh();Check(page=="video","video page before M1 reference");Snap("m1-video-"+width);
                        Navigate("look");await Until(()=>look!=null&&!lookPending);Refresh();
                        Check(page=="look","look page before M1 reference");Snap("m1-look-"+width);
                        Check(spots.All(s=>s.r.Left>=0&&s.r.Right<=logicalW&&s.name.Length>0)&&
                            track.Bottom<spots.Single(s=>s.id=="save-look").r.Top,"appearance bounds and fixed footer at "+width);
                        if(width==1090){
                            FocusSetting("look","day-0");Refresh();Snap("m1-colors");
                            ScrollTo(maxScroll);Refresh();Snap("m1-look-options");
                        }
                        Navigate("label");Refresh();await Until(()=>pendingPictures.Count==0);
                    }
                }
            }
            Bounds=saved;await Task.Delay(300);
            Apply(("Mode",1));await Until(()=>c.light);Refresh();Snap("light");
            Apply(("Mode",2));await Until(()=>!c.light);Refresh();
            foreach(int percent in new[]{125,150,100}){
                Apply(("Scale",percent));await Until(()=>requestedZoom==percent);Refresh();
                Check(scale>0&&logicalW>=589,"zoom "+percent);
            }
            await TestSettings(Check,Say,Snap,Click,Key,Until);
            await TestSystem(Check,Say,Snap,Click,Key,Until);
            await TestNavigation(Check,Say,Snap,Click,Key,Until);
            await TestUndo(Check,Say,Snap,Click,Key,Until);
            await TestMemoryImage(Check,Say,Snap,Click,Until);
            var elapsed=new List<double>();
            var render=new List<double>();
            profilePainting=true;
            for(int i=0;i<40;i++){
                var timer=Stopwatch.StartNew();Size=new Size(Px(610+i%20*26),Px(540+i%20*13));Refresh();
                elapsed.Add(timer.Elapsed.TotalMilliseconds);
                timer.Restart();Refresh();render.Add(timer.Elapsed.TotalMilliseconds);
            }
            profilePainting=false;
            foreach(var stage in cost)Say($"PaintStage {stage.Key} ms={stage.Value*1000d/Stopwatch.Frequency:F1}");
            render.Sort();Say($"Repaint n=40 median={render[20]:F2} ms p95={render[37]:F2} ms");
            elapsed.Sort();Say($"Resize + repaint n=40 median={elapsed[20]:F2} ms p95={elapsed[37]:F2} ms");
            render.Clear();
            var targetSpot=spots.First(sp=>sp.id=="profile");
            for(int i=0;i<40;i++){
                hoverId=i%2==0?"profile":null;
                var timer=Stopwatch.StartNew();DirtySpot(targetSpot);Update();
                render.Add(timer.Elapsed.TotalMilliseconds);
            }
            render.Sort();Say($"Hover n=40 median={render[20]:F2} ms p95={render[37]:F2} ms");
            StartSearch();search.Text="Захват";ToTray();
            Check(!ready&&surface==null&&pictures.Count==0&&icons.Count==0&&packStreams.Count==0&&watchers.Count==0&&!activationTimer.Enabled&&!refreshTimer.Enabled,"tray releases surfaces, timers and watchers");
            Open();Refresh();Check(search.Text=="Захват","draft survives tray");
            ClearSearch();await Until(()=>!refreshActive);
            int startScans=catalog.ScanCount;
            for(int n=0;n<10;n++){
                Navigate("gallery");Refresh();await Until(()=>pendingPictures.Count==0&&!refreshActive);
                Navigate("label");Refresh();
                await Until(()=>pendingPictures.Count==0);
            }
            if(watchers.Count>0)Check(catalog.ScanCount==startScans,"ten navigation cycles without redundant folder scans");
            Check(pictureBytes<=512*1024,"return to capture trims cached thumbnails");
            Check(pictures.Count<=60&&pendingPictures.Count==0,"ten gallery cycles, bounded decoded image cache "+pictures.Count);
            Check(!Process.GetCurrentProcess().Modules.Cast<ProcessModule>().Any(m=>m.ModuleName.ToLowerInvariant().Contains("webview")),"no browser modules");
            await Task.Run(()=>TestGalleryScale(Check,Say));
            Say("DONE");
        }catch(Exception e){Say("FAIL "+e);}
        finally{Program.Send(Op.Exit);}
    }
 }
}
#endif
