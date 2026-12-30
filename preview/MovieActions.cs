using System;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using System.Threading.Tasks;
using System.Threading;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private sealed class MoviePart {
        internal string path;
        internal long version;
        internal int parts; internal long size;
        internal bool recovered;
        internal string title;
    }
    private int movieQuery;
    private Dictionary<string,MoviePart> movieList=new Dictionary<string,MoviePart>();
    private CancellationTokenSource movieJob;
    private static MoviePart PartInfo(string directory){
        var first=new FileInfo(Path.Combine(directory,"take0000.mp4"));
        if(!first.Exists||File.Exists(Path.Combine(directory,"active.lock")))return null;
        var result=new MoviePart{path=directory,version=first.LastWriteTimeUtc.Ticks,
              title=first.LastWriteTime.ToString("dd.MM.yyyy   HH:mm:ss"),
              recovered=File.Exists(Path.Combine(first.Directory.Parent.FullName,"Recovered-"+first.Directory.Name.Substring(8)+".mp4"))};
        foreach(var file in first.Directory.EnumerateFiles("take????.mp4")){
            if((file.Attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)continue;
            if(file.Length>128){result.size+=file.Length;result.parts++;}
        }
        return result.parts==0?null:result;
    }
    private async Task Sessions(bool show=false){
        string root=catalog.Root;int request=++movieQuery;
        try{
            var parts=await Task.Run(()=>{
                if(string.IsNullOrWhiteSpace(root)||!Directory.Exists(root)||!GalleryProfile.LocalDirectory(root))
                    return new List<MoviePart>();
                return MovieTools.Sessions(root).Select(PartInfo).Where(p=>p!=null).OrderByDescending(p=>p.version).Take(500).ToList();
            });
            if(closing||request!=movieQuery||root!=catalog.Root)return;
            movieList=parts.ToDictionary(p=>Guid.NewGuid().ToString("N"));
            Post(new{kind="movieList",show,items=movieList.Select(p=>new{key=p.Key,p.Value.parts,p.Value.title,p.Value.recovered,
                size=Math.Round(p.Value.size/1048576d,2)})});
        }catch(Exception){
            if(request==movieQuery&&!closing){
                movieList.Clear();
                Post(new{kind="movieList",show,items=Array.Empty<object>(),problem="Проверьте доступ к папке записей."});
            }
        }
    }
    private async Task MovieAction(Dictionary<string,object> msg){
        string command=TextOf(msg,"action");
        if(command=="list"){await Sessions(true);return;}
        if(command=="stop"){movieJob?.Cancel();return;}
        bool recovery=command=="recover";
        int token=Number(msg,"token");
        void Result(string text,bool ok=false)=>Post(new{kind="movieDone",token,ok,text,recovery});
        if(movieJob!=null){Result("Дождитесь завершения экспорта.");return;}
        if(recording){Result("Сначала завершите текущую запись.");return;}
        using(var stop=new CancellationTokenSource()){
            movieJob=stop;
            try{
                string source;
                int start=0,end=0;
                if(recovery){
                    if(!movieList.TryGetValue(TextOf(msg,"key"),out var session))throw new ApplicationException("Обновите список незавершённых записей.");
                    source=session.path;
                    var part=PartInfo(source);
                    if(part==null||part.version!=session.version||part.parts!=session.parts||part.size!=session.size||
                        !Directory.GetParent(source).Parent.FullName.Equals(catalog.Root.TrimEnd('\\'),StringComparison.OrdinalIgnoreCase))
                        throw new ApplicationException("Запись изменилась. Обновите список.");
                }else if(command=="trim"){
                    var file=FileFrom(msg);
                    start=Number(msg,"start");end=Number(msg,"end");
                    if(file.Type!="mp4"||start<0||end<=start||
                       (file.Duration.TotalMilliseconds>0&&end>file.Duration.TotalMilliseconds+500))throw new ApplicationException("Укажите начало и конец в пределах записи.");
                    source=file.Path;
                }else throw new InvalidDataException();
                var target=await Task.Run(()=>MovieTools.Export(source,recovery,start/1000m,end/1000m,stop.Token));
                if(closing)return;
                Result(Path.GetFileName(target),true);
                RefreshFiles(true);
                if(recovery)await Sessions();
            }catch(OperationCanceledException){Result("Экспорт отменён. Оригинал сохранён.");}
            catch(Exception e){
                Result(e is ApplicationException?e.Message:"Не удалось создать копию. Проверьте свободное место и доступ к записи.");
#if PREVIEW_TEST
                if(Program.Quiet)LogStep("movie failure "+e.GetType().Name);
#endif
            }finally{movieJob=null;}
        }
    }
 }
}
