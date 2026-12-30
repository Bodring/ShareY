using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Threading.Tasks;


namespace ShareYPreview {
 internal sealed partial class Shell {
    private bool historyEnabled;
    private GalleryProfile library;
    private List<MediaFile> files=new List<MediaFile>();
    private MediaFile latest;
    private MediaFile[] recentOutputs=Array.Empty<MediaFile>();
    private void ClearRecent(){
        latest=lastMovie=null;recentOutputs=Array.Empty<MediaFile>();
    }
    // The same ten confirmed outputs as the tray. A watched folder also
    // contains imports, which must never take the place of a new capture.
    private void ReadRecent(bool preview){
        if(!historyEnabled||files.Count==0){ClearRecent();return;}
        var entries=new List<MediaFile>(10);
        void Add(string path){
            if(entries.Count>=10)return;
            var item=catalog.Find(path);
            if(item!=null&&(!preview||files.Contains(item))&&!entries.Contains(item))entries.Add(item);
        }
        if(lastSaved!=null)Add(lastSaved);
        foreach(string path in GalleryProfile.Recent())Add(path);
        var previous=recentOutputs.FirstOrDefault(item=>item.Type==null);
        recentOutputs=entries.ToArray();
        lastMovie=entries.FirstOrDefault(item=>item.Type!=null);
        var head=entries.FirstOrDefault(item=>item.Type==null);
        latest=lastSaved==null&&previous!=null&&previous.Id==head?.Id&&latest!=null
            ?entries.FirstOrDefault(item=>item.Type==null&&item.Id==latest.Id)??head:head;
    }
    [System.Runtime.InteropServices.DllImport("kernel32.dll",CharSet=System.Runtime.InteropServices.CharSet.Unicode)]
    static extern int GetPrivateProfileInt(string section,string key,int fallback,string path);
    private Dictionary<string,string> ReadOptions(){
        var data=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
        using(var fs=new FileStream(Program.Ini,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete))
        using(var r=new StreamReader(fs,Encoding.Default,true)){
            bool active=false;
            string line;
            while((line=r.ReadLine())!=null){
                line=line.TrimStart();
                if(line.StartsWith("[",StringComparison.Ordinal)){
                    active=line.TrimEnd().Equals("[Lite]",StringComparison.OrdinalIgnoreCase);continue;
                }
                if(!active||line.Length==0||line[0]==';'||line[0]=='#')continue;
                int i=line.IndexOf('=');
                if(i<1)continue;
                string name=line.Substring(0,i).TrimEnd(),value=line.Substring(i+1);
                const StringComparison cmp=StringComparison.OrdinalIgnoreCase;
                if(name.Equals("Folder",cmp)||int.TryParse(value,out _)
                   ||((name.Equals("BodyFontSHA256",cmp)||name.Equals("HeadingFontSHA256",cmp))&&value.Length==64&&value.All(Uri.IsHexDigit))
                   ||(name.Length==7&&name.StartsWith("Preset",cmp)&&value.Length<=255)
                   ||(name.Length==12&&name.StartsWith("ProfileName",cmp)&&value.Length<=24))
                    data[name]=value;
            }
        }
        data["IconPack"]=GetPrivateProfileInt("UI","Mode",0,Path.Combine(Program.Profile,"icons.ini")).ToString(CultureInfo.InvariantCulture);
        if(!data.ContainsKey("Folder")||string.IsNullOrWhiteSpace(data["Folder"])){
            string pictures=Environment.GetFolderPath(Environment.SpecialFolder.MyPictures);
            string previous=Path.Combine(pictures,"ShareY Preview 4");
            data["Folder"]=Directory.Exists(previous)?previous:Path.Combine(pictures,"ShareY");
        }
        return data;
    }
    private bool LoadOptions(bool force=false){
        var next=ReadOptions();
        if(next.TryGetValue("Mode",out var mode)&&mode=="0")MatchPalette(next,SystemDay);
        bool enabled=!next.TryGetValue("ShowRecent",out string show)||show!="0";
        var profile=GalleryProfile.View(library);
        var roots=profile.Sources.Values.ToArray();
        bool folder=next["Folder"]!=catalog.Root||enabled!=historyEnabled||!catalog.Archives.SequenceEqual(roots);
        library=profile;historyEnabled=enabled;
        bool changed=folder||force||config==null||config.Count!=next.Count||next.Any(pair=>!config.TryGetValue(pair.Key,out var value)||value!=pair.Value);
        config=next;
        if(folder){
            DropPictures();ResetGallery();briefList=false;files=new List<MediaFile>();ClearRecent();sessionDirs=Array.Empty<string>();movieScan++;
            lastSaved=null;
            // A capture received in --tray can precede the first mount.
            // Only an actual source change should detach a valid saved clip.
            if(clipboardFile!=null&&catalog.Root!=null)ForgetClipboard();
            else CheckClipboard();
            refreshTimer.Stop();refreshNext=false;
            catalog.ChangeFolder(next["Folder"],roots,!enabled);
            if(ready)RefreshWatch();
        }
        if(changed&&ready)Configure();
        if(folder&&ready)RefreshFiles(true);
        return changed;
    }
    private void StopWatching(){
        foreach(var w in watchers)w.Dispose();
        watchers.Clear();
    }
    private bool watcherFault;
    private long lastScan;
    private bool NeedsHistory=>page=="gallery"||draft.Length!=0;
    private bool briefList;
    private void EnsureFresh(){
        if(!historyEnabled||refreshActive)return;
        if(briefList||refreshTimer.Enabled||watcherFault||watchers.Count==0||catalog.Offline.Length!=0||
           Stopwatch.GetTimestamp()-lastScan>=Stopwatch.Frequency*30)RefreshFiles();
    }
    private void RefreshWatch(){
        StopWatching();watcherFault=false;
        if(!historyEnabled)return;
        foreach(string dir in new[]{catalog.Root}.Concat(catalog.Archives).Distinct(StringComparer.OrdinalIgnoreCase))try{
            if(!GalleryProfile.LocalDirectory(dir))continue;
            var watcher=new FileSystemWatcher(dir){
                IncludeSubdirectories=true,
                NotifyFilter=NotifyFilters.FileName|NotifyFilters.DirectoryName|NotifyFilters.LastWrite|NotifyFilters.Size|NotifyFilters.CreationTime|NotifyFilters.Attributes,
                SynchronizingObject=this
            };

            watcher.Created+=FileChanged;watcher.Changed+=FileChanged;
            watcher.Deleted+=FileChanged;watcher.Renamed+=FileChanged;
            watcher.Error+=(s,e)=>{
                if(!ready||closing||!watchers.Contains(watcher))return;
                watcherFault=true;catalog.Touch();RequestScan();
            };
            try{watcher.EnableRaisingEvents=true;watchers.Add(watcher);}
            catch{watcher.Dispose();throw;}
        }catch(Exception e){watcherFault=true;Program.Log(e);}
    }
    private void FileChanged(object sender,FileSystemEventArgs e){
        if(!ready||closing||!watchers.Contains(sender as FileSystemWatcher))return;
        if(e.ChangeType==WatcherChangeTypes.Changed&&!Catalog.Eligible(e.Name))return;
        catalog.Touch(e.FullPath);
        if(e is RenamedEventArgs move)catalog.Touch(move.OldFullPath);
        RequestScan();
    }
    private void RequestScan(){
        if(!ready||closing||!historyEnabled)return;
        refreshTimer.Stop();refreshTimer.Start();
    }
    private async void RefreshFiles(bool force=false,bool reopening=false){
        if(!ready||closing)return;
        refreshTimer.Stop();
        if(!historyEnabled){PublishFiles(new List<MediaFile>());return;}

        if(refreshActive||runningBatch||recycling){refreshNext=true;return;}
        int generation=catalog.Revision;
        refreshActive=true;
        try{
            string dir=catalog.Root;bool changed=false;
            string[] recent=NeedsHistory?null:GalleryProfile.Recent();
            if(recent!=null&&lastSaved!=null)recent=recent.Concat(new[]{lastSaved}).ToArray();
            // Published lists are replaced, never edited in place.
            var visible=reopening&&GalleryScope&&!briefList?files:null;
            var list=await Task.Run(()=>catalog.Scan(dir,generation,out changed,first=>{
                if(!closing&&IsHandleCreated)BeginInvoke(new Action(()=>{
                    if(ready&&!closing&&historyEnabled&&generation==catalog.Revision&&dir==catalog.Root)PublishFiles(first,true);
                }));
            },recent,visible));
            if(!ready||closing||!historyEnabled||generation!=catalog.Revision||dir!=catalog.Root||list==null)return;
            lastScan=Stopwatch.GetTimestamp();
            if(watcherFault||watchers.Count!=catalog.Archives.Length+1&&GalleryProfile.LocalDirectory(dir))RefreshWatch();
            if(catalog.Renamed.Count!=0){
                var p=GalleryProfile.Load(library);
                foreach(var pair in catalog.Renamed){
                    var after=catalog.Find(pair.Key);
                    if(after!=null&&(!File.Exists(pair.Value)||after.Path.Equals(pair.Value,StringComparison.OrdinalIgnoreCase))){
                        p.Relocate(pair.Value,after.Path);
                        GalleryProfile.RenameRecent(pair.Value,after.Path);
                    }
                }
                if(!p.Damaged){p.Save();library=p;}
            }
            // Open already painted the retained gallery while the scan ran.
            // Preserve layout and tile captions on an exact identity match.
            // Empty views still need to replace the "reading" placeholder.
            if(reopening&&!changed&&!briefList&&lastSaved==null&&GalleryScope&&gallery.Results.Count!=0&&
               !catalog.RecentOnly&&(list==files||list.SequenceEqual(files))){
                CheckClipboard();ReadRecent(false);
            }else if(changed||force||briefList||lastSaved!=null)PublishFiles(list,catalog.RecentOnly);
            if(catalog.RecentOnly&&NeedsHistory)refreshNext=true;
        }catch(Exception e){Program.Log(e);Warn(T("Не удалось прочитать папку снимков."));}
        finally{
            refreshActive=false;
            if(refreshNext&&!closing){refreshNext=false;RefreshFiles(true);}
        }
    }
    private void PublishFiles(List<MediaFile> list,bool preview=false){
        CheckClipboard();
        briefList=preview;
        if(!preview)ReconcileGallery();
        ForgetResults();files=list;
        ReadRecent(preview);
        if(!preview||lastSaved!=null&&latest?.Path==lastSaved)lastSaved=null;
        if(!preview)DropStalePictures();
        Invalidate();
    }
 }
}
