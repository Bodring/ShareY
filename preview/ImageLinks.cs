using System;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;

namespace ShareYPreview {
 // Persist just a pair of identities for the PNG. No paths, thumbnails or
 // content are embedded in exported files. Only read on a context action.
 internal static class ImageLinks {
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode)]
    private static extern int GetPrivateProfileInt(string section,string key,int fallback,string file);
    private static readonly string Folder=Path.Combine(Program.Profile,"Edits");
    internal static string Record(long copy)=>Path.Combine(Folder,copy.ToString("X",CultureInfo.InvariantCulture)+".txt");
    private static bool Ready()=>Directory.Exists(Folder)&&(File.GetAttributes(Folder)&(FileAttributes.ReparsePoint|FileAttributes.Offline))==0;
    internal static void Save(long source,long version,string path){
        try{
            if(source<1||version<1||string.IsNullOrEmpty(path)||!path.EndsWith(".png",StringComparison.OrdinalIgnoreCase)||
                !GalleryProfile.LocalDirectory(Path.GetDirectoryName(path))||
                GetPrivateProfileInt("Lite","ShowRecent",0,Path.Combine(Program.Profile,"settings.ini"))!=1)return;
            using(var file=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read)){
                var info=Catalog.IndexStamp(file);
                if(info.bytes<33||file.ReadByte()!=137||file.ReadByte()!=80||file.ReadByte()!=78||file.ReadByte()!=71)return;
                long target;
                using(var sha=SHA256.Create())target=Catalog.Identity(file,path,sha);
                if(target==source)return;
                var ticks=DateTime.FromFileTimeUtc((long)info.written).Ticks;
                Directory.CreateDirectory(Folder);
                if(!Ready())return;
                GalleryProfile.Atomic(Record(target),string.Format(CultureInfo.InvariantCulture,
                    "ShareY.Edit.1 {0:X} {1:X} {2:X} {3:X}",target,ticks,source,version),Encoding.ASCII);
            }
        }catch(Exception e){Program.Log(e);} // The user's export already succeeded.
    }
    internal static MediaFile Original(Catalog catalog,MediaFile copy){
        if(copy==null||copy.Id<=0||copy.Type!=null||catalog.Find(copy.Id)!=copy)return null;
        try{
            if(!Ready())return null;
            string row=GalleryProfile.ReadSafe(Record(copy.Id),Encoding.ASCII,128);
            if(row==null)return null;
            var parts=row.Split(' ');
            long Field(int i)=>long.Parse(parts[i],NumberStyles.AllowHexSpecifier,CultureInfo.InvariantCulture);
            if(parts.Length!=5||parts[0]!="ShareY.Edit.1"||Field(1)!=copy.Id||Field(2)!=copy.Version)return null;
            var source=catalog.Find(Field(3));
            return source!=null&&source!=copy&&source.Type==null&&source.Version==Field(4)&&
                source.SameFile()&&copy.SameFile()?source:null;
        }catch(Exception){return null;}
    }
 }
}
