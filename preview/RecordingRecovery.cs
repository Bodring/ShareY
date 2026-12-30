using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private int movieScan;
    private bool restoringMovie;
    private string[] sessionDirs=Array.Empty<string>();
    private CancellationTokenSource restoreStop;
    private static string RecoveredName(string dir)=>Path.Combine(Path.GetDirectoryName(dir),"Recovered-"+Path.GetFileName(dir).Substring(8)+".mp4");
    private static string RecordingCopy(string dir){
        var copy=RecoveredName(dir);
        if(File.Exists(copy))return "Есть копия";
        return File.Exists(Path.ChangeExtension(copy,null)+"-partial.mp4")?"Частичная копия":null;
    }
    private static string[] Interrupted(string root,bool all){
        if(!Directory.Exists(root)||!GalleryProfile.LocalDirectory(root))return Array.Empty<string>();
        var sessions=MovieTools.Sessions(root);
        // Background discovery needs only a yes/no answer. Complete and
        // partial copies are still available from the explicit recovery menu.
        if(!all)return sessions.Where(dir=>RecordingCopy(dir)==null).Take(1).ToArray();
        return sessions.OrderByDescending(Directory.GetLastWriteTimeUtc).Take(500).ToArray();
    }
    private sealed class RecordingEntry {
        internal string path,copy;
        internal DateTime time;
        internal long bytes;
        internal int parts;
    }
    private static List<RecordingEntry> SessionDetails(string[] paths){
        // The timestamp belongs to the recording, not a later recovery.
        // Read directory metadata only, never open or decode the clips.
        var entries=new List<RecordingEntry>(paths.Length);
        int budget=20000;
        foreach(string path in paths){
            try{
                var item=new RecordingEntry{path=path,copy=RecordingCopy(path)};
                if(budget>0)foreach(string name in MovieTools.Takes(path)){
                    if(--budget<0){item.parts=0;break;}
                    var file=new FileInfo(Path.Combine(path,name));
                    if(!file.Exists||(file.Attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)continue;
                    if(file.LastWriteTime>item.time)item.time=file.LastWriteTime;
                    if(long.MaxValue-item.bytes<file.Length){item.parts=0;break;}
                    item.bytes+=file.Length;item.parts++;
                }
                if(item.parts==0)item.time=Directory.GetLastWriteTime(path);
                entries.Add(item);
            }catch(Exception e)when(e is IOException||e is UnauthorizedAccessException||e is InvalidDataException){
                // The source may have been removed since directory enumeration.
            }
        }
        return entries.OrderByDescending(x=>x.time).ToList();
    }
    private void FindSessions(bool manual=false){
        if(!ready||page!="record"&&page!="video"||recording||restoringMovie)return;
        int query=++movieScan;
        string root=catalog.Root;
        Guard(async ()=>{
            string[] rows;List<RecordingEntry> details=null;
            try{
                rows=await Task.Run(()=>{
                    var paths=Interrupted(root,manual);
                    if(manual)details=SessionDetails(paths);
                    return paths;
                });
            }
            catch(Exception e)when(e is UnauthorizedAccessException||e is IOException){
                if(!manual)return;
                throw new ApplicationException("Проверьте доступ к папке записей.");
            }
            if(query!=movieScan||root!=catalog.Root||!ready||closing||recording||restoringMovie)return;
            sessionDirs=rows;
            if(manual)ChooseSession(details);Invalidate();
        });
    }
    private void RecoveryCommand(Rectangle rect){
        bool busy=restoringMovie;
        Command("recover",rect,busy?"close":"refresh",busy?"Отменить восстановление":"Восстановить запись",
            ()=>{if(busy)restoreStop?.Cancel();else FindSessions(true);},!recording,false,!busy);
    }
    private List<MenuRow> RecoveryRows(List<RecordingEntry> entries){
        var menu=new List<MenuRow>(entries.Count);
        var seen=new Dictionary<string,int>();
        foreach(var item in entries){
            string title=item.time.ToString("d",Locale)+"   "+item.time.ToString("HH:mm:ss",Locale);
            seen.TryGetValue(title,out int n);seen[title]=++n;
            if(n>1)title+="  ("+n+")";
            string detail="MP4";
            if(item.parts>0)detail+="   ·   "+SizeLabel(item.bytes);
            if(item.copy!=null)detail+="   ·   "+T(item.copy);
            menu.Add(new MenuRow(title,()=>Guard(()=>RestoreMovie(item.path)),detail:detail,icon:"record"));
        }
        return menu;
    }
    private void ChooseSession(List<RecordingEntry> entries){
        if(entries.Count==0){Notice(T("Нет незавершённых записей."));return;}
        MenuRows("recover",RecoveryRows(entries));
    }
    private static string JoinMovie(string root,string dir,CancellationToken stop)=>JoinMovie(root,dir,stop,out _);
    private static string JoinMovie(string root,string dir,CancellationToken stop,out bool partial){
        stop.ThrowIfCancellationRequested();
        if(!string.Equals(Path.GetDirectoryName(Path.GetDirectoryName(dir))?.TrimEnd('\\'),root.TrimEnd('\\'),StringComparison.OrdinalIgnoreCase)
           ||!MovieTools.Sessions(root).Contains(dir,StringComparer.OrdinalIgnoreCase))throw new InvalidDataException();
        LocalAsset.Check(dir,true);
        return MovieTools.Export(dir,true,0,0,stop,out partial);
    }
    private async Task RestoreMovie(string dir){
        if(recording||restoringMovie||!sessionDirs.Contains(dir))return;
        string root=catalog.Root;
        using(var stop=new CancellationTokenSource()){
            restoreStop=stop;restoringMovie=true;Invalidate();
            try{
                bool partial=false;
                string file=await Task.Run(()=>JoinMovie(root,dir,stop.Token,out partial));
                if(root==catalog.Root&&!closing){
                    if(historyEnabled)GalleryProfile.RememberRecent(file);
                    catalog.Touch(file);RefreshFiles(true);
                    Notice(partial?T("Запись восстановлена частично. Исходные части сохранены."):T("Сохранена копия")+" · "+Path.GetFileName(file),partial);
                }
            }catch(OperationCanceledException){Notice(T("Экспорт отменён. Оригинал сохранён."));}
            catch(InvalidDataException){Notice(T("Не удалось прочитать части записи. Исходные файлы сохранены."),true);}
            catch(IOException){Notice(T("Не удалось создать копию. Проверьте свободное место и доступ к записи."),true);}
            finally{restoreStop=null;restoringMovie=false;FindSessions();Invalidate();}
        }
    }
 }
}
