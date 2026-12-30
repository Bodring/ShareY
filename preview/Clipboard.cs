using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;

namespace ShareYPreview {
 // Retain the one original payload, never attach it to the disk catalogue.
 internal sealed class ClipboardImage : MediaFile {
    private readonly object gate=new object();
    private readonly CancellationTokenSource lifetime=new CancellationTokenSource();
    internal CancellationToken Expired {get;}
    internal byte[] Png {get;private set;}
    private int readers;
    internal ClipboardImage(long id,byte[] data,DateTime stamp,string caption){
        Png=data;Id=id;Length=data.Length;Path=caption;Mime="image/png";Modified=stamp;
        Width=At(16);Height=At(20);Expired=lifetime.Token;
    }
    private int At(int k)=>(Png[k]<<24)|(Png[k+1]<<16)|(Png[k+2]<<8)|Png[k+3];
    // A file save or native decode may still be reading when the clipboard
    // changes. Drop UI references now, erase once the last reader is done.
    internal sealed class Reader : IDisposable {
        private ClipboardImage owner;
        internal byte[] Bytes {get;private set;}
        internal Reader(ClipboardImage image){owner=image;Bytes=image.Png;}
        public void Dispose(){
            var image=Interlocked.Exchange(ref owner,null);
            if(image==null)return;
            var data=Bytes;Bytes=null;
            lock(image.gate){
                if(--image.readers!=0||image.Png!=null)return;
            }
            Array.Clear(data,0,data.Length);
        }
    }
    internal Reader Borrow(){
        lock(gate){
            if(Png==null)throw new OperationCanceledException();
            var reader=new Reader(this);readers++;return reader;
        }
    }
    internal Task<T> UseAsync<T>(Func<byte[],T> work){
        var reader=Borrow();
        try{return Task.Run(()=>{using(reader)return work(reader.Bytes);});}
        catch{reader.Dispose();throw;}
    }
    internal void Retire(){
        byte[] data;
        lock(gate){
            if(Png==null)return;
            data=readers==0?Png:null;Png=null;
        }
        try{lifetime.Cancel();}
        finally{
            lifetime.Dispose();
            if(data!=null)Array.Clear(data,0,data.Length);
        }
    }
 }
 internal sealed partial class Shell {
    // Watch only the lifetime of an image sent by this process. No clipboard
    // formats are enumerated and no data is ever read back from Windows.
    [DllImport("user32.dll")] private static extern bool AddClipboardFormatListener(IntPtr hwnd);
    [DllImport("user32.dll")] private static extern bool RemoveClipboardFormatListener(IntPtr hwnd);
    private uint CurrentSequence(){
#if PREVIEW_TEST
        if(Program.Quiet)return fakeSequence;
#endif
        return GetClipboardSequenceNumber();
    }
    private bool listening,savingClip;
    private System.Windows.Forms.Timer retryClipboard;
#if PREVIEW_TEST
    private bool simulateListenerFailure;
#endif
    private void WatchClipboard(){
        if(clipboardSequence==0||closing||!IsHandleCreated)return;
#if PREVIEW_TEST
        if(Program.Quiet&&!simulateListenerFailure)return;
#endif
        if(!Program.Quiet)listening=AddClipboardFormatListener(Handle);
        // A failed notification registration must not keep a private PNG
        // alive forever in a hidden window. Normal operation never polls.
        if(listening){
            retryClipboard?.Dispose();retryClipboard=null;
        }else if(retryClipboard==null){
            retryClipboard=new System.Windows.Forms.Timer{Interval=1250};
            retryClipboard.Tick+=(s,e)=>{
                if(s!=retryClipboard)return;
                CheckClipboard();
                if(s==retryClipboard)WatchClipboard();
            };
            retryClipboard.Start();
        }
        CheckClipboard();
    }
    private ClipboardImage memoryImage;
    private PhotoViewer memoryViewer;
    private DateTime clipTime;
    private long ClipId=>-(long)clipboardSequence;
    private void CheckClipboard(){
        if(clipboardSequence!=0&&CurrentSequence()!=clipboardSequence)ForgetClipboard();
    }
    private void ForgetClipboard(){
        retryClipboard?.Dispose();retryClipboard=null;
        if(listening&&IsHandleCreated)RemoveClipboardFormatListener(Handle);
        listening=false;
        if(clipboardSequence!=0)Invalidate();
        var old=memoryImage;
        memoryImage=null;clipboardFile=null;clipboardSequence=0;
        old?.Retire();
        if(memoryViewer!=null&&!memoryViewer.IsDisposed&&!savingClip)memoryViewer.Close();
    }
    internal void ResumeClipboard(uint sequence,string file){
        if(!string.IsNullOrEmpty(file))TrackClipboard(sequence,file);
    }
    private bool TrackClipboard(uint sequence,string file){
        // A delayed native event must not evict a newer, valid capture.
        if(sequence==0||closing||CurrentSequence()!=sequence){CheckClipboard();return false;}
        ForgetClipboard();
        if(CurrentSequence()!=sequence||closing)return false;
        clipboardSequence=sequence;clipboardFile=file;
        WatchClipboard();
        CheckClipboard();
        return clipboardSequence!=0;
    }
    internal void FromMemory(byte[] png,uint sequence,DateTime captured=default){
        if(png==null||png==memoryImage?.Png)return;
        ClipboardImage shot=null;
        try{
            CheckClipboard();
            if(closing||sequence==0||clipboardSequence==sequence||CurrentSequence()!=sequence||
               png.Length<33||png.Length>64*1024*1024||png[0]!=137||png[1]!=80||png[2]!=78||png[3]!=71||
               png[4]!=13||png[5]!=10||png[6]!=26||png[7]!=10||png[12]!='I'||png[13]!='H'||png[14]!='D'||png[15]!='R')return;
            shot=new ClipboardImage(-(long)sequence,png,captured==default?DateTime.Now:captured,T("Снимок в буфере"));
            if(shot.Width<1||shot.Height<1||shot.Width>100000||shot.Height>100000||
               shot.Width*(long)shot.Height>NativeImage.MaximumPixels||!TrackClipboard(sequence,null))return;
            lastSaved=null;clipTime=shot.Modified;memoryImage=shot;png=null;
            Invalidate();
        }finally{
            if(png!=null){
                if(shot!=null)shot.Retire();
                else Array.Clear(png,0,png.Length);
            }
        }
    }
    private ClipboardImage ActiveClip(long id){
        CheckClipboard();
        return id==ClipId?memoryImage:null;
    }
    private void SavedClip(ClipboardImage image,string path){
        if(ActiveClip(image.Id)!=image)return;
        memoryImage=null;clipboardFile=path;image.Retire();
    }
    private void FinishSavingClip(){
        savingClip=false;
        if(memoryViewer!=null&&!memoryViewer.IsDisposed&&memoryViewer.Current!=memoryImage)memoryViewer.Close();
    }
    private void OpenClip(long id){
        var current=ActiveClip(id);
        if(current==null)throw new ApplicationException("Буфер обмена уже изменился.");
        using(var window=new PhotoViewer(this,current,null,new System.Collections.Generic.List<MediaFile>{current})){
            try{memoryViewer=window;window.ShowDialog(this);}
            finally{memoryViewer=null;}
        }
    }
    private async Task SaveClip(long id){
        var data=ActiveClip(id);
        if(data==null)throw new ApplicationException("Буфер обмена уже изменился.");
        if(savingClip)return;
        savingClip=true;
        try{
            string folder=catalog.Root,stem="ShareY "+clipTime.ToString("yyyy-MM-dd HH-mm-ss");
            string path=await data.UseAsync(png=>Catalog.SaveCopy(folder,stem,png));
            if(closing)return;
            if(folder==catalog.Root){
                SavedClip(data,path);
                if(historyEnabled)GalleryProfile.RememberRecent(path);
                catalog.Touch(path);lastSaved=historyEnabled?path:null;
                Notice(T("Сохранено")+" · "+Path.GetFileName(path));
                RefreshFiles(true);
            }
        }finally{FinishSavingClip();}
    }
 }
}
