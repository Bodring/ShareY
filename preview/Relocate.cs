using System;
using System.IO;
using System.Collections.Generic;
using System.Threading.Tasks;
using System.Linq;
using System.Security.Cryptography;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private static int SourceSlot(string path,string primary,GalleryProfile p){
        if(!GalleryProfile.LocalDirectory(path))throw new ApplicationException("Нужна локальная папка без ссылок. Проверьте путь и доступ.");
        bool Within(string dir,string parent)=>(dir.TrimEnd('\\')+"\\").StartsWith(parent.TrimEnd('\\')+"\\",StringComparison.OrdinalIgnoreCase);
        foreach(var root in new[]{primary}.Concat(p.Sources.Values)){
            if(Within(path,root)){
                for(var d=new DirectoryInfo(path);d!=null&&!d.FullName.Equals(root,StringComparison.OrdinalIgnoreCase);d=d.Parent)
                    if(d.Name.StartsWith(".")||(d.Attributes&(FileAttributes.Hidden|FileAttributes.System))!=0)
                        throw new ApplicationException("Выберите видимую папку в галерее.");
                return 0;
            }
            if(Within(root,path))throw new ApplicationException("Выберите папку, которая не содержит корневую папку галереи.");
        }
        int slot=Enumerable.Range(1,11).FirstOrDefault(id=>!p.Sources.ContainsKey(id));
        if(slot==0)throw new ApplicationException("В галерее нет места для новой папки. Выберите подключённую папку.");
        return slot;
    }
    private static long IdentityAt(string path){
        using(var s=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete))
        using(var hash=SHA256.Create())return Catalog.Identity(s,path,hash);
    }
    private static string MoveError(MediaFile f,string path){
        if(!f.SameFile())return "Исходный файл изменён или недоступен";
        if(path.Length>=260)return "Слишком длинный путь";
        if(path.Equals(f.Path,StringComparison.OrdinalIgnoreCase))return "Уже в этой папке";
        if(File.Exists(path)||Directory.Exists(path))return "Имя уже занято";
        return null;
    }
    private static long TransferOriginal(MediaFile f,string dest){
        string path=f.Path;
        if(IdentityAt(path)!=f.Id)throw new ApplicationException("Исходный файл изменился");
        if(Path.GetPathRoot(path).Equals(Path.GetPathRoot(dest),StringComparison.OrdinalIgnoreCase)){
            File.Move(path,dest);return f.Id;
        }
        // Never overwrite a destination. On a second volume keep the original
        // until the complete copy has been closed, flushed and verified.
        string tmp=Path.Combine(Path.GetDirectoryName(dest),".sy-"+Guid.NewGuid().ToString("N").Substring(0,12));
        bool created=false;
        try{
            using(var src=f.Open(FileShare.Read))
            using(var dst=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                created=true;src.CopyTo(dst);dst.Flush(true);
            }
            File.SetLastWriteTimeUtc(tmp,new DateTime(f.Version,DateTimeKind.Utc));
            using(var check=new FileStream(tmp,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete))
            using(var sha=SHA256.Create()){
                using(var src=f.Open(FileShare.Read)){
                    if(src.Length!=f.Length||check.Length!=src.Length||!sha.ComputeHash(src).SequenceEqual(sha.ComputeHash(check)))
                        throw new IOException("Incomplete copy");
                }
                File.Move(tmp,dest);created=false;
                // Compare both handles after the rename. Windows may restore
                // the creation time of a recently reused destination name.
                using(var published=new FileStream(dest,FileMode.Open,FileAccess.Read,FileShare.Read)){
                    long copied=Catalog.Identity(check,dest,sha);
                    if(published.Length!=f.Length||Catalog.Identity(published,dest,sha)!=copied)throw new IOException("Incomplete copy");
                    if(!f.SameFile()||IdentityAt(path)!=f.Id)throw new ApplicationException("Файл изменился. Оригинал и проверенная копия сохранены");
                    try{File.Delete(path);}catch(IOException){throw new ApplicationException("Оригинал занят. Копия сохранена, исходный файл оставлен на месте");}
                    return copied;
                }
            }
        }finally{if(created&&File.Exists(tmp))File.Delete(tmp);}
    }
    private static string RelocateOne(MediaFile file,string destFolder,string root,ref GalleryProfile expected){
        var dest=Path.Combine(destFolder,Path.GetFileName(file.Path));
        var issue=MoveError(file,dest);
        if(issue!=null)throw new ApplicationException(issue);
        var p=GalleryProfile.Load(expected);p.Writable();
        int slot=SourceSlot(destFolder,root,p);
        if(slot>0)p.Sources.Add(slot,destFolder);
        long targetId=TransferOriginal(file,dest);
        CommitMove(file,dest,targetId,p);
        expected=p;return dest;
    }
    private static void CommitMove(MediaFile file,string dest,long targetId,GalleryProfile p){
        try{
            p.Relocate(file.Path,dest);p.Save();
        }catch{
            // Another program may already have reused the destination.
            // Only return the exact object published by this operation.
            try{
                var moved=new MediaFile{Id=targetId,Path=dest,Root=Path.GetDirectoryName(dest),Length=file.Length,Version=file.Version};
                using(moved.Open(FileShare.Read|FileShare.Delete))File.Move(dest,file.Path);
            }
            catch(Exception e){Program.Log(e);throw new ApplicationException("Файл в новой папке. Проверьте связи в подборках");}
            throw new ApplicationException("Не удалось обновить подборки. Файл возвращён");
        }
        try{GalleryProfile.RenameRecent(file.Path,dest);}
        catch(Exception e){Program.Log(e);}
    }
 }
}
