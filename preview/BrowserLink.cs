using System;
using System.IO;
using System.Collections.Generic;
using System.Diagnostics;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Linq;
using System.Drawing;
using System.Windows.Forms;
using Microsoft.Win32;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private readonly SemaphoreSlim browserLock=new SemaphoreSlim(1);
    private static readonly string[] browsers={"Firefox","Chrome","Edge"};
    private static readonly string[] browserFiles={"firefox.exe","chrome.exe","msedge.exe"};
    private static readonly string[] managerUrls={"about:debugging#/runtime/this-firefox","chrome://extensions/","edge://extensions/"};
    private static string ExtensionDirectory(int i)=>Path.Combine(Program.Home,"Browser",i==0?"Firefox":"Chromium");
    private static string ExtensionSelection(int i)=>i==0?Path.Combine(ExtensionDirectory(i),"manifest.json"):ExtensionDirectory(i);
    private static bool ExtensionReady(int i){
        try{
            string folder=ExtensionDirectory(i);
            foreach(string file in new[]{"manifest.json","background.js","icon.png"})
                LocalAsset.Check(Path.Combine(folder,file),false);
            LocalAsset.Check(Path.Combine(folder,"_locales","en","messages.json"),false);
            return true;
        }catch{return false;}
    }
    private static bool BrowserExecutable(int i,string candidate){
        try{
            if(string.IsNullOrEmpty(candidate)||!string.Equals(Path.GetFileName(candidate),browserFiles[i],StringComparison.OrdinalIgnoreCase))return false;
            string path=LocalAsset.Check(candidate,false);
            string product=FileVersionInfo.GetVersionInfo(path).ProductName;
            return !string.IsNullOrEmpty(product)&&product.IndexOf(browsers[i],StringComparison.OrdinalIgnoreCase)>=0;
        }catch{return false;}
    }
    // Only fixed Windows installation locations and explicit App Paths.
    // No browser profile or search history is opened or enumerated.
    private static string LocateBrowser(int i){
        foreach(var hive in new[]{RegistryHive.CurrentUser,RegistryHive.LocalMachine})
            foreach(var view in new[]{RegistryView.Registry64,RegistryView.Registry32}){
                try{
                    using(var root=RegistryKey.OpenBaseKey(hive,view))
                    using(var key=root.OpenSubKey(@"SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\"+browserFiles[i],false)){
                        string path=(key?.GetValue("") as string)?.Trim().Trim('"');
                        if(BrowserExecutable(i,path))return path;
                    }
                }catch(Exception){}
            }
        string dir=i==0?"Mozilla Firefox":i==1?@"Google\Chrome\Application":@"Microsoft\Edge\Application";
        foreach(var folder in new[]{Environment.SpecialFolder.ProgramFiles,Environment.SpecialFolder.ProgramFilesX86,Environment.SpecialFolder.LocalApplicationData}){
            string path=Path.Combine(Environment.GetFolderPath(folder),dir,browserFiles[i]);
            if(BrowserExecutable(i,path))return path;
        }
        return null;
    }
    private static int DefaultBrowser(){
        try{
            using(var key=Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\Shell\Associations\UrlAssociations\https\UserChoice",false)){
                string id=key?.GetValue("ProgId") as string??"";
                if(id.StartsWith("FirefoxURL",StringComparison.OrdinalIgnoreCase))return 0;
                if(id.StartsWith("ChromeHTML",StringComparison.OrdinalIgnoreCase))return 1;
                if(id.StartsWith("MSEdgeHTM",StringComparison.OrdinalIgnoreCase))return 2;
            }
        }catch(Exception){}
        return -1;
    }
    private int[] browserRows=Array.Empty<int>();
    private string[] browserPaths=new string[3],browserStates=new string[3];
    private bool browserExpanded,browserBusy;
    private int browserDetails=-1,browserRemoval=-1;
#if PREVIEW_TEST
    private Func<int,string,string> simulatedBrowser;
    private readonly List<string> browserOpens=new List<string>();
#endif
    private void ToggleBrowsers(bool open){
        browserExpanded=open;
        browserDetails=-1;
        if(open)DetectBrowsers();
        if(ready&&page=="settings")FocusSetting("settings","browser");
        Invalidate();
    }
    private void DetectBrowsers(){
        if(browserBusy||closing)return;
        browserBusy=true;browserDetails=browserRemoval=-1;
        Guard(async ()=>{
            try{
                var previous=browserPaths;
                var discovery=Task.Run(()=>Enumerable.Range(0,browsers.Length).Select(j=>
                    LocateBrowser(j)??(BrowserExecutable(j,previous[j])?previous[j]:null)).ToArray());
                var states=await ReadBrowserStates();
                var found=await discovery;
                if(closing)return;
                int preferred=DefaultBrowser();
                browserPaths=found;browserStates=states;
                // Keep our own registration removable after a browser was uninstalled.
                browserRows=Enumerable.Range(0,3).Where(j=>found[j]!=null||states[j]=="Current")
                    .OrderByDescending(j=>j==preferred).ToArray();
            }finally{browserBusy=false;if(!closing)Invalidate();}
        });
    }
    private void ChooseBrowser(){
        if(browserBusy)return;
        using(var dialog=new OpenFileDialog{Title=T("Указать браузер"),Filter="Firefox, Chrome, Edge|firefox.exe;chrome.exe;msedge.exe",
            DereferenceLinks=false,CheckFileExists=true,RestoreDirectory=true}){
            if(dialog.ShowDialog(this)!=DialogResult.OK)return;
            int i=Array.FindIndex(browserFiles,name=>Path.GetFileName(dialog.FileName).Equals(name,StringComparison.OrdinalIgnoreCase));
            if(i<0||!BrowserExecutable(i,dialog.FileName)){Warn(T("Выберите Firefox, Chrome или Edge."));return;}
            browserPaths[i]=dialog.FileName;DetectBrowsers();
        }
    }
    private void OpenManager(int i,bool remove){
        string address=remove&&i!=0?managerUrls[i]+"?id=hbcfmjnpkalbhmkajkclhcehjihongek":managerUrls[i];
#if PREVIEW_TEST
        if(Program.Quiet){browserOpens.Add(address);return;}
#endif
        string exe=browserPaths[i];
        if(!BrowserExecutable(i,exe))throw new ApplicationException("Выберите Firefox, Chrome или Edge.");
        Process.Start(new ProcessStartInfo(exe,(i==0?"-new-tab ":"")+address){
            UseShellExecute=false,WorkingDirectory=Path.GetDirectoryName(exe)})?.Dispose();
    }
    private void ShowExtensionFiles(int i){
        if(!ExtensionReady(i))throw new ApplicationException("Папка расширения недоступна. Проверьте файлы Preview.");
        string entry=ExtensionSelection(i);
#if PREVIEW_TEST
        if(Program.Quiet){browserOpens.Add(entry);return;}
#endif
        Process.Start(ExploreSelection(entry))?.Dispose();
    }
    private void ChangeBrowser(int index,string command){
        if(browserBusy||!browserRows.Contains(index))return;
        browserBusy=true;
        Invalidate();
        Guard(async ()=>{
            try{
                bool remove=command=="disconnect";
                if(command!="info"&&!remove&&!ExtensionReady(index)){
                    Warn(T("Папка расширения недоступна. Проверьте файлы Preview."));return;
                }
                string state=await BrowserConnection(index,command);
                browserStates[index]=state;
                if(!ready||page!="settings"||!browserExpanded||closing)return;
                if(state=="Error"){Warn(T("Не удалось проверить подключение."));return;}
                if(state=="Conflict"){
                    // The registered path may belong to another installation.
                    // Never offer a destructive action or try to follow it.
                    browserRemoval=-1;browserDetails=index;
                    FocusSetting("settings","browser-help-"+index);return;
                }
                // A declined confirmation leaves the original state in place.
                if(command=="info"||state!=(remove?"Empty":"Current"))return;
                if(browserPaths[index]==null){
                    browserRows=browserRows.Where(i=>i!=index).ToArray();
                    Notice(T("Связь с ShareY выключена"));return;
                }
                browserDetails=index;browserRemoval=remove?index:-1;
                OpenManager(index,remove);
                if(!remove)ShowExtensionFiles(index);
            }finally{browserBusy=false;if(!closing)Invalidate();}
        });
    }
    private int BrowserGuide(int index,int x,int y,int w){
        if(browserStates[index]=="Conflict"){
            y+=5;
            return y+ExplanationText(T("ShareY не может подтвердить, кому принадлежит подключение. Если вы переносили программу, отключите связь в прежней копии и нажмите «Проверить»."),x,y,w,14)+12;
        }
        bool remove=browserRemoval==index;
        string address=managerUrls[index];
        string instruction=remove?"Найдите ShareY Render и нажмите «Удалить».":index==0?
            "Выберите «Загрузить временное дополнение» и откройте manifest.json. Повторите после перезапуска Firefox.":
            "Включите режим разработчика и загрузите распакованное расширение из папки Chromium.";
        y+=5;
        Label(T(remove?"Как завершить удаление":"Как завершить установку"),R(x,y,w,27),14,c.ink,true);y+=32;
        y+=ExplanationText(T(instruction),x,y,w,14)+10;
        void Step(string id,string icon,string label,string value,Action action,string tip){
            int copy=38;
            var rect=R(x,y,w-copy-8,38);
            Button("browser-"+id,rect,T(label),action,c.button);
            IconAt(icon,x+11,y+11);
            Label(value,R(x+38,y,rect.Width-48,38),14,c.ink);
            var clip=R(x+w-copy,y,copy,38);
            Button("browser-copy-"+id,clip,T(tip),()=>{
                if(!Program.Quiet)Clipboard.SetText(id=="open"?address:ExtensionSelection(index),TextDataFormat.UnicodeText);
                Notice(T("Скопировано"));
            },c.button);
            IconAt("copy-data",clip.Left+11,y+11);
            y+=46;
        }
        Step("open","window","Открыть в браузере",address,()=>OpenManager(index,remove),"Скопировать адрес страницы");
        if(!remove){
            Step("folder","open-folder","Показать файлы",T("Показать файлы")+"   ·   "+(index==0?"manifest.json":"Chromium"),()=>ShowExtensionFiles(index),"Скопировать путь");
            y+=ExplanationText(T("Если расширение загружено, нажмите Alt + Shift + Y на обычной вкладке."),x,y+3,w)+5;
        }
        return y+8;
    }
    private int BrowserSettings(int x,int y,int w){
        var toggle=R(x,y,w,53);
        Button("browser",toggle,T("Расширение для браузера")+" · ShareY Render",()=>ToggleBrowsers(!browserExpanded),c.card,c.line);
        IconAt("window",x+17,y+18);
        int mark=Measure("ShareY Render",14)+18;
        bool showMark=Measure(T("Расширение для браузера"),15,true)+mark<=w-90;
        Label(T("Расширение для браузера"),R(x+48,y,w-90-(showMark?mark:0),53),15,c.ink,true);
        if(showMark)Label("ShareY Render",R(x+w-44-mark,y,mark,53),14,c.sub,false,2);
        Arrow(x+w-23,y+27,browserExpanded);y+=59;
        if(!browserExpanded)return y;
        y+=10;
        string summary=browserRows.Length>0?"Снимки веб-страниц в высоком разрешении. Завершите настройку в браузере.":
            browserBusy?"Проверяем подключение":"Firefox, Chrome и Edge не найдены. Укажите программу вручную.";
        y+=ExplanationText(T(summary),x+4,y,w-8,14)+10;
        int bw=Math.Max(126,new[]{"Установить","Удалить","Сменить копию","Проверить","Отключить"}.Max(label=>Measure(T(label),14))+28);
        foreach(int i in browserRows){
            string state=browserStates[i];
            bool connected=state=="Current",moved=state=="Moved",missing=browserPaths[i]==null,canInstall=state=="Empty";
            bool explain=!missing||state=="Conflict";
            string status=T(state=="Conflict"?"Подключение не подтверждено":missing?"Браузер не найден":connected?"Связь с ShareY включена":
                moved?"Подключена другая копия ShareY":canInstall?"Связь с ShareY выключена":"Не удалось проверить подключение.");
            string action=connected?(missing?"Отключить":"Удалить"):moved?"Сменить копию":canInstall?"Установить":"Проверить";
            bool more=browserDetails==i;
            int edge=Inset(),gap=RowSpace(),field=FieldHeight,actionX=x+w-50-bw;
            int pair=PairHeight(Math.Max(RowHeight(68),field+16));
            bool stack=Math.Max(Measure(status,13),Measure(browsers[i],15,true))>actionX-x-edge-gap;
            int height=stack?pair+field+gap:pair;
            Button("browser-help-"+i,R(x,y,w,height),browsers[i]+" · "+status,()=>{
                browserDetails=more?-1:i;
                if(!more)FocusSetting("settings","browser-help-"+i);
                Invalidate();
            },c.card,c.line,explain&&!browserBusy);
            TextPair(R(x+edge,y,(stack?x+w-44:actionX-gap)-x-edge,pair),browsers[i],status);
            var target=stack?R(x+edge,y+pair,w-2*edge,field):R(actionX,y+(pair-field)/2,bw,field);
            Command("browser-action-"+i,target,null,action,()=>ChangeBrowser(i,
                connected?"disconnect":moved?"switch":canInstall?"connect":"info"),!browserBusy);
            spots[spots.Count-1].name=T(action)+" · "+browsers[i];
            if(explain)Arrow(x+w-24,y+pair/2,more);
            y+=height+gap;
            if(more&&explain)y=BrowserGuide(i,x+14,y,w-28);
        }
        int locate=Math.Max(152,Measure(T("Указать браузер"),14)+50);
        int refresh=Math.Max(123,Measure(T("Обновить"),14)+50);
        y+=5;
        Command("detect",R(x,y,Math.Min(w-locate-8,refresh),36),"refresh","Обновить",DetectBrowsers,!browserBusy);
        Command("browser-file",R(x+w-locate,y,locate,36),"open-folder","Указать браузер",ChooseBrowser,!browserBusy);
        return y+50;
    }
    private static string BrowserState(string result)=>result=="Empty"||result=="Current"||result=="Conflict"||result=="Moved"?result:"Error";
    private async Task<string[]> ReadBrowserStates(){
        // Read-only discovery incurs one worker launch, even with several browsers.
        var states=(await BrowserConnection(-1,"info")).Split('|');
        return states.Length==browsers.Length?states.Select(BrowserState).ToArray():Enumerable.Repeat("Error",browsers.Length).ToArray();
    }
    private async Task<string> BrowserConnection(int i,string command){
        bool batch=i==-1&&command=="info";
        if(!batch&&(uint)i>=browsers.Length)throw new InvalidDataException();
        if(command!="info"&&command!="connect"&&command!="disconnect"&&command!="switch")throw new InvalidDataException();
#if PREVIEW_TEST
        if(Program.Quiet&&simulatedBrowser!=null)return batch?
            string.Join("|",Enumerable.Range(0,browsers.Length).Select(j=>simulatedBrowser(j,command))):simulatedBrowser(i,command);
#endif
        if(Program.Quiet&&command!="info")throw new InvalidDataException();
        string host=Path.Combine(Program.Home,"engine","LiteCapture.exe"),status="Error";
        await browserLock.WaitAsync();
        try{
            if(closing)return "Error";
            status=await Task.Run(()=>{
                var settings=new ProcessStartInfo(host,"--preview-browser "+(batch?"all":i.ToString())+" "+command){
                    UseShellExecute=false,CreateNoWindow=true,RedirectStandardOutput=true,WorkingDirectory=Program.Home
                };
                using(var worker=Process.Start(settings))
                using(var output=worker.StandardOutput){
                    // Discovery is read-only. Mutations wait for the human
                    // confirmation in the worker and must never time out.
                    if(command=="info"&&!worker.WaitForExit(12000)){
                        try{worker.Kill();worker.WaitForExit(1500);}catch(InvalidOperationException){}catch(System.ComponentModel.Win32Exception){}
                        return "Error";
                    }
                    worker.WaitForExit();if(worker.ExitCode!=0)return "Error";
                    string result=output.ReadLine();
                    return batch?result??"Error":BrowserState(result);
                }
            });
        }catch(IOException){}catch(System.ComponentModel.Win32Exception){}
        finally{browserLock.Release();}
        return status;
    }
 }
}
