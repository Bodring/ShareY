using System;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.Http;
using System.Threading;
using System.Threading.Tasks;

// Compile with Upload.cs only. No worker launch, personal profile or network.
internal static partial class Upload {
    static void Check(bool ok){if(!ok)throw new Exception("Delivery invariant failed");}
    sealed class Mock : HttpMessageHandler {
        public string Last;
        protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request,CancellationToken token){
            Last=request.Method==HttpMethod.Post?request.Headers.GetValues("Idempotency-Key").Single():request.RequestUri.AbsoluteUri;
            return Task.FromResult(new HttpResponseMessage(HttpStatusCode.Created));
        }
    }
    static async Task Main(){
        Home=Path.GetFullPath("delivery-profile");
        if(Directory.Exists(Home))throw new IOException("Use a clean directory");
        Directory.CreateDirectory(Pending);
        var d=new Destination{Address=Path.Combine(Home,"destination"),Mode=1};
        Save(d);
        var id=Guid.NewGuid();
        var source=Path.Combine(Pending,id.ToString("N")+".png");
        var data=new byte[]{1,2,3,4};
        File.WriteAllBytes(source,data);
        var job=Path.Combine(Jobs,"123-"+id.ToString("N")+".job");
        var failed=Path.ChangeExtension(job,"failed");
        Store(job,2,b=>{
            b.Write(d.Id);b.Write(source);b.Write((long)data.Length);
            b.Write(File.GetLastWriteTimeUtc(source).Ticks);b.Write(true);b.Write("test.png");
        });
        Check(Drain()==0&&File.Exists(failed)&&File.Exists(source));
        Directory.CreateDirectory(d.Address);
        var target=Path.Combine(d.Address,"test.png");
        File.WriteAllBytes(target,new byte[]{9,9,9,9});
        var mock=new Mock();
        using var client=new HttpClient(mock);
        Task TryCopy()=>Send(d,new MemoryStream(data),"test.png",client,CancellationToken.None,id);
        await TryCopy(); // Simulate interruption after publication, before deleting the job.
        File.Move(failed,job);
        Check(Drain()==0&&!File.Exists(source)&&!File.Exists(failed));
        Check(File.ReadAllBytes(target)[0]==9&&Directory.GetFiles(d.Address).Length==2);
        Check(File.ReadAllBytes(Path.Combine(d.Address,"test-"+id.ToString("N")+".png")).SequenceEqual(data));
        File.WriteAllBytes(target,data);
        await TryCopy();
        Check(Directory.GetFiles(d.Address).Length==2);
        foreach(int kind in new[]{Dav,Post}){
            d.Kind=kind;d.Address="https://example.invalid/";d.User="fixture";d.Secret="fixture";
            await TryCopy();string first=mock.Last;
            await TryCopy();Check(mock.Last==first&&first.Contains(id.ToString("N")));
        }
        Console.WriteLine("Offline retention, retry, collision, replay, PUT/POST identity passed");
    }
}
