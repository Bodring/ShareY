#if PREVIEW_TEST
using System;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task TestUndo(Action<bool,string> check,Action<string> say,Action<string> snap,
        Action<string> click,Action<Keys> key,Func<Func<bool>,Task> until){
        if(!Program.Quiet||Value("Keys")!=0||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        var initial=Size;
        string dir=catalog.Root;
        int shortcut=Value("KeyRegion"),theme=Value("Theme"),dim=Value("RegionDim");
        var start=SafeChoices.Names.Select(p=>(p.key,Value(p.key))).Append(("RegionDim",dim)).ToArray();
        bool hints=mouseHints;
        async Task Settled(){
            await until(()=>pendingEdit==null);
            Refresh();
        }
        try{
            Size=new Size(Px(1110),Px(790));Navigate("settings");Refresh();
            FocusSpot(spots.Single(p=>p.id=="mouse-hints"));Refresh();
            key(Keys.Enter);Refresh();
            check(mouseHints!=hints&&spots.Any(p=>p.id=="undo-choice"),"S01-08 mouse hints changed, visible Undo control");
            key(Keys.Control|Keys.Z);Refresh();
            check(mouseHints==hints&&changes.Count==0,"Ctrl+Z restores local tips only");
            Navigate("files");Refresh();
            Apply(("FileDir",4));await Settled();Apply(("FileDate",2));await Settled();
            check(Value("FileDir")==4&&Value("FileDate")==2&&changes.Count==2,"two independent, acknowledged edits");
            FocusSpot(spots.Single(p=>p.id=="FileDate"));Refresh();
            key(Keys.Shift|Keys.F10);
            check(popup!=null&&popup.Items.Count==1&&popup.Items[0].Text==T("Сбросить параметр"),"S01-09 keyboard context menu for a changed row");
            popup.Items[0].PerformClick();popup?.Close();await Settled();
            check(popup==null,"closed popup releases captured actions and gallery selections");
            check(Value("FileDate")==0&&Value("FileDir")==4,"reset only filename date");
            click("undo-choice");await Settled();
            check(Value("FileDate")==2&&Value("FileDir")==4,"undo only date");
            ScrollTo(0);Refresh();
            click("reset-section");await Settled();snap("reset-names");
            check(Value("FileDate")==0&&Value("FileDir")==0&&changes.Count==3,"section reset is one reversible operation");
            click("reset-section");await Settled();
            check(Value("FileDate")==2&&Value("FileDir")==4,"second section action reverses reset");
            key(Keys.Control|Keys.Z);await Settled();key(Keys.Control|Keys.Z);await Settled();
            check(start.All(row=>Value(row.Item1)==row.Item2)&&catalog.Root==dir&&shortcut==Value("KeyRegion")&&Value("Theme")==theme,"file naming history excludes folders, shortcuts and appearance");
            Navigate("region");Refresh();
            var range=spots.Single(p=>p.id=="RegionDim").range;activeRange=range;
            foreach(int n in new[]{13,20,41,60})SetRange(new Point(range.Track.Left+range.Track.Width*n/100,range.Track.Top));
            check(changes.Count==0&&pendingEdit==null,"moving slider has no effect on history");
            SetRange(new Point(range.Track.Left+range.Track.Width/2,range.Track.Top),true);await Settled();
            check(Value("RegionDim")==45&&changes.Count==1,"one edit after release");
            key(Keys.Control|Keys.Z);await Settled();
            check(Value("RegionDim")==dim&&changes.Count==0,"one undo per drag");
            Apply(("RegionDim",61));await Settled();
            config["RegionDim"]="48";
            key(Keys.Control|Keys.Z);await Settled();
            check(Value("RegionDim")==61&&changes.Count==0,"stale undo rejected without writing over newer preferences");
            Apply(("RegionDim",dim));await Settled();
            Navigate("label");Refresh();
            check(changes.Count==0&&!SafeChoices.Known.ContainsKey("Keys")&&!SafeChoices.Known.ContainsKey("Save")&&
                !SafeChoices.Known.ContainsKey("ExpireDays")&&!SafeChoices.Known.ContainsKey("RecordMicrophone"),"history is page-local, sensitive options excluded");
        }finally{
            if(hints!=mouseHints)SetHints(hints);
            if(start.Any(row=>Value(row.Item1)!=row.Item2)){Apply(start);await Settled();}
            Navigate("label");Size=initial;Refresh();
        }
    }
 }
}
#endif
