using System;
using System.IO;
using System.Linq;
using System.Diagnostics;
using System.Collections.Generic;
using System.Threading.Tasks;
using System.Security.Cryptography;

namespace ShareYPreview {
 // Stable identifiers are independent of translated labels and control order.
 // A descriptor never contains an executable path, command line or script.
 internal sealed class Feature {
    internal readonly string Id,Icon,Caption;
    internal readonly Action Invoke;
    internal readonly Func<bool> CanRun;
    internal Feature(string id,string icon,string caption,Action invoke,Func<bool> enabled=null){
        Id=id;Icon=icon;Caption=caption;Invoke=invoke;CanRun=enabled;
    }
    internal bool Enabled=>CanRun==null||CanRun();
 }
 internal sealed class FeatureSet {
    internal LayoutSpec Layout=new LayoutSpec();
    internal string[] Quick=>Layout.Quick;
    internal string[] Navigation=>Layout.Navigation;
    internal readonly Dictionary<string,Feature> All=new Dictionary<string,Feature>(StringComparer.Ordinal);
    internal readonly List<Feature> Commands=new List<Feature>();
    internal void Add(Feature f){All.Add(f.Id,f);Commands.Add(f);}
    internal static bool Plain(string path,bool directory){
        var a=File.GetAttributes(path);
        return (a&(FileAttributes.ReparsePoint|FileAttributes.Offline|FileAttributes.Device))==0&&
               ((a&FileAttributes.Directory)!=0)==directory;
    }
    internal void Read(string root,int language,Action<OptionalTool> launch){
        string filename=Path.Combine(root,"active.ini");
        if(!File.Exists(filename))return;
        if(!Plain(root,true)||!Plain(filename,false))throw new InvalidDataException();
        var rows=LayoutSpec.ReadDocument(filename,true);
        var layout=rows["layout"];
        var extra=new List<Feature>();
        foreach(var row in rows){
            if(row.Key=="layout")continue;
            var tool=new OptionalTool(row.Key.Substring(5),row.Value);
            extra.Add(new Feature(row.Key,tool.Icon,tool.Caption(language),()=>launch(tool)));
        }
        var model=LayoutSpec.Parse(layout,All.Keys,extra.Select(f=>f.Id));
        // Commit a complete valid layout in one step. A broken file leaves M1 unchanged.
        foreach(var item in extra)Add(item);
        Layout=model;
    }
 }
 internal sealed partial class Shell {
    [System.Runtime.InteropServices.DllImport("user32.dll")] private static extern bool ShowWindowAsync(IntPtr w,int n);
    private FeatureSet features;
    private static string ToolRoot=>Path.Combine(Program.Home,"Modules");
    private readonly Dictionary<string,Process> openTools=new Dictionary<string,Process>();
    private readonly HashSet<string> openingTools=new HashSet<string>();
    private void LoadFeatures(){
        var set=new FeatureSet();
        bool marked=Value("FinishOnRelease")==0;
        set.Add(new Feature("annotate",marked?"region":"tool-freehand",marked?"Без разметки":"С разметкой",()=>Run(marked?2001:1006)));
        set.Add(new Feature("ocr","copy-text","Текст с экрана",()=>Run(1003)));
        set.Add(new Feature("qr","qr","Считать QR",()=>Run(1007)));
        set.Add(new Feature("repeat","refresh","Та же область",()=>Run(1001),()=>(flags&1)!=0));
        set.Add(new Feature("scroll","region","С прокруткой",()=>Run(120)));
        set.Add(new Feature("multi","region","Несколько областей",()=>Run(119)));
        set.Add(new Feature("part","capture-window","Часть окна",()=>Run(1004),()=>ActiveWindow!=null));
        set.Add(new Feature("hidpi","capture-window","Область окна в HiDPI",()=>Run(1005),()=>ActiveWindow!=null));
        set.Add(new Feature("choose","capture-window","Выбрать окно",ChooseWindow));
        set.Add(new Feature("picker","eyedropper","Пипетка",()=>Run(103)));
        set.Add(new Feature("project","open","Открыть проект",()=>Run(1002)));
        set.Add(new Feature("pdf","window","PDF",()=>Run(115)));
        set.Add(new Feature("browser","window","Расширение",()=>Navigate("browser")));
        set.Add(new Feature("region","region","Захват области",()=>Navigate("region")));
        try{set.Read(ToolRoot,language,LaunchTool);}
        catch(Exception e)when(e is IOException||e is UnauthorizedAccessException||e is ArgumentException||e is InvalidDataException){
            Program.Log(e);
        }
        features=set;
    }
    private bool captureMore;
    private int extraBottom,extraOrigin;
    private void Extra(){
        if(captureMore){
            captureMore=false;
            focusId="extra";ScrollTo(extraOrigin);
            return;
        }
        captureMore=true;extraOrigin=scroll;
        Invalidate();
        BeginInvoke(new Action(()=>{
            if(!ready||page!="label"||!captureMore)return;
            Refresh();
            var anchor=spots.FirstOrDefault(s=>s.id=="extra");
            if(anchor==null)return;
            int move=Math.Min(extraBottom+16-content.Bottom,anchor.r.Top-content.Top-12);
            if(move>0)ScrollTo(scroll+move);
        }));
    }
    private int ExtraActions(int x,int y,int w){
        // Window selection, browser setup and capture settings have their own
        // entry points. Keep custom layouts and all unpinned tools reachable.
        var groups=new List<(string title,Feature[] items)>();
        void Group(string title,IEnumerable<Feature> commands){
            var visible=commands.Where(cmd=>!features.Quick.Contains(cmd.Id)).ToArray();
            if(visible.Length!=0)groups.Add((T(title),visible));
        }
        var all=features.All;
        Group("Область",new[]{all["scroll"],all["multi"]});
        Group("Окно",new[]{all["part"],all["hidpi"]});
        Group("Из файла",new[]{all["project"],all["pdf"]});
        int columns=groups.Count;
        Group("Другие действия",features.Commands.Where(f=>LayoutSpec.DefaultQuick.Contains(f.Id)||
            f.Id=="picker"&&!visibleMain.Contains("picker")||f.Id.StartsWith("tool.",StringComparison.Ordinal)));
        string Title(Feature f)=>T(f.Id=="hidpi"?"Область в HiDPI":f.Id=="pdf"?"Страница PDF":f.Caption);
        void ActionCell(Feature f,int left,int top,int width,bool shared){
            var rect=R(left+5,top+2,width-10,39);
            string name=Title(f);bool enabled=f.Enabled;
            Button("more-"+f.Id,rect,name,()=>{Extra();f.Invoke();},enabled:enabled);
            if(enabled)IconAt(f.Icon,rect.Left+11,top+14);
            int fs=Measure(name,14)+44<=rect.Width?14:13;
            Label(name,R(rect.Left+36,top,rect.Width-43,43),fs,enabled?c.ink:c.muted,rowSize:shared?14:0);
        }
        const int h=43;

        bool horizontal=columns>0&&groups.Take(columns).All(g=>
            g.items.All(f=>Measure(Title(f),13)+62<=(w-12)/columns));
        if(horizontal){
            int height=45+groups.Take(columns).Max(g=>g.items.Length)*h;
            Box(R(x,y,w,height+6),12,c.card,c.line);
            for(int i=0;i<columns;i++){
                int left=x+6+i*(w-12)/columns,right=x+6+(i+1)*(w-12)/columns;
                if(i!=0)Line(left,y+15,left,y+height-9,c.line);
                var group=groups[i];
                Label(group.title,R(left+16,y+5,right-left-32,36),13,c.sub,rowSize:columns>1?13:0);
                for(int j=0;j<group.items.Length;j++){
                    int at=y+40+j*h;
                    if(j!=0)Line(left+16,at,right-16,at,c.line);
                    ActionCell(group.items[j],left,at,right-left,columns>1);
                }
            }
            y+=height+14;
        }
        foreach(var group in groups.Skip(horizontal?columns:0)){
            int count=group.items.All(f=>Measure(Title(f),13)+62<=(w-12)/2)?2:1;
            int height=46+((group.items.Length+count-1)/count)*h;
            Box(R(x,y,w,height),11,c.card,c.line);
            Label(group.title,R(x+20,y+3,w-38,35),13,c.sub);
            for(int j=0;j<group.items.Length;j++){
                int left=x+6+(j%count)*(w-12)/count,at=y+36+j/count*h;
                if(count>1&&j%count==1)Line(left,at+9,left,at+h-9,c.line);
                ActionCell(group.items[j],left,at,(w-12)/count,count>1);
            }
            y+=height+8;
        }
        extraBottom=y-8;
        return y;
    }
    private void LaunchTool(OptionalTool tool)=>Guard(()=>StartTool(tool));
    private static FileStream VerifyTool(string root,OptionalTool tool){
        string dir=Path.Combine(root,tool.Id),file=Path.Combine(dir,"tool.exe");
        if(!FeatureSet.Plain(root,true)||!FeatureSet.Plain(dir,true)||!FeatureSet.Plain(file,false))
            throw new InvalidDataException();
        var stream=new FileStream(file,FileMode.Open,FileAccess.Read,FileShare.Read,4096,FileOptions.SequentialScan);
        try{
            if(stream.Length<256||stream.Length>64*1024*1024)throw new InvalidDataException();
            using(var digest=SHA256.Create()){
                var hash=BitConverter.ToString(digest.ComputeHash(stream)).Replace("-","");
                if(!string.Equals(tool.Hash,hash,StringComparison.OrdinalIgnoreCase))throw new InvalidDataException();
            }
            return stream;
        }catch{stream.Dispose();throw;}
    }
    private async Task StartTool(OptionalTool tool){
        if(!openingTools.Add(tool.Id))return;
        try{
            if(openTools.TryGetValue(tool.Id,out var current)){
                if(!current.HasExited){
                    current.Refresh();
                    if(current.MainWindowHandle!=IntPtr.Zero){
                        if(IsIconic(current.MainWindowHandle))ShowWindowAsync(current.MainWindowHandle,9);
                        SetForegroundWindow(current.MainWindowHandle);
                    }
                    return;
                }
                openTools.Remove(tool.Id);current.Dispose();
            }
            using(var exe=await Task.Run(()=>VerifyTool(ToolRoot,tool))){
                if(closing||!ready||!Visible)return;
                var info=new ProcessStartInfo(exe.Name){
                    WorkingDirectory=Path.GetDirectoryName(exe.Name),UseShellExecute=false,CreateNoWindow=true
                };
                info.EnvironmentVariables["SHAREY_API"]="1";
                info.EnvironmentVariables["SHAREY_LANG"]=OptionalTool.Locales[Math.Max(0,Math.Min(language,5))];
                info.EnvironmentVariables["SHAREY_THEME"]=c.light?"light":"dark";
                info.EnvironmentVariables["SHAREY_ACCENT"]=(c.accent.ToArgb()&0xffffff).ToString("X6");
                info.EnvironmentVariables["SHAREY_SCALE"]=requestedZoom.ToString(System.Globalization.CultureInfo.InvariantCulture);
                var worker=new Process{StartInfo=info,SynchronizingObject=this,EnableRaisingEvents=true};
                worker.Exited+=(s,e)=>{
                    if(openTools.TryGetValue(tool.Id,out var active)&&active==worker){
                        openTools.Remove(tool.Id);worker.Dispose();
                    }
                };
                try{
                    if(!worker.Start())throw new IOException();
                    openTools[tool.Id]=worker;
                }catch{worker.Dispose();throw;}
            }
        }finally{openingTools.Remove(tool.Id);}
    }
 }
}
