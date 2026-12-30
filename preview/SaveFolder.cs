using System;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Windows.Forms;
using Microsoft.Win32.SafeHandles;

namespace ShareYPreview {
 internal sealed partial class Shell {
    [DllImport("kernel32.dll",EntryPoint="CreateFileW",CharSet=CharSet.Unicode,SetLastError=true)]
    private static extern SafeFileHandle OpenFolderAccess(string path,uint access,uint share,IntPtr security,int disposition,uint flags,IntPtr template);
    private static bool ReservedDeviceName(string component){
        string name=component.Split('.')[0].TrimEnd().ToUpperInvariant();
        return name=="CON"||name=="NUL"||name=="AUX"||name=="PRN"||name=="CONIN$"||name=="CONOUT$"||
            name.Length==4&&(name.StartsWith("COM",StringComparison.Ordinal)||name.StartsWith("LPT",StringComparison.Ordinal))&&
            "0123456789¹²³".Contains(name[3]);
    }
    // Parse before probing. In particular, entering a UNC path is not consent
    // to contact a machine. Network roots are save-only, never gallery sources.
    private static bool ParseFolder(string input,out string path,out bool network){
        path="";network=false;
        string s=(input??"").Trim();
        if(s.Length>1&&s[0]=='"'&&s[s.Length-1]=='"')s=s.Substring(1,s.Length-2);
        s=s.Replace('/','\\').TrimEnd('\\');
        if(s.Length<4||s.Length>245||s.IndexOfAny(Path.GetInvalidPathChars())>=0||s.IndexOfAny(new[]{'*','?'})>=0)return false;
        bool unc=s.StartsWith(@"\\",StringComparison.Ordinal);
        if(!unc&&(!(s[0]>='a'&&s[0]<='z'||s[0]>='A'&&s[0]<='Z')||s[1]!=':'||s[2]!='\\'))return false;
        string[] parts=s.Substring(unc?2:3).Split('\\');
        if(unc&&parts.Length<2)return false;
        foreach(string p in parts){
            if(string.IsNullOrWhiteSpace(p)||p.Contains(":")||p.EndsWith(".",StringComparison.Ordinal)||p.EndsWith(" ",StringComparison.Ordinal))return false;
            if(ReservedDeviceName(p))return false;
        }
        try{
            string dir=unc?s:Path.GetFullPath(s);
            if(!string.Equals(dir,s,StringComparison.OrdinalIgnoreCase))return false;
            if((dir+"\\").StartsWith(Program.Home,StringComparison.OrdinalIgnoreCase)&&
               !(Program.Quiet&&dir.StartsWith(Program.Profile+"\\",StringComparison.OrdinalIgnoreCase)))return false;
            if(unc){
                if(parts[0].IndexOfAny(new[]{'@','#',' '})>=0)return false;
                network=true;
            }else network=new DriveInfo(dir.Substring(0,3)).DriveType==DriveType.Network;
            path=dir;return true;
        }catch(Exception){return false;}
    }
    private static string CheckOutputFolder(string path,bool network){
        if(Program.Quiet&&(network||!path.StartsWith(Program.Profile+"\\",StringComparison.OrdinalIgnoreCase)))return "Недоступная папка.";
        if(!Directory.Exists(path))return "Папка не найдена или недоступна.";
        if(!network&&!GalleryProfile.LocalDirectory(path))return "Недоступная папка.";
        try{
            var dir=new DirectoryInfo(path);
            do{
                if((dir.Attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)return "Недоступная папка.";
                dir=dir.Parent;
            }while(dir!=null);
            // FILE_ADD_FILE on an existing directory checks permissions without
            // leaving a test file, or changing contents or modified dates.
            using(var h=OpenFolderAccess(path,2,7,IntPtr.Zero,3,0x02200000,IntPtr.Zero))
                return h.IsInvalid?"Нет доступа для записи.":"";
        }catch(Exception){return "Недоступная папка.";}
    }
    private sealed class FolderDialog : OptionsDialog {
        private readonly TextBox box;
        private readonly Label status;
        private readonly DesktopButton ok,choose;
        internal string Result;
        private bool checking;
        private const string LocalInfo="Сохранённые файлы останутся на прежнем месте.";
        private const string NetworkInfo="Сетевая папка используется только для записи. Галерея и автоочистка её не сканируют.";
        private const string BadPath="Введите полный путь к папке.";
        internal FolderDialog(Shell host):base(host,"Папка снимков",EditorWidth(host,576),225){
            int y=Pad,button=FooterWidth("Отмена","Сохранить","Выбрать…","Подключиться");
            Block("Сохранять новые снимки в папку",ref y,true);y+=Gap;
            box=Input("Папка снимков",y,host.catalog.Root,245,Span-button-Gap);
            choose=ButtonAt("Выбрать…",width-Pad-button,y,button,Pick);
            y+=FieldH+Gap;
            status=Block(LocalInfo,ref y,false,NetworkInfo,BadPath,"Папка не найдена или недоступна.","Нет доступа для записи.");
            ok=Footer(y+Pad,minWidth:button,rule:false);ok.DialogResult=DialogResult.None;
            choose.Bounds=new System.Drawing.Rectangle(ok.Left,choose.Top,ok.Width,ok.Height);
            ok.Click+=(s,e)=>Verify();
            box.TextChanged+=(s,e)=>Describe();Describe();
            Shown+=(s,e)=>{box.Focus();box.SelectAll();};
        }
        private void Pick(){
            using(var d=new FolderBrowserDialog{Description=L("Папка снимков"),ShowNewFolderButton=true}){
                if(ParseFolder(box.Text,out string path,out bool network)&&!network)d.SelectedPath=path;
                if(d.ShowDialog(this)==DialogResult.OK)box.Text=d.SelectedPath;
            }
        }
        private void Describe(){
            bool valid=ParseFolder(box.Text,out _,out var network);
            ok.Enabled=valid&&!checking;
            ok.Text=L(network?"Подключиться":"Сохранить");ok.AccessibleName=ok.Text;
            status.Text=L(!valid?BadPath:network?NetworkInfo:LocalInfo);
            status.ForeColor=valid?palette.sub:palette.accent;
        }
        private async void Verify(){
            if(checking||!ParseFolder(box.Text,out string target,out bool network))return;
            checking=true;ok.Enabled=choose.Enabled=box.Enabled=false;status.ForeColor=palette.sub;status.Text=L("Проверка доступа…");
            try{
                var probe=Task.Run(()=>CheckOutputFolder(target,network));
                var completed=await Task.WhenAny(probe,Task.Delay(9000));
                if(IsDisposed||!Visible)return;
                var error=completed==probe?await probe:"Папка не отвечает.";
                if(error!=""){status.ForeColor=palette.accent;status.Text=L(error);return;}
                Result=target;DialogResult=DialogResult.OK;
            }catch(Exception){
                if(!IsDisposed){status.ForeColor=palette.accent;status.Text=L("Недоступная папка.");}
            }finally{
                checking=false;if(!IsDisposed)ok.Enabled=choose.Enabled=box.Enabled=true;
            }
        }
    }
    private void ChooseFolder(){
        using(var dialog=new FolderDialog(this)){
            if(dialog.ShowDialog(this)!=DialogResult.OK||dialog.Result==null)return;
            if(dialog.Result!=catalog.Root&&!Program.Send(Op.Folder,++changeId,text:dialog.Result))throw new IOException();
        }
    }
 }
}
