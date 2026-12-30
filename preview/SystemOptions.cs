using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private int launchState=-1;
    private bool startupWindow,startupDetails,diagnosticOpen,systemWaiting;
    private string otherPreview="";
    private long[] lastTimings;
    private long privateBytes,residentBytes;
    private void SystemInfo(int state,int show,string text){
        systemWaiting=false;
        if(!ready||closing)return;
        var rows=text.Split('\n');
        // Open once per new conflict. Polls and diagnostic refreshes must
        // respect an explicit collapse while the status and path are stable.
        if(state>=2&&(state!=launchState||state==2&&!string.Equals(otherPreview,rows[0],StringComparison.OrdinalIgnoreCase)))
            startupDetails=true;
        launchState=state;startupWindow=show==1;otherPreview=rows[0];
        lastTimings=rows.Last().Split(',').Select(t=>long.TryParse(t,out var n)?n:0).ToArray();
        // PROCESS_MEMORY_COUNTERS_EX2 on x64 already returns both numbers.
        // Avoid a separate system-wide process snapshot for PrivateMemorySize64.
        var values=new ulong[12];values[0]=96;
        var current=GetCurrentProcess();
        bool full=ReadProcessCounters(current,values,96);
        residentBytes=full?(long)values[10]:0;
        if(!full)values[0]=80;
        privateBytes=full||ReadProcessCounters(current,values,80)?(long)values[9]:0;
        Invalidate();
    }
    [System.Runtime.InteropServices.DllImport("kernel32.dll")]
    private static extern IntPtr GetCurrentProcess();
    [System.Runtime.InteropServices.DllImport("kernel32.dll",EntryPoint="K32GetProcessMemoryInfo")]
    private static extern bool ReadProcessCounters(IntPtr h,[System.Runtime.InteropServices.In,System.Runtime.InteropServices.Out]ulong[] data,int bytes);
    private void QuerySystem(int test=0){
        if(!systemWaiting&&ready&&!closing)systemWaiting=Program.Send(Op.SystemInfo,Program.Quiet?test:0);
    }
    private void ChangeLaunch(bool enable,bool window,string replace=""){
        if(systemWaiting||launchState<0||launchState>2||!ready)return;
        if(launchState==2&&(replace.Length==0||replace!=otherPreview))return;
        if(!Program.Send(Op.Startup,enable?1:0,window?1:0,text:replace))throw new IOException();
        systemWaiting=true;
    }
    private void ChooseLaunch(){
        if(launchState==1){ChangeLaunch(false,false);return;}
        if(launchState==0)MenuAt("startup",("Запустить в трее",()=>ChangeLaunch(true,false)),("Открыть «Захват»",()=>ChangeLaunch(true,true)));
        else if(launchState==2){
            string from=otherPreview;
            bool window=startupWindow;
            if(Confirm(this,T("Сменить копию?"),from+"\n\n→  "+Application.ExecutablePath+"\n\n"+T(window?"Открыть «Захват»":"Запустить в трее"),T("Сменить копию")))
                ChangeLaunch(true,window,from);
        }else QuerySystem();
    }
    private void AboutAction(string item){
        const string author="https://t.me/bodr1ng";
        string target;
        switch(item){
            case "author":target=author;break;
            case "program":target=Program.Home;break;
            case "data":target=Program.Profile;break;
            case "licenses":target=Path.Combine(Program.Home,"licenses");break;
            case "fonts":target=Path.Combine(Program.Home,"Fonts");break;
            case "icons":target=Path.Combine(Program.Home,"IconPacks");break;
            case "credits":SeeCredits();return;
            default:throw new InvalidDataException();
        }
        if(target!=author&&(!Directory.Exists(target)||(File.GetAttributes(target)&FileAttributes.ReparsePoint)!=0))
            throw new ApplicationException("Папка не найдена.");
        var launch=new ProcessStartInfo(target){UseShellExecute=true,Verb="open"};
#if PREVIEW_TEST
        if(Program.Quiet){qaExternal=target;testLaunch=launch;return;}
#endif
        Process.Start(launch)?.Dispose();
    }
    private static string[] CreditFiles(){
        var result=new List<string>();
        foreach(string relative in new[]{"licenses","Fonts","IconPacks"}){
            string folder=Path.Combine(Program.Home,relative);
            if(!Directory.Exists(folder))continue;
            var dirs=new Stack<DirectoryInfo>();dirs.Push(new DirectoryInfo(folder));
            while(dirs.Count!=0&&result.Count<256){
                var d=dirs.Pop();
                if((d.Attributes&FileAttributes.ReparsePoint)!=0)continue;
                foreach(var f in d.GetFiles()){
                    string n=f.Name.ToLowerInvariant();
                    if(relative=="licenses"||n.Contains("license")||n.Contains("copyright")||n.Contains("notice"))
                        result.Add(f.FullName.Substring(Program.Home.Length));
                }
                foreach(var sub in d.GetDirectories())dirs.Push(sub);
            }
        }
        result.Sort(StringComparer.OrdinalIgnoreCase);return result.ToArray();
    }
    private string iniFile;
    private bool iniWriting,iniOverwrite;
    private int iniIgnored;
    private bool iniPending,iniReady;
    private Dictionary<string,int> iniValues;
    private string iniResult="";
