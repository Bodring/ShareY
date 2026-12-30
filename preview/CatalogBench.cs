// Isolated directory, synthetic images. Only compiled by test-catalog.ps1.
using System;
using System.IO;
using System.Linq;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.Collections.Generic;
namespace ShareYPreview {
 static class Program {
    internal static string Home=AppDomain.CurrentDomain.BaseDirectory;
    internal static string Profile=Home.TrimEnd('\\');
    internal static bool Quiet=>true;
    internal static void Log(Exception error){throw new InvalidDataException("Gallery fixture",error);}
    static byte[] Image(ImageFormat fmt){
        using(var bitmap=new Bitmap(37,23))
        using(var dst=new MemoryStream()){
            using(var g=Graphics.FromImage(bitmap))g.Clear(Color.SteelBlue);
            bitmap.Save(dst,fmt);return dst.ToArray();
        }
    }
    static void Run(string label,Catalog library,string root,int total,int iterations,Action before,bool recent=false){
        var wall=new Stopwatch();
        for(int i=-1;i<iterations;i++){
            before();
            GC.Collect();GC.WaitForPendingFinalizers();GC.Collect();
            var bytes=GC.GetAllocatedBytesForCurrentThread();
            wall.Restart();
            var all=library.Scan(root,library.Revision,out bool changed,null,recent?Array.Empty<string>():null);
            wall.Stop();
            bytes=GC.GetAllocatedBytesForCurrentThread()-bytes;
            if(all==null||all.Count!=total||all.Any(f=>f.Width!=37||f.Height!=23||f.Id<=0)||
               all.Select(f=>f.Id).Distinct().Count()!=total||!all.First().SameFile()||!all.Last().SameFile()||
               library.RecentOnly!=recent||library.Limited||library.Offline.Length!=0)
               throw new Exception("Bad results "+label+" "+all?.Count);
            if(i>=0)Console.WriteLine("{0} {1} files={2} bytes={3} ms={4} changed={5}",label,i,total,bytes,wall.ElapsedMilliseconds,changed);
        }
    }
    // Keep the tail outside the bounded probe. Its names include both ASCII
    // and non-ASCII case differences and share one timestamp, so ordinal path
    // order is the only tie-breaker. A stale journal row must not add a file.
    static void CheckJournal(Catalog c,string root,List<string> owned,int n){
        var tail=owned.Skip(n-16).Take(16).OrderBy(p=>p,StringComparer.Ordinal).ToArray();
        var stamp=new DateTime(2019,12,31,12,0,0,DateTimeKind.Utc);
        foreach(string path in tail)File.SetLastWriteTimeUtc(path,stamp);
        var selected=tail.Where((path,i)=>i%2==0).ToArray();
        var journal=selected.Select(path=>path.ToUpperInvariant())
            .Concat(new[]{owned[0],Path.Combine(root,"missing.png")}).ToArray();
        c.ChangeFolder(root);
        var recent=c.Scan(root,c.Revision,out _,null,journal);
        if(!c.RecentOnly||recent==null||!recent.Select(f=>f.Path).SequenceEqual(
            owned.Take(Catalog.RecentLimit).Concat(selected),StringComparer.Ordinal))
            throw new Exception("Recent journal selection or order");
        var expected=owned.Take(n-16).Concat(tail).ToArray();
        for(int pass=0;pass<2;pass++){
            var all=c.Scan(root,c.Revision,out _,null);
            if(c.RecentOnly||all==null||!all.Select(f=>f.Path).SequenceEqual(expected,StringComparer.Ordinal)||
                all.Any(f=>c.Find(f.Path)!=f||c.Find(f.Id)!=f))
                throw new Exception("Tied paths lost or reordered");
        }
    }
    static void CheckExpansion(Catalog c,string root){
        foreach(bool cold in new[]{true,false}){
            c.ChangeFolder(root,null,cold);
            var recent=c.Scan(root,c.Revision,out _,null,Array.Empty<string>());
            int partial=0;
            var full=c.Scan(root,c.Revision,out _,_=>partial++);
            if(c.RecentOnly||partial!=0||!full.Take(Catalog.RecentLimit).SequenceEqual(recent)||
               recent.Any(f=>c.Find(f.Id)!=f||c.Find(f.Path)!=f))
                throw new Exception("Repeated unchanged gallery page");
        }
        c.ChangeFolder(root,null,true);
        var before=c.Scan(root,c.Revision,out _,null,Array.Empty<string>());
        c.Touch(before[0].Path);
        int batches=0;
        var next=c.Scan(root,c.Revision,out _,_=>batches++);
        if(batches!=1||before[0]==next[0]||c.Find(next[0].Id)!=next[0])
            throw new Exception("Dirty probe row reused");
    }
    static void CheckReopen(Catalog c,string root,int n){
        if(n>4096)return;
        var retained=c.Scan(root,c.Revision,out _,null);
        c.Suspend();
        var same=c.Scan(root,c.Revision,out bool changed,null,visible:retained);
        if(changed||same!=retained||same.Count!=n)throw new Exception("Retained gallery not reused");
        var path=same[n/2].Path;
        c.Touch(path);
        var dirty=c.Scan(root,c.Revision,out changed,null,visible:same);
        if(!changed||dirty==same||dirty[n/2]==same[n/2])throw new Exception("Touched entry reused");
        File.SetLastWriteTimeUtc(path,new DateTime(2022,1,1,0,0,0,DateTimeKind.Utc));
        var moved=c.Scan(root,c.Revision,out changed,null,visible:dirty);
        if(!changed||moved[0].Path!=path||moved.Count!=n)throw new Exception("Changed ordering lost");
        var attrs=File.GetAttributes(path);
        try{
            File.SetAttributes(path,attrs|FileAttributes.Hidden);
            var smaller=c.Scan(root,c.Revision,out changed,null,visible:moved);
            if(!changed||smaller.Count!=n-1||c.Find(path)!=null)throw new Exception("Removed row retained");
            File.SetAttributes(path,attrs);
            var again=c.Scan(root,c.Revision,out changed,null,visible:smaller);
            if(!changed||again.Count!=n||again[0].Path!=path)throw new Exception("New row lost");
        }finally{File.SetAttributes(path,attrs);}
    }
    static void CheckColdReads(Catalog c,string root,string index,int n){
        // A forced refresh gives a serial reference over the same file IDs.
        c.ChangeFolder(root,null,true);
        c.Touch();
        var reference=c.Scan(root,c.Revision,out _,null);
        var bytes=File.ReadAllBytes(index);
        int blocks=0,pages=0;
        try{
            c.ChangeFolder(root,null,true);
            c.TestColdBlock=()=>blocks++;
            var full=c.Scan(root,c.Revision,out _,part=>{
                if(blocks!=0||part.Count!=Catalog.RecentLimit||c.Find(part[0].Id)!=part[0])
                    throw new Exception("First page delayed or unpublished");
                pages++;
            });
            if(blocks==0||pages!=1||full==null||full.Count!=n||
               !reference.Select(f=>f.Id).SequenceEqual(full.Select(f=>f.Id))||!File.ReadAllBytes(index).SequenceEqual(bytes))
                throw new Exception("Concurrent inspection changed the index");
            blocks=0;
            c.ChangeFolder(root);
            var fromDisk=c.Scan(root,c.Revision,out _,null);
            c.Scan(root,c.Revision,out _,null,visible:fromDisk);
            if(blocks!=0)throw new Exception("Cached gallery started a reader");

            c.ChangeFolder(root,null,true);
            c.TestColdBlock=()=>{blocks++;c.Suspend();};
            int generation=c.Revision;
            if(c.Scan(root,generation,out _,null)!=null||blocks!=1||generation==c.Revision||File.Exists(index))
                throw new Exception("Cancelled block published a result");
            blocks=0;
            c.TestColdBlock=()=>{if(++blocks==1)c.Touch(reference[n/2].Path);};
            var recovered=c.Scan(root,c.Revision,out _,null);
            var after=c.Scan(root,c.Revision,out bool changed,null,visible:recovered);
            if(blocks==0||!changed||after[n/2]==recovered[n/2]||!File.ReadAllBytes(index).SequenceEqual(bytes))
                throw new Exception("Lost an edit while inspecting files");
        }finally{c.TestColdBlock=null;}
    }
    static void CheckColdBounds(Catalog c,string root,byte[] png){
        string dir=Directory.CreateDirectory(Path.Combine(root,"Bounds")).FullName;
        var owned=new List<string>();
        int limit=Catalog.ProbeLimit,blocks=0;
        var stamp=new DateTime(2020,1,1,12,0,0,DateTimeKind.Utc);
        void Add(int i,bool damaged){
            var file=Path.Combine(dir,"QA-"+i.ToString("D4")+".png");
            using(var s=new FileStream(file,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                owned.Add(file);
                s.Write(png,0,damaged?4:png.Length);
            }
            File.SetLastWriteTimeUtc(file,stamp.AddSeconds(i));
        }
        try{
            c.TestColdBlock=()=>blocks++;
            for(int i=0;i<limit;i++)Add(i,false);
            c.ChangeFolder(dir,null,true);
            var recent=c.Scan(dir,c.Revision,out _,null,Array.Empty<string>());
            if(blocks!=0||recent.Count!=limit||c.RecentOnly)throw new Exception("Probe started a reader");
            // Leave just one open slot after row 64 of the overflow page.
            for(int i=0;i<limit;i++)Add(i+limit,i<65);
            c.TestLimit=limit;
            c.ChangeFolder(dir,null,true);
            var page=c.Scan(dir,c.Revision,out _,null);
            if(blocks!=0||page.Count!=limit||!c.Limited||page.Last().Path!=owned[limit-65])
                throw new Exception("Read beyond the overflow page");
        }finally{
            c.TestLimit=Catalog.MaxFiles;c.TestColdBlock=null;
            foreach(var file in owned)File.Delete(file);
            Directory.Delete(dir);
        }
    }
    static void Main(string[] args){
        var n=int.Parse(args[0]);
        var folder=Path.Combine(Profile,"Media-"+Guid.NewGuid().ToString("N").Substring(0,8));
        Directory.CreateDirectory(folder);
        var owned=new List<string>();
        var index=Path.Combine(Profile,"Catalog-"+Guid.NewGuid().ToString("N")+".index");
        try{
            var png=Image(ImageFormat.Png);var jpg=Image(ImageFormat.Jpeg);
            var start=new DateTime(2020,03,01,12,0,0,DateTimeKind.Utc);
            for(int i=0;i<n+n/2;i++){
                bool hidden=i>=n;
                string prefix=i>=n-16&&i<n?(i%2==0?"z_Capture_":"я_Снимок_窗口_🍂_"):"Захват_窗口_🍂_";
                string path=Path.Combine(folder,prefix+i.ToString("D6")+(hidden?".other":i%8==7?".JpEG":".PnG"));
                using(var stream=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                    owned.Add(path);
                    var b=i%8==7?jpg:png;stream.Write(b,0,b.Length);
                }
                File.SetLastWriteTimeUtc(path,start.AddSeconds(-i/2));
            }
            using(var c=new Catalog(index)){
                Run("recent",c,folder,Catalog.RecentLimit,3,()=>c.ChangeFolder(folder),true);
                Run("cold",c,folder,n,3,()=>c.ChangeFolder(folder,null,true));
                Run("disk",c,folder,n,3,()=>c.ChangeFolder(folder));
                Run("warm",c,folder,n,3,()=>{});
                CheckColdReads(c,folder,index,n);
                CheckColdBounds(c,folder,png);
                CheckJournal(c,folder,owned,n);
                CheckExpansion(c,folder);
                CheckReopen(c,folder,n);
            }
        }finally{
            foreach(var file in owned)File.Delete(file);
            if(File.Exists(index))File.Delete(index);
            Directory.Delete(folder);
        }
        Console.WriteLine("PASS synthetic catalog");
    }
 }
}
