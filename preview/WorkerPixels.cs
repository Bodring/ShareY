using System;
using System.Collections.Generic;
using System.IO;
using System.Diagnostics;
using System.Threading;
namespace ShareYPreview {
 internal sealed partial class Shell {
    // A completed worker task may wait behind a modal window. Cancellation
    // can reclaim the reply until the UI takes responsibility for it.
    private sealed class PendingReply<T> {
        private T[] data;
        private readonly CancellationTokenRegistration release;
        internal PendingReply(T[] result,CancellationToken cancel){
            data=result;
            try{release=cancel.Register(Clear);}
            catch{Clear();throw;}
        }
        private void Clear(){
            var old=Interlocked.Exchange(ref data,null);
            if(old!=null)Array.Clear(old,0,old.Length);
        }
        internal T[] Take(){
            release.Dispose();
            return Interlocked.Exchange(ref data,null)??throw new OperationCanceledException();
        }
    }
    // Original PNG bytes and recognized text only travel in anonymous pipes.
    // Read the result before waiting: a full preview is larger than a pipe buffer.
    private static byte[] PixelWorker(string args,ClipboardImage image,int max,CancellationToken cancel)=>
        PixelWorker(args,input=>{
            using(var reader=image.Borrow()){
                var bytes=reader.Bytes;
                var header=BitConverter.GetBytes(bytes.Length);
                input.Write(header,0,header.Length);input.Write(bytes,0,bytes.Length);
            }
        },max,cancel);
    // The pipe has no size prefix on replies. Keep bounded blocks below the
    // large object threshold and clear them even when a read is interrupted.
    private static byte[] ReadWorkerReply(Stream pipe,int max,CancellationToken cancel){
        if(max<1)throw new InvalidDataException();
        var blocks=new List<byte[]>();
        int length=0;
        try{
            while(length<max){
                cancel.ThrowIfCancellationRequested();
                var block=new byte[Math.Min(8192,max-length)];
                blocks.Add(block);
                int used=0;
                while(used<block.Length){
                    int n=pipe.Read(block,used,block.Length-used);
                    cancel.ThrowIfCancellationRequested();
                    if(n==0)break;
                    used+=n;
                }
                length+=used;
                if(used<block.Length)break;
            }
            if(length==max&&pipe.ReadByte()!=-1)throw new InvalidDataException();
            cancel.ThrowIfCancellationRequested();
            var result=new byte[length];
            int offset=0;
            foreach(var block in blocks){
                int n=Math.Min(length-offset,block.Length);
                Buffer.BlockCopy(block,0,result,offset,n);offset+=n;
            }
            return result;
        }finally{foreach(var block in blocks)Array.Clear(block,0,block.Length);}
    }
    private static void StopPixelWorker(Process process){
        try{if(!process.HasExited)process.Kill();}
        catch(System.ComponentModel.Win32Exception){}
        catch(InvalidOperationException){}
    }
    private static byte[] PixelWorker(string args,Action<Stream> send,int max,CancellationToken cancel){
        var info=new ProcessStartInfo(Path.Combine(Program.Home,"engine","GalleryWorker.exe"),args){
            UseShellExecute=false,CreateNoWindow=true,RedirectStandardOutput=true,RedirectStandardInput=true};
        cancel.ThrowIfCancellationRequested();
        byte[] result=null;
        try{
            using(var process=BinaryPipe.Start(info)){
                try{
                    using(var abort=cancel.Register(()=>StopPixelWorker(process)))
                    using(var output=process.StandardOutput.BaseStream){
                        using(var input=process.StandardInput.BaseStream){
                            cancel.ThrowIfCancellationRequested();send(input);
                        }
                        result=ReadWorkerReply(output,max,cancel);
                        process.WaitForExit();cancel.ThrowIfCancellationRequested();
                        if(process.ExitCode==6)throw new ApplicationException("На изображении не удалось найти текст.");
                        if(process.ExitCode==8)throw new ApplicationException("Установите язык распознавания в параметрах Windows.");
                        if(process.ExitCode!=0||result.Length==0)throw new IOException();
                    }
                }catch{
                    StopPixelWorker(process);
                    cancel.ThrowIfCancellationRequested();
                    throw;
                }
            }
            return result;
        }catch{
            if(result!=null)Array.Clear(result,0,result.Length);
            throw;
        }
    }
    private string ReadLanguage(){
        var languages=new[]{"ru-RU","en-US","de-DE","es-ES","fr-FR","zh-CN"};
        return config.TryGetValue("LanguageId",out string key)&&int.TryParse(key,out int lang)&&lang>=0&&lang<6?languages[lang]:"ru-RU";
    }
 }
}
