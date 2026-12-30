#if PREVIEW_TEST
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task TestPlayer(Action<bool,string> check,Action<string> say){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        foreach(string kind in new[]{"gif","mp4"}){
            var file=files.FirstOrDefault(f=>f.Type==kind);
            if(file==null)continue;
            string temp=Path.Combine(Program.Profile,"ClipTest-"+Guid.NewGuid().ToString("N"));
            string original=Path.Combine(temp,"sample.mp4"),index=Path.Combine(temp,"clips.index");
            using(var local=new Catalog(index))try{
            if(kind=="mp4"){
                Directory.CreateDirectory(temp);
                File.Copy(file.Path,original);
                local.ChangeFolder(temp);file=local.Scan(temp,local.Revision,out _,null).Single();
            }
            using(var child=StartMedia(file)){
                say("Player test "+kind+" pid="+child.Id);
                var read=child.StandardOutput.ReadToEndAsync();
                if(!await Task.Run(()=>child.WaitForExit(16500))){
                    try{child.Kill();}catch(InvalidOperationException){}
                    throw new TimeoutException("player "+kind);
                }
                var log=await read;
                say("Player output "+kind+" code="+child.ExitCode+" "+log);
                check(child.ExitCode==0&&log.Contains("PASS")&&file.SameFile(),"isolated player "+kind);
                check(log.Contains("M1 header, file drag and compact layout"),"player header and name drag "+kind);
                if(kind=="mp4")check(log.Contains("timeline scrub both playing and paused"),"MP4 scrub preserves play state");
            }
            if(kind=="mp4"){
                var clips=local.Scan(temp,local.Revision,out _,null).Where(f=>f.Path!=original).ToArray();
                check(clips.Length==2&&clips.All(f=>Math.Abs(f.Duration.TotalSeconds-1.1)<.15&&f.Width==640&&f.Height==360)&&
                    File.ReadAllBytes(original).SequenceEqual(File.ReadAllBytes(files.First(f=>f.Type=="mp4").Path)),
                    "two non-overwriting MP4 trim copies with requested duration and unchanged source");
                say("MP4 actual copy lengths "+string.Join(" / ",clips.Select(f=>f.Duration.TotalMilliseconds)));
            }
            }finally{
                if(Directory.Exists(temp)){
                    foreach(var name in new[]{"sample.mp4","sample-clip.mp4","sample-clip (2).mp4","clips.index"}){
                        var target=Path.Combine(temp,name);if(File.Exists(target))File.Delete(target);
                    }
                    Directory.Delete(temp);
                }
            }
        }
        check(players.Count==0&&!System.Diagnostics.Process.GetCurrentProcess().Modules.Cast<System.Diagnostics.ProcessModule>().Any(m=>
            m.ModuleName.Equals("mfplay.dll",StringComparison.OrdinalIgnoreCase)),"media DLL unloaded from host");
    }
    private async Task ExerciseViews(int cycles,Action<bool,string> check,Action<string> say){
        var pic=files.First(f=>f.Type==null);
        string file=Path.GetFileName(pic.Path);
        var windows=new List<WeakReference>(cycles);
        var frames=new List<WeakReference>(cycles);
        using(var self=Process.GetCurrentProcess())
        using(var closer=new System.Windows.Forms.Timer{Interval=cycles>=500?84:120}){
            int closed=0;
            long baseline=GC.GetAllocatedBytesForCurrentThread();
            void Record(string state){
                var stats=new ulong[12];stats[0]=96;
                if(!K32GetProcessMemoryInfo(self.Handle,stats,96))throw new IOException();
                self.Refresh();
                long now=GC.GetAllocatedBytesForCurrentThread();
                say($"{state} privateWS={stats[10]} privateBytes={stats[9]} handles={HandleTotal(self)} gdi={GetGuiResources(self.Handle,0)} user={GetGuiResources(self.Handle,1)} managed={GC.GetTotalMemory(false)} gen0={GC.CollectionCount(0)} gen1={GC.CollectionCount(1)} gen2={GC.CollectionCount(2)} alloc={now-baseline} forms={windows.Count(v=>v.IsAlive)} frames={frames.Count(v=>v.IsAlive)}");
                baseline=GC.GetAllocatedBytesForCurrentThread();
            }
            var elapsed=Stopwatch.StartNew();
            closer.Tick+=(s,e)=>{
                var target=Application.OpenForms.OfType<PhotoViewer>().FirstOrDefault(f=>f.Text==file&&f.Visible);
                if(target==null||!target.Loaded&&cycles>=500&&elapsed.ElapsedMilliseconds<5000)return;
                windows.Add(new WeakReference(target));
                if(target.Decoded!=null)frames.Add(new WeakReference(target.Decoded));
                closed++;target.Close();
            };
            closer.Start();
            for(int i=1;i<=cycles;i++){
                elapsed.Restart();View(pic);
                await Task.Delay(cycles>=500?30:100);
                check(closed==i&&OwnedForms.Length==0&&(cycles<500||frames.Count==i),"viewer opened and closed "+i);
                Record("Viewer "+i);
            }
            closer.Stop();
            if(cycles>=200){
                await Task.Delay(2500);
                Record("Viewer settled");
                // Diagnostic only. Never measure a release after an induced GC.
                GC.Collect();GC.WaitForPendingFinalizers();GC.Collect();
                Record("Diagnostic after finalizers");
                check(windows.Count(v=>v.IsAlive)<=1&&frames.Count(v=>v.IsAlive)<=1,
                    "disposed viewers and frame references released after diagnostic collection");
            }
        }
    }
    private async Task TestViewer(Action<bool,string> check,Action<string> say,Func<Func<bool>,Task> until,string dir){
        if(!Program.Quiet||files.Count<2)return;
        var items=files.Where(f=>f.Type==null).Take(2).ToArray();
        if(items.Length!=2)return;
        void Save(Form v,string key){
            v.Refresh();
            using(var b=new Bitmap(v.ClientSize.Width,v.ClientSize.Height,PixelFormat.Format24bppRgb))
            using(var g=Graphics.FromImage(b)){
                var dc=g.GetHdc();bool ok;
                try{ok=PrintWindow(v.Handle,dc,1);}finally{g.ReleaseHdc(dc);}
                check(ok,"PrintWindow "+key);b.Save(Path.Combine(dir,key+".png"),ImageFormat.Png);
                if(v is PhotoViewer viewer){
                    var r=viewer.TestTitleArea;
                    var close=v.Controls["close"].Bounds;
                    double axis=(close.Top+close.Bottom)*.5;
                    double Ink(int first,int end){
                        double sum=0,mass=0;
                        for(int y=first;y<end;y++)for(int x=r.Left;x<r.Right;x++){
                            var pixel=b.GetPixel(x,y);
                            int weight=Math.Abs(pixel.R-c.paper.R)+Math.Abs(pixel.G-c.paper.G)+Math.Abs(pixel.B-c.paper.B);
                            if(weight>35){sum+=(y+.5)*weight;mass+=weight;}
                        }
                        return sum/mass;
                    }
                    // Exclude the window contour above the title. At high DPI
                    // its antialiased edge can occupy the first two rows.
                    double a=Ink(r.Top+3,(int)axis),d=Ink((int)axis,r.Bottom);
                    say($"Viewer title {key} axis {axis:F1}, ink {a:F2} {d:F2}, step {viewer.TestTitleStep}");
                    check(Math.Abs((a+d)*.5-axis)<=1.2&&Math.Abs(d-a-viewer.TestTitleStep)<=1.8,
                        "paired title and metadata optically aligned with toolbar "+key);
                }
            }
        }
        string expected=Convert.ToBase64String(File.ReadAllBytes(items[0].Path));
        using(var encoded=EncodedCopy.Prepare(items[0],0))check(encoded.Inspect()==expected,"Base64 streaming output matches original bytes");
        using(var encoded=EncodedCopy.Prepare(items[0],1))check(encoded.Inspect()=="data:"+items[0].Mime+";base64,"+expected,"Data URI MIME, prefix and bytes");
        bool rejected=false;
        try{EncodedCopy.Length(EncodedCopy.Limit+1,0);}catch(InvalidDataException){rejected=true;}
        check(EncodedCopy.Length(EncodedCopy.Limit,0)==33554432&&rejected,"24 MiB exact boundary and +1 rejected before allocation");
        string md=EncodedCopy.Markdown(@"C:\Gallery space\A [abc] (2) #1.png");
        check(md.StartsWith(@"![A \[abc\] (2) #1.png](file:///C:/")&&md.Contains("%20")&&md.Contains("%28")&&md.Contains("%29")&&md.Contains("%23"),"Markdown path escaping");
        using(var pan=new PhotoViewer(this,items[0],null,files)){
            pan.Show(this);await until(()=>pan.Loaded);
            pan.TestScale(1);
            pan.ClientSize=new Size(690,500);
            pan.HandleKey(Keys.D1);await until(()=>pan.Loaded);
            var cached=pan.Decoded;
            if(cached.Region.Width+128<pan.Current.DisplayWidth&&cached.Region.Width>100){
                pan.TestPan(4,0);await until(()=>pan.Loaded);
                check(pan.Decoded==cached,"1:1 small pan reuses WIC overscan");
                var pixels=pan.TestPanPixels();
                pan.TestPan(0,0,true);await until(()=>pan.Loaded);
                check(pan.Decoded!=cached&&pixels.SequenceEqual(pan.TestPanPixels()),"1:1 reuse and fresh decode paint identical pixels");
                var prior=pan.Decoded;
                pan.TestPan(100,0);await until(()=>pan.Loaded);
                check(pan.Decoded!=prior,"1:1 pan beyond overscan decodes a new region");
            }
            pan.Close();
        }
        using(var v=new PhotoViewer(this,items[0],null,files)){
            v.Show(this);await until(()=>v.Loaded);
            check(v.Decoded.Pixels>0&&v.Decoded.Pixels<=ViewerFrame.MaxSingle,"viewer fit budget");
            Save(v,"photo-viewer");
            check(v.InspectTitleDrag(),"viewer drags one saved name after threshold, cancels on capture loss");
            var originalSize=v.ClientSize;
            v.ClientSize=new Size(Px(550),Px(525));
            var file=v.Current;
            string basic=file.DisplayWidth+" × "+file.DisplayHeight+"  ·  "+SizeLabel(file.Length);
            check(v.TestMetadata==basic||v.TestMetadata==basic+"  ·  "+file.Modified.ToString("d",Locale)||
                v.TestMetadata==basic+"  ·  "+file.Modified.ToString("g",Locale),"narrow metadata uses complete date or complete size");
            Save(v,"photo-viewer-narrow");
            v.ClientSize=originalSize;
            v.HandleKey(Keys.Right);await until(()=>v.Loaded);
            check(v.Current==items[1],"viewer next in frozen history");
            v.HandleKey(Keys.Left);await until(()=>v.Loaded);
            check(v.Current==items[0],"viewer previous");
            for(int i=0;i<7;i++)v.HandleKey(Keys.Add);
            await until(()=>v.Loaded&&v.Decoded.Region.Width<v.Current.DisplayWidth);
            var crop=v.Decoded.Region;var full=items[0];
            using(var original=NativeImage.Read(full,full.Width,full.Height)){
                var a=original.GetPixel(crop.Left+crop.Width/2,crop.Top+crop.Height/2);
                var b=v.Decoded.A.GetPixel(crop.Width/2,crop.Height/2);
                check(a==b&&v.Decoded.A.Width==crop.Width,"zoomed WIC region is pixel exact");
            }
            say($"ROI {crop.Width}x{crop.Height} of {full.Width}x{full.Height}");
            v.HandleKey(Keys.D0);await until(()=>v.Loaded);
            check(v.Decoded.Region==new Rectangle(0,0,full.Width,full.Height),"0 returns to fit");
            testLaunch=null;v.HandleKey(Keys.Control|Keys.Enter);
            check(testRevealed==full.Path&&testLaunch.FileName==Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"explorer.exe")&&
                testLaunch.Arguments=="/select,\""+full.Path+"\""&&!testLaunch.UseShellExecute,"S18-08 Explorer executable and quoted /select target, launch intercepted");
            testLaunch=null;OpenInWindows(full);
            check(testLaunch.FileName==full.Path&&testLaunch.UseShellExecute&&testLaunch.Verb=="open"&&testLaunch.Arguments=="",
                "S18-07 Windows file association and selected file, launch intercepted");
            v.HandleKey(Keys.P);await until(()=>references.ContainsKey(full.Id));
            var pin=references[full.Id];
            check(pin.TopMost&&pin.Width>70&&pin.Height>40,"independent pinned image");
            var initial=pin.Size;
            foreach(var reset in new[]{Keys.D0,Keys.NumPad0}){
                pin.ResizeAt(new Point(pin.Width/2,pin.Height/2),.01);
                check(pin.Size!=initial,"pin resized before "+reset);
                pin.TestKey(reset);
                check(pin.Size==initial,"pin resets to display fit using "+reset);
            }
            v.HandleKey(Keys.P);await until(()=>references.Count==0);
            check(pin.IsDisposed,"pin toggle releases resources");
            v.HandleKey(Keys.Escape);
        }
        using(var v=new PhotoViewer(this,items[0],items[1],files)){
            v.Show(this);await until(()=>v.Loaded);
            check(v.Mode==0&&v.Decoded.B!=null&&v.Decoded.Delta==null&&v.Decoded.Pixels<=ViewerFrame.MaxPair,"two images side by side, lazy differences");
            Save(v,"compare-side");
            check(v.InspectTitleDrag(),"two file names keep the comparison header free for moving its window");
            v.HandleKey(Keys.D2);await until(()=>v.Loaded);
            v.HandleKey(Keys.Right);v.HandleKey(Keys.Right);
            check(v.Split>.59&&v.Mode==1,"overlay divider moved");
            Save(v,"compare-wipe");
            v.TestDivider();
            check(v.Split==.5,"double-click resets divider");
            var saved=v.ClientSize;
            v.ClientSize=new Size(Px(550),Px(525));
            foreach(var edge in new[]{Keys.Left,Keys.Right}){
                for(int i=0;i<24;i++)v.HandleKey(edge);
                check(v.DisplayArea.Contains(v.TestDividerHandle),"divider visible at "+edge+" edge in narrow window");
            }
            v.TestDivider();
            v.ClientSize=saved;
            v.HandleKey(Keys.D3);await until(()=>v.Loaded);
            check(v.Mode==2&&v.Decoded.Delta!=null&&v.Decoded.Changed>0,"comparison reveals changed pixels");
            int old=v.Decoded.Changed,level=v.Level;
            for(int i=0;i<10;i++)v.HandleKey(Keys.Right);
            check(v.Level==level+10&&v.Decoded.Changed<=old,"higher threshold reduces marked area");
            v.HandleKey(Keys.D0);check(v.Mode==2,"0 preserves comparison mode");
            Save(v,"compare-diff");
            var levelButton=(DesktopButton)v.Controls["level"];
            check(levelButton.DropList&&levelButton.Text==T("Порог")+" "+v.Level&&
                  levelButton.AccessibleName==T("Порог различий")+" · "+v.Level,"comparison level uses a drawn chevron and exposes the current value");
            foreach(double factor in new[]{1d,1.5d,1.75d}){
                v.TestScale(factor);
                double geometry=factor*ui.Density;
                var work=Screen.FromHandle(v.Handle).WorkingArea;
                check(v.MinimumSize.Width==Math.Min(work.Width,(int)Math.Round(505*geometry))&&
                      levelButton.Font.Size==ui.PhysicalFont("action",14,factor),"viewer minimum size, action font at "+factor);
                var root=new MenuRow("A",null){children=new List<MenuRow>{new MenuRow("B",()=>{})}};
                using(var menu=CreateMenu(v,new List<MenuRow>{root},geometry,textScale:factor)){
                    var child=(DesktopMenu)((MenuItemView)menu.Items[0]).DropDown;
                    int expectedFont=ui.PhysicalFont("popup",14,factor);
                    check(menu.Font.Size==expectedFont&&child.Font.Size==expectedFont&&
                        menu.Labels.Tracking==ui["tracking"]*factor&&child.Labels.Tracking==menu.Labels.Tracking,
                        "menu and submenu use text scale once at "+factor);
                }
            }
            v.Close();
        }
        using(var f=new ViewerFrame{
            A=new Bitmap(7,1,PixelFormat.Format32bppPArgb),
            B=new Bitmap(7,1,PixelFormat.Format32bppPArgb)}){
            f.A.SetPixel(0,0,Color.FromArgb(0,252,200,10));f.B.SetPixel(0,0,Color.FromArgb(0,5,3,255));
            f.A.SetPixel(1,0,Color.FromArgb(255,10,15,150));f.B.SetPixel(1,0,Color.FromArgb(255,10,15,161));
            f.A.SetPixel(2,0,Color.FromArgb(64,0,0,0));f.B.SetPixel(2,0,Color.FromArgb(102,0,0,0));
            // One SSE2 group plus three scalar pixels. Compare both BGRA paths.
            for(int i=3;i<=6;i+=3){
                f.A.SetPixel(i,0,Color.White);f.B.SetPixel(i,0,Color.White);
            }
            f.Difference(0);check(f.Changed==2,"invisible RGB ignored, opacity counted");
            check(f.Delta.GetPixel(1,0).ToArgb()==Color.FromArgb(255,66,104).ToArgb()&&
                  f.Delta.GetPixel(3,0).ToArgb()==Color.FromArgb(87,87,95).ToArgb()&&
                  f.Delta.GetPixel(3,0)==f.Delta.GetPixel(6,0),"exact BGRA highlight and grayscale across SIMD tail");
            f.Difference(11);check(f.Changed==1,"strict delta boundary");
            f.Difference(38);check(f.Changed==0,"all deltas at or below threshold");
        }
        var field=new Rectangle(0,0,16000,6000);
        foreach(bool pair in new[]{false,true}){
            var raster=ViewerFrame.RasterSize(field,1,pair);
            check(raster.Width*raster.Height<=(pair?ViewerFrame.MaxPair:ViewerFrame.MaxSingle),"96 MP fit is capped for "+(pair?"comparison":"one image"));
        }
        check(OwnedForms.Length==0,"viewers and pin windows closed");
    }
 }
}
#endif
