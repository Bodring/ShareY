using System;
using System.Collections.Generic;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;

namespace ShareYPreview {
 // Pure catalogue projection. Filter, grouping and row offsets change only on
 // an input/layout change. Scrolling does two binary searches, then visits
 // the visible rows. It never constructs a control per file.
 internal struct GalleryFilter {
    internal int Bucket;  // -1 all, 0 favourite, 1..30 album
    internal int Type;
    internal string Source,Query;
    internal HashSet<long> Hits;
    internal DateTime Start,Until;
    internal bool Oldest,ByApp;
    internal static GalleryFilter All=>new GalleryFilter{Bucket=-1};
    internal bool DayOnly=>Start!=default&&Until-Start==TimeSpan.FromDays(1);
    internal bool YearOnly=>Start!=default&&Start.DayOfYear==1&&Until.DayOfYear==1&&Until.Year==Start.Year+1;
    internal bool Covers(DateTime start,DateTime until)=>Start==start&&Until==until;
    internal bool Constrained=>Hits!=null||Type!=0||Start!=default||Source!=null||!string.IsNullOrWhiteSpace(Query);
    internal bool Match(MediaFile f,GalleryProfile marks)=>Match(f,marks,new GalleryTerm(Query,null));
    internal bool Match(MediaFile f,GalleryProfile marks,GalleryTerm term){
        if(Bucket>=0&&(marks.Mask(f.Path)&(1<<Bucket))==0)return false;
        if(Source!=null&&!string.Equals(f.Root,Source,StringComparison.OrdinalIgnoreCase))return false;
        if(Start!=default&&(f.Modified<Start||f.Modified>=Until))return false;
        switch(Type){
            case 1:if(f.Type!=null)return false;break;
            case 2:if(f.Type!="mp4")return false;break;
            case 3:if(f.Type!="gif")return false;break;
            case 4:if(f.Mime!="image/png")return false;break;
            case 5:if(f.Mime!="image/jpeg")return false;break;
            case 6:if(f.Type==null)return false;break;
        }
        return Hits!=null?Hits.Contains(f.Id):term.Includes(f);
    }
 }

