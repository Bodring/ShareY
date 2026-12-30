#if PREVIEW_TEST
using System;
using System.IO;
using System.Linq;
using System.Drawing;
using System.Windows.Forms;
using System.Collections.Generic;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private static void TestBlurAxes(Action<bool,string> check){
        using(var probe=new Bitmap(381,377,System.Drawing.Imaging.PixelFormat.Format32bppRgb))
        using(var paint=Graphics.FromImage(probe))
        using(var frame=new BufferDC(paint,probe.Size,true)){
            foreach(int radius in new[]{3,4,5,6,7,8,9,10,11,12,13,14,15,16,18,19,20,21,24,28,34}){
                using(var g=frame.Begin()){
                    g.Clear(Color.Black);
                    g.FillRectangle(Brushes.White,82,80,210,210);
                }
                if(!frame.Blur(radius))throw new Exception("Native blur not available");
                frame.Draw(paint,new Rectangle(Point.Empty,probe.Size));
                int delta=0;
                for(int i=-38;i<=38;i++){
                    int x=probe.GetPixel(82+i,180).R,y=probe.GetPixel(182,80+i).R;
                    delta=Math.Max(delta,Math.Abs(x-y));
                }
                int edge=probe.GetPixel(182,80).R;
                check(delta<=3&&edge>100&&edge<178&&probe.GetPixel(180,180).R>=253,
                      "symmetric Gaussian radius "+radius+" px, peak XY difference "+delta);
            }
        }
    }
    private void CaptureSheet(OptionsDialog editor,Action<bool,string> check,string dir,string key){
        Refresh();editor.Refresh();
        var cache=surface;
        int passes=cache.passes;
        Refresh();editor.Refresh();
        check(cache==surface&&surface==dimmedSurface&&cache.passes==passes&&
            (!TransparentEffects||cache.blurred),"cached backdrop "+key+" "+ClientSize+" native blur="+cache.blurred+" "+cache.blurTime+"/"+cache.lastPass+" ms");
        var offset=PointToClient(editor.PointToScreen(Point.Empty));
        var rect=new Rectangle(offset,editor.ClientSize);
        check(modalDepth==1&&modalSheet==editor&&(editor.Owner==this||editor.Owner is OptionsDialog)&&editor.FormBorderStyle==FormBorderStyle.None&&
            ClientRectangle.Contains(rect)&&Math.Abs(rect.Left+rect.Right-ClientSize.Width)<=2&&
            Math.Abs(rect.Top+rect.Bottom-ClientSize.Height)<=2,"sheet centered inside its dimmed owner "+key);
        void Print(Control surface,Bitmap bmp){
            using(var g=Graphics.FromImage(bmp)){
                var hdc=g.GetHdc();bool printed;
                try{printed=PrintWindow(surface.Handle,hdc,1);}finally{g.ReleaseHdc(hdc);}
                check(printed,"PrintWindow "+surface.Name+" "+bmp.Width+"x"+bmp.Height);
            }
        }
        using(var panel=new Bitmap(rect.Width,rect.Height))
        using(var page=new Bitmap(ClientSize.Width,ClientSize.Height)){
            Print(this,page);Print(editor,panel);
            panel.Save(Path.Combine(dir,key+".png"),System.Drawing.Imaging.ImageFormat.Png);
            // Both hidden windows use their actual client sizes and offset.
            using(var g=Graphics.FromImage(page)){
                g.TranslateTransform(offset.X,offset.Y);
                if(editor.Region!=null)g.SetClip(editor.Region,System.Drawing.Drawing2D.CombineMode.Intersect);
                g.DrawImageUnscaled(panel,0,0);
            }
            page.Save(Path.Combine(dir,key+"-context.png"),System.Drawing.Imaging.ImageFormat.Png);
        }
    }
    private async Task TestNamedPalettes(Action<bool,string> check,Action<string> snap,Action<string> click,Func<Func<bool>,Task> wait,string dir){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        string first=ThemeFile("Север"),second=ThemeFile("Абрикос");
        if(File.Exists(first)||File.Exists(second))throw new InvalidOperationException("Expected an empty test library");
        ChangeLook("Mode",2);Refresh();
        var original=look.work.Copy();
        var expected=await LookRequest(0);
        check(ThemeNameValid("Север 🌿")&&new[]{"CONIN$","COM².txt","NUL .txt","LPT1","Путь/файл","\uD800","\uDC00","  "}.All(n=>!ThemeNameValid(n)),
            "theme names accept complete emoji and reject devices, paths and partial Unicode");
        void Create(string label,bool skip,bool duplicate){
            bool opened=false;Exception issue=null;
            using(var timer=new Timer{Interval=85}){
                timer.Tick+=(s,e)=>{
                    var d=Application.OpenForms.OfType<OptionsDialog>().FirstOrDefault(f=>f.Name=="theme-creator");
                    if(d==null)return;
                    timer.Stop();
                    try{
                        T Get<T>(string name)where T:Control=>(T)d.Controls.Find(name,true).Single();
                        var title=Get<TextBox>("theme-name");var input=Get<TextBox>("hex");
                        var ok=(Button)d.AcceptButton;var cancel=(Button)d.CancelButton;
                        check(!ok.Enabled&&ok.Size==cancel.Size&&cancel.Top==ok.Top&&cancel.Right<ok.Left,
                            "named palette requires a name and uses a balanced footer");
                        title.Text="con";check(!ok.Enabled,"reserved name blocked before creating a file");
                        title.Text=label;
                        if(c.light&&skip&&!duplicate){
                            CaptureSheet(d,check,dir,"theme-creator-light");
                            opened=true;cancel.PerformClick();return;
                        }
                        var link=Get<CheckBox>("shared-colors");link.Checked=false;
                        Get<Button>("swatch-Accent").PerformClick();
                        if(label=="Север"&&!skip){
                            string initial=input.Text;
                            input.Text="#FF6D47";Get<Button>("palette-light").PerformClick();
                            input.Text="#445588";Get<Button>("palette-dark").PerformClick();
                            Get<Button>("original").PerformClick();
                            check(input.Text==initial&&link.Checked==look.linked&&!Get<Button>("original").Enabled,
                                "palette reset restores shared state and both day and night drafts");
                            link.Checked=false;
                        }
                        input.Text=label=="Север"?"#7EDBCC":"#FFAE81";
                        Get<Button>("palette-light").PerformClick();
                        input.Text="#345998";Get<Button>("palette-dark").PerformClick();
                        check(input.Text==(label=="Север"?"#7EDBCC":"#FFAE81")&&ok.Enabled,"day and night keep separate HEX values");
                        if(label=="Север"&&!skip)CaptureSheet(d,check,dir,"theme-creator");
                        opened=true;
                        if(duplicate){
                            using(var inner=new Timer{Interval=80}){
                                inner.Tick+=(a,b)=>{
                                    var other=Application.OpenForms.OfType<OptionsDialog>().FirstOrDefault(f=>f!=d);
                                    if(other==null)return;
                                    inner.Stop();
                                    try{
                                        var actions=other.Controls.OfType<Button>().OrderBy(button=>button.Left).ToArray();
                                        check(actions.Length==3&&actions.Select(button=>button.Bounds.Size).Distinct().Count()==1&&
                                            actions.Select(button=>button.Top).Distinct().Count()==1&&actions[1].DialogResult==DialogResult.Yes&&
                                            actions[2]==other.AcceptButton,"equal collision buttons, copy is safe default");
                                        check(d.Opacity==0,"only the active modal sheet is visible");
                                        CaptureSheet(other,check,dir,"theme-conflict");
                                    }catch(Exception ex){issue=ex;}
                                    finally{other.DialogResult=DialogResult.Cancel;}
                                };
                                inner.Start();ok.PerformClick();
                            }
                            check(d.Visible&&title.Text==label&&input.Text=="#7EDBCC","declining name collision retains the full draft");
                        }
                        if(skip)cancel.PerformClick();else ok.PerformClick();
                    }catch(Exception error){issue=error;d.DialogResult=DialogResult.Cancel;}
                };
                timer.Start();click("new-theme");
            }
            if(issue!=null)throw issue;
            check(opened&&modalDepth==0&&Enabled,"named editor closes and restores owner");
        }
        try{
            ChangeLook("Mode",1);Refresh();
            Create("Север",true,false);
            Refresh();check(dimmedSurface==null&&!File.Exists(first),"light sheet cancellation restores sharp owner");
            ChangeLook("Mode",2);Refresh();
            Create("Север",false,false);
            await wait(()=>!lookPending&&look.saved.Any(item=>item.path==first));Refresh();
            var bytes=File.ReadAllText(first);
            check(look.activeFile==first&&look.work.Get("Accent")==0xccdb7e&&look.work.Get("OtherAccent")==0x985934&&
                look.work.Get("Background")==ThemeDocument.Automatic&&!look.linked,"creation preserves automatic backgrounds and two accents");
            Create("Север",true,true);
            check(File.ReadAllText(first)==bytes,"duplicate cancelled without overwriting original");
            Create("Абрикос",false,false);
            await wait(()=>!lookPending&&look.saved.Any(item=>item.path==second));Refresh();
            var a=spots.Single(s=>s.id=="saved-theme-0");var b=spots.Single(s=>s.id=="saved-theme-1");
            var plus=spots.Single(s=>s.id=="new-theme");
            check(a.name=="Абрикос"&&b.name=="Север"&&a.r.Size==b.r.Size&&plus.r.Size==b.r.Size&&
                plus.r.Y*logicalW+plus.r.X>b.r.Y*logicalW+b.r.X,"two custom tiles in order and plus always last");
            snap("appearance-custom");
            ChangeLook("Mode",1);Refresh();
            int index=look.work.Get("FontIndex")==11?0:11;
            ChangeLook("FontIndex",index);Refresh();
            click(b.id);await wait(()=>!lookPending);Refresh();
            check(look.activeFile==first&&look.work.Get("Accent")==0x985934&&look.work.Get("OtherAccent")==0xccdb7e&&
                look.work.Get("FontIndex")==index&&look.work.Get("Mode")==1&&await LookRequest(0)==expected,
                "saved swatch applies both palettes without changing font, day mode or saved settings");
            look.activeFile=null;RefreshSavedPalettes(true);
            await wait(()=>look.activeFile==first);
            check(look.activeFile==first,"named palette can be recovered after reopening in the opposite mode");
            // Check the gallery against the native importer's canonical IDs.
            // The second file belongs only to this test and is removed below.
            var old=look.work.Copy();
            int variants=0;
            foreach(bool day in new[]{true,false}){
                old.SwitchMode(day?1:2,day);
                foreach(int id in new[]{1,2,3,4,5,6,12,24}){
                    old.Set("Theme",id);old.Set("OtherTheme",id);
                    File.WriteAllText(second,old.Encode());
                    var tile=new SavedPalette(second);
                    var imported=ThemeDocument.Parse(await LookRequest(1,old.Encode()));
                    if(!tile.Matches(imported))throw new Exception($"Saved palette {id} day={day}");
                    imported.Set("OtherAccent",imported.Get("OtherAccent")^1);
                    if(tile.Matches(imported))throw new Exception("The opposite accent must still match");
                    variants++;
                }
            }
            check(variants==16,"legacy theme IDs keep the saved swatch selected on both sides");
        }finally{
            if(File.Exists(first))DeleteNamedTheme(first);
            if(File.Exists(second))DeleteNamedTheme(second);
            look.Set(original);look.saved=Array.Empty<SavedPalette>();look.paletteRequest++;
            ShowLook();Refresh();
        }
    }
    private void TestLightPalettes(Action<bool,string> check){
        int pairs=0;
        void CheckControls(Palette p){
            if(Contrast(p.rangeAccent,p.rangeTrack)<3||Contrast(p.rangeAccent,p.paper)<3||
               Contrast(p.offTrack,p.offThumb)<3||Contrast(p.offHover,p.offThumb)<3||
               Contrast(p.accent,p.onThumb)<3||Contrast(p.HoverFill(p.accent,p.ink,.15),p.onThumb)<3||
               p.offTrack==p.disabledTrack||p.rangeAccent==p.disabledFill)
                throw new Exception($"Switch or slider contrast, {HexColor(p.paper)} / {HexColor(p.accent)}");
        }
        for(int id=0;id<themes.Length;id++){
            Color Tone(int k)=>ColorTranslator.FromHtml(themes[id][k]);
            CheckControls(new Palette(Tone(1),Tone(2),Tone(3),false,id==14));
            double previous=0;
            for(int lift=55;lift<=145;lift+=5){
                var metrics=InterfaceValues.Default.Copy();metrics.Set("lift",lift);
                var p=new Palette(Tone(4),Tone(5),Tone(6),true,id==14){Metrics=metrics};
                TunePalette(p);
                double frame=Contrast(Color.Black,p.frame),page=Contrast(Color.Black,p.paper),row=Contrast(Color.Black,p.card);
                if(!(frame<page&&page<row&&row>=previous&&p.TargetSurface==p.card&&p.accent==Tone(6)))
                    throw new Exception($"Light surface order, palette {id}, lift {lift}");
                previous=row;
                if(p.SearchSurface.ToArgb()!=Color.White.ToArgb()||p.SearchEdge(false,false)==p.SearchEdge(false,true)||
                    Contrast(p.SearchSurface,p.SearchEdge(true,false))<3)
                    throw new Exception($"Search fill and focus, palette {id}, lift {lift}");
                foreach(var bg in new[]{p.frame,p.paper,p.card,p.field,p.SearchSurface,p.button,p.active,p.hover,p.AreaHighlight(true),
                                        p.HoverFill(p.SegmentTrack,p.ink,.14)}){
                    if(Contrast(bg,p.ink)<4.5||Contrast(bg,p.sub)<4.5)
                        throw new Exception($"Light caption contrast, palette {id}, lift {lift}, {HexColor(bg)}");
                }
                if(Contrast(p.nav,p.navInk)<4.5||Contrast(p.nav,p.navSub)<4.5||Contrast(p.nav,p.accentText)<3||
                   Contrast(p.active,p.accentText)<4.5||Contrast(p.accent,p.onAccent)<4.5||
                   Contrast(p.HoverFill(p.accent,p.onAccent,.16),p.onAccent)<4.5)
                    throw new Exception($"Light controls, palette {id}, lift {lift}");
                CheckControls(p);
                pairs++;
            }
            for(int dim=80;dim<=120;dim+=2){
                var metrics=InterfaceValues.Default.Copy();metrics.Set("dim",dim);
                var p=new Palette(Tone(4),Tone(5),Tone(6),true,id==14){Metrics=metrics};
                TunePalette(p);
                if(Contrast(p.nav,p.navSub)<4.5)throw new Exception($"Navigation caption, palette {id}, dim {dim}");
            }
        }
        check(pairs==themes.Length*19,$"{pairs} light palettes and lift values, labels, navigation and controls");
        CheckControls(new Palette(RGB(0x555555),Color.White,RGB(0x00FF00),false,false));
        CheckControls(new Palette(Color.White,Color.Black,Color.White,true,false));
        var dark=new Palette(RGB(0x101114),RGB(0xf2f2f3),RGB(0x9c9fff),false,true);
        TunePalette(dark);
        check(dark.frame==RGB(0x121319)&&dark.paper==RGB(0x191a22)&&dark.card==RGB(0x20212b)&&dark.nav==dark.active&&
            dark.SearchSurface==dark.field&&dark.SearchEdge(true,false)==dark.accent&&dark.SearchEdge(false,false)==dark.line,
            "unchanged dark Linear surfaces");
        var reversed=new Palette(RGB(0x202022),Color.White,Color.Red,true,false);
        check(!reversed.LightPaper&&reversed.TargetSurface==reversed.button,"custom dark background in light slot");
    }
    private void TestPaletteDialog(Action<bool,string> check,string dir){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        TestLightPalettes(check);
        var sample=new Random(345680);
        for(int i=0;i<4096;i++){
            Color paper=RGB(sample.Next(1<<24)),ink=RGB(sample.Next(1<<24)),fixedInk=ReadableInk(paper,ink);
            if(Contrast(paper,fixedInk)<4.5||Contrast(paper,ink)>=4.5&&ink.ToArgb()!=fixedInk.ToArgb())
                throw new Exception("Contrast pair "+HexColor(paper)+", "+HexColor(ink));
        }
        check(true,"4096 text and background pairs, 4.5 minimum and no change to legible colors");
        string draft=look.work.Encode();
        bool visited=false;Exception error=null;
        using(var waitDialog=new Timer{Interval=110}){
            waitDialog.Tick+=(s,e)=>{
                var dlg=Application.OpenForms.Cast<Form>().FirstOrDefault(f=>f.Name=="palette-editor");
                if(dlg==null)return;
                waitDialog.Stop();
                try{
                    T Find<T>(string id)where T:Control=>(T)dlg.Controls.Find(id,true).Single();
                    var hex=Find<TextBox>("hex");var accept=(Button)dlg.AcceptButton;
                    var fix=Find<Button>("readable");var revert=Find<Button>("original");
                    var copy=Find<Button>("copy-hex");var sampler=Find<Button>("sample-color");
                    void SelectChannel(string id)=>Find<Button>("swatch-"+id).PerformClick();
                    string Read(string id){SelectChannel(id);return hex.Text;}
                    var start=Read("Background")+Read("Foreground")+Read("Accent");
                    check(!revert.Enabled&&dlg.Controls.Find("hex",true).Length==1&&copy.Enabled&&
                        new[]{"Background","Foreground","Accent"}.All(k=>Find<Button>("swatch-"+k).AccessibleDescription.StartsWith("#")),
                        "one linked color editor, copy and three accessible chips");
                    var oldState=flags;
                    testAction=0;lastCopyTest=null;sampler.PerformClick();
                    check(testAction==2002&&!sampler.Enabled&&paletteSample!=null,"S25-08 request non-copying screen picker only for selected accent");
                    OnNative(Event.Color,0xFFAB70,1,"");OnNative(Event.Done,oldState&1,0,"");
                    check(hex.Text=="#70ABFF"&&lastCopyTest==null&&sampler.Enabled&&paletteSample==null,"BGR result returned to selected color, no clipboard");
                    var previous=Read("Background");
                    sampler.PerformClick();OnNative(Event.Done,oldState&1,0,"");
                    OnNative(Event.Color,0x123456,1,"");
                    check(hex.Text==previous&&Read("Accent")=="#70ABFF"&&lastCopyTest==null&&sampler.Enabled,"Esc and obsolete reply leave the draft unchanged");
                    revert.PerformClick();SelectChannel("Background");hex.Text="x9x";
                    check(!accept.Enabled&&!copy.Enabled&&!fix.Enabled&&revert.Enabled,"invalid HEX refuses apply, copy and suggestion");
                    hex.Text="#abc";SelectChannel("Foreground");hex.Text="#ABC";lastCopyTest=null;copy.PerformClick();
                    check(lastCopyTest=="#AABBCC"&&fix.Enabled&&!accept.Enabled,"short HEX copied in uppercase without accessing clipboard");
                    string brand=Read("Accent");fix.PerformClick();
                    check(ParseColor(Read("Background"),out var surface)&&ParseColor(Read("Foreground"),out var adjusted)&&Contrast(surface,adjusted)>=4.5&&
                        Read("Background")=="#AABBCC"&&Read("Accent")==brand&&!fix.Enabled&&accept.Enabled,"suggestion changes only ink and meets target");
                    var red=Find<ColorBar>("channel-R");
                    red.AccessibilityObject.Value="18";
                    check(hex.Text.StartsWith("#12")&&red.AccessibilityObject.Value=="18","RGB adjustment changes active HEX");
                    revert.PerformClick();
                    check(!revert.Enabled&&start==Read("Background")+Read("Foreground")+Read("Accent"),"palette restore");
                    SelectChannel("Foreground");hex.Text="#777787";dlg.Refresh();
                    using(var bmp=new Bitmap(dlg.ClientSize.Width,dlg.ClientSize.Height))
                    using(var g=Graphics.FromImage(bmp)){
                        var dc=g.GetHdc();bool printed;
                        try{printed=PrintWindow(dlg.Handle,dc,1);}finally{g.ReleaseHdc(dc);}
                        check(printed,"PrintWindow palette-editor "+bmp.Width+"x"+bmp.Height);
                        bmp.Save(Path.Combine(dir,"palette-editor.png"),System.Drawing.Imaging.ImageFormat.Png);
                    }
                    sampler.PerformClick();
                    visited=true;
                }catch(Exception ex){error=ex;}finally{dlg.DialogResult=DialogResult.Cancel;}
            };
            waitDialog.Start();ColorDialog();
        }
        if(error!=null)throw error;
        OnNative(Event.Color,0x11CCAA,1,"");
        check(visited&&paletteSample==null&&look.work.Encode()==draft,"cancel disconnects sampler and leaves the draft unchanged");
    }
    private async Task TestWindowOptions(Action<bool,string> check,Action<string> say,Action<string> snap,
        Action<string> click,Action<Keys> key,Func<Func<bool>,Task> wait,string dir){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        var original=Bounds;var old=await LookRequest(0);
        int packBefore=pack,prefTitle=savedTitle;
        bool prefTone=savedTone;
        string defaults=FrameStyle(prefTitle,prefTone);
        try{
            GalleryProfile.Atomic(FramePath,"3|3|1",System.Text.Encoding.UTF8);ReadFrameStyle();
            check(savedTitle==3&&savedTone&&FrameStyle(savedTitle,savedTone)=="1|3|1","old M3a title and hover style retained on M1");
            GalleryProfile.Atomic(FramePath,defaults,System.Text.Encoding.UTF8);ReadFrameStyle();
            foreach(var display in Screen.AllScreens){
                Navigate("label");Location=new Point(display.WorkingArea.Left+18,display.WorkingArea.Top+18);
                await Task.Delay(260);SetMinimum();Size=new Size(ScalePx(620),ScalePx(525));Refresh();
                var before=Bounds;
                Navigate("look");await wait(()=>look!=null&&!lookPending);
                DefaultLook();Refresh();
                var dpi=GetDpiForWindow(Handle);
                say("Window settings "+dpi+" DPI "+nameof(display)+" "+display.WorkingArea);
                check(WindowTitle==0&&!TintArea&&spots.All(s=>s.id!="radius"),"default heading, untinted hover and fixed M1 surface geometry");
                var toggle=spots.First(s=>s.id=="collapse").r;
                for(int t=0;t<4;t++){
                    look.title=t;ShowLook();Refresh();
                    check(WindowTitle==t&&spots.First(s=>s.id=="collapse").r==toggle,"S26-07 title option "+t+" keeps fold position");
                }
                look.title=2;look.tone=true;ShowLook();Refresh();
                SetBefore(true);Refresh();
                check(WindowTitle==prefTitle&&TintArea==prefTone,"S24-02 S26-07 before includes title and highlight");
                SetBefore(false);Refresh();
                check(WindowTitle==2&&TintArea,"after includes pending title and highlight");
                FocusSpot(spots.First(s=>s.id=="scale"));Refresh();
                key(Keys.Home);Refresh();
                check(requestedZoom==75&&content.Contains(spots.First(s=>s.id=="scale").r),"S28-01 keyboard lower limit");
                key(Keys.Up);Refresh();check(requestedZoom==80,"up five");
                key(Keys.Shift|Keys.Down);Refresh();check(requestedZoom==79,"shift down one");
                key(Keys.Alt|Keys.D0);Refresh();check(requestedZoom==100,"Alt+0 resets the draft");
                click("scale");
                var box=spots.First(s=>s.id=="scale").r;
                check(numberInput?.Parent is DesktopField&&numberInput.Parent.Bounds==D(box)&&
                    numberInput.TextAlign==HorizontalAlignment.Center&&box.Height==InputHeight,"inline zoom geometry "+dpi);
                snap("zoom-input-"+dpi);
                numberInput.Text="201";key(Keys.Enter);
                check(numberInput!=null&&requestedZoom==100,"reject out-of-range zoom");
                numberInput.Text="117";key(Keys.Escape);
                check(numberInput==null&&requestedZoom==100&&Editing,"cancel exact zoom only");
                click("scale");numberInput.Text="142";
                ScrollTo(0);Refresh();
                check(numberInput==null&&requestedZoom==100,"scroll cancels exact zoom");
                FocusSpot(spots.First(s=>s.id=="scale"));Refresh();
                click("scale");numberInput.Text="116";key(Keys.Up);key(Keys.Enter);
                check(numberInput==null&&requestedZoom==117,"S28-02 native input exact 117 percent");
                click("scale-plus");check(requestedZoom==122,"step button adds five");
                click("scale-minus");check(requestedZoom==117,"step button subtracts five");
                click("scale-reset");check(requestedZoom==100,"visible scale reset");
                focusId="scale";key(Keys.End);Refresh();
                say("Scale field "+spots.First(s=>s.id=="scale").r+" in "+content+" scrolled "+scroll+" actual "+scale);
                check(requestedZoom==200&&content.Contains(spots.First(s=>s.id=="scale").r)&&display.WorkingArea.Contains(Bounds),
                    "S28-01 200 percent fits available display and keeps control visible");
                snap("zoom-limit-"+dpi);
                key(Keys.Alt|Keys.NumPad0);Refresh();check(requestedZoom==100,"Alt+NumPad0");
                SetLookScale(115);Refresh();
                Navigate("label");Refresh();
                check(requestedZoom==100&&Bounds==before&&WindowTitle==prefTitle&&TintArea==prefTone,
                    "S24-08 cancel restores the unscaled window, title and hover");
            }
            Bounds=original;await Task.Delay(260);SetMinimum();
            Navigate("look");await wait(()=>look!=null&&!lookPending);DefaultLook();Refresh();
            look.title=1;look.tone=true;
            SetLookScale(115);Refresh();
            TestPaletteDialog(check,dir);
            await SaveLook(look);Refresh();
            check(Value("Scale")==115&&requestedZoom==115&&WindowTitle==1&&TintArea,"S28-02 save 115 and both window options");
            ToTray();Open();await wait(()=>ready&&!refreshActive);Refresh();
            check(requestedZoom==115&&WindowTitle==1&&TintArea,"reload title, highlight and exact scale");
            hoverId="area";snap("capture-area-accent");hoverId=null;
            key(Keys.Alt|Keys.D0);await wait(()=>Value("Scale")==100&&requestedZoom==100);
            check(ThemeDocument.Parse(await LookRequest(0)).Get("Scale")==100&&WindowTitle==1&&TintArea,
                "Alt+0 outside appearance persists only the zoom");
        }finally{
            if(look!=null)EndLook(false);
            await LookRequest(2,old,packBefore);
            GalleryProfile.Atomic(FramePath,defaults,System.Text.Encoding.UTF8);
            ReadFrameStyle();
            LoadOptions(true);Navigate("label");Bounds=original;Refresh();
        }
    }
    private async Task TestAppearance(Action<bool,string> check,Action<string> say,Action<string> snap,Action<string> click,
        Action<Keys> key,Func<Func<bool>,Task> wait,string dir){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        string path=Path.Combine(dir,"look-data");
        string iconsPath=Path.Combine(path,"icons");
        Directory.CreateDirectory(Path.Combine(iconsPath,"common"));
        Directory.CreateDirectory(Path.Combine(iconsPath,"sharey"));
        string sample=Path.Combine(path,"round-trip.ini");
        string font=Path.Combine(Program.Home,"Fonts","IBMPlexMono-Regular.ttf");
        string existing=await LookRequest(0);
        var savedBounds=Bounds;
        int oldPack=pack;
        string savedStyle=FrameStyle(savedTitle,savedTone);
        string oldActive=null;
        if(File.Exists(ActivePack)){oldActive=TempPack();File.Copy(ActivePack,oldActive);}
        var previous=ThemeDocument.Parse(existing);
        async Task OpenAppearance(){
            Navigate("look");await wait(()=>look!=null&&!lookPending);Refresh();
        }
        try{
            await OpenAppearance();
            DefaultLook();Refresh();
            say("Type="+typeface.Name+" GDI regular="+Face(14).Name+" heading="+Face(27,true).Name);
            check(typeface.Name=="Inter"&&Face(14).Name.Contains("Inter"),"selected private Inter font");
            check(look.work.Get("Theme")==14&&look.work.Get("Mode")==0&&c.light==SystemDay&&sheet.Right==logicalW-rim&&pack==0,"S24-07 default layout, Windows mode, Inter and glyphs");
            check(spots.Count(s=>s.id.StartsWith("theme-"))==6&&spots.Any(s=>s.id=="new-theme")&&!spots.Any(s=>s.id=="my-themes"||s.id=="all-themes")&&
                spots.Count(s=>s.id.StartsWith("day-"))==3,"six featured palettes, dark, light and follow Windows");
            foreach(bool day in new[]{false,true}){
                ChangeLook("Mode",day?1:2);
                check(c.light==day&&Value("Theme")==14&&Contrast(c.paper,c.ink)>4.5,"one readable default family, day="+day);
            }
            var options=new Dictionary<string,string>{{"Mode","0"},{"PaletteSide","2"},{"Theme","14"},{"OtherTheme","14"},
                {"Accent","42"},{"OtherAccent","123"}};
            MatchPalette(options,true);MatchPalette(options,true);
            check(options["Accent"]=="123"&&options["OtherAccent"]=="42"&&options["PaletteSide"]=="1","S24-08 Windows goes light, repeat notification idempotent");
            MatchPalette(options,false);options["Mode"]="2";MatchPalette(options,true);
            check(options["Accent"]=="42"&&options["OtherAccent"]=="123"&&options["PaletteSide"]=="2","S24-08 Windows goes dark, manual setting retained");
            Refresh();
            snap("appearance-all");
            check(spots.Any(s=>s.id=="new-theme")&&themeChoices.Distinct().Count()==6&&themeChoices.All(i=>spots.Any(s=>s.id=="theme-"+i)),
                "S25-02 six built-in themes and one personal section");
            TestBlurAxes(check);
            await TestNamedPalettes(check,snap,click,wait,dir);
            ChangeLook("Theme",19);Refresh();
            check(Value("Theme")==19&&spots.Any(s=>s.id=="theme-19")&&spots.Count(s=>s.id.StartsWith("theme-"))==6,
                "S25-03 legacy family stays visible within six slots");
            click("theme-14");Refresh();
            check(Value("Theme")==14&&look.linked,"S25-04 Linear restored without changing layout");
            int sides=0;
            foreach(int id in new[]{14,10,19,24,16,9,20,13,23,18,1,22,17,15,7,8,21,11}){
                foreach(int mode in new[]{1,2}){
                    ChangeLook("Mode",mode);ChangeLook("Theme",id);
                    if(Contrast(c.paper,c.ink)>4.5&&c.light==(mode==1))sides++;
                }
            }
            check(sides==36,"36 legacy background and text pairs remain compatible");
            DefaultLook();Refresh();
            check(!spots.Any(s=>s.id.StartsWith("frame-"))&&sheet.Right==logicalW-rim,"S24-01 M1 only, no retired layouts offered");
            snap("appearance-palettes");
            ChangeLook("Theme",10);click("day-1");
            check(look.linked&&Value("Theme")==10&&c.light,"S25-01 linked scheme");
            int unchangedPack=pack;
            var unchangedFont=typeface.Name;
            click("color-1");Refresh();
            check(Value("Accent",ThemeDocument.Automatic)==ColorTranslator.ToWin32(RGB(accents[1])),"S25-07 choose a quick accent");
            FocusSpot(spots.First(s=>s.id=="colors-reset"));Refresh();click("colors-reset");Refresh();
            check(Value("Accent",ThemeDocument.Automatic)==ThemeDocument.Automatic&&Value("Theme")==10&&pack==unchangedPack&&
                sheet.Right==logicalW-rim&&unchangedFont==typeface.Name,"S25-13 colors-only reset preserves font, layout, pack and family");
            LinkPalettes();ChangeLook("Theme",19);ChangeLook("Mode",2);
            check(Value("Theme")==10&&!c.light,"independent palette dark");
            ChangeLook("Mode",1);
            check(Value("Theme")==19&&c.light,"independent palette light");
            check(ParseColor("#A3F",out var shortHex)&&HexColor(shortHex)=="#AA33FF"&&ParseColor("12abCD",out var fullHex)&&
                ColorTranslator.ToWin32(fullHex)==0xCDAB12&&!ParseColor("###",out _)&&!ParseColor("0000000",out _)&&
                !ParseColor("#111xxz",out _)&&Contrast(Color.White,Color.White)==1,"S25 HEX validation and COLORREF");
            ChangeLook("Accent",0xCCAABB);
            string draftText=look.work.Encode();
            await WriteTheme(look,sample,true);
            var skipped=new List<string>();
            var imported=await ReadTheme(sample,skipped);
            check(imported.Get("Theme")==19&&imported.Get("OtherTheme")==10&&imported.Get("Accent")==0xCCAABB&&
                !File.ReadAllText(sample).Contains(Program.Profile)&&!imported.Keys.Any(k=>new[]{"Folder","Keys","LanguageId","Password","SidebarSlim"}.Contains(k)),
                "S24-06 both sides, BGR accent, no user paths, language, credentials or hotkeys");
            var keyName="QA "+Guid.NewGuid().ToString("N");
            string firstName=ThemeFile(keyName),secondName=null;
            try{
                await WriteTheme(look,firstName,false);
                using(var choice=new ThemeConflict(this,keyName)){
                    check(((Button)choice.AcceptButton).DialogResult==DialogResult.OK&&
                        ((Button)choice.CancelButton).DialogResult==DialogResult.Cancel&&
                        choice.Controls.OfType<Button>().Any(b=>b.DialogResult==DialogResult.Yes&&b.Text==T("Заменить")),
                        "S25-15 safe default copy, update and cancellation");
                }
                secondName=ThemeFile(keyName,true);
                await WriteTheme(look,secondName,false);
                check(secondName.EndsWith(" (2).ini")&&SavedThemes().Contains(firstName)&&SavedThemes().Contains(secondName),
                    "S25-14 two named themes sharing both palettes");
                ChangeLook("Accent",0x003322);await WriteTheme(look,firstName,true);
                var updated=await ReadTheme(firstName,new List<string>());
                var preserved=await ReadTheme(secondName,new List<string>());
                check(updated.Get("Accent")==0x003322&&preserved.Get("Accent")==0xCCAABB&&preserved.Get("OtherTheme")==10,
                    "S25-15 one updated, independent copy preserved");
                var current=look.work.Encode();
                bool refused=false;try{DeleteNamedTheme(sample);}catch(InvalidDataException){refused=true;}
                DeleteNamedTheme(firstName);DeleteNamedTheme(secondName);
                check(refused&&File.Exists(sample)&&current==look.work.Encode()&&!File.Exists(firstName)&&!File.Exists(secondName),
                    "S25-15 removal confined to named themes with no change to current appearance");
                ChangeLook("Accent",0xCCAABB);
            }finally{
                if(File.Exists(firstName))File.Delete(firstName);
                if(secondName!=null&&File.Exists(secondName))File.Delete(secondName);
            }
            File.AppendAllText(sample,"LegacyOption=42\r\nFolder=C:\\test\r\n");
            imported=await ReadTheme(sample,skipped);
            check(skipped.SequenceEqual(new[]{"LegacyOption","Folder"})&&imported["Folder"]==null,"S24-05 report unknown and non-appearance options");
            int rejected=0;
            foreach(string bad in new[]{draftText.Replace("Scale=100","Scale=250"),draftText+"Scale=100\r\n",draftText.Replace("OtherTheme=10","OtherTheme=999"),
                draftText.Replace("OtherTheme=10",""),draftText.Replace("Mode=1","Mode=2"),draftText+"\0",draftText+new string('x',4097)}){
                File.WriteAllText(sample,bad);
                try{await ReadTheme(sample,new List<string>());}
                catch(InvalidDataException){rejected++;}
            }
            check(rejected==7,"reject incomplete, duplicate, oversized, inconsistent and out-of-range INI");
            bool blocked=false;
            try{ThemeLocation(Program.Ini);}catch(ApplicationException){blocked=true;}catch(InvalidDataException){blocked=true;}
            check(blocked,"profile cannot be used as a theme export target");
            string settingsTheme=ThemeFile("settings");
            check(Path.GetFileName(settingsTheme)=="settings.ini"&&Path.GetDirectoryName(settingsTheme)==ThemeRoot,
                "settings is allowed inside the personal theme library");
            if(!File.Exists(settingsTheme)){
                await WriteTheme(look,settingsTheme,false);
                try{
                    await WriteTheme(look,settingsTheme,true);
                    var again=await ReadTheme(settingsTheme,new List<string>());
                    check(again.Get("Theme")==look.work.Get("Theme"),"confirmed replacement of the settings theme");
                }finally{DeleteNamedTheme(settingsTheme);}
            }
            check(await LookRequest(0)==existing,"S24-03 preview has not committed changes");
            ToggleDemo();Refresh();
            check(look.preview&&spots.All(s=>s.id!="area")&&focusId=="demo-back","capture preview without real capture buttons");
            focusId="demo-before";key(Keys.Space);Refresh();
            check(look.before&&Value("Theme")==previous.Get("Theme"),"S24-04 hold Space on Before");
            OnKeyUp(new KeyEventArgs(Keys.Space));Refresh();
            check(!look.before&&look.work.Encode()==draftText&&c.light,"release Space restores working appearance");
            snap("look-demo");key(Keys.Escape);Refresh();
            check(!look.preview&&focusId=="demo","preview focus restored");
            ChangeLook("Scale",150);Refresh();
            check(requestedZoom==150,"preview zoom");
            Navigate("label");Refresh();
            check(await LookRequest(0)==existing&&sheet.Right==logicalW-rim&&pack==oldPack&&requestedZoom==previous.Get("Scale")&&Bounds==savedBounds,
                "S24-08 cancel restores zoom, bounds, colours, icons and layout");
            await OpenAppearance();DefaultLook();
            int variants=0,roleCount=0;
            foreach(int id in new[]{1,4,5,6,7,8,0}){
                look.pack=id;ShowLook();Refresh();
                var keys=new[]{"capture","region","capture-window","capture-monitor","record","recent","eyedropper","settings","tool-freehand","save","copy","open-folder"};
                foreach(var name in keys)using(var glyph=Glyph(name,Px(16))){
                    if(glyph==null||pack!=id||glyph.Width!=Px(16)||glyph.Height!=Px(16))continue;
                    bool visible=false;
                    for(int y=0;y<glyph.Height&&!visible;y++)for(int x=0;x<glyph.Width&&!visible;x++)visible=glyph.GetPixel(x,y).A>32;
                    if(visible)roleCount++;
                }
                if(id==8){
                    using(var direct=SystemSymbol("capture",Px(16)))using(var fallback=SystemSymbol("tool-region-freehand",Px(16))){
                        say("Windows Segoe symbol on this display="+(direct!=null));
                        check(fallback==null&&packStreams.Count==2&&glyphs["tool-region-freehand"].input==packStreams[1],"S29 Windows fallback uses Mono");
                    }
                    await SaveLook(look);Refresh();
                    check(pack==8&&ReadOptions()["IconPack"]=="8","S29-02 Windows pack native save and reload");
                    await OpenAppearance();
                }
                variants++;
            }
            say("Icon roles="+roleCount);
            check(variants==7&&roleCount==84,"S29-02/05 Classic and six alternatives, 84 visible samples in native size");
            string beforeImport=await LookRequest(0);
            await TryFont(look,font);Refresh();
            say("Imported trial face "+look.fontName+" / "+typeface.Name);
            string hash=look.fontHash;
            bool already=FontPath(hash)!=null;
            check(hash.Length==64&&typeface.Name.Contains("Plex")&&await LookRequest(0)==beforeImport,"S27-04 private TTF preview");
            Navigate("label");Refresh();
            check(already==(FontPath(hash)!=null)&&look==null&&Value("FontIndex")==previous.Get("FontIndex"),"cancelled font preview left no new profile files");
            await OpenAppearance();
            var invalidFont=Path.Combine(path,"invalid.ttf");File.WriteAllText(invalidFont,"Invalid TTF fixture");
            blocked=false;try{await TryFont(look,invalidFont);}catch(InvalidDataException){blocked=true;}
            check(blocked&&look.fontFile==null,"corrupt font is rejected without switching");
            File.WriteAllText(Path.Combine(iconsPath,"sharey","capture.svg"),"<svg width=\"24\" height=\"24\" viewBox=\"0 0 24 24\"><rect x=\"2\" y=\"2\" width=\"20\" height=\"20\" fill=\"#dd8844\"/></svg>");
            File.WriteAllText(Path.Combine(iconsPath,"common","copy.svg"),"<svg><unsupported/></svg>");
            await TestPack(look,iconsPath);Refresh();
            string candidate=look.iconFile;
            check(look.matched==1&&look.missing.Length>20&&pack==2&&packStreams.Count==2&&File.Exists(candidate),
                "S29-03 partial SVG set and fallbacks indexed");
            ScrollTo(maxScroll);Refresh();snap("look-icons");
            Navigate("label");Refresh();
            check(pack==8&&!File.Exists(candidate),"cancel custom icon trial deletes the temporary file and restores saved Windows pack");
            testLaunch=null;PackFolder();check(testLaunch!=null&&!testLaunch.UseShellExecute&&testLaunch.Arguments=="\""+Path.Combine(Program.Profile,"Icons")+"\""&&
                Directory.Exists(Path.Combine(Program.Profile,"Icons","common"))&&Directory.Exists(Path.Combine(Program.Profile,"Icons","sharey")),
                "S29-04 create missing icon directories without launching Explorer");
            await OpenAppearance();DefaultLook();
            ChangeLook("Mode",2);ChangeLook("Theme",19);LinkPalettes();ChangeLook("Mode",1);ChangeLook("Theme",16);
            ChangeLook("Accent",0x881122);
            await TryFont(look,font);await TestPack(look,iconsPath);Refresh();
            await SaveLook(look);Refresh();
            var applied=ThemeDocument.Parse(await LookRequest(0));
            check(applied.Get("Theme")==16&&applied.Get("OtherTheme")==19&&applied.Get("Accent")==0x881122&&applied["BodyFontSHA256"]==hash
                &&Value("Theme")==16&&File.Exists(ActivePack)&&pack==2&&sheet.Right==logicalW-rim&&File.Exists(FontPath(hash)),"S24-08 native commit for both schemes, private font and custom pack");
            ToTray();Open();await wait(()=>ready&&!refreshActive);Refresh();
            check(sheet.Right==logicalW-rim&&typeface.Name.Contains("Plex")&&pack==2&&glyphs.ContainsKey("capture")&&packStreams.Count==2,"reopen uses persisted assets");
            await OpenAppearance();
            var missing=look.work.Copy();missing["BodyFontSHA256"]=missing["HeadingFontSHA256"]=new string('0',64);
            var safe=ThemeDocument.Parse(await LookRequest(1,missing.Encode()));
            check(safe["BodyFontSHA256"]==null&&safe.Get("FontIndex")==0,"missing private font falls back to Segoe UI");
            DefaultLook();await SaveLook(look);Refresh();
            check(pack==0&&packStreams.Count==1&&sheet.Right==logicalW-rim&&typeface.Name=="Inter","return to Classic and Inter without restarting");
        }finally{
            if(look!=null)EndLook(false);
            if(oldActive!=null)File.Replace(oldActive,ActivePack,null);
            await LookRequest(2,existing,oldPack);
            if(oldActive==null&&File.Exists(ActivePack))File.Delete(ActivePack);
            GalleryProfile.Atomic(FramePath,savedStyle,System.Text.Encoding.UTF8);
            ReadFrameStyle();LoadOptions(true);Navigate("label");Bounds=savedBounds;Refresh();
            check(await LookRequest(0)==existing&&requestedZoom==100,"restore isolated original appearance");
        }
    }
 }
}
#endif