#if PREVIEW_TEST
    private string qaIniFile,qaExternal;
#endif
    private string PickIni(bool save){
#if PREVIEW_TEST
        if(Program.Quiet)return qaIniFile;
#endif
        using(FileDialog d=save?(FileDialog)new SaveFileDialog{OverwritePrompt=true,FileName="ShareY-Settings.ini"}:new OpenFileDialog{CheckFileExists=true}){
            d.Filter=T("Настройки ShareY")+" (*.ini)|*.ini";d.DefaultExt="ini";d.AddExtension=true;
            d.Title=T(save?"Экспорт общих настроек":"Импорт общих настроек");d.RestoreDirectory=true;
            return d.ShowDialog(this)==DialogResult.OK?d.FileName:null;
        }
    }
    private void ManageIni(bool save){
        if(iniPending)return;
        iniReady=false;iniWriting=save;iniValues=null;iniResult="";
        var file=PickIni(iniWriting);
        if(string.IsNullOrEmpty(file))return;
        string dir=Path.GetDirectoryName(file);
        if(!Path.GetExtension(file).Equals(".ini",StringComparison.OrdinalIgnoreCase)||!GalleryProfile.LocalDirectory(dir)||
            file.Length>245||File.Exists(file)&&(File.GetAttributes(file)&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)
            throw new ApplicationException("Выберите локальный INI-файл вне папки программы.");
        iniOverwrite=save&&LocalAsset.CheckIniExport(file,false);
        iniFile=file;
        if(!Program.Send(Op.Transfer))throw new IOException();
        iniPending=true;
    }
    private static string ReadLocalIni(string file){
        using(var stream=new FileStream(file,FileMode.Open,FileAccess.Read,FileShare.Read)){
            if(stream.Length<1||stream.Length>1048576)throw new InvalidDataException();
            using(var sr=new StreamReader(stream,new UTF8Encoding(false,true),true)){
                string text=sr.ReadToEnd();
                if(text.Contains('\0'))throw new InvalidDataException();
                return text;
            }
        }
    }
    // Build the allowlist from the engine's cross-platform interchange format.
    // The global key switch is machine specific for a side-by-side Preview.
    private void TransferResult(int step,int count,string text){
        iniPending=false;
        if(count<1){IniFeedback(T("Проверьте формат и значения в секции [Lite]."));return;}
        if(step==1){
            if(page!="settings"||!ready||iniValues==null||iniValues.Count!=count)return;
            iniReady=true;
            string list=string.Join(Environment.NewLine,text.Split(',').Where(iniValues.ContainsKey).Select(k=>k+"   →   "+iniValues[k]));
            string report=T("Будут применены")+"   "+count+"     ·     "+T("Пропущено")+"   "+iniIgnored+"\n\n"+list;
            string warning=SaveNotice(iniValues.TryGetValue("Save",out var save)?save:Value("Save"),iniValues.TryGetValue("Copy",out var copy)?copy:Value("Copy"),true);
            if(warning.Length!=0)report=warning+"\n\n"+report;
            iniResult=report;
#if PREVIEW_TEST
            if(Program.Quiet)return;
#endif
            using(var dialog=new ReportDialog(this,"Импорт общих настроек",report,true)){
                if(dialog.ShowDialog(this)==DialogResult.OK)CommitIni();
                else{iniReady=false;iniValues=null;}
            }
            return;
        }
        if(step==2){IniFeedback(T("Общие настройки применены"));return;}
        string file=iniFile;iniFile=null;
        if(string.IsNullOrEmpty(file))return;
        try{
            string[] fields=text.Split(new[]{'\r','\n'},StringSplitOptions.RemoveEmptyEntries)
                .Where(x=>x.Contains('=')&&!x.StartsWith("Keys=",StringComparison.OrdinalIgnoreCase)).ToArray();
            if(iniWriting){
                LocalAsset.WriteText(file,"[Lite]\r\n"+string.Join("\r\n",fields)+"\r\n",iniOverwrite,false);
                IniFeedback(T("Настройки сохранены в INI"));return;
            }
            var allowed=new HashSet<string>(fields.Select(x=>x.Split('=')[0]),StringComparer.OrdinalIgnoreCase);
            string body=ReadLocalIni(file);
            var clean=new StringBuilder("[Lite]\r\n");
            bool active=false,seen=false;iniIgnored=0;
            iniValues=new Dictionary<string,int>(StringComparer.OrdinalIgnoreCase);
            foreach(var part in body.Split('\n','\r')){
                var line=part.Trim();
                if(line.Length==0||line[0]=='#'||line[0]==';')continue;
                if(line[0]=='['){
                    if(!line.EndsWith("]"))throw new InvalidDataException();
                    active=line.Equals("[Lite]",StringComparison.OrdinalIgnoreCase);
                    if(active&&seen)throw new InvalidDataException();seen|=active;
                    continue;
                }
                int eq=line.IndexOf('=');
                if(active&&eq<1)throw new InvalidDataException();
                if(!active||!allowed.Contains(line.Substring(0,eq).Trim())){iniIgnored++;continue;}
                string raw=line.Substring(eq+1).Trim();
                if(!int.TryParse(raw,NumberStyles.AllowLeadingSign,CultureInfo.InvariantCulture,out int v))
                    throw new InvalidDataException();
                string key=line.Substring(0,eq).Trim();
                if(iniValues.ContainsKey(key))throw new InvalidDataException();
                iniValues.Add(key,v);
                clean.Append(key).Append('=').Append(v).Append('\n');
                if(clean.Length>8191)throw new InvalidDataException();
            }
            if(!seen||!Program.Send(Op.Transfer,1,text:clean.ToString()))throw new InvalidDataException();
            iniPending=true;
        }catch(ApplicationException e)when(iniWriting){IniFeedback(T(e.Message));}
        catch(Exception){IniFeedback(T(iniWriting?"Не удалось записать файл. Проверьте доступ.":"Проверьте формат и значения в секции [Lite]."));}
    }
    private void CommitIni(){
        if(!iniReady||iniPending||page!="settings"||!ready||iniValues==null)return;
        iniReady=false;iniValues=null;
        if(!Program.Send(Op.Transfer,2))throw new IOException();
        iniPending=true;
    }
    private void IniFeedback(string text){
        iniReady=false;iniValues=null;iniResult=text;
        Notice(text);Invalidate();
    }
 }
}
