using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Diagnostics;
using System.Linq;
using System.Text;
using System.Windows.Forms;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private string loadedCustom;
    private static string ActivePack=>Path.Combine(Program.Profile,"Active.syi");
    private static string TempPack()=>Path.Combine(Program.Profile,"draft-"+Guid.NewGuid().ToString("N")+".syi");
    private static string StandardPack(string name)=>Path.Combine(Program.Home,"engine",name+".syi");
    private static BinaryReader OpenPack(string file)=>new BinaryReader(new FileStream(LocalAsset.Check(file,false),
        FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete));
    private static HashSet<string> IndexPack(BinaryReader data,Action<string,long,int> register=null){
        if(data.ReadUInt32()!=0x31495953)throw new InvalidDataException();
        var names=new HashSet<string>(StringComparer.Ordinal);
        while(data.BaseStream.Position<data.BaseStream.Length){
            if(names.Count>=128)throw new InvalidDataException();
            string key=Encoding.ASCII.GetString(data.ReadBytes(48)).TrimEnd('\0');
            int planes=data.ReadInt32();
            if((planes!=1&&planes!=4)||data.BaseStream.Length-data.BaseStream.Position<48*48*planes||
               key.Length<2||key.Length>47||!names.Add(key)||key.Count(ch=>ch=='/')!=1||
               key.Any(ch=>!(ch>='a'&&ch<='z'||ch>='A'&&ch<='Z'||ch>='0'&&ch<='9'||ch=='-'||ch=='/')))throw new InvalidDataException();
            register?.Invoke(key.Substring(key.IndexOf('/')+1),data.BaseStream.Position,planes);
            data.BaseStream.Seek(48*48*planes,SeekOrigin.Current);
        }
        if(names.Count==0)throw new InvalidDataException();
        return names;
    }
    private static BinaryReader RecoveryPack(){
        using(var zip=new ZipArchive(typeof(Shell).Assembly.GetManifestResourceStream("ShareY.Desktop"))){
            var entry=zip.GetEntry("classic-backup");
            if(entry==null||entry.Length<4||entry.Length>2*1024*1024)throw new InvalidDataException();
            var result=new MemoryStream((int)entry.Length);
            using(var source=entry.Open())source.CopyTo(result);
            result.Position=0;
            return new BinaryReader(result);
        }
    }
    private void LoadPack(BinaryReader data,bool required=false){
        try{
            IndexPack(data,(key,offset,planes)=>glyphs[key]=(data,offset,planes));
            if(required&&(!glyphs.ContainsKey("capture")||!glyphs.ContainsKey("logo")||
                          !glyphs.ContainsKey("toggle-sidebar")||!glyphs.ContainsKey("close")||
                          !glyphs.ContainsKey("recent")||!glyphs.ContainsKey("settings")))throw new InvalidDataException();
            packStreams.Add(data);
        }catch{data.Dispose();throw;}
    }
    private bool TryPack(string path,bool required=false){
        try{LoadPack(OpenPack(path),required);return true;}
        catch(Exception e)when(e is IOException||e is InvalidDataException||e is UnauthorizedAccessException||e is ArgumentException){
            // IndexPack may already have set some slots before it encountered
            // a malformed entry. Never leave a slot pointing to a closed file.
            ClearIcons();
            return false;
        }
    }
    private void ClassicPack(){
        if(!TryPack(StandardPack("Classic"),true))LoadPack(RecoveryPack(),true);
    }
    private void SyncIcons(string custom){
        ClearIcons();ClassicPack();loadedCustom=custom;
        string next=pack==2?custom:pack==8?StandardPack("Mono"):
            pack>0&&pack<packFiles.Length&&packFiles[pack]!=null?StandardPack(packFiles[pack]):null;
        if((next!=null||pack==2)&&!TryPack(next)){
            ClassicPack();
            Notice(T("Набор недоступен. Используются классические значки."));
        }
    }
    private static int CompilePack(string folder,string target){
        LocalAsset.Check(folder,true);LocalAsset.Check(Program.Profile,true);
        string exe=LocalAsset.Check(Path.Combine(Program.Home,"engine","LiteCapture.exe"),false);
        var start=new ProcessStartInfo(exe,"--make-icons \""+folder.TrimEnd('\\')+"\" \""+target+"\""){
            WorkingDirectory=Path.GetDirectoryName(exe),UseShellExecute=false,CreateNoWindow=true,WindowStyle=ProcessWindowStyle.Hidden};
        using(var child=Process.Start(start)){
            if(!child.WaitForExit(25000)){
                try{child.Kill();child.WaitForExit(3000);}catch(InvalidOperationException){}
                throw new TimeoutException();
            }
            return child.ExitCode;
        }
    }
    private async Task TestPack(Appearance edit,string folder){
        string target=TempPack();
        try{
            int code=await Task.Run(()=>CompilePack(folder,target));
            if(edit!=look)return;
            if(code!=0&&code!=6)throw new ApplicationException("Не найдены подходящие SVG или PNG в папках common и sharey.");
            HashSet<string> entries,classic;
            using(var data=OpenPack(target))entries=IndexPack(data);
            using(var data=RecoveryPack())classic=IndexPack(data);
            var other=classic.Except(entries).ToArray();
            if(other.Length==classic.Count)throw new InvalidDataException();
            edit.DropPack();edit.iconFile=target;target=null;
            edit.missing=other;edit.matched=classic.Count-other.Length;edit.pack=2;
            ShowLook();
            if(code==6)Notice(T("Некоторые файлы значков не удалось прочитать."));
        }finally{RemoveTemporary(target);}
    }
    private void PickPack(){
        using(var d=new FolderBrowserDialog{Description=T("Папка с набором значков"),ShowNewFolderButton=false}){
            if(d.ShowDialog(this)==DialogResult.OK){
                string selected=d.SelectedPath;
                LookAction(edit=>TestPack(edit,selected));
            }
        }
    }
    private void PackFolder(){
        string folder=Path.Combine(Program.Profile,"Icons");
        Directory.CreateDirectory(folder);LocalAsset.Check(folder,true);
        foreach(string sub in new[]{"common","sharey"})Directory.CreateDirectory(Path.Combine(folder,sub));
        var start=new ProcessStartInfo(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"explorer.exe"),
            "\""+folder+"\""){UseShellExecute=false};
#if PREVIEW_TEST
        if(Program.Quiet){testLaunch=start;return;}
#endif
        Process.Start(start)?.Dispose();
    }
    private void PackMenu(){
        var menu=new List<(string,Action,bool)>();
        foreach(int id in new[]{0,1,7,8,4,5,6,2}){
            if(id==2&&look.iconFile==null&&!File.Exists(ActivePack))continue;
            menu.Add((packFiles[id]??T("Свой набор"),()=>{look.pack=id;ShowLook();},id==pack));
        }
        menu.Add((T("Выбрать папку")+"…",PickPack,false));
        menu.Add((T("Открыть папку значков"),PackFolder,false));
        if(look.missing!=null&&look.missing.Length>0)
            menu.Add((T("Недостающие значки")+"…",()=>{
                using(var list=new ReportDialog(this,"Недостающие значки",string.Join(Environment.NewLine,look.missing)))
                    list.ShowDialog(this);
            },false));
        MenuAt("packs",menu);
    }
 }
}
