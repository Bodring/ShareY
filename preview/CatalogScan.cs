using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Threading;

namespace ShareYPreview {
 internal sealed partial class Catalog {
    // The watcher only marks paths. A scan takes a snapshot under gate so
    // later writes (even a same-size rewrite with a restored timestamp)
    // cannot be consumed by work already in progress.
    private readonly HashSet<string> dirty=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    private int watcherTicket;
    private bool refreshAll,indexed;
    internal volatile bool RecentOnly;
    internal const int RecentLimit=32, ProbeLimit=256;
    internal void Touch(string path=null){
        lock(gate){
            if(path!=null&&!Eligible(path))return;
            watcherTicket++;
            if(refreshAll)return;
            if(path==null||dirty.Count>=4096){refreshAll=true;dirty.Clear();}
            else dirty.Add(path);
        }
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct Entry { public long size,created,written;public int kind; }
    [DllImport("ShareY.Core.dll",ExactSpelling=true,CharSet=CharSet.Unicode)]
    private static extern int PV_CatalogNext(ref IntPtr search,[In,Out] char[] path,int capacity,int prefix,out Entry entry);
    [DllImport("kernel32")] private static extern bool FindClose(IntPtr handle);
    private const FileAttributes Skip=FileAttributes.ReparsePoint|FileAttributes.Hidden|FileAttributes.System|FileAttributes.Offline;
    private struct Candidate : IComparable<Candidate> {
        internal long size,written,created;
        internal string path,root;
        public int CompareTo(Candidate other){
            int c=other.written.CompareTo(written);
            return c!=0?c:StringComparer.Ordinal.Compare(path,other.path);
        }
    }
    // Keep a bounded window. In a directory of millions of files only the
    // newest ScanLimit candidates are retained. Use another page only if
    // unreadable files left unfilled slots. No FileInfo[] or per-file wrappers.
    private sealed class Candidates {
        internal readonly List<Candidate> rows;
        internal bool more;
        private readonly HashSet<string> requested,requestedNames;
        private readonly string[] known;
        internal readonly List<Candidate> special;
        private Candidate movie;
        internal bool Special(string path){
            foreach(var row in special)if(row.path==path)return true;
            return false;
        }
        internal void IncludeSpecial(){
            if(movie.path!=null)special.Add(movie);
            rows.AddRange(special);
        }
        private readonly int limit;
        // A retained gallery is already sorted by descending timestamp and
        // ordinal path. Verify every row exactly once in that order's index.
        // On any difference, replay accepted rows into the usual candidate
        // heap and continue the same walk. No directory is opened twice.
        private List<MediaFile> retained;
        private readonly bool[] seen;
        private int matched;
        internal bool Match(char[] path,int length,string root,Entry entry,long written){
            if(retained==null)return false;
            // Directory enumeration is often already in catalogue order,
            // especially for a batch with one timestamp. Try that row first.
            int lo=0,hi=retained.Count-1,i=Math.Min(matched,hi);
            while(lo<=hi){
                var f=retained[i];
                int order=f.Version.CompareTo(written);
                if(order==0){
                    int n=Math.Min(length,f.Path.Length),p=0;
                    while(p<n&&path[p]==f.Path[p])p++;
                    order=p<n?path[p]-f.Path[p]:length-f.Path.Length;
                }
                if(order<0)hi=i-1;
                else if(order>0)lo=i+1;
                else{
                    if(seen[i]||f.Root!=root||f.Length!=entry.size||f.Created!=entry.created)break;
                    seen[i]=true;matched++;return true;
                }
                i=(lo+hi)/2;
            }
            Replay();
            return false;
        }
        internal bool Complete=>retained!=null&&matched==retained.Count;
        internal void Replay(){
            if(retained==null)return;
            for(int i=0;i<retained.Count;i++)if(seen[i]){
                var f=retained[i];
                Add(new Candidate{path=f.Path,root=f.Root,size=f.Length,written=f.Version,created=f.Created});
            }
            retained=null;
        }
        internal Candidates(int maximum,int estimate,string[] recent=null,Dictionary<string,MediaFile> saved=null,List<MediaFile> visible=null){
            limit=maximum;
            if(visible!=null){
                retained=visible;seen=new bool[visible.Count];rows=new List<Candidate>();return;
            }
            // The disk index already owns all the full paths. Keep a small
            // lookup of references so a refresh need not build them again.
            // Collisions only cost a new string. No path is trusted on a hit.
            if(saved!=null&&saved.Count>=ProbeLimit){
                known=new string[saved.Count*2+1];
                foreach(var file in saved.Values){
                    string path=file.Path;
                    int at=Slot(file.Version,path.Length,path,null);
                    for(int i=0;i<4;i++){
                        if(known[at]==null){known[at]=path;break;}
                        if(++at==known.Length)at=0;
                    }
                }
            }
            if(recent!=null){
                requested=new HashSet<string>(recent,StringComparer.OrdinalIgnoreCase);
                requestedNames=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                foreach(string path in requested)requestedNames.Add(path.Substring(path.LastIndexOf('\\')+1));
                special=new List<Candidate>(requested.Count+1);
            }
            rows=new List<Candidate>(Math.Min(limit,Math.Max(128,estimate)));
        }
        private int Slot(long written,int length,string path,char[] buffer){
            // Batch imports can share one timestamp and length. Mix the
            // suffix before the extension, then still compare the full path.
            uint hash=(uint)length;
            for(int i=length-5;i>=0&&i>=length-12;i--)
                hash=unchecked(hash*16777619u^(path!=null?path[i]:buffer[i]));
            return (int)(((ulong)written/10000u^(ulong)written^hash)%(uint)known.Length);
        }
        internal string PathFor(char[] buffer,int length,long written){
            if(known!=null){
                int at=Slot(written,length,null,buffer);
                for(int i=0;i<4;i++){
                    string path=known[at];
                    if(path==null)break;
                    if(path.Length==length){
                        int n=length;
                        while(n>0&&path[n-1]==buffer[n-1])n--;
                        if(n==0)return path;
                    }
                    if(++at==known.Length)at=0;
                }
            }
            return new string(buffer,0,length);
        }
        private void Sink(int i,Candidate value){
            int left;
            while((left=i*2+1)<limit){
                int right=left+1;
                int child=right<limit&&rows[right].CompareTo(rows[left])>0?right:left;
                if(value.CompareTo(rows[child])>=0)break;
                rows[i]=rows[child];i=child;
            }
            rows[i]=value;
        }
        // The bounded recent heap has already seen overflow. Its oldest
        // timestamp can only increase. Preserve ties for ordinal ordering,
        // the most recent movie, and every explicit entry in the journal.
        internal bool SkipOlder(char[] path,int prefix,int length,int kind,long written){
            if(requested==null||!more||written>=rows[0].written||kind==2)return false;
            // At most ten journal names. Reject unambiguous ASCII differences
            // on the reused path buffer. Leave all Unicode casing to the set.
            foreach(string name in requestedNames){
                if(name.Length!=length-prefix)continue;
                int i=name.Length;
                while(i>0){
                    char a=name[i-1],b=path[prefix+i-1];
                    if(a!=b&&a<128&&b<128&&(a|32)!=(b|32))break;
                    i--;
                }
                if(i==0)return !requestedNames.Contains(new string(path,prefix,length-prefix));
            }
            return true;
        }
        internal void Add(Candidate value){
            if(requested!=null){
                if(requested.Contains(value.path))special.Add(value);
                if((value.path.EndsWith(".mp4",StringComparison.OrdinalIgnoreCase)||value.path.EndsWith(".gif",StringComparison.OrdinalIgnoreCase))&&
                    (movie.path==null||value.CompareTo(movie)<0))movie=value;
            }
            if(rows.Count<limit){rows.Add(value);return;}
            if(!more){
                more=true;
                for(int i=limit/2-1;i>=0;i--)Sink(i,rows[i]);
            }
            if(value.CompareTo(rows[0])<0)Sink(0,value);
        }
    }
    private void Collect(string root,int generation,HashSet<string> otherRoots,HashSet<string> blocked,Candidates output,Candidate after){
        var stack=new Stack<string>();
        var path=new char[260];
        stack.Push(root);
        while(stack.Count!=0&&!disposed&&Revision==generation){
            string dir=stack.Pop();
            try{if((File.GetAttributes(dir)&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)continue;}
            catch(IOException){blocked.Add(root);continue;}
            catch(UnauthorizedAccessException){blocked.Add(root);continue;}
            int prefix=dir.Length;
            while(prefix>0&&dir[prefix-1]=='\\')prefix--;
            if(prefix==0||prefix>245){blocked.Add(root);continue;}
            dir.CopyTo(0,path,0,prefix);
            path[prefix++]='\\';
            IntPtr search=new IntPtr(-1);
            try{
                while(!disposed&&Revision==generation){
                    int n=PV_CatalogNext(ref search,path,path.Length,prefix,out var entry);
                    if(n==-2)continue;
                    if(n<=0){if(n<0)blocked.Add(root);break;}
                    if(entry.kind==3){
                        string sub=new string(path,0,n);
                        if(!otherRoots.Contains(sub))stack.Push(sub);
                        continue;
                    }
                    if(entry.written<0||entry.written>2650467743999999999L||entry.size<=0)continue;
                    long written=DateTime.FromFileTimeUtc(entry.written).Ticks;
                    if(output.Match(path,n,root,entry,written)||output.SkipOlder(path,prefix,n,entry.kind,written))continue;
                    var candidate=new Candidate{path=output.PathFor(path,n,written),root=root,
                        written=written,created=entry.created,size=entry.size};
                    if(after.path!=null&&candidate.CompareTo(after)<=0)continue;
                    output.Add(candidate);
                }
            }finally{if(search!=new IntPtr(-1))FindClose(search);}
        }
    }
    [DllImport("ShareY.Core.dll",ExactSpelling=true,CharSet=CharSet.Unicode)]
    private static extern bool PV_CatalogStill(string path,bool png,out Info info,out int width,out int height,out int orientation);
    private static MediaFile Inspect(Candidate entry,SHA256 hash,byte[] key){
        string path=entry.path;
        var f=new MediaFile{Path=path,Root=entry.root,Length=entry.size,Version=entry.written,Created=entry.created};
        f.SetFormat();
        Info data;
        if(f.Type==null){
            if(!PV_CatalogStill(path,f.Mime=="image/png",out data,out f.Width,out f.Height,out f.Orientation))return null;
        }else{
            using(var input=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete)){
                if(!GetFileInformationByHandle(input.SafeFileHandle,out data)||
                   (data.attributes&(uint)(Skip|FileAttributes.Directory))!=0||entry.size!=input.Length)return null;
                f.ReadHeader(input);
            }
        }
        if(entry.created!=(((long)data.cHi<<32)|data.cLo)||entry.size!=(((long)data.sizeHigh<<32)|data.sizeLow)||
           entry.written!=DateTime.FromFileTimeUtc(((long)data.wHi<<32)|data.wLo).Ticks)return null;
        if(f.Type!="mp4"&&(f.Width<1||f.Height<1))return null;
        f.Modified=new DateTime(entry.written,DateTimeKind.Utc).ToLocalTime();
        f.Id=Identity(data,path,hash,key);
        return f;
    }
#if PREVIEW_TEST
    internal Action TestColdBlock {get;set;}
#endif
    [DllImport("kernel32.dll")] private static extern IntPtr GetCurrentThread();
    [DllImport("kernel32.dll")] private static extern bool GetThreadTimes(IntPtr thread,out long created,out long exit,out long kernel,out long user);
    private static long CpuTicks(){
        return GetThreadTimes(GetCurrentThread(),out _,out _,out long kernel,out long user)?kernel+user:-1;
    }
    // Sample the page after the recent list, which is often already cached.
    // Require at least 1 ms per row and a majority of time off the CPU.
    // A slow parser by itself is no reason to start a second reader.
    private bool SlowLocalReads(string root,long start,long cpu){
#if PREVIEW_TEST
        if(Program.Quiet&&TestColdBlock!=null)return true;
#endif
        long elapsed=Stopwatch.GetTimestamp()-start;
        if(cpu<0||elapsed<Stopwatch.Frequency*RecentLimit/1000||Environment.ProcessorCount<2)return false;
        long end=CpuTicks();
        if(end<cpu||(end-cpu)*2.0>=elapsed*(double)TimeSpan.TicksPerSecond/Stopwatch.Frequency)return false;
        // This is only a hint. A failed drive query must not skip a file.
        try{return new DriveInfo(root.Substring(0,3)).DriveType==DriveType.Fixed;}
        catch(Exception e)when(e is IOException||e is UnauthorizedAccessException||e is ArgumentException||e is System.Security.SecurityException){return false;}
    }
    // At most one extra reader. Each slot has one writer, with its own
    // stream, hash and scratch buffer. Join before merging in catalogue order.
    private void InspectBlock(List<Candidate> rows,int first,MediaFile[] block,int generation){
        int cursor=-1,count=Math.Min(block.Length,rows.Count-first);
        void ReadFiles(){
            using(var hash=SHA256.Create()){
                var key=new byte[KeySize];
                while(!disposed&&Revision==generation){
                    int i=Interlocked.Increment(ref cursor);
                    if(i>=count)break;
                    MediaFile file=null;
                    try{file=Inspect(rows[first+i],hash,key);}
                    catch(IOException){}catch(UnauthorizedAccessException){}catch(ArgumentException){}catch(ExternalException){}
                    block[i]=file;
                }
            }
        }
        System.Threading.Tasks.Parallel.Invoke(ReadFiles,ReadFiles);
#if PREVIEW_TEST
        if(Program.Quiet)TestColdBlock?.Invoke();
#endif
    }
    // Opening the capture page needs recent results and the last movie only.
    // Probe with bounded storage before loading the index. The partial set
    // must never replace the full on-disk index or remove hidden selections.
    private List<MediaFile> Recent(Candidates page,int generation){
        page.IncludeSpecial();page.rows.Sort();
        var map=new Dictionary<long,MediaFile>();
        var next=new Dictionary<string,MediaFile>(StringComparer.OrdinalIgnoreCase);
        var result=new List<MediaFile>();
        var key=new byte[KeySize];
        using(var hash=SHA256.Create())
        foreach(var entry in page.rows){
            if(disposed||Revision!=generation)return null;
            if(next.ContainsKey(entry.path))continue;
            if(result.Count>=RecentLimit&&!page.Special(entry.path))continue;
            try{
                var f=Inspect(entry,hash,key);
                if(f==null||map.ContainsKey(f.Id))continue;
                map.Add(f.Id,f);next.Add(f.Path,f);result.Add(f);
            }catch(IOException){}catch(UnauthorizedAccessException){}catch(ArgumentException){}catch(ExternalException){}
        }
        if(result.Count<RecentLimit)return null;
        lock(gate){
            if(disposed||Revision!=generation)return null;
            items=map;paths=next;Renamed.Clear();RecentOnly=true;
        }
        return result;
    }
    // A first gallery may already be drawing the 32-file capture probe.
    // Preserve its references only after the normal scan has validated the
    // same identity and all display metadata. Never reuse a watcher edit.
    private static MediaFile FromProbe(MediaFile f,Dictionary<long,MediaFile> probe){
        if(probe.TryGetValue(f.Id,out var old)&&old.Path==f.Path&&old.Root==f.Root&&
           old.Created==f.Created&&old.Version==f.Version&&old.Length==f.Length&&old.Modified==f.Modified&&
           old.Width==f.Width&&old.Height==f.Height&&old.Orientation==f.Orientation&&old.Duration==f.Duration)
            return old;
        return f;
    }
    // Rows are sorted by version and ordinal path. Two rows that match
    // the same saved entry must be adjacent. Never mutate a published map.
    private static bool ReuseIndex(List<Candidate> rows,Dictionary<string,MediaFile> index,List<MediaFile> result,bool initial){
        MediaFile last=null;
        foreach(var entry in rows){
            if(!index.TryGetValue(entry.path,out var f)||f==last||f.Path!=entry.path||(!initial&&f.Root!=entry.root)||
                f.Length!=entry.size||f.Version!=entry.written||f.Created!=entry.created){
                result.Clear();
                return false;
            }
            if(initial)f.Root=entry.root;
            result.Add(f);
            last=f;
        }
        return true;
    }
    internal List<MediaFile> Scan(string root,int generation,out bool changed,Action<List<MediaFile>> partial,string[] recent=null,List<MediaFile> visible=null){
        changed=false;
        bool initial,limited=false,force;
        string[] dirs;
        HashSet<string> touched;
        Dictionary<string,MediaFile> current;
        Dictionary<long,MediaFile> previous,brief=null;
        lock(gate){
            if(disposed||generation!=Revision||Root!=root)return null;
#if PREVIEW_TEST
            Interlocked.Increment(ref ScanCount);
#endif
            current=paths;previous=items;initial=!indexed;
            if(initial&&RecentOnly&&!refreshAll&&recent==null)brief=items;
            dirs=new[]{root}.Concat(Archives).Distinct(StringComparer.OrdinalIgnoreCase).ToArray();
            if(!initial||refreshAll||ScanLimit<=ProbeLimit)recent=null;
        }
        var safe=dirs.Where(GalleryProfile.LocalDirectory).ToArray();
        var otherRoots=new HashSet<string>(safe.Select(d=>d.TrimEnd('\\')),StringComparer.OrdinalIgnoreCase);
        var blocked=new HashSet<string>(dirs.Except(safe,StringComparer.OrdinalIgnoreCase),StringComparer.OrdinalIgnoreCase);
        Candidates probe=null;
        if(recent!=null){
            probe=new Candidates(ProbeLimit,ProbeLimit,recent);
            foreach(string d in safe)Collect(d,generation,otherRoots,blocked,probe,default);
            if(disposed||Revision!=generation)return null;
            if(probe.more){
                var latest=Recent(probe,generation);
                if(latest!=null){changed=true;return latest;}
                probe=null;
            }
        }
        // A cancelled scan (e.g. minimize to tray) must not consume the
        // only notification of a same-size replacement. Acknowledge edits
        // only once the result is published and no new writes have arrived.
        int ticket;
        lock(gate){
            if(disposed||generation!=Revision)return null;
            ticket=watcherTicket;
            touched=dirty.Count==0?null:new HashSet<string>(dirty,StringComparer.OrdinalIgnoreCase);
            force=refreshAll;
            if(force||touched!=null){probe=null;brief=null;}
        }
#if PREVIEW_TEST
        if(Program.Quiet)AfterSnapshot?.Invoke();
#endif
        if(initial){
            current=ReadIndex(root);
            previous=new Dictionary<long,MediaFile>(current.Count);
            foreach(var f in current.Values)previous[f.Id]=f;
        }
        var moved=new Dictionary<long,string>();
        int limit=Math.Max(1,ScanLimit);
        if(!initial&&!force&&touched==null&&!Limited&&Offline.Length==0&&blocked.Count==0&&
           visible!=null&&visible.Count>=ProbeLimit&&visible.Count<=limit&&
           visible.Count==current.Count&&visible.Count==previous.Count&&
           visible.All(f=>previous.TryGetValue(f.Id,out var saved)&&saved==f)){
            var verify=new Candidates(limit,0,visible:visible);
            foreach(string d in safe)Collect(d,generation,otherRoots,blocked,verify,default);
            if(disposed||Revision!=generation)return null;
            if(verify.Complete&&blocked.Count==0){
                lock(gate){
                    if(disposed||Revision!=generation)return null;
                    Renamed=moved;
                }
                return visible;
            }
            verify.Replay();probe=verify;
        }
        Dictionary<long,MediaFile> map=null;
        Dictionary<string,MediaFile> next=null;
        List<MediaFile> result=null;
        Candidate after=default;
        bool sent=false;
        var key=new byte[KeySize];
        using(var hash=SHA256.Create())
        while(!disposed&&Revision==generation){
            var page=probe??new Candidates(limit,current.Count,saved:current.Count>=ProbeLimit?current:null);
            if(probe==null)foreach(string d in safe)Collect(d,generation,otherRoots,blocked,page,after);
            probe=null;
            if(disposed||Revision!=generation)return null;
            page.rows.Sort();
            if(result==null){
                // Size both lookups from the actual first batch. A cold library
                // doesn't need a ladder of progressively larger hash tables.
                int capacity=Math.Min(limit,Math.Max(32,page.rows.Count));
                result=new List<MediaFile>(capacity);
                if(!force&&!page.more&&touched==null&&blocked.Count==0&&current.Count>=ProbeLimit&&
                   page.rows.Count==current.Count&&previous.Count==current.Count&&ReuseIndex(page.rows,current,result,initial)){
                    map=previous;next=current;
                    // Only fresh, unpublished maps loaded from disk reach this
                    // branch with a probe. The warm path stays untouched.
                    if(brief!=null){
                        for(int i=0;i<result.Count;i++){
                            var file=FromProbe(result[i],brief);
                            if(file!=result[i])result[i]=map[file.Id]=next[file.Path]=file;
                        }
                    }
#if PREVIEW_TEST
                    Interlocked.Increment(ref ReuseCount);
#endif
                    break;
                }
                map=new Dictionary<long,MediaFile>(capacity);
                next=new Dictionary<string,MediaFile>(capacity,StringComparer.OrdinalIgnoreCase);
            }
            // Keep recent, cached, multi-root, watcher and overflow scans serial.
            bool cold=initial&&recent==null&&current.Count==0&&touched==null&&!force&&
                after.path==null&&!page.more&&page.rows.Count>=ProbeLimit&&safe.Length==1&&blocked.Count==0;
            long start=0,cpu=-1;
            MediaFile[] block=null;
            int first=-1;
            for(int row=0;row<page.rows.Count;row++){
                var entry=page.rows[row];
                if(disposed||Revision!=generation)return null;
                if(result.Count>=limit){limited=true;break;}
                if(cold&&row==RecentLimit){start=Stopwatch.GetTimestamp();cpu=CpuTicks();}
                if(cold&&row==2*RecentLimit&&result.Count>=RecentLimit&&SlowLocalReads(root,start,cpu))
                    block=new MediaFile[64];
                string path=entry.path;
                if(next.ContainsKey(path))continue;
                try{
                    if(force||(touched!=null&&touched.Contains(path))||!current.TryGetValue(path,out var f)||f.Path!=path||
                        f.Length!=entry.size||f.Version!=entry.written||f.Created!=entry.created||(!initial&&f.Root!=entry.root)){
                        if(block!=null){
                            if(first<0||row-first>=block.Length){
                                first=row;
                                InspectBlock(page.rows,first,block,generation);
                                if(disposed||Revision!=generation)return null;
                            }
                            f=block[row-first];
                        }else f=Inspect(entry,hash,key);
                        if(f==null)continue;
                        changed=true;
                    }else if(initial)f.Root=entry.root;
                    if(brief!=null)f=FromProbe(f,brief);
                    if(map.ContainsKey(f.Id))continue;
                    map.Add(f.Id,f);next.Add(f.Path,f);result.Add(f);
                    if(previous.TryGetValue(f.Id,out var old)&&old.Path!=path)moved[f.Id]=old.Path;
                    if(!sent&&partial!=null&&initial&&result.Count==RecentLimit&&current.Count<RecentLimit){
                        // Do not replace an already visible equivalent first
                        // page (and its journal rows) just to show it again.
                        if(brief!=null&&result.All(item=>brief.TryGetValue(item.Id,out var oldItem)&&oldItem==item))continue;
                        sent=true;
                        lock(gate){
                            if(disposed||Revision!=generation)return null;
                            items=new Dictionary<long,MediaFile>(map);
                            paths=new Dictionary<string,MediaFile>(next,StringComparer.OrdinalIgnoreCase);
                        }
                        partial(new List<MediaFile>(result));
                    }
                }catch(IOException){}catch(UnauthorizedAccessException){}catch(ArgumentException){}catch(ExternalException){}
            }
            if(!page.more)break;
            if(result.Count>=limit){limited=true;break;}
            after=page.rows[page.rows.Count-1];
        }
        if(result==null)return null;
        changed|=result.Count!=current.Count;
        lock(gate){
            if(disposed||Revision!=generation)return null;
            var offline=dirs.Where(blocked.Contains).ToArray();
            changed|=!Offline.SequenceEqual(offline)||Limited!=limited;
            if(ticket==watcherTicket){dirty.Clear();refreshAll=false;}
            Offline=offline;Limited=limited;items=map;paths=next;Renamed=moved;indexed=true;RecentOnly=false;
        }
        if(changed)WriteIndex(root,next,generation);
        changed|=initial;
        return result;
    }
 }
}