 // Prepare date and pixel terms just once per search. The file loop reads
 // only indexed metadata, including EXIF orientation, and never opens media.
 internal readonly struct GalleryTerm {
    private readonly string name,mime;
    private readonly int width,height;
    private readonly DateTime date;
    internal GalleryTerm(string query,CultureInfo locale){
        name=query?.Trim();mime=null;width=height=0;date=default;
        if(string.IsNullOrEmpty(name))return;
        switch(name.ToLowerInvariant()){
            case "jpg":case "jpeg":case ".jpg":case ".jpeg":mime="image/jpeg";return;
            case "png":case ".png":mime="image/png";return;
        }
        if(name.Length>24||!char.IsDigit(name[0]))return;
        int i=name.IndexOfAny(new[]{'×','x','X','х','Х'});
        if(i>0&&int.TryParse(name.Substring(0,i),out int w)&&w>0&&int.TryParse(name.Substring(i+1),out int h)&&h>0){
            width=w;height=h;
        }else if(name.Length>=8){
            string[] formats={"yyyy-MM-dd","dd.MM.yyyy","yyyyMMdd","d"};
            if(DateTime.TryParseExact(name,formats,locale??CultureInfo.InvariantCulture,DateTimeStyles.None,out var day))date=day;
        }
    }
    internal bool Includes(MediaFile f)=>string.IsNullOrEmpty(name)||mime!=null&&f.Mime==mime||
        date!=default&&f.Modified.Date==date||width!=0&&f.DisplayWidth==width&&f.DisplayHeight==height||
        GalleryLayout.MatchesName(f,name);
 }
 internal sealed class GalleryLayout {
    internal struct Group {
        internal DateTime Date;
        internal string App;
        internal int Start,Count,Shots,Y;
        internal int Records=>Count-Shots;
    }
    internal readonly List<Group> Days=new List<Group>();
    internal List<MediaFile> Results=new List<MediaFile>();
    internal int Columns,Gap,Step,LabelHeight,Height,Width,ContentHeight;
    internal const int Heading=46;
    private int lastWidth,lastZoom,lastMinimum;
    private static readonly int[] GridOffsets={-68,0,54,114};
    private static readonly int[] ListHeights={38,50,66,86};
    internal static int ListStep(int zoom,int minimum)=>Math.Max(ListHeights[zoom]+16,minimum);
    internal bool List {get;private set;}
    private List<MediaFile> source;
    private GalleryFilter filter;
    private GalleryProfile marks;
    private CultureInfo culture;
    internal static bool MatchesName(MediaFile f,string term){
        int start=f.Path.LastIndexOf('\\')+1;
        return f.Path.IndexOf(term,start,StringComparison.CurrentCultureIgnoreCase)>=0;
    }
    internal void Reset(){source=null;Results=new List<MediaFile>();Days.Clear();marks=null;lastWidth=0;}
    internal void Rebuild(List<MediaFile> files,GalleryFilter next,GalleryProfile profile,CultureInfo locale=null){
        if(source==files&&culture==locale&&filter.Bucket==next.Bucket&&filter.Type==next.Type&&filter.Source==next.Source&&
           filter.Start==next.Start&&filter.Until==next.Until&&filter.Oldest==next.Oldest&&filter.ByApp==next.ByApp&&filter.Query==next.Query&&filter.Hits==next.Hits&&
           (next.Bucket==-1||marks==profile))return;
        source=files;filter=next;culture=locale;marks=profile;lastWidth=0;
        Days.Clear();
        var term=new GalleryTerm(filter.Query,locale);
        if(filter.ByApp){Results=GalleryApplications.Reorder(files,Days,filter,profile,term);return;}
        if(!filter.Constrained&&filter.Bucket<0&&!filter.Oldest)Results=files;
        else{
            var result=new List<MediaFile>();
            foreach(var f in files)if(filter.Match(f,profile,term))result.Add(f);
            if(filter.Oldest)result.Reverse();
            Results=result;
        }
        for(int i=0;i<Results.Count;){
            var day=new Group{Date=Results[i].Modified.Date,Start=i};
            do{
                if(Results[i].Type==null)day.Shots++;
                i++;day.Count++;
            }while(i<Results.Count&&Results[i].Modified.Date==day.Date);
            Days.Add(day);
        }
    }
    internal void Layout(int width,int zoom,bool list,int minimum=0){
        if(lastWidth==width&&lastZoom==zoom&&List==list&&lastMinimum==minimum)return;
        lastWidth=width;lastZoom=zoom;List=list;lastMinimum=minimum;
        Gap=width>=710?16:12;
        int target=(width>=710?174:148)+GridOffsets[zoom];
        Columns=list?1:Math.Max(1,Math.Min(14,(width+Gap)/(target+Gap)));
        Width=list?width:(width+Gap)/Columns-Gap;
        Height=list?ListHeights[zoom]:Math.Max(40,(int)Math.Round(Width*.60));
        LabelHeight=list?0:Width>=170?34:29;
        Step=list?ListStep(zoom,minimum):Height+LabelHeight+(width>=610?14:11);
        int y=0;
        for(int i=0;i<Days.Count;i++){
            var day=Days[i];day.Y=y;Days[i]=day;
            y+=Heading+((day.Count+Columns-1)/Columns)*Step+5;
        }
        ContentHeight=y+10;
    }
    internal int GroupAt(int y){
        int lo=0,hi=Days.Count-1;
        while(lo<hi){
            int mid=(lo+hi+1)/2;
            if(Days[mid].Y>y)hi=mid-1;else lo=mid;
        }
        return lo;
    }
    internal int IndexAt(int y,int column=0){
        if(Days.Count==0)return -1;
        var day=Days[GroupAt(y)];
        int row=Math.Max(0,y-day.Y-Heading)/Math.Max(1,Step);
        return day.Start+Math.Min(day.Count-1,row*Columns+Math.Min(Columns-1,Math.Max(0,column)));
    }
    private int GroupForIndex(int index){
        int lo=0,hi=Days.Count-1;
        while(lo<hi){
            int mid=(lo+hi+1)/2;
            if(Days[mid].Start>index)hi=mid-1;else lo=mid;
        }
        return lo;
    }
    internal int Top(int index){
        if(index<0||index>=Results.Count||Columns<1)return 0;
        var day=Days[GroupForIndex(index)];
        return day.Y+Heading+((index-day.Start)/Columns)*Step;
    }
    // Every group starts a new row. A short final row temporarily clamps
    // the preferred column, so the next full row can return to it.
    internal int MoveRow(int index,int direction,int pagePixels,ref int column){
        if(index<0||index>=Results.Count||Columns<1||Days.Count==0)return -1;
        if(direction!=-1&&direction!=1)return index;
        int group=GroupForIndex(index),offset=index-Days[group].Start;
        if(column<0||column>=Columns)column=offset%Columns;
        int row=offset/Columns,origin=Days[group].Y+row*Step,target=index;
        do{
            row+=direction;
            if(row<0){
                if(group==0)break;
                row=(Days[--group].Count-1)/Columns;
            }else if(row*Columns>=Days[group].Count){
                if(++group>=Days.Count)break;
                row=0;
            }
            var next=Days[group];
            // Count the actual gap between rows, including intervening
            // headings. Even a viewport shorter than one row must advance.
            if(target!=index&&Math.Abs(next.Y+row*Step-origin)>pagePixels)break;
            target=next.Start+Math.Min(next.Count-1,row*Columns+column);
        }while(pagePixels>0);
        return target;
    }
    internal int Index(long id)=>id==0?-1:Results.FindIndex(f=>f.Id==id);
 }
}
