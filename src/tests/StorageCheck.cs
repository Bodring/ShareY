// Only compiled in an isolated test copy. No real provider or user profile.
using System;
using System.IO;
using System.Text;
using System.Linq;
using System.Net;
using System.Net.Http;
using System.Threading;
using System.Threading.Tasks;
using SkiaSharp;

internal static partial class LiteCapture {
    public static string Fixture(string folder,bool big){
        root=folder;
        using var image=new SKBitmap(80,60,SKColorType.Bgra8888,SKAlphaType.Opaque);
        image.Erase(SKColors.Teal);
        return big?StreamPng(image,folder,"Проверка",200,1,1):Save(image,folder,"Проверка",1,2048);
    }
}
internal static partial class Upload {
    sealed class Endpoint:HttpMessageHandler {
        public int Requests;
        public HttpStatusCode Code=HttpStatusCode.Created;
        protected override async Task<HttpResponseMessage> SendAsync(HttpRequestMessage req,CancellationToken token){
            ++Requests;
            byte[] payload=await req.Content.ReadAsByteArrayAsync(token);
            if(req.Method==HttpMethod.Put){
                Check(req.RequestUri.AbsoluteUri.Contains("%D0%9A")&&req.RequestUri.AbsoluteUri.EndsWith(".png")&&
                    req.Headers.Authorization.Parameter==Convert.ToBase64String(Encoding.UTF8.GetBytes("d:test-secret"))&&
                    req.Headers.IfNoneMatch.Count==1&&payload.Length==301,"WebDAV PUT");
            }else{
                Check(req.Method==HttpMethod.Post&&req.Headers.Authorization.ToString()=="Bearer test-secret"&&
                    req.Content is MultipartFormDataContent&&Encoding.UTF8.GetString(payload).Contains("name=file"),"POST");
            }
            return new HttpResponseMessage(Code);
        }
    }
    static void Check(bool ok,string message){
        if(!ok)throw new Exception(message);
        Console.WriteLine(message+" OK");
    }
    static void Wait(Func<bool> done,string message){
        for(int i=0;i<150;i++){
            try{if(done()){Check(true,message);return;}}catch(IOException){}
            Thread.Sleep(50);
        }
        throw new Exception(message+" timed out, "+File.ReadAllText(Status));
    }
    [System.Runtime.InteropServices.DllImport("kernel32.dll",EntryPoint="CreateFileMappingW")]
    static extern IntPtr TestSection(IntPtr file,IntPtr attributes,uint protect,uint high,uint low,IntPtr name);
    static unsafe void PageTest(string path){
        IntPtr handle=TestSection(new IntPtr(-1),IntPtr.Zero,4,0,16384,IntPtr.Zero);
        IntPtr ptr=Map(handle,2,0,0,(UIntPtr)16384);
        try{
            int* p=(int*)ptr;
            char* address=(char*)(p+5);
            int Run(int op){p[0]=op;return Settings(new[]{"--storage",handle.ToString()});}
            p[1]=2;p[2]=0;path.AsSpan().CopyTo(new Span<char>(address,2049));
            Check(Run(3)==0&&File.Exists(Path.Combine(path,"ShareY-test.png")),"Test PNG via settings exchange");
            Check(Run(2)==0,"Save via settings exchange");
            new Span<byte>(p,16384).Clear();
            Check(Run(1)==0&&p[1]==2&&p[2]==0&&new string(address)==path,"Read via settings exchange");
            Check(Run(4)==0&&!File.Exists(Config),"Forget via settings exchange");
        }finally{Unmap(ptr);}
    }
    [STAThread] public static int Main(string[] args){
        try{
            if(args.Length>0&&args[0]=="rcat"){
                if(!args[1].StartsWith("demo:ShareY/")||args[2]!="--size")return 31;
                using var bytes=new MemoryStream();
                Console.OpenStandardInput().CopyTo(bytes);
                return bytes.Length==int.Parse(args[3])&&bytes.Length==532?0:32;
            }
            Home=Path.GetFullPath("test-profile");
            if(args.Length==1&&args[0]=="--deliver")return Drain();
            if(args.Length>0&&args[0]=="--storage")return Settings(args);
            if(Directory.Exists(Home))throw new IOException("Expected fresh fixture");
            Directory.CreateDirectory(Home);
            var archive=Path.Combine(Home,"local");var server=Path.Combine(Home,"nas");
            PageTest(Directory.CreateDirectory(Path.Combine(Home,"dialog")).FullName);
            var path=LiteCapture.Fixture(archive,false);
            Check(File.Exists(path)&&!Directory.Exists(Jobs),"Default local only");
            var d=new Destination{Mode=2,Address=server};Directory.CreateDirectory(server);
            Save(d);
            string both=LiteCapture.Fixture(archive,true);
            Wait(()=>File.Exists(Path.Combine(server,Path.GetFileName(both)))&&File.ReadAllText(Status)=="1","Both / streamed PNG");
            Check(File.ReadAllBytes(both).SequenceEqual(File.ReadAllBytes(Path.Combine(server,Path.GetFileName(both)))),"Exact copy");
            d.Mode=1;Save(d);
            var temp=LiteCapture.Fixture(archive,false);
            Wait(()=>!File.Exists(temp)&&Directory.GetFiles(server).Length==2,"Cloud only / JPEG");
            Check(Directory.GetFiles(archive,"*.*",SearchOption.AllDirectories).Length==2,"Gallery unchanged");
            for(int i=0;i<7;i++)LiteCapture.Fixture(archive,false);
            Wait(()=>Directory.GetFiles(server).Length==9&&Directory.GetFiles(Pending).Length==0,"Burst");
            d.Address=Path.Combine(Home,"offline");Save(d);
            temp=LiteCapture.Fixture(archive,false);
            Wait(()=>HasFailed(d.Id)&&File.Exists(temp),"Offline retention");
            Directory.CreateDirectory(d.Address);
            Retry(d.Id);
            Wait(()=>!File.Exists(temp)&&Directory.GetFiles(d.Address).Length==1,"Retry");
            using(var lease=Lease()){
                Check(lease!=null,"Exclusive lease");
                temp=LiteCapture.Fixture(archive,false);
                d.Mode=0;Save(d);
            }
            Drain();Check(File.Exists(temp)&&Directory.GetFiles(d.Address).Length==1,"Disabled while pending");
            var next=new Destination{Mode=1,Address=server};Save(next);
            Retry(next.Id);Thread.Sleep(280);
            Check(File.Exists(temp)&&Directory.GetFiles(server).Length==9,"No cross-account replay");
            var mock=new Endpoint();
            using var client=new HttpClient(mock);
            var rc=Path.Combine(AppContext.BaseDirectory,"rclone.exe");
            if(!File.Exists(rc))File.Copy(Environment.ProcessPath,rc);
            if(BinaryId(rc)!=BinaryId(Environment.ProcessPath))throw new Exception("Expected fixture");
            var remote=new Destination{Kind=Rclone,Address="demo:ShareY",User=rc,Secret=BinaryId(rc),Mode=1};
            Send(remote,new MemoryStream(new byte[532]),"screen.png",client,CancellationToken.None).GetAwaiter().GetResult();
            Check(true,"rclone stub / streamed stdin, size and destination");
            foreach(int k in new[]{5,6,7,8}){
                var sync=new Destination{Mode=1,Kind=k,Address=server};
                Send(sync,new MemoryStream(new byte[62]),k+".png",client,CancellationToken.None).GetAwaiter().GetResult();
                Check(File.Exists(Path.Combine(server,k+".png")),"Sync folder "+k);
            }
            foreach(int k in new[]{Yandex,Mail,Dav,Post}){
                var web=new Destination{Mode=2,Kind=k,Address=k==Yandex?YandexRoot:k==Mail?"https://webdav.cloud.mail.ru/":"https://example.invalid/upload/",User="d",Secret="test-secret"};
                Save(web);
                Check(!Encoding.UTF8.GetString(File.ReadAllBytes(Config)).Contains("test-secret")&&Load().Secret==web.Secret,"Protected account");
                using var input=new MemoryStream(new byte[301]);
                Send(web,input,"Кадр #1.png",client,CancellationToken.None).GetAwaiter().GetResult();
            }
            Check(mock.Requests==4,"Mock services");
            var test=Load();
            foreach(var code in new[]{HttpStatusCode.Redirect,HttpStatusCode.Unauthorized,HttpStatusCode.Accepted}){
                mock.Code=code;
                using var input=new MemoryStream(new byte[301]);
                bool rejected=false;
                try{Send(test,input,"test.png",client,CancellationToken.None).GetAwaiter().GetResult();}
                catch(HttpRequestException){rejected=true;}catch(IOException){rejected=true;}
                Check(rejected,"No completion on "+code);
            }
            foreach(var url in new[]{"http://example.invalid","https://name@example.invalid","https://example.invalid/?token=x"}){
                try{new Destination{Kind=Post,Address=url}.Validate();throw new Exception("Bad URL allowed");}catch(FormatException){}
            }
            Console.WriteLine("No plaintext, embedded credentials or query tokens OK");
            return 0;
        }catch(Exception ex){Console.Error.WriteLine(ex);return 1;}
    }
}