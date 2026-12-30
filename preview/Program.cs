using System;
using System.Collections.Generic;
using System.Windows.Forms;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
using System.Linq;
[assembly: System.Reflection.AssemblyVersion("1.0.0.0")]
[assembly: System.Reflection.AssemblyInformationalVersion("1.0.0")]

namespace ShareYPreview {
  internal enum Op { Action=1, Apply, Editor=4, Ocr, Pause, Stop, Discard, Settings, Folder, Exit, Startup, Expiry, Colors, Storage, Profile, Sample, Hdr, SystemInfo, Transfer, Bar, Look }
  internal enum Event { Ready=1, Show, Config, Done, File, Color, Record, Error, Closed, Copied, Applied, MemoryClip, Expiry, Colors, Storage, Profile, Sample, Hdr, SystemInfo, Transfer, Bar, Look, EditSaved, Status, ClipExpired }
  internal static partial class Program {
    internal const string Caption="ShareY";
    internal static readonly string DisplayVersion=typeof(Program).Assembly.GetName().Version.ToString(3);
    internal static readonly string Home=AppDomain.CurrentDomain.BaseDirectory;
    internal static readonly string Profile=Path.Combine(Home,"Data");
    internal static string Ini {get;private set;}
    internal static string StartPage;
    internal static bool Quiet=false,TrayOnly;
    internal static int Conflicts,Flags;
    private static int exitCode;
    private static readonly ManualResetEvent started=new ManualResetEvent(false);
    private static readonly object gate=new object();
    private static Shell shell;
    private static bool ended;
    private static readonly List<Action<Shell>> queue=new List<Action<Shell>>();
    [UnmanagedFunctionPointer(CallingConvention.Winapi)]
    private delegate void Notify(Event kind,int a,int b,IntPtr text);
    private static readonly Notify sink=Receive;
    [DllImport("ShareY.Core.dll",CallingConvention=CallingConvention.Winapi,CharSet=CharSet.Unicode,ExactSpelling=true)]
    private static extern int PV_Start(Notify sink,string args,bool quiet);
    [DllImport("ShareY.Core.dll",CallingConvention=CallingConvention.Winapi,CharSet=CharSet.Unicode,ExactSpelling=true)]
    private static extern bool PV_Send(Op op,int a,int b,IntPtr handle,string text);
    [DllImport("ShareY.Core.dll",ExactSpelling=true)]
    private static extern bool PV_WatchClip(uint sequence);
    [DllImport("shell32.dll",CharSet=CharSet.Unicode,ExactSpelling=true)]
    private static extern int SetCurrentProcessExplicitAppUserModelID(string id);
    [DllImport("kernel32.dll",SetLastError=true)]
    private static extern bool SetDefaultDllDirectories(uint flags);
    internal static bool Send(Op op,int a=0,int b=0,IntPtr handle=default,string text=null){
        return PV_Send(op,a,b,handle,text??"");
    }
    private static bool Post(Action<Shell> action){
        lock(gate){
            if(shell==null){
                if(!ended){queue.Add(action);Monitor.PulseAll(gate);}
                return !ended;
            }
            Shell form=shell;
            if(form.IsDisposed||!form.IsHandleCreated)return false;
            form.BeginInvoke(new Action(()=>{if(!form.IsDisposed) action(form);}));
            return true;
        }
    }
    // Called under gate. Queue one notification, never a delegate closing
    // over each 64 MiB PNG while the UI thread is in a dialog or busy.
    private sealed class PendingImage {
        private byte[] data;
        private uint version;
        private DateTime received;
        internal bool Waiting=>data!=null;
#if PREVIEW_TEST
        internal byte[] ProbeBytes=>data;
#endif
        internal void Receive(IntPtr source,int length,uint sequence){
            // Only reuse a buffer we still own. A pending image with the
            // same length can be overwritten in full before delivery.
            if(data!=null&&data.Length!=length)Clear();
            if(data==null)data=new byte[length];
            try{received=DateTime.Now;Marshal.Copy(source,data,0,length);version=sequence;}
            catch{Clear();throw;}
        }
        internal void Expire(uint sequence){if(sequence==version)Clear();}
        internal void Clear(){
            if(data!=null)Array.Clear(data,0,data.Length);
            data=null;version=0;received=default;
        }
        internal byte[] Take(out uint sequence,out DateTime captured){
            var bytes=data;sequence=version;captured=received;
            data=null;version=0;received=default;
            return bytes;
        }
    }
    private static readonly PendingImage pendingImage=new PendingImage();
    private static bool deliveryQueued;
    private static uint dormantCopy;
    private static string dormantPath;
    // Under gate. One dispatch can still carry a newer replacement.
    private static void DispatchImage(){
        if(deliveryQueued||!pendingImage.Waiting)return;
        try{deliveryQueued=Post(DeliverImage);}
        finally{if(!deliveryQueued)pendingImage.Clear();}
    }
    private static void DeliverImage(Shell form){
        byte[] image;uint version;DateTime captured;
        lock(gate){deliveryQueued=false;image=pendingImage.Take(out version,out captured);}
        if(image!=null)form.FromMemory(image,version,captured);
    }
    [DllImport("user32.dll")] private static extern uint GetClipboardSequenceNumber();
    private static bool HoldUntilOpen(uint version){
        if(!TrayOnly||shell!=null||queue.Count!=0||ended||version==0)return false;
#if PREVIEW_TEST
        if(Quiet)return AllowDormantProbe;
#endif
        return PV_WatchClip(version);
    }
    private static void QueueImage(IntPtr raw,int length,uint version){
        if(raw==IntPtr.Zero||length<33||length>64*1024*1024||version==0||
           (!Quiet&&GetClipboardSequenceNumber()!=version))return;
        lock(gate){
            if(ended)return;
            pendingImage.Receive(raw,length,version);
            dormantPath=null;dormantCopy=0;
            if(!Quiet&&GetClipboardSequenceNumber()!=version){pendingImage.Clear();return;}
            if(!HoldUntilOpen(version))DispatchImage();
        }
    }
    // Prior to opening a window the native tray already owns the latest
    // saved paths and the recording panel. Keep just the live recording
    // state so the first window is correct even when a recording is paused.
    private static int dormantRecord=-1,dormantTime;
    private static string dormantDetails;
    private static bool DeferTray(Event kind,int a,int b,IntPtr raw){
        if(!TrayOnly)return false;
        lock(gate){
            if(shell!=null||queue.Count!=0)return false;
            switch(kind){
                case Event.File:
                    if(a!=0||b==0)return true;
                    if(!HoldUntilOpen(unchecked((uint)b)))return false;
                    pendingImage.Clear();
                    dormantPath=Marshal.PtrToStringUni(raw);
                    dormantCopy=unchecked((uint)b);
                    return true;
                case Event.Copied:case Event.Status:return true;
                case Event.Color:return b==0;
                case Event.Config:Conflicts=a;Flags=b;return true;
                case Event.Done:Flags=(Flags&~1)|(a!=0?1:0);return true;
                case Event.Record:
                    dormantRecord=a;dormantTime=b;
                    dormantDetails=a<0?null:Marshal.PtrToStringUni(raw);
                    return true;
                default:return false;
            }
        }
    }
    private static void Receive(Event kind,int a,int b,IntPtr raw){
        try{
            if(kind==Event.ClipExpired){
                lock(gate){
                    uint expired=unchecked((uint)b);
                    pendingImage.Expire(expired);
                    if(dormantCopy==expired){dormantPath=null;dormantCopy=0;}
                }
                return;
            }
            if(DeferTray(kind,a,b,raw))return;
            // A passive confirmation should never create the desktop UI.
            if(kind==Event.Status||kind==Event.Color&&b==0){
                lock(gate){if(shell==null)return;}
            }
            if(kind==Event.MemoryClip){
                QueueImage(raw,a,unchecked((uint)b));
                return;
            }
            string text=Marshal.PtrToStringUni(raw)??"";
            if(kind==Event.Ready){
                Ini=text;Conflicts=a;Flags=b;started.Set();return;
            }
            Post(s=>s.OnNative(kind,a,b,text));
        }catch(Exception e){Log(e);}
    }
    private static void Core(){
#if PREVIEW_TEST
        if(Quiet)ProbeStack();
#endif
        try {exitCode=PV_Start(sink,TrayOnly?"--tray":StartPage=="label"?"--capture":"--"+StartPage,Quiet);}
        catch(Exception ex){Log(ex);exitCode=70;}
        finally{
            lock(gate){ended=true;pendingImage.Clear();dormantPath=null;dormantCopy=0;Monitor.PulseAll(gate);}
            started.Set();
            if(Ini!=null)try { Post(s=>s.Finish()); } catch(InvalidOperationException){}
        }
    }
    internal static void Log(Exception e){
        try{
            string file=Path.Combine(Profile,"Preview.log");
            if(File.Exists(file)&&new FileInfo(file).Length>150000)File.WriteAllText(file,"");
            // Omit paths, titles, OCR and clipboard contents from the log.
            File.AppendAllText(file,DateTime.Now.ToString("s")+" "+e.GetType().Name+" "+e.HResult.ToString("X")+" "+e.StackTrace+Environment.NewLine);
#if PREVIEW_TEST
            if(Quiet)File.AppendAllText(Path.Combine(Profile,"qa-errors.txt"),e.ToString()+"\n");
#endif
        }catch{}
    }
    private static string LaunchWarning(){
        const string message="Не удалось запустить ShareY. Распакуйте программу целиком в папку с правом записи.";
        try{
            int language=Array.IndexOf(new[]{"ru","en","de","es","fr","zh"},System.Globalization.CultureInfo.CurrentUICulture.TwoLetterISOLanguageName);
            return Shell.ColdLabel(message,language<0?1:language);
        }catch{return message;}
    }
    internal static void Failure(string text){
        if(!Quiet)MessageBox.Show(text,Caption,MessageBoxButtons.OK,MessageBoxIcon.Warning);
    }
    // Reconstruct only the supported worker arguments. Never forward the raw
    // command line to the Win32 message loop.
    internal static string Worker(string[] args,out long source,out long version){
        source=version=0;
        if(args.Length==1){
            switch(args[0]){
                case "--project":case "--pdf":
                case "--render-tab":case "--render-page":return args[0];
#if PREVIEW_TEST
                case "--render-fixture":case "--render-cancel":case "--render-mark":return args[0];
#endif
            }
            string path=args[0];
            if(path.Length>7&&path.Length<258&&path.EndsWith(".sharey",StringComparison.OrdinalIgnoreCase)
               &&!path.StartsWith("-")&&path.IndexOfAny(Path.GetInvalidPathChars())<0&&File.Exists(path)){
                path=Path.GetFullPath(path);
                if(path.Length<258)return "\""+path+"\"";
            }
        }
        if((args.Length==4||(args.Length==5||args.Length==7)&&(args[4]=="0"||args[4]=="1"||args[4]=="2"))&&args[0]=="--edit-shot"&&ulong.TryParse(args[1],out var h)&&h>0&&
           uint.TryParse(args[2],out var offset)&&offset<=960*560*4&&uint.TryParse(args[3],out var n)&&n>=33&&n<=256*1024*1024){
            if(args.Length==7&&(!long.TryParse(args[5],out source)||source<0||source>1L<<52||
                !long.TryParse(args[6],out version)||version<0||version>DateTime.MaxValue.Ticks||(source==0)!=(version==0)))return null;
            return $"--edit-shot {h} {offset} {n}"+(args.Length>=5?" "+args[4]:"");
        }
        return null;
    }
    private static void InitForms(){
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
    }
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.NoInlining)]
    private static void RunWindow(){
        Application.ThreadException+=(s,e)=>{Log(e.Exception);if(shell!=null)shell.Warn(shell.T("Не удалось завершить действие. Попробуйте ещё раз."));};
        using(var form=new Shell()){
            IntPtr h=form.Handle;
            // Begin first so a queued Show can use the restored destinations.
            form.BeginInvoke(new Action(()=>{
                try{
                    if(dormantRecord>=0)form.OnNative(Event.Record,dormantRecord,dormantTime,dormantDetails);
                    dormantDetails=null;
                    form.Begin();
                }
                catch(Exception ex){
                    // An incomplete installation must not leave a tray with
                    // no usable window or a test waiting for its first frame.
                    Log(ex);
                    try{Failure(LaunchWarning());}finally{Send(Op.Exit);}
                }
            }));
            lock(gate){
                if(ended)return;
                shell=form;
                if(dormantPath!=null){
                    string path=dormantPath;
                    uint version=dormantCopy;
                    dormantPath=null;dormantCopy=0;
                    Post(s=>s.ResumeClipboard(version,path));
                }
                DispatchImage();
                foreach(var pending in queue)Post(pending);
                queue.Clear();
            }
            Application.Run();
            lock(gate)shell=null;
        }
    }
    [STAThread]
    private static int Main(string[] args){
        string option=args.FirstOrDefault()??"";
        try{
            if(!SetDefaultDllDirectories(0x1000))throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
            SetCurrentProcessExplicitAppUserModelID("ShareY.Preview.Portable.4"
#if PREVIEW_TEST
                +".QA"
#endif
            );
            Directory.SetCurrentDirectory(Home);
            Directory.CreateDirectory(Profile);
            TrayOnly=option=="--tray";
            if(!TrayOnly)InitForms();
            if(args.Length==1&&option=="--media-pipe")return Shell.MediaMain();
#if PREVIEW_TEST
            if(args.Length==1&&option=="--media-fixture"){Quiet=true;return Shell.MediaMain();}
#endif
            var worker=Worker(args,out var source,out var version);
            if(worker!=null){
                // A standalone editor never owns the tray. Only a saved PNG
                // from a known local source can publish a relationship.
                Notify saved=null;
                if(source!=0)saved=(kind,a,b,p)=>{
                    if(kind==Event.EditSaved&&p!=IntPtr.Zero)ImageLinks.Save(source,version,Marshal.PtrToStringUni(p));
                };
                return PV_Start(saved,worker,false);
            }
#if PREVIEW_TEST
            Quiet=option=="--smoke";
            if(Quiet&&Environment.GetEnvironmentVariable("SHAREY_QA_CLIP")=="1")ProbeInbox();
#endif
            StartPage=option=="--record"?"record":option=="--gallery"?"gallery":option=="--settings"?"settings":
                option=="--browser-setup"||option=="--browser"?"browser":"label";
            // Match the x64 executable's grow-on-demand stack used by
            // the standalone editor. An explicit size commits that entire
            // allocation here, even when the STA is idle in the tray.
            var core=new Thread(Core){Name="ShareY Win32",IsBackground=false};
            core.SetApartmentState(ApartmentState.STA);core.Start();
            started.WaitOne();
            if(Ini==null){
                if(exitCode!=0)Failure(LaunchWarning()+" ("+exitCode+")");
                return exitCode;
            }
            if(TrayOnly){
                // The native STA already pumps the tray, hotkeys and capture.
                // No shell, hidden window, directory watcher or polling timer
                // until that STA has actual work for the managed UI.
                lock(gate){
                    while(!ended&&queue.Count==0)Monitor.Wait(gate);
                    if(ended)return exitCode;
                }
                InitForms();
            }
            RunWindow();
            if(!ended)Send(Op.Exit);
            core.Join();
            return exitCode;
        }catch(Exception e){
            Log(e);
            if(Ini!=null)try{Send(Op.Exit);}catch{}
            Failure(LaunchWarning()+"\n"+e.Message);
            return 72;
        }
    }
  }
}
