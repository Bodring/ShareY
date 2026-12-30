using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Text;
using System.Windows.Forms;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Diagnostics;
using Microsoft.Win32;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private delegate bool Enumerate(IntPtr hwnd,IntPtr p);
    [DllImport("user32.dll")] private static extern bool EnumWindows(Enumerate visit,IntPtr p);
    [DllImport("user32.dll")] private static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32.dll")] private static extern bool IsIconic(IntPtr hwnd);
    [DllImport("user32.dll")] private static extern IntPtr GetWindow(IntPtr hwnd,int option);
    [DllImport("user32.dll",EntryPoint="GetWindowLongPtrW")] private static extern IntPtr GetStyle(IntPtr hwnd,int index);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] private static extern int GetWindowText(IntPtr hwnd,StringBuilder buf,int n);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] private static extern int GetClassName(IntPtr hwnd,StringBuilder buf,int n);
    [DllImport("user32.dll")] private static extern int GetWindowThreadProcessId(IntPtr hwnd,out int pid);
    [DllImport("dwmapi.dll")] private static extern int DwmIsCompositionEnabled(out bool enabled);
    private static bool WindowShadowAvailable()=>DwmIsCompositionEnabled(out bool enabled)>=0&&enabled;
    [DllImport("dwmapi.dll")] private static extern int DwmGetWindowAttribute(IntPtr hwnd,int key,out int result,int size);
    [DllImport("dwmapi.dll",EntryPoint="DwmGetWindowAttribute")] private static extern int WindowFrame(IntPtr hwnd,int key,out Rectangle bounds,int size);
    [DllImport("user32.dll")] private static extern IntPtr MonitorFromPoint(Point point,uint flags);
    private readonly int pid=Process.GetCurrentProcess().Id;
    private sealed class Window {
        public IntPtr handle;
        public int process;
        public string title;
        public int width,height;
        public string key=>handle.ToInt64().ToString("x")+"-"+process;
    }
    private readonly Dictionary<string,Window> windows=new Dictionary<string,Window>();
    private readonly Dictionary<string,Screen> monitors=new Dictionary<string,Screen>();
    private IntPtr previous;
    private string selectedWindow="",selectedDisplay="pointer",pointer="";
    private Window[] choicesNow=Array.Empty<Window>();
    private Screen[] screensNow=Array.Empty<Screen>();
    private Window ActiveWindow=>choicesNow.FirstOrDefault(w=>w.key==selectedWindow)??choicesNow.FirstOrDefault();
    private Screen ActiveScreen=>screensNow.FirstOrDefault(m=>m.DeviceName==(selectedDisplay=="pointer"?pointer:selectedDisplay))??screensNow.FirstOrDefault();

    private void SystemEventsSubscribe(){ SystemEvents.DisplaySettingsChanged+=DisplaysChanged; }
    private void SystemEventsUnsubscribe(){ SystemEvents.DisplaySettingsChanged-=DisplaysChanged; }
    private void DisplaysChanged(object sender,EventArgs e){
        try{
            if(!closing&&IsHandleCreated)BeginInvoke(new Action(()=>{if(!closing){SetMinimum();SendTargets();hasShadow=null;if(ready&&page=="colors")Program.Send(Op.Hdr,-1);}}));
        }catch(InvalidOperationException){}
    }
    private void Remember(IntPtr handle){
        if(handle!=IntPtr.Zero&&GetWindowThreadProcessId(handle,out int id)!=0&&id!=pid)previous=handle;
    }
    private bool Usable(IntPtr h,out int id){
        id=0;
        if(h==IntPtr.Zero||!IsWindowVisible(h)||IsIconic(h)||
            GetWindowThreadProcessId(h,out id)==0||id==pid||id==0)return false;
        long ex=GetStyle(h,-20).ToInt64();
        if((ex&0x80)!=0||((ex&0x40000)==0&&GetWindow(h,4)!=IntPtr.Zero))return false;
        if(DwmGetWindowAttribute(h,14,out int cloaked,4)==0&&cloaked!=0)return false;
        var cls=new StringBuilder(96);
        GetClassName(h,cls,cls.Capacity);
        switch(cls.ToString()){
            case "Shell_TrayWnd":case "Shell_SecondaryTrayWnd":case "WorkerW":case "Progman":
            case "NotifyIconOverflowWindow":case "TopLevelWindowForOverflowXamlIsland":return false;
        }
        return true;
    }
    private void SendTargets(){
        if(!ready||closing)return;
        var choices=new List<Window>();windows.Clear();
#if PREVIEW_TEST
        if(Program.Quiet){var note=new Window{title=T("Заметки.txt — Блокнот"),width=1200,height=720,process=0};choices.Add(note);windows[note.key]=note;}
        else
#endif
        EnumWindows((h,p)=>{
            if(Usable(h,out var id)){
                var buf=new StringBuilder(256);
                if(GetWindowText(h,buf,buf.Capacity)>0){
                    var win=new Window{handle=h,process=id,title=buf.ToString().Trim()};
                    if(WindowFrame(h,9,out var rect,16)==0){
                        // RECT ends are right/bottom coordinates, not lengths.
                        win.width=Math.Max(0,rect.Width-rect.X);win.height=Math.Max(0,rect.Height-rect.Y);
                    }
                    windows[win.key]=win;choices.Add(win);
                }
            }
            return choices.Count<150;
        },IntPtr.Zero);
        monitors.Clear();
        var screens=Screen.AllScreens.OrderByDescending(m=>m.Primary).ThenBy(m=>m.DeviceName).ToArray();
        foreach(var s in screens)monitors.Add(s.DeviceName,s);
        pointer=Screen.FromPoint(Cursor.Position).DeviceName;
        choicesNow=choices.OrderByDescending(w=>w.handle==previous).ToArray();
        screensNow=screens;
        CheckRecordDisplay();
        if(!monitors.ContainsKey(selectedDisplay)){
            if(selectedDisplay!="pointer"&&page=="record")displayLost=true;
            selectedDisplay="pointer";
        }
        if(!windows.ContainsKey(selectedWindow))selectedWindow="";
        Invalidate();
    }
    private static Rectangle RecordingBounds(Size screen,RectangleF area){
        if(!(area.X>=0&&area.Y>=0&&area.Width>=0&&area.Height>=0&&area.Right<=1.00001f&&area.Bottom<=1.00001f))
            throw new InvalidDataException();
        // Round to the nearest even size, never past the final pixel of an odd-sized monitor.
        int Even(int size,float fraction)=>2*(int)Math.Min(size/2,Math.Round(size*(double)fraction/2));
        int w=Even(screen.Width,area.Width),h=Even(screen.Height,area.Height);
        int left=Math.Min(screen.Width-w,(int)Math.Round(screen.Width*(double)area.X));
        int top=Math.Min(screen.Height-h,(int)Math.Round(screen.Height*(double)area.Y));
        return new Rectangle(left,top,w,h);
    }
    private async Task RunCommand(int action,string target,RectangleF? box=null){
        switch(action){
            case 104:case 1002:case 115:case 116:
#if PREVIEW_TEST
                if(Program.Quiet){testAction=action;return;}
#endif
                Program.Send(Op.Action,action);return;
            case 103:case 109:case 110:case 111:case 112:case 113:
            case 2001:case 2002:case 119:case 120:case 1000:case 1001:case 1003:case 1004:case 1005:case 1006:case 1007:break;
            default:throw new ApplicationException("Неизвестная команда.");
        }
        if(restoreAfterAction||recording)throw new ApplicationException("Сначала завершите текущий захват.");
        int process=0;IntPtr handle=IntPtr.Zero;string name="";
        if(action==111||action==1004||action==1005){
            if(!windows.TryGetValue(target,out var win)||(!Program.Quiet&&(!Usable(win.handle,out process)||process!=win.process))){
                SendTargets();throw new ApplicationException("Окно закрыто или свёрнуто. Выберите другое окно.");
            }
            handle=win.handle;
        }else if(action==110||((action==112||action==113)&&target.Length!=0)){
            Screen s;
            if(string.IsNullOrWhiteSpace(target)||target=="pointer")s=Screen.FromPoint(Cursor.Position);
            else if(!monitors.TryGetValue(target,out s))throw new ApplicationException("Выбранный монитор недоступен.");
            name=s.DeviceName;
            var bounds=s.Bounds;
            if((action==112||action==113)&&box.HasValue){
                var crop=RecordingBounds(bounds.Size,box.Value);
                if(crop.Width<8||crop.Height<8)throw new ApplicationException("Выделите область большего размера.");
                name+="\n"+string.Join(",",crop.X,crop.Y,crop.Width,crop.Height);
            }
            handle=MonitorFromPoint(new Point(bounds.Left+bounds.Width/2,bounds.Top+bounds.Height/2),0);
            if(handle==IntPtr.Zero||!Screen.AllScreens.Any(x=>x.Bounds==bounds&&x.DeviceName==s.DeviceName)){
                SendTargets();throw new ApplicationException("Расположение мониторов изменилось.");
            }
        }
#if PREVIEW_TEST
        if(Program.Quiet){
            // Validate the same geometry and run-command route as a live
            // recording without starting a real capture in an automated test.
            testAction=action;testTarget=name;testMonitor=handle;
            return;
        }
#endif
        if(action!=103&&action!=2002&&action!=1000){
            restoreAfterAction=Visible;Hide();
            await Task.Delay(95);
            if(closing)return;
            DwmFlush();
        }
        if(!Program.Send(Op.Action,action,process,handle,name)){
            Restore();throw new ApplicationException("Не удалось запустить действие.");
        }
    }
 }
}
