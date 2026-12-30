#if PREVIEW_TEST
using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Drawing;
using System.Drawing.Imaging;
using System.Collections.Generic;
using System.Diagnostics;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Metadata fixture only. Three variable-length frames in the last video
    // fragment, an empty mvhd and the random access index written by FFmpeg.
    private static void TestFragmentTime(Action<bool,string> check,Func<string,byte[],string> fixture){
        byte[] Ints(params uint[] values)=>values.SelectMany(x=>new[]{(byte)(x>>24),(byte)(x>>16),(byte)(x>>8),(byte)x}).ToArray();
        byte[] Atom(string type,params byte[][] data){
            var bytes=data.SelectMany(p=>p).ToArray();
            return Ints((uint)bytes.Length+8).Concat(Encoding.ASCII.GetBytes(type)).Concat(bytes).ToArray();
        }
        var tk=new byte[84];tk[15]=1;tk[76]=2;tk[80]=1;
        var md=Atom("mdia",Atom("mdhd",Ints(0,0,0,1000,0,0)));
        var header=Atom("moov",Atom("mvhd",new byte[100]),Atom("trak",Atom("tkhd",tk),md));
        var frag=Atom("moof",Atom("traf",Atom("tfhd",Ints(0x20038,1,40,0,0)),Atom("tfdt",Ints(0x1000000,0,4800)),
            Atom("trun",Ints(0x105,3,0,0,40,80,80))));
        var index=Atom("tfra",Ints(0x1000000,1,0,1,0,4800,0,(uint)header.Length),new byte[]{1,1,1});
        var raw=header.Concat(frag).Concat(Atom("mfra",index,Atom("mfro",Ints(0,(uint)index.Length+24)))).ToArray();
        TimeSpan Timing(string tag,byte[] data){
            string path=fixture("fragment-"+tag+".bin",data);
            var f=new MediaFile{Path=path,Length=data.Length,Type="mp4"};
            using(var input=File.OpenRead(path))f.ReadHeader(input);
            return f.Duration;
        }
        check(Timing("ok",raw)==TimeSpan.FromSeconds(5),"single MP4 with empty mvhd uses the final fragment and variable frame times");
        foreach(uint turn in new[]{0x00010000u,0xffff0000u}){
            var rotated=(byte[])tk.Clone();
            Array.Copy(Ints(0,turn,0,0xffff0000u,0),0,rotated,40,20);
            var tracks=Atom("moov",Atom("trak",Atom("tkhd",rotated),md),Atom("trak",Atom("tkhd",tk),md));
            var item=new MediaFile{Path=fixture("quarter-"+turn+".bin",tracks),Type="mp4",Length=tracks.Length};
            using(var input=File.OpenRead(item.Path))item.ReadHeader(input);
            check(item.Width==256&&item.Height==512,"first video track determines quarter-turn and mirrored poster geometry "+turn);
        }
        check(Timing("short",raw.Take(raw.Length-1).ToArray())==TimeSpan.Zero,"truncated fragment index has unknown duration");
        raw[raw.Length-16-4]=255;
        check(Timing("bounds",raw)==TimeSpan.Zero,"out-of-range fragment offset rejected");
    }
    private static void TestRotationCache(Action<bool,string> check){
        if(!Program.Quiet)throw new InvalidOperationException();
        string root=Path.Combine(Program.Profile,"Media-"+Guid.NewGuid().ToString("N"));
        string index=Path.Combine(root,"profile.idx");
        Directory.CreateDirectory(root);
        var owned=new List<string>{index};
        string Fixture(string name,byte[] bytes){
            var path=Path.Combine(root,name);
            using(var f=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                owned.Add(path);f.Write(bytes,0,bytes.Length);
            }
            return path;
        }
        byte[] Header(string name){
            byte[] Big(int x)=>new[]{(byte)(x>>24),(byte)(x>>16),(byte)(x>>8),(byte)x};
            byte[] Box(string tag,params byte[][] payload){
                var data=payload.SelectMany(p=>p).ToArray();
                return Big(data.Length+8).Concat(Encoding.ASCII.GetBytes(tag)).Concat(data).ToArray();
            }
            var mv=new byte[100];Big(1000).CopyTo(mv,12);Big(1000).CopyTo(mv,16);
            bool wide=name=="270";
            var tk=new byte[wide?96:84];tk[0]=(byte)(wide?1:0);
            int m=tk.Length-44,unit=1<<16;
            Big(1).CopyTo(tk,wide?20:12);
            if(name=="180"){Big(-unit).CopyTo(tk,m);Big(-unit).CopyTo(tk,m+16);}
            else{
                Big(name=="90"?-unit:unit).CopyTo(tk,m+4);
                Big(name=="270"?-unit:unit).CopyTo(tk,m+12);
            }
            Big(1<<30).CopyTo(tk,m+32);Big(128*unit).CopyTo(tk,m+36);Big(80*unit).CopyTo(tk,m+40);
            return Box("moov",Box("mvhd",mv),Box("trak",Box("tkhd",tk)));
        }
        List<MediaFile> Scan(){
            using(var c=new Catalog(index)){c.ChangeFolder(root);return c.Scan(root,c.Revision,out _,null);}
        }
        try{
            string png,gif;
            using(var image=new Bitmap(13,8))using(var p=new MemoryStream())using(var g=new MemoryStream()){
                image.Save(p,ImageFormat.Png);png=Fixture("still.png",p.ToArray());
                image.Save(g,ImageFormat.Gif);gif=Fixture("loop.gif",g.ToArray());
            }
            foreach(var tag in new[]{"90","270","90h","180"})Fixture(tag+".mp4",Header(tag));
            var rows=Scan();
            check(rows.Count==6,"rotation cache fixtures visible");
            // U5 stored raw dimensions even for quarter turns. Both a timed
            // join and a single take with no duration must be re-inspected.
            using(var w=new BinaryWriter(File.Create(index))){
                w.Write(3);w.Write(root);w.Write(rows.Count);
                foreach(var f in rows){
                    bool mp4=f.Type=="mp4",noTime=Path.GetFileName(f.Path)=="270.mp4";
                    w.Write(f.Path);w.Write(f.Id);w.Write(f.Length);w.Write(f.Version);w.Write(f.Created);
                    w.Write(mp4?128:f.Width);w.Write(mp4?80:f.Height);
                    w.Write(noTime?0:mp4?TimeSpan.TicksPerSecond:f.Duration.Ticks);w.Write((byte)f.Orientation);
                }
            }
            // Deny content reads, but allow directory enumeration. Losing a
            // still image here proves it was re-opened rather than reused.
            using(var p=File.Open(png,FileMode.Open,FileAccess.Read,FileShare.None))
            using(var g=File.Open(gif,FileMode.Open,FileAccess.Read,FileShare.None))rows=Scan();
            check(rows.Count==6&&rows.Count(f=>f.Width==13&&f.Height==8)==2,"v3 preserved cached PNG and GIF");
            bool Good(string tag,int w,int h)=>rows.Any(f=>Path.GetFileName(f.Path)==tag+".mp4"&&
                f.DisplayWidth==w&&f.DisplayHeight==h&&f.Duration==TimeSpan.FromSeconds(1));
            check(Good("90",80,128)&&Good("90h",80,128),"v3 timed MP4 dimensions refreshed");
            check(Good("270",80,128)&&Good("180",128,80),"v3 untimed MP4 and half turn");
            using(var reader=new BinaryReader(File.OpenRead(index)))
                check(reader.ReadInt32()==4&&reader.ReadString()==root&&reader.ReadInt32()==6,"v4 persisted");
            var locks=new List<FileStream>();
            try{
                foreach(var f in rows)locks.Add(File.Open(f.Path,FileMode.Open,FileAccess.Read,FileShare.None));
                rows=Scan();
                check(rows.Count==6&&Good("90",80,128)&&Good("270",80,128)&&Good("90h",80,128)&&Good("180",128,80),
                    "v4 reused all six entries without opening the media");
            }finally{foreach(var f in locks)f.Dispose();}
        }finally{
            foreach(var path in owned)File.Delete(path);
            Directory.Delete(root);
        }
    }
    private static void TestDisplayedPng(Action<bool,string> check){
        // Exercise every legal premultiplied channel/alpha pair against
        // the original GDI+ encoder. No data is published to Windows.
        using(var image=new Bitmap(256,256,PixelFormat.Format32bppPArgb))
        using(var original=new MemoryStream()){
            image.SetResolution(96,144);
            var raw=image.LockBits(new Rectangle(0,0,256,256),ImageLockMode.WriteOnly,image.PixelFormat);
            try{
                var line=new int[256];
                for(int a=0;a<=255;a++){
                    for(int v=0;v<=255;v++)line[v]=(a<<24)|(Math.Min(a,v)*0x010101);
                    System.Runtime.InteropServices.Marshal.Copy(line,0,IntPtr.Add(raw.Scan0,a*raw.Stride),256);
                }
            }finally{image.UnlockBits(raw);}
            image.Save(original,ImageFormat.Png);original.Position=0;
            long plain=0;
            using(var reference=new Bitmap(original))
            foreach(int level in new[]{0,1,9}){
                using(var owner=new DisplayPng())
                using(var encoded=owner.Encode(image,level)){
                    var data=BitmapDataObject(image,encoded);
                    check(encoded is UnmanagedMemoryStream&&data.GetImage()==image&&data.GetData("PNG",false)==encoded,
                        "display PNG and original bitmap "+level);
                    if(level==0)plain=encoded.Length;
                    else check(encoded.Length<plain,"display PNG compression "+level);
                    encoded.Position=0;
                    using(var result=new Bitmap(encoded)){
                        bool equal=reference.Size==result.Size&&reference.HorizontalResolution==result.HorizontalResolution&&
                            reference.VerticalResolution==result.VerticalResolution;
                        for(int a=0;a<=255&&equal;a++)for(int v=0;v<=a;v++)
                            if(result.GetPixel(v,a)!=reference.GetPixel(v,a)){equal=false;break;}
                        check(equal,"display PNG resolution, alpha and colour "+level);
                    }
                }
            }
        }
    }
    private static void TestCatalog(Action<bool,string> check,Action<string> say){
        if(!Program.Quiet)throw new InvalidOperationException();
        TestDisplayedPng(check);
        string root=Path.Combine(Program.Profile,"Media-"+Guid.NewGuid().ToString("N"));
        string archive=Path.Combine(root,"Nested"),offline=Path.Combine(root,"Missing"),index=Path.Combine(root,"profile.idx");
        Directory.CreateDirectory(archive);
        var owned=new HashSet<string>(StringComparer.OrdinalIgnoreCase){index};
        string Fixture(string name,byte[] content){
            var path=Path.Combine(root,name);
            using(var s=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None))s.Write(content,0,content.Length);
            owned.Add(path);return path;
        }
        byte[] Png(Color color){
            using(var f=new MemoryStream())using(var b=new Bitmap(16,12)){
                using(var g=Graphics.FromImage(b))g.Clear(color);
                b.Save(f,ImageFormat.Png);return f.ToArray();
            }
        }
        var alpha=Png(Color.FromArgb(128,255,0,0));
        var timestamp=DateTime.UtcNow.AddDays(-5);
        var wall=Stopwatch.StartNew();
        try{
            TestFragmentTime(check,Fixture);
            TestRotationCache(check);
            string marksFile=Path.Combine(root,"large.gallery");
            owned.Add(marksFile);
            string MarkName(int i)=>@"C:\QA\Archive\Screens\2026\December\Рабочий проект\Sample "+i.ToString("D6")+".png";
            using(var outFile=new StreamWriter(marksFile,false,new UTF8Encoding(true,true))){
                outFile.WriteLine("ShareY.Gallery.1");
                outFile.WriteLine("D1\t"+archive);
                outFile.WriteLine("A0\tБольшая подборка");
                for(int i=0;i<50000;i++)outFile.WriteLine("P3\t"+MarkName(i));
            }
            long bytes=GC.GetAllocatedBytesForCurrentThread();
            var compact=GalleryProfile.Fixture(marksFile,true);
            long spent=GC.GetAllocatedBytesForCurrentThread()-bytes;
            check(!compact.Damaged&&compact.TagsDeferred&&compact.Sources[1]==archive&&compact.Albums[1]=="Большая подборка"&&spent<512*1024,
                "50,000 tags deferred on Capture, folders and album titles available");
            say("50,000 tags disk bytes="+new FileInfo(marksFile).Length+" allocated on current thread="+spent);
            bytes=GC.GetAllocatedBytesForCurrentThread();
            bool reused=true;
            for(int i=0;i<100;i++)reused&=GalleryProfile.Fixture(marksFile,true,compact)==compact;
            check(reused&&compact.TagsDeferred,"100 unrelated settings changes reuse current gallery metadata");
            say("100 checks allocated bytes="+(GC.GetAllocatedBytesForCurrentThread()-bytes));
            check(compact.Mask(MarkName(49999))==3&&!compact.TagsDeferred&&compact.Tags.Count==50000&&compact.Mask(MarkName(0))==3,
                  "deferred first and last membership materialise once");
            var work=GalleryProfile.Fixture(marksFile,false);
            var staleProfile=GalleryProfile.Fixture(marksFile,false);
            DateTime oldTimestamp=File.GetLastWriteTimeUtc(marksFile);
            work.Tags[MarkName(0)]=1;work.Save();
            File.SetLastWriteTimeUtc(marksFile,oldTimestamp);
            var changedView=GalleryProfile.Fixture(marksFile,true,compact);
            check(compact!=changedView&&changedView.TagsDeferred&&changedView.Mask(MarkName(0))==1,"replacement with same size and timestamp reloads using file identity");
            staleProfile.Tags[MarkName(1)]=1;
            bool rejected=false;
            try{staleProfile.Save();}catch(ApplicationException){rejected=true;}
            check(rejected&&GalleryProfile.Fixture(marksFile,false).Mask(MarkName(1))==3,"conflicting album write rejected, other file intact");
            using(var library=new Catalog(index)){
                library.ChangeFolder(root,new[]{archive,archive,offline});
                List<MediaFile> Scan()=>library.Scan(root,library.Revision,out _,null);
                check(Scan().Count==0&&library.Offline.SequenceEqual(new[]{offline}),"empty + unavailable archive reported");
                var firstPath=Fixture(@"Nested\alpha.png",alpha);
                var first=Scan().Single();
                check(first.SameFile()&&first.Root==archive&&first.DisplayWidth==16&&first.DisplayHeight==12,"one image across overlapping roots, stable dimensions");
                using(var b=NativeImage.Read(first,16,12)){
                    var p=b.GetPixel(0,0);
                    check(p.A==128&&p.R>=254&&p.G==0&&p.B==0,"WIC premultiplied alpha");
                }
                var saved=File.GetLastWriteTimeUtc(firstPath);
                File.WriteAllBytes(firstPath,alpha);
                File.SetLastWriteTimeUtc(firstPath,saved);
                library.Touch(firstPath);
                var rewritten=Scan().Single();
                check(!ReferenceEquals(first,rewritten)&&rewritten.Id==first.Id&&Scan().Single()==rewritten,"watcher forces a same-size same-timestamp reread once");
                library.Touch(firstPath);
                library.AfterSnapshot=()=>{library.AfterSnapshot=null;library.Suspend();};
                check(Scan()==null,"hide during a scan cancels the current generation");
                var resumed=Scan().Single();
                check(resumed!=rewritten&&resumed.Id==rewritten.Id&&Scan().Single()==resumed,
                    "cancelled scan retains its only edit notification until publication");
                library.Touch();
                library.AfterSnapshot=()=>{library.AfterSnapshot=null;library.Touch(firstPath);};
                var during=Scan().Single();
                rewritten=Scan().Single();
                check(during!=resumed&&rewritten!=during&&Scan().Single()==rewritten,
                    "same path touched during a full scan is rechecked once more");
                string renamed=library.Rename(rewritten,"Новый.png");owned.Add(renamed);
                var now=Scan().Single();
                check(!rewritten.SameFile()&&now.SameFile()&&now.Id==first.Id&&library.Renamed[now.Id]==firstPath,"rename with stable identity and stale object rejection");
                string clone=Fixture("copy.png",alpha);
                File.SetLastWriteTimeUtc(clone,saved);File.Replace(clone,renamed,null);
                check(!now.SameFile(),"a replacement at the same path cannot reuse a stale open lease");
                library.Touch(renamed);
                check(Scan().Single().SameFile(),"replacement reindexed");
                using(var stream=new MemoryStream())using(var bitmap=new Bitmap(30,12)){
                    bitmap.Save(stream,ImageFormat.Jpeg);
                    byte[] jpeg=stream.ToArray();
                    byte[] exif={255,225,0,34,69,120,105,102,0,0,73,73,42,0,8,0,0,0,1,0,18,1,3,0,1,0,0,0,6,0,0,0,0,0,0,0};
                    Fixture("rotated.jpg",jpeg.Take(2).Concat(exif).Concat(jpeg.Skip(2)).ToArray());
                    exif[14]=254;
                    Fixture("damaged-exif.jpg",jpeg.Take(2).Concat(exif).Concat(jpeg.Skip(2)).ToArray());
                }
                byte[] gifHeader={71,73,70,56,57,97,1,0,1,0,128,0,0,255,0,0,0,0,255};
                byte[] frame={33,249,4,0,12,0,0,0,44,0,0,0,0,1,0,1,0,0,2,2,68,1,0};
                var nextFrame=(byte[])frame.Clone();nextFrame[20]=76; // blue instead of red
                var animation=gifHeader.Concat(frame).Concat(nextFrame).Concat(new byte[]{59}).ToArray();
                Fixture("loop.gif",animation);
                var pictures=Scan();
                var rotated=pictures.First(f=>f.Path.EndsWith("rotated.jpg"));
                using(var b=NativeImage.Read(rotated,30,12))
                    check(b.Width==12&&b.Height==30&&rotated.Orientation==6&&pictures.Single(f=>f.Path.EndsWith("damaged-exif.jpg")).Orientation==1,
                        "EXIF rotation applied once, invalid offset ignored");
                using(var b=NativeImage.Region(rotated,new Rectangle(2,4,6,12),6,12,default))
                    check(b.Width==6&&b.Height==12&&NativeImage.SourceRegion(rotated,new Rectangle(2,4,6,12))==new Rectangle(4,4,12,6),"rotated display crop maps to raw EXIF frame");
                var gif=pictures.Single(f=>f.Type=="gif");
                using(var b=NativeImage.Read(gif,1,1))
                    check(b.Width==1&&gif.Duration.TotalMilliseconds==240,"GIF first frame + header timing");
                // TestCatalog runs on a worker in Quiet mode. Inspect the private
                // transfer object without publishing anything to Windows.
                System.Windows.Forms.DataObject copied=null;
                bool Copy(MediaFile f)=>CopyGif(f,()=>library.Find(f.Id)==f,d=>copied=d).GetAwaiter().GetResult();
                check(Copy(gif)&&copied!=null&&ReadDropFiles(copied)==gif.Path&&!copied.GetDataPresent("Bitmap"),
                    "GIF copy advertises the original file without a flattened bitmap");
                foreach(var format in new[]{"GIF","image/gif"})
                    check(copied.GetData(format,false) is MemoryStream payload&&payload.ToArray().SequenceEqual(animation),
                        "GIF copy preserves both frames, palette and delays in "+format);
                copied=null;
                check(!Copy(rotated)&&copied==null,"JPEG does not enter GIF copy");
                var mixed=FileDropData(new[]{gif,rotated});
                check(ReadDropFiles(mixed)==gif.Path+Environment.NewLine+rotated.Path&&!mixed.GetDataPresent("GIF"),
                    "mixed selection remains an ordered file drop");
                for(int i=0;i<63;i++){
                    var path=Fixture($"test-{i:00}.png",alpha);
                    File.SetLastWriteTimeUtc(path,timestamp.AddMinutes(i/2).AddDays(8));
                }
                for(int i=0;i<5;i++){
                    string path=Fixture($"bad-{i}.png",new byte[2]);
                    File.SetLastWriteTimeUtc(path,timestamp.AddDays(9));
                }
                library.TestLimit=7;
                var small=Scan();
                check(library.Limited&&small.Count==7&&small.Select(f=>Path.GetFileName(f.Path)).SequenceEqual(
                    new[]{"test-62.png","test-60.png","test-61.png","test-58.png","test-59.png","test-56.png","test-57.png"}),
                    "bounded newest-first selection with ties, invalid headers and overflow page");
                library.TestLimit=Catalog.MaxFiles;var all=Scan();
                check(all.Count==67&&!library.Limited,"return from a limited history");
                library.ChangeFolder(root,new[]{archive});
                var fromIndex=Scan();
                check(fromIndex.Count==67&&fromIndex.All(f=>f.SameFile())&&fromIndex.Single(f=>f.Path==renamed).Root==archive,"warm index and mixed roots");
                File.WriteAllBytes(index,new byte[]{3,0,0,0,64,1});
                library.ChangeFolder(root);
                int callbacks=0;
                int stale=library.Revision;
                var abandoned=library.Scan(root,stale,out _,batch=>{
                    check(batch.Count==32&&library.Find(batch[0].Id)==batch[0],"first 32 published while rebuilding a corrupt index");
                    callbacks++;library.Suspend();
                });
                check(callbacks==1&&abandoned==null&&library.Scan(root,stale,out _,null)==null,"cancel both queued and partially published obsolete scans");
                library.ChangeFolder(root,null,true);
                check(!File.Exists(index)&&library.Find(first.Id)==null,"history off discards index and old entries");
                // A fresh directory and a complete on-disk index, large
                // enough for the bounded probe to discard older candidates.
                string warm=Path.Combine(archive,"Warm");
                Directory.CreateDirectory(warm);
                try{
                    string oldest=null;
                    for(int i=0;i<320;i++){
                        oldest=Fixture(@"Nested\Warm\A-"+i.ToString("D3")+".PnG",alpha);
                        File.SetLastWriteTimeUtc(oldest,timestamp.AddSeconds(-i/2));
                    }
                    var lastGif=Fixture(@"Nested\Warm\Z.GiF",gifHeader.Concat(frame).Concat(new byte[]{59}).ToArray());
                    File.SetLastWriteTimeUtc(lastGif,timestamp.AddDays(-1));
                    library.ChangeFolder(warm);
                    var top=library.Scan(warm,library.Revision,out _,null,new[]{oldest.ToUpperInvariant(),@"Z:\missing\other.png"});
                    check(library.RecentOnly&&top.Count==34&&top.Any(x=>x.Path==oldest)&&top.Last().Path==lastGif&&
                        top.Last().Type=="gif"&&top.Take(32).All(x=>x.Mime=="image/png")&&top[31].Path.EndsWith("A-031.PnG"),
                        "bounded recent probe preserves old journal entries, mixed case, ordinal ties and last movie");
                    List<MediaFile> Reload(){
                        library.ChangeFolder(warm);
                        return library.Scan(warm,library.Revision,out _,null);
                    }
                    var firstPass=Reload();
                    int reusedBefore=library.ReuseCount;
                    var second=Reload();
                    check(library.ReuseCount==reusedBefore+1&&second.Count==321&&second.Select(x=>x.Id).SequenceEqual(firstPass.Select(x=>x.Id))&&
                        second.All(x=>x.Root==warm&&library.Find(x.Id)==x&&library.Find(x.Path)==x)&&second.Last().Mime=="image/gif",
                        "unchanged complete index reuses both maps with every path, identity, order and root intact");
                    library.ChangeFolder(warm);
                    library.Touch(oldest);
                    var dirty=library.Scan(warm,library.Revision,out _,null);
                    check(library.ReuseCount==reusedBefore+1&&dirty.Count==321&&library.Find(oldest).SameFile(),
                        "a touched entry requires a normal merge even when all timestamps match");
                    var beforeRename=library.Find(oldest);
                    var replacement=library.Rename(beforeRename,"Новый.PnG");owned.Add(replacement);
                    var modified=Reload();
                    check(library.ReuseCount==reusedBefore+1&&modified.Count==321&&library.Find(oldest)==null&&
                        library.Find(replacement).Id==beforeRename.Id&&library.Renamed[beforeRename.Id]==oldest&&
                        modified.All(x=>x.Root==warm&&x.SameFile()),"late index mismatch falls back to merge, rename and stale path removal");
                    byte[] resized;
                    using(var temp=new Bitmap(4,5))using(var encoded=new MemoryStream()){
                        temp.Save(encoded,ImageFormat.Png);resized=encoded.ToArray();
                    }
                    File.WriteAllBytes(replacement,resized);
                    File.SetLastWriteTimeUtc(replacement,timestamp.AddDays(1));
                    var replaced=Reload();
                    check(library.ReuseCount==reusedBefore+1&&replaced.Count==321&&replaced[0].Path==replacement&&
                          replaced[0].Width==4&&replaced[0].Height==5,"recheck file metadata, dimensions and order on first index mismatch");
                    library.ChangeFolder(warm);library.Touch();
                    var forced=library.Scan(warm,library.Revision,out _,null);
                    check(library.ReuseCount==reusedBefore+1&&forced.Count==321&&forced.All(x=>x.SameFile()),
                          "full watcher invalidation bypasses index reuse");
                    var warmScan=library.Scan(warm,library.Revision,out var modifiedFiles,null);
                    check(!modifiedFiles&&library.ReuseCount==reusedBefore+2&&warmScan.SequenceEqual(forced),
                        "published index can be reused without changing the file objects");
                    var bogus=new byte[]{3,0,0,0,0xff,0xff,0xff,0x7f};
                    File.WriteAllBytes(index,bogus);
                    check(Reload().Select(f=>f.Id).SequenceEqual(forced.Select(f=>f.Id)),
                        "oversized UTF-8 length in a cache is rejected before an allocation and triggers a rescan");
                }finally{
                    foreach(var name in owned)if(Path.GetDirectoryName(name)==warm&&File.Exists(name))File.Delete(name);
                    Directory.Delete(warm);
                }
                say("Catalog fixtures ms="+wall.ElapsedMilliseconds);
            }
        }finally{
            foreach(var p in owned)if(File.Exists(p))File.Delete(p);
            Directory.Delete(archive);Directory.Delete(root);
        }
    }
 }
}
#endif
