#if PREVIEW_TEST
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;
using System.Text;
using System.Threading.Tasks;
using System.Threading;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    [DllImport("shell32.dll",CharSet=CharSet.Unicode)]
    private static extern uint DragQueryFileW(IntPtr hDrop,uint file,StringBuilder name,uint length);
    [DllImport("ole32.dll")]
    private static extern void ReleaseStgMedium(ref STGMEDIUM medium);
    private static string ReadDropFiles(DataObject data){
        // Ask for the actual Windows transfer medium without publishing
        // anything to the desktop clipboard.
        var format=new FORMATETC{cfFormat=15,tymed=TYMED.TYMED_HGLOBAL,dwAspect=DVASPECT.DVASPECT_CONTENT,lindex=-1};
        ((System.Runtime.InteropServices.ComTypes.IDataObject)data).GetData(ref format,out var medium);
        try{
            if(medium.tymed!=TYMED.TYMED_HGLOBAL||medium.unionmember==IntPtr.Zero)throw new InvalidDataException();
            uint count=DragQueryFileW(medium.unionmember,uint.MaxValue,null,0);
            if(count==0||count>Catalog.MaxFiles)throw new InvalidDataException();
            var files=new string[count];
            for(uint i=0;i<count;i++){
                uint n=DragQueryFileW(medium.unionmember,i,null,0);
                if(n==0||n>32768)throw new InvalidDataException();
                var name=new StringBuilder((int)n+1);
                if(DragQueryFileW(medium.unionmember,i,name,n+1)!=n)throw new InvalidDataException();
                files[i]=name.ToString();
            }
            return string.Join(Environment.NewLine,files);
        }finally{ReleaseStgMedium(ref medium);}
    }
    private async Task TestDeferred(Action<bool,string> check,Func<Func<bool>,Task> until){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        if(Directory.GetFiles(catalog.Root).Length!=1250)return;
        check(briefList&&catalog.RecentOnly&&files.Count>=32&&files.Count<=43,"recent-only capture without materialising 1250 items");
        check(Path.GetFileName(latest?.Path)=="Рассвет.jpg"&&lastMovie?.Type=="mp4"&&recentOutputs.Length==10&&
            recentOutputs.Select(f=>f.Path).SequenceEqual(GalleryProfile.Recent()),"S07-10/11 shared journal including recordings and only confirmed captures");
        StartGlobalSearch();search.Text="Рассвет";
        await until(()=>!refreshActive&&!briefList);Refresh();
        check(files.Count==1250&&spots.Any(s=>s.name=="Рассвет.jpg"),"Ctrl+K expands the searchable library even for old captures");
        ClearSearch();
        Navigate("gallery");Refresh();await until(()=>!refreshActive);Refresh();
        SelectFile(files[703],Keys.None);Refresh();
        int y=gallery.Top(703)+7;
        ScrollTo(y);Refresh();
        int at=gallery.IndexAt(scroll+4);
        long anchor=gallery.Results[at].Id,cursor=galleryCursor;
        int offset=gallery.Top(at)-scroll;
        catalog.ReleaseLimit=256;
        try{
            ToTray();
            check(files.Count==0&&catalog.Find(cursor)==null&&selectedFiles.Count==1&&resumeFile==anchor,"large catalogue discarded, anchor and selection kept without bitmaps");
            Navigate("label");
            Open();await until(()=>!refreshActive);Refresh();
            check(briefList&&selectedFiles.Contains(cursor)&&files.Count<50,"capture after tray keeps an offscreen selection and a bounded recent list");
            Navigate("gallery");Refresh();await until(()=>!refreshActive);Refresh();
            check(gallery.Results.Count==1250&&galleryCursor==cursor&&selectedFiles.Contains(cursor)&&
                gallery.Top(gallery.Index(anchor))-scroll==offset,"scroll, cursor and selection restored after full reload");
            Navigate("label");ToTray();Open();
            Navigate("gallery");Refresh();await until(()=>!refreshActive);Refresh();
            check(files.Count==1250&&!briefList,"immediate navigation while recent reads are in flight");
        }finally{
            catalog.ReleaseLimit=4096;
            ResetGallery();Navigate("label");Refresh();
        }
    }
    private async Task TestGalleryDialogs(Action<bool,string> check){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        void Snapshot(OptionsDialog dialog,string name){
            dialog.Refresh();
            var widgets=dialog.Controls.Cast<Control>().Where(item=>item.Visible).ToArray();
            check(widgets.All(a=>dialog.ClientRectangle.Contains(a.Bounds)&&widgets.All(b=>a==b||!a.Bounds.IntersectsWith(b.Bounds))),
                "gallery dialog separated controls "+name);
            using(var bmp=new Bitmap(dialog.ClientSize.Width,dialog.ClientSize.Height))
            using(var g=Graphics.FromImage(bmp)){
                var dc=g.GetHdc();bool captured;
                try{captured=PrintWindow(dialog.Handle,dc,1);}finally{g.ReleaseHdc(dc);}
                check(captured,"gallery dialog captured "+name);
                bmp.Save(Path.Combine(Program.Home,"..","qa",name+".png"),ImageFormat.Png);
            }
        }
        using(var rename=new GalleryNameDialog(this,"Переименовать","Рассвет.png",165,true)){
            var shown=new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
            rename.Shown+=(s,e)=>shown.TrySetResult(true);
            rename.Show(this);await shown.Task;
            Snapshot(rename,"gallery-rename");
            check(rename.Edit.SelectedText=="Рассвет","rename selects stem, length "+rename.Edit.SelectionLength);
            check(rename.Edit.Parent.Height==((Control)rename.AcceptButton).Height&&
                ((Control)rename.AcceptButton).Size==((Control)rename.CancelButton).Size,"rename field and actions match in pixels");
            check(((Control)rename.AcceptButton).Top-rename.Edit.Parent.Bottom==Px(Inset(16))&&
                rename.ClientSize.Height-((Control)rename.AcceptButton).Bottom==Px(Inset(20)),
                "compact rename spacing and aligned lower edge");
            rename.Edit.Text="   ";
            check(!((Control)rename.AcceptButton).Enabled,"blank gallery name rejected");
            rename.Edit.Text="  Рассвет 2.png  ";
            check(rename.Value=="Рассвет 2.png"&&((Control)rename.AcceptButton).Enabled,"name can be corrected before saving");
            rename.Close();
        }
        using(var stop=new CancellationTokenSource())
        using(var progress=new GalleryProgressDialog(this,WorkKind.Copy,@"D:\ShareY\Снимки",12,stop)){
            progress.Show(this);
            progress.Report(5);progress.Report(2);
            var meter=progress.Controls.Cast<Control>().Single(c=>c.AccessibleRole==AccessibleRole.ProgressBar);
            check(!(meter is ProgressBar)&&meter.AccessibleDescription.EndsWith("5 / 12"),"M1 progress never regresses on a stale report");
            check(((Control)progress.CancelButton).Top-meter.Bottom>=Px(28),"progress is separated from the footer");
            Snapshot(progress,"gallery-progress");
            var result=new BatchResult{Completed=12,Successful=9,Skipped=3,Renamed=1};
            result.Errors.Add(("Обзор.png","Файл перемещён или изменён"));
            result.Errors.Add(("Пейзаж.jpg","Нет доступа"));
            result.Errors.Add(("Интерфейс.png","Слишком длинный путь"));
            progress.Finish(result);progress.Report(10);
            var log=progress.Controls.OfType<ReadField>().Single().Controls.OfType<TextBox>().Single();
            check(log.Visible&&log.Multiline&&log.ReadOnly&&log.Text.Contains("Пейзаж.jpg")&&log.Text.Contains(T("Нет доступа"))&&
                meter.AccessibleDescription.EndsWith("12 / 12")&&!progress.Controls.OfType<ListBox>().Any(),"readable final error report, no native list");
            check(((Control)progress.CancelButton).Top-log.Parent.Bottom>=Px(28),"error details clear the footer rule");
            Snapshot(progress,"gallery-errors");
            progress.CancelButton.PerformClick();
            check(progress.IsDisposed&&!stop.IsCancellationRequested,"finished progress closes without cancellation");
        }
        using(var stop=new CancellationTokenSource())
        using(var task=new GalleryProgressDialog(this,WorkKind.ReadText,"ShareY",45,stop)){
            task.Show(this);task.Report(9);task.CancelButton.PerformClick();task.Close();
            check(stop.IsCancellationRequested&&!task.IsDisposed&&!((Control)task.CancelButton).Enabled,
                "progress cancellation waits for worker acknowledgement even on close");
            task.Finish(new BatchResult{Completed=9,Canceled=true});task.Close();
        }
    }
    private async Task TestGallery(Action<bool,string> check,Action<string> say,Action<string> snap,Action<string> click,Action<Keys> key,Func<Func<bool>,Task> until){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        if(files.Count<32)return;
        await TestGalleryDialogs(check);
        string original=catalog.Root;
        int length=files.Count;
        var sample=files.First(f=>f.Type==null);
        var first=files[0];
        string tmp=Path.Combine(Program.Profile,"FixtureSource-"+Guid.NewGuid().ToString("N"));
        string path=GalleryProfile.FileName;
        var backup=File.Exists(path)?File.ReadAllBytes(path):null;
        string before=Path.Combine(tmp,"collected.png"),after=Path.Combine(tmp,"Переименованный.png");
        string editRecord=null;
        try{
            say($"Gallery fixture {logicalW} x {logicalH}, {gallery.Results.Count}/{files.Count} files in {gallery.Days.Count} days, {gallery.Columns} columns, track {track.Width}, thumb {thumb.Height}");
            check(gallery.Results.Count==files.Count&&gallery.Days.Count>2&&gallery.Columns==4&&track.Width==4&&thumb.Height>=28,"grouped grid and one date slider");
            check(spots.Count(s=>s.media!=null)<32&&spots.All(s=>s.media==null||galleryArea.Contains(s.r)),"only visible gallery items in accessibility tree");
            click("media-"+first.Id);
            check(selectedFiles.SetEquals(new[]{first.Id})&&OwnedForms.Length==0&&spots.Any(s=>s.id=="selection-open"),"single click selects without open");
            var selectedBounds=galleryArea;
            var beforePicker=galleryCursor;
            testAction=0;
            features.All["picker"].Invoke();
            check(testAction==103&&GalleryScope,"S10-03 sample a color without leaving Gallery");
            OnNative(Event.Color,0xD89862,0,"#6298D8");Refresh();
            check(GalleryScope&&galleryCursor==beforePicker&&selectedFiles.SetEquals(new[]{first.Id})&&
                galleryArea==selectedBounds&&galleryArea.Bottom-statusRect.Bottom==14&&notice.Contains("#6298D8")&&
                statusSwatch==ColorTranslator.FromWin32(0xD89862)&&spots.Any(s=>s.id=="selection-open"),
                "S10-03 color feedback above selection tools preserves position, selection and focus");
            snap("gallery-picker");
            key(Keys.Escape);Refresh();
            check(statusRect.IsEmpty&&GalleryScope&&selectedFiles.SetEquals(new[]{first.Id}),"S10-03 dismiss only the color status");
            string itemId="media-"+first.Id;
            GroupGallery(true,false);Refresh();
            check(gallery.Days.All(g=>g.App!=null)&&selectedFiles.SetEquals(new[]{first.Id})&&spots.Any(s=>s.media==first)&&
                spots.Single(s=>s.id=="timeline").name.Contains(T("Приложения")),"S31-02 change grouping preserves selected file and timeline");
            GroupGallery(false,false);Refresh();
            check(gallery.Days.All(g=>g.App==null)&&gallery.Results==files&&spots.Any(s=>s.media==first),"return to default chronology without copying source");
            var accessible=AccessibilityObject.GetChild(spots.FindIndex(s=>s.id==itemId));
            check(accessible.Name==Path.GetFileName(first.Path)&&accessible.Role==AccessibleRole.ListItem&&accessible.State.HasFlag(AccessibleStates.Selected),
                "accessible name, list item and selection state");
            int exports=ActionAccessible.Instances;
            for(int read=0;read<200;read++){
                var again=AccessibilityObject.GetChild(spots.FindIndex(s=>s.id==itemId));
                if(!ReferenceEquals(again,accessible)||again.Name!=Path.GetFileName(first.Path))throw new InvalidOperationException("Unstable MSAA child");
            }
            Refresh();
            check(ActionAccessible.Instances==exports&&ReferenceEquals(AccessibilityObject.GetChild(spots.FindIndex(s=>s.id==itemId)),accessible),
                "MSAA single child identity through 200 reads and a repaint");
            check(ReferenceEquals(AccessibilityObject.GetSelected(),accessible),"MSAA selected child matches file identity");
            var neighbour=accessible.Navigate(AccessibleNavigation.Next);
            check(neighbour!=null&&ReferenceEquals(neighbour.Navigate(AccessibleNavigation.Previous),accessible),"MSAA forwards and backwards");
            var otherId=spots.First(s=>s.media!=null&&s.media.Id!=first.Id).media.Id;
            var otherItem=AccessibilityObject.GetChild(spots.FindIndex(s=>s.media!=null&&s.media.Id==otherId));
            otherItem.Select(AccessibleSelection.AddSelection);await Task.Delay(80);
            check(selectedFiles.SetEquals(new[]{first.Id,otherId})&&otherItem.State.HasFlag(AccessibleStates.Selected),"MSAA adds to a selection");
            otherItem.Select(AccessibleSelection.RemoveSelection);await Task.Delay(80);
            check(selectedFiles.SetEquals(new[]{first.Id})&&!otherItem.State.HasFlag(AccessibleStates.Selected),"MSAA removes only the requested item");
            accessible.Select(AccessibleSelection.TakeSelection|AccessibleSelection.TakeFocus);await Task.Delay(80);Refresh();
            check(ReferenceEquals(AccessibilityObject.GetFocused(),accessible)&&galleryCursor==first.Id,"MSAA focus and single selection restored");
            key(Keys.Shift|Keys.Right);Refresh();
            check(selectedFiles.Count==2&&rangeStart==first.Id,"Shift+Right extends selection");
            key(Keys.Shift|Keys.PageDown);Refresh();
            check(selectedFiles.Count>3&&gallery.Index(galleryCursor)>2,"Shift+PageDown extends across dates");
            key(Keys.End);Refresh();
            check(spots.All(s=>s.id!=itemId)&&accessible.State.HasFlag(AccessibleStates.Invisible)&&accessible.Name==""&&accessible.Bounds.IsEmpty,
                "scrolled-off MSAA item detached without inheriting the next file or callback");
            var beforeStale=selectedFiles.ToArray();
            accessible.Select(AccessibleSelection.TakeFocus);accessible.DoDefaultAction();
            await Task.Delay(60);
            check(OwnedForms.Length==0&&selectedFiles.SetEquals(beforeStale),"stale MSAA requests ignored");
            key(Keys.Escape);Refresh();key(Keys.Home);Refresh();
            key(Keys.Control|Keys.Down);Refresh();
            int below=gallery.Index(galleryCursor);
            check(below>0&&below<=gallery.Columns&&gallery.Top(below)>gallery.Top(0)&&
                selectedFiles.SetEquals(new[]{first.Id})&&rangeStart==first.Id,"Ctrl+Down moves focus without selecting");
            key(Keys.Control|Keys.Space);Refresh();
            check(selectedFiles.SetEquals(new[]{first.Id,files[below].Id})&&rangeStart==files[below].Id,
                "Ctrl+Space toggles just the focused file");
            key(Keys.Control|Keys.Shift|Keys.Right);Refresh();
            check(selectedFiles.SetEquals(new[]{first.Id,files[below].Id,files[below+1].Id}),
                "Ctrl+Shift adds a range to a disjoint selection");
            key(Keys.Control|Keys.End);Refresh();
            check(galleryCursor==files.Last().Id&&selectedFiles.Count==3,"Ctrl+End preserves the selection");
            key(Keys.Control|Keys.Home);Refresh();
            check(galleryCursor==first.Id&&selectedFiles.Count==3,"Ctrl+Home preserves the selection");
            key(Keys.Home);Refresh();key(Keys.Control|Keys.Space);Refresh();
            key(Keys.Control|Keys.End);Refresh();
            check(selectedFiles.Count==0&&galleryCursor==files.Last().Id,"Ctrl+End can move without a selection");
            key(Keys.Space);Refresh();
            check(selectedFiles.SetEquals(new[]{files.Last().Id})&&gallery.Top(files.Count-1)+gallery.Step<=scroll+galleryArea.Height,
                "selecting the last file with Space keeps it clear of the selection toolbar");
            key(Keys.Home);Refresh();
            SelectFile(files[4],Keys.Control);SelectFile(files[2],Keys.Control);Refresh();
            check(Selection().SequenceEqual(new[]{files[0],files[2],files[4]}),"non-contiguous selections retain display order");
            await CheckFileDrag(check,until,key,snap);
            async Task FileMenu(int index,bool multiple){
                Refresh();
                var target=files[index];
                var r=D(spots.First(x=>x.id=="media-"+target.Id).r);
                var args=new MouseEventArgs(MouseButtons.Right,1,r.X+r.Width/2,r.Y+r.Height/2,0);
                OnMouseDown(args);OnMouseUp(args);
                var current=popup;
                try{
                    check(current!=null&&current.Visible&&current.Items.Count>2&&!current.Items[0].Enabled&&
                        current.Items[0].Text.Contains(multiple?T("Выбрано"):Path.GetFileName(target.Path))&&
                        current.Items.Cast<ToolStripItem>().Any(i=>i.AccessibleDescription=="Ctrl+C"),"S16-11 right click opens "+(multiple?"selection":"single")+" file menu");
                    check(multiple?Selection().SequenceEqual(new[]{files[0],files[2],files[4]}):Selection().SequenceEqual(new[]{target}),
                        "S16-11 right click "+(multiple?"inside selection keeps all files":"outside selection targets only clicked file"));
                }finally{current?.Close();}
                await until(()=>popup==null);
                check(current.IsDisposed,"closed file menu released");
            }
            await FileMenu(2,true);
            await FileMenu(1,false);
            key(Keys.Space);Refresh();
            check(selectedFiles.Count==0,"space clears last file before keyboard menu");
            key(Keys.Shift|Keys.F10);
            try{check(popup?.Visible==true&&Selection().SequenceEqual(new[]{files[1]}),"Shift+F10 selects the focused file before opening its menu");}
            finally{popup?.Close();}
            await until(()=>popup==null);
            SelectFile(files[0],Keys.None);SelectFile(files[4],Keys.Control);SelectFile(files[2],Keys.Control);Refresh();
            key(Keys.Shift|Keys.F10);
            try{check(popup?.Visible==true&&Selection().SequenceEqual(new[]{files[0],files[2],files[4]}),"Shift+F10 keeps multi-selection");}
            finally{popup?.Close();}
            await until(()=>popup==null);
            lastCopyTest=null;key(Keys.Control|Keys.C);await until(()=>lastCopyTest!=null);
            var expected=string.Join(Environment.NewLine,Selection().Select(f=>f.Path));
            check(lastCopyTest==expected,"Ctrl+C CF_HDROP, no system clipboard access");
            lastCopyTest=null;key(Keys.Control|Keys.Shift|Keys.C);await until(()=>lastCopyTest!=null);
            check(lastCopyTest==expected,"Ctrl+Shift+C ordered paths");
            // A held shortcut must never start another full-size bitmap.
            // Superseded requests, including queued ones, must not publish.
            var holdCopy=new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
            int copiesStarted=0,copiesPublished=0;
            async Task<bool> Probe(Func<bool> current,uint sequence){
                copiesStarted++;
                await holdCopy.Task;
                if(!current())return false;
                copiesPublished++;return true;
            }
            var activeCopy=QueueCopy(files[0],Probe);
            var repeated=Enumerable.Range(0,100).Select(_=>QueueCopy(files[0],Probe)).ToArray();
            var queuedCopy=QueueCopy(files[1],Probe);
            var lastCopy=QueueCopy(files[2],Probe);
            bool coalesced=repeated.All(t=>t.IsCompleted&&!t.Result)&&copiesStarted==1;
            holdCopy.SetResult(true);
            var results=await Task.WhenAll(activeCopy,queuedCopy,lastCopy);
            check(coalesced&&results.SequenceEqual(new[]{false,false,true})&&copiesStarted==2&&copiesPublished==1,
                "100 repeats reuse the active copy, only the latest distinct file is published");
            check(await QueueCopy(files[2],Probe)&&copiesPublished==2,"copying the same file again works after completion");
            await until(()=>pendingPictures.Count==0);
            notice="";noticeTimer.Stop();snap("gallery-selection");
            var saved=Selection();key(Keys.F);Refresh();
            check(saved.All(f=>(GalleryProfile.Load().Mask(f.Path)&1)!=0),"F stars the selection");
            library=GalleryProfile.UnreadableFixture();Refresh();
            check(spots.Any(s=>s.id=="gallery-retry"),"unavailable favorites have a retry action");
            click("gallery-retry");await until(()=>!refreshActive);Refresh();
            check(!library.Damaged&&saved.All(f=>(library.Mask(f.Path)&1)!=0)&&spots.All(s=>s.id!="gallery-retry"),
                "manual refresh restores favorites and albums without restarting");
            check(Selection().Select(f=>f.Id).SequenceEqual(saved.Select(f=>f.Id)),"manual refresh keeps the selection");
            saved=Selection(); // Force refresh replaces the inspected metadata objects.
            SetBucket(0);Refresh();
            check(gallery.Results.Count>=3&&saved.All(f=>gallery.Results.Contains(f)),"favourites view");
            int bucket=SaveAlbum(0,null,"Test "+Guid.NewGuid().ToString("N").Substring(0,6),saved);
            SetBucket(bucket);Refresh();
            check(gallery.Results.SequenceEqual(saved),"album membership");
            string old=library.Albums[bucket],next=old+" ✓";
            SaveAlbum(bucket,old,next,null);Mark(saved.Take(1).ToArray(),bucket,false);Refresh();
            check(gallery.Results.Count==2&&library.Albums[bucket]==next&&(library.Mask(saved[0].Path)&1)!=0,"album rename and remove membership only");
            RemoveAlbum(bucket,next);Refresh();
            check(saved.All(f=>f.SameFile()&&(library.Mask(f.Path)&(1<<bucket))==0),"deleting a collection preserves all media");
            Mark(saved,0,false);
            SetBucket(-1);Refresh();
            int spot=gallery.Top(31)-12;
            ScrollTo(spot);Refresh();
            SetFilter(f=>{f.Type=3;return f;});Refresh();
            check(gallery.Results.Count==1&&gallery.Results[0].Type=="gif","GIF filter");
            ResetFilters();Refresh();check(scroll==spot,"reset filter restores timeline position");
            var day=gallery.Days[gallery.GroupAt(scroll)];
            ChooseDate(day.Date,day.Date.AddDays(1));Refresh();
            check(gallery.Days.Count==1&&gallery.Results.Count==day.Count,"calendar date range");
            var january=new DateTime(day.Date.Year,1,1);
            ChooseDate(january,january.AddYears(1));Refresh();
            check(filter.YearOnly&&!filter.DayOnly&&spots.Single(s=>s.id=="gallery-month").name==january.ToString("yyyy",Locale),
                "full year is never labelled as January");
            ChooseDate(january,january.AddMonths(1));Refresh();
            check(!filter.YearOnly&&!filter.DayOnly&&!filter.Covers(january,january.AddDays(1))&&
                spots.Single(s=>s.id=="gallery-month").name==MonthName(january),"January, the first of January and a full year remain distinct");
            ResetFilters();Refresh();
            key(Keys.Control|Keys.F);search.Text="пример 003";Refresh();
            check(GalleryScope&&gallery.Results.Count==10&&gallery.Results.All(f=>Path.GetFileName(f.Path).StartsWith("Пример 003")),"Ctrl+F scoped name search");
            var scoped=filter;scoped.Start=january.AddYears(-1);scoped.Until=january;
            check(CalendarCounts(files,scoped,library,Locale).Sum(m=>m.Value)==10&&scoped.Until==january,
                "calendar ignores its own interval and preserves text search and original range");
            key(Keys.Control|Keys.K);search.Text="Захват";Refresh();
            check(globalSearch&&spots.Any(s=>s.id=="result-0"),"global search overlays the scoped query");
            key(Keys.Escape);Refresh();
            check(GalleryScope&&draft=="пример 003"&&gallery.Results.Count==10,"Escape restores gallery search");
            var found=gallery.Results[4];ShowInHistory(found);Refresh();
            check(gallery.Results.Count==length&&spots.Any(s=>s.media==found)&&selectedFiles.Contains(found.Id),"jump from search to one file in chronology");
            ReturnToResults();Refresh();
            check(draft=="пример 003"&&gallery.Results.Count==10,"return to the previous results");
            ResetFilters();Refresh();ScrollTo(gallery.Top(102)-42);Refresh();
            int n=gallery.IndexAt(scroll+80,1);
            int anchor=gallery.Top(n)-scroll;
            var point=new Point(galleryArea.X+gallery.Width+gallery.Gap+14,galleryArea.Y+80);
            ChangeView(false,2,point);Refresh();
            check(Math.Abs(gallery.Top(n)-scroll-anchor)<=1,"cursor row anchored across grid zoom");
            key(Keys.Control|Keys.OemMinus);Refresh();check(galleryZoom==1,"Ctrl+minus thumbnail zoom");
            ScrollTo(0);Refresh();click("gallery-list");
            await until(()=>pendingPictures.Count==0);
            check(galleryList&&gallery.Columns==1&&spots.Count(s=>s.media!=null)<16,"virtualised list mode");
            snap("gallery-list");
            var listSize=Size;
            Size=MinimumSize;ScrollTo(0);Refresh();
            await until(()=>pendingPictures.Count==0);Refresh();
            snap("gallery-list-small");
            var columns=ListColumns(gallery.Width);
            string complex=string.Concat(Enumerable.Repeat("e\u0301\U0001f4f7",20))+".jpeg";
            string cut=ShortName(complex,columns.name,14,true);
            check(columns.name>70&&cut.IndexOf('…')>0&&cut.EndsWith("….jpeg",StringComparison.Ordinal)&&!cut.Contains("e…")&&
                !char.IsHighSurrogate(cut[cut.IndexOf('…')-1])&&Measure(cut,14,true)<=columns.name,
                "compact list preserves file extension, surrogate pairs and accent marks in bold names");
            check(Duration(new MediaFile{Type="mp4",Duration=new TimeSpan(2,3,4,5)})=="▶ 51:04:05",
                "duration label includes whole days");
            check(Duration(new MediaFile{Type="mp4"})=="▶ MP4"&&Duration(new MediaFile{Type="gif"})=="GIF",
                "an unknown duration does not claim the file is zero seconds long");
            int previousStep=0;
            for(int level=0;level<4;level++){
                GalleryZoomAt(zoomRect.Left+6+(int)Math.Round(68*level/3.0));Refresh();
                var sizing=ListColumns(gallery.Width);
                check(galleryList&&gallery.Columns==1&&galleryZoom==level&&gallery.Step>previousStep&&
                    sizing.left>21&&sizing.name>70&&gallery.Step>=MinimumListStep,
                    "resize list thumbnails without switching views "+level);
                previousStep=gallery.Step;
            }
            await until(()=>pendingPictures.Count==0);Refresh();snap("gallery-list-large");
            key(Keys.Control|Keys.OemMinus);Refresh();
            check(galleryList&&galleryZoom==2,"Ctrl+minus shrinks list rows");
            ScrollTo(gallery.Top(32));Refresh();
            var pointer=new Point(galleryArea.Left+40,galleryArea.Top+gallery.Step-12);
            int beforeItem=gallery.IndexAt(scroll+pointer.Y-galleryArea.Top);
            for(int tick=0;tick<3;tick++)ZoomGallery(-30,pointer);
            check(galleryZoom==2,"high precision wheel waits for a complete step");
            ZoomGallery(-30,pointer);Refresh();
            check(galleryZoom==1&&galleryList&&beforeItem==gallery.IndexAt(scroll+pointer.Y-galleryArea.Top),
                "list zoom keeps the item under the pointer even at the bottom of a row");
            ScrollTo(0);
            Size=listSize;Refresh();
            click("gallery-grid");ScrollTo(maxScroll/3);Refresh();
            check(nextLabels.Count==0&&galleryLabels.Count==spots.Count(s=>s.media!=null)&&
                galleryLabels.Keys.All(f=>spots.Any(s=>s.media==f)),"caption cache holds only visible files after view change and scroll");
            timelineY=track.Y+track.Height/3;Refresh();await until(()=>pendingPictures.Count==0);
            snap("gallery-dates");
            check(spots.Single(s=>s.id=="timeline").name.Contains(DayCount(gallery.Days[gallery.GroupAt(TimelineOffset(timelineY))])),"timeline hover date and exact count");
            timelineY=-1;
            key(Keys.End);Refresh();check(scroll>=maxScroll-16&&galleryCursor==gallery.Results.Last().Id,"keyboard end reaches last file");
            key(Keys.Home);Refresh();Deselect();ScrollTo(0);Refresh();
            click("media-"+sample.Id);key(Keys.Control|Keys.R);await until(()=>!refreshActive);Refresh();
            check(selectedFiles.Contains(sample.Id)&&galleryCursor==sample.Id&&scroll==0,"Ctrl+R preserves selected identity and position");
            Deselect();Refresh();
            Directory.CreateDirectory(tmp);
            File.WriteAllBytes(before,SampleArt(true));
            AttachArchive(tmp);await until(()=>!refreshActive&&files.Count==length+1);Refresh();
            var qr=catalog.Find(before);
            check(qr!=null&&files[0]==qr&&Path.GetFileName(latest?.Path)=="Рассвет.jpg"&&!recentOutputs.Contains(qr),
                "S07-10 new external file is first in gallery but never promoted to last capture");
            var journal=Path.Combine(Program.Profile,"recent-files.txt");
            var journalBytes=File.ReadAllBytes(journal);
            try{
                File.WriteAllText(journal,lastMovie.Path+"\r\n",System.Text.Encoding.Unicode);
                ReadRecent(false);
                check(latest==null&&lastMovie?.Type=="mp4"&&recentOutputs.Length==1,"no screenshot fallback when only a movie is known");
                GalleryProfile.RememberRecent(before);GalleryProfile.RememberRecent(before);ReadRecent(false);
                check(latest==qr&&recentOutputs.Length==2&&lastMovie?.Type=="mp4","explicit capture enrolment and duplicate suppression");
            }finally{File.WriteAllBytes(journal,journalBytes);ReadRecent(false);}
            string tag=ReadLanguage();
            var codes=await Task.Run(()=>ReadCodes(qr,tag,CancellationToken.None));
            check(codes.Length==2&&codes.Any(v=>v.Contains("Привет"))&&codes.Any(v=>v.Contains("example.org")),"S32-03 decode real PNG from a validated gallery handle");
            using(var b=new Bitmap(1440,360)){
                using(var g=Graphics.FromImage(b))using(var font=new Font("Arial",108,FontStyle.Bold,GraphicsUnit.Pixel)){
                    g.Clear(Color.White);g.DrawString("ALPHA CAPTURE 2468",font,Brushes.Black,64,68);
                }
                b.Save(before,ImageFormat.Png);
            }
            catalog.Touch(before);RefreshFiles(true);
            await until(()=>!refreshActive&&catalog.Find(before)?.Width==1440);Refresh();
            check(catalog.Root==original&&catalog.Find(before)!=null&&catalog.Find(before).Root==tmp,"additional source distinct from save destination");
            var archived=catalog.Find(before);
            sample=catalog.Find(sample.Id);
            string editor=Program.Worker(new[]{"--edit-shot","25","0","4096","2",sample.Id.ToString(),sample.Version.ToString()},
                out long source,out long version);
            check(editor=="--edit-shot 25 0 4096 2"&&source==sample.Id&&version==sample.Version&&
                Program.Worker(new[]{"--edit-shot","25","0","4096","0","0","100"},out _,out _)==null&&
                Program.Worker(new[]{"--edit-shot","25","0","4096","2","-1","100"},out _,out _)==null,
                "S18-09 typed worker strips pair metadata and rejects invalid identities");
            editRecord=ImageLinks.Record(archived.Id);
            ImageLinks.Save(source,version,before);
            check(ImageLinks.Original(catalog,archived)==sample&&File.ReadAllText(editRecord).IndexOfAny(new[]{'/',(char)92,':'})<0,
                "S18-09 one local link record without names, paths or content");
            Mark(new[]{archived},0,true);
            RenameTo(archived,Path.GetFileName(after));await until(()=>!refreshActive&&catalog.Find(after)!=null);
            check(catalog.Find(after).Id==archived.Id&&library.Mask(after)==1&&library.Mask(before)==0,"renamed fixture retained star and identity");
            var renamed=catalog.Find(after);
            check(ImageLinks.Original(catalog,renamed)==catalog.Find(sample.Id),"S18-09 link survives rename");
            using(var viewer=new PhotoViewer(this,renamed,null,files)){
                viewer.Show(this);await until(()=>viewer.Loaded);
                recycling=true;
                try{
                    check(viewer.TestBusyEdits()&&library.Mask(after)==1,"S18-10 busy viewer stays open and keeps favorite");
                }finally{recycling=false;}
                sample=catalog.Find(sample.Id);
                viewer.FollowOriginal(sample,true);
                check(viewer.Follow==sample&&viewer.CompareOriginal&&viewer.Current==renamed,"open pair from single viewer, original first");
            }
            check(await RecycleOnSta(()=>Thread.CurrentThread.GetApartmentState()==ApartmentState.STA&&
                !Thread.CurrentThread.IsThreadPoolThread?1:0)==1,"S18-10 recycle batch uses a dedicated STA");
            await until(()=>!refreshActive);
            CheckRecycleGuards(check);
            int recycled=await RecycleFiles(new[]{catalog.Find(after)});await until(()=>!refreshActive);
            check(recycled==1&&File.Exists(after)&&library.Mask(after)==1,
                "S18-10 native COM guard passed, test recycle leaves the original and its star intact");
            string copies=Path.Combine(tmp,"out");
            Directory.CreateDirectory(copies);
            var entry=catalog.Find(after);
            using(var stop=new CancellationTokenSource()){
                var token=stop.Token;
                Task<BatchResult> Batch(WorkKind kind,MediaFile[] inputs,int limit=0,string query=null)=>Task.Run(()=>
                    RunBatch(kind,inputs,query??copies,limit,"en-US",original,null,token));
                var pair=new[]{entry,entry};
                var result=await Batch(WorkKind.Copy,pair);
                check(result.Successful==2&&result.Renamed==1&&Directory.GetFiles(copies).All(p=>File.ReadAllBytes(p).SequenceEqual(File.ReadAllBytes(after))),
                    "copy twice without overwriting existing names or changing bytes");
                var conflict=await Batch(WorkKind.Move,new[]{entry});
                check(conflict.Skipped==1&&entry.SameFile(),"move refuses existing filename");
                var movie=files.First(f=>f.Type=="mp4");
                var encoded=await Batch(WorkKind.Export,new[]{entry,movie},-720);
                var png=await Batch(WorkKind.Export,new[]{entry},1080);
                say($"Export jpg={encoded.Successful} png={png.Successful} original={entry.SameFile()} files={Directory.GetFiles(copies).Length} errors="+string.Join(" | ",encoded.Errors.Concat(png.Errors).Select(e=>e.error)));
                check(encoded.Successful==1&&encoded.Skipped==1&&png.Successful==1&&entry.SameFile(),"local conversion worker JPEG/PNG, explicit video skip");
                foreach(int limit in new[]{720,1080}){
                    var output=Directory.GetFiles(copies,"*-"+limit+".*").Single();
                    using(var image=Image.FromFile(output))check(image.Width==limit&&image.Height==limit/4,"proportional export "+limit);
                }
                var ocr=await Batch(WorkKind.ReadText,new[]{entry},0,"2468");
                say("OCR synthetic matches="+ocr.Matches.Count+" skipped="+ocr.Skipped);
                check(ocr.Completed==1&&((ocr.Matches.Count==1&&ocr.Matches.Contains(entry.Id))||ocr.Skipped==1),"on-demand OCR result or unavailable language");
                var snapshot=GalleryFilter.All;snapshot.Query="2468";snapshot.Hits=ocr.Matches;
                check(snapshot.Match(entry,library)==ocr.Matches.Contains(entry.Id)&&!snapshot.Match(sample,library),"OCR projects matching identities independently of filenames");
                var moveDir=Path.Combine(tmp,"moved");Directory.CreateDirectory(moveDir);
                var moved=await Batch(WorkKind.Move,new[]{entry},0,moveDir);
                var at=Path.Combine(moveDir,Path.GetFileName(entry.Path));
                check(moved.Successful==1&&!File.Exists(after)&&File.Exists(at)&&GalleryProfile.Load().Mask(at)==1,"move within archive keeps the favourite and removes no unrelated files");
                await until(()=>catalog.Find(at)!=null&&!refreshActive);
                var returning=catalog.Find(at);
                check(ImageLinks.Original(catalog,returning)==catalog.Find(sample.Id),"S18-09 link survives same-volume move");
                using(var decoding=NativeImage.OpenImage(returning)){
                    var returned=await Batch(WorkKind.Move,new[]{returning},0,tmp);
                    say($"Return move ok={returned.Successful} old={File.Exists(at)} new={File.Exists(after)} mask={GalleryProfile.Load().Mask(after)} errors="+string.Join(" | ",returned.Errors.Select(e=>e.error)));
                    check(returned.Successful==1&&File.Exists(after)&&GalleryProfile.Load().Mask(after)==1,"move fixture back, preserve star");
                    check(Catalog.Matches(decoding,returning)&&decoding.ReadByte()==137,"rename while thumbnail read lease is open keeps the validated PNG handle");
                }
                Directory.Delete(moveDir);
                stop.Cancel();
                var canceled=await Batch(WorkKind.Copy,new[]{entry});
                check(canceled.Canceled&&canceled.Completed==0,"cancel before batch publication");
            }
            catalog.Touch(after);RefreshFiles(true);await until(()=>!refreshActive&&catalog.Find(after)!=null);
            var oldVersion=catalog.Find(after);
            File.SetLastWriteTimeUtc(after,new DateTime(oldVersion.Version,DateTimeKind.Utc).AddSeconds(4));
            catalog.Touch(after);RefreshFiles(true);await until(()=>!refreshActive&&catalog.Find(after)?.Version!=oldVersion.Version);
            check(catalog.Find(after)!=null&&ImageLinks.Original(catalog,catalog.Find(after))==null,
                "S18-09 overwritten or updated PNG loses stale association");
            File.WriteAllText(editRecord,"ShareY.Edit.1 0 0 garbage 0");
            check(ImageLinks.Original(catalog,catalog.Find(after))==null,"malformed association ignored");
            int sourceId=library.Sources.Single(p=>p.Value==tmp).Key;
            DetachArchive(sourceId,tmp);await until(()=>!refreshActive&&files.Count==length);
            check(File.Exists(after)&&library.Mask(after)==1&&catalog.Root==original,"detach keeps file and offline metadata");
            say("Gallery synthetic files="+length);
        }finally{
            if(editRecord!=null&&File.Exists(editRecord))File.Delete(editRecord);
            if(backup==null){if(File.Exists(path))File.Delete(path);}
            else File.WriteAllBytes(path,backup);
            // The fixture deliberately restores a first run with no index.
            library=GalleryProfile.Load();
            LoadOptions();ResetGallery();
            if(File.Exists(before))File.Delete(before);
            if(File.Exists(after))File.Delete(after);
            foreach(var sub in new[]{"out","moved"}){
                string generated=Path.Combine(tmp,sub);
                if(!Directory.Exists(generated))continue;
                foreach(var output in Directory.GetFiles(generated,"Переименованный*"))File.Delete(output);
                Directory.Delete(generated);
            }
            if(Directory.Exists(tmp))Directory.Delete(tmp);
            await until(()=>!refreshActive);ScrollTo(0);Refresh();
        }
    }
    private void CheckRecycleGuards(Action<bool,string> check){
        if(!CanRecycle(1))throw new InvalidOperationException("Unexpected gallery activity in the fixture");
        bool blocked=false;
        try{
            recycling=true;
            try{ChangeMarks(_=>throw new InvalidOperationException("Unexpected edit during recycle"));}
            catch(ApplicationException ex){blocked=ex.Message==GalleryBusy;}
            check(blocked&&!CanRecycle(1),"S18-10 pending recycle blocks edits before loading the index and rejects a second request");
            recycling=false;
            refreshActive=true;bool scan=!CanRecycle(1);refreshActive=false;
            fileGesture=new FileGesture();bool gesture=!CanRecycle(1);fileGesture=null;
            outgoing=Array.Empty<MediaFile>();
            check(scan&&gesture&&!CanRecycle(1),"S18-10 active scan, pending drag and active drop block recycle");
        }finally{recycling=refreshActive=false;fileGesture=null;outgoing=null;}
        RequireGalleryEdit();
        check(CanRecycle(1)&&!CanRecycle(0),"S18-10 an idle gallery accepts a nonempty selection again");
        var small=new MediaFile{Length=uint.MaxValue};
        var large=new MediaFile{Length=(long)uint.MaxValue+1};
        var candidates=RecycleSelection(new[]{large,small,large},out int skipped);
        check(skipped==2&&candidates.Length==1&&candidates[0]==small&&
            RecycleSelection(new[]{large},out skipped).Length==0&&skipped==1,
            "S18-10 recycle confirmation excludes files from 4 GiB without truncating the size");
    }
    private async Task CheckFileDrag(Action<bool,string> check,Func<Func<bool>,Task> until,Action<Keys> key,Action<string> snap){
        var original=Selection();
        MouseEventArgs Start(int index){
            Refresh();
            var box=D(spots.First(s=>s.media==files[index]).r);
            var start=new MouseEventArgs(MouseButtons.Left,1,box.X+box.Width/2,box.Y+box.Height/2,0);
            OnMouseDown(start);return start;
        }
        void Move(MouseEventArgs e)=>OnMouseMove(new MouseEventArgs(MouseButtons.Left,1,e.X+SystemInformation.DragSize.Width+7,e.Y,0));
        DragEventArgs Over(string id,DataObject data){
            var r=D(spots.First(s=>s.id==id).r);
            var point=PointToScreen(new Point(r.X+r.Width/2,r.Y+r.Height/2));
            return new DragEventArgs(data,1,point.X,point.Y,DragDropEffects.Copy,DragDropEffects.None);
        }
        int count=0;
        string actual=null;
        DragDropEffects effects=DragDropEffects.None;
        bool target=false;
        try{
            testFileDrag=(data,allowed)=>{
                actual=ReadDropFiles(data);effects=allowed;count++;
                var over=Over("tab-1",data);OnDragEnter(over);
                target=over.Effect==DragDropEffects.Copy&&dropBucket=="tab-1";
                if(count==1){Refresh();snap("gallery-drop");}
                over=Over("tab-2",data);OnDragOver(over);
                target&=dropBucket=="tab-2";OnDragLeave(EventArgs.Empty);
                over=Over("tab-0",data);OnDragOver(over);
                target&=dropBucket==null&&over.Effect==DragDropEffects.None;
            };
            var e=Start(0);OnMouseMove(e);
            check(fileGesture!=null&&!fileGesture.started&&count==0&&Selection().SequenceEqual(original),
                "drag threshold leaves multi-selection intact before movement");
            key(Keys.Escape);Move(e);OnMouseUp(e);
            check(fileGesture==null&&count==0&&Selection().SequenceEqual(original),"Escape cancels drag without opening or clearing selection");
            e=Start(0);Move(e);
            await until(()=>count==1||fileGesture==null&&outgoing==null);OnMouseUp(e);Refresh();
            check(count==1&&effects==DragDropEffects.Copy&&actual==string.Join(Environment.NewLine,original.Select(f=>f.Path))&&
                Selection().SequenceEqual(original)&&target&&dropBucket==null&&!AllowDrop&&original.All(f=>f.SameFile()),
                "CF_HDROP exports selected files in display order, copy only, favorites and albums highlighted");
            var hoverOnly=testFileDrag;
            var before=GalleryProfile.Load();
            var outside=files[1];
            long cursor=galleryCursor,anchor=rangeStart;
            int drops=0;
            try{
                // Start with a mixed selection. Dropping must add the missing
                // flags, even when an already starred item starts the drag.
                ChangeMarks(p=>{
                    foreach(var f in original)SetMark(p,f.Path,1,f==original[0]);
                });
                testFileDrag=(data,allowed)=>{
                    var over=Over("tab-1",data);OnDragEnter(over);OnDragOver(over);
                    var drop=Over("tab-1",data);OnDragDrop(drop);
                    if(drop.Effect==DragDropEffects.Copy&&acceptedBucket=="tab-1"&&dropBucket==null)drops++;
                };
                for(int pass=1;pass<=2;pass++){
                    e=Start(0);Move(e);
                    await until(()=>fileGesture==null&&outgoing==null);OnMouseUp(e);Refresh();
                    var after=GalleryProfile.Load();
                    check(drops==pass&&!after.Damaged&&original.All(f=>after.Mask(f.Path)==(before.Mask(f.Path)|1)&&
                        library.Mask(f.Path)==after.Mask(f.Path))&&after.Mask(outside.Path)==before.Mask(outside.Path),
                        pass==1?"internal drop stars only the dragged files":"repeated drop keeps every favorite starred");
                    check(Selection().SequenceEqual(original)&&galleryCursor==cursor&&rangeStart==anchor&&
                        acceptedBucket==null&&dropBucket==null&&!AllowDrop&&!Capture,
                        "favorites drop keeps the selection and resets drag state "+pass);
                }
            }finally{
                testFileDrag=hoverOnly;
                ChangeMarks(p=>{
                    foreach(var f in original)SetMark(p,f.Path,1,(before.Mask(f.Path)&1)!=0);
                });
            }
            var restored=GalleryProfile.Load();
            check(!restored.Damaged&&original.All(f=>restored.Mask(f.Path)==before.Mask(f.Path)),
                "favorites drop restores the fixture flags");
            e=Start(1);Move(e);
            await until(()=>count==2||fileGesture==null&&outgoing==null);OnMouseUp(e);
            check(count==2&&actual==files[1].Path&&Selection().SequenceEqual(new[]{files[1]}),
                "drag outside selection exports only pointed file");
            var pause=new TaskCompletionSource<bool>();
            testTransferGate=pause.Task;
            e=Start(1);Move(e);OnMouseUp(e);pause.SetResult(true);await Task.Delay(60);
            check(count==2&&fileGesture==null&&outgoing==null&&!Capture,"mouse released during validation never starts a delayed drag");
        }finally{
            testFileDrag=null;testTransferGate=null;Capture=false;
            foreach(var f in original)SelectFile(f,f==original[0]?Keys.None:Keys.Control);
            Refresh();
        }
    }
    private static void TestGalleryRows(Action<bool,string> check){
        foreach(string id in new[]{"ru-RU","en-US","de-DE","es-ES","fr-FR","zh-CN"}){
            var locale=System.Globalization.CultureInfo.GetCultureInfo(id);
            bool monthFirst=id=="en-US"||id=="zh-CN";
            string stamp=(monthFirst?"04":"03")+locale.DateTimeFormat.DateSeparator+(monthFirst?"03":"04");
            check(GalleryDay(new DateTime(2026,4,3),locale)==stamp,"compact gallery date follows the list order in "+id);
        }
        var files=new List<MediaFile>();
        var lengths=new[]{4,1,2,6,4};
        for(int group=0;group<lengths.Length;group++)
            for(int i=0;i<lengths[group];i++)
                files.Add(new MediaFile{Id=files.Count+1,Path=@"C:\QA\App"+group+"_aA"+i.ToString("000000")+".png",
                    Modified=new DateTime(2026,12,20-group)});
        var layout=new GalleryLayout();
        int column=-1;
        check(layout.MoveRow(0,1,0,ref column)==-1,"empty gallery has no next row");
        foreach(bool byApp in new[]{false,true}){
            var scope=GalleryFilter.All;scope.ByApp=byApp;
            layout.Rebuild(files,scope,new GalleryProfile());layout.Layout(804,1,false);
            check(layout.Columns==4&&layout.Days.Select(d=>d.Count).SequenceEqual(lengths),"four columns with short date or app groups");
            int current=3;column=-1;
            int Move(int dir,int page=0)=>current=layout.MoveRow(current,dir,page,ref column);
            check(Move(1)==4&&Move(1)==6&&Move(1)==10&&Move(1)==12&&Move(1)==16&&Move(1)==16,
                "Down visits every visual row and restores column four after short groups");
            check(Move(-1)==12&&Move(-1)==10&&Move(-1)==6&&Move(-1)==4&&Move(-1)==3&&Move(-1)==3,
                "Up mirrors Down and respects the first row");
            int distance=layout.Top(10)-layout.Top(3);
            check(Move(1,distance)==10&&Move(-1,distance)==3&&Move(1,distance-1)==6,
                "Page keys include intervening headings and keep the preferred column");
            check(Move(-1,1)==4&&Move(1,1)==6,"a short viewport still advances one row");
            current=4;column=-1;
            check(Move(1)==5&&Move(1)==7,"single-item group never skips the next group");
            layout.Layout(804,1,true,90);column=-1;
            check(Move(-1)==6&&Move(1)==7&&Move(1,180)==9,"list view steps across group boundaries and variable heights");
        }
    }
    private static void TestGalleryScale(Action<bool,string> check,Action<string> say){
        TestGalleryRows(check);
        var records=new List<MediaFile>(Catalog.MaxFiles);
        var stamp=new DateTime(2026,12,29);
        for(int i=0;i<Catalog.MaxFiles;i++)records.Add(new MediaFile{Id=i+1,Modified=stamp.AddMinutes(-10*i),Path="C:\\QA\\"+i+".png",Width=640,Height=480});
        var timer=Stopwatch.StartNew();
        var model=new GalleryLayout();var data=new GalleryProfile();
        model.Rebuild(records,GalleryFilter.All,data);model.Layout(804,1,false);
        check(model.Results.Count==50000&&model.IndexAt(model.Top(49999))>=49996&&model.ContentHeight>1500000,"50,000 items and last-row lookup");
        var elapsed=timer.Elapsed.TotalMilliseconds;
        timer.Restart();
        long verify=0;
        for(int i=0;i<20000;i++)verify+=model.IndexAt((int)((long)i*model.ContentHeight/20000));
        check(verify>450000000&&verify<550000000,"20,000 scroll offsets map into the history");
        say($"50,000 synthetic layout ms={elapsed:F2}, 20,000 positions ms={timer.Elapsed.TotalMilliseconds:F2}, days={model.Days.Count}");
        var bytes=GC.GetAllocatedBytesForCurrentThread();var calendar=CalendarCounts(records,GalleryFilter.All,data,null);
        bytes=GC.GetAllocatedBytesForCurrentThread()-bytes;
        say("Calendar 50,000 entries bytes allocated="+bytes);
        check(bytes<128*1024&&calendar.Sum(m=>m.Value)==records.Count&&calendar.Length==12&&
            calendar[0].Key==new DateTime(2026,12,1)&&calendar[11].Key==new DateTime(2026,1,1),"S17-02 counts only for a 50,000-file calendar");
        string Name(string value)=>GalleryApplications.Name(new MediaFile{Path=@"C:\Private\Word\"+value+".png"});
        check(Name("Блокнот 2026-12-28 18-24-55")=="Блокнот"&&Name("Photoshop_28.12.2026_18-24-55-100_X0A4")=="Photoshop"&&
            Name("Studio 2_20261227_123456 (2) — разметка (3)")=="Studio 2"&&Name("App-021518")=="App"&&Name("App_A0d8")=="App",
            "recognise legacy export dates, time, suffixes, copies and annotations");
        check(Name("ShareY 2026-12-28")==""&&Name("2026-12-28 13-50-29")==""&&Name("Отпуск 2026")==""&&Name("My photo")==""&&
            Name("Фото")==""&&GalleryApplications.Name(new MediaFile{Path="Phone 20261229.gif",Type="gif"})=="","no app for unlabelled or video files, no guesses from paths");
        var test=new MediaFile{Path=@"C:\QA\new.jpg",Mime="image/jpeg",Width=240,Height=160,Orientation=6,Modified=stamp};
        foreach(var term in new[]{"new","JPEG","160 × 240","160х240","2026-12-29","29.12.2026"})
            check(new GalleryTerm(term,null).Includes(test),"Ctrl+F indexed term "+term);
        check(!new GalleryTerm("240x160",null).Includes(test),"search uses displayed dimensions");
        for(int i=0;i<records.Count;i++){
            var file=records[i];
            file.Path=@"C:\QA\"+(i%10==0?"ShareY":(i%2==0?"Viewer ":"viewer ")+(2+i%7))+" 2026-12-28 20-08-42 ("+i+").png";
        }
        var grouped=GalleryFilter.All;grouped.ByApp=true;
        timer.Restart();model.Rebuild(records,grouped,data);model.Layout(804,1,false);timer.Stop();
        check(model.Results.Count==50000&&model.Days.Count==8&&model.Days.Last().App==""&&model.Days.Last().Count==5000&&
           model.Days.Sum(g=>g.Count)==records.Count&&model.Results.Distinct().Count()==records.Count,
           "50,000 application grouping, case insensitive, unlabelled files last, no loss or duplication");
        say($"50,000 grouped by app ms={timer.Elapsed.TotalMilliseconds:F2}");
        var groupedRows=model.Results;model.Rebuild(records,grouped,data);
        check(groupedRows==model.Results,"grouping cached while scrolling");
        grouped.Oldest=true;model.Rebuild(records,grouped,data);model.Layout(804,1,false);
        check(model.Results[0].Id>model.Results[1].Id&&model.Days.Last().App==""&&model.IndexAt(model.Top(49999))>=49996,
              "application order retained, reverse inside each group, last row reachable");
        grouped.Hits=new HashSet<long>{1,4,51,101,2001,46001};
        model.Rebuild(records,grouped,data);
        check(model.Results.Count==grouped.Hits.Count&&model.Results.All(f=>grouped.Hits.Contains(f.Id)),
            "OCR hit list alone limits application groups");
        grouped.ByApp=false;grouped.Oldest=false;
        model.Rebuild(records,grouped,data);
        check(model.Results.SequenceEqual(records.Where(f=>grouped.Hits.Contains(f.Id))),
            "OCR hit list alone limits date groups");
        grouped.ByApp=true;grouped.Hits=null;grouped.Query="Viewer";
        bytes=GC.GetAllocatedBytesForCurrentThread();
        model.Rebuild(records,grouped,data);
        bytes=GC.GetAllocatedBytesForCurrentThread()-bytes;
        say("Application search 50,000 bytes allocated="+bytes);
        check(model.Results.Count==45000&&model.Days.Count==7&&bytes<2600000,
            "one grouped pass and temporary prefix reuse for 50,000 entries");
        var sameSlot=Enumerable.Range(0,512).Select(i=>new MediaFile{
            Id=i+1,Modified=stamp,Path=(i%2==0?"Abcd1":"Axcd1")+"_20261229.png"}).ToList();
        grouped.Query=null;model.Rebuild(sameSlot,grouped,data);
        check(model.Days.Count==2&&model.Days.All(g=>g.Count==256)&&
            model.Results.Take(256).All(f=>f.Path.StartsWith("Abcd1",StringComparison.Ordinal)),
            "prefix cache collision never merges names");
    }
 }
}
#endif
