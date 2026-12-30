#if PREVIEW_TEST
using System;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Developer-only visual review of the real window. No fixture is read
    // outside the dedicated QA profile and no layout is saved to active.ini.
    private async Task TestFrames(string requested,Action<bool,string> check,Action<string> say,
                                 Action<string> snap,Func<Func<bool>,Task> until){
        if(!Program.Quiet||Value("Keys")!=0||catalog.Root!=Path.Combine(Program.Profile,"QA"))
            throw new InvalidOperationException();
        string[] parts=requested.Split('/');
        if(parts.Length!=2||parts[1]!="M1"||!(parts[0]=="Narrowest"||parts[0]=="Widest"))
            throw new InvalidDataException();
        var bounds=Bounds;
        var displays=Screen.AllScreens.OrderBy(v=>v.Bounds.Width);
        var display=parts[0]=="Widest"?displays.Last():displays.First();
        int total=0;
        try{
            Location=new Point(display.WorkingArea.Left+10,display.WorkingArea.Top+10);
            await Task.Delay(220);
            SetMinimum();Refresh();
            say($"Screen {parts[0]} {GetDpiForWindow(Handle)} DPI, frame {parts[1]}");
            void CheckHeader(string label){
                var toggle=spots.Single(v=>v.id=="collapse").r;
                var brand=HeaderBrand();
                var nav=spots.Where(s=>s.id.StartsWith("nav-")).ToArray();
                check((slim?rail==56:Math.Abs(rail*scale/baseScale-208)<1)&&toggle.Left+toggle.Width/2==28&&nav.Length>=6&&
                    nav.All(n=>n.r.Left==toggle.Left&&(!slim||n.r.Width==toggle.Width)&&n.r.Left+18==RailIcon+8),
                    "one 28 px axis for the header and every navigation group "+label);
                int right=searchRect.Left-8;
                check((WindowTitle==3?brand.IsEmpty:!brand.IsEmpty&&brand.Left>=toggle.Right&&brand.Right<=right)&&
                      !searchRect.IntersectsWith(brand)&&searchRect.Right+4<spots.Single(v=>v.id=="min").r.Left&&
                      sheet.Right==logicalW-rim&&sheet.Bottom==logicalH-rim,
                      "title, search, rail and caption controls separated "+label);
            }
            foreach(int width in new[]{1110,798,610}){
                Navigate("label");
                Size=new Size((int)Math.Round(width*baseScale),(int)Math.Round((width==1110?790:width==798?646:540)*baseScale));
                LayoutSearch();Refresh();
                if(wide){
                    int was=Value("SidebarSlim"),title=WindowTitle;
                    try{
                        Apply(("SidebarSlim",1));await until(()=>Value("SidebarSlim")==1);LayoutSearch();Refresh();
                        CheckHeader("M1 collapsed");
                        Apply(("SidebarSlim",0));await until(()=>Value("SidebarSlim")==0);LayoutSearch();Refresh();
                        CheckHeader("M1 expanded");
                        check(WindowTitle==title&&(title>=2||HeaderBrand().Width>=90),"M1 expands without losing title preference");
                    }finally{
                        if(Value("SidebarSlim")!=was){Apply(("SidebarSlim",was));await until(()=>Value("SidebarSlim")==was);}
                    }
                }
                foreach(string target in new[]{"label","record","gallery","settings","video","look"}){
                    Navigate(target);Refresh();
                    if(target=="look")await until(()=>look!=null&&!lookPending);
                    if(target=="settings")await until(()=>!systemWaiting);
                    await until(()=>!refreshActive&&pendingPictures.Count==0);
                    ScrollTo(0);Refresh();
                    string name=parts[1]+"-"+width+"-"+target;
                    check(page==target&&sheet.Right==logicalW-rim&&Math.Abs(width-ClientSize.Width/baseScale)<=1&&Math.Abs(width-logicalW*scale/baseScale)<=1&&
                          spots.Count>0&&spots.All(v=>v.r.Left>=0&&v.r.Right<=logicalW&&v.r.Width>0&&v.r.Height>0&&
                             !string.IsNullOrWhiteSpace(v.name)),"route, layout and control bounds "+name);
                    CheckHeader(name);
                    snap(name);total++;
                }
            }
            check(total==18,"six pages at three widths, "+parts[1]);
        }finally{
            Navigate("label");Bounds=bounds;LayoutSearch();Refresh();
        }
    }
 }
}
#endif
