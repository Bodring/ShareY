#if PREVIEW_TEST
using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    // Render each run separately so ClearType colour fringes cannot be
    // mistaken for ink on the adjacent line.
    private void CheckPairInk(Action<bool,string> check){
        foreach(double zoom in new[]{1d,1.5}){
            double factor=zoom*ui.Density;
            var title=InterfaceFont(15,true,"label",zoom);var caption=InterfaceFont(13,false,"caption",zoom);
            int last=0;
            foreach(int gap in new[]{-4,0,5}){
                int step=PairStep(title,caption,factor,gap);
                int height=Math.Max((int)Math.Round(RowHeight(64)*factor),PairHeight(title,caption,factor,gap));
                using(var image=new Bitmap((int)(244*zoom),height,System.Drawing.Imaging.PixelFormat.Format32bppRgb)){
                    int end=0,begin=height;
                    double Centre(bool first){
                        using(var g=Graphics.FromImage(image)){
                            g.Clear(Color.Black);
                            PrintPair(desktopText,g,R(0,0,image.Width,height),first?"При выделении":"",first?"":"Краткая инструкция",
                                title,caption,Color.White,Color.White,factor,gap);
                        }
                        double sum=0,weight=0;
                        for(int y=0;y<height;y++){
                            int value=0;
                            for(int x=0;x<image.Width;x++)value+=image.GetPixel(x,y).G;
                            if(value>160){if(first)end=y;else begin=Math.Min(begin,y);}
                            sum+=value*(y+.5);weight+=value;
                        }
                        return sum/weight;
                    }
                    double t=Centre(true),s=Centre(false);
                    check(begin>end&&step>last&&Math.Abs(s-t-step)<=1.4&&Math.Abs((s+t-height)*.5)<1,
                        $"Two-line optical spacing at {zoom}x, label {title.Size}, gap {gap+5} ({begin-end-1}px)");
                    last=step;
                }
            }
        }
    }
    private static void CheckOrderDrag(OrderEditor dialog,string name,Action<bool,string> check){
        int last=dialog.TestItems.GetChildCount()-1;
        string[] Names()=>Enumerable.Range(0,last+1).Select(i=>dialog.TestItems.GetChild(i).Name).ToArray();
        var initial=Names();
        foreach(var move in new[]{(0,last),(last,0),(0,1),(1,0),(last-1,last),(last,last-1)}){
            var expected=initial.ToList();string item=expected[move.Item1];
            expected.RemoveAt(move.Item1);expected.Insert(move.Item2,item);
            dialog.Drag(move.Item1,move.Item2);
            check(Names().SequenceEqual(expected)&&dialog.TestItems.GetSelected().Name==item,
                $"{name} drop {move.Item1} to {move.Item2} preserves order, selection and neighbours");
            dialog.Undo();
        }
        dialog.Drag(0,last,1);
        check(!dialog.IsDisposed&&Names().SequenceEqual(initial),name+" Escape cancels the drag only");
        dialog.Drag(0,last,2);
        check(Names().SequenceEqual(initial),name+" lost capture cancels the drag");
        dialog.Drag(last,last);
        check(Names().SequenceEqual(initial),name+" click or drop at the original position keeps the order");
        dialog.TestSelect(0);
    }
    private void CheckToolVisibility(Action<bool,string> check){
        using(var dialog=new ToolsDialog(this,StandardTools(false),0)){
            dialog.Show(this);
            void Press(string name)=>dialog.Controls.OfType<DesktopButton>().Single(b=>b.AccessibleName==T(name)).PerformClick();
            dialog.Drag(4,8);
            dialog.TestKey(Keys.Space);
            var manual=dialog.Result;
            string selected=dialog.TestItems.GetSelected().Name;
            var visible=StandardTools(true).Where(n=>n>0).ToArray();
            var basics=manual.Select(n=>visible.Contains(Math.Abs(n))?Math.Abs(n):-Math.Abs(n)).ToArray();
            check(manual[8]==-5,"Manual toolbar reorder and visibility change");
            Press("Только основные");
            check(dialog.Result.SequenceEqual(basics)&&dialog.TestItems.GetSelected().Name==selected&&
                  dialog.AccessibleDescription==T("Только основные"),"Essentials changes only visibility and keeps the selected tool");
            Press("Только основные"); // An identical choice must not consume another undo step.
            Press("Показать все");
            check(dialog.Result.SequenceEqual(manual.Select(n=>Math.Abs(n)))&&dialog.TestItems.GetSelected().Name==selected,
                "Show all keeps manual tool order and selection");
            dialog.Undo();check(dialog.Result.SequenceEqual(basics),"Undo show all restores essentials in manual order");
            dialog.Undo();check(dialog.Result.SequenceEqual(manual)&&dialog.TestItems.GetSelected().Name==selected,
                "Undo essentials restores the manual selection and order in one step");
            Press("Сбросить");check(dialog.Result.SequenceEqual(StandardTools(false)),"Reset restores the default order");
            dialog.Undo();check(dialog.Result.SequenceEqual(manual),"Undo reset restores custom order and visibility");
        }
    }
    private static void CheckOrderFrame(OrderEditor dialog,string name,Action<bool,string> check){
        dialog.Refresh();
        check(dialog.TestBounds(),"Order editor controls fit "+name);
        using(var frame=new Bitmap(dialog.ClientSize.Width,dialog.ClientSize.Height)){
            using(var g=Graphics.FromImage(frame)){
                var dc=g.GetHdc();bool captured;
                try{captured=PrintWindow(dialog.Handle,dc,1);}finally{g.ReleaseHdc(dc);}
                check(captured,"Order editor rendered "+name);
            }
            frame.Save(Path.Combine(Program.Home,"..","qa",name+".png"),System.Drawing.Imaging.ImageFormat.Png);
        }
    }
    private async Task TestNavigation(Action<bool,string> check,Action<string> say,Action<string> snap,
        Action<string> click,Action<Keys> key,Func<Func<bool>,Task> until){
        if(!Program.Quiet||Value("Keys")!=0||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        var size=Size;
        var original=layout.Copy();
        var custom=File.Exists(LayoutFile);
        void Find(string q){
            key(Keys.Control|Keys.K);search.Text=q;Refresh();
            if(!spots.Any(s=>s.id=="result-0"))throw new Exception("no result for "+q);
        }
        try{
            Size=new Size(Px(1110),Px(790));Navigate("label");SaveNavigation(null,true);Refresh();
            var baseline=layout.Encode();
            check(SidebarLayout.Read(this,baseline.Replace("\n","\r\n")+"\r\n").Encode()==baseline,
                "Windows line endings keep the configured sidebar");
            var originalUi=ui;
            try{
                CheckPairInk(check);
                var oversized=ui.Copy();oversized.Set("density",80);oversized.Set("text",125);
                oversized.Set("label",22);oversized.Set("caption",19);oversized.Set("row",40);
                PreviewMetrics(oversized);CheckPairInk(check);
                var large=ui.Copy();large.Set("step",50);large.Set("cap",68);large.Set("density",100);
                PreviewMetrics(large);
                visibleMain=visibleMain.Concat(new[]{"ocr","qr"}).ToArray();
                foreach(int width in new[]{610,1110}){
                    Size=new Size(Px(width),Px(474));Navigate("label");Refresh();
                    var folder=spots.Single(s=>s.id=="nav-folder");
                    check(scrollMain&&sectionRows==0&&sectionArea.Bottom<folder.r.Top&&sectionMax>0&&
                        !spots.Any(s=>s.id.StartsWith("nav-section-")),"S02-04 six primary rows scroll above pinned commands "+width);
                    focusId="nav-label";
                    for(int i=1;i<visibleMain.Length;i++){key(Keys.Down);Refresh();}
                    check(focusId=="nav-qr"&&sectionArea.Contains(spots.Single(s=>s.id==focusId).r),
                        "S02-04 arrow navigation reveals last primary action "+width);
                    key(Keys.Tab);Refresh();check(focusId=="nav-folder","Tab reaches the fixed folder "+width);
                    key(Keys.Shift|Keys.Tab);Refresh();check(focusId=="nav-qr","Shift+Tab returns to the last command "+width);
                    Navigate("settings");Refresh();
                    if(!wide){drawer=true;Refresh();}
                    focusId="nav-folder";key(Keys.Up);Refresh();
                    check(focusId=="nav-section-about"&&sectionArea.Contains(spots.Single(s=>s.id==focusId).r),
                        "S02-04 all settings remain reachable with large primary rows "+width);
                }
            }finally{
                Navigate("label");PreviewMetrics(originalUi);UpdateNavigation();
                Size=new Size(Px(1110),Px(790));Refresh();
            }
            click("extra");await Task.Delay(40);Refresh();
            var actions=spots.Where(s=>s.id.StartsWith("more-",StringComparison.Ordinal)).ToArray();
            check(captureMore&&popup?.Visible!=true&&actions.Length==6&&
                actions.Select(s=>s.id).SequenceEqual(new[]{"more-scroll","more-multi","more-part","more-hidpi","more-project","more-pdf"})&&
                actions.All(a=>!actions.Any(b=>a!=b&&a.r.IntersectsWith(b.r)))&&
                actions.All(s=>s.r.Top>spots.First(a=>a.id=="extra").r.Bottom),"S07-04 six extra actions grouped below quick commands");
            snap("capture-extra");key(Keys.Escape);Refresh();
            check(page=="label"&&!captureMore&&focusId=="extra"&&!spots.Any(s=>s.id=="more-pdf"),"Escape returns to More");
            var initialQuick=features.Layout.Quick;
            var main=visibleMain;
            try{
                features.Layout.Quick=new[]{"annotate","ocr","scroll","repeat"};
                visibleMain=main.Where(id=>id!="picker").ToArray();
                click("extra");Refresh();
                check(!spots.Any(s=>s.id=="more-scroll")&&spots.Any(s=>s.id=="more-qr")&&spots.Any(s=>s.id=="more-picker"),
                    "unpinned and hidden actions remain available without duplicates");
                Size=new Size(Px(610),Px(540));Refresh();ScrollTo(Math.Min(300,maxScroll));Refresh();snap("capture-extra-narrow");
            }finally{
                features.Layout.Quick=initialQuick;visibleMain=main;
                if(captureMore)Extra();
                Size=new Size(Px(1110),Px(790));ScrollTo(0);Refresh();
            }
            check(visibleSettings.Length==9&&visibleSettings.SequenceEqual(LayoutSpec.DefaultSections)&&
                !layout.Settings.Contains("profiles")&&!layout.Settings.Contains("video"),"nine top-level settings, no duplicate recording or profile entries");
            var legacy=SidebarLayout.Read(this,"1\n1\nlabel,picker,record,gallery\n-settings,video,look,-profiles,browser,about,help,-format");
            check(legacy.Settings.Length==9&&legacy.Settings[1]=="look"&&legacy.Hidden.SetEquals(new[]{"format"})&&
                legacy.Settings.Contains("about"),"preserve visibility and order when retiring legacy pages");
            Navigate("settings");await until(()=>!systemWaiting);Refresh();
            snap("pair-general-"+GetDpiForWindow(Handle));
            bool priorHints=mouseHints;
            try{
                mouseHints=false;
                FocusSetting("settings","mouse-hints");Refresh();
                var hoverSetting=spots.Single(s=>s.id=="mouse-hints");
                QueueHint(hoverSetting);key(Keys.F1);Refresh();
                check(!hintTimer.Enabled&&notice==hoverSetting.name&&!statusRect.IsEmpty,"F1 remains available with automatic hints disabled");
                key(Keys.Escape);Refresh();
            }finally{mouseHints=priorHints;ScrollTo(0);Refresh();}
            var savedSize=Size;
            try{
                Size=new Size(Px(610),Px(540));Refresh();
                bool AtRow(string target,string row)=>page==target&&focusId==row&&content.Contains(spots.Single(s=>s.id==row).r);
                FocusSetting("settings","files");key(Keys.Enter);Refresh();
                FocusSetting("files","cloud");key(Keys.Enter);Refresh();
                check(page=="cloud","deep preference opened from compact General list");
                key(Keys.Escape);Refresh();check(AtRow("files","cloud"),"Esc from cloud restores the file preferences row");
                key(Keys.Escape);Refresh();check(AtRow("settings","files"),"Esc from compact file preferences restores General row");
                int storedQuality=Value("Quality"),draftQuality=storedQuality==91?93:91;
                Navigate("format");EditFormat("Quality",draftQuality);Refresh();
                MenuRows("codec-0",new List<MenuRow>{new MenuRow("Формат",null){
                    children=new List<MenuRow>{new MenuRow("PNG",()=>{})}}});
                var group=popup.Items.OfType<MenuItemView>().Single();
                group.Select();group.ShowDropDown();await Task.Delay(40);
                check(popup.Visible&&group.DropDown.Visible,"nested menu open above pending format edits");
                key(Keys.Escape);await Task.Delay(40);Refresh();
                check(popup?.Visible==true&&!group.DropDown.Visible&&page=="format"&&Output("Quality")==draftQuality,
                    "Esc closes only the inner menu above pending format edits");
                key(Keys.Escape);Refresh();
                check(popup?.Visible!=true&&page=="format"&&Output("Quality")==draftQuality&&Value("Quality")==storedQuality,
                    "Esc closes only the popup, preserving the unsaved draft");
                key(Keys.Escape);Refresh();
                check(AtRow("settings","format")&&outputDraft==null&&Value("Quality")==storedQuality,
                    "second Esc discards format draft and restores its General row");
            }finally{Size=savedSize;Navigate("settings");await until(()=>!systemWaiting);Refresh();}
            var savedDetails=startupDetails;
            try{
                SystemInfo(2,0,@"C:\QA\Preview A\ShareY Preview.exe");Refresh();
                check(startupDetails&&spots.Any(s=>s.id=="replace-launch"),"New startup conflict opens the details");
                FocusSpot(spots.Single(s=>s.id=="launch-info"));key(Keys.Enter);Refresh();
                SystemInfo(2,0,@"C:\QA\Preview A\ShareY Preview.exe");Refresh();
                check(!startupDetails&&spots.Single(s=>s.id=="launch-info").name.Contains(T("Указана другая копия Preview"))&&
                    !spots.Any(s=>s.id=="replace-launch"),"Keyboard collapse survives status refresh and keeps conflict visible");
                SystemInfo(2,0,@"C:\QA\Preview B\ShareY Preview.exe");Refresh();
                check(startupDetails&&spots.Any(s=>s.id=="replace-launch"),"A different startup conflict reopens the details");
            }finally{
                startupDetails=savedDetails;QuerySystem();await until(()=>!systemWaiting);Refresh();
            }
            check(spots.Count(s=>s.id=="profiles")==1&&!spots.Any(s=>s.id.StartsWith("preset-")),"one link to profiles in General");
            click("profiles");Refresh();
            check(SectionId=="label"&&spots.Count(s=>s.id.StartsWith("preset-"))==4&&spots.Count(s=>s.id.StartsWith("slot-"))==3,
                "four built-in and three personal profiles together under Capture");
            click("back");Refresh();check(page=="settings","from General the profile page returns to General");
            Navigate("label");
            Find("Профили");key(Keys.Enter);Refresh();check(page=="profiles","profiles available through Ctrl+K");
            key(Keys.Alt|Keys.Up);Refresh();check(page=="label","profile parent is Capture");
            Find("Видео и GIF");key(Keys.Enter);Refresh();check(page=="video","advanced video settings available through Ctrl+K");
            key(Keys.Alt|Keys.Up);Refresh();check(page=="record","video parent is Recording");
            Navigate("label");Refresh();
            var choices=WindowChoices();
            check(choices[1].title.Contains("1:1")&&choices[2].title.Contains("HiDPI")&&choices.Count==choicesNow.Length+3,"S07-05 window modes and explanations in target menu");
            choices[1].run();check(testAction==1004,"window crop at 1:1, command 1004");
            choices[2].run();check(testAction==1005,"optional HiDPI crop, command 1005");
            var current=choicesNow;
            try{choicesNow=new Window[0];check(WindowChoices().Skip(1).All(e=>e.run==null),"no window disables both crop actions");}
            finally{choicesNow=current;}
            check(features.All.ContainsKey("hidpi")&&features.All["hidpi"].Enabled,"HiDPI layout and command search route");
            Find("Настроить захват из браузера");key(Keys.Enter);Refresh();
            check(page=="settings"&&browserExpanded,"S07-09 search expands browser settings inside General");
            await until(()=>!browserBusy);Refresh();
            check(!layout.Settings.Contains("browser")&&!visibleSettings.Contains("browser")&&SectionId=="settings"&&
                !spots.Any(s=>s.id=="nav-section-browser"||s.id.StartsWith("browser-tab-")),"S13 no sidebar entry, separate page or browser tabs");
            say("Browser discovery "+string.Join(", ",browserRows.Select(n=>browsers[n])));
            check(!browserRows.Contains(DefaultBrowser())||browserRows[0]==DefaultBrowser(),"default browser first");
            snap("browser-found");
            var installed=browserRows;var paths=browserPaths;var states=browserStates;
            try{
                browserRows=new[]{0,1,2};browserPaths=browserFiles;browserStates=new[]{"Empty","Empty","Empty"};
                Refresh();
                check(spots.Count(s=>s.id.StartsWith("browser-action-"))==3&&spots.Where(s=>s.id.StartsWith("browser-action-")).Select(s=>s.r.X).Distinct().Count()==1,"all browser actions visible and aligned");
                for(int i=0;i<3;i++){
                    string id="browser-action-"+i;
                    void Act(){FocusSetting("settings",id);click(id);}
                    simulatedBrowser=(target,op)=>target==i?"Empty":"Error";
                    ChangeBrowser(i,"info");Refresh();
                    check(browserStates[i]=="Empty"&&!browserBusy,"browser state "+browsers[i]);
                    check(ExtensionReady(i),"browser package has a local default language "+browsers[i]);
                    browserOpens.Clear();
                    Act();
                    check(browserOpens.Count==0&&browserStates[i]=="Empty","declined install opens nothing "+browsers[i]);
                    simulatedBrowser=(target,op)=>target!=i?"Error":op=="connect"?"Current":op=="disconnect"?"Empty":"Error";
                    Act();Refresh();
                    check(browserDetails==i&&browserRemoval<0&&browserOpens.SequenceEqual(new[]{managerUrls[i],ExtensionSelection(i)})&&
                        (i==0?File.Exists(ExtensionSelection(i)):Directory.Exists(ExtensionSelection(i))),"S13-04 correct installer handoff "+browsers[i]);
                    if(i==1)snap("browser-guided");
                    Act();Refresh();
                    check(browserRemoval==i&&browserOpens.Count==3&&browserOpens[2].StartsWith(managerUrls[i])&&
                        !spots.Any(s=>s.id=="browser-folder"),"disconnect launches removal screen only "+browsers[i]);
                    simulatedBrowser=(target,op)=>"Conflict";
                    ChangeBrowser(i,"info");Refresh();Act();
                    check(browserStates[i]=="Conflict"&&browserOpens.Count==3&&browserRemoval<0&&browserDetails==i&&
                        !spots.Any(s=>s.id=="browser-folder"||s.id=="browser-open"),
                        "foreign registration shows recovery advice only "+browsers[i]);
                    if(i==1)snap("browser-conflict");
                }
                browserPaths=new string[3];browserStates[0]="Current";
                simulatedBrowser=(target,op)=>target==0&&op=="disconnect"?"Empty":"Error";
                browserOpens.Clear();ChangeBrowser(0,"disconnect");
                check(!browserRows.Contains(0)&&browserOpens.Count==0,"can clear orphan registration after browser removal");
            }finally{browserRows=installed;browserPaths=paths;browserStates=states;simulatedBrowser=null;browserOpens.Clear();}
            key(Keys.Alt|Keys.Up);Refresh();
            check(page=="settings"&&!browserExpanded&&spots.Any(s=>s.id=="browser"),"collapse inline browser settings under General");
            Find("ShareY Render");key(Keys.Enter);await until(()=>!browserBusy);Refresh();
            check(page=="settings"&&browserExpanded,"search by extension name");
            foreach(string q in new[]{"О программе","Справка"}){
                Find(q);key(Keys.Enter);Refresh();
                check(page=="about"&&spots.Any(s=>s.id=="binds")&&spots.Any(s=>s.id=="licenses")&&
                    !visibleSettings.Contains("help")&&visibleSettings.Count(s=>s=="about")==1,"combined help and about from "+q);
            }
            snap("help-about");
            Navigate("settings");Refresh();
            check(!spots.Any(s=>s.id=="edit-sidebar"),"no sidebar editor left under General");
            Find("Боковая панель");key(Keys.Enter);await until(()=>look!=null&&!lookPending);Refresh();
            check(page=="look"&&focusId=="edit-sidebar"&&spots.Any(s=>s.id=="edit-sidebar"),"sidebar editor is in Appearance and found by Ctrl+K");
            var proposed=layout.Copy();proposed.Dense=true;
            ApplySidebar(proposed,false);Refresh();
            check(layout.Dense&&!File.Exists(LayoutFile),"sidebar density preview has not changed stored settings");
            ToggleDemo();SetBefore(true);Refresh();check(!layout.Dense,"Before uses original navigation");
            SetBefore(false);key(Keys.Escape);Refresh();
            check(page=="look"&&!look.preview&&layout.Dense,"Esc exits the demo while retaining the pending sidebar draft");
            key(Keys.Escape);Refresh();
            check(page=="settings"&&focusId=="look"&&layout.Encode()==baseline&&!File.Exists(LayoutFile),"Esc cancels sidebar draft and returns to its row");
            Navigate("label");Refresh();
            int originalMode=Value("Mode");
            foreach(var mode in new[]{1,2,0,originalMode}){
                Find(mode==1?"Светлая схема":mode==2?"Тёмная схема":"Системная схема");key(Keys.Enter);
                await until(()=>Value("Mode")==mode);Refresh();
                check((mode==0||c.light==(mode==1))&&ReadOptions()["Mode"]==mode.ToString(),"S30-03 Ctrl+K native scheme "+mode);
            }
            Navigate("look");await until(()=>look!=null&&!lookPending);Refresh();
            int draftMode=originalMode==1?2:1;
            Find(draftMode==1?"Светлая схема":"Тёмная схема");key(Keys.Enter);Refresh();
            check(look.work.Get("Mode")==draftMode&&ReadOptions()["Mode"]==originalMode.ToString(),"quick scheme respects unsaved appearance draft");
            Navigate("label");Refresh();check(Value("Mode")==originalMode,"cancelling appearance restores the saved mode");
            var clean=SidebarLayout.Read(this,"1\n1\nfake,picker,-record,picker\n-settings,-region,missing");
            check(!clean.Hidden.Contains("settings")&&!clean.Main.Contains("fake")&&clean.Main.Distinct().Count()==clean.Main.Length,
                "layout validates groups, duplicate IDs, pinned settings and new commands");
            CheckToolVisibility(check);
            using(var dialog=new SidebarDialog(this)){
                dialog.Show(this);
                CheckOrderFrame(dialog,"sidebar-order",check);
                CheckOrderDrag(dialog,"Sidebar",check);
                int shortHeight=dialog.Height;
                check(dialog.PreviewCount==layout.Main.Length&&dialog.TestItems.GetChildCount()==layout.Main.Length,
                    "The main group exposes every icon and accessible row");
                dialog.Drag(0,2);check(dialog.Result.Main[2]==layout.Main[0],"Mouse drag reorders sidebar entries");
                dialog.Undo();dialog.TestKey(Keys.Control|Keys.Down);
                check(dialog.Result.Main[1]==layout.Main[0],"Ctrl+arrow moves a sidebar entry");
                dialog.Undo();dialog.TestKey(Keys.Alt|Keys.Down);
                check(dialog.Result.Main[1]==layout.Main[0],"Alt+arrow moves a sidebar entry");
                dialog.Undo();dialog.TestKey(Keys.Space);
                check(dialog.Result.Hidden.Contains(layout.Main[0]),"Space toggles sidebar visibility");
                dialog.Undo();dialog.Group(true);
                check(dialog.Height>shortHeight&&dialog.TestItems.GetChildCount()==9,"Settings list adapts its height to all nine rows");
                CheckOrderFrame(dialog,"sidebar-settings",check);
                dialog.TestSelect(Array.IndexOf(dialog.Result.Settings,"settings"));dialog.TestKey(Keys.Space);
                check(!dialog.Result.Hidden.Contains("settings")&&dialog.TestItems.GetSelected().State.HasFlag(AccessibleStates.ReadOnly),
                    "General settings stay pinned and accessible");
                dialog.TestWidth(438);dialog.Group(false);CheckOrderFrame(dialog,"sidebar-order-narrow",check);
                dialog.Group(true);dialog.TestKey(Keys.End);CheckOrderFrame(dialog,"sidebar-settings-narrow",check);
                dialog.Group(false);
                dialog.Shift(2,1);dialog.Group(true);dialog.Shift(2,1);
                check(layout.Encode()==baseline&&dialog.Result.Main[1]=="gallery","personal layout changes on a draft only");
                var trial=dialog.Result;trial.Dense=true;trial.Hidden.Add("record");trial.Hidden.Add("region");
                SaveNavigation(trial);
            }
            LoadNavigation();Refresh();
            check(visibleMain[1]=="gallery"&&!visibleMain.Contains("record")&&!visibleSettings.Contains("region")&&layout.Dense&&
                spots.Any(s=>s.id=="nav-folder")&&spots.Any(s=>s.id=="nav-settings")&&!spots.Any(s=>s.id=="nav-record"),"compact custom order reloads, fixed destinations retained");
            focusId="nav-gallery";int previous=testAction;key(Keys.Down);Refresh();
            check(focusId=="nav-picker"&&testAction==previous&&page=="label","arrow crosses picker without launching");
            key(Keys.Control|Keys.Tab);Refresh();await until(()=>!refreshActive);Refresh();
            check(page=="gallery","Ctrl+Tab skips hidden record");
            var selection=files[312];SelectFile(selection,Keys.None);Refresh();ScrollTo(gallery.Top(312)+6);Refresh();
            int offset=scroll;
            key(Keys.Control|Keys.Tab);Refresh();
            check(page=="settings","Ctrl+Tab skips picker and file system commands");
            key(Keys.Alt|Keys.Left);Refresh();
            check(page=="gallery"&&selectedFiles.Contains(selection.Id)&&Math.Abs(scroll-offset)<2,"Alt+Left restores gallery anchor and selection");
            key(Keys.Alt|Keys.Right);Refresh();check(page=="settings","Alt+Right traverses forward history");
            key(Keys.Control|Keys.Shift|Keys.Tab);Refresh();check(page=="gallery","reverse cycle");
            Find("затемнение вокруг");key(Keys.Enter);Refresh();
            check(page=="region"&&focusId=="RegionDim"&&content.Contains(spots.First(s=>s.id=="RegionDim").r),
                "hidden setting reachable from Ctrl+K with focused control");
            key(Keys.Alt|Keys.Up);Refresh();check(page=="settings","navigate to parent");
            Navigate("cloud");Refresh();
            check(spots.Any(i=>i.id=="path-files"&&i.name==T("Файлы и папки"))&&
                spots.Any(i=>i.id=="path-settings"&&i.name==T("Настройки")),"S02-10 only deep settings have a parent path");
            key(Keys.Alt|Keys.Up);Refresh();
            check(page=="files"&&!spots.Any(i=>i.id=="path-files"),"S02-10 Alt+Up returns to file preferences");
            Navigate("cloud");Refresh();click("path-settings");Refresh();
            check(page=="settings","S02-10 root link from nested preferences");
            Find("Заголовок окна");key(Keys.Enter);
            await until(()=>look!=null&&!lookPending);Refresh();
            check(page=="look"&&focusId=="title"&&content.Contains(spots.First(i=>i.id=="title").r),
                "S03-01 deferred appearance search reveals correct field below the fold");
            Navigate("label");RevealSetting("look","font");Navigate("gallery");
            await until(()=>!lookPending);Refresh();
            check(page=="gallery"&&pendingSetting==null,"S03-01 cancelled appearance search does not move focus");
            Navigate("colors");hdrScreens=null;FocusSetting("colors","screens");Refresh();
            check(focusId=="update-monitors","S10-07 monitor search focuses refresh while the display list is loading");
            await until(()=>hdrScreens!=null);Refresh();
            check(focusId=="update-monitors"&&content.IntersectsWith(spots.Single(s=>s.id==focusId).r),"HDR refresh keeps the current focus in sight");
            var missing=new List<string>();
            foreach(var term in CatalogTerms.Settings){
                RevealSetting(term.page,term.target);
                if(term.page=="look")await until(()=>look!=null&&!lookPending);
                if(term.page=="region")await until(()=>!barPending);
                Refresh();
                var found=spots.FirstOrDefault(i=>i.id==focusId);
                if(found==null||!found.enabled||found.body&&!content.IntersectsWith(found.r))
                    missing.Add(term.page+"/"+term.target+"="+(focusId??"null"));
            }
            say("Search targets "+CatalogTerms.Settings.Length+", missed="+string.Join(" ",missing));
            check(missing.Count==0,"S03-01 every indexed setting focuses a visible field or its controlling option");
            Navigate("label");Refresh();
            Find("вес файла");snap("search-quality");
            key(Keys.Enter);Refresh();check(page=="format"&&focusId!=null&&focusId.Contains("Quality"),"task synonym jumps to quality slider");
            key(Keys.Escape);Refresh();
            Find("PrtScr");check(spots.First(s=>s.id=="result-0").name.Contains(T("Выключено")),"shortcut search includes disabled status");
            key(Keys.Enter);Refresh();check(page=="binds"&&focusId=="binding-0","shortcut entry focuses corresponding reassignment");
            Find("ножницы");check(spots.First(s=>s.id=="result-0").name==T("Выделить область"),"capture synonym found");
            key(Keys.Escape);Find("Запись экрана");key(Keys.Enter);Refresh();check(page=="record","hidden page still discoverable");
            Find("Рассвет");var cache=matchingFiles;Refresh();check(cache==matchingFiles&&cache.Length>0,"file search cached across hover paints");
            key(Keys.Escape);
            SaveNavigation(null,true);check(layout.Encode()==baseline&&!File.Exists(LayoutFile),"reset menu without touching installation or modules");
        }finally{
            SaveNavigation(original,!custom);Navigate("gallery");Refresh();Deselect();ScrollTo(0);Refresh();
            Navigate("label");Size=size;Refresh();
        }
    }
 }
}
#endif
