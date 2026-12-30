using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using System.Drawing;
using System.Windows.Forms;
using System.Runtime.InteropServices;
namespace ShareYPreview {
 internal sealed partial class Shell : Form {
    private readonly Catalog catalog=new Catalog();
    private bool ready,closing,restoreAfterAction,allowShow,initialMax;
    private string lastSaved,clipboardFile;
    private uint clipboardSequence;

    private string Geometry=>Path.Combine(Program.Profile,"window.txt");
    private int conflicts=Program.Conflicts,flags=Program.Flags;
    private Dictionary<string,string> config;
    private readonly Timer refreshTimer=new Timer{Interval=425},activationTimer=new Timer{Interval=150};
    private readonly List<FileSystemWatcher> watchers=new List<FileSystemWatcher>();
    private bool refreshActive,refreshNext,skipActivation;
    private readonly IntPtr firstTarget=GetForegroundWindow();
    private int recordState=-1,recordTime;
    private bool paused,recordGif;
    private bool recording;
    [DllImport("user32.dll")] private static extern uint GetClipboardSequenceNumber();
    [DllImport("user32.dll")] private static extern bool ReleaseCapture();
    [DllImport("user32.dll")] private static extern IntPtr SendMessage(IntPtr h,int m,IntPtr a,IntPtr b);
    [DllImport("user32.dll")] private static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] private static extern IntPtr GetForegroundWindow();
    [DllImport("dwmapi.dll")] private static extern int DwmFlush();
    [DllImport("user32.dll")] private static extern uint GetDpiForWindow(IntPtr h);
    [StructLayout(LayoutKind.Sequential)] private struct MouseTracking {internal int size,flags;internal IntPtr window;internal int delay;}
    [DllImport("user32.dll")] private static extern bool TrackMouseEvent(ref MouseTracking tracking);
    private int ScalePx(int n)=>IsHandleCreated?(int)Math.Round(n*GetDpiForWindow(Handle)/96d):n;
    internal Shell(){
        SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.ResizeRedraw,true);
        Text=Program.Caption;BackColor=Color.FromArgb(25,26,34);
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        AutoScaleMode=AutoScaleMode.None;FormBorderStyle=FormBorderStyle.None;
        MaximizeBox=MinimizeBox=true;
        StartPosition=FormStartPosition.Manual;
        ShowInTaskbar=!Program.Quiet;
        if(Program.Quiet)Opacity=0;
        Rectangle wa=Screen.FromPoint(Cursor.Position).WorkingArea;
        double factor;
        using(Graphics g=Graphics.FromHwnd(IntPtr.Zero))factor=g.DpiX/96.0;
        int w=Math.Min((int)(1176*factor),wa.Width-36);
        int h=Math.Min((int)(790*factor),wa.Height-36);
        Bounds=new Rectangle(wa.Left+(wa.Width-w)/2,wa.Top+(wa.Height-h)/2,w,h);
        if(!Program.Quiet)RestoreGeometry();
        refreshTimer.Tick+=(s,e)=>{refreshTimer.Stop();RefreshFiles();};
        activationTimer.Tick+=(s,e)=>{
            activationTimer.Stop();
            if(ready&&Visible&&!closing) {
                CheckClipboard();
                // Keep capture targets current for shortcuts, but the gallery
                // does not draw them. A config or clipboard change invalidates itself.
                SendTargets(!GalleryScope);
                Program.Send(Op.Settings);RefreshDelivery();
            }
        };
        Activated+=(s,e)=>{
            if(!ready||skipActivation)return;
            activationTimer.Stop();activationTimer.Start();
        };
        Resize+=(s,e)=>{if(ready){LayoutSearch();Invalidate();}};
        SystemEventsSubscribe();
    }
    protected override CreateParams CreateParams{
        get{
            var cp=base.CreateParams;
            cp.Style|=0x40000|0x10000|0x20000|0x80000; // native resize, Snap and system menu
            if(Program.Quiet)cp.ExStyle|=0x08000000;
            return cp;
        }
    }
    protected override bool ShowWithoutActivation=>Program.Quiet;
    protected override void OnHandleCreated(EventArgs e){
        base.OnHandleCreated(e);
        StyleWindow(Handle,false);SetMinimum();
        // USER32 removes the registration together with the previous HWND.
        if(clipboardSequence!=0){listening=false;WatchClipboard();}
    }
    [StructLayout(LayoutKind.Sequential)]
    struct Limits { public Point reserved,size,pos,min,max; }
    protected override void WndProc(ref Message m){
        if(m.Msg==0x003D&&AnswerClient(ref m))return; // WM_GETOBJECT
        if(m.Msg==0x83){m.Result=IntPtr.Zero;return;} // WM_NCCALCSIZE
        // This window owns every pixel of the resize frame. Keep normal
        // activation semantics, but never let DefWindowProc paint a second
        // system frame over the inactive client.
        if(m.Msg==0x85){m.Result=IntPtr.Zero;return;} // WM_NCPAINT
        if(m.Msg==0x86&&WindowState!=FormWindowState.Minimized){
            m.LParam=new IntPtr(-1);base.WndProc(ref m);return; // WM_NCACTIVATE
        }
        if(m.Msg==0x24&&m.LParam!=IntPtr.Zero){
            base.WndProc(ref m);
            var box=Marshal.PtrToStructure<Limits>(m.LParam);
            var screen=Screen.FromHandle(m.HWnd);
            var r=screen.WorkingArea;
            box.pos=new Point(r.Left-screen.Bounds.Left,r.Top-screen.Bounds.Top);
            box.size=new Point(r.Width,r.Height);
            Marshal.StructureToPtr(box,m.LParam,false);
            return;
        }
        if(m.Msg==0x84&&ready){
            var hit=PointToClient(new Point(unchecked((short)m.LParam.ToInt64()),unchecked((short)(m.LParam.ToInt64()>>16))));
            int edge=FrameHit(hit);
            if(edge!=0){m.Result=(IntPtr)edge;return;}
        }
        if(ready&&m.WParam==(IntPtr)9){
            if(m.Msg==0xA0&&hoverId!="max"){ // WM_NCMOUSEMOVE, HTMAXBUTTON
                var tracking=new MouseTracking{size=Marshal.SizeOf<MouseTracking>(),flags=0x12,window=m.HWnd};
                TrackMouseEvent(ref tracking);
                ChangeHover(spots.Find(s=>s.id=="max"));
            }
            if(m.Msg==0xA1||m.Msg==0xA3){ // normal client mouse-up after capture
                CancelHint();
                keyFocus=false;focusId=pressed="max";Capture=true;
                DirtySpot(spots.Find(s=>s.id=="max"));m.Result=IntPtr.Zero;return;
            }
        }
        if(m.Msg==0x02A2&&hoverId=="max"&&!Capture)ChangeHover(null); // WM_NCMOUSELEAVE
        if(m.Msg==6&&(m.WParam.ToInt64()&65535)!=0)Remember(m.LParam);
        if((m.Msg==0x1a||m.Msg==0x031A)&&ready)SyncSystemPalette(SystemDay);
        if(m.Msg==0x031D){CheckClipboard();return;}
        if(m.Msg==0x0312&&closing)return;
        if(m.Msg==0x0312&&Program.Quiet)return;
        base.WndProc(ref m);
        if(m.Msg==0x02e0||m.Msg==0x0232||m.Msg==0x007E)SetMinimum();
    }
    private void Frame(string command,int edge){
        switch(command){
            case "min":WindowState=FormWindowState.Minimized;break;
            case "max":WindowState=WindowState==FormWindowState.Maximized?FormWindowState.Normal:FormWindowState.Maximized;break;
            case "close":Close();break;
            case "quit":Program.Send(Op.Exit);break;
            case "move":
            case "size":
                if(command=="size"&&(edge<10||edge>17||WindowState==FormWindowState.Maximized))return;
                ReleaseCapture();
                var p=Cursor.Position;
                SendMessage(Handle,0xA1,(IntPtr)(command=="move"?2:edge),(IntPtr)((p.X&65535)|((p.Y&65535)<<16)));break;
        }
    }
    private static Rectangle FitToWorkArea(Rectangle rect,Rectangle area,Rectangle fallback){
        if(!area.IntersectsWith(rect))return fallback;
        rect.Width=Math.Min(rect.Width,area.Width);rect.Height=Math.Min(rect.Height,area.Height);
        rect.X=Math.Max(area.Left,Math.Min(rect.X,area.Right-rect.Width));
        rect.Y=Math.Max(area.Top,Math.Min(rect.Y,area.Bottom-rect.Height));
        return rect;
    }
    private void RestoreGeometry(){
        try{
            if(!File.Exists(Geometry))return;
            var v=File.ReadAllText(Geometry).Split(',').Select(int.Parse).ToArray();
            if(v.Length!=5||v[2]<530||v[3]<400)return;
            var rect=new Rectangle(v[0],v[1],v[2],v[3]);
            var area=Screen.FromRectangle(rect).WorkingArea;
            Bounds=FitToWorkArea(rect,area,Bounds);initialMax=v[4]==1;
        }catch(Exception e){Program.Log(e);}
    }
    private void SaveGeometry(){
        if(Program.Quiet||!IsHandleCreated||!allowShow)return;
        try{
            var r=trialBounds??(WindowState==FormWindowState.Normal?Bounds:RestoreBounds);
            if(r.Width>0&&r.Height>0)File.WriteAllText(Geometry,string.Join(",",r.Left,r.Top,r.Width,r.Height,WindowState==FormWindowState.Maximized?1:0));
        }catch(Exception e){Program.Log(e);}
    }
    private string page=Program.StartPage;
    internal void Begin(){
        Remember(firstTarget);LoadPicked();
#if PREVIEW_TEST
        if(Program.Quiet&&Program.TrayProbePassed)ResumeClipboard(fakeSequence,"synthetic-tray.png");
#endif
        if(!Program.TrayOnly)Open();
#if PREVIEW_TEST
        if(Program.Quiet)BeginInvoke(new Action(Smoke));
#endif
    }
    private void Open(){
        if(closing)return;
        CancelIdleViews();
        allowShow=true;
        if(!ready){
            LoadOptions();
            Mount();
            ready=true;
            Configure();
            BeginLook();
            RefreshWatch();
            RefreshFiles(true,reopening:true);
            if(page=="settings")QuerySystem();
            if(page=="region")RequestTools();
            if(page=="colors")QueryColorPage();
            if(outputDraft!=null)UpdateSpecimen();
            else if(page=="format")BeginFormat(false);
            FindSessions();RefreshDelivery();
        }
        if(initialMax){WindowState=FormWindowState.Maximized;initialMax=false;}
        if(WindowState==FormWindowState.Minimized)WindowState=FormWindowState.Normal;
        Show();
        if(page=="browser")Navigate("browser",false);
        if(!Program.Quiet){Activate();SetForegroundWindow(Handle);}
        if(draft.Length>0)StartSearch();
        SendTargets(!GalleryScope);Program.Send(Op.Settings);
    }
    protected override void OnFormClosing(FormClosingEventArgs e){
        if(!closing&&e.CloseReason==CloseReason.UserClosing){e.Cancel=true;ToTray();return;}
        SaveGeometry();
        if(!closing)Program.Send(Op.Exit);
        base.OnFormClosing(e);
    }
    private Timer idleViews;
    private bool largeEviction;
    private void CancelIdleViews(){
        var timer=idleViews;idleViews=null;
        timer?.Dispose();
    }
    [StructLayout(LayoutKind.Sequential)]
    private struct HeapOptions { internal uint version,flags; }
    [DllImport("kernel32.dll",ExactSpelling=true)]
    private static extern bool HeapSetInformation(IntPtr heap,int kind,ref HeapOptions options,UIntPtr size);
    // Allow an immediate reopen to cancel maintenance. The native capture STA
    // and any active transfers stay independent. Do not trim the Windows WS.
    private void ReleaseIdleViews(object sender,EventArgs e){
        if(sender!=idleViews)return;
        bool large=largeEviction;
        CancelIdleViews();
        if(ready||closing||recording||runningBatch||recycling||lookPending||lookSaving||
           refreshActive||references.Count!=0||players.Count!=0||restoreAfterAction)return;
        // Keep the full managed collection exclusive to large evictions.
        if(large&&GC.GetTotalMemory(false)>=4L*1024*1024)
            GC.Collect(GC.MaxGeneration,GCCollectionMode.Forced,true,true);
        // Return unused native heap pages after disposing the thumbnails.
        // This hint is optional and never evicts active working-set pages.
        const int HeapOptimizeResources=3;
        var options=new HeapOptions{version=1};
        HeapSetInformation(IntPtr.Zero,HeapOptimizeResources,ref options,(UIntPtr)8);
    }
    // Bound short-lived UI allocation bursts across repeated gallery visits.
    // Only after hiding the window and releasing its resources. Start a
    // new allocation interval if the runtime already collected generation 0.
    // A 1.5 MiB UI allocation budget spans multiple ordinary visits.
    private long galleryAllocated;
    private int galleryCollections;
    private void RetireGalleryObjects(){
        long now=GC.GetAllocatedBytesForCurrentThread();
        int collections=GC.CollectionCount(0);
        if(galleryAllocated!=0&&collections==galleryCollections){
            if(now-galleryAllocated<1536*1024)return;
            GC.Collect(0,GCCollectionMode.Forced,false);
        }
        galleryAllocated=now;
        galleryCollections=GC.CollectionCount(0);
    }
    private void ToTray(){
        SetBefore(false);
        captureMore=false;
        SaveGeometry();allowShow=false;restoreAfterAction=false;Hide();
        ready=false;requestedAge=0;
        StopWatching();refreshTimer.Stop();activationTimer.Stop();
        refreshNext=false;
        StoreGalleryPosition();
        bool large=catalog.Suspend();
        bool hadImages=pictureBytes>0;
        if(large){files=new List<MediaFile>();ClearRecent();}
        library=null;StopCloud();Unmount();
        CancelIdleViews();
        if(!large&&hadImages&&GalleryScope&&!recording&&!runningBatch&&!recycling&&!lookPending&&
           !lookSaving&&!refreshActive&&references.Count==0&&players.Count==0&&!closing)
            RetireGalleryObjects();
        if(large||hadImages){
            // The UI already has a message pump. Cancel the one-shot timer
            // on reopen instead of posting a stale continuation to the STA.
            largeEviction=large;
            idleViews=new Timer{Interval=1250};
            idleViews.Tick+=ReleaseIdleViews;
            idleViews.Start();
        }
    }
    internal void Finish(){
        if(closing)return;
        closing=true;ready=false;batchStop?.Cancel();restoreStop?.Cancel();memoryStop?.Cancel();
        CancelIdleViews();
        ForgetClipboard();refreshTimer.Dispose();activationTimer.Dispose();StopWatching();SystemEventsUnsubscribe();
        foreach(var player in players.Values)player.Dispose();players.Clear();
        foreach(var photo in references.Values.ToArray())photo.Close();references.Clear();
        foreach(var job in openTools.Values)job.Dispose();openTools.Clear();
        cancelTest?.Set();StopCloud();SaveGeometry();Unmount();EndLook(false);catalog.Dispose();Close();Application.ExitThread();
    }
    internal void Warn(string text){
        if(closing)return;
        if(ready&&Visible)Notice(text,true);
        else Program.Failure(ready?text:ColdLabel(text,GetPrivateProfileInt("Lite","LanguageId",language,Program.Ini)));
    }
    private void Restore(){
        if(!restoreAfterAction)return;
        restoreAfterAction=false;skipActivation=true;
        Open();skipActivation=false;
    }
    internal void OnNative(Event kind,int a,int b,string text){
        if(closing)return;
        try{
            switch(kind){
                case Event.Show:
                    string next=a==105||a==204?"binds":a==106||a==207?"settings":a==108||a==212?"gallery":
                        a==109?"record":a==116?"browser":a==117||a==210?"video":a==205?"files":a==206?"format":
                        a==202?"colors":a==213?"about":a==107||a==200?"label":a>=208?"look":null;
                    if(next!=null)Navigate(next);
                    Open();break;
                case Event.Config:
                    bool changed=a!=conflicts||b!=flags;
                    conflicts=a;flags=b;
                    if(ready){
                        LoadOptions(changed);
                        if(historyEnabled&&watchers.Count==0&&GalleryProfile.LocalDirectory(catalog.Root))RequestScan();
                    }
                    break;
                case Event.SystemInfo:SystemInfo(a,b,text);break;
                case Event.Transfer:TransferResult(a,b,text);break;
                case Event.Expiry:ExpiryResult(a,b,text);break;
                case Event.Bar:ToolsResult(a,b,text);break;
                case Event.Look:CompleteLook(a,b,text);break;
                case Event.Profile:
                    ForgetEdits();
                    if(b==-2){profileSlot=a;Notice(T("Профиль загружен")+" · "+ProfileName(a));}
                    else if(a==profileSlot)profileSlot=-1;
                    if(b!=-2)Notice(T(b==0?"Профиль удалён":"Профиль сохранён"));
                    Invalidate();break;
                case Event.Applied:
                    if(b==0&&ready)LoadOptions(true);EditResult(a,b==1);
                    if(a==quickProfileChange&&a!=0){
                        quickProfileChange=0;
                        if(b==1){profileSlot=-1;Notice(T("Профиль загружен")+" · "+ProfileLabel);Invalidate();}
                    }
                    break;
                case Event.File:
                    if(!string.IsNullOrEmpty(text))Notice(T("Файл сохранён"));
                    if(a==0)lastSaved=historyEnabled?text:null;
                    if(a==0&&b!=0)TrackClipboard(unchecked((uint)b),text);
                    if(ready){if(!string.IsNullOrEmpty(text))catalog.Touch(text);RefreshFiles(true);RefreshDelivery();}
                    break;
                case Event.Copied:CheckClipboard();Notice(T("Скопировано"));break;
                case Event.Status:Notice(text);break;
                case Event.Color:
                    if(b==1)EndPaletteSample(a);
                    else if(b==0&&ready){Program.Send(Op.Colors);Notice(T("Цвет скопирован")+" · "+text,false,ColorTranslator.FromWin32(a));}
                    break;
                case Event.Colors:ReceiveColors(b,text);break;
                case Event.Hdr:ReceiveRules(a!=0,text);break;
                case Event.Done:EndPaletteSample();flags=(flags&~1)|(a!=0?1:0);Restore();Invalidate();break;
                case Event.Record:RecordStatus(a,b,text);break;
                case Event.Error:EndPaletteSample();Restore();Warn(T(text));break;
            }
        }catch(Exception e){Program.Log(e);Warn(T("Не удалось обновить состояние Preview."));}
    }
 }
}
