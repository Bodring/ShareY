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
                string path=Path.Combine(folder,"Захват_窗口_🍂_"+i.ToString("D6")+(hidden?".other":i%8==7?".JpEG":".PnG"));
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
