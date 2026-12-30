using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Windows.Forms;

namespace ShareYPreview {
 // Single canonical index consumed by history.h and CaptureLedger.h.
 // Album numbers stay fixed, including gaps. Never reconstruct the index from
 // the currently visible files: removable archives may be offline.
 internal sealed class GalleryProfile {
    internal static readonly string FileName=Path.Combine(Program.Profile,"gallery-v1.txt");
    internal readonly SortedDictionary<int,string> Sources=new SortedDictionary<int,string>();
    internal readonly SortedDictionary<int,string> Albums=new SortedDictionary<int,string>();
    private Dictionary<string,int> tags;
    internal Dictionary<string,int> Tags {get{EnsureTags();return tags;}}
    private string path=FileName;
    private byte[] original;
    private (uint volume,ulong item,ulong written,uint bytes)? stamp;
    private bool readOnly,deferred;
    private const int MaxBytes=64*1024*1024;
#if PREVIEW_TEST
    internal bool TagsDeferred=>deferred;
    internal static GalleryProfile UnreadableFixture()=>new GalleryProfile{Damaged=true};
#endif
    internal bool Damaged {get;private set;}
    private static readonly UTF8Encoding Utf8=new UTF8Encoding(true,true);
    internal static string ReadSafe(string name,Encoding format,int max){
        FileInfo f=new FileInfo(name);
        if(!f.Exists)return null;
        if(f.Length>max||(f.Attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)throw new InvalidDataException();
        return File.ReadAllText(name,format);
    }
    private static FileStream Input(string file,bool hold=false){
        FileAttributes attributes;
        try{attributes=File.GetAttributes(file);}
        catch(FileNotFoundException){return null;}
        if((attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline|FileAttributes.Device|FileAttributes.Directory))!=0)throw new InvalidDataException();
        var stream=new FileStream(file,FileMode.Open,FileAccess.Read,hold?FileShare.Read:FileShare.Read|FileShare.Delete,16384,FileOptions.SequentialScan);
        try{if(stream.Length>MaxBytes)throw new InvalidDataException();return stream;}
        catch{stream.Dispose();throw;}
    }
    private static byte[] Digest(Stream stream){
        if(stream==null)return null;
        stream.Position=0;
        using(var sha=SHA256.Create())return sha.ComputeHash(stream);
    }
    private static bool Equal(byte[] a,byte[] b)=>a==b||a!=null&&b!=null&&a.SequenceEqual(b);
    // Configuration notifications can arrive after every click. A view can be
    // reused while the same file, timestamp and length remain in place. An edit
    // always reads a fresh, validated index and checks content before commit.
    internal static GalleryProfile View(GalleryProfile previous)=>ReadIndex(FileName,previous,true);
    internal static GalleryProfile Load()=>ReadIndex(FileName,null,false);
    internal static GalleryProfile Load(GalleryProfile expected)=>ReadIndex(FileName,expected,false);
#if PREVIEW_TEST
    internal static GalleryProfile Fixture(string file,bool view,GalleryProfile previous=null){
        if(!Program.Quiet||!Path.GetFullPath(file).StartsWith(Program.Profile+"\\Media-",StringComparison.OrdinalIgnoreCase))throw new InvalidOperationException();
        return ReadIndex(file,previous,view);
    }
#endif
    private static GalleryProfile ReadIndex(string file,GalleryProfile previous,bool view){
        try{
            using(var input=Input(file)){
                var p=new GalleryProfile{path=file,readOnly=view};
                if(input!=null)p.stamp=Catalog.IndexStamp(input);
                if(view&&previous!=null&&!previous.Damaged&&previous.path==file&&previous.stamp.Equals(p.stamp))return previous;
                if(input==null){
                    // An empty first install is valid. A vanishing index while
                    // the gallery is open must not silently drop its marks.
                    if(previous!=null&&previous.path==file&&(previous.stamp.HasValue||previous.Damaged))
                        throw new InvalidDataException();
                    return p;
                }
                // No copy of all the raw paths remains in memory. On Capture
                // even a large album needs only its headings and source roots.
                if(!view){p.original=Digest(input);input.Position=0;}
                p.ReadRows(input,view&&input.Length>65536);
                return p;
            }
        }catch(Exception e){Program.Log(e);return new GalleryProfile{path=file,Damaged=true};}
    }
    private void EnsureTags(){
        if(deferred){
            deferred=false;
            try{
                using(var input=Input(path)){
                    if(input==null||!stamp.Equals(Catalog.IndexStamp(input)))throw new InvalidDataException();
                    var full=new GalleryProfile();
                    full.ReadRows(input,false);
                    tags=full.tags;
                }
            }catch(Exception ex){Damaged=true;Program.Log(ex);}
        }
        if(tags==null)tags=new Dictionary<string,int>(StringComparer.OrdinalIgnoreCase);
    }
    private void ReadRows(FileStream input,bool delay){
        // Read a bounded line at a time. UTF-8 with or without BOM and both LF
        // and CRLF are accepted. A truncated final row is never published.
        var block=new char[4096];var line=new char[292];int length=0;bool header=false;
        using(var reader=new StreamReader(input,Utf8,false,16384,true)){
            int count;
            while((count=reader.Read(block,0,block.Length))>0){
                for(int i=0;i<count;i++){
                    char ch=block[i];
                    if(ch!='\n'){
                        if(ch=='\0'||ch=='\x1a'||length>=line.Length)throw new InvalidDataException();
                        line[length++]=ch;continue;
                    }
                    if(length>0&&line[length-1]=='\r')length--;
                    if(!header){
                        if(new string(line,0,length)!="ShareY.Gallery.1")throw new InvalidDataException();
                        header=true;
                    }else ReadEntry(line,length,delay);
                    length=0;
                }
            }
        }
        if(!header||length!=0)throw new InvalidDataException();
    }
    private void ReadEntry(char[] line,int length,bool delay){
        int n=0,tab=1;
        for(;tab<length&&line[tab]!='\t';tab++){
            int digit=line[tab]-'0';
            if(digit<0||digit>9||n>(int.MaxValue-digit)/10)throw new InvalidDataException();
            n=n*10+digit;
        }
        int size=length-tab-1;
        if(tab<2||size<1||size>=260)throw new InvalidDataException();
        for(int i=tab+1;i<length;i++)if(line[i]=='\t'||line[i]=='\r')throw new InvalidDataException();
        if(delay&&line[0]=='P'&&n>0){deferred=true;return;}
        string value=new string(line,tab+1,size);
        switch(line[0]){
          case 'D' when n>0&&n<12:Sources.Add(n,value);break;
          case 'A' when n<30&&size<44:Albums.Add(n+1,value);break;
          case 'P' when n>0:Tags.Add(value,n);break;
          default:throw new InvalidDataException();
        }
    }
    internal void Writable(){
        if(readOnly)throw new InvalidOperationException();
        if(Damaged)throw new ApplicationException("Не удалось прочитать список подборок. Исходный список сохранён без изменений.");
    }
    // The warning names the favorites in this snapshot. Verify it again
    // after confirmation, and exclude writers while the batch is running.
    internal FileStream HoldConfirmed(){
        Writable();
        var current=Input(path,true);
        try{
            if(!Equal(Digest(current),original))throw new ApplicationException("Подборки изменились в другом окне. Повторите действие.");
            return current;
        }catch{current?.Dispose();throw;}
    }
    internal static void Atomic(string path,string value,Encoding encoding){
        string tmp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{
            File.WriteAllText(tmp,value,encoding);
            if(File.Exists(path))File.Replace(tmp,path,null);else File.Move(tmp,path);
        }finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
    // A gallery edit can advance an existing binding but must never adopt a
    // foreign queue. Leave a distinct pending state if publication is interrupted.
    private Action<bool> PrepareRetention(byte[] next){
        if(path!=FileName||original==null)return null;
        using(var q=Input(Path.Combine(Program.Profile,"captures-v1.bin")))
            if(q==null||q.Length<=8)return null;
        string marker=Path.Combine(Program.Profile,"captures-v1.sha256");
        var old=new byte[40];
        using(var current=Input(marker)){
            if(current==null||current.Length!=old.Length)return null;
            if(current.Read(old,0,old.Length)!=old.Length)throw new EndOfStreamException();
        }
        if(Encoding.ASCII.GetString(old,0,8)!="SYGAL001")return null;
        for(int i=0;i<32;i++)if(old[i+8]!=original[i])return null;
        var pending=(byte[])old.Clone();
        Encoding.ASCII.GetBytes("SYTMP001",0,8,pending,0);
        void Replace(byte[] expected,byte[] value){
            using(var current=Input(marker)){
                var check=new byte[40];
                if(current==null||current.Length!=40||current.Read(check,0,40)!=40||!Equal(check,expected))
                    throw new ApplicationException("Подборки изменились в другом окне. Повторите действие.");
                string tmp=marker+"."+Guid.NewGuid().ToString("N")+".tmp";
                bool own=false;
                try{
                    using(var output=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                        own=true;output.Write(value,0,value.Length);output.Flush(true);
                    }
                    File.Replace(tmp,marker,null);own=false;
                }finally{if(own)File.Delete(tmp);}
            }
        }
        Replace(old,pending);
        return committed=>{
            try{
                if(committed)Buffer.BlockCopy(next,0,old,8,32);
                else using(var live=Input(path)){if(!Equal(Digest(live),original))return;}
                Replace(pending,old);
            }catch(Exception e){Program.Log(e);}
        };
    }

    internal void Save(){
        Writable();
        string tmp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{
            byte[] digest;
            (uint volume,ulong item,ulong written,uint bytes) newStamp;
            using(var output=new FileStream(tmp,FileMode.CreateNew,FileAccess.ReadWrite,FileShare.None,16384)){
                using(var writer=new StreamWriter(output,Utf8,16384,true)){
                    writer.WriteLine("ShareY.Gallery.1");
                    void Row(char kind,int n,string value){
                        if(string.IsNullOrEmpty(value)||value.Length>=260||value.IndexOfAny(InvalidChars)>=0||
                           kind=='D'&&(n<1||n>11)||kind=='A'&&(n<0||n>=30||value.Length>=44))throw new InvalidDataException();
                        writer.Write(kind);writer.Write(n);writer.Write('\t');writer.WriteLine(value);
                    }
                    foreach(var s in Sources)Row('D',s.Key,s.Value);
                    foreach(var a in Albums)Row('A',a.Key-1,a.Value);
                    if(tags!=null)foreach(var t in tags)if(t.Value>0)Row('P',t.Value,t.Key);
                }
                if(output.Length>MaxBytes)throw new IOException();
                output.Flush(true);
                digest=Digest(output);
                newStamp=Catalog.IndexStamp(output);
            }
            using(var current=Input(path)){
                if(!Equal(Digest(current),original))throw new ApplicationException("Подборки изменились в другом окне. Повторите действие.");
                if(Equal(digest,original))return;
                var finish=PrepareRetention(digest);bool committed=false;
                try{
                    if(current!=null)File.Replace(tmp,path,null);else File.Move(tmp,path);
                    committed=true;
                }finally{finish?.Invoke(committed);}
            }
            original=digest;stamp=newStamp;
        }finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
    private static readonly char[] InvalidChars={'\0','\t','\r','\n','\x1a'};
    internal int Mask(string path)=>Tags.TryGetValue(path,out int mask)?mask:0;
    internal void Relocate(string before,string after){
        if(before==after||!Tags.TryGetValue(before,out int mask))return;
        Tags.Remove(before);
        Tags[after]=Mask(after)|mask;
    }
    internal static string[] Recent(){
        try{
            return (ReadSafe(Path.Combine(Program.Profile,"recent-files.txt"),Encoding.Unicode,8192)??"")
                .Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries)
                .Where(p=>p.Length<260).Distinct(StringComparer.OrdinalIgnoreCase).Take(10).ToArray();
        }catch(IOException){return new string[0];}catch(UnauthorizedAccessException){return new string[0];}catch(InvalidDataException){return new string[0];}
    }
    internal static void RememberRecent(string file){
        if(string.IsNullOrEmpty(file)||file.Length>=260||file.IndexOfAny(InvalidChars)>=0)return;
        try{
            var list=new[]{file}.Concat(Recent()).Distinct(StringComparer.OrdinalIgnoreCase).Take(10);
            Atomic(Path.Combine(Program.Profile,"recent-files.txt"),string.Join("\r\n",list)+"\r\n",Encoding.Unicode);
        }catch(IOException){}catch(UnauthorizedAccessException){}catch(InvalidDataException){}
    }
    internal static void RenameRecent(string before,string after){
        var list=Recent();
        if(!list.Contains(before,StringComparer.OrdinalIgnoreCase))return;
        Atomic(Path.Combine(Program.Profile,"recent-files.txt"),string.Join("\r\n",list.Select(x=>x.Equals(before,StringComparison.OrdinalIgnoreCase)?after:x))+"\r\n",Encoding.Unicode);
    }
    internal static bool LocalDirectory(string path){
        if(string.IsNullOrWhiteSpace(path)||path.Length>245||path.Length<4||path[1]!=':'||path[2]!='\\'||
            path.IndexOfAny(Path.GetInvalidPathChars())>=0||path.Substring(2).Contains(':'))return false;
        try{
            string dir=Path.GetFullPath(path).TrimEnd('\\');
            if(dir.Length<4||dir.Length<path.TrimEnd('\\').Length||
                (dir+"\\").StartsWith(Program.Home,StringComparison.OrdinalIgnoreCase)&&!(Program.Quiet&&dir.StartsWith(Program.Profile+"\\",StringComparison.OrdinalIgnoreCase)))return false;
            var drive=new DriveInfo(dir.Substring(0,3));
            if(!(drive.DriveType==DriveType.Fixed||drive.DriveType==DriveType.Removable||drive.DriveType==DriveType.Ram))return false;
            for(var d=new DirectoryInfo(dir);d!=null;d=d.Parent)
                if(!d.Exists||(d.Attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)return false;
            return true;
        }catch(Exception){return false;}
    }
 }
}
