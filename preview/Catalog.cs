using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.Win32.SafeHandles;

namespace ShareYPreview {
 internal class MediaFile {
    internal string Path,Root,Type,Mime;
    internal long Id,Length,Version,Created;
    internal int Width,Height,Orientation=1;
    internal int DisplayWidth=>Orientation>=5?Height:Width;
    internal int DisplayHeight=>Orientation>=5?Width:Height;
    internal DateTime Modified;
    internal void SetFormat(){
        const StringComparison cmp=StringComparison.OrdinalIgnoreCase;
        Type=Path.EndsWith(".mp4",cmp)?"mp4":Path.EndsWith(".gif",cmp)?"gif":null;
        Mime=Type=="mp4"?"video/mp4":Type=="gif"?"image/gif":Path.EndsWith(".png",cmp)?"image/png":"image/jpeg";
    }
    internal TimeSpan Duration;
    private static uint BE(byte[] bytes,int at){
        return ((uint)bytes[at]<<24)|((uint)bytes[at+1]<<16)|((uint)bytes[at+2]<<8)|bytes[at+3];
    }
    private static long Big(byte[] b,int at)=>((long)BE(b,at)<<32)|BE(b,at+4);
    // ShareY publishes a single take as a fragmented MP4 with an empty mvhd.
    // Read only the last indexed video fragment. Each recording has one video
    // track first, one trun per fragment, at most 60 frames between keyframes.
    private static TimeSpan RecordedTime(Stream s,uint track,uint clock){
        var b=new byte[1024];
        int budget=32;
        bool Read(long pos,long end,int n){
            if(pos<0||n<0||n>b.Length||pos>end-n)return false;
            s.Position=pos;
            for(int have=0;have<n;){
                int got=s.Read(b,have,n-have);
                if(got==0)return false;
                have+=got;
            }
            return true;
        }
        bool Box(ref long p,long end,string type,out long next){
            next=0;
            while(--budget>=0&&Read(p,end,8)){
                uint n=BE(b,0);
                if(n<8||n>end-p)return false;
                next=p+n;
                if(Encoding.ASCII.GetString(b,4,4)==type){p+=8;return true;}
                p=next;
            }
            return false;
        }
        long tail=s.Length-16;
        if(!Read(tail,s.Length,16)||BE(b,0)!=16||Encoding.ASCII.GetString(b,4,4)!="mfro"||BE(b,8)!=0)return default;
        long size=BE(b,12),index=s.Length-size;
        if(!Read(index,tail,8)||BE(b,0)!=size||Encoding.ASCII.GetString(b,4,4)!="mfra")return default;
        // FFmpeg writes version 1 tfra entries with 64-bit time and offset,
        // followed by three one-byte indices. Do not read the whole table.
        long at=index+8;
        if(!Box(ref at,tail,"tfra",out long end)||!Read(at,end,16)||BE(b,0)!=0x01000000||
           BE(b,4)!=track||BE(b,8)!=0||BE(b,12)==0||BE(b,12)*19L!=end-at-16||!Read(end-19,end,19))return default;
        long time=Big(b,0),pos=Big(b,8),max=clock*604800L;
        if(time<0||time>=max||pos<8||pos>=index||b[16]!=1||b[17]!=1||b[18]!=1)return default;
        if(!Box(ref pos,index,"moof",out long frag)||!Box(ref pos,frag,"traf",out long part)||
           !Box(ref pos,part,"tfhd",out long head)||!Read(pos,head,12)||BE(b,0)!=0x20038||BE(b,4)!=track)return default;
        uint step=BE(b,8);
        pos=head;
        if(!Box(ref pos,part,"tfdt",out long stamp)||!Read(pos,stamp,12)||BE(b,0)!=0x01000000||Big(b,4)!=time)return default;
        pos=stamp;
        if(!Box(ref pos,part,"trun",out long run)||run!=part||run-pos<16||run-pos>b.Length||!Read(pos,run,(int)(run-pos)))return default;
        uint flags=BE(b,0),count=BE(b,4);
        if((flags&~0x305u)!=0||(flags&5)!=5||count==0||count>60)return default;
        int stride=((flags&0x100)!=0?4:0)+((flags&0x200)!=0?4:0);
        if(run-pos!=16+count*stride)return default;
        for(int i=0;i<count;i++){
            uint duration=(flags&0x100)!=0?BE(b,16+i*stride):step;
            if(duration==0||(time+=duration)>=max)return default;
        }
        return TimeSpan.FromSeconds((double)time/clock);
    }
    private void Atoms(BinaryReader read,long end,int depth,ref int budget,ref (uint id,uint clock) video,uint track=0){
        Stream s=read.BaseStream;
        while(s.Position<=end-8&&--budget>=0){
            long start=s.Position;
            byte[] b=read.ReadBytes(8);if(b.Length<8)return;
            long length=BE(b,0);string atom=Encoding.ASCII.GetString(b,4,4);
            if(length==1){var more=read.ReadBytes(8);if(more.Length<8)return;length=Big(more,0);}
            if(length<s.Position-start||length>end-start)return;
            long next=start+length;
            if(depth==0&&atom=="moof"&&video.clock!=0)return;
            if(depth<3&&(atom=="moov"||atom=="trak"||(atom=="mdia"&&track!=0)))
                Atoms(read,next,depth+1,ref budget,ref video,atom=="mdia"?track:0);
            else if(atom=="mdhd"&&track!=0&&video.id==0){
                var data=read.ReadBytes((int)Math.Min(24,next-s.Position));
                if(data.Length==24&&data[0]<=1)video=(track,BE(data,data[0]==1?20:12));
            }
            else if(atom=="mvhd"||atom=="tkhd"){
                var data=read.ReadBytes((int)Math.Min(128,next-s.Position));
                if(data.Length>=32){
                    bool wide=data[0]==1;
                    if(atom=="mvhd"){
                        uint clock=BE(data,wide?20:12);
                        long t=wide?Big(data,24):BE(data,16);
                        if(clock>0&&t>0&&t/clock<604800)Duration=TimeSpan.FromSeconds((double)t/clock);
                    }else{
                        int offset=wide?88:76;
                        if(data.Length>=offset+8){
                            int w=(int)(BE(data,offset)>>16),h=(int)(BE(data,offset+4)>>16);
                            if(w>0&&h>0&&Width==0&&Height==0){
                                // FFmpeg rotates video before scaling to a thumbnail. Read
                                // the quarter-turn from the first track, mirrors included.
                                int m=offset-36;
                                bool Unit(uint value)=>value==0x10000u||value==0xffff0000u;
                                bool swap=BE(data,m)==0&&BE(data,m+16)==0&&Unit(BE(data,m+4))&&Unit(BE(data,m+12));
                                Width=swap?h:w;Height=swap?w:h;
                                if(Duration.Ticks==0)track=BE(data,wide?20:12);
                            }
                        }
                    }
                }
            }
            s.Position=next;
        }
    }
    // GIF frame delays can be read without decompressing the animation.
    private void GifDuration(FileStream s,byte[] header){
        if(Length>32*1024*1024||Width*(long)Height>16000000)return;
        long Palette(int packed)=>(packed&128)==0?0:3L<<(1+(packed&7));
        s.Position=13+Palette(header[10]);
        int remaining=131072,frames=0,delay=1;long total=0;
        while(s.Position<s.Length&&--remaining>0){
            int kind=s.ReadByte();
            if(kind==59){
                if(frames>1&&total<60480000)Duration=TimeSpan.FromMilliseconds(10*total);
                return;
            }
            if(kind==0x21){
                int extension=s.ReadByte();
                if(extension==0xf9){
                    if(s.ReadByte()!=4)return;
                    s.ReadByte();
                    int lo=s.ReadByte(),hi=s.ReadByte();
                    if(hi<0)return;
                    delay=Math.Max(1,lo+256*hi);
                    s.ReadByte();
                }
            }else if(kind==0x2c){
                if(s.Length-s.Position<10)return;
                s.Position+=8;
                int flags=s.ReadByte();
                s.Position+=Palette(flags)+1;
                frames++;total+=delay;delay=1;
            }else return;
            int n;
            while((n=s.ReadByte())>0){
                if(--remaining<1||n>s.Length-s.Position)return;
                s.Position+=n;
            }
            if(n<0)return;
        }
    }
    internal void ReadHeader(FileStream s){
        if(Type=="mp4"){
            (uint id,uint clock) video=default;
            using(var r=new BinaryReader(s,Encoding.ASCII,true)){int budget=256;Atoms(r,s.Length,0,ref budget,ref video);}
            if(Duration.Ticks==0&&video.id!=0&&video.clock!=0)Duration=RecordedTime(s,video.id,video.clock);
            return;
        }
        byte[] h=new byte[26];
        if(s.Read(h,0,h.Length)!=h.Length)return;
        if(h[0]=='G'&&h[1]=='I'&&h[2]=='F'&&h[3]=='8'&&(h[4]=='7'||h[4]=='9')&&h[5]=='a'){
            Width=h[6]+256*h[7];Height=h[8]+256*h[9];
            GifDuration(s,h);
        }
    }
    private bool SamePath(){
        try{
            var file=new FileInfo(Path);
            if(!file.Exists||file.Length!=Length||file.LastWriteTimeUtc.Ticks!=Version||
               (file.Attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)return false;
            for(var d=file.Directory;d!=null;d=d.Parent){
                if((d.Attributes&FileAttributes.ReparsePoint)!=0)return false;
                if(d.FullName.TrimEnd('\\').Equals(Root.TrimEnd('\\'),StringComparison.OrdinalIgnoreCase))return true;
            }
        }catch{}
        return false;
    }
    internal bool SameFile(){
        try{using(Open())return true;}
        catch(IOException){return false;}catch(UnauthorizedAccessException){return false;}
    }
    internal FileStream Open(FileShare sharing=FileShare.ReadWrite|FileShare.Delete){
        if(Id<=0||!SamePath())throw new FileNotFoundException();
        var stream=new FileStream(Path,FileMode.Open,FileAccess.Read,sharing);
        try{
            if(stream.Length!=Length||!Catalog.Matches(stream,this))throw new FileNotFoundException();
            return stream;
        }catch{stream.Dispose();throw;}
    }
 }

