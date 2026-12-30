using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
using System.Runtime.InteropServices;
namespace ShareYPreview {
 internal sealed partial class Shell {
    [DllImport("user32.dll")] private static extern bool OpenClipboard(IntPtr owner);
    [DllImport("user32.dll")] private static extern bool CloseClipboard();
    [DllImport("user32.dll")] private static extern bool EmptyClipboard();
    [DllImport("user32.dll")] private static extern IntPtr SetClipboardData(uint format,IntPtr handle);
    [DllImport("kernel32.dll")] private static extern IntPtr GlobalAlloc(uint flags,UIntPtr bytes);
    [DllImport("kernel32.dll")] private static extern IntPtr GlobalLock(IntPtr mem);
    [DllImport("kernel32.dll")] private static extern bool GlobalUnlock(IntPtr mem);
    [DllImport("kernel32.dll")] private static extern IntPtr GlobalFree(IntPtr mem);
    private enum ImageTool { Markup=0, Measure=1, Redact=2 }
    [DllImport("ShareY.Core.dll",ExactSpelling=true)]
    private static extern bool PV_EditFile(Microsoft.Win32.SafeHandles.SafeFileHandle file,ImageTool tool,long source=0,long version=0);
    [DllImport("ShareY.Core.dll",ExactSpelling=true)]
    private static extern bool PV_EditPng([In] byte[] png,int length,uint sequence,ImageTool tool=ImageTool.Markup);
    private bool readingMemory,editingMemory;
    private CancellationTokenSource memoryStop;
    private async Task EditMemory(long id,ImageTool tool=ImageTool.Markup){
        if(editingMemory)return;
        var image=ActiveClip(id);
        if(image==null)throw new ApplicationException("Буфер обмена уже изменился.");
        editingMemory=true;
        try{
            Invalidate();
            bool opened=await image.UseAsync(png=>PV_EditPng(png,png.Length,checked((uint)-id),tool));
            if(!opened&&!closing)Notice(T(ActiveClip(id)!=image?"Буфер обмена уже изменился.":"Не удалось открыть файл в редакторе."));
        }finally{editingMemory=false;if(!closing)Invalidate();}
    }
#if PREVIEW_TEST
    private string fakeText,testSaveAs;
#endif
    private static void SetReadText(byte[] bytes){
        var memory=GlobalAlloc(0x42,(UIntPtr)(bytes.Length+2));
        if(memory==IntPtr.Zero)throw new OutOfMemoryException();
        try{
            var ptr=GlobalLock(memory);if(ptr==IntPtr.Zero)throw new OutOfMemoryException();
            try{Marshal.Copy(bytes,0,ptr,bytes.Length);}finally{GlobalUnlock(memory);}
            if(!EmptyClipboard()||SetClipboardData(13,memory)==IntPtr.Zero)throw new ExternalException();
            memory=IntPtr.Zero; // Windows owns the successful transfer.
        }finally{
            if(memory!=IntPtr.Zero)try{
                var ptr=GlobalLock(memory);
                if(ptr!=IntPtr.Zero)try{
                    Array.Clear(bytes,0,bytes.Length);
                    Marshal.Copy(bytes,0,ptr,bytes.Length);
                }finally{GlobalUnlock(memory);}
            }finally{GlobalFree(memory);}
        }
    }
    private async Task<bool> CopyReadText(ClipboardImage image,byte[] bytes,CancellationToken cancel){
        if(bytes.Length==0||bytes.Length%2!=0)throw new InvalidDataException();
        for(int attempt=0;attempt<6;attempt++){
            if(closing||ActiveClip(image.Id)!=image)return false;
            cancel.ThrowIfCancellationRequested();
#if PREVIEW_TEST
            if(Program.Quiet){
                fakeText=Encoding.Unicode.GetString(bytes);return true;
            }
#endif
            if(OpenClipboard(Handle))try{
                if(-(long)GetClipboardSequenceNumber()!=image.Id)return false;
                SetReadText(bytes);return true;
            }finally{CloseClipboard();}
            await Task.Delay(45,cancel);
        }
        throw new ExternalException();
    }
    private async Task ReadMemory(long id){
        if(readingMemory)return;
        var image=ActiveClip(id);
        if(image==null)throw new ApplicationException("Буфер обмена уже изменился.");
        var tag=ReadLanguage();readingMemory=true;
        try{
            Notice(T("Распознавание текста…"));
            using(var stop=memoryStop=CancellationTokenSource.CreateLinkedTokenSource(image.Expired)){
                stop.CancelAfter(65000);
#if PREVIEW_TEST
                if(Program.Quiet)tag="en-US";
#endif
                var reply=await Task.Run(()=>new PendingReply<byte>(PixelWorker("--preview-read "+tag,image,2097152,stop.Token),stop.Token));
                var result=reply.Take();
                try{
                    if(closing)return;
                    var ok=await CopyReadText(image,result,stop.Token);
                    CheckClipboard();
                    if(!closing&&(ok||memoryImage==null&&clipboardFile==null))
                        Notice(T(ok?"Текст скопирован":"Буфер изменился. Новое содержимое сохранено."));
                }finally{Array.Clear(result,0,result.Length);}
            }
        }catch(OperationCanceledException)when(image.Expired.IsCancellationRequested){
            if(!closing&&memoryImage==null&&clipboardFile==null)Notice(T("Буфер изменился. Новое содержимое сохранено."));
        }catch(ApplicationException e){if(!closing)Notice(T(e.Message));}
        catch(Exception){if(!closing)Notice(T("Не удалось распознать или скопировать текст."));}
        finally{memoryStop=null;readingMemory=false;if(!closing)Invalidate();}
    }
    private string ChoosePng(string stem,IWin32Window owner){
#if PREVIEW_TEST
        if(Program.Quiet){
            string path=testSaveAs;testSaveAs=null;
            if(path!=null&&!Path.GetFullPath(path).StartsWith(Program.Profile+@"\QA-",StringComparison.OrdinalIgnoreCase))throw new InvalidDataException();
            return path;
        }
#endif
        using(var dialog=new SaveFileDialog{Title=T("Сохранить как…"),FileName=stem+".png",Filter="PNG (*.png)|*.png",
                AddExtension=true,DefaultExt="png",OverwritePrompt=true,ValidateNames=true,RestoreDirectory=true}){
            if(dialog.ShowDialog(owner)!=DialogResult.OK)return null;
            if(!Path.GetExtension(dialog.FileName).Equals(".png",StringComparison.OrdinalIgnoreCase))
                throw new ApplicationException("Укажите имя с расширением .png.");
            return dialog.FileName;
        }
    }
    private static (uint volume,ulong item,ulong written,uint bytes)? PngTarget(string path){
        if(!File.Exists(path))return null;
        if(!FeatureSet.Plain(path,false))throw new IOException();
        using(var stream=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete))
            return Catalog.IndexStamp(stream);
    }
    private static void SavePng(string path,byte[] data,(uint volume,ulong item,ulong written,uint bytes)? replace){
        var temp=Path.Combine(Path.GetDirectoryName(path),".sharey-"+Guid.NewGuid().ToString("N")+".tmp");
        bool created=false;
        try{
            using(var file=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                created=true;file.Write(data,0,data.Length);file.Flush(true);
            }
            if(replace.HasValue){
                // A different file may have been published while the PNG was written.
                if(!replace.Equals(PngTarget(path)))throw new FileNotFoundException();
                File.Replace(temp,path,null);
            }else File.Move(temp,path);
            created=false;
        }finally{if(created)try{File.Delete(temp);}catch(IOException){}}
    }
    private async Task<bool> ExportMemory(long id,IWin32Window owner){
        var image=ActiveClip(id);
        if(image==null)throw new ApplicationException("Буфер обмена уже изменился.");
        if(savingClip)return false;
        savingClip=true;
        try{
            var target=ChoosePng("ShareY "+clipTime.ToString("yyyy-MM-dd HH-mm-ss"),owner);
            if(target==null)return false;
            if(ActiveClip(id)!=image)throw new ApplicationException("Буфер обмена уже изменился.");
            var replace=PngTarget(target);
            await image.UseAsync(png=>{SavePng(target,png,replace);return true;});
            if(closing)return true;
            SavedClip(image,target);
            Notice(T("Сохранено")+" · "+Path.GetFileName(target));
            if(ready&&historyEnabled){catalog.Touch(target);RefreshFiles(true);}
            return true;
        }finally{FinishSavingClip();}
    }
 }
}
