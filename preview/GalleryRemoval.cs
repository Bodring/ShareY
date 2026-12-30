using System;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using Microsoft.Win32.SafeHandles;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // A confirmation refers to one immutable snapshot, never to the selection
    // at click time. A different request or a completed operation expires it.
    private MediaFile[] recyclePlan;
    private int recycleToken;
    private bool recycling;
    [DllImport("ShareY.Core.dll",CallingConvention=CallingConvention.Winapi,CharSet=CharSet.Unicode,ExactSpelling=true)]
    private static extern int PV_Recycle(SafeFileHandle handle,string path,string root);

    private void RemoveAlbum(Dictionary<string,object> m) {
        if(!historyEnabled||movingFiles||recycling||(flags&2)!=0)
            throw new ApplicationException("Подождите завершения операции и закройте классическое окно.");
        int k=Number(m,"bucket");
        var p=GalleryProfile.Load();p.Writable();
        if(k<1||k>30||!p.Albums.TryGetValue(k,out var current)||current!=TextOf(m,"name"))
            throw new ApplicationException("Подборка изменилась. Откройте её заново.");
        // Removing a collection never touches files. Also clear its bit on
        // offline volumes, so reusing this number cannot pull old items in.
        p.Albums.Remove(k);
        foreach(var path in p.Tags.Keys.ToArray()) {
            int mask=p.Tags[path]&~(1<<k);
            if(mask==0)p.Tags.Remove(path);else p.Tags[path]=mask;
        }
        p.Save();library=p;PublishLibrary();
        Post(new{kind="albumRemoved",bucket=k});
    }

    private void PlanRecycle(Dictionary<string,object> m) {
        recyclePlan=null;
        if(!historyEnabled||recycling||movingFiles||(flags&2)!=0)
            throw new ApplicationException("Подождите завершения операции и закройте классическое окно.");
        library.Writable();
        var selected=Numbers(m["ids"]).Select(id=>catalog.Find(id)).ToArray();
        if(selected.Length==0||selected.Any(f=>f==null))throw new ApplicationException("Список файлов изменился.");
        recyclePlan=selected;
        string folder=Path.GetDirectoryName(selected[0].Path);
        if(selected.Any(f=>!String.Equals(Path.GetDirectoryName(f.Path),folder,StringComparison.Ordinal)))folder=null;
        Post(new{kind="recyclePlan",request=Number(m,"request"),token=++recycleToken,count=selected.Length,folder,
            starred=selected.Count(f=>(library.Mask(f.Path)&1)!=0),
            items=selected.Take(6).Select(f=>new {name=Path.GetFileName(f.Path),folder=Path.GetDirectoryName(f.Path)}).ToArray()});
    }
    private static List<MediaFile> RecycleChecked(MediaFile[] selected) {
        var completed=new List<MediaFile>();
        using(var hash=SHA256.Create()){
            foreach(var f in selected)try {
                if(!GalleryProfile.LocalDirectory(f.Root)||!f.SameFile())continue;
                // Keep this identity open, allowing the shell to rename it.
                using(var stream=new FileStream(f.Path,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete)){
                    if(stream.Length!=f.Length||Catalog.Identity(stream,f.Path,hash)!=f.Id||!f.SameFile())continue;
                    int code=PV_Recycle(stream.SafeFileHandle,f.Path,f.Root);
#if PREVIEW_TEST
                    if(code==2)completed.Add(f);
#else
                    if(code==1)completed.Add(f);
#endif
                }
            }catch(IOException){}catch(UnauthorizedAccessException){}
        }
        return completed;
    }
    private async Task RecycleSelection(Dictionary<string,object> m){
        if(Number(m,"token")!=recycleToken||recyclePlan==null)return;
        var selected=recyclePlan;recyclePlan=null;
        if(!historyEnabled||movingFiles||recycling||(flags&2)!=0||
           selected.Any(f=>{var current=catalog.Find(f.Id);return current==null||current.Path!=f.Path||current.Root!=f.Root;}))
            throw new ApplicationException("Список файлов изменился.");
        var source=GalleryProfile.Load();source.Writable();
        if(selected.Any(f=>source.Mask(f.Path)!=library.Mask(f.Path)))
            throw new ApplicationException("Подборки изменились в другом окне. Повторите действие.");
        recycling=true;
        try{
            var ready=new TaskCompletionSource<List<MediaFile>>(TaskCreationOptions.RunContinuationsAsynchronously);
            var task=new Thread(()=>{
                try{ready.SetResult(RecycleChecked(selected));}
                catch(Exception ex){ready.SetException(ex);}
            }){Name="ShareY Preview · Recycle",IsBackground=true};
            task.SetApartmentState(ApartmentState.STA);task.Start();
            var ok=await ready.Task;
            if(closing)return;
#if PREVIEW_TEST
            qaRecycled=ok.Select(f=>f.Id).ToArray();
#else
            var p=GalleryProfile.Load();
            if(!p.Damaged){
                foreach(var f in ok)if(!File.Exists(f.Path))p.Tags.Remove(f.Path);
                p.Save();library=p;PublishLibrary();
            }
            RefreshFiles(true);
#endif
            Post(new{kind="recycled",count=ok.Count,skipped=selected.Length-ok.Count});
        }finally{recycling=false;}
    }
#if PREVIEW_TEST
    private long[] qaRecycled;
#endif
 }
}
