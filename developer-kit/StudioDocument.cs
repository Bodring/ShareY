using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using ShareYPreview;

// The editor has no reference to the ShareY executable. Only the layout grammar is shared.
internal sealed class StudioDocument {
    internal static readonly Dictionary<string,string> Actions = new Dictionary<string,string> {
        {"annotate","С разметкой / без разметки"},{"ocr","Текст с экрана"},{"qr","Считать QR"},
        {"repeat","Та же область"},{"scroll","С прокруткой"},{"multi","Несколько областей"},
        {"part","Часть окна 1:1"},{"hidpi","Окно HiDPI"},{"choose","Выбрать окно"},{"picker","Пипетка"},
        {"project","Открыть проект"},{"pdf","PDF"},{"browser","Расширение"},{"region","Захват области"}
    };
    internal static readonly Dictionary<string,string> Titles = new Dictionary<string,string> {
        {"label","Захват"},{"record","Запись экрана"},{"gallery","Галерея"},{"picker","Пипетка"},
        {"settings","Общие"},{"region","Захват области"},{"after","После захвата"},{"binds","Горячие клавиши"},
        {"format","Формат файла"},{"files","Файлы и папки"},{"profiles","Профили"},{"look","Внешний вид"},
        {"colors","Пипетка и HDR"},{"video","Видео и GIF"},{"browser","Расширение"},{"about","О программе"},{"help","Справка"}
    };
    internal static readonly string[] Frames={"M1","M2","M3a"};
    internal Dictionary<string,string> Tools=new Dictionary<string,string>();
    internal HashSet<string> Known=new HashSet<string>();
    internal LayoutSpec Model=new LayoutSpec();
    internal string Name="Новая раскладка";
    private string saved;
    private readonly Stack<LayoutSpec> undo=new Stack<LayoutSpec>(),redo=new Stack<LayoutSpec>();
    internal StudioDocument(){saved=Encode(Model);}
    internal bool Changed {get{return saved!=Encode(Model);}}
    internal bool CanUndo {get{return undo.Count>0;}}
    internal bool CanRedo {get{return redo.Count>0;}}
    internal string Caption(string id,bool quick){
        id=LayoutSpec.Key(id);
        string title;
        if(Tools.TryGetValue(id,out title))return title;
        if((quick?Actions:Titles).TryGetValue(id,out title))return title;
        return id;
    }
    internal string[] Missing {
        get{return Model.Quick.Concat(Model.Navigation).Distinct().Where(k=>Tools.ContainsKey(k)&&!Known.Contains(k)).ToArray();}
    }
    internal static Dictionary<string,string> Fields(LayoutSpec value){
        return new Dictionary<string,string>{
            {"api","2"},{"frame",Frames[value.Frame-1]},{"density",value.Dense?"compact":"normal"},
            {"quick",string.Join(",",value.Quick)},{"sidebar",string.Join(",",value.Navigation)},
            {"sections",string.Join(",",value.Sections)}
        };
    }
    internal static string Encode(LayoutSpec value){
        return "[layout]\n"+string.Join("\n",Fields(value).Select(kv=>kv.Key+"="+kv.Value))+"\n";
    }
    internal void Change(Action<LayoutSpec> edit){
        var v=Model;
        var copy=new LayoutSpec{Quick=v.Quick.ToArray(),Navigation=v.Navigation.ToArray(),Sections=v.Sections.ToArray(),Frame=v.Frame,Dense=v.Dense};
        edit(copy);
        var next=LayoutSpec.Parse(Fields(copy),Actions.Keys,Tools.Keys);
        if(Encode(next)==Encode(v))return;
        undo.Push(v);redo.Clear();Model=next;
    }
    internal void Restore(bool forward){
        var src=forward?redo:undo;
        if(src.Count==0)return;
        (forward?undo:redo).Push(Model);Model=src.Pop();
    }
    private static void LocalFile(string file,bool export){
        string full=Path.GetFullPath(file);
        if(!full.EndsWith(".ini",StringComparison.OrdinalIgnoreCase)||full.StartsWith(@"\\",StringComparison.Ordinal)||
           full.IndexOf(':',2)>=0||new DriveInfo(Path.GetPathRoot(full)).DriveType==DriveType.Network)
            throw new InvalidDataException("Выберите локальный файл INI.");
        if(export&&Path.GetFileName(full).Equals("active.ini",StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("Сохраните раскладку под другим именем. active.ini используется программой.");
        for(var parent=new DirectoryInfo(Path.GetDirectoryName(full));parent!=null;parent=parent.Parent){
            if((parent.Attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline|FileAttributes.Device))!=0)
                throw new InvalidDataException("Выберите обычную локальную папку.");
            if(export&&(File.Exists(Path.Combine(parent.FullName,"ShareY.exe"))||
                        File.Exists(Path.Combine(parent.FullName,"ShareY Preview.exe"))))
                throw new InvalidDataException("Сохраните INI за пределами папки программы.");
        }
        if(File.Exists(full)&&(File.GetAttributes(full)&(FileAttributes.ReparsePoint|FileAttributes.Offline|FileAttributes.Device))!=0)
            throw new InvalidDataException("Укажите обычный локальный файл.");
    }
    private static void ReadPresetTools(IDictionary<string,string> fields,Dictionary<string,string> tools){
        foreach(var field in new[]{"quick","sidebar"}){
            string ids;if(!fields.TryGetValue(field,out ids))continue;
            foreach(var id in ids.Split(',')){
                if(!id.StartsWith("tool.",StringComparison.Ordinal))continue;
                OptionalTool.ValidateId(id.Substring(5));
                if(!tools.ContainsKey(id))tools.Add(id,id);
            }
        }
    }
    internal void Open(string file){
        LocalFile(file,false);
        bool active=Path.GetFileName(file).Equals("active.ini",StringComparison.OrdinalIgnoreCase);
        var rows=LayoutSpec.ReadDocument(file,active);
        var tools=new Dictionary<string,string>();
        if(active){
            foreach(var row in rows.Where(k=>k.Key!="layout")){
                var tool=new OptionalTool(row.Key.Substring(5),row.Value);
                tools.Add(row.Key,tool.Caption(0));
            }
        }else{
            foreach(string id in Known)tools.Add(id,Tools[id]);
            ReadPresetTools(rows["layout"],tools);
        }
        var next=LayoutSpec.Parse(rows["layout"],Actions.Keys,tools.Keys);
        if(active)Known=new HashSet<string>(tools.Keys);
        Tools=tools;Model=next;undo.Clear();redo.Clear();
        Name=Path.GetFileName(file);saved=Encode(next);
    }
    internal void Save(string file){
        LocalFile(file,true);
        bool exists=File.Exists(file);
        if(exists){
            // Replacing an unrelated configuration is never an export operation.
            var prev=LayoutSpec.ReadDocument(file,false)["layout"];
            var tools=new Dictionary<string,string>();
            ReadPresetTools(prev,tools);
            LayoutSpec.Parse(prev,Actions.Keys,tools.Keys);
        }
        var next=LayoutSpec.Parse(Fields(Model),Actions.Keys,Tools.Keys);
        string temp=Path.Combine(Path.GetDirectoryName(Path.GetFullPath(file)),Guid.NewGuid().ToString("N")+".tmp");
        var data=new UTF8Encoding(false,true).GetBytes(Encode(next));
        try{
            using(var s=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){s.Write(data,0,data.Length);s.Flush(true);}
            if(exists)File.Replace(temp,file,null);
            else File.Move(temp,file);
        }finally{if(File.Exists(temp))File.Delete(temp);}
        Name=Path.GetFileName(file);saved=Encode(next);
    }
}
