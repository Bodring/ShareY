using System;
using System.IO;
using System.Text;
using System.Linq;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Windows.Forms;
using System.Threading;
using System.Security.Cryptography;

namespace ShareYPreview {
 internal sealed partial class Shell {
    [DllImport("ShareY.Core.dll",CallingConvention=CallingConvention.Winapi,ExactSpelling=true)]
    private static extern int PV_Store([In,Out]byte[] bytes,[Out]int[] counts,IntPtr cancel);
    private static string StoreFile=>Path.Combine(Program.Profile,"upload.bin");
    private sealed class DestinationState {
        internal string version="",address="",user="";
        internal int mode,kind,flags,last,active,failed,other;
        internal bool corrupt;
        internal bool Exists=>version!="";
        internal bool HasSecret=>(flags&1)!=0;
        internal bool HasQueue=>active!=0||failed!=0||other!=0;
        internal string Name=>TargetName(kind,address);
    }
    private sealed class DestinationDraft {
        internal string address="",user="",password="",revision="";
        internal int kind;
        internal bool Existing(DestinationState state)=>state!=null&&state.Exists&&!state.corrupt&&
            state.version==revision&&state.kind==kind&&state.address==address&&state.user==user;
    }
    private string cloudRevision;
    private bool storeActive;
    private DestinationState destination;
    private System.Windows.Forms.Timer storageTimer;
    private ManualResetEvent cancelTest;
    private bool CloudActive=>destination!=null&&destination.mode!=0&&!destination.corrupt;
    private bool CloudPage=>page=="cloud"||page=="files";
    private static string RevisionOf(string path){
        try{
            var f=new FileInfo(path);
            return f.Exists?f.LastWriteTimeUtc.Ticks+"-"+f.Length:"";
        }catch{return "?";}
    }
    private static string DestinationVersion(){
        var path=StoreFile;
        if(!File.Exists(path))return "";
        try{
            using(var stream=new FileStream(LocalAsset.Check(path,false),FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete))
            using(var digest=SHA256.Create()){
                if(stream.Length>65536)return "?";
                return Convert.ToBase64String(digest.ComputeHash(stream));
            }
        }catch{return "?";}
    }
    private static string StorageVersion(){
        string dir=Path.Combine(Program.Profile,"uploads");
        return DestinationVersion()+"/"+RevisionOf(Path.Combine(Program.Profile,"upload.status"))+"/"+
            (Directory.Exists(dir)?Directory.GetLastWriteTimeUtc(dir).Ticks:0);
    }
    private static Dictionary<string,string> ClientFolders(){
        var dirs=new Dictionary<string,string>();
        if(Program.Quiet)return dirs;
        var root=Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
        if(string.IsNullOrEmpty(root))return dirs;
        void Add(int n,params string[] options){
            var path=options.FirstOrDefault(value=>!string.IsNullOrEmpty(value)&&Path.IsPathRooted(value)&&Directory.Exists(value));
            if(path!=null)dirs[n.ToString()]=path;
        }
        Add(5,Path.Combine(root,"Google Drive"),Path.Combine(root,"Мой диск"));
        Add(6,Environment.GetEnvironmentVariable("OneDrive"),Path.Combine(root,"OneDrive"));
        Add(7,Path.Combine(root,"Dropbox"));
        Add(8,Path.Combine(root,"MEGA"),Path.Combine(root,"MEGAsync"));
        return dirs;
    }
    private static void WritePart(byte[] data,int index,int max,string text){
        if(text.Length>max||text.IndexOf('\0')>=0||text.Any(char.IsControl))throw new InvalidDataException();
        Encoding.Unicode.GetBytes(text,0,text.Length,data,index);
    }
    private static string ReadPart(byte[] data,int index,int max)=>Encoding.Unicode.GetString(data,index,max*2).Split('\0')[0];
    private static int StoreCall(byte[] data,int op,int mode,int provider,int flags,int[] counts,ManualResetEvent cancel=null){
        Array.Clear(data,0,20);
        Buffer.BlockCopy(new[]{op,mode,provider,flags},0,data,0,16);
        return PV_Store(data,counts,cancel==null?IntPtr.Zero:cancel.SafeWaitHandle.DangerousGetHandle());
    }
    private static bool SyncFolder(int kind)=>kind==0||kind>=5&&kind<=8;
    private static bool UsesLogin(int kind)=>kind==1||kind==2||kind==4;
    private static string FixedHost(int kind)=>kind==1?"webdav.yandex.ru":kind==4?"webdav.cloud.mail.ru":"";
    private static string TargetName(int kind,string address){
        if(string.IsNullOrEmpty(address))return "";
        if(SyncFolder(kind)||kind==9)return address;
        return Uri.TryCreate(address,UriKind.Absolute,out var uri)?uri.Authority:"";
    }
    private static bool InsideFolder(string path,string parent){
        return (Path.GetFullPath(path).TrimEnd('\\')+"\\").StartsWith(Path.GetFullPath(parent).TrimEnd('\\')+"\\",StringComparison.OrdinalIgnoreCase);
    }
    private static bool IsMailAddress(string value){
        int at=value.IndexOf('@');
        return at>0&&at==value.LastIndexOf('@')&&value.IndexOf('.',at)>at+1&&!value.EndsWith(".")&&value.All(ch=>!char.IsWhiteSpace(ch));
    }
    private void CheckDestination(DestinationDraft d){
        if(d==null||d.kind<0||d.kind>9||string.IsNullOrWhiteSpace(d.address)||d.address.Length>2048||d.user.Length>256||
           d.password.Length>4096||d.address.Any(char.IsControl)||d.user.Any(char.IsControl)||d.password.Any(char.IsControl))
            throw new ApplicationException("Проверьте поля подключения.");
        string path=d.address;
        if(SyncFolder(d.kind)){
            if(path.Length<3||path.StartsWith(@"\\?\")||path.StartsWith(@"\\.\")||
               !(path[1]==':'&&path[2]=='\\'&&char.IsLetter(path[0])||path.StartsWith(@"\\")&&path.Substring(2).Split('\\').Count(s=>s!="")>=2)||
               path.IndexOfAny(Path.GetInvalidPathChars())>=0||path.IndexOf(':',2)>=0||path.IndexOfAny(new[]{'*','?'})>=0)
                throw new ApplicationException("Укажите полный путь к папке.");
            if(InsideFolder(path,Program.Home)&&!Program.Quiet)
                throw new ApplicationException("Укажите отдельную папку вне каталога программы.");
            if(InsideFolder(path,catalog.Root)||catalog.Archives.Any(a=>InsideFolder(path,a)))
                throw new ApplicationException("Укажите другую папку для отправки копий.");
            if(d.password!=""||d.user!="")throw new InvalidDataException();
        }else if(d.kind==9){
            int colon=path.IndexOf(':');
            if(colon<2||path.LastIndexOf(':')!=colon||path.Contains("..")||!char.IsLetterOrDigit(path[0])||
                path.IndexOfAny(new[]{'\\','"','?','*','|'})>=0||path.Take(colon).Any(ch=>!char.IsLetterOrDigit(ch)&&!"_ -.".Contains(ch)))
                throw new ApplicationException("Введите адрес вида drive:Screenshots.");
            if(!Path.GetFileName(d.user).Equals("rclone.exe",StringComparison.OrdinalIgnoreCase)||d.password!="")
                throw new ApplicationException("Выберите локальный файл rclone.exe.");
            try{LocalAsset.Check(d.user,false);}
            catch{throw new ApplicationException("Выберите локальный файл rclone.exe.");}
        }else{
            string host=FixedHost(d.kind);
            if(!Uri.TryCreate(path,UriKind.Absolute,out var uri)||uri.Scheme!="https"||string.IsNullOrEmpty(uri.Host)||uri.UserInfo!=""||
               uri.Query!=""||uri.Fragment!=""||path.Contains("\\")||path.Any(char.IsWhiteSpace)||host!=""&&(uri.Host!=host||!uri.IsDefaultPort))
                throw new ApplicationException("Нужен адрес HTTPS без логина, пароля и параметров запроса.");
            if(UsesLogin(d.kind)&&(string.IsNullOrWhiteSpace(d.user)||d.user.Contains(":")||d.kind==4&&!IsMailAddress(d.user)))
                throw new ApplicationException(d.kind==4?"Введите полный адрес электронной почты.":"Укажите имя пользователя.");
            if(UsesLogin(d.kind)&&string.IsNullOrEmpty(d.password)&&!(d.Existing(destination)&&destination.HasSecret))
                throw new ApplicationException("Введите пароль приложения.");
        }
    }
    private static string StoreError(int code){
        switch(code){
            case 401:case 403:return "Проверьте логин, пароль приложения и право записи.";
            case 404:case 5:case 6:return "Папка или программа недоступна.";
            case 3:return "Время ожидания истекло. Проверьте получателя.";
            case 4:return "Нет доступа к файлу или папке.";
            case 7:return "Подключение или выбранная программа изменились. Настройте их заново.";
            case 11:return "Проверьте поля подключения.";
            case 12:return "Проверка остановлена. Файл мог дойти до получателя.";
            default:return "Не удалось обновить подключение. Проверьте адрес и доступ к папке.";
        }
    }
    private void StopCloud(){
        storageTimer?.Dispose();storageTimer=null;
        destination=null;cloudRevision=null;
    }
    private void WatchDelivery(){
        if(!ready||closing||destination==null||!destination.Exists||!CloudPage&&
            (page!="label"||!CloudActive||destination.active==0&&destination.last!=2)){
            storageTimer?.Dispose();storageTimer=null;return;
        }
        if(storageTimer==null){
            storageTimer=new System.Windows.Forms.Timer{Interval=3000};
            storageTimer.Tick+=(s,e)=>{if(ready&&!closing&&!storeActive&&Visible)RefreshDelivery();};
        }
        storageTimer.Start();
    }
    private void RefreshDelivery(bool force=false){
        WatchDelivery();
        if(!ready||closing||storeActive||(!CloudPage&&page!="label"&&!force))return;
        if(!File.Exists(StoreFile)&&destination==null&&!CloudPage)return;
        Guard(async ()=>{await Exchange(1,null,0,force);});
    }
    private async Task<int> Exchange(int action,DestinationDraft input=null,int mode=0,bool force=false){
        if(storeActive||closing)return 9;
        if(action<1||action>7||mode<0||mode>2)throw new InvalidDataException();
        string snapshot=StorageVersion();
        if(action==1&&!force&&cloudRevision==snapshot&&destination!=null)return 0;
        string version=DestinationVersion();
        if(action!=1){
            if(input==null||version!=input.revision||version=="?"||destination==null||destination.version!=version)
                throw new ApplicationException("Подключение изменилось. Проверьте получателя перед повтором.");
            if(action==3||action==6||action==7)CheckDestination(input);
            if(action==7&&(!input.Existing(destination)||mode==0)||action==2&&mode!=0||action==5&&!CloudActive)
                throw new InvalidDataException();
#if PREVIEW_TEST
            // In automated runs never test or enable a network destination.
            if(Program.Quiet&&(action==3||action==5||action==7)&&
               (input.kind!=0||!Path.GetFullPath(input.address).StartsWith(Program.Profile+@"\QA-out-",StringComparison.OrdinalIgnoreCase)))
                throw new InvalidDataException();
#endif
        }
        int code=0;
        var data=new byte[16384];var counts=new int[3];
        storeActive=true;Invalidate();
        try{
            if(action!=1){
                if(action==6||action==3||action==7){
                    WritePart(data,20,2048,input.address);WritePart(data,4118,256,input.user);
                    if(action!=7)WritePart(data,4632,4096,input.password);
                }
                var cancel=action==3?new ManualResetEvent(false):null;
                cancelTest=cancel;
                try{
                    int chosen=action==6||action==3?2:mode;
                    code=await Task.Run(()=>DestinationVersion()==version?
                        StoreCall(data,action,chosen,input.kind,1,counts,cancel):7);
                }finally{cancelTest=null;cancel?.Dispose();Array.Clear(data,0,data.Length);}
                if(closing)return code;
            }
            version=DestinationVersion();string before=StorageVersion();
            int error=version==""?0:version=="?"?9:await Task.Run(()=>StoreCall(data,1,0,0,0,counts));
            if(closing||!ready)return code;
            if(version!=DestinationVersion()){
                cloudRevision=null;destination=null;
                throw new ApplicationException("Получатель изменился. Проверьте текущие настройки.");
            }
            var state=new DestinationState{version=version,corrupt=error!=0};
            if(error==0&&version!=""){
                state.mode=BitConverter.ToInt32(data,4);state.kind=BitConverter.ToInt32(data,8);
                state.flags=BitConverter.ToInt32(data,12);state.last=BitConverter.ToInt32(data,16);
                state.address=ReadPart(data,20,2049);state.user=ReadPart(data,4118,257);
                state.active=counts[0];state.failed=counts[1];state.other=counts[2];
            }
            destination=state;cloudRevision=before==StorageVersion()?before:null;
            return code!=0?code:error;
        }finally{
            Array.Clear(data,0,data.Length);
            storeActive=false;
            if(ready&&!closing){WatchDelivery();Invalidate();}
        }
    }
 }
}
