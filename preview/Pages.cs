using System;
using System.Diagnostics;
using System.IO;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private void View(MediaFile f){
        Validate(f);
        if(f.Type!=null){
            Play(f);
            return;
        }
        ShowPhotos(f,null);
    }
    private void ShowPhotos(MediaFile file,MediaFile pair){
        var sequence=GalleryScope?gallery.Results:files;
        for(;;){
            Validate(file);if(pair!=null)Validate(pair);
            using(var viewer=new PhotoViewer(this,file,pair,sequence)){
                viewer.ShowDialog(this);
                if(!closing&&viewer.Follow!=null){
                    // Dispose this window and its decoded frame before loading the pair.
                    file=viewer.Follow;pair=viewer.CompareOriginal?viewer.Current:null;
                    continue;
                }
                if(!closing&&GalleryScope&&viewer.Current!=null&&pair==null){
                    int index=gallery.Index(viewer.Current.Id);
                    if(index>=0){
                        galleryCursor=viewer.Current.Id;focusId="media-"+galleryCursor;
                        if(selectedFiles.Count<=1&&viewer.Current!=file)SelectFile(viewer.Current,Keys.None);
                        if(scroll>gallery.Top(index)||gallery.Top(index)+gallery.Step>scroll+galleryArea.Height)RevealGalleryIndex(index);
                        Invalidate();
                    }
                }
                return;
            }
        }
    }
    private void FileMenu(string id,MediaFile f){
        var rows=new List<(string,Action)>{("Открыть",()=>View(f)),("Копировать",()=>Guard(()=>CopyFile(f))),("Показать в папке",()=>Reveal(f))};
        if(f.Type==null){
            rows.Add(("Разметить",()=>Edit(f)));rows.Add(("Распознать текст",()=>Edit(f,true)));
            rows.Add(("Считать QR-код",()=>Codes(f)));
            rows.Add(("Линейка на снимке",()=>Edit(f,false,ImageTool.Measure)));
            rows.Add(("Найти личные данные",()=>Edit(f,false,ImageTool.Redact)));
            if(f.Length<=24*1024*1024){
                rows.Add(("Base64",()=>CopyAs(f,0)));rows.Add(("Data URI",()=>CopyAs(f,1)));
            }
            rows.Add(("Markdown",()=>CopyAs(f,2)));
        }
        MenuAt(id,rows.ToArray());
    }
    private readonly (string id,string label,string icon)[] settingsPages={
        ("region","Захват области","region"),("after","После захвата","after-capture"),("binds","Горячие клавиши","shortcuts"),
        ("format","Формат файла","format"),("files","Файлы и папки","open-folder"),
        ("look","Внешний вид","appearance"),("colors","Пипетка и HDR","eyedropper"),
        ("about","Справка","info")
    };
    private readonly string[] languages={"Русский","English","Deutsch","Español","Français","简体中文"};
    private int Results(int x,int top,int w){
        string q=draft.Trim();
        var entries=new List<(string name,string icon,Action action)>();
        bool Match(string name)=>name.IndexOf(q,StringComparison.CurrentCultureIgnoreCase)>=0;
        void Add(string name,string icon,Action action){
            if(Match(T(name))||Match(name))entries.Add((T(name),icon,action));
        }
        Add("Выделить область","region",()=>Run(109));Add("Активное окно","capture-window",()=>Run(111));Add("Весь монитор","capture-monitor",()=>Run(110));
        Add("Захват","capture",()=>Navigate("label"));Add("Запись экрана","record",()=>Navigate("record"));Add("Галерея","recent",()=>Navigate("gallery"));
        foreach(var f in features.Commands)if(f.Enabled&&f.Id!="region"&&f.Id!="browser")Add(f.Caption,f.Icon,f.Invoke);
        if(Match("ShareY Render Firefox Chrome Edge")||Match("Расширение для браузера")||Match(T("Расширение для браузера"))||
            Match("Настроить захват из браузера")||Match(T("Настроить захват из браузера")))
            entries.Add((T("Расширение для браузера")+" · ShareY Render","window",()=>Navigate("browser")));
        Add("Светлая схема","appearance",()=>SearchMode(1));
        Add("Тёмная схема","appearance",()=>SearchMode(2));
        Add("Системная схема","appearance",()=>SearchMode(0));
        Add("Папка снимков","open-folder",()=>Run(104));
        Add("Настройки","settings",()=>Navigate("settings"));
        foreach(string label in new[]{"Облако и отправка","Яндекс Диск","Облако Mail","WebDAV","rclone","Google Drive","OneDrive","Dropbox","MEGA"})
            Add(label,"open-folder",()=>Navigate("cloud"));
        foreach(var p in settingsPages)Add(p.label,p.icon,()=>Navigate(p.id));
        Add("Профили","save",()=>Navigate("profiles"));
        if(!Match("Профили")&&!Match(T("Профили")))Add("Управление профилями","save",()=>Navigate("profiles"));
        Add("Видео и GIF","record",()=>Navigate("video"));
        if(!Match("Видео и GIF")&&!Match(T("Видео и GIF")))Add("Качество записи","record",()=>Navigate("video"));
        if(!Match("Справка")&&!Match(T("Справка")))Add("О программе","info",()=>Navigate("about"));
        if(Match("ножницы")||Match("snipping tool")||Match(T("ножницы")))entries.Add((T("Выделить область"),"region",()=>Run(109)));
        SearchImageTools(q,entries);
        SearchSettings(q,entries);
        foreach(var media in SearchNames(q))entries.Add((Path.GetFileName(media.Path),"tool-image",()=>View(media)));
        Heading(x,top+18,w,"Поиск");
        int y=top+72;
        if(entries.Count==0)Label(T("Ничего не найдено"),R(x,y,w,46),15,c.sub);
        int i=0;
        foreach(var item in entries){
            var r=R(x,y,w,44);
            Button("result-"+i,r,item.name,()=>{ClearSearch();scroll=0;item.action();},i==chosen?c.active:c.card);
            IconAt(item.icon,x+15,y+14);Label(item.name,R(x+46,y,w-65,44),15,c.ink,i==chosen);
            y+=49;i++;
        }
        return y+25;
    }
    private void SetNumber(string id,string key,params int[] values)=>SelectValue(id,key,values,values.Select(n=>n.ToString()).ToArray());
    private int Page(int x,int top,int w){
        if(draft.Length>0&&!GalleryScope)return Results(x,top,w);
        if(page=="label")return CapturePage(x,top,w);
        if(page=="gallery")return Gallery(x,top,w);
        if(page=="look")return AppearancePage(x,top,w);
        if(page=="record")return RecordingHome(x,top,w);
        if(page=="video")return VideoSettings(x,top,w);
        if(page=="about")return AboutPage(x,top,w);
        if(page=="settings")return GeneralPage(x,top,w);
        if(page=="colors")return ColorPage(x,top,w);
        if(page=="files")return FileSettingsPage(x,top,w);
        if(page=="format")return FormatPage(x,top,w);
        if(page=="region")return RegionOptions(x,top,w);
        if(page=="after")return AfterOptions(x,top,w);
        if(page=="profiles")return ProfilesPage(x,top,w);
        if(page=="binds")return ShortcutsPage(x,top,w);
        if(page=="cloud")return DeliveryPage(x,top,w);
        return CapturePage(x,top,w);
    }
 }
}