 internal sealed partial class Catalog : IDisposable {
    private readonly object gate=new object();
    private Dictionary<long,MediaFile> items=new Dictionary<long,MediaFile>();
    private Dictionary<string,MediaFile> paths=new Dictionary<string,MediaFile>(StringComparer.OrdinalIgnoreCase);
    private volatile bool disposed;
    internal string Root {get;private set;}
    internal const int MaxFiles=50000;
#if PREVIEW_TEST
    internal int TestLimit=MaxFiles,ReleaseLimit=4096;
    private int ScanLimit=>Program.Quiet?TestLimit:MaxFiles;
#else
    private const int ReleaseLimit=4096;
    private int ScanLimit=>MaxFiles;
#endif
    internal bool Limited;
    internal string[] Archives=Array.Empty<string>();
    internal string[] Offline=Array.Empty<string>();
    private int revision;
    internal int Revision=>Volatile.Read(ref revision);
    internal Dictionary<long,string> Renamed=new Dictionary<long,string>();
    internal MediaFile Find(long id){lock(gate)return items.TryGetValue(id,out var f)?f:null;}
    internal MediaFile Find(string path){lock(gate)return path!=null&&paths.TryGetValue(path,out var f)?f:null;}
    internal static bool Eligible(string name){
        if(string.IsNullOrEmpty(name)||name.Length<5)return false;
        const StringComparison cmp=StringComparison.OrdinalIgnoreCase;
        return name.EndsWith(".png",cmp)||name.EndsWith(".jpg",cmp)||name.EndsWith(".jpeg",cmp)||
               name.EndsWith(".gif",cmp)||name.EndsWith(".mp4",cmp);
    }
    [StructLayout(LayoutKind.Sequential)]
    struct Info {public uint attributes,cLo,cHi,aLo,aHi,wLo,wHi,serial,sizeHigh,sizeLow,links,idxHigh,idxLow;}
    [DllImport("kernel32.dll",SetLastError=true)]private static extern bool GetFileInformationByHandle(SafeFileHandle file,out Info data);
    internal static (uint volume,ulong item,ulong written,uint bytes) IndexStamp(FileStream file){
        if(!GetFileInformationByHandle(file.SafeFileHandle,out var info)||info.sizeHigh!=0||
           (info.attributes&(uint)(FileAttributes.Directory|FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)
            throw new InvalidDataException();
        return (info.serial,((ulong)info.idxHigh<<32)|info.idxLow,((ulong)info.wHi<<32)|info.wLo,info.sizeLow);
    }
    private static readonly object matchGate=new object();
    private static SHA256 matchHash;
    internal static bool Matches(FileStream stream,MediaFile file){
        if(!GetFileInformationByHandle(stream.SafeFileHandle,out var data)||
           (data.attributes&(uint)(FileAttributes.Directory|FileAttributes.ReparsePoint|FileAttributes.Offline))!=0||
           DateTime.FromFileTimeUtc(((long)data.wHi<<32)|data.wLo).Ticks!=file.Version)return false;
        lock(matchGate){
            if(matchHash==null)matchHash=SHA256.Create();
            return Identity(data,file.Path,matchHash)==file.Id;
        }
    }
    internal static long Identity(FileStream stream,string path,SHA256 hash){
        if(!GetFileInformationByHandle(stream.SafeFileHandle,out var f))throw new IOException();
        return Identity(f,path,hash);
    }
    // Exactly the old "volume/indexLow/indexHigh/creationLow/creationHigh"
    // UTF-8 key. Avoid boxing 5 integers and allocating 7 strings per file.
    private const int KeySize=5*10+4;
    private static int Prepend(byte[] dest,int end,uint value){
        do{dest[--end]=(byte)('0'+value%10);value/=10;}while(value!=0);
        return end;
    }
    private static long Identity(Info f,string path,SHA256 hash,byte[] key=null){
        byte[] bytes;
        if(f.links<=1&&(f.idxLow|f.idxHigh)!=0){
            if(key==null)key=new byte[KeySize];
            int start=Prepend(key,KeySize,f.cHi);
            key[--start]=(byte)'/';start=Prepend(key,start,f.cLo);
            key[--start]=(byte)'/';start=Prepend(key,start,f.idxHigh);
            key[--start]=(byte)'/';start=Prepend(key,start,f.idxLow);
            key[--start]=(byte)'/';start=Prepend(key,start,f.serial);
            bytes=hash.ComputeHash(key,start,KeySize-start);
        }else bytes=hash.ComputeHash(Encoding.UTF8.GetBytes(path.ToUpperInvariant()));
        return (BitConverter.ToInt64(bytes,0)&0xFFFFFFFFFFFFFL)+1;
    }
    internal void ChangeFolder(string root,string[] archives=null,bool clearIndex=false){
        lock(gate){
            Interlocked.Increment(ref revision);
            Archives=archives??Array.Empty<string>();Offline=Array.Empty<string>();
            dirty.Clear();refreshAll=false;indexed=false;RecentOnly=false;
            Renamed.Clear();Limited=false;
            Root=Path.GetFullPath(root);items=new Dictionary<long,MediaFile>();
            paths=new Dictionary<string,MediaFile>(StringComparer.OrdinalIgnoreCase);
            if(clearIndex)try{File.Delete(indexFile);}catch(IOException){}catch(UnauthorizedAccessException){}
        }
    }
    // Only metadata, never image bytes. Treat it as a hint. The filesystem
    // remains authoritative and is checked again on every user action.
    private readonly string indexFile;
    internal Catalog(){indexFile=Path.Combine(Program.Profile,"Gallery.index");}
#if PREVIEW_TEST
    internal Catalog(string temporaryIndex){if(!Program.Quiet)throw new InvalidOperationException();indexFile=temporaryIndex;}
    internal int ScanCount,ReuseCount;
    internal Action AfterSnapshot {get;set;}
#endif
    // BinaryWriter.Write(string) uses a 7-bit UTF-8 byte count. A legal
    // MAX_PATH value needs at most two bytes for that count. Reject corrupt
    // lengths before they can grow a StringBuilder by the size of the index.
    private static readonly UTF8Encoding IndexEncoding=new UTF8Encoding(false,true);
    private static string IndexPath(BinaryReader reader,byte[] buffer){
        int n=reader.ReadByte();
        if(n>=128){
            int hi=reader.ReadByte();
            if(hi==0||hi>=128)throw new InvalidDataException();
            n=(n&127)|(hi<<7);
        }
        if(n<1||n>buffer.Length)throw new InvalidDataException();
        int read=0;
        while(read<n){
            int got=reader.Read(buffer,read,n-read);
            if(got<=0)throw new EndOfStreamException();
            read+=got;
        }
        var path=IndexEncoding.GetString(buffer,0,n);
        if(path.Length>=260||path.IndexOf('\0')>=0)throw new InvalidDataException();
        return path;
    }
    private Dictionary<string,MediaFile> ReadIndex(string root){
        var cache=new Dictionary<string,MediaFile>(StringComparer.OrdinalIgnoreCase);
        try{
            var saved=new FileInfo(indexFile);
            if(!saved.Exists||saved.Length>42000000||(saved.Attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)return cache;
            using(var s=new BinaryReader(File.OpenRead(indexFile))){
                var buffer=new byte[3*259];
                int format=s.ReadInt32();
                if(s.BaseStream.Length!=saved.Length||(format!=3&&format!=4)||IndexPath(s,buffer)!=root)return cache;
                int count=s.ReadInt32();if(count<0||count>MaxFiles||count*50L>saved.Length)return cache;
                cache=new Dictionary<string,MediaFile>(count,StringComparer.OrdinalIgnoreCase);
                for(int i=0;i<count;i++){
                    var path=IndexPath(s,buffer);
                    long id=s.ReadInt64(),size=s.ReadInt64(),version=s.ReadInt64(),created=s.ReadInt64();
                    int w=s.ReadInt32(),h=s.ReadInt32();
                    long ticks=s.ReadInt64();int orientation=s.ReadByte();
                    if(id<1||id>4503599627370496L||size<=0||w<0||h<0||
                       ticks<0||ticks>TimeSpan.TicksPerDay*7||orientation<1||orientation>8||!Eligible(path)||
                       ((w==0||h==0)&&!path.EndsWith(".mp4",StringComparison.OrdinalIgnoreCase)))continue;
                    var f=new MediaFile{
                        Id=id,Created=created,Path=path,Length=size,Modified=new DateTime(version,DateTimeKind.Utc).ToLocalTime(),Version=version,
                        Width=w,Height=h,Orientation=orientation,Duration=TimeSpan.FromTicks(ticks)};
                    f.SetFormat();
                    // Version 3 lacks rotation metadata and single-take durations.
                    // Reinspect MP4 entries once and keep all other formats cached.
                    if(format==3&&f.Type=="mp4")continue;
                    cache[path]=f;
                }
            }
        }catch(Exception){return new Dictionary<string,MediaFile>(StringComparer.OrdinalIgnoreCase);}
        return cache;
    }
    private void WriteIndex(string root,Dictionary<string,MediaFile> snapshot,int generation){
        try{
            string draft=indexFile+"."+Guid.NewGuid().ToString("N")+".part";
            try{
            using(var s=new BinaryWriter(new FileStream(draft,FileMode.CreateNew,FileAccess.Write,FileShare.None))){
                s.Write(4);s.Write(root);s.Write(snapshot.Count);
                foreach(var f in snapshot.Values){
                    if(generation!=Revision||disposed)return;
                    s.Write(f.Path);s.Write(f.Id);s.Write(f.Length);s.Write(f.Version);s.Write(f.Created);
                    s.Write(f.Width);s.Write(f.Height);s.Write(f.Duration.Ticks);s.Write((byte)f.Orientation);
                }
            }
            lock(gate){
                if(generation!=Revision||disposed){File.Delete(draft);return;}
                if(File.Exists(indexFile))File.Replace(draft,indexFile,null);else File.Move(draft,indexFile);
            }
            }finally{if(File.Exists(draft))File.Delete(draft);}
        }catch(IOException){}catch(UnauthorizedAccessException){}
    }
    internal string Rename(MediaFile file,string name){
        name=(name??"").Trim();
        string stem=Path.GetFileNameWithoutExtension(name);
        if(string.IsNullOrWhiteSpace(stem)||stem.Length>160||stem.EndsWith(".")||stem.EndsWith(" ")||
            name.IndexOfAny(Path.GetInvalidFileNameChars())>=0||
            Regex.IsMatch(stem,@"^(con|prn|aux|nul|com\d|lpt\d)(\.|$)",RegexOptions.IgnoreCase)||
            !string.Equals(Path.GetExtension(name),Path.GetExtension(file.Path),StringComparison.Ordinal))
            throw new ApplicationException("Недопустимое имя файла.");
        if(!file.SameFile())throw new FileNotFoundException();
        string target=Path.Combine(Path.GetDirectoryName(file.Path),name);
        if(target==file.Path)return target;
        if(target.Length>=260)throw new ApplicationException("Слишком длинный путь к файлу.");
        if(File.Exists(target)&&!file.Path.Equals(target,StringComparison.OrdinalIgnoreCase))
            throw new ApplicationException("В этой папке уже есть файл с таким именем.");
        File.Move(file.Path,target);
        return target;
    }
    internal static string SaveCopy(string directory,string stem,byte[] data){
        Directory.CreateDirectory(directory);
        if((File.GetAttributes(directory)&FileAttributes.ReparsePoint)!=0)throw new IOException();
        string temp=Path.Combine(directory,".sharey-"+Guid.NewGuid().ToString("N")+".tmp");
        bool owned=false;
        try{
            using(var stream=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                owned=true;
                stream.Write(data,0,data.Length);
            }
            for(int i=1;i<=999;i++){
                string suffix=(i==1?"":" ("+i+")")+".png";
                int length=Math.Min(stem.Length,Math.Min(164,257-directory.Length-suffix.Length));
                if(length<1)throw new PathTooLongException();
                string target=Path.Combine(directory,stem.Substring(0,length)+suffix);
                if(File.Exists(target))continue;
                try{File.Move(temp,target);owned=false;return target;}
                catch(IOException)when(File.Exists(target)){}
            }
            throw new IOException();
        }finally{if(owned&&File.Exists(temp))File.Delete(temp);}
    }
    internal bool Suspend(){
        lock(gate){
            Interlocked.Increment(ref revision);
            if(items.Count<=ReleaseLimit&&!disposed)return false;
            items=new Dictionary<long,MediaFile>();
            paths=new Dictionary<string,MediaFile>(StringComparer.OrdinalIgnoreCase);
            Renamed.Clear();indexed=false;
            if(disposed)dirty.Clear();
            return true;
        }
    }
    public void Dispose(){disposed=true;Suspend();}
 }
}
