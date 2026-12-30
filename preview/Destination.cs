using System;
using System.Collections.Generic;
using System.IO;
using System.Threading;
using System.Threading.Tasks;
using System.Linq;
namespace ShareYPreview {
 internal sealed partial class Shell {
    // Destination is a write target. This does not grant access for gallery
    // scans or retention, which only accept their own local directory policy.
    private static string NormalizeDestination(string raw){
        string path=raw.Trim().Replace('/','\\');
        if(path.Length>1&&path[0]=='"'&&path[path.Length-1]=='"')path=path.Substring(1,path.Length-2);
        bool unc=path.StartsWith(@"\\",StringComparison.Ordinal);
        string[] parts=path.TrimEnd('\\').Split('\\');
        if(path.Length>214)throw new ApplicationException("Путь длиннее 214 символов. Выберите папку ближе к корню диска.");
        if(path.Length<4||path.IndexOfAny(Path.GetInvalidPathChars())>=0||path.IndexOfAny(new[]{'?','*'})>=0||
           (unc?parts.Length<5||path.Contains(':'):path[1]!=':'||path[2]!='\\'||path.Substring(2).Contains(':')||
           !((path[0]>='A'&&path[0]<='Z')||(path[0]>='a'&&path[0]<='z')))||
           parts.Skip(unc?2:1).Any(x=>x.Length==0||x.EndsWith(".")||x.EndsWith(" ")))
            throw new ApplicationException("Укажите полный путь к папке, включая имя диска или сервера и общую папку.");
        string dir=Path.GetFullPath(path).TrimEnd('\\');
        if(dir.Length>214||dir.Equals(Path.GetPathRoot(dir).TrimEnd('\\'),StringComparison.OrdinalIgnoreCase))
            throw new ApplicationException("Выберите отдельную папку для снимков.");
        if((dir+"\\").StartsWith(Program.Home,StringComparison.OrdinalIgnoreCase)&&
          !(Program.Quiet&&(dir+"\\").StartsWith(Path.Combine(Program.Profile,"QA")+"\\",StringComparison.OrdinalIgnoreCase)))
            throw new ApplicationException("Папка программы и её данные не подходят для сохранения снимков.");
        return dir;
    }
    private static bool InspectDestination(string dir,bool agreed,CancellationToken cancel){
        bool network=dir.StartsWith(@"\\")||new DriveInfo(Path.GetPathRoot(dir)).DriveType==DriveType.Network;
        if(network&&!agreed)return false; // No share access until explicit consent.
#if PREVIEW_TEST
        if(Program.Quiet&&!(dir+"\\").StartsWith(Path.Combine(Program.Profile,"QA")+"\\",StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException();
#endif
        cancel.ThrowIfCancellationRequested();
        for(var d=new DirectoryInfo(dir);d!=null;d=d.Parent){
            if(!d.Exists)throw new ApplicationException("Папка не найдена или недоступна. Проверьте адрес и права доступа.");
            if((d.Attributes&(FileAttributes.Offline|FileAttributes.ReparsePoint))!=0)
                throw new ApplicationException("Выберите доступную папку без ссылок и перенаправлений.");
        }
        if(!network&&!GalleryProfile.LocalDirectory(dir))throw new ApplicationException("Проверьте доступность папки и тип диска.");
        cancel.ThrowIfCancellationRequested();
        // Create a new, anonymous probe only, never replace an existing file.
        string marker=Path.Combine(dir,".sy-"+Guid.NewGuid().ToString("N").Substring(0,16)+".tmp");
        using(var output=new FileStream(marker,FileMode.CreateNew,FileAccess.Write,FileShare.None,1,FileOptions.DeleteOnClose)){
            output.WriteByte(0);output.Flush(true);
        }
        return true;
    }
    private int destinationSerial;
    private async Task SetDestination(Dictionary<string,object> msg){
        int serial=++destinationSerial;
        if(Number(msg,"cancel")==1)return;
        var current=catalog.Root;
        try{
            string path=NormalizeDestination(TextOf(msg,"path"));
            bool agreed=Number(msg,"consent")==1;
            using(var cancel=new CancellationTokenSource()){
                var token=cancel.Token;
                var probe=Task.Run(()=>InspectDestination(path,agreed,token));
                if(await Task.WhenAny(probe,Task.Delay(8500))!=probe){
                    cancel.Cancel();
                    _=probe.ContinueWith(t=>{var ignored=t.Exception;},TaskContinuationOptions.OnlyOnFaulted);
                    throw new ApplicationException("Папка не ответила за 8 секунд. Прежний путь сохранён.");
                }
                bool allowed=await probe;
                if(closing||serial!=destinationSerial)return;
                if(!allowed){Post(new{kind="folderResult",network=true,path});return;}
                if(catalog.Root!=current)throw new ApplicationException("Путь уже изменился. Проверьте папку ещё раз.");
                if(!Program.Send(Op.Folder,-10,text:path))throw new IOException();
            }
        }catch(Exception e){
            if(!closing&&serial==destinationSerial)Post(new{kind="folderResult",ok=false,
              error=e is ApplicationException?e.Message:"Нет доступа для записи. Прежний путь сохранён."});
        }
    }
 }
}
