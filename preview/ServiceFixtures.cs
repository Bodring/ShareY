// Compiled only by test-services.ps1 in an empty portable fixture.
// No sockets, registry, external accounts, actual rclone or user files.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Net;
using System.Net.Http;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.Win32;

internal static class MemoryKeys {
    internal static readonly Dictionary<string,object> Values=new();
    internal sealed class Key : IDisposable {
        readonly string name;
        internal Key(string id){name=id;}
        internal object GetValue(string key,object fallback=null,RegistryValueOptions flags=0)=>Values.TryGetValue(name,out var value)?value:fallback;
        internal void SetValue(string key,object value,RegistryValueKind kind){Values[name]=value;}
        internal RegistryValueKind GetValueKind(string key)=>RegistryValueKind.String;
        internal void DeleteValue(string key){Values.Remove(name);}
        public void Dispose(){}
    }
    internal static Key OpenSubKey(string id,bool write)=>Values.ContainsKey(id)?new Key(id):null;
    internal static Key CreateSubKey(string id,bool write)=>new Key(id);
}

internal static partial class BrowserSetup {
    internal static void Verify(){
        for(int i=0;i<3;i++){
            void Require(bool ok){if(!ok)throw new IOException("Connection scenario "+i);}
            Require(Inspect(i,out string who)==Status.Empty);
            Apply(i,Status.Empty,who);
            Require(Inspect(i,out who)==Status.Current&&who==Host);
            var file=FileName(i);
            Require(OwnedHost(File.ReadAllText(file),i==0)==Host&&OwnedHost(File.ReadAllText(file),i!=0)==null);
            // An unrelated default value must never be overwritten or removed.
            MemoryKeys.Values[Key(i)]="unrelated";
            Require(Inspect(i,out _)==Status.Conflict);
            bool refused=false;
            try{Apply(i,Status.Current,Host);}catch(IOException){refused=true;}
            Require(refused&&File.Exists(file)&&MemoryKeys.Values[Key(i)].Equals("unrelated"));
            MemoryKeys.Values[Key(i)]=file;
            File.WriteAllText(file,ManifestFor(Host.Replace(@"\engine\",@"\earlier\engine\"),i==0));
            Require(Inspect(i,out who)==Status.Moved);
            Apply(i,Status.Moved,who);
            Require(Inspect(i,out who)==Status.Current);
            Apply(i,Status.Current,who);
            Require(Inspect(i,out _)==Status.Empty&&!File.Exists(file)&&MemoryKeys.Values.Count==0);
            Console.WriteLine("S07-09 S13-03 S13-04 "+Browsers[i]+" manifest, connect, conflict, moved copy and disconnect OK (memory registry)");
        }
    }
}

internal static partial class Upload {
    static void Check(bool ok,string title){
        if(!ok)throw new InvalidDataException(title);
        Console.WriteLine(title+" OK");
    }
    static readonly byte[] payload=Enumerable.Range(0,65871).Select(n=>(byte)(n*17)).ToArray();
    static readonly Guid job=Guid.Parse("12345678-1234-4567-9234-123456789012");
    const string sample="тест + 1.png";
    static readonly string expected="тест + 1-"+job.ToString("N")+".png";
    sealed class Sink : HttpMessageHandler {
        internal int kind,code=201,count;
        internal bool html;
        internal string address;
        protected override async Task<HttpResponseMessage> SendAsync(HttpRequestMessage message,CancellationToken token){
            token.ThrowIfCancellationRequested();count++;
            bool post=kind==Post;
            var url=new Uri(address);
            var body=message.Content;
            if(message.RequestUri.Host!=url.Host||message.Method!=(post?HttpMethod.Post:HttpMethod.Put)||
               message.Headers.Authorization?.Scheme!=(post?"Bearer":"Basic"))throw new Exception("Request route");
            if(post){
                var data=(MultipartFormDataContent)body;body=data.Single();
                if(message.RequestUri!=url||message.Headers.GetValues("Idempotency-Key").Single()!=job.ToString("N")||
                   body.Headers.ContentDisposition.Name.Trim('"')!="file"||body.Headers.ContentDisposition.FileNameStar!=sample)
                    throw new Exception("Multipart fields");
            }else if(message.Headers.IfNoneMatch.Single().Tag!="*"||
               Uri.UnescapeDataString(message.RequestUri.AbsolutePath)!=Uri.UnescapeDataString(url.AbsolutePath.TrimEnd('/'))+"/"+expected)
                throw new Exception("PUT naming or overwrite guard");
            if(body.Headers.ContentType.MediaType!="image/png"||!(await body.ReadAsByteArrayAsync()).SequenceEqual(payload))
                throw new Exception("Transfer body");
            var response=new HttpResponseMessage((HttpStatusCode)code);
            response.Content=new StringContent("fixture",Encoding.UTF8,html?"text/html":"text/plain");
            return response;
        }
    }
    static async Task Main(){
        string root=Path.GetFullPath(Path.Combine(AppContext.BaseDirectory,".."));
        if(!File.Exists(Path.Combine(root,"test-services.marker"))||!Path.GetFileName(root).StartsWith("services-"))
            throw new IOException("Use an isolated test directory");
        BrowserSetup.Verify();
        foreach(string face in new[]{"Inter","IBM Plex Sans","JetBrains Mono","Tahoma"}){
            int n=Array.IndexOf(new[]{"Inter","IBM Plex Sans","JetBrains Mono","Tahoma"},face);
            string id=new[]{"11","16","19","5"}[n];
            File.WriteAllText(Path.Combine(root,"Data","settings.ini"),"[Lite]\r\nFontIndex="+id+"\r\nHeadingFontIndex="+id+"\r\n",Encoding.Unicode);
            using var fonts=new ShareYPreview.Shell.DialogFonts(true);
            Check(fonts.Text.Name==face&&fonts.Title.Name.StartsWith(face),"Worker regular and heading "+face);
        }
        using var sink=new Sink();
        using var client=new HttpClient(sink);
        async Task Deliver(Destination dest,CancellationToken token=default){
            using var input=new MemoryStream(payload);
            await Send(dest,input,sample,client,token,job);
        }
        foreach(int kind in new[]{Yandex,Dav,Mail,Post}){
            var dest=new Destination{Kind=kind,User="fixture",Secret="fixture",Address=
                kind==Yandex?YandexRoot+"ShareY/":kind==Mail?"https://webdav.cloud.mail.ru/ShareY/":"https://fixture.invalid/path/"};
            sink.address=dest.Address;sink.kind=kind;
            int count=sink.count;
            foreach(int code in new[]{200,201,204,202,301,401,403,409,500,200}){
                sink.code=code;sink.html=sink.count==count+9;
                bool ok=true;
                try{await Deliver(dest);}catch(HttpRequestException){ok=false;}catch(IOException){ok=false;}
                if(ok!=((code==200||code==201||code==204)&&!sink.html))throw new IOException("Response handling");
            }
            Check(sink.count==count+10,(kind==Mail?"S15-05":kind==Post?"S15-08":"S15-04")+" provider "+kind+" Unicode object, bytes, 10 responses including HTML and denied, no network");
        }
        foreach(int kind in new[]{0,5,6,7,8}){
            string path=Directory.CreateDirectory(Path.Combine(root,"облако "+kind)).FullName;
            var dest=new Destination{Kind=kind,Address=path};
            File.WriteAllText(Path.Combine(path,sample),"keep");
            await Deliver(dest);await Deliver(dest);
            using var stop=new CancellationTokenSource();stop.Cancel();
            bool cancelled=false;
            try{await Deliver(dest,stop.Token);}catch(OperationCanceledException){cancelled=true;}
            Check(cancelled&&File.ReadAllText(Path.Combine(path,sample))=="keep"&&Directory.GetFiles(path).Length==2&&
                File.ReadAllBytes(Path.Combine(path,expected)).SequenceEqual(payload),
                "S15-03 S15-06 folder kind "+kind+" collision, retry, cancellation and temp cleanup");
        }
        string tool=Path.Combine(root,"rclone.exe");
        var demo=new Destination{Kind=Rclone,User=tool,Secret=BinaryId(tool),Address="demo:Test space/"};
        await Deliver(demo);
        Check(File.ReadAllBytes(Path.Combine(root,"received.bin")).SequenceEqual(payload)&&
            File.ReadAllText(Path.Combine(root,"remote.bin"),Encoding.Unicode)=="demo:Test space/"+expected,
            "S15-07 local stdin test process receives exact arguments, Unicode and bytes");
        demo.Address="hold:";
        bool stopped=false;int transferError=0;
        var timer=System.Diagnostics.Stopwatch.StartNew();
        using(var stop=new CancellationTokenSource(320)){
            try{await Deliver(demo,stop.Token);}catch(OperationCanceledException ex){stopped=true;transferError=Error(ex);}
        }
        Check(stopped&&timer.ElapsedMilliseconds<5000,"S15-07 blocked transfer cancelled before reader exit");
        Check(transferError==3&&Error(new OperationCanceledException())==3&&Error(new TaskCanceledException())==3,
            "S15-07 cancellation reported separately from transfer errors");
        Console.WriteLine("Blocked transfer cancelled in "+timer.ElapsedMilliseconds+" ms");
        demo.Secret="changed";bool rejected=false;
        try{await Deliver(demo);}catch(InvalidDataException){rejected=true;}
        Check(rejected,"S15-07 stale executable selection rejected");
        Console.WriteLine("DONE");
    }
}
