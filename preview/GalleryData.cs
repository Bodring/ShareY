using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private sealed class GalleryNameDialog : OptionsDialog {
        internal readonly TextBox Edit;
        internal string Value=>Edit.Text.Trim();
        internal GalleryNameDialog(Shell owner,string caption,string value,int limit,bool file):base(owner,caption,416,140){
            int pad=host.Px(host.Inset(20)),gap=host.Px(host.ui.Gap);
            int w=Math.Min(host.Px(width),BodyLimit.Width);
            int h=Math.Max(host.Px(host.FieldHeight),Font.Height+host.Px(10));
            int spacing=host.Px(host.Inset(16)),row=BodyTop+spacing+h+spacing;
            Edit=new TextBox{Text=value,AccessibleName=Text,MaxLength=limit,Font=host.Face(14),TabIndex=0};
            var input=new DesktopField(palette,Edit){Bounds=R(pad,BodyTop+spacing,w-pad*2,h),TabIndex=0};
            var cancel=new DesktopButton(palette){Text=L("Отмена"),AccessibleName=L("Отмена"),TabIndex=1,
                DialogResult=DialogResult.Cancel};
            var save=new DesktopButton(palette){Text=L("Сохранить"),AccessibleName=L("Сохранить"),TabIndex=2,
                DialogResult=DialogResult.OK,BackColor=palette.accent,ForeColor=palette.onAccent};
            Controls.AddRange(new Control[]{input,cancel,save});AcceptButton=save;CancelButton=cancel;
            PlaceActions(cancel,save,w-pad,row,ActionWidth(w-2*pad,cancel,save),h,gap);
            FitBody(w,save.Bottom+pad-BodyTop);
            void Check()=>save.Enabled=Value.Length>0&&Value.Length<=limit&&!Value.Any(char.IsControl);
            Edit.TextChanged+=(s,e)=>Check();Check();
            Shown+=(s,e)=>{
                Edit.Focus();
                Edit.Select(0,file?Path.GetFileNameWithoutExtension(Edit.Text).Length:Edit.Text.Length);
            };
        }
    }
    private string AskName(string caption,string value,int limit,bool file=false){
        RequireGalleryEdit();
        using(var d=new GalleryNameDialog(this,caption,value,limit,file))
            return d.ShowDialog(this)==DialogResult.OK?d.Value:null;
    }
    private bool Confirm(string title,string description){
        if(Program.Quiet)return false;
        string action=title=="В корзину"?"В корзину":title=="Удалить подборку"?"Удалить":title=="Отключить папку"?"Отключить":
            title==WorkName(WorkKind.Move)?"Переместить":title==WorkName(WorkKind.Export)?"Экспортировать":
            title==WorkName(WorkKind.Copy)?"Копировать":"Применить";
        return Confirm(this,T(title).TrimEnd('…'),description,T(action));
    }
    private const string GalleryBusy="Галерея занята. Повторите действие чуть позже.";
    // A first-use gallery has no index to lock. Keep the same UI gate
    // until the worker has finished publishing any changes to the marks.
    private void RequireGalleryEdit(){
        if(recycling)throw new ApplicationException(GalleryBusy);
        if(!historyEnabled)throw new ApplicationException("История выключена.");
    }
    // All mutations read the canonical native index afresh. Save checks the
    // original bytes again before replacing it. An offline album is preserved.
    private void ChangeMarks(Action<GalleryProfile> mutate){
        RequireGalleryEdit();
        var next=GalleryProfile.Load(library);next.Writable();
        mutate(next);next.Save();library=next;Invalidate();
    }
    private void AlbumMenu(string anchor){
        var entries=library.Albums.Select(a=>(a.Value,(Action)(()=>SetBucket(a.Key)),filter.Bucket==a.Key)).ToList();
        entries.Add((T("Новая подборка"),()=>NewAlbum(null),false));
        MenuAt(anchor,entries);
    }
    private void EditAlbumMenu(){
        int key=filter.Bucket;
        if(key<1||!library.Albums.TryGetValue(key,out var current))return;
        MenuAt("album-edit",("Переименовать",()=>{
            string name=AskName("Переименовать",current,43);
            if(name!=null)SaveAlbum(key,current,name,null);
        }),("Удалить подборку",()=>{
            if(!Confirm("Удалить подборку","«"+current+"»\n\n"+T("Удалить подборку? Файлы останутся на диске.")))return;
            RemoveAlbum(key,current);
        }));
    }
    private static void SetMark(GalleryProfile p,string path,int bit,bool on){
        int mask=on?p.Mask(path)|bit:p.Mask(path)&~bit;
        if(mask==0)p.Tags.Remove(path);else p.Tags[path]=mask;
    }
    private void RemoveAlbum(int key,string current){
        ChangeMarks(p=>{
            if(key<1||key>30||!p.Albums.TryGetValue(key,out var old)||old!=current)throw new ApplicationException("Подборка изменилась. Откройте её заново.");
            p.Albums.Remove(key);
            foreach(var path in p.Tags.Keys.ToArray())SetMark(p,path,1<<key,false);
        });
        if(filter.Bucket==key)SetBucket(-1);
    }
    private void NewAlbum(MediaFile[] selected){
        string name=AskName("Новая подборка","",43);
        if(name==null)return;
        int key=SaveAlbum(0,null,name,selected);
        if(selected==null)SetBucket(key);else Notice(T("Подборки")+" · "+name);
    }
    private int SaveAlbum(int key,string old,string name,MediaFile[] selected){
        if(string.IsNullOrWhiteSpace(name)||name.Length>43||name.Any(char.IsControl))throw new InvalidDataException();
        ChangeMarks(p=>{
            if(key==0)key=Enumerable.Range(1,30).FirstOrDefault(i=>!p.Albums.ContainsKey(i));
            if(key<1||key>30)throw new ApplicationException("Нет места для новой подборки.");
            if(old!=null&&(!p.Albums.TryGetValue(key,out var previous)||previous!=old))throw new ApplicationException("Подборка изменилась. Откройте её заново.");
            if(p.Albums.Any(a=>a.Key!=key&&a.Value.Equals(name,StringComparison.CurrentCultureIgnoreCase)))throw new ApplicationException("Это имя уже занято другой подборкой.");
            p.Albums[key]=name;
            if(selected!=null)foreach(var f in selected){
                Validate(f);
                SetMark(p,f.Path,1<<key,true);
            }
        });
        return key;
    }
    private void AddToAlbum(MediaFile[] selected,string anchor){
        var entries=library.Albums.Select(a=>(a.Value,(Action)(()=>Mark(selected,a.Key,true)),selected.All(f=>(library.Mask(f.Path)&(1<<a.Key))!=0))).ToList();
        entries.Add((T("Новая подборка"),()=>NewAlbum(selected),false));MenuAt(anchor,entries);
    }
    private void ToggleStars(MediaFile[] selected)=>Mark(selected,0,!selected.All(f=>(library.Mask(f.Path)&1)!=0));
    private void Mark(MediaFile[] selected,int key,bool on){
        if(key<0||key>30||selected.Length==0)throw new InvalidDataException();
        ChangeMarks(p=>{
            if(key>0&&(!library.Albums.TryGetValue(key,out var name)||!p.Albums.TryGetValue(key,out var current)||current!=name))
                throw new ApplicationException("Подборка изменилась. Откройте её заново.");
            foreach(var f in selected){
                Validate(f);
                SetMark(p,f.Path,1<<key,on);
            }
        });
        if(!on&&key==filter.Bucket){
            foreach(var f in selected)selectedFiles.Remove(f.Id);
            if(!selectedFiles.Contains(galleryCursor))galleryCursor=rangeStart=0;
        }
        Invalidate();
    }
    private void ConnectArchive(){
        RequireGalleryEdit();
        using(var d=new FolderBrowserDialog{Description=T("Подключить папку"),ShowNewFolderButton=false}){
            if(d.ShowDialog(this)==DialogResult.OK)AttachArchive(d.SelectedPath);
        }
    }
    private void AttachArchive(string path){
        if(!GalleryProfile.LocalDirectory(path))throw new ApplicationException("Выберите доступную локальную папку вне каталога программы.");
        var dir=Path.GetFullPath(path).TrimEnd('\\');
        ChangeMarks(p=>{
            foreach(string old in p.Sources.Values.Concat(new[]{catalog.Root})){
                string folder=old.TrimEnd('\\')+"\\";
                if(folder.StartsWith(dir+"\\",StringComparison.OrdinalIgnoreCase)||(dir+"\\").StartsWith(folder,StringComparison.OrdinalIgnoreCase))
                    throw new ApplicationException("Папка уже подключена или пересекается с другой папкой.");
            }
            int id=Enumerable.Range(1,11).FirstOrDefault(i=>!p.Sources.ContainsKey(i));
            if(id==0)throw new ApplicationException("Достигнут предел подключённых папок.");
            p.Sources[id]=dir;
        });
        LoadOptions();Notice(T("Папка подключена"));
    }
    private void SourcesMenu(){
        var rows=new List<(string,Action,bool)>{
            (T("Все папки"),()=>SetFilter(f=>{f.Source=null;return f;}),filter.Source==null),
            (T("Папка снимков"),()=>SetFilter(f=>{f.Source=catalog.Root;return f;}),filter.Source==catalog.Root)
        };
        foreach(var source in library.Sources){
            var path=source.Value;
            bool offline=catalog.Offline.Contains(path,StringComparer.OrdinalIgnoreCase);
            string shortPath=path.Length>58?"…"+path.Substring(path.Length-57):path;
            rows.Add(((offline?T("Недоступно")+" · ":"")+shortPath+"    ›",()=>MenuAt("gallery-more",
                ("Показать файлы",()=>SetFilter(f=>{f.Source=path;return f;})),
                ("Обновить",ReloadGallery),
                ("Отключить папку",()=>{
                    if(!Confirm("Отключить папку",path+"\n\n"+T("Отключить папку? Файлы останутся на диске.")))return;
                    DetachArchive(source.Key,path);
                })),filter.Source==path));
        }
        rows.Add((T("Подключить папку"),ConnectArchive,false));MenuAt("gallery-more",rows);
    }
    private void DetachArchive(int key,string path){
        ChangeMarks(p=>{
            if(!p.Sources.TryGetValue(key,out var current)||current!=path)throw new InvalidDataException();
            p.Sources.Remove(key);
        });LoadOptions();
    }
 }
}
