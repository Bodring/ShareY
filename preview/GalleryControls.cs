using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private int galleryColumn=-1,galleryColumnCount;
    private void ResetGallery(){
        galleryColumn=-1;
        selectedFiles.Clear();galleryCursor=rangeStart=preserveId=resumeFile=0;gallery=new GalleryLayout();
        filter=GalleryFilter.All;galleryReturn=null;storedScroll=scrollBeforeFilter=0;
        if(GalleryScope){WriteQuery("");scroll=0;}
    }
    private void RememberGalleryAnchor(int index){
        if(index<0||index>=gallery.Results.Count)return;
        preserveId=gallery.Results[index].Id;
        preserveOffset=gallery.Top(index)-scroll;
    }
    private void ReconcileGallery(){
        galleryColumn=-1;
        if(gallery.Results.Count>0&&GalleryScope&&scroll>0&&preserveId==0&&resumeFile==0)
            RememberGalleryAnchor(gallery.IndexAt(scroll+4));
        if(selectedFiles.Count>0)selectedFiles.RemoveWhere(id=>catalog.Find(id)==null);
        if(catalog.Find(galleryCursor)==null)galleryCursor=0;
        if(catalog.Find(rangeStart)==null)rangeStart=0;
    }
    private void ReloadGallery(){
        // Reload the album index as well as the media. LoadOptions starts
        // its own scan if recovering it also changes the archive roots.
        int revision=catalog.Revision;
        catalog.Touch();
        LoadOptions();
        if(revision==catalog.Revision)RefreshFiles(true);
        QueryExpiry();
        Invalidate();
    }
    private void SetFilter(Func<GalleryFilter,GalleryFilter> apply){
        galleryColumn=-1;
        var next=apply(filter);
        if(next.Query!=filter.Query)next.Hits=null;
        if(!filter.Constrained&&next.Constrained)scrollBeforeFilter=scroll;
        bool restored=filter.Constrained&&!next.Constrained;
        filter=next;galleryReturn=null;preserveId=resumeFile=0;
        scroll=restored?scrollBeforeFilter:0;
        selectedFiles.Clear();galleryCursor=rangeStart=0;
        hoverId=null;timelineY=-1;
        if(search!=null&&GalleryScope&&search.Text!=GalleryQuery)WriteQuery(GalleryQuery);
        Invalidate();
    }
    private void SetBucket(int bucket){
        SetFilter(f=>new GalleryFilter{Bucket=bucket,Oldest=f.Oldest,ByApp=f.ByApp});
        scroll=0;scrollBeforeFilter=0;
    }
    private void ResetFilters()=>SetFilter(f=>new GalleryFilter{Bucket=f.Bucket,Oldest=f.Oldest,ByApp=f.ByApp});
    private void ShowInHistory(MediaFile file){
        galleryColumn=-1;
        galleryReturn=filter;galleryReturnScroll=scroll;
        filter=GalleryFilter.All;WriteQuery("");
        galleryCursor=rangeStart=preserveId=file.Id;
        selectedFiles.Clear();selectedFiles.Add(file.Id);
        preserveOffset=GalleryLayout.Heading;focusId="media-"+file.Id;Invalidate();
    }
    private void ReturnToResults(){
        if(!galleryReturn.HasValue)return;
        filter=galleryReturn.Value;galleryReturn=null;
        selectedFiles.Clear();galleryCursor=rangeStart=preserveId=resumeFile=0;scroll=galleryReturnScroll;
        WriteQuery(GalleryQuery);Invalidate();
    }
    private void ChangeView(bool list,int zoom,Point? point=null){
        zoom=Math.Max(0,Math.Min(3,zoom));
        if(galleryZoom==zoom&&galleryList==list)return;
        if(gallery.Results.Count>0&&galleryArea.Width>0){
            int index=gallery.Index(galleryCursor);
            if(point.HasValue&&galleryArea.Contains(point.Value)){
                int column=(point.Value.X-galleryArea.X)*gallery.Columns/Math.Max(1,galleryArea.Width+gallery.Gap);
                index=gallery.IndexAt(scroll+point.Value.Y-galleryArea.Y,column);
            }
            if(index<0||gallery.Top(index)-scroll>=galleryArea.Height||gallery.Top(index)+gallery.Step<=scroll)
                index=gallery.IndexAt(scroll+galleryArea.Height/2);
            RememberGalleryAnchor(index);
            if(list&&galleryList&&point.HasValue&&galleryArea.Contains(point.Value)&&gallery.Step>0){
                // The pointer may be at the bottom of a large row. Preserve
                // its relative position inside that row when shrinking it.
                int within=point.Value.Y-galleryArea.Y-preserveOffset;
                if(within>=0&&within<gallery.Step)
                    preserveOffset+=within-within*GalleryLayout.ListStep(zoom,MinimumListStep)/gallery.Step;
            }
        }
        galleryColumn=-1;galleryZoom=zoom;galleryList=list;hoverId=null;Invalidate();
    }
    private void GalleryZoomAt(int x)=>ChangeView(galleryList,(int)Math.Round((x-zoomRect.X-6)*3d/68));
    private int galleryWheel;
    private void ZoomGallery(int delta,Point point){
        if(Math.Sign(delta)!=Math.Sign(galleryWheel))galleryWheel=0;
        galleryWheel+=delta;
        int steps=galleryWheel/120;
        galleryWheel%=120;
        if(steps!=0)ChangeView(galleryList,galleryZoom+steps,point);
    }
    private void GroupGallery(bool byApp,bool oldest){
        if(filter.ByApp==byApp&&filter.Oldest==oldest)return;
        int current=gallery.Index(galleryCursor);
        if(current>=0&&gallery.Top(current)-scroll<galleryArea.Height&&gallery.Top(current)+gallery.Step>scroll)
            RememberGalleryAnchor(current);
        else scroll=0;
        galleryColumn=-1;filter.ByApp=byApp;filter.Oldest=oldest;
        hoverId=null;timelineY=-1;scrollBeforeFilter=0;Invalidate();
    }
    private void GalleryOrderMenu(){
        MenuAt("gallery-order",new (string,Action,bool)[]{
            (T("Сначала новые"),()=>GroupGallery(filter.ByApp,false),!filter.Oldest),
            (T("Сначала старые"),()=>GroupGallery(filter.ByApp,true),filter.Oldest),
            (T("По датам"),()=>GroupGallery(false,filter.Oldest),!filter.ByApp),
            (T("По приложению из имени файла"),()=>GroupGallery(true,filter.Oldest),filter.ByApp)
        });
    }
    // Calendar commands retain counts only, never a second grouped copy
    // of all the MediaFile references in a large projection.
    private static KeyValuePair<DateTime,int>[] CalendarCounts(List<MediaFile> source,GalleryFilter scope,
            GalleryProfile marks,System.Globalization.CultureInfo locale){
        var counts=new Dictionary<DateTime,int>();
        scope.Start=scope.Until=default;
        bool limited=scope.Bucket>=0||scope.Constrained||scope.Hits!=null;
        var term=new GalleryTerm(scope.Query,locale);
        foreach(var item in source){
            if(limited&&!scope.Match(item,marks,term))continue;
            var d=item.Modified;var month=new DateTime(d.Year,d.Month,1);
            counts.TryGetValue(month,out int n);counts[month]=n+1;
        }
        return counts.OrderByDescending(m=>m.Key).ToArray();
    }
    private void MonthMenu(){
        var months=CalendarCounts(files,filter,library,Locale);
        var today=DateTime.Today;
        bool SelectedMonth(DateTime date)=>filter.Covers(date,date.AddMonths(1));
        var entries=new List<(string,Action,bool)>();
        if(filter.Start!=default)entries.Add((T("Все даты"),()=>SetFilter(f=>{f.Start=f.Until=default;return f;}),false));
        entries.Add((T("Сегодня"),()=>ChooseDate(today,today.AddDays(1)),filter.Covers(today,today.AddDays(1))));
        entries.Add((T("Вчера"),()=>ChooseDate(today.AddDays(-1),today),filter.Covers(today.AddDays(-1),today)));
        foreach(var year in months.GroupBy(m=>m.Key.Year)){
            int n=year.Key;
            if(months.Length<=12&&months[0].Key.Year==months[months.Length-1].Key.Year){
                foreach(var m in year)entries.Add((MonthName(m.Key)+"  ·  "+GalleryCount(m.Value),()=>ChooseDate(m.Key,m.Key.AddMonths(1)),SelectedMonth(m.Key)));
            }else entries.Add((n+"  ·  "+GalleryCount(year.Sum(m=>m.Value))+"     ›",()=>{
                var list=year.Select(m=>(MonthName(m.Key)+"  ·  "+GalleryCount(m.Value),(Action)(()=>ChooseDate(m.Key,m.Key.AddMonths(1))),SelectedMonth(m.Key))).ToList();
                list.Insert(0,(T("Назад"),MonthMenu,false));
                list.Insert(1,(n.ToString(),()=>ChooseDate(new DateTime(n,1,1),new DateTime(n+1,1,1)),filter.YearOnly&&filter.Start.Year==n));
                MenuAt("gallery-month",list);
            },!filter.DayOnly&&filter.Start!=default&&filter.Start.Year==n));
        }
        MenuAt("gallery-month",entries);
    }
    private void ChooseDate(DateTime start,DateTime end)=>SetFilter(f=>{f.Start=start;f.Until=end;return f;});
    private void MoreGallery(){
        var rows=new List<(string,Action,bool)>{
            (T("Поиск в галерее")+"     Ctrl+F",()=>StartSearch(),false),
            (T("Искать внутри снимков"),SearchInside,filter.Hits!=null),
            (T("Обновить")+"     F5",ReloadGallery,false),
            (T("Выбрать всё")+"     Ctrl+A",SelectAllFiles,false),
            (T("Новая подборка"),()=>NewAlbum(null),false),
            (T("Подключить папку"),ConnectArchive,false),
            (T("Папки галереи"),SourcesMenu,false),
            (T("Папка снимков"),()=>Run(104),false)
        };
        if(historyEnabled)rows.Add((T("Автоочистка снимков")+" · "+ExpiryCaption,
            ()=>ShowExpiry("gallery-more"),false));
        MenuAt("gallery-more",rows);
    }
    private void DrawTimeline(){
        if(gallery.Days.Count==0||maxScroll<=0||galleryArea.Height<25){thumb=track=Rectangle.Empty;return;}
        track=R(sheet.Right-(thin?12:13),galleryArea.Top+7,4,galleryArea.Height-14);
        int h=Math.Min(track.Height,Math.Max(34,(int)((long)track.Height*galleryArea.Height/(galleryArea.Height+maxScroll))));
        int range=track.Height-h;
        thumb=R(track.X,track.Top+(int)((long)range*scroll/maxScroll),4,h);
        string title=T(filter.ByApp?"Приложения":"Шкала дат");
        int offset=timelineY<0?scroll:TimelineOffset(timelineY);
        var day=gallery.Days[gallery.GroupAt(offset)];
        string caption=GroupTitle(day)+"    "+DayCount(day);
        Register("timeline",Rectangle.Inflate(track,5,0),title+" · "+caption,()=>ScrollTo(offset));
        Box(track,2,Blend(c.paper,c.ink,.07));
        bool active=drag||timelineY>=0||keyFocus&&focusId=="timeline";
        if(active&&gallery.Days.Count>1){
            // Bound work to the physical height even for 50,000 dates.
            int last=-10;
            for(int p=0;p<track.Height;p+=3){
                int sy=(int)((long)p*gallery.ContentHeight/Math.Max(1,track.Height));
                int group=gallery.GroupAt(sy);
                if(last==group)continue;
                last=group;
                int n=gallery.Days[group].Count;
                int length=2+Math.Min(thin?5:11,(int)(Math.Log(1+n,2)*2));
                Line(track.Left-length-3,track.Y+p,track.Left-3,track.Y+p,Blend(c.paper,c.sub,.55));
            }
        }
        Box(thumb,2,active?c.accent:Blend(c.paper,c.ink,.48));
        if(active){
            int width=Math.Min(sheet.Width-44,Measure(caption,13)+24);
            int y=Math.Max(track.Top,Math.Min(track.Bottom-35,(timelineY<0?thumb.Top+h/2:timelineY)-17));
            var bubble=R(track.Left-width-20,y,width,35);
            Box(bubble,9,c.card,c.line);Label(caption,Inside(bubble,5),13,c.ink,false,1);
        }
    }
    private int TimelineOffset(int y)=>(int)Math.Max(0,Math.Min(maxScroll,(long)(y-track.Y-thumb.Height/2)*maxScroll/Math.Max(1,track.Height-thumb.Height)));
    private void SetTimelineHover(Point p){
        int before=timelineY;
        timelineY=GalleryScope&&maxScroll>0&&(drag||Rectangle.Inflate(track,6,0).Contains(p))?p.Y:-1;
        if(before!=timelineY)Invalidate(D(R(sheet.Right-Math.Min(sheet.Width,530),sheet.Top,Math.Min(sheet.Width,530),sheet.Height)));
    }
    private void SelectFile(MediaFile file,Keys mods){
        int index=gallery.Index(file.Id);
        if(index<0)return;
        bool ctrl=(mods&Keys.Control)!=0,shift=(mods&Keys.Shift)!=0;
        int start=shift?gallery.Index(rangeStart):-1;
        if(!ctrl)selectedFiles.Clear();
        if(start>=0){
            for(int i=Math.Min(index,start);i<=Math.Max(index,start);i++)selectedFiles.Add(gallery.Results[i].Id);
        }else{
            if(!ctrl||!selectedFiles.Remove(file.Id))selectedFiles.Add(file.Id);
            rangeStart=file.Id;
        }
        galleryColumn=-1;FocusGalleryFile(file);
    }
    private void FocusGalleryFile(MediaFile file){
        galleryCursor=file.Id;focusId="media-"+file.Id;Invalidate();
    }
    private void SelectAllFiles(){
        if(gallery.Results.Count==0)return;
        selectedFiles.Clear();
        foreach(var f in gallery.Results)selectedFiles.Add(f.Id);
        if(gallery.Index(galleryCursor)<0)galleryCursor=gallery.Results[0].Id;
        rangeStart=galleryCursor;Invalidate();
    }
    private void Deselect(){
        selectedFiles.Clear();galleryCursor=rangeStart=0;focusId=null;Invalidate();
    }
    private MediaFile[] Selection()=>gallery.Results.Where(f=>selectedFiles.Contains(f.Id)).ToArray();
    private bool GalleryKeys(Keys key){
        if(!GalleryScope||drawer)return false;
        if(key==Keys.F5||key==(Keys.Control|Keys.R)){ReloadGallery();return true;}
        if(key==Keys.Escape){
            if(search.Focused||GalleryQuery.Length!=0){ClearSearch();return true;}
            // Dismiss the visible status first, as on the other pages. Sampling
            // a color should never cost the user a multi-file selection.
            if(notice!=""&&!statusRect.IsEmpty)return false;
            if(selectedFiles.Count>0){Deselect();return true;}
            if(galleryReturn.HasValue){ReturnToResults();return true;}
            if(filter.Constrained){ResetFilters();return true;}
            if(filter.Bucket>=0){SetBucket(-1);return true;}
            return false;
        }
        if(search.Focused){
            if((key==Keys.Enter||key==Keys.Down)&&gallery.Results.Count>0){
                ActiveControl=null;Focus();
                SelectFile(gallery.Results[0],Keys.None);keyFocus=true;RevealGalleryIndex(0);
                if(key==Keys.Enter)View(gallery.Results[0]);
                return true;
            }
            return false;
        }
        if(key==(Keys.Control|Keys.A)){SelectAllFiles();return true;}
        if((key&Keys.Control)!=0){
            Keys code=key&Keys.KeyCode;
            if(code==Keys.Add||code==Keys.Oemplus||code==Keys.Subtract||code==Keys.OemMinus){
                ChangeView(galleryList,galleryZoom+(code==Keys.Add||code==Keys.Oemplus?1:-1));return true;
            }
        }
        if(focusId=="timeline"){
            if(key==Keys.Up||key==Keys.Down){
                int i=Math.Max(0,Math.Min(gallery.Days.Count-1,gallery.GroupAt(scroll)+(key==Keys.Up?-1:1)));
                if(i>=0&&i<gallery.Days.Count)ScrollTo(gallery.Days[i].Y);return true;
            }
        }
        if(gallery.Results.Count==0)return false;
        int index=gallery.Index(galleryCursor);
        if(focusId!=null&&focusId.StartsWith("media-",StringComparison.Ordinal)){
            var spot=spots.Find(t=>t.id==focusId);
            if(spot!=null&&spot.media!=null)index=gallery.Index(spot.media.Id);
        }else if(focusId!=null&&focusId!="search"&&keyFocus)return false;
        var mods=key&(Keys.Shift|Keys.Control);
        var k=key&~mods;
        if(k==Keys.Right||k==Keys.Left||k==Keys.Down||k==Keys.Up||k==Keys.Home||k==Keys.End||k==Keys.PageDown||k==Keys.PageUp){
            int to=index<0?gallery.IndexAt(scroll):index,column=-1;
            if(k==Keys.Home)to=0;
            else if(k==Keys.End)to=gallery.Results.Count-1;
            else if(k==Keys.Left||k==Keys.Right){if(index>=0)to+=k==Keys.Left?-1:1;}
            else if(index>=0||k==Keys.PageUp||k==Keys.PageDown){
                if(index>=0&&gallery.Results[index].Id==galleryCursor&&galleryColumnCount==gallery.Columns)
                    column=galleryColumn;
                int page=k==Keys.PageUp||k==Keys.PageDown?Math.Max(1,galleryArea.Height-38):0;
                to=gallery.MoveRow(to,k==Keys.Up||k==Keys.PageUp?-1:1,page,ref column);
            }
            to=Math.Max(0,Math.Min(to,gallery.Results.Count-1));
            if(mods==Keys.Control)FocusGalleryFile(gallery.Results[to]);
            else{
                if((mods&Keys.Shift)!=0&&rangeStart==0&&index>=0)rangeStart=gallery.Results[index].Id;
                SelectFile(gallery.Results[to],mods);
            }
            galleryColumn=column;galleryColumnCount=gallery.Columns;keyFocus=true;
            RevealGalleryIndex(to);return true;
        }
        if(index>=0&&key==Keys.Enter){View(gallery.Results[index]);return true;}
        if(index>=0&&(key==Keys.Space||key==(Keys.Control|Keys.Space))){
            int column=galleryCursor==gallery.Results[index].Id?galleryColumn:-1;
            SelectFile(gallery.Results[index],Keys.Control);galleryColumn=column;
            RevealGalleryIndex(index);return true;
        }
        bool contextMenu=key==Keys.Apps||key==(Keys.Shift|Keys.F10);
        if(index>=0&&selectedFiles.Count==0&&(key==Keys.F||key==Keys.F2||contextMenu))SelectFile(gallery.Results[index],Keys.None);
        if(selectedFiles.Count==0)return false;
        if(key==Keys.F){ToggleStars(Selection());return true;}
        if(key==(Keys.Control|Keys.C)||key==(Keys.Control|Keys.Shift|Keys.C)){CopyGallery(Selection(),(key&Keys.Shift)!=0);return true;}
        if(key==Keys.Delete){Trash(Selection());return true;}
        if(contextMenu){SelectionMenu("media-"+galleryCursor,Selection());return true;}
        if(selectedFiles.Count==1){
            var file=catalog.Find(selectedFiles.First());
            if(file==null)return false;
            if(key==Keys.F2){RenameFile(file);return true;}
            if(key==(Keys.Control|Keys.O)){OpenInWindows(file);return true;}
            if(key==(Keys.Control|Keys.T)&&file.Type==null){Edit(file,true);return true;}
            if(key==Keys.E&&file.Type==null){Edit(file);return true;}
            if(key==Keys.U&&file.Type==null){Edit(file,false,ImageTool.Measure);return true;}
            if(key==(Keys.Control|Keys.Shift|Keys.B)&&file.Type==null){Edit(file,false,ImageTool.Redact);return true;}
            if(key==(Keys.Control|Keys.Shift|Keys.Q)&&file.Type==null){Codes(file);return true;}
            if(key==Keys.P&&file.Type==null){Guard(()=>FloatPhoto(file));return true;}
            if(key==(Keys.Control|Keys.Enter)){Reveal(file);return true;}
        }
        return false;
    }
    private void RevealGalleryIndex(int index){
        int start=gallery.Top(index),available=sheet.Bottom-galleryArea.Top-(selectedFiles.Count==0?7:68);
        if(start<scroll)scroll=Math.Max(0,start-GalleryLayout.Heading);
        else if(start+gallery.Step>scroll+available)scroll=Math.Max(0,start+gallery.Step-available);
        Invalidate();
    }
 }
}
