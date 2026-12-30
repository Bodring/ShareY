using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private bool historyEnabled;
    private GalleryProfile library=GalleryProfile.Load();
    private static IEnumerable<long> Numbers(object input){
        if(!(input is System.Collections.IEnumerable raw)||input is string)throw new InvalidDataException();
        var seen=new HashSet<long>();
        foreach(var o in raw){
            if(seen.Count>=Catalog.MaxFiles||!long.TryParse(Convert.ToString(o),out var n)||n<=0||n>4503599627370496L)
                throw new InvalidDataException();
            if(seen.Add(n))yield return n;
        }
    }
    private void PublishLibrary(bool imported=false){
        var marked=new List<object>();
        if(historyEnabled)foreach(var item in library.Tags){
            var f=catalog.Find(item.Key);
            if(f!=null)marked.Add(new{id=f.Id,mask=item.Value});
        }
        Post(new{kind="library",marked,imported,damaged=library.Damaged,
             albums=library.Albums.Where(x=>historyEnabled).Select(x=>new{id=x.Key,name=x.Value}).ToArray(),
             sources=library.Sources.Select(x=>new{id=x.Key,path=x.Value}).ToArray()});
    }
    private void ChangeLibrary(Dictionary<string,object> msg){
        if(!historyEnabled||(flags&2)!=0)throw new ApplicationException("Закройте классическое окно и включите историю.");
        var p=GalleryProfile.Load();p.Writable();
        bool import=Number(msg,"import")==1;
        if(!(msg["changes"] is System.Collections.IEnumerable actions))throw new InvalidDataException();
        foreach(var value in actions){
            var change=(Dictionary<string,object>)value;
            int key=Number(change,"bucket");
            if(key<0||key>30)throw new InvalidDataException();
            if(key!=0){
                string name=TextOf(change,"name").Trim();
                if(name.Length==0||name.Length>43||name.Any(char.IsControl))throw new InvalidDataException();
                if(import){
                    key=p.Albums.FirstOrDefault(x=>x.Value.Equals(name,StringComparison.CurrentCultureIgnoreCase)).Key;
                    if(key==0)key=Enumerable.Range(1,30).FirstOrDefault(n=>!p.Albums.ContainsKey(n));
                    if(key==0)throw new ApplicationException("Нет свободного места для переноса подборок. Старые отметки сохранены.");
                }
                if(p.Albums.Any(x=>x.Key!=key&&x.Value.Equals(name,StringComparison.CurrentCultureIgnoreCase)))
                    throw new ApplicationException("Это имя уже занято другой подборкой.");
                p.Albums[key]=name;
            }
            int bit=1<<key;
            foreach(string op in new[]{"add","remove"}){
                if(!change.TryGetValue(op,out object raw))continue;
                foreach(long id in Numbers(raw)){
                    var f=catalog.Find(id);
                    if(f==null){if(import)continue;throw new FileNotFoundException();}
                    int n=p.Mask(f.Path);
                    n=op=="add"?n|bit:n&~bit;
                    if(n==0)p.Tags.Remove(f.Path);else p.Tags[f.Path]=n;
                }
            }
        }
        p.Save();library=p;
        if(import)PublishLibrary(true);
        Post(new{kind="librarySaved"});
    }
    private MediaFile[] Selection(Dictionary<string,object> msg){
        if(!historyEnabled)throw new InvalidOperationException();
        var selected=Numbers(msg["ids"]).Select(id=>catalog.Find(id)).ToArray();
        if(selected.Length<1||selected.Any(f=>f==null||!f.SameFile()))throw new FileNotFoundException();
        return selected;
    }
    private static DataObject FileData(MediaFile[] selected,bool paths){
        var data=new DataObject();
        if(paths)data.SetText(string.Join(Environment.NewLine,selected.Select(f=>f.Path)),TextDataFormat.UnicodeText);
        else{var pathsList=new System.Collections.Specialized.StringCollection();pathsList.AddRange(selected.Select(f=>f.Path).ToArray());data.SetFileDropList(pathsList);}
        return data;
    }
    private void CopySelection(Dictionary<string,object> msg){
        var selected=Selection(msg);
        bool paths=Number(msg,"paths")==1;
        var data=FileData(selected,paths);
        if(!Program.Quiet)System.Windows.Forms.Clipboard.SetDataObject(data,true,6,45);
#if PREVIEW_TEST
        else lastCopyTest=paths?data.GetText():string.Join(Environment.NewLine,data.GetFileDropList().Cast<string>());
#endif
        Post(new{kind="notice",text=(paths?"Скопировано путей · ":"Скопировано файлов · ")+selected.Length});
    }
#if PREVIEW_TEST
    private string lastCopyTest;
#endif
    private void RenameInLibrary(MediaFile f,string name){
        var p=GalleryProfile.Load();p.Writable();
        string dest=catalog.Rename(f,name);
        try{
            p.Relocate(f.Path,dest);p.Save();library=p;
        }catch{
            if(dest!=f.Path&&File.Exists(dest)&&!File.Exists(f.Path))File.Move(dest,f.Path);
            throw;
        }
        try{GalleryProfile.RenameRecent(f.Path,dest);}catch(Exception e){Program.Log(e);}
        if(clipboardFile==f.Path)clipboardFile=dest;
        if(lastSaved==f.Path)lastSaved=dest;
        Post(new{kind="renamed",id=f.Id,name=Path.GetFileName(dest)});
        RefreshFiles(true);
    }
 }
}
