#if PREVIEW_TEST
using System;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private string testOutputWarning;
    private bool? testExpiry;
    private string testExampleRoot;
    private Rectangle exampleCard;
    private string[] exampleLines;
    private bool exampleInline;
    private partial class OptionsDialog {
        internal bool InvokeEditorKey(Keys key)=>ProcessDialogKey(key);
        internal bool InvokeEditorCommand(Keys key){
            Message message=default;return ProcessCmdKey(ref message,key);
        }
    }
    private void ExerciseEditor(OptionsDialog dialog,string tag,bool accept,Action<bool,string> check,bool compact=false){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        if(compact)dialog.ClientSize=new Size(dialog.ClientSize.Width,Px(300));
        Exception error=null;
        using(var timeout=new Timer{Interval=12000}){
            timeout.Tick+=(s,e)=>{timeout.Stop();error=new TimeoutException(tag);dialog.Close();};
            dialog.Shown+=(s,e)=>{
                try{
                    dialog.Refresh();
                    var confirm=dialog is ExpiryDialog expiry?expiry.Approve:(Button)dialog.AcceptButton;
                    var cancel=(Button)dialog.CancelButton;
                    check(dialog.FormBorderStyle==FormBorderStyle.None&&dialog.Controls.OfType<DialogHeader>().Count()==1&&
                        Screen.FromControl(dialog).WorkingArea.Contains(dialog.Bounds),"M1 editor bounds "+tag);
                    check(confirm!=null&&cancel!=null&&confirm.Size==cancel.Size&&confirm.Top==cancel.Top&&
                        Math.Abs(confirm.Height-Px(FieldHeight))<=1&&cancel.Right<confirm.Left,"aligned editor actions "+tag);
                    if(compact){
                        var viewport=dialog.Controls.OfType<Panel>().Single(p=>p.Controls.OfType<CheckBox>().Any());
                        var last=viewport.Controls.OfType<CheckBox>().OrderByDescending(c=>c.Bottom).First();
                        Rectangle Position(Control c)=>dialog.RectangleToClient(c.RectangleToScreen(c.ClientRectangle));
                        var left=Position(cancel);var right=Position(confirm);
                        check(viewport.Bottom<=left.Top&&viewport.Bottom<=right.Top&&dialog.ClientRectangle.Contains(left)&&
                            dialog.ClientRectangle.Contains(right)&&last.Bottom>viewport.Height,"fixed actions before scrolling "+tag);
                        if(!accept){
                            last.Select();
                            check(last.Bottom<=viewport.Height&&Position(cancel)==left&&Position(confirm)==right,
                                "moving focus scrolls the content only "+tag);
                        }
                    }
                    using(var image=new Bitmap(dialog.ClientSize.Width,dialog.ClientSize.Height,System.Drawing.Imaging.PixelFormat.Format24bppRgb)){
                        using(var g=Graphics.FromImage(image)){
                            var dc=g.GetHdc();bool captured;
                            try{captured=PrintWindow(dialog.Handle,dc,1);}finally{g.ReleaseHdc(dc);}
                            check(captured,"paint "+tag);
                        }
                        image.Save(Path.Combine(Program.Home,"..","qa","editor-"+tag+".png"),System.Drawing.Imaging.ImageFormat.Png);
                    }
                    if(dialog is ExpiryDialog&&!accept){
                        if(tag=="expiry-samples"){
                            var preview=dialog.Controls.OfType<ReadField>().Single().Controls.OfType<TextBox>().Single();
                            int line=preview.GetPositionFromCharIndex(preview.GetFirstCharIndexFromLine(1)).Y-preview.GetPositionFromCharIndex(0).Y;
                            check(line>0&&preview.ClientSize.Height%line==0,"whole rows in the cleanup preview");
                            preview.SelectionStart=preview.TextLength;preview.ScrollToCaret();
                            int bottom=preview.GetPositionFromCharIndex(preview.GetFirstCharIndexFromLine(preview.Lines.Length-1)).Y;
                            check(bottom>=0&&bottom+line<=preview.ClientSize.Height,"last sample is fully visible when scrolled");
                            var prev=dialog.Controls.OfType<DesktopButton>().Single(b=>b.Name=="back");
                            var next=dialog.Controls.OfType<DesktopButton>().Single(b=>b.Name=="next");
                            check(!prev.Enabled&&next.Enabled&&prev.Size==next.Size&&
                                prev.AccessibleName==T("Предыдущая страница")&&next.AccessibleName==T("Следующая страница"),
                                "review starts at the first page, both arrows named and equal-sized");
                            next.PerformClick();
                            check(prev.Enabled&&!next.Enabled&&preview.Lines.Length==2&&
                                preview.Lines.Last()=="Пример & 34.png"&&preview.SelectionStart==0,
                                "review lists the final admitted name, no stale scrolling");
                            check(dialog.InvokeEditorCommand(Keys.Control|Keys.PageUp)&&preview.Lines.Length==ExpiryDialog.PageSize&&
                                preview.Lines.First()=="Пример & 01.png"&&!prev.Enabled&&next.Enabled,"Ctrl+PageUp restores first page");
                            check(dialog.InvokeEditorCommand(Keys.Control|Keys.PageDown)&&!next.Enabled&&prev.Enabled,
                                "Ctrl+PageDown stops at the last page");
                            cancel.Focus();
                        }
                        check(dialog.AcceptButton==cancel&&dialog.InvokeEditorKey(Keys.Enter),"Enter cancels automatic cleanup "+tag);
                    }
                    else if(compact)check(dialog.InvokeEditorKey(accept?Keys.Enter:Keys.Escape),"editor command "+tag);
                    else (accept?confirm:cancel).PerformClick();
                }catch(Exception ex){error=ex;dialog.Close();}
            };
            timeout.Start();
            var result=dialog.ShowDialog(this);
            timeout.Stop();
            if(error!=null)throw error;
            check(result==(accept?DialogResult.OK:DialogResult.Cancel),"editor result "+tag);
        }
    }
    private async Task TestFileOptions(Action<bool,string> check,Action<string> say,Action<string> snap,Action<string> click,
        Action<Keys> key,Func<Func<bool>,Task> until){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA")||Value("ExpireDays")!=0)throw new InvalidOperationException();
        string baseline=catalog.Root;
        int length=Directory.GetFiles(baseline).Length;
        var from=new[]{"FileDir","FileNoApp","FileDate","FileTime","FileRandom","FileJoin","Format"}.Select(k=>(k,Value(k))).ToArray();
        string demo=Path.Combine(Program.Profile,"Проверка папки "+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(demo);
        try{
            using(var folder=new FolderDialog(this)){
                var input=folder.Controls.OfType<DesktopField>().Single().Controls.OfType<TextBox>().Single();
                input.Text="relative";
                check(!((Button)folder.AcceptButton).Enabled,"folder rejects a relative path");
                ExerciseEditor(folder,"folder-cancel",false,check);
                check(folder.Result==null&&catalog.Root==baseline,"cancel leaves destination untouched");
            }
            using(var folder=new FolderDialog(this)){
                folder.Controls.OfType<DesktopField>().Single().Controls.OfType<TextBox>().Single().Text=demo;
                ExerciseEditor(folder,"folder",true,check);
                check(folder.Result==demo&&catalog.Root==baseline,"folder editor returns a validated local path");
            }
            Navigate("files");Refresh();click("dest");Refresh();
            check(page=="after"&&focusId=="dest"&&spots.Any(s=>s.id=="dest"&&s.enabled),
                "Files and folders opens the shared save setting after capture");
            Navigate("files");Refresh();
            var savedSize=Size;var savedDate=sampleDate;
            try{
                Apply(("FileDir",0),("FileNoApp",0),("FileDate",0),("FileTime",0),("FileRandom",0),("FileJoin",0),("Format",0));
                await until(()=>from.All(pair=>Value(pair.k)==0));
                sampleDate=new DateTime(2026,12,29,4,9,17);
                void InspectExample(int width,string root,bool inline){
                    testExampleRoot=root;
                    Size=new Size(Px(width),Px(inline?790:610));Refresh();
                    ScrollTo(scroll+exampleCard.Top-content.Top-55);Refresh();
                    var reset=spots.Single(s=>s.id=="reset-name").r;
                    var next=spots.Single(s=>s.id=="FileDir").r;
                    var app=spots.Single(s=>s.id=="FileNoApp").r;
                    check(exampleInline==inline&&string.Concat(exampleLines)==ExamplePath(root)&&
                        exampleLines.Last().EndsWith(ExampleName(true))&&exampleCard.Bottom+RowSpace()==next.Top,
                        "Path preview keeps the full filename and row spacing "+width);
                    check(reset.Width==ChoiceWidth(next.Width)&&reset.Height==FieldHeight&&reset.Right==next.Right-Inset()&&
                        Math.Abs(reset.Y+reset.Height/2-exampleCard.Top-(inline?exampleCard.Height:Math.Max(FieldHeight+8,RowHeight(53)))/2)<=1&&
                        app.Height==next.Height&&app.Top-next.Bottom==RowSpace(),"Aligned naming controls "+width);
                    snap(inline?"file-example":"file-example-narrow");
                }
                InspectExample(1110,@"D:\Изображения\ShareY Preview 4",true);
                check(exampleLines.Single()==@"D:\Изображения\ShareY Preview 4\2026-12\Блокнот_8C4D90FANm.png","First launch naming example");
                InspectExample(610,@"D:\Изображения\ShareY Preview 4\Снимки для проекта\Варианты оформления интерфейса\Мультиязычная версия приложения\Проверка длинных названий\Пользовательские параметры\Примеры для инструкции",false);
                check(exampleLines.Length>3&&exampleLines.Take(exampleLines.Length-1).All(s=>s.EndsWith(@"\")),
                    "Deep folders wrap at slashes without a three-line limit");
                foreach(string element in new[]{"а\u0301","\ud83d\udc69\u200d\ud83c\udfa8","\ud83d\udc4d\ud83c\udffd"}){
                    var lines=PathLines(string.Concat(Enumerable.Repeat(element,8)),1);
                    check(lines.Length==8&&lines.All(row=>row==element),"Keep complete text elements in long folder names");
                }
                check(catalog.Root==baseline,"Path examples never switch the active folder");
            }finally{testExampleRoot=null;sampleDate=savedDate;Size=savedSize;ScrollTo(0);Refresh();}
            foreach(var text in new[]{@"..\Photos",@"\\.\disk",@"C:\..\photos",@"C:\photos\A:stream",@"C:\photos\NUL.txt",@"\\?\C:\shots",@"\\onlyserver",Program.Home})
                check(!ParseFolder(text,out _,out _),"invalid output syntax rejected without I/O");
            check(ParseFolder(@"\\example.invalid\test\shots",out var unc,out bool network)&&network&&
                !GalleryProfile.LocalDirectory(unc)&&CheckOutputFolder(unc,true)!="","UNC consent required before access, network excluded as source");
            check(ParseFolder("\""+demo+"\"",out var local,out bool mapped)&&!mapped&&local==demo&&
                CheckOutputFolder(local,false)==""&&!Directory.EnumerateFileSystemEntries(demo).Any(),"Cyrillic path with quotes, no write probe files");
            check(CheckOutputFolder(Path.Combine(demo,"not-created"),false)!=""&&catalog.Root==baseline,"absent destination leaves old folder unchanged");
            Program.Send(Op.Folder,++changeId,text:demo);
            await until(()=>!refreshActive&&catalog.Root==demo);Refresh();
            check(files.Count==0&&!Directory.EnumerateFileSystemEntries(demo).Any(),"temporary destination switched and empty");
            Apply(("FileDir",3),("FileNoApp",0),("FileDate",2),("FileTime",1),("FileRandom",4),("FileJoin",1),("Format",0));
            await until(()=>Value("FileRandom")==4&&Value("FileDir")==3);Refresh();
            sampleDate=new DateTime(2026,12,29,4,9,17);
            check(ExamplePath()==Path.Combine(demo,@"2026\12\29\Блокнот-29.12.2026-04-09-17-8C4D90FA.png"),"sample matches capture filename schema without reading active app");
            Apply(("FileTime",0),("FileDate",0),("FileRandom",1));
            await until(()=>Value("FileRandom")==1);
            check(ExampleName(false)=="ShareY.png"&&ExampleName(true,true)=="Блокнот (2).png","missing application fallback and numbered duplicate");
            ResetNames();await until(()=>Value("FileRandom")==0);
            check(Value("FileDir")==3&&catalog.Root==demo&&Value("FileJoin")==0,"only naming fields reset");
            SetHistory();await until(()=>!historyEnabled&&!refreshActive);
            check(files.Count==0&&watchers.Count==0&&latest==null&&lastMovie==null&&recentOutputs.Length==0&&!File.Exists(Path.Combine(Program.Profile,"Gallery.index")),"history off stops scans, watcher, recent and metadata index");
            SetHistory();await until(()=>historyEnabled&&!refreshActive);
            Navigate("gallery");await until(()=>!refreshActive);Refresh();
            testExpiry=null;StartExpiry(7);await until(()=>testExpiry!=null);
            check(testExpiry==true&&Value("ExpireDays")==0&&requestedAge==0,
                "seven-day dry run describes protection and leaves cleanup off");
            Navigate("files");Refresh();
            check(spots.Any(s=>s.id=="ExpireDays"&&s.name.Contains(T("Выключена"))),"retention visible by history in file settings");
            testExpiry=null;StartExpiry(30);await until(()=>testExpiry.HasValue);
            check(testExpiry==true&&requestedAge==0&&Value("ExpireDays")==0,"file settings request the same dry run");
            requestedAge=7;
            ExpiryResult(7,-3,"");
            check(requestedAge==7&&Value("ExpireDays")==0,"an unsolicited restart acknowledgement never changes retention");
            Navigate("gallery");
            check(requestedAge==0,"navigation cancels a pending confirmation");
        }finally{
            Apply(from);Program.Send(Op.Folder,++changeId,text:baseline);
            if(!historyEnabled)Apply(("ShowRecent",1));
            await until(()=>catalog.Root==baseline&&!refreshActive&&historyEnabled&&from.All(v=>Value(v.k)==v.Item2));
            Navigate("gallery");await until(()=>!refreshActive);Refresh();
            check(files.Count==length&&Directory.GetFiles(baseline).Length==length,"original synthetic library intact");
            Directory.Delete(demo);
        }
        using(var empty=new ExpiryDialog(this,7,0,""))
            ExerciseEditor(empty,"expiry-empty",false,check);
        using(var paused=new ExpiryDialog(this,30,-2,""))
            ExerciseEditor(paused,"expiry-paused",false,check);
        string[] examples=Enumerable.Range(1,34).Select(i=>"Пример & "+i.ToString("00")+".png").ToArray();
        using(var candidates=new ExpiryDialog(this,30,examples.Length,string.Join("\n",examples)+"\n")){
            var displayed=candidates.Controls.OfType<ReadField>().Single().Controls.OfType<TextBox>().Single();
            check(displayed.ReadOnly&&displayed.Lines.SequenceEqual(examples.Take(ExpiryDialog.PageSize)),
                "literal filenames, read-only, one page in the control");
            check(displayed.AccessibleName==T("Снимки к очистке")+" · 34"&&
                candidates.Controls.OfType<Label>().Any(x=>x.Text==T("Срок хранения истёк. При следующей проверке эти снимки могут попасть в корзину.")),
                "confirmation distinguishes already due screenshots from the waiting period for new files");
            ExerciseEditor(candidates,"expiry-samples",false,check);
        }
        using(var oldCore=new ExpiryDialog(this,30,18,string.Join("\n",examples.Take(12))+"\n"))
        using(var extra=new ExpiryDialog(this,7,1,"file.jpg\nextra.png\n"))
        using(var partial=new ExpiryDialog(this,7,1,"incomplete"))
        using(var invalid=new ExpiryDialog(this,90,2,"file.jpg\n\n"))
            check(!oldCore.Approve.Enabled&&!extra.Approve.Enabled&&!partial.Approve.Enabled&&!invalid.Approve.Enabled,
                "reject truncated, inconsistent or ambiguous review, including the old twelve-item protocol");
        string queue=string.Concat(Enumerable.Range(1,2048).Select(i=>new string('a',200)+i+".png\n"));
        using(var full=new ExpiryDialog(this,7,2048,queue)){
            var list=full.Controls.OfType<ReadField>().Single().Controls.OfType<TextBox>().Single();
            for(int i=1;i<2048/ExpiryDialog.PageSize;i++)full.InvokeEditorCommand(Keys.Control|Keys.PageDown);
            check(full.Approve.Enabled&&list.Lines.Length==ExpiryDialog.PageSize&&list.Lines.Last().EndsWith("2048.png"),
                "2,048 long names reachable, only one page held by the edit control");
        }
        check(Value("ExpireDays")==0,"preview and keyboard cancel never change expiry");
    }
    private async Task TestFormat(Action<bool,string> check,Action<string> say,Action<string> snap,Action<string> click,
        Action<Keys> key,Func<Func<bool>,Task> until){
        var original=outputKeys.Concat(new[]{"Save","Copy"}).Select(k=>(k,Value(k))).ToArray();
        try{
            Navigate("label");Size=new Size(Px(1110),Px(790));
            Apply(("Save",1),("Format",2),("Quality",92),("ExportScale",100),("Threshold",2048));
            await until(()=>Value("Save")==1&&Value("Format")==2&&Value("ExportScale")==100&&Value("Quality")==92&&Value("Threshold")==2048);
            Refresh();click("format");await until(()=>encodePreview==null);Refresh();
            check(inlineFormat&&specimen!=null&&specimen.Bytes>0&&specimen.Width==672&&specimen.Height==288&&!specimen.Jpeg,
                "exact PNG at 100% from native encoder, draft visible within capture");
            var anchor=spots.Single(s=>s.id=="profile").r;
            check((anchor.Bottom<=content.Top||content.Contains(anchor))&&content.Contains(spots.Single(s=>s.id=="format-save").r),"full format footer and no cropped capture heading");
            say("PNG sample bytes="+specimen.Bytes);snap("format-auto");
            long Difference(CodecResult sample){
                long amount=0;
                for(int y=0;y<SampleHeight;y++)for(int x=0;x<SampleWidth;x++){
                    var a=sample.Source.GetPixel(x,y);
                    var b=sample.Output.GetPixel(x,y);
                    amount+=Math.Abs(a.R-b.R)+Math.Abs(a.G-b.G)+Math.Abs(a.B-b.B);
                }
                return amount;
            }
            check(Enumerable.Range(0,64).Select(i=>specimen.Source.GetPixel(i*10,100).ToArgb()).Distinct().Count()>40&&
                Difference(specimen)==0,"natural photo has varied pixels and all 193,536 PNG pixels match");
            void Edges(string field,bool automatic=false){
                var photo=spots.Single(s=>s.id=="compare-output").r;
                var last=spots.Single(s=>s.id=="number-"+field).r;
                check(last.Top+last.Height/2+28==photo.Bottom&&(!automatic||spots.Single(s=>s.id=="Threshold").r.Top+InputHeight/2-28==photo.Top),
                    "photo and "+field+" card aligned in "+Output("Format"));
            }
            Edges("Quality",true);
            var first=specimen;
            var split=spots.Single(n=>n.id=="compare-output").range;
            split.Commit(63);
            check(comparePercent==63&&specimen==first&&Output("Quality")==92&&encodePreview==null,"comparison handle independent of quality and codec");
            EditFormat("Threshold",1);await until(()=>encodePreview==null);
            check(specimen.Jpeg&&first.Output==null&&specimen.Bytes>0,"Auto crosses the exact decimal KB boundary, previous frame disposed");
            click("codec-1");await until(()=>encodePreview==null);Refresh();
            check(!specimen.Jpeg&&Difference(specimen)==0,"explicit PNG is lossless");Edges("Compression");snap("format-png");
            click("codec-2");Refresh();Edges("Quality");
            check(!spots.Any(s=>s.id=="Threshold"||s.id=="Compression")&&spots.Any(s=>s.id=="Quality"),"JPEG hides PNG and automatic threshold controls");
            EditFormat("Quality",10);await until(()=>encodePreview==null);Refresh();
            long low=Difference(specimen);snap("format-jpeg-10");
            EditFormat("Quality",95);await until(()=>encodePreview==null);Refresh();
            long high=Difference(specimen);
            say("Photo absolute RGB difference JPEG 10="+low+" JPEG 95="+high);
            check(low>high&&high>0,"JPEG quality 95 preserves more photo detail than quality 10");
            EditFormat("Quality",75);EditFormat("Quality",40);EditFormat("Quality",65);EditFormat("ExportScale",150);
            scaleExpanded=true;await until(()=>encodePreview==null);
            check(specimen.Jpeg&&specimen.Width==1008&&specimen.Height==432&&Output("Quality")==65&&Value("Quality")==92,"debounced encoder returns only newest size and quality");
            say("JPEG sample 150% q65 bytes="+specimen.Bytes);ScrollTo(310);Refresh();snap("format-scale");
            check(OutputSize(3,7,150,true,out var result)&&result.Width==5&&result.Height==11&&
                !OutputSize(3840,2160,300,false,out _)&&OutputSize(3840,2160,300,true,out _)&&!OutputSize(int.MaxValue,1,800,true,out _),
                "native-compatible half-up rounding and streaming versus clipboard bounds");
            key(Keys.Escape);Refresh();
            check(!inlineFormat&&outputDraft==null&&specimen==null&&Value("Format")==2&&Value("Quality")==92,"Esc cancels output settings and releases both frame buffers");
            Navigate("format");EditFormat("Quality",100);EditFormat("Format",1);EditFormat("ExportScale",181);
            ToTray();check(outputDraft!=null&&specimen==null&&encodePreview==null,"tray keeps numeric draft and cancels pending sample");
            Open();await until(()=>encodePreview==null&&specimen!=null);Refresh();
            check(specimen.Width==1216&&specimen.Height==521&&Output("Quality")==100,"restored 181% sample and user quality 100");
            Size=new Size(Px(610),Px(540));Refresh();snap("format-590");
            FinishFormat(true);await until(()=>Value("Quality")==100&&Value("ExportScale")==181&&Value("Format")==1);
            check(page=="settings"&&specimen==null&&ReadOptions()["Quality"]=="100","exact settings persist only on commit");
            Navigate("format");DefaultsFormat();EditFormat("ExportScale",800);EditFormat("Format",0);
            await Task.Delay(275);Navigate("label");await Task.Delay(320);
            check(specimen==null&&encodePreview==null&&outputDraft==null,"leave during 800% estimate cancels worker and discards stale replies");
        }finally{
            ClearFormat();Navigate("label");Apply(original);await until(()=>original.All(v=>Value(v.k)==v.Item2));
        }
    }
    private async Task TestOptions(Action<bool,string> check,Action<string> say,Action<string> snap,Action<string> click,Action<Keys> key,Func<Func<bool>,Task> until){
        var from=new[]{"FrameRatio","RegionDim","Magnifier","ShowPreview","PreviewWidth","PreviewSeconds","PreviewCorner","ClearClipboard","ToolbarLinked","Toolbar"}.Select(k=>(k,Value(k))).ToArray();
        void Drag(string id,double factor,bool cancel=false){
            Refresh();
            var item=spots.First(s=>s.id==id);
            int sy=item.r.Y+item.r.Height/2;
            if(sy<content.Top||sy>=content.Bottom){
                ScrollTo(scroll+item.r.Y-content.Top-100);Refresh();item=spots.First(s=>s.id==id);
                sy=item.r.Y+item.r.Height/2;
            }
            var track=item.range.Track;
            var down=new MouseEventArgs(MouseButtons.Left,1,Px(track.X+3),Px(sy),0);
            var up=new MouseEventArgs(MouseButtons.Left,1,Px(track.X+track.Width*factor),Px(sy),0);
            OnMouseDown(down);OnMouseMove(up);
            if(cancel)key(Keys.Escape);
            OnMouseUp(up);Refresh();
        }
        try{
            Size=new Size(Px(1110),Px(790));Navigate("region");Refresh();
            await until(()=>!barPending&&editorOrder!=null);
            check(ToolOrderOk(editorOrder)&&editorOrder.Contains(18)&&!ToolOrderOk(Enumerable.Repeat(1,22).ToArray()),"22 native tools including Smart Eraser, reject duplicate IDs");
            int originalFlags=editorFlags;var originalOrder=editorOrder.ToArray();
            using(var d=new ToolsDialog(this,editorOrder,editorFlags)){
                d.Show(this);d.LoadTools(StandardTools(false),0);d.Refresh();
                CheckOrderFrame(d,"tools-order",check);
                CheckOrderDrag(d,"Tools",check);
                check(d.TestAutoScroll(),"Tool drag scrolls down and up at the list edges");
                check(d.PreviewCount==22&&d.TestItems.GetChildCount()==22,"S19-02/04 all 22 live toolbar glyphs and accessible rows");
                d.TestWidth(438);d.TestKey(Keys.End);
                check(d.TestItems.GetSelected().Name==T(toolLabels[21])&&!d.TestItems.GetSelected().State.HasFlag(AccessibleStates.Offscreen),
                    "End reveals the last markup tool");
                d.TestKey(Keys.Space);CheckOrderFrame(d,"tools-order-narrow",check);
                check(d.Result[21]==-22,"Space hides the last tool");d.Undo();
                d.TestKey(Keys.Control|Keys.Up);check(d.Result[20]==22,"Ctrl+Up reorders markup tools");d.Undo();
                d.TestWidth(0);
                d.Drag(4,8);d.Refresh();
                var dragged=d.Result;
                check(dragged[8]==5&&dragged[4]==6&&dragged[7]==9&&dragged[9]==10,"S19-04 mouse drag inserts and keeps neighbours in order");
                d.LoadTools(StandardTools(false),0);d.Undo();
                check(d.Result.SequenceEqual(dragged),"S19-03 undo reset restores custom ordering");
                d.Undo();check(d.Result.SequenceEqual(StandardTools(false)),"undo drag independently");
                d.LoadTools(StandardTools(true),0);
                check(!d.Change(0,false)&&d.Result[0]==1,"cannot hide the last selection tool");
                d.MoveTool(1);
                check(d.Result[1]==1&&editorOrder.SequenceEqual(originalOrder),"cancelled toolbar does not mutate live data");
                RequestTools(1,1-(editorFlags&1),d.Result);
                await until(()=>!barPending);var expected=d.Result;
                check(editorOrder.SequenceEqual(expected)&&((editorFlags^originalFlags)&1)!=0,"order and contrast round trip through tools.ini");
                RequestTools();await until(()=>!barPending);
                check(editorOrder.SequenceEqual(expected),"native editor preference reader reloads order");
            }
            RequestTools(1,originalFlags&1,originalOrder);await until(()=>!barPending);
            RequestTools(2,(originalFlags&2)==0?1:0);await until(()=>!barPending);
            check(((editorFlags^originalFlags)&2)!=0,"guides persist independently");
            RequestTools(2,(originalFlags&2)==0?0:1);await until(()=>!barPending);
            check(editorOrder.SequenceEqual(originalOrder)&&originalFlags==editorFlags,"toolbar restored after tests");
            int was=Value("RegionDim");
            Drag("RegionDim",.7,true);check(page=="region"&&Value("RegionDim")==was&&activeRange==null,"Esc discards draft adjustment");
            Drag("RegionDim",.5);await until(()=>Value("RegionDim")==45);
            focusId="RegionDim";key(Keys.Right);await until(()=>Value("RegionDim")==46);
            check(ReadOptions()["RegionDim"]=="46","slider mouse and arrow commits");
            Apply(("Magnifier",0),("FrameRatio",4),("ToolbarLinked",0),("Toolbar",137));
            await until(()=>Value("Magnifier")==0&&Value("FrameRatio")==4&&Value("Toolbar")==137);Refresh();
            check(!spots.Any(s=>s.id=="LoupeGrid"||s.id=="Toolbar"||s.id=="FrameRatio")&&
                spots.Single(s=>s.id=="region-advanced").name.Contains("9:16"),"advanced options collapsed, active ratio visible");
            notice="";ScrollTo(0);Refresh();click("region-advanced");Refresh();
            check(spots.Any(s=>s.id=="Toolbar")&&spots.Any(s=>s.id=="FrameRatio"),"advanced capture settings available");
            snap("region-advanced");key(Keys.Escape);Refresh();
            check(!regionAdvanced&&page=="region"&&focusId=="region-advanced","escape collapses capture options");
            RevealSetting("region","FrameRatio");Refresh();
            check(regionAdvanced&&focusId=="FrameRatio"&&content.Contains(spots.Single(s=>s.id=="FrameRatio").r),
                "ratio search opens the advanced options");
            Navigate("label");Refresh();
            check(spots.Single(s=>s.id=="clear-ratio").name.Contains("9:16"),"active ratio on capture");
            snap("capture-ratio");click("clear-ratio");await until(()=>Value("FrameRatio")==0);Refresh();
            check(!spots.Any(s=>s.id=="clear-ratio"),"clear selection ratio in one click");
            Navigate("region");ScrollTo(0);Refresh();
            check(!spots.Single(s=>s.id=="region-advanced").name.Contains("9:16")&&
                !spots.Any(s=>s.id=="FrameRatio"),"free selection has no ratio row in normal view");
            notice="";snap("region-1090");
            Size=new Size(Px(610),Px(540));Refresh();snap("region-590");
            Navigate("after");
            Apply(("ShowPreview",0),("ClearClipboard",0));await until(()=>Value("ShowPreview")==0&&Value("ClearClipboard")==0);Refresh();
            check(!spots.Any(s=>s.id=="sample"||s.id=="PreviewWidth"||s.id=="ClipboardSeconds"),"inactive thumbnail and clipboard settings hidden");
            Apply(("ShowPreview",1),("ClearClipboard",1),("PreviewWidth",371));
            await until(()=>Value("ShowPreview")==1&&Value("ClearClipboard")==1&&Value("PreviewWidth")==371);Refresh();
            check(spots.Any(s=>s.id=="PreviewWidth"&&s.name.Contains("371"))&&spots.Any(s=>s.id=="ClipboardSeconds"),"exact imported width and independent clipboard delay");
            ScrollTo(170);Refresh();click("corner-3");await until(()=>Value("PreviewCorner")==3);say("corner-3");
            Drag("PreviewWidth",.5);await until(()=>Value("PreviewWidth")!=371);say("width "+Value("PreviewWidth"));check(Value("PreviewWidth")==380,"physical midpoint selects exact centre");
            Drag("PreviewSeconds",.5);await until(()=>Value("PreviewSeconds")==16);say("seconds 16");
            Refresh();
            check(!statusRect.IntersectsWith(spots.Single(s=>s.id=="PreviewSeconds").r),
                "S11 feedback avoids the edited slider at the bottom of the sheet");
            check(Value("PreviewCorner")==3&&Value("ClipboardSeconds")!=16&&Value("Keys")==0,"corner plus width and display time, clipboard unaffected");
            noticeTimer.Stop();notice="";
            ScrollTo(180);Refresh();snap("after-590");
            Size=new Size(Px(1110),Px(790));ScrollTo(0);Refresh();snap("after-1090");

        }finally{
            Apply(from);await until(()=>from.All(v=>Value(v.k)==v.Item2));
        }
    }
    private async Task TestSettings(Action<bool,string> check,Action<string> say,Action<string> snap,Action<string> click,Action<Keys> key,Func<Func<bool>,Task> until){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA")||Value("Keys")!=0)throw new InvalidOperationException();
        var size=Size;
        var from=new[]{"FinishOnRelease","Cursor","Save","Copy","HDR","Format","Quality"}.Select(k=>(k,Value(k))).ToArray();
        try{
            Navigate("binds");Refresh();
            if(keyActions.Any(k=>Value(k.key)!=k.standard)){RestoreKeys();await until(()=>keyActions.All(k=>Value(k.key)==k.standard));}
            check(keyActions.Length==8&&keyActions.All(k=>Value(k.key)==k.standard&&ValidCombo(k.standard)),"eight defaults match native preferences");
            check(!ValidCombo('X')&&!ValidCombo(123)&&!ValidCombo(115|256)&&!ValidCombo(16|512)&&
                ValidCombo(44)&&ValidCombo(112)&&ValidCombo(0)&&ValidCombo(512|'X'),"reserved keys and bare letters refused");
            check(ComboText(512|0x24).Length>7&&ComboText(512|'8')=="Ctrl + 8","system key names and digits");
            using(var edit=new KeyDialog(this,0)){
                check(edit.Valid&&edit.Value==556,"key draft begins with the stored combination");
                edit.Record(Keys.Alt|Keys.PrintScreen);
                check(!edit.Valid&&KeyError(0,edit.Value).Contains(T("Активное окно"))&&!AssignKey(0,edit.Value),"duplicate identified by action before saving");
                edit.Record(Keys.Control|Keys.D0);
                check(edit.Valid&&edit.Value==560,"capture a modified number");
                edit.Record(Keys.Back);check(edit.Valid&&edit.Value==0&&!edit.Record(Keys.Escape),"Backspace clears in capture field, Esc escapes");
                ExerciseEditor(edit,"shortcut-cancel",false,check);
            }
            using(var edit=new KeyDialog(this,0)){
                edit.Record(Keys.Control|Keys.J);
                ExerciseEditor(edit,"shortcut",true,check);
                check(edit.Value==(512|'J')&&Value("KeyRegion")==556,"confirmed shortcut returned to caller");
            }
            check(Value("KeyRegion")==556&&AssignKey(0,512|'J'),"cancel does not apply an edit");
            await until(()=>Value("KeyRegion")==586);
            check(ReadOptions()["KeyRegion"]=="586"&&Value("Keys")==0,"binding persisted without registering global keys");
            AssignKey(0,0);await until(()=>Value("KeyRegion")==0);
            AssignKey(0,keyActions[0].standard);await until(()=>Value("KeyRegion")==556);
            AssignKey(7,512|'K');await until(()=>Value("KeyRepeat")==587);
            RestoreKeys();await until(()=>keyActions.All(k=>Value(k.key)==k.standard));
            check(Value("Keys")==0,"clear, restore one, restore all, global state preserved");
            foreach(int width in new[]{1090,778,590}){
                Size=new Size(Px(width+20),Px(width==1090?790:width==778?646:540));
                scroll=keyTab=0;Refresh();snap("binds-"+width);
                check(spots.Count(s=>s.id.StartsWith("binding-"))==8&&spots.All(s=>s.r.Left>=0&&s.r.Right<=logicalW),"all bindings accessible "+width);
            }
            conflicts=2;Refresh();check(spots.Any(s=>s.id=="binding-1"&&s.name.Contains("PrtScr"))&&spots.Any(s=>s.id=="keys-retry"),"PrtScr collision only on monitor command");
            conflicts=0;
            click("key-tab-1");check(!spots.Any(s=>s.id.StartsWith("binding-")),"local reference has no fake binding buttons");keyTab=0;
            Navigate("label");
            for(int i=0;i<3;i++)if(Saved(i)){int slot=i;Preset(slot,0);await until(()=>!Saved(slot));}
            using(var profile=new ProfileDialog(this,0,false)){
                check(profile.CanCommit&&profile.Mask==7,"profile defaults exclude sensitive fields");
                foreach(CheckBox item in profile.Controls.OfType<CheckBox>())item.Checked=false;
                check(!profile.CanCommit,"empty profile rejected");
                check(profile.InvokeEditorCommand(Keys.Control|Keys.D3)&&profile.Slot==2,"Ctrl+3 selects the save slot without applying");
                profile.Controls.OfType<DesktopField>().Single().Controls.OfType<TextBox>().Single().Text="  Инструкции  ";
                check(profile.InvokeEditorCommand(Keys.Control|Keys.D1)&&!profile.CanCommit&&profile.Mask==0,"switching between slots preserves unchecked drafts");
                profile.InvokeEditorCommand(Keys.Control|Keys.D3);
                check(profile.CanCommit&&profile.Slot==2&&profile.Title=="Инструкции"&&profile.Mask==7,"three profile slots and clean title");
                ExerciseEditor(profile,"profile",true,check);
                check(!Saved(2),"profile editor returns a draft only");
            }
            using(var compact=new ProfileDialog(this,0,false))
                ExerciseEditor(compact,"profile-compact",true,check,true);
            using(var compact=new ProfileDialog(this,0,false))
                ExerciseEditor(compact,"profile-compact-cancel",false,check,true);
            check(!Saved(0),"accept and cancel return drafts without writing the profile");
            using(var rename=new ProfileDialog(this,0,true)){
                ExerciseEditor(rename,"rename-cancel",false,check);
                check(!Saved(0),"cancel rename keeps slot untouched");
            }
            Apply(("FinishOnRelease",0),("Save",1),("Copy",1),("Format",0),("Cursor",1));
            await until(()=>Value("Format")==0&&Value("FinishOnRelease")==0&&Value("Save")==1&&Value("Copy")==1&&Value("Cursor")==1);
            Preset(0,7,"Тестовая схема");await until(()=>Saved(0));
            check(ProfileMask(0)==7&&ProfileSummary(0).Contains("PNG")&&SlotMatches(0),"saved profile has a summary with format and destination");
            string before=Option("Preset1");
            Preset(0,-1,"Новый профиль");await until(()=>ProfileName(0)=="Новый профиль");
            check(Option("Preset1")==before&&ProfileMask(0)==7,"rename retains payload and field mask");
            Apply(("Cursor",0),("FinishOnRelease",1),("Format",2),("Save",0));
            await until(()=>Value("Cursor")==0&&Value("FinishOnRelease")==1&&Value("Format")==2&&Value("Save")==0);
            testOutputWarning=null;key(Keys.Control|Keys.D1);
            check(testOutputWarning!=null&&testOutputWarning.Contains(catalog.Root)&&Value("Save")==0,"destination warning before disk writes, cancel preserves clipboard-only");
            Apply(("Save",1));await until(()=>Value("Save")==1);
            StartSearch();search.Text="X";
            key(Keys.Control|Keys.D1);
            await Task.Delay(100);check(Value("Format")==2,"Ctrl+1 does not intercept text entry");
            ClearSearch();Refresh();key(Keys.Control|Keys.D1);
            await until(()=>Value("Format")==0&&profileSlot==0);
            check(Value("Cursor")==0&&Value("FinishOnRelease")==0&&ProfileLabel=="Новый профиль","Ctrl+1 only switches fields in the saved mask");
            Preset(0,8,"Курсор");await until(()=>ProfileMask(0)==8);
            Navigate("profiles");Refresh();snap("profiles-small");
            Apply(("Cursor",1));await until(()=>Value("Cursor")==1);
            key(Keys.Control|Keys.D1);await until(()=>Value("Cursor")==0);
            check(page=="profiles"&&profileSlot==0,"Ctrl+1 on profiles applies only the saved fields");
            Preset(0,0);await until(()=>!Saved(0));
            check(!Saved(0)&&profileSlot==-1&&Value("Keys")==0,"profile update and remove without changing shortcuts");
            await TestOptions(check,say,snap,click,key,until);
            await TestFormat(check,say,snap,click,key,until);
            await TestFileOptions(check,say,snap,click,key,until);
        }finally{
            conflicts=0;Apply(from);await until(()=>from.All(v=>Value(v.k)==v.Item2));Navigate("label");Size=size;Refresh();
        }
    }
 }
}
#endif
