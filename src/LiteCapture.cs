// Windows worker. Created on demand. Consecutive selections may reuse one idle session.
using System;
using System.IO;
using System.Text;
using System.Globalization;
using System.Runtime.InteropServices;
using ShareX.ScreenCaptureLib;
using ShareX.HelpersLib;
using SkiaSharp;

internal static partial class LiteCapture {
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode)] static extern uint GetPrivateProfileString(string section,string key,string def,StringBuilder buf,uint size,string filename);
    [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr ctx);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int MessageBox(IntPtr w,string msg,string title,uint flags);
    static string root=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"ShareY");
    static string Pref(string name,string def) {
        if(name=="Language"&&!testing){
            var lang=System.Globalization.CultureInfo.CurrentUICulture.TwoLetterISOLanguageName;
            def=lang=="zh"?"zh-CN":lang=="ru"||lang=="de"||lang=="es"||lang=="fr"?lang:"en";
        }
        var buf=new StringBuilder(1024);
        GetPrivateProfileString("Lite",name,def,buf,1024,Path.Combine(root,"settings.ini"));
        return buf.ToString();
    }
    static int Number(string key,int def,int min,int max) => int.TryParse(Pref(key,def.ToString()),out var n)?Math.Clamp(n,min,max):def;
    static bool Flag(string name,bool def=true)=> Number(name,def?1:0,0,1)==1;
    [DllImport("user32.dll",ExactSpelling=true)] static extern bool PostMessageW(IntPtr window,uint message,UIntPtr wParam,IntPtr lParam);
    static IntPtr trayWindow;
    static void CaptureChime(){
        // The tray checks the sender PID and the user's sound preference. Never delay worker exit.
        if(!testing&&trayWindow!=IntPtr.Zero)
            PostMessageW(trayWindow,0x8000+91,(UIntPtr)(uint)Environment.ProcessId,IntPtr.Zero);
    }
    static string Folder() {
        string folder=Pref("Folder","");
        if(!Path.IsPathFullyQualified(folder)) folder=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyPictures),"Screenshots");
        return folder;
    }
    [StructLayout(LayoutKind.Sequential)]
    struct Counters {
        public uint cb,faults;
        public ulong peakws,ws,pagedPeak,paged,npPeak,np,swap,peakSwap,commit,privatews,shared;
    }
    [DllImport("kernel32.dll")] static extern bool K32GetProcessMemoryInfo(IntPtr p,out Counters info,int size);
    static void Report(string step){
        if(testing&&K32GetProcessMemoryInfo(new IntPtr(-1),out var c,Marshal.SizeOf<Counters>()))
            Trace(string.Format(CultureInfo.InvariantCulture,"{0,-12} privateRAM={1:F1} commit={2:F1} totalRAM={3:F1} peakTotalRAM={4:F1} managed={5:F1} t={6}",step,c.privatews/1048576d,c.commit/1048576d,c.ws/1048576d,c.peakws/1048576d,GC.GetTotalMemory(false)/1048576d,Environment.TickCount64-start));
    }
    static int exceptions;
    static long start=Environment.TickCount64;
    static bool testing;
    static int failed;
    static string mode;
    static IntPtr foreground;
    static readonly string testlog=Path.GetFullPath("engine-test.log");
    static void Trace(string s) { if(testing) File.AppendAllText(testlog,s+Environment.NewLine); }
    static void Fail(Exception e) {
        failed=1;
        if(testing) Trace(e.ToString()); else MessageBox(IntPtr.Zero,LiteMessages.Localized(e.GetBaseException().Message,Pref("Language","ru")),"ShareY",0x30);
    }
    static HdrCamera Camera()=>new HdrCamera();
    // Both real captures and the settings sample use the same encoders and
    // the same decimal-kilobyte cutoff. The sample never invokes Save.
    static bool EncodeShot(SKBitmap image,MemoryStream stream,int fmt,int threshold,int quality,int compression) {
        if(fmt!=1){
            var enc=new SKPngEncoderOptions(SKPngEncoderFilterFlags.AllFilters,compression);
            if(!SkiaImageHelpers.SavePNG(image,stream,PNGBitDepth.Default,long.MaxValue,enc)||stream.Length==0)
                throw new IOException("Не удалось записать PNG.");
        }
        bool jpeg=fmt==1||(fmt==2&&stream.Length>threshold*1000L);
        if(jpeg){
            stream.SetLength(0);
            SkiaImageHelpers.SaveJPEG(image,stream,quality,SKJpegEncoderDownsample.Downsample420);
            if(stream.Length==0) throw new IOException("Не удалось записать JPEG.");
        }
        return jpeg;
    }
    static string Save(SKBitmap image,string folder,string process,int fmt,int threshold) {
        using var stream=new MemoryStream();
        bool jpeg=EncodeShot(image,stream,fmt,threshold,fmt==0?100:Number("Quality",100,1,100),fmt==1?1:Number("Compression",1,0,9));
        return WriteShot(folder,process,jpeg?".jpg":".png",stream.WriteTo);
    }
    static string ProcessName(IntPtr h){
        try { var win=new ShareX.HelpersLib.WindowInfo(h); return string.IsNullOrWhiteSpace(win.Text)?null:win.ProcessName; } catch {return null;}
    }
    static int ExportPercent()=>Number("ExportScale",100,100,800);
    static int WholePercent()=>Flag("ScaleAll",false)?ExportPercent():100;
    static void Finish(SKBitmap image,string process,int percent=100,bool transparentCrop=false){
        if(image==null||image.IsEmpty) throw new InvalidOperationException("Не удалось получить изображение.");
        // Only the final, cropped and redacted pixels enter the resampler.
        bool save=Flag("Save"),copy=Flag("Copy");
        int format=transparentCrop?0:Number("Format",2,0,2);
        if(percent>100){
            FinishEnlarged(image,process,percent,Number("ExportFilter",0,0,3),save,copy,format);
            return;
        }
        FinishReady(image,process,save,copy,format);
    }
    static void FinishReady(SKBitmap image,string process,bool save,bool copy,int format,Action<SKBitmap,SKData,bool> writer=null){
        Exception issue=null;
        if(save)try{Save(image,Folder(),process,format,Number("Threshold",2048,1,100000));}catch(Exception e){issue=e;}
        int flags=AfterFlags;
        bool expires=copy&&(flags&2)!=0,preview=(flags&1)!=0;
        SKData png=null;
        try{
            if(copy)try{
                if(expires)png=image.Encode(SKEncodedImageFormat.Png,100)??throw new IOException("Не удалось записать PNG.");
                (writer??CopyResult)(image,png,expires);
            }catch(Exception e){issue??=e;}
            if(issue!=null)throw issue;
            if(preview&&(save||copy)){
                png??=image.Encode(SKEncodedImageFormat.Png,100)??throw new IOException("Не удалось записать PNG.");
                PublishPreview(image,png);
            }
        }finally{png?.Dispose();}
        CaptureChime();
    }
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode)]
    static extern IntPtr CreateFileMappingW(IntPtr file,IntPtr sa,uint protection,uint hi,uint lo,string name);
    [STAThread] static int Main(string[] args) {
        if(args.Length==3&&(args[0]=="--movie-trim"||args[0]=="--movie-recover"))return MovieTools.Run(args);
        if(args.Length==4&&args[0]=="--gallery-job")return GalleryJob.Run(args);
        if(args.Length==1&&args[0]=="--deliver")return Upload.Drain();
        if(args.Length>0&&args[0]=="--storage")return Upload.Settings(args);
        if(args.Length>0&&(args[0]=="--ocr"||args[0]=="--ocr-test"))return LocalOcr.Run(args);
        if(args.Length>0&&args[0]=="--format-preview")return FormatPreview(args);
        if(SourceCommand(args)){
            SetProcessDpiAwarenessContext(new IntPtr(-4));
            return SourceMain(args);
        }
        if(args.Length>0&&args[0]=="--make-icons")return IconCompiler.Run(args);
        if(args.Length==1&&args[0]=="--export-test")return CheckExports();
        if(args.Length>0&&(args[0]=="session"||args[0]=="--session-test")){
            SetProcessDpiAwarenessContext(new IntPtr(-4));return SessionMain(args);
        }
        return OtherCommand(args);
    }
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.NoInlining)]
    static int OtherCommand(string[] args) {
        if(args.Length<1||args.Length>3)return 2;
        mode=args[0];testing=mode=="--self-test"||mode=="--surface-test";
        if(!testing&&args.Length>=2){
            if(!ulong.TryParse(args[1],NumberStyles.None,CultureInfo.InvariantCulture,out var hwnd))return 2;
            trayWindow=new IntPtr(unchecked((long)hwnd));
        }
        if(testing){root=Path.GetFullPath("engine-test"); File.WriteAllText(testlog,"LiteCapture test\n");
            AppDomain.CurrentDomain.FirstChanceException+=(s,e)=>{
                if(System.Threading.Interlocked.Increment(ref exceptions)<6) Trace("FirstChance "+e.Exception.GetType().Name+" "+e.Exception.Message);
            };}
        try {
            SetProcessDpiAwarenessContext(new IntPtr(-4));
            Report("runtime");
            if(!testing){
                foreground=GetForegroundWindow();
                if(args.Length==3&&ulong.TryParse(args[2],NumberStyles.None,CultureInfo.InvariantCulture,out var target)&&target!=0)
                    foreground=new IntPtr(unchecked((long)target));
            }
            if(testing){
                // Actually resolve desktop services. Preparing methods cannot detect lazy dependencies.
                var desktop=HdrCamera.DesktopBounds();
                var active=HdrCamera.ActiveBounds();
                if(desktop.IsEmpty||active.IsEmpty)throw new IOException("Missing screen bounds");
                if(mode=="--self-test"){
                    // Exercise the old path too. It remains necessary for window capture.
                    if(CaptureHelpers.GetScreenBounds()!=desktop||HdrCamera.DesktopBounds(new System.Drawing.Rectangle(0,0,1,1))!=desktop)
                        throw new IOException("Desktop bounds mismatch");
                    var legacy=CaptureHelpers.GetActiveScreenBounds();
                    if(active==HdrCamera.ActiveBounds()&&legacy!=active)throw new IOException("Active monitor mismatch");
                    Trace("Native and ShareX screen bounds OK");
                }
                Report("bounds");
                if(mode=="--surface-test"){
                    // Explicit integration probe. Never save, log or copy any actual screen pixels.
                    using(var frame=Camera().CaptureFullscreen(desktop)){
                        if(frame==null||frame.Width!=desktop.Width||frame.Height!=desktop.Height)throw new IOException("Region source size");
                        Trace("Full frame for area selection OK");Report("fullscreen");
                    }
                    using(var screen=Camera().CaptureActiveMonitor()){
                        if(screen==null||screen.IsEmpty||(active==HdrCamera.ActiveBounds()&&
                            (active.Width!=screen.Width||active.Height!=screen.Height)))throw new IOException("Monitor capture");
                        Trace("Monitor capture OK");Report("monitor");
                    }
                }
                Report("disposed");
                using var sample=new SKBitmap(96,64);
                sample.Erase(SKColors.CornflowerBlue);
                using var data=new MemoryStream();
                foreach(int format in new[]{0,1}){
                    data.SetLength(0);
                    EncodeShot(sample,data,format,100,90,3);
                    using var decoded=SKBitmap.Decode(data.ToArray());
                    if(decoded?.Width!=96||decoded.Height!=64)throw new IOException("Encoder test");
                }
                Report("PNG + JPEG OK");
            }else if(mode=="window"||mode=="monitor"){
                using var image=mode=="window"?Camera().CaptureWindow(foreground):Camera().CaptureActiveMonitor();
                Finish(image,ProcessName(foreground),WholePercent());
            }else return 2;
        } catch(Exception ex) {Fail(ex);}
        return failed;
    }
}

