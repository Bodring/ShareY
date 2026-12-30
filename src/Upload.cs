// One explicitly enabled destination per Windows user. The capture process never
// waits for a server, mounts a share or loads the network/UI parts of the worker.
using System;
using System.IO;
using System.Text;
using System.Globalization;
using System.Diagnostics;
using System.Threading;
using System.Threading.Tasks;
using System.Net.Http;
using System.Net.Http.Headers;
using System.Security.Cryptography;

internal static partial class Upload {
    const int Folder=0,Yandex=1,Dav=2,Post=3,Mail=4,Rclone=9;
    static bool FolderKind(int k)=>k==Folder||k>=5&&k<=8;
    const string YandexRoot="https://webdav.yandex.ru/";
    static string Home=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"ShareY");
    static string Config=>Path.Combine(Home,"upload.bin");
    static string Jobs=>Path.Combine(Home,"uploads");
    static string Starting=>Path.Combine(Jobs,"starting");
    static string Status=>Path.Combine(Home,"upload.status");
    static readonly byte[] Salt=Encoding.UTF8.GetBytes("ShareY uploads v1");
    sealed class Destination {
        public string Id=Guid.NewGuid().ToString("N"),Address="",User="",Secret="";
        public int Kind;
        public byte Mode;
        public Uri Url(){
            var url=new Uri(Address,UriKind.Absolute);
            if(url.Scheme!="https"||url.Host.Length==0||url.UserInfo!=""||url.Fragment!=""||url.Query!=""||
                Address.Contains('\\')||Address.Contains('\r')||Address.Contains('\n')||
                (Kind==Yandex&&(url.Host!="webdav.yandex.ru"||!url.IsDefaultPort))||
                (Kind==Mail&&(url.Host!="webdav.cloud.mail.ru"||!url.IsDefaultPort)))throw new FormatException();
            return url;
        }
        public void Validate(){
            if(Kind<Folder||Kind>Rclone||Address.Length==0||Address.Length>2048||User.Length>256||Secret.Length>4096)
                throw new FormatException();
            if(Kind==Rclone){
                int colon=Address.IndexOf(':');
                if(colon<2||!Path.IsPathFullyQualified(User)||User.StartsWith(@"\\")||
                    !Path.GetFileName(User).Equals("rclone.exe",StringComparison.OrdinalIgnoreCase)||
                    !char.IsLetterOrDigit(Address[0])||Address.IndexOfAny(new[]{'\\','\r','\n','"','?', '*','|'})>=0||
                    Address.LastIndexOf(':')!=colon||Address.Contains(".."))throw new FormatException();
                for(int i=0;i<colon;i++)
                    if(!char.IsLetterOrDigit(Address[i])&&"_ -.".IndexOf(Address[i])<0)throw new FormatException();
            }else if(FolderKind(Kind)){
                if(!Path.IsPathFullyQualified(Address)||Address.StartsWith(@"\\.\")||Address.StartsWith(@"\\?\")||
                   Path.GetFullPath(Address).Length==0)throw new FormatException();
            }else{
                Url();
                if(Kind!=Post&&(string.IsNullOrWhiteSpace(User)||User.Contains(':')||Secret.Length==0))throw new FormatException();
                if(Kind==Post&&Secret.Length>0)_=new AuthenticationHeaderValue("Bearer",Secret);
            }
        }
    }
    static void Atomic(string path,byte[] bytes){
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        string tmp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{File.WriteAllBytes(tmp,bytes);File.Move(tmp,path,true);}
        finally{if(File.Exists(tmp))File.Delete(tmp);}
    }
    // Only the switch is visible to the native settings page. The protected
    // copy is authoritative. Replacing an address cannot reuse saved credentials.
    static void Store(string path,byte flag,Action<BinaryWriter> write){
        using var data=new MemoryStream();
        using(var b=new BinaryWriter(data,Encoding.UTF8,true)){b.Write(flag);write(b);}
        byte[] blob=ProtectedData.Protect(data.ToArray(),Salt,DataProtectionScope.CurrentUser);
        var bytes=new byte[blob.Length+1];bytes[0]=flag;blob.CopyTo(bytes,1);Atomic(path,bytes);
    }
    static BinaryReader Open(string path,byte flag){
        using var stream=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete);
        if(stream.Length<2||stream.Length>65536||stream.ReadByte()!=flag)throw new InvalidDataException();
        byte[] blob=new byte[stream.Length-1];stream.ReadExactly(blob);
        var data=ProtectedData.Unprotect(blob,Salt,DataProtectionScope.CurrentUser);
        if(data.Length==0||data[0]!=flag)throw new InvalidDataException();
        return new BinaryReader(new MemoryStream(data,1,data.Length-1,false),Encoding.UTF8);
    }
    static byte Switch(){
        if(!File.Exists(Config))return 0;
        using var f=new FileStream(Config,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete);
        int flag=f.ReadByte();if(flag<0||flag>2)throw new InvalidDataException();return (byte)flag;
    }
    static Destination Load(){
        byte enabled=Switch();
        using var r=Open(Config,enabled);
        var d=new Destination{Mode=enabled,Id=r.ReadString(),Kind=r.ReadInt32(),Address=r.ReadString(),User=r.ReadString(),Secret=r.ReadString()};
        d.Validate();return d;
    }
    static void Save(Destination d){
        d.Validate();
        Store(Config,d.Mode,b=>{
            b.Write(d.Id);b.Write(d.Kind);b.Write(d.Address);b.Write(d.User);b.Write(d.Secret);
        });
        Result(0);
    }
    static void Result(int code){
        try{Atomic(Status,Encoding.ASCII.GetBytes(code.ToString(CultureInfo.InvariantCulture)));}catch{}
    }
    static int Error(Exception ex)=>ex is HttpRequestException he&&he.StatusCode.HasValue?(int)he.StatusCode.Value:
        ex is OperationCanceledException?3:ex is UnauthorizedAccessException?4:ex is FileNotFoundException?5:
        ex is DirectoryNotFoundException?6:ex is InvalidDataException?7:ex is HttpRequestException?8:9;
    static FileStream Lease(){
        try{return new FileStream(Path.Combine(Jobs,"active.lock"),FileMode.OpenOrCreate,FileAccess.ReadWrite,FileShare.None);}
        catch(IOException e) when((e.HResult&65535)==32){return null;}
    }
    public static string Pending=>Path.Combine(Jobs,"pending");
    public static string Plan(out bool temporary){
        temporary=false;
        if(Switch()==0)return null;
        var d=Load();
        if(d.Mode==0)return null;
        temporary=d.Mode==1;
        if(temporary&&(Directory.CreateDirectory(Pending).Attributes&FileAttributes.ReparsePoint)!=0)
            throw new IOException("Invalid upload folder.");
        return d.Id;
    }
    public static void AfterSave(string path,string id,bool temporary,string name){
        try{
            if(id==null)return;
            var file=new FileInfo(path);
            string job=Path.Combine(Jobs,DateTime.UtcNow.Ticks+"-"+Guid.NewGuid().ToString("N")+".job");
            Store(job,2,b=>{b.Write(id);b.Write(file.FullName);b.Write(file.Length);b.Write(file.LastWriteTimeUtc.Ticks);b.Write(temporary);b.Write(name);});
            Result(2);Start();
        }catch{Result(9);}
    }
    static void Start(){
        try{
            // The process can take longer to start than the interval between
            // two captures. Reserve the launch while taking the same lease.
            using(var lease=Lease()){
                if(lease==null)return;
                if(File.Exists(Starting)&&DateTime.UtcNow-File.GetLastWriteTimeUtc(Starting)<TimeSpan.FromSeconds(15))return;
                Atomic(Starting,Array.Empty<byte>());
            }
            var start=new ProcessStartInfo(Environment.ProcessPath,"--deliver"){UseShellExecute=false,CreateNoWindow=true};
            using var child=Process.Start(start);
            if(child==null)throw new IOException();
        }catch{Result(9);try{File.Delete(Starting);}catch{}}
    }
    static async Task DeliverJob(string job,HttpClient client){
        string id,path,name;long bytes,time;bool temporary;
        using(var r=Open(job,2)){id=r.ReadString();path=r.ReadString();bytes=r.ReadInt64();time=r.ReadInt64();temporary=r.ReadBoolean();name=r.ReadString();}
        // Never reroute old work when the user changes accounts or switches off.
        if(Switch()==0)throw new InvalidDataException();
        var d=Load();if(d.Mode==0||d.Id!=id)throw new InvalidDataException();
        using var file=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read,65536,FileOptions.SequentialScan);
        if(file.Length!=bytes||File.GetLastWriteTimeUtc(path).Ticks!=time||
            (File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0)throw new InvalidDataException();
        if(temporary&&(!string.Equals(Path.GetDirectoryName(path),Pending,StringComparison.OrdinalIgnoreCase)||
            !Guid.TryParseExact(Path.GetFileNameWithoutExtension(path),"N",out _)||
            (File.GetAttributes(Pending)&FileAttributes.ReparsePoint)!=0))throw new InvalidDataException();
        // The same job keeps its identity across .job, .sending and .failed.
        string stem=Path.GetFileNameWithoutExtension(job);
        if(!Guid.TryParseExact(stem.Substring(stem.LastIndexOf('-')+1),"N",out var jobId))throw new InvalidDataException();
        if(temporary&&FolderKind(d.Kind)&&Path.GetFullPath(d.Address).TrimEnd('\\').Equals(Pending,StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException();
        await Send(d,file,name,client,CancellationToken.None,jobId);
        file.Dispose();
        if(temporary){
            // This path is generated solely for this job, never a gallery file.
            try{
                var info=new FileInfo(path);
                if(info.Length!=bytes||info.LastWriteTimeUtc.Ticks!=time)throw new IOException();
                File.Delete(path);
            }catch{Result(10);return;}
        }
        if(Switch()!=0&&Load().Id==id)Result(1);
    }
    static HttpClient Client()=>new HttpClient(new HttpClientHandler{
        AllowAutoRedirect=false,UseCookies=false,UseDefaultCredentials=false
    }){Timeout=TimeSpan.FromSeconds(90)};
    // Consume just the newly queued shots in sequence. No resident service,
    // directory watcher, image cache or implicit replay of failed POSTs.
    static FileStream WorkerLease(){
        for(int i=0;i<10;i++){
            FileStream lease=Lease();if(lease!=null)return lease;
            Thread.Sleep(15);
        }
        return null;
    }
    public static int Drain(){
        try{
            if(!Directory.Exists(Jobs))return 0;
            using var client=Client();
            do{
                using(var lease=WorkerLease()){
                    if(lease==null)return 0;
                    File.Delete(Starting);
                    // Interrupted requests may already have reached the server.
                    // Require an explicit retry rather than submitting twice.
                    foreach(string stale in Directory.EnumerateFiles(Jobs,"*.sending"))
                        File.Move(stale,Path.ChangeExtension(stale,"failed"));
                    foreach(string job in Directory.EnumerateFiles(Jobs,"*.job")){
                        string claimed=Path.ChangeExtension(job,"sending");
                        File.Move(job,claimed);
                        try{DeliverJob(claimed,client).GetAwaiter().GetResult();}
                        catch(Exception ex){Result(Error(ex));File.Move(claimed,Path.ChangeExtension(claimed,"failed"));continue;}
                        File.Delete(claimed);
                    }
                }
                // A producer can observe the lease at the end of enumeration.
                using var pending=Directory.EnumerateFiles(Jobs,"*.job").GetEnumerator();
                if(!pending.MoveNext())break;
            }while(true);
            return 0;
        }catch(Exception ex){Result(Error(ex));return 1;}
    }
    static bool SameFile(string target,string temp){
        if((File.GetAttributes(target)&FileAttributes.ReparsePoint)!=0)return false;
        using var prior=File.OpenRead(target);
        using var copy=File.OpenRead(temp);
        return prior.Length==copy.Length&&SHA256.HashData(prior).AsSpan().SequenceEqual(SHA256.HashData(copy));
    }
    static async Task Send(Destination d,Stream input,string name,HttpClient client,CancellationToken token,Guid? jobId=null){
        d.Validate();
        if(string.IsNullOrEmpty(name)||Path.GetFileName(name)!=name||name.IndexOfAny(Path.GetInvalidFileNameChars())>=0)
            throw new InvalidDataException();
        string key=(jobId??Guid.NewGuid()).ToString("N");
        string unique=Path.GetFileNameWithoutExtension(name)+"-"+key+Path.GetExtension(name);
        if(d.Kind==Rclone){await SendRemote(d,input,unique,token);return;}
        if(FolderKind(d.Kind)){
            string dir=Path.GetFullPath(d.Address);
            if(!Directory.Exists(dir))throw new DirectoryNotFoundException();
            string temp=Path.Combine(dir,".sharey-"+Guid.NewGuid().ToString("N")+".tmp");
            bool staged=false;
            try{
                using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None,65536,true)){
                    staged=true;await input.CopyToAsync(output,65536,token);
                }
                string target=Path.Combine(dir,name);
                try{File.Move(temp,target);}
                catch(IOException) when(File.Exists(target)){
                    // An interrupted worker may have committed the copy already.
                    if(jobId.HasValue&&SameFile(target,temp))return;
                    string alternate=Path.Combine(dir,unique);
                    try{File.Move(temp,alternate);}
                    catch(IOException) when(jobId.HasValue&&File.Exists(alternate)){
                        if(!SameFile(alternate,temp))throw;
                        return;
                    }
                }
                staged=false;
            }finally{if(staged)File.Delete(temp);}
            return;
        }
        bool post=d.Kind==Post;
        var url=d.Url();
        if(!post)url=new Uri(url.AbsoluteUri.TrimEnd('/')+"/"+Uri.EscapeDataString(unique));
        using var req=new HttpRequestMessage(post?HttpMethod.Post:HttpMethod.Put,url);
        var part=new StreamContent(input,65536);part.Headers.ContentType=new MediaTypeHeaderValue(
            name.EndsWith(".png",StringComparison.OrdinalIgnoreCase)?"image/png":"image/jpeg");
        if(post){
            if(jobId.HasValue)req.Headers.Add("Idempotency-Key",key);
            var form=new MultipartFormDataContent();req.Content=form;form.Add(part,"file",name);
            if(d.Secret.Length!=0)req.Headers.Authorization=new AuthenticationHeaderValue("Bearer",d.Secret);
        }else{
            req.Content=part;req.Headers.IfNoneMatch.Add(EntityTagHeaderValue.Any);
            req.Headers.Authorization=new AuthenticationHeaderValue("Basic",Convert.ToBase64String(Encoding.UTF8.GetBytes(d.User+":"+d.Secret)));
        }
        using var response=await client.SendAsync(req,HttpCompletionOption.ResponseHeadersRead,token);
        response.EnsureSuccessStatusCode();
        if((int)response.StatusCode is not (200 or 201 or 204)||
            string.Equals(response.Content.Headers.ContentType?.MediaType,"text/html",StringComparison.OrdinalIgnoreCase))
            throw new IOException("Storage did not confirm completion.");
    }
    // Use only the exact local binary selected by the user. rcat receives
    // the image over stdin, without a command shell or a permanent sync folder.
    static string BinaryId(string path){
        using var file=File.OpenRead(path);
        return Convert.ToHexString(SHA256.HashData(file));
    }
    static async Task SendRemote(Destination d,Stream input,string name,CancellationToken token){
        token.ThrowIfCancellationRequested();
        if(BinaryId(d.User)!=d.Secret)throw new InvalidDataException();
        string remote=d.Address.TrimEnd('/');
        var start=new ProcessStartInfo(d.User){UseShellExecute=false,CreateNoWindow=true,RedirectStandardInput=true,
            WorkingDirectory=Path.GetDirectoryName(d.User)};
        foreach(string arg in new[]{"rcat",remote+(remote.EndsWith(':')?"":"/")+name,
            "--size",input.Length.ToString(CultureInfo.InvariantCulture),"--buffer-size","1M","--ask-password=false","--retries","1"})
            start.ArgumentList.Add(arg);
        using var timeout=CancellationTokenSource.CreateLinkedTokenSource(token);
        timeout.CancelAfter(TimeSpan.FromMinutes(3));
        timeout.Token.ThrowIfCancellationRequested();
        using var child=Process.Start(start)??throw new IOException("Cannot start remote transfer.");
        void StopTransfer(){
            try{if(!child.HasExited)child.Kill();}
            catch(InvalidOperationException){}
            catch(System.ComponentModel.Win32Exception){}
        }
        // Anonymous pipe writes can be synchronous, even under CopyToAsync.
        // Closing the reader unblocks a write if the helper stops consuming data.
        using var cancellation=timeout.Token.Register(StopTransfer);
        try{
            using(var writer=child.StandardInput){
                await input.CopyToAsync(writer.BaseStream,65536,timeout.Token);
            }
            await child.WaitForExitAsync(timeout.Token);
            timeout.Token.ThrowIfCancellationRequested();
            if(child.ExitCode!=0)throw new IOException("Remote transfer failed.");
        }catch(IOException)when(timeout.IsCancellationRequested){
            throw new OperationCanceledException(timeout.Token);
        }finally{StopTransfer();}
    }
}
