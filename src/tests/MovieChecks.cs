// Build with MovieTools.cs and /main:MovieChecks. Run in the synthetic
// movie fixture folder with audio3/result.mp4 and audio4/movies.
using System;
using System.IO;
using System.Linq;
using System.Threading;
using System.Security.Cryptography;
class MovieChecks {
    static void Check(bool ok){if(!ok)throw new InvalidDataException();}
    static string Digest(string file)=>Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(file)));
    static int Main(){
        try{
            string source=Path.GetFullPath("audio3/result.mp4"),hash=Digest(source);
            string root=Path.GetFullPath("audio4/movies");
            string session=MovieTools.Sessions(root).Single();
            string original=Path.Combine(session,"take0000.mp4"),before=Digest(original);
            using(var busy=new FileStream(Path.Combine(session,"active.lock"),FileMode.CreateNew,FileAccess.Write,FileShare.None,8,FileOptions.DeleteOnClose))
                Check(!MovieTools.Sessions(root).Any());
            string saved=MovieTools.Export(session,true,0,0,CancellationToken.None);
            Check(new FileInfo(saved).Length>128&&before==Digest(original));
            var canceled=new CancellationToken(true);
            try{MovieTools.Export(source,false,1,2,canceled);return 2;}catch(OperationCanceledException){}
            try{MovieTools.Export(source,false,4,1,CancellationToken.None);return 3;}catch(ArgumentException){}
            string a=MovieTools.Export(source,false,29,31,CancellationToken.None);
            string b=MovieTools.Export(source,false,1,2,CancellationToken.None);
            Check(a!=b&&File.Exists(a)&&File.Exists(b)&&Digest(source)==hash);
            Console.WriteLine("Recovery, active lock, trim across pause, cancellation, invalid time, collisions and original hashes OK");
            return 0;
        }catch(Exception ex){Console.Error.WriteLine(ex);return 1;}
    }
}
