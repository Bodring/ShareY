using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Collections.Generic;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private GalleryLayout gallery=new GalleryLayout();
    private GalleryFilter filter=GalleryFilter.All;
    private readonly HashSet<long> selectedFiles=new HashSet<long>();
    private long galleryCursor,rangeStart,preserveId,resumeFile;
    private int resumeOffset;
    private void StoreGalleryPosition(){
        if(!GalleryScope||gallery.Results.Count==0||briefList)return;
        storedScroll=scroll;
        resumeFile=0;
        if(scroll>0){
            int at=gallery.IndexAt(scroll+4);
            if(at>=0&&at<gallery.Results.Count){
                resumeFile=gallery.Results[at].Id;
                resumeOffset=gallery.Top(at)-scroll;
            }
        }
    }
    private int galleryZoom=1,preserveOffset,storedScroll,scrollBeforeFilter;
    private bool galleryList,zoomDragging;
    private Rectangle galleryArea,zoomRect;
    private int timelineY=-1;
    private int galleryReturnScroll;
    private GalleryFilter? galleryReturn;
    private bool globalSearch,settingSearch;
    private bool GalleryScope=>page=="gallery"&&!globalSearch;
    private string GalleryQuery=>filter.Query??"";
    private CultureInfo Locale=>CultureInfo.GetCultureInfo(language==1?"en-US":language==2?"de-DE":language==3?"es-ES":language==4?"fr-FR":language==5?"zh-CN":"ru-RU");
    private string GalleryCount(int n)=>n.ToString("#,0",Locale);
    private string DayTitle(DateTime date){
        if(date==DateTime.Today)return T("Сегодня");
        if(date==DateTime.Today.AddDays(-1))return T("Вчера");
        return date.ToString("D",Locale).Replace(date.ToString("dddd",Locale)+", ","");
    }
    private string GroupTitle(GalleryLayout.Group group)=>group.App==null?DayTitle(group.Date):group.App.Length>0?group.App:T("Без приложения");
    private string DayCount(GalleryLayout.Group group){
        string N(int value,string one,string few,string many){
            bool single=language==0?value%10==1&&value%100!=11:value==1;
            bool small=language==0&&value%10>=2&&value%10<=4&&(value%100<12||value%100>14);
            return GalleryCount(value)+" "+T(single?one:small?few:many);
        }
        string a=group.Shots==0?"":N(group.Shots,"снимок","снимка","снимков");
        string b=group.Records==0?"":N(group.Records,"запись","записи","записей");
        return a+(a!=""&&b!=""?" · ":"")+b;
    }
    private string MonthName(DateTime date){
        string name=date.ToString("Y",Locale).TrimEnd(' ','.','г');
        return name.Length>0?char.ToUpper(name[0],Locale)+name.Substring(1):"";
    }
    private static readonly string[] kindLabels={"Все типы","Снимки","MP4","GIF","PNG","JPEG","Записи"};
    private void GalleryHeader(int x,int w,out int bodyTop){
        bool wrap=w<635;
        int y=sheet.Top+(wide?25:thin?12:17),right=x+w;
        Heading(x,y,w-190,"Галерея");
        if(slim){
            int left=x+Measure(T("Галерея"),wide?27:24,true)+11;
            string count=GalleryCount(gallery.Results.Count);
            int width=Math.Min(right-left-185,Measure(count,13)+18);
            if(width>25){
                var box=R(left,y+5,width,23);
                Box(box,6,c.button);Label(count,box,13,c.sub,false,1);
            }
        }
        var mode=R(right-84,y,84,36);
        SegmentGroup(mode,c.SegmentTrack);
        for(int i=0;i<2;i++){
            bool list=i!=0;
            var r=SegmentRect(mode,i,2);
            var chosen=galleryList==list;
            Button(list?"gallery-list":"gallery-grid",r,T(list?"Список":"Сетка"),()=>ChangeView(list,galleryZoom),
                chosen?(c.LightPaper?c.SegmentChoice:c.line):(Color?)null,chosen&&c.LightPaper?c.line:(Color?)null,track:mode);
            int a=r.X+12,b=r.Y+7;
            var ink=galleryList==list?c.ink:c.sub;
            if(!list)for(int k=0;k<4;k++)Box(R(a+8*(k%2),b+8*(k/2),6,6),1,ink);
            else for(int k=0;k<3;k++){
                Fill(R(a,b+1+5*k,2,2),ink);Line(a+5,b+2+5*k,a+13,b+2+5*k,ink,1.25f);
            }
        }
        zoomRect=R(right-176,y+4,80,28);
        Register("gallery-zoom",zoomRect,T("Размер миниатюр")+" · "+(galleryZoom+1)+"/4",()=>ChangeView(galleryList,(galleryZoom+1)%4));
        int mid=y+18,knob=zoomRect.X+6+(int)Math.Round(68*galleryZoom/3.0);
        Box(R(zoomRect.X+5,mid-2,70,4),2,c.rangeTrack);
        Box(R(zoomRect.X+5,mid-2,knob-zoomRect.X-4,4),2,c.rangeAccent);
        Box(R(knob-7,mid-7,15,15),8,c.paper,c.rangeAccent);
        Box(R(knob-4,mid-4,9,9),5,c.rangeAccent);
        int tabs=y+(wide?51:thin?41:48),line=tabs+(thin?39:48);
        Line(x,line,right,line,c.line);
        int leftTab=x;
        // Share the full tab line for text so fractional DPI rounds both
        // baselines identically. Keep each filter's 36-unit hit area.
        int filterTop=wrap?line+4:tabs,filterHeight=wrap?36:line-tabs;
        int filterMid=filterTop+filterHeight/2,filtersAt=filterMid-18;
        int rightTabs=wrap?right:right-301;
        for(int i=0;i<3;i++){
            int tab=i;
            string label=T(i==0?"Все файлы":i==1?"Избранное":"Подборки");
            bool active=i==0?filter.Bucket<0:i==1?filter.Bucket==0:filter.Bucket>0;
            int size=thin?13:14;
            int gap=wide?18:15;
            int width=Math.Min(Measure(label,size,active)+3,Math.Max(32,(rightTabs-leftTab-gap*(2-i))/(3-i)));
            var r=R(leftTab,tabs,width,line-tabs);
            string id="tab-"+i;
            Register(id,r,label,()=>{if(tab==2)AlbumMenu(id);else SetBucket(tab-1);});
            bool drop=dropBucket==id;
            if(drop)Box(Rectangle.Inflate(R(r.X,r.Y+5,r.Width,r.Height-10),5,0),8,c.active,c.accent);
            Label(label,r,size,drop?c.accentText:active?c.ink:hoverId==id?c.accentText:c.sub,active,rowSize:size);
            if(active)Fill(R(leftTab,line-1,width,2),c.accent);
            leftTab+=width+gap;
        }
        var more=R(right-29,filtersAt,29,36);
        Button("gallery-more",more,T("Ещё"),MoreGallery);
        for(int i=-1;i<=1;i++)Dot(more.X+13+i*7,filterMid-2,4,c.sub);
        var order=R(right-59,filtersAt,29,36);
        Button("gallery-order",order,T(filter.Oldest?"Сначала старые":"Сначала новые")+" · "+T(filter.ByApp?"По приложению из имени файла":"По датам"),GalleryOrderMenu,filter.ByApp?c.active:(Color?)null);
        int ox=order.Left+7,oy=filterMid-4;
        for(int i=0;i<3;i++)Line(ox,oy+i*4,ox+(filter.Oldest?3+2*i:7-2*i),oy+i*4,c.sub,1.3f);
        Line(ox+11,oy-2,ox+11,oy+10,c.sub,1.4f);Arrow(ox+11,filter.Oldest?oy:oy+8,filter.Oldest);
        void Drop(string id,int a,int width,string name,Action action,bool on){
            var r=R(a,filtersAt,width,36);
            Button(id,r,name,action);
            int size=thin?13:14;
            string visible=name;
            if(id=="gallery-month"&&(!filter.ByApp||filter.Start!=default)&&Measure(name,size)>width-20){
                var day=filter.Start!=default?filter.Start:gallery.Days.Count==0?DateTime.Today:gallery.Days[gallery.GroupAt(scroll)].Date;
                visible=day.ToString(filter.DayOnly?"d":filter.YearOnly?"yyyy":"MMM yyyy",Locale);
            }
            Label(visible,R(a+1,filterTop,width-20,filterHeight),size,on?c.accentText:c.ink,false,id=="gallery-month"&&wrap?0:2,rowSize:size);
            Arrow(r.Right-8,filterMid);
        }
        int typeWidth=90;
        foreach(var kind in kindLabels)typeWidth=Math.Max(typeWidth,Measure(T(kind),thin?13:14)+22);
        typeWidth=Math.Min(128,typeWidth);
#if PREVIEW_TEST
        if(languageReview!=null){
            var titles=kindLabels.Select(T).ToArray();
            if(titles.Distinct().Count()!=titles.Length||titles.Any(s=>Measure(s,thin?13:14)>typeWidth-20))
                languageReview.Add("gallery file types "+language+" "+typeWidth);
        }
#endif
        Drop("gallery-type",right-63-typeWidth,typeWidth,T(kindLabels[filter.Type]),()=>MenuAt("gallery-type",
            kindLabels.Select((name,k)=>(T(name),(Action)(()=>SetFilter(f=>{f.Type=k;return f;})),filter.Type==k))),filter.Type!=0);
        var date=filter.Start!=default?filter.Start:gallery.Days.Count==0?DateTime.Today:gallery.Days[gallery.GroupAt(scroll)].Date;
        var month=filter.Start==default&&filter.ByApp?T("Все даты"):filter.DayOnly?DayTitle(date):filter.YearOnly?date.ToString("yyyy",Locale):MonthName(date);
        Drop("gallery-month",wrap?x:right-300,wrap?Math.Min(w-75-typeWidth,Measure(month,thin?13:14)+26):225-typeWidth,month,MonthMenu,filter.Start!=default);
        bodyTop=(wrap?line+35:line)+7;
        if(filter.Bucket>0||filter.Constrained||galleryReturn.HasValue){
            int row=bodyTop+2;
            if(galleryReturn.HasValue){
                Command("gallery-back",R(x,row,Math.Min(w,214),34),"back","Назад к результатам",ReturnToResults);
            }else{
                string caption=filter.Bucket>0&&library.Albums.TryGetValue(filter.Bucket,out var album)?album:
                    filter.Source!=null?Path.GetFileName(filter.Source):T("Результаты");
                bool lookup=GalleryQuery.Trim().Length>0&&filter.Bucket<1&&w>=448;
                int controls=filter.Bucket>0?168:lookup?Math.Min(230,w/2):0;
                int reset=filter.Constrained?113:0;
                Label(caption+"  ·  "+GalleryCount(gallery.Results.Count),R(x,row,w-reset-controls-8,34),15,c.ink,true);
                if(reset>0)Command("gallery-reset",R(right-reset,row,reset,34),null,"Сбросить",ResetFilters,rowSize:controls>0?14:0);
                if(lookup)Command("gallery-ocr",R(right-reset-controls,row,controls-8,34),"copy-text","Искать внутри снимков",SearchInside,primary:filter.Hits!=null,size:13,rowSize:reset>0?14:0);
                else if(controls>0)Command("album-edit",R(right-reset-controls,row,159,34),null,"Подборка",EditAlbumMenu,dropdown:true,rowSize:reset>0?14:0);
            }
            bodyTop+=43;
        }
        if(catalog.Limited||catalog.Offline.Length>0||library.Damaged){
            string warning=T(library.Damaged?"Избранное и подборки недоступны.":catalog.Limited?"Показаны последние 50 000 файлов. Поиск ограничен.":"Папка недоступна или прочитана не полностью.");
            int button=Math.Max(105,Measure(T("Обновить"),14,false,"action")+26);
            int room=Math.Max(w-button-ui.Gap,1),lines=ExplanationHeight(warning,room);
            int row=Math.Max(FieldHeight,lines);
            if(lines<=FieldHeight)Label(warning,R(x,bodyTop,room,row),13,c.sub);
            else ExplanationText(warning,x,bodyTop,room);
            Command("gallery-retry",R(right-button,bodyTop+(row-FieldHeight)/2,button,FieldHeight),null,"Обновить",ReloadGallery);
            bodyTop+=row+ui.Gap;
        }
    }
    private int Gallery(int x,int top,int w){
        gallery.Rebuild(files,filter,library,Locale);
        gallery.Layout(w,galleryZoom,galleryList,galleryList?MinimumListStep:0);
        if(resumeFile!=0&&!briefList&&files.Count!=0){
            preserveId=resumeFile;preserveOffset=resumeOffset;resumeFile=0;
        }
        if(preserveId!=0){
            int pos=gallery.Index(preserveId);
            if(pos>=0)scroll=Math.Max(0,gallery.Top(pos)-preserveOffset);
            preserveId=0;
        }
        GalleryHeader(x,w,out int y);
        int actions=selectedFiles.Count>0?61:0;
        galleryArea=R(x,y,w,sheet.Bottom-y-actions-7);
        if(gallery.Results.Count==0){
            galleryLabels.Clear();nextLabels.Clear();
            int mid=y+Math.Min(72,Math.Max(5,galleryArea.Height/4));
            string empty=!historyEnabled?"История выключена.":refreshActive?"Чтение папки…":filter.Constrained?"Ничего не найдено":
                filter.Bucket==0?"В избранном пока ничего нет.":filter.Bucket>0?"Подборка пуста.":catalog.Offline.Length>0?"Проверьте доступ к папке.":"Здесь появится первый снимок.";
            Label(T(empty),R(x,mid,w,32),15,c.sub,false,1);
            if((!filter.Constrained||!historyEnabled)&&filter.Bucket<0)Command("openFolder",R(x+(w-200)/2,mid+42,200,39),"open-folder","Папка снимков",()=>Run(104));
            return top;
        }
        var save=canvas.Save();
        canvas.SetClip(D(galleryArea),CombineMode.Intersect);
        nextLabels.Clear();
        var columns=galleryList?ListColumns(w):default;
        for(int i=gallery.GroupAt(scroll);i<gallery.Days.Count;i++){
            var day=gallery.Days[i];
            int gy=y+day.Y-scroll;
            if(gy>=galleryArea.Bottom)break;
            if(gy+GalleryLayout.Heading>y){
                string date=GroupTitle(day);
                int width=Math.Min(w-95,Measure(date,15,true)+6);
                Label(date,R(x,gy+4,width,33),15,c.ink,true);
                Label(DayCount(day),R(x+width+4,gy+6,w-width-4,32),13,c.sub);
            }
            gy+=GalleryLayout.Heading;
            int first=Math.Max(0,(y-gy)/gallery.Step);
            for(int j=first;j*gallery.Columns<day.Count&&gy+j*gallery.Step<galleryArea.Bottom;j++){
                int ty=gy+j*gallery.Step;
                for(int k=0;k<gallery.Columns&&j*gallery.Columns+k<day.Count;k++){
                    int n=day.Start+j*gallery.Columns+k;
                    int left=x+k*(w+gallery.Gap)/gallery.Columns;
                    GalleryItem(gallery.Results[n],left,ty,columns);
                }
            }
        }
        canvas.Restore(save);
        var previous=galleryLabels;galleryLabels=nextLabels;nextLabels=previous;
        nextLabels.Clear();
        if(actions>0)SelectionBar(x,w);
        return sheet.Bottom-scroll+Math.Max(0,gallery.ContentHeight-galleryArea.Height);
    }
    private string ShortName(string title,int allowed,int size,bool strong){
        if(Measure(title,size,strong)<=allowed)return title;
        string ext=Path.GetExtension(title),suffix="…"+ext;
        if(Measure(suffix,size,strong)>allowed)return Measure("…",size,strong)<=allowed?"…":"";
        // Cut on text element boundaries, including combining marks and UTF-16 pairs.
        int[] starts=StringInfo.ParseCombiningCharacters(title);
        int left=0,right=Array.BinarySearch(starts,title.Length-ext.Length);
        if(right<0)right=Math.Max(0,~right-1);
        while(left<right){
            int mid=(left+right+1)/2;
            if(Measure(title.Substring(0,starts[mid])+suffix,size,strong)>allowed)right=mid-1;else left=mid;
        }
        return title.Substring(0,starts[left])+suffix;
    }
    // Keep labels for one viewport only. Bitmap eviction during a page switch
    // no longer discards the text, and a rescanned file has a fresh identity.
    private Dictionary<MediaFile,GalleryCaption> galleryLabels=new Dictionary<MediaFile,GalleryCaption>();
    private Dictionary<MediaFile,GalleryCaption> nextLabels=new Dictionary<MediaFile,GalleryCaption>();
    private static string GalleryDay(DateTime date,CultureInfo locale){
        string pattern=locale.DateTimeFormat.ShortDatePattern;
        return date.ToString(pattern.IndexOf('M')<pattern.IndexOf('d')?"MM/dd":"dd/MM",locale);
    }
    private sealed class GalleryCaption {
        internal readonly string id,star,menu,title,time,media;
        internal readonly Action view,toggle,more;
        internal readonly int locale;
        internal int shortWidth,shortSize;
        internal string name,date,day,stamp,dimensions,detail,button;
        internal GalleryCaption(Shell owner,MediaFile file){
            id="media-"+file.Id;star=id+"-star";menu=id+"-menu";
            title=Path.GetFileName(file.Path);
            time=file.Modified.ToString("HH:mm",CultureInfo.InvariantCulture);
            locale=owner.language;
            media=file.Type==null?Path.GetExtension(title).TrimStart('.').ToUpperInvariant():Duration(file);
            view=()=>owner.View(file);
            toggle=()=>owner.Mark(new[]{file},0,(owner.library.Mask(file.Path)&1)==0);
            more=()=>owner.ShowFileMenu(file,menu);
        }
        internal string Fit(Shell owner,int width,int size,bool bold){
            int face=bold?-size:size;
            if(name==null||shortWidth!=width||shortSize!=face){
                name=owner.ShortName(title,width,size,bold);shortWidth=width;shortSize=face;
            }
            return name;
        }
        internal void Details(Shell owner,MediaFile f){
            if(date!=null)return;
            date=f.Modified.ToString("d",owner.Locale);stamp=date+"   "+time;
            dimensions=f.DisplayWidth+" × "+f.DisplayHeight;
            detail=dimensions+"   ·   "+owner.SizeLabel(f.Length);
            button=owner.T("Ещё")+" · "+title;
        }
    }
    private int MinimumListStep=>PairHeight(0,14,12)+2;
    private (int left,int name,int kind,int date,bool stacked) ListColumns(int width){
        // Work back from the two action buttons. Never borrow space from a
        // neighbouring column, even while the window is being resized.
        int date=Measure(new DateTime(2088,12,28).ToString("d",Locale),13)+7;
        int time=Measure("88:88",13)+5,stamp=date+time+12;
        int compact=Math.Max(102,Measure("88888 × 88888",12)+6);
        int maxPreview=Math.Max(38,width-91-14-21-Math.Max(date,time)-compact);
        int left=21+Math.Min(maxPreview,(gallery.Height*82+25)/50);
        int room=width-left-91-14;
        int title=Math.Max(172,Measure("8888 × 8888   ·   888,8 "+T("МБ"),12)+6);
        bool stacked=room-stamp<title;
        if(stacked)stamp=Math.Max(date,time);
        int kind=Measure("GIF 88:88:88",13)+10;
        if(room-stamp-title<kind+14)kind=0;
        return (left,room-stamp-(kind==0?0:kind+14),kind,stamp,stacked);
    }
    private void GalleryItem(MediaFile f,int x,int y,(int left,int name,int kind,int date,bool stacked) columns){
        bool list=galleryList,selected=selectedFiles.Contains(f.Id);
        int width=gallery.Width;
        var tile=R(x,y,width,list?gallery.Step-2:gallery.Height+gallery.LabelHeight);
        if(!galleryArea.IntersectsWith(tile))return;
        if(!galleryLabels.TryGetValue(f,out var caption)||caption.locale!=language)caption=new GalleryCaption(this,f);
        nextLabels[f]=caption;
        bool hot=hoverId==caption.id||hoverId==caption.star||hoverId==caption.menu||focusId==caption.id&&keyFocus;
        int axis=y+tile.Height/2;
        var r=list?R(x+6,axis-gallery.Height/2,columns.left-21,gallery.Height):R(x,y,width,gallery.Height);
        Register(caption.id,Rectangle.Intersect(tile,galleryArea),caption.title,caption.view);
        spots[spots.Count-1].media=f;
        if(list&&hot)Box(tile,8,c.card);
        Picture(f,r);

        if(selected||hot)OutlineInside(D(r),CurvePixels(r,9),1,c.accent);
        if(selected){
            OutlineInside(D(r),CurvePixels(r,9),2,c.accent);
            var tick=R(r.X+7,r.Y+7,20,20);
            Box(tick,5,c.accent);Line(tick.X+5,tick.Y+10,tick.X+9,tick.Y+14,c.onAccent,2);
            Line(tick.X+9,tick.Y+14,tick.X+16,tick.Y+6,c.onAccent,2);
        }
        bool favorite=(library.Mask(f.Path)&1)!=0;
        if(hot||favorite||list){
            var star=list?R(tile.Right-79,axis-17,34,34):R(r.Right-33,r.Y+6,27,27);
            if(galleryArea.Contains(star)){
                Button(caption.star,star,T(favorite?"Убрать из избранного":"В избранное"),caption.toggle,list?(Color?)null:Color.FromArgb(192,15,17,28));
                DrawStar(star,favorite,list?c.sub:Color.White);
            }
        }
        if(list){
            caption.Details(this,f);
            var name=R(x+columns.left,y,columns.name,tile.Height);
            var date=R(tile.Right-91-columns.date,y,columns.date,tile.Height);
            string details=Measure(caption.detail,12)<=name.Width?caption.detail:caption.dimensions;
            TextPair(name,caption.Fit(this,name.Width,14,true),details,14,12);
            if(columns.kind>0)Label(caption.media,R(name.Right+14,y,columns.kind,tile.Height),13,c.sub);
            if(columns.stacked||Measure(caption.stamp,13)>date.Width)
                TextPair(date,caption.date,caption.time,13,12,false,c.sub,c.sub,2);
            else Label(caption.stamp,date,13,c.sub,false,2);
            var menu=R(tile.Right-40,axis-17,35,34);
            if(galleryArea.Contains(menu)){
                Button(caption.menu,menu,caption.button,caption.more);
                Label("•••",menu,12,c.sub,false,1);
            }
            return;
        }
        if(f.Type!=null){
            string duration=caption.media;int dw=Math.Min(r.Width-8,Measure(duration,11,true)+15);
            var chip=R(r.Right-dw-7,r.Bottom-31,dw,24);
            Box(chip,6,Color.FromArgb(200,12,16,30));Label(duration,chip,11,Color.White,true,1);
        }
        if(filter.ByApp&&caption.day==null)caption.day=GalleryDay(f.Modified,Locale);
        string stamp=filter.ByApp?caption.day:caption.time;
        bool time=width>=170;int space=time?Math.Max(45,Measure(stamp,13)+7):0,size=width>=180?14:13;
        int nameWidth=width-6-space;
        Label(caption.Fit(this,nameWidth,size,false),R(x+3,r.Bottom,nameWidth,gallery.LabelHeight),size,c.ink);
        if(time)Label(stamp,R(r.Right-3-space+5,r.Bottom,space-5,gallery.LabelHeight),13,c.sub,false,2);
    }
    private static string Duration(MediaFile f)=>f.Duration.Ticks<=0?(f.Type=="gif"?"GIF":"▶ MP4"):(f.Type=="gif"?"GIF ":"▶ ")+
        (f.Duration.Ticks>=TimeSpan.TicksPerHour?(f.Duration.Ticks/TimeSpan.TicksPerHour)+":":"")+f.Duration.ToString(@"mm\:ss");
    private string SizeLabel(long bytes)=>bytes<1048576?Math.Max(1,(bytes+1023)/1024)+" "+T("КБ"):
        bytes<1073741824?(bytes/1048576d).ToString("0.0",Locale)+" "+T("МБ"):
        (bytes/1073741824d).ToString("0.0",Locale)+" "+T("ГБ");
    private void DrawStar(Rectangle rect,bool filled,Color normal){
        var pts=new PointF[10];
        for(int j=0;j<pts.Length;j++){
            double a=(j*.2-.5)*Math.PI,d=(j%2==0?8:3.75)*scale;
            pts[j]=new PointF((float)(Px(rect.X+rect.Width/2d)+d*Math.Cos(a)),(float)(Px(rect.Y+rect.Height/2d)+d*Math.Sin(a)));
        }
        if(filled)using(var b=new SolidBrush(RGB(0xffca50)))canvas.FillPolygon(b,pts);
        using(var pen=new Pen(filled?RGB(0xffca50):normal,(float)(1.3*scale)){LineJoin=LineJoin.Round})canvas.DrawPolygon(pen,pts);
    }
 }
}
