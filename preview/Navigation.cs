using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // User layout is a small overlay. New commands supplied by an external
    // module arrive in module order. Removing a module leaves no dead buttons.
    private sealed class SidebarLayout {
        internal string[] Main,Settings;
        internal readonly HashSet<string> Hidden=new HashSet<string>(StringComparer.Ordinal);
        internal bool Dense;
        internal SidebarLayout(Shell host){
            Main=host.features.Navigation.ToArray();
            var model=host.features.Layout;
            Dense=model.Dense;
            var ids=new[]{"settings"}.Concat(host.settingsPages.Select(p=>p.id)).ToArray();
            Settings=model.Sections.Select(LayoutSpec.Key).Where(ids.Contains).Concat(ids.Except(LayoutSpec.DefaultSections)).ToArray();
            foreach(var s in model.Sections)if(s.StartsWith("-",StringComparison.Ordinal))Hidden.Add(LayoutSpec.Key(s));
        }
        internal SidebarLayout Copy(){
            var result=new SidebarLayout{Main=Main.ToArray(),Settings=Settings.ToArray(),Dense=Dense};
            result.Hidden.UnionWith(Hidden);return result;
        }
        private SidebarLayout(){}
        internal string Encode(){
            string List(string[] rows)=>string.Join(",",rows.Select(id=>Hidden.Contains(id)?"-"+id:id));
            return "1\n"+(Dense?1:0)+"\n"+List(Main)+"\n"+List(Settings);
        }
        internal static SidebarLayout Read(Shell host,string body){
            var state=new SidebarLayout(host);
            var data=(body??"").TrimEnd('\r','\n').Replace("\r\n","\n").Split('\n');
            if(data.Length!=4||data[0]!="1"||data[1]!="0"&&data[1]!="1")return state;
            state.Dense=data[1]=="1";state.Hidden.Clear();
            string[] Parse(string line,string[] allowed){
                var ordered=new List<string>();
                string[] entries=line.Split(',');
                foreach(string token in allowed==state.Settings?LayoutSpec.MergeHelp(entries):entries){
                    bool hide=token.StartsWith("-",StringComparison.Ordinal);
                    string id=hide?token.Substring(1):token;
                    if(!allowed.Contains(id)||ordered.Contains(id))continue;
                    ordered.Add(id);if(hide&&id!="settings")state.Hidden.Add(id);
                }
                return ordered.Concat(allowed.Except(ordered)).ToArray();
            }
            state.Main=Parse(data[2],state.Main);state.Settings=Parse(data[3],state.Settings);
            return state;
        }
    }
    private SidebarLayout layout;
    private string[] visibleMain,visibleSettings,cyclePages;
    private static string LayoutFile=>Path.Combine(Program.Profile,"sidebar-v1.txt");
    private void UpdateNavigation(){
        visibleMain=layout.Main.Where(id=>!layout.Hidden.Contains(id)).ToArray();
        visibleSettings=layout.Settings.Where(id=>!layout.Hidden.Contains(id)).ToArray();
        cyclePages=visibleMain.Where(id=>id=="label"||id=="record"||id=="gallery").Concat(visibleSettings).ToArray();
        revealSection=true;sectionScroll=0;
    }
    private void LoadNavigation(){
        try{layout=SidebarLayout.Read(this,GalleryProfile.ReadSafe(LayoutFile,Encoding.UTF8,4096));}
        catch(Exception e){Program.Log(e);layout=new SidebarLayout(this);}
        UpdateNavigation();
    }
    private void SaveNavigation(SidebarLayout model,bool reset=false){
        if(reset){if(File.Exists(LayoutFile))File.Delete(LayoutFile);layout=new SidebarLayout(this);}
        else{
            GalleryProfile.Atomic(LayoutFile,model.Encode(),Encoding.UTF8);
            layout=model;
        }
        UpdateNavigation();Invalidate();
    }
    private string NavCaption(string id){
        switch(id){
            case "settings":return T("Общие");
            case "profiles":return T("Профили");
            case "video":return T("Видео и GIF");
            case "browser":return T("Расширение для браузера");
            case "label":return T("Захват");
            case "record":return T("Запись экрана");
            case "gallery":return T("Галерея");
            case "picker":return T("Пипетка");
        }
        var s=settingsPages.FirstOrDefault(p=>p.id==id);
        return s.label!=null?T(s.label):features.All.TryGetValue(id,out var f)?f.Caption:id;
    }
    private sealed class SidebarDialog : OrderEditor {
        internal SidebarLayout Result;
        internal bool Reset;
        private bool prefs;
        private string[] Rows=>prefs?Result.Settings:Result.Main;
        protected override bool SecondGroup=>prefs;
        internal SidebarDialog(Shell owner):base(owner,"Боковая панель",false){
            Result=owner.layout.Copy();Group(false);
        }
        private string IconFor(string id){
            switch(id){
                case "settings":return "settings";
                case "label":return "capture";
                case "record":return "record";
                case "gallery":return "recent";
                case "picker":return "eyedropper";
            }
            if(prefs)return host.settingsPages.FirstOrDefault(p=>p.id==id).icon;
            return host.features.All.TryGetValue(id,out var feature)?feature.Icon:null;
        }
        protected override Item[] ReadRows()=>Rows.Select(id=>new Item(host.NavCaption(id),IconFor(id),
            !Result.Hidden.Contains(id),id=="settings")).ToArray();
        private void SaveStep(){
            var previous=Result.Copy();bool reset=Reset,settings=prefs;int index=Selected;
            Remember(()=>{Result=previous;Reset=reset;Group(settings,index);});
        }
        protected override void RestoreDefault(){
            SaveStep();Result=new SidebarLayout(host);Reset=true;Group(prefs);
        }
        protected override void ChangeOption(bool on){
            SaveStep();Result.Dense=on;Reset=false;UpdateRows(Selected,on);
        }
        protected override void Choose(bool settings)=>Group(settings);
        internal void Group(bool settings,int at=0){
            prefs=settings;UpdateRows(at,Result.Dense);
        }
        protected override void Toggle(int index,bool on){
            string id=Rows[index];
            if(id=="settings"){WarnRow("Настройки и папка снимков остаются доступны.");return;}
            SaveStep();
            if(on)Result.Hidden.Remove(id);else Result.Hidden.Add(id);
            Reset=false;UpdateRows(index,Result.Dense);
        }
        protected override void Reorder(int from,int to)=>Shift(from,to);
        internal void Shift(int a,int b){
            if(a<0||a>=Rows.Length||b<0||b>=Rows.Length||a==b)return;
            SaveStep();
            string old=Rows[a];
            if(b>a)Array.Copy(Rows,a+1,Rows,a,b-a);
            else Array.Copy(Rows,b,Rows,b+1,a-b);
            Rows[b]=old;Reset=false;Group(prefs,b);
        }
    }
    private void ApplySidebar(SidebarLayout edited,bool reset){
        if(!Editing){SaveNavigation(edited,reset);return;}
        look.navigation=reset?new SidebarLayout(this):edited;
        look.resetNavigation=reset;
        ShowLook();
    }
    private void SidebarSetup(){
        if(lookPending||lookSaving||look!=null&&look.preview)return;
        using(var dialog=new SidebarDialog(this))if(dialog.ShowDialog(this)==DialogResult.OK)
            ApplySidebar(dialog.Result,dialog.Reset);
    }
    private readonly List<string> historyBack=new List<string>(),historyNext=new List<string>();
    private static void AppendPage(List<string> history,string id){
        if(history.Count==32)history.RemoveAt(0);
        if(history.Count==0||history.Last()!=id)history.Add(id);
    }
    private void RecallPage(bool forward){
        if(lookSaving)return;
        var from=forward?historyNext:historyBack;
        if(from.Count==0)return;
        AppendPage(forward?historyBack:historyNext,page);
        string id=from.Last();from.RemoveAt(from.Count-1);
        Navigate(id,false);
    }
    private void CyclePage(bool previous){
        int at=Array.IndexOf(cyclePages,SectionId);
        if(at<0)at=previous?0:-1;
        Navigate(cyclePages[(at+cyclePages.Length+(previous?-1:1))%cyclePages.Length]);
    }
    private bool NavigationKeys(Keys key){
        if(key==(Keys.Control|Keys.Tab)||key==(Keys.Control|Keys.Shift|Keys.Tab)){CyclePage((key&Keys.Shift)!=0);return true;}
        if(key==(Keys.Alt|Keys.Left)||key==Keys.BrowserBack){RecallPage(false);return true;}
        if(key==(Keys.Alt|Keys.Right)||key==Keys.BrowserForward){RecallPage(true);return true;}
        if(key==(Keys.Alt|Keys.Up)){
            OpenParent();
            return true;
        }
        if(!search.Focused&&(key==Keys.Apps||key==(Keys.Shift|Keys.F10))&&focusId!=null&&focusId.StartsWith("nav-")){
            MenuAt(focusId,("Боковая панель",SidebarSetup));return true;
        }
        return false;
    }
 }
}
