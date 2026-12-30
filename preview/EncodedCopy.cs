using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading.Tasks;

namespace ShareYPreview {
 // The final CF_UNICODETEXT buffer belongs to Windows on success. Build it in
 // chunks, without retaining the original 24 MiB or two large managed strings.
 internal sealed class EncodedCopy : IDisposable {
    internal const long Limit=24L*1024*1024;
    [DllImport("kernel32")]private static extern IntPtr GlobalAlloc(uint flags,UIntPtr size);
    [DllImport("kernel32")]private static extern IntPtr GlobalLock(IntPtr memory);
    [DllImport("kernel32")]private static extern bool GlobalUnlock(IntPtr memory);
    [DllImport("kernel32")]private static extern IntPtr GlobalFree(IntPtr memory);
    [DllImport("user32")]private static extern bool OpenClipboard(IntPtr owner);
    [DllImport("user32")]private static extern bool CloseClipboard();
    [DllImport("user32")]private static extern bool EmptyClipboard();
    [DllImport("user32")]private static extern IntPtr SetClipboardData(uint format,IntPtr memory);
    private IntPtr memory;
    private EncodedCopy(int chars){
        memory=GlobalAlloc(0x42,(UIntPtr)checked((uint)(chars+1)*2));
        if(memory==IntPtr.Zero)throw new OutOfMemoryException();
    }
    internal static string Markdown(string path){
        string alt=Path.GetFileName(path).Replace("[",@"\[").Replace("]",@"\]");
        string url=new Uri(path).AbsoluteUri.Replace("(","%28").Replace(")","%29").Replace("[","%5B").Replace("]","%5D");
        return "!["+alt+"]("+url+")";
    }
    internal static int Length(long bytes,int prefix){
        if(bytes<0||bytes>Limit||prefix<0||prefix>1024)throw new InvalidDataException();
        return checked(prefix+(int)((bytes+2)/3)*4);
    }
    internal static EncodedCopy Prepare(MediaFile file,int mode){
        if(mode<0||mode>2||file.Type!=null)throw new InvalidDataException();
        string header=mode==2?Markdown(file.Path):mode==1?"data:"+file.Mime+";base64,":"";
        int size=mode==2?header.Length:Length(file.Length,header.Length);
        using(var stream=file.Open(FileShare.Read)){
            var block=new EncodedCopy(size);
            try{
                var start=GlobalLock(block.memory);
                if(start==IntPtr.Zero)throw new OutOfMemoryException();
                try{
                    int used=0;
                    if(header.Length>0){Marshal.Copy(header.ToCharArray(),0,start,header.Length);used=header.Length;}
                    if(mode!=2){
                        byte[] chunk=new byte[3*8192];char[] encoded=new char[4*8192];
                        long left=file.Length;
                        while(left>0){
                            int length=(int)Math.Min(left,chunk.Length),at=0;
                            while(at<length){
                                int got=stream.Read(chunk,at,length-at);
                                if(got==0)throw new EndOfStreamException();
                                at+=got;
                            }
                            int count=Convert.ToBase64CharArray(chunk,0,length,encoded,0);
                            if(count>size-used)throw new InvalidDataException();
                            Marshal.Copy(encoded,0,IntPtr.Add(start,used*2),count);
                            used+=count;left-=length;
                        }
                    }
                    if(used!=size)throw new InvalidDataException();
                    Marshal.WriteInt16(start,size*2,0);
                }finally{GlobalUnlock(block.memory);}
                return block;
            }catch{block.Dispose();throw;}
        }
    }
#if PREVIEW_TEST
    internal string Inspect(){
        var start=GlobalLock(memory);
        try{return Marshal.PtrToStringUni(start);}finally{GlobalUnlock(memory);}
    }
#endif
    internal bool Publish(IntPtr owner){
        if(Program.Quiet||owner==IntPtr.Zero||memory==IntPtr.Zero)return false;
        if(!OpenClipboard(owner))return false;
        try{
            if(!EmptyClipboard()||SetClipboardData(13,memory)==IntPtr.Zero)throw new IOException();
            memory=IntPtr.Zero;return true;
        }finally{CloseClipboard();}
    }
    public void Dispose(){if(memory!=IntPtr.Zero)GlobalFree(memory);memory=IntPtr.Zero;}
 }
 internal sealed partial class Shell {
    private bool encodingText;
    private void CopyAs(MediaFile f,int mode,Action done=null){
        if(encodingText){Notice(T("Копирование…"));return;}
        Validate(f);
        Guard(async ()=>{
            encodingText=true;
            try{
                uint sequence=CurrentSequence();
                using(var data=await Task.Run(()=>EncodedCopy.Prepare(f,mode))){
                    if(closing||!ready||Program.Quiet)return;
                    for(int retry=0;;retry++){
                        if(closing||!ready)return;
                        if(CurrentSequence()!=sequence)throw new ApplicationException("Буфер обмена уже изменился.");
                        if(data.Publish(Handle))break;
                        if(retry>=5)throw new IOException();
                        await Task.Delay(45);
                    }
                }
                if(done!=null)done();else Notice(T("Скопировано"));
            }finally{encodingText=false;}
        });
    }
 }
}
