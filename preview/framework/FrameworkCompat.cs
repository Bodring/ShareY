// Small API shims for the Windows x64 capture worker on .NET Framework 4.8.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Net.Http;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;

[assembly: System.Runtime.Versioning.TargetFramework(".NETFramework,Version=v4.8", FrameworkDisplayName=".NET Framework 4.8")]
[assembly: DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
internal static class Fx48 {
    [DllImport("kernel32.dll",ExactSpelling=true)]
    static extern ulong GetTickCount64();
    [DllImport("kernel32.dll",ExactSpelling=true)]
    internal static extern uint GetCurrentProcessId();
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,ExactSpelling=true,SetLastError=true)]
    static extern uint GetModuleFileNameW(IntPtr module,StringBuilder path,uint size);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,ExactSpelling=true,SetLastError=true)]
    static extern bool MoveFileExW(string source,string target,uint flags);

    internal static long Ticks=>unchecked((long)GetTickCount64());
    internal static string ExePath {
        get {
            var path=new StringBuilder(32768);
            uint size=GetModuleFileNameW(IntPtr.Zero,path,(uint)path.Capacity);
            if(size==0||size>=path.Capacity)throw new IOException("Could not resolve the worker executable.");
            return path.ToString();
        }
    }
    internal static TimeSpan Elapsed(long start)=>
        TimeSpan.FromTicks((long)((Stopwatch.GetTimestamp()-start)*(TimeSpan.TicksPerSecond/(double)Stopwatch.Frequency)));
    internal static int Clamp(int n,int low,int high){
        if(low>high)throw new ArgumentException(nameof(low));
        return n<low?low:n>high?high:n;
    }
    internal static float Clamp(float n,float low,float high){
        if(low>high)throw new ArgumentException(nameof(low));
        return n<low?low:n>high?high:n;
    }
    internal static bool Finite(float n)=>!float.IsNaN(n)&&!float.IsInfinity(n);
    static bool Letter(char c)=>(c>='A'&&c<='Z')||(c>='a'&&c<='z');
    internal static bool AsciiToken(char c)=>Letter(c)||(c>='0'&&c<='9');
    static bool Slash(char c)=>c=='\\'||c=='/';
    // Never interpret a single slash or a drive-relative path as an absolute path.
    // Require canonical UNC syntax; the callers that admit only local programs
    // explicitly reject a double backslash.
    internal static bool Absolute(string p){
        if(string.IsNullOrEmpty(p)||p.Length<3||p.IndexOf('\0')>=0)return false;
        if(Letter(p[0])&&p[1]==':'&&Slash(p[2]))return true;
        if(!p.StartsWith(@"\\",StringComparison.Ordinal)||Slash(p[2])||p[2]=='?'||
            (p[2]=='.'&&p.Length>3&&Slash(p[3])))return false;
        int hostEnd=p.IndexOf('\\',2);
        return hostEnd>2&&hostEnd+1<p.Length&&!Slash(p[hostEnd+1]);
    }
    internal static string TrimSeparator(string p){
        int len=p.Length;
        return len>Path.GetPathRoot(p).Length&&Slash(p[len-1])?p.Substring(0,len-1):p;
    }
    // Source and destination are always siblings. Do not emulate overwrite
    // with Delete + Move, as interruption would lose the previous file.
    internal static void Publish(string source,string target,bool replace){
        if(!replace){File.Move(source,target);return;}
        source=Path.GetFullPath(source);target=Path.GetFullPath(target);
        if(!StringComparer.OrdinalIgnoreCase.Equals(Path.GetDirectoryName(source),Path.GetDirectoryName(target)))
            throw new IOException("Expected a sibling temporary file.");
        if(!MoveFileExW(source,target,1)){
            int error=Marshal.GetLastWin32Error();
            if(error==5)throw new UnauthorizedAccessException();
            throw new IOException("Cannot replace file.",unchecked((int)0x80070000)|error);
        }
    }
    internal static IEnumerable<string> Folders(string dir,string mask){
        IEnumerator<string> it;
        try{it=Directory.EnumerateDirectories(dir,mask,SearchOption.TopDirectoryOnly).GetEnumerator();}
        catch(UnauthorizedAccessException){yield break;}
        using(it){
            while(true){
                string path;FileAttributes a;
                try{if(!it.MoveNext())yield break;path=it.Current;}
                catch(UnauthorizedAccessException){yield break;}
                try{a=File.GetAttributes(path);}
                catch(UnauthorizedAccessException){continue;}
                catch(FileNotFoundException){continue;}
                catch(DirectoryNotFoundException){continue;}
                if((a&(FileAttributes.ReparsePoint|FileAttributes.Offline))==0)yield return path;
            }
        }
    }
    // Short reads are valid for pipes. Use one small, non-pooled scratch buffer
    // for unmanaged target spans; no 48 MiB transport array on the managed heap.
    internal static void ReadExactly(this Stream stream,byte[] output){
        if(output==null)throw new ArgumentNullException(nameof(output));
        int pos=0;
        while(pos<output.Length){
            int got=stream.Read(output,pos,output.Length-pos);
            if(got<=0||got>output.Length-pos)throw new EndOfStreamException();
            pos+=got;
        }
    }
    internal static void ReadExactly(this Stream stream,Span<byte> output){
        if(output.IsEmpty)return;
        var tmp=new byte[Math.Min(65536,output.Length)];
        try{
            while(!output.IsEmpty){
                int want=Math.Min(tmp.Length,output.Length);
                int got=stream.Read(tmp,0,want);
                if(got<=0||got>want)throw new EndOfStreamException();
                tmp.AsSpan(0,got).CopyTo(output);output=output.Slice(got);
            }
        }finally{Array.Clear(tmp,0,tmp.Length);}
    }
    internal static void Write(this Stream stream,byte[] data)=>stream.Write(data,0,data.Length);
    internal static byte[] Hash(Stream file){
        using(var hash=SHA256.Create())return hash.ComputeHash(file);
    }
    internal static string Hex(byte[] data)=>BitConverter.ToString(data).Replace("-","");
    // Rejection sampling keeps all 62 filename characters equally likely.
    internal static string Token(string alphabet,int length){
        if(string.IsNullOrEmpty(alphabet)||alphabet.Length>256||length<1||length>16)throw new ArgumentOutOfRangeException();
        var text=new char[length];var bytes=new byte[32];int limit=256-256%alphabet.Length;
        using(var rng=RandomNumberGenerator.Create()){
            int n=0;
            while(n<length){
                rng.GetBytes(bytes);
                for(int i=0;i<bytes.Length&&n<length;i++)if(bytes[i]<limit)text[n++]=alphabet[bytes[i]%alphabet.Length];
            }
        }
        return new string(text);
    }
    internal sealed class HttpFailure:HttpRequestException {
        internal readonly int Code;
        internal HttpFailure(int code):base("HTTP "+code.ToString(CultureInfo.InvariantCulture)){Code=code;}
    }
    internal static void CheckStatus(HttpResponseMessage r){
        if(!r.IsSuccessStatusCode)throw new HttpFailure((int)r.StatusCode);
    }
    // Quote every argument using Windows CRT / CommandLineToArgvW rules.
    // No cmd.exe, shell parsing, escaping of user data as code or search via PATH.
    internal static string Arguments(IEnumerable<string> args){
        var output=new StringBuilder();
        foreach(string arg in args){
            if(arg==null||arg.IndexOf('\0')>=0)throw new ArgumentException(nameof(args));
            if(output.Length!=0)output.Append(' ');
            output.Append('"');int slash=0;
            foreach(char c in arg){
                if(c=='\\'){slash++;continue;}
                output.Append('\\',c=='"'?checked(2*slash+1):slash);
                output.Append(c);slash=0;
            }
            output.Append('\\',checked(slash*2)).Append('"');
        }
        return output.ToString();
    }
    internal static async Task Wait(this Process child,CancellationToken token){
        var done=new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
        EventHandler exited=(s,e)=>done.TrySetResult(true);
        child.Exited+=exited;
        try{
            child.EnableRaisingEvents=true;
            if(child.HasExited)return;
            using(token.Register(()=>done.TrySetCanceled()))
                await done.Task.ConfigureAwait(false);
        }finally{child.Exited-=exited;}
    }
}
