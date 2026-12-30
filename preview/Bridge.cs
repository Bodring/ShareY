using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;
using System.Linq;
using System.Diagnostics;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Forms;


namespace ShareYPreview {
 internal sealed partial class Shell {
    private int changeId;
    private int Value(string key,int fallback=0){
        if(look!=null){
            if(key=="IconPack")return look.Pack;
            if(look.Shown.Number(key,out int n))return n;
            if(key=="HeadingFontIndex")return -1;
            if(key=="RaisedButtons"||key=="FillOnly"||key=="AccentTitles"||key=="PixelStep")return 0;
        }
        return config!=null&&config.TryGetValue(key,out var s)&&int.TryParse(s,out int v)?v:fallback;
    }
    private string Option(string key,string fallback="")=>config!=null&&config.TryGetValue(key,out var s)?s:fallback;
    private void Apply(params (string key,int value)[] pairs)=>WriteChoices(pairs,false);
    private void WriteChoices((string key,int value)[] pairs,bool undo,bool section=false){
        if(pairs.Length<1||pairs.Length>100)throw new InvalidDataException();
        var text=new StringBuilder();
        foreach(var pair in pairs){
            if(pair.key.Length<1||pair.key.Length>32||pair.key.Any(c=>!(c>='A'&&c<='Z'||c>='a'&&c<='z'||c>='0'&&c<='9')))
                throw new InvalidDataException();
            text.Append(pair.key).Append('=').Append(pair.value).Append('\n');
        }
        if(!Program.Send(Op.Apply,++changeId,text:text.ToString()))throw new IOException();
        TrackEdit(changeId,pairs,undo,section);
    }
    private void Preset(int slot,int mask,string title=""){
        if(slot<0||slot>2||mask < -2||mask>511||title.Length>24||title.Any(char.IsControl))throw new InvalidDataException();
        if(!Program.Send(Op.Profile,slot,mask,text:title))throw new IOException();
    }
    private void Validate(MediaFile f){
        if(f==null||catalog.Find(f.Id)!=f||!f.SameFile()){RequestScan();throw new FileNotFoundException();}
    }
    private void Edit(MediaFile f,bool ocr=false,ImageTool tool=ImageTool.Markup){
        if(f is ClipboardImage){
            if(ocr)Guard(()=>ReadMemory(f.Id));else Guard(()=>EditMemory(f.Id,tool));
            return;
        }
        Validate(f);
        if(f.Type!=null)throw new InvalidDataException();
        if(ocr){
            if(!Program.Send(Op.Ocr,text:f.Path))throw new IOException();
        }else{
            // Pin the already validated file, even if its path is reused
            // before the editor has created its first window.
            using(var lease=NativeImage.OpenImage(f))
                if(!PV_EditFile(lease.SafeFileHandle,tool,historyEnabled?f.Id:0,historyEnabled?f.Version:0))throw new ApplicationException("Не удалось открыть файл в редакторе.");
        }
    }
    private async void Guard(Func<Task> operation){
        try{await operation();}
        catch(Exception ex){Restore();Problem(ex);}
    }
    private void Problem(Exception ex){
        Program.Log(ex);
        Warn(T(ex is ApplicationException?ex.Message:ex is FileNotFoundException?"Файл изменён или перемещён.":
             ex is UnauthorizedAccessException?"Нет доступа к файлу или папке.":"Не удалось выполнить действие."));
    }
    // The encoder borrows the same oriented pixels we publish as CF_BITMAP.
    // Keep its VirtualAlloc block alive through the synchronous OLE flush.
    private sealed class DisplayPng : SafeBuffer {
        [DllImport("kernel32.dll",CharSet=CharSet.Unicode,ExactSpelling=true)]
        private static extern IntPtr LoadLibraryExW(string path,IntPtr file,uint flags);
        [DllImport("kernel32.dll",ExactSpelling=true)]
        private static extern IntPtr GetProcAddress(IntPtr module,string name);
        [DllImport("kernel32.dll")] private static extern bool FreeLibrary(IntPtr module);
        [DllImport("kernel32.dll")] private static extern bool VirtualFree(IntPtr address,UIntPtr size,uint type);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate int EncodePng(IntPtr p,int width,int height,int stride,int capacity,int level,
            int ppmX,int ppmY,out IntPtr data,out int length);
        internal DisplayPng():base(true){}
        protected override bool ReleaseHandle()=>VirtualFree(handle,UIntPtr.Zero,0x8000);
        private Stream Native(Bitmap image,int level){
            if(image.PixelFormat!=PixelFormat.Format32bppPArgb)return null;
            string path=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"engine","ImageExport.dll");
            const uint dllLoadDir=0x100,system32=0x800;
            IntPtr module=LoadLibraryExW(path,IntPtr.Zero,dllLoadDir|system32);
            if(module==IntPtr.Zero)return null;
            try{
                var entry=GetProcAddress(module,"imageDisplayPng");
                if(entry==IntPtr.Zero)return null;
                var encode=Marshal.GetDelegateForFunctionPointer<EncodePng>(entry);
                int w=image.Width,h=image.Height;
                int x=(int)(image.HorizontalResolution*100.0/2.54),y=(int)(image.VerticalResolution*100.0/2.54);
                var pixels=image.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,image.PixelFormat);
                try{
                    if(pixels.Stride<w*4)return null;
                    int status=encode(pixels.Scan0,w,h,pixels.Stride,checked(pixels.Stride*h),level,x,y,out var data,out int length);
                    SetHandle(data);
                    if(status!=0||IsInvalid||length<=0)return null;
                    Initialize((uint)length);
                    return new UnmanagedMemoryStream(this,0,length);
                }finally{image.UnlockBits(pixels);}
            }finally{FreeLibrary(module);}
        }
        internal Stream Encode(Bitmap image,int level){
            var native=Native(image,level);
            if(native!=null)return native;
            var png=new MemoryStream();
            try{image.Save(png,ImageFormat.Png);png.Position=0;return png;}
            catch{png.Dispose();throw;}
        }
    }
    private static DataObject BitmapDataObject(Bitmap bitmap,Stream png){
        var data=new DataObject();data.SetImage(bitmap);
        data.SetData("PNG",false,png);
        return data;
    }
    private static Bitmap ReadBitmap(MediaFile f){
        if(f.Type!=null||f.Width*(long)f.Height>100000000)throw new ApplicationException("Откройте этот файл в редакторе.");
        return NativeImage.Read(f,f.Width,f.Height);
    }
    // An 8K bitmap alone is 126 MiB. Repeated shortcuts must not start
    // concurrent decoders. Only the latest request may publish its result.
    private readonly System.Threading.SemaphoreSlim copyGate=new System.Threading.SemaphoreSlim(1,1);
    private MediaFile copySource;
    private int copyVersion,copyRevision;
    private uint copySequence;
    private async Task<bool> QueueCopy(MediaFile source,Func<Func<bool>,uint,Task<bool>> action){
        int revision=catalog.Revision;
        uint sequence=Program.Quiet?0:GetClipboardSequenceNumber();
        if(source!=null&&copySource==source&&copyRevision==revision&&copySequence==sequence)return false;
        int id=++copyVersion;
        copySource=source;copyRevision=revision;copySequence=sequence;
        bool Current()=>id==copyVersion&&ready&&!closing&&historyEnabled&&catalog.Revision==revision;
        await copyGate.WaitAsync();
        try{
            if(!Current())return false;
            CheckSequence(sequence);
            return await action(Current,sequence);
        }catch(Exception) when(!Current()){return false;}
        finally{
            if(id==copyVersion)copySource=null;
            copyGate.Release();
        }
    }
    private static void CheckSequence(uint sequence){
        if(!Program.Quiet&&GetClipboardSequenceNumber()!=sequence)throw new ApplicationException("Буфер обмена уже изменился.");
    }
    private static async Task<bool> PublishCopy(DataObject data,Func<bool> current,uint sequence,Func<Task> recheck=null){
        // OLE's built-in retry sleeps on the UI thread and cannot check
        // whether a newer clipboard item has arrived between attempts.
        const int cantOpen=unchecked((int)0x800401d0);
        for(int retry=0;!Program.Quiet&&current();retry++){
            CheckSequence(sequence);
            try{Clipboard.SetDataObject(data,true,0,0);return true;}
            catch(ExternalException e) when(e.ErrorCode==cantOpen&&retry<6&&sequence!=0&&GetClipboardSequenceNumber()==sequence){
                await Task.Delay(45);
                if(recheck!=null&&current())await recheck();
            }
        }
        return false;
    }
    private Task<bool> CopyFile(MediaFile f)=>QueueCopy(f,async (current,sequence)=>{
        bool ValidFile(){
            if(!current())return false;
            Validate(f);
            return true;
        }
        Validate(f);
        if(f.Type=="gif"){
            bool Current()=>current()&&catalog.Find(f.Id)==f;
#if PREVIEW_TEST
            if(Program.Quiet&&testTransferGate!=null)await testTransferGate;
            if(!await CopyGif(f,Current,data=>lastCopyTest=ReadDropFiles(data),sequence))return false;
#else
            if(!await CopyGif(f,Current,expected:sequence))return false;
#endif
            Notice(T("Файл скопирован"));
            return true;
        }
        if(Program.Quiet)return false;
        if(f.Type!=null){
            if(!await PublishCopy(FileDropData(new[]{f}),ValidFile,sequence))return false;
            Notice(T("Файл скопирован"));return true;
        }
        int level=Math.Min(9,Math.Max(0,Value("Compression",1)));
        using(var bitmap=await Task.Run(()=>ReadBitmap(f)))
        using(var bytes=new DisplayPng()){
            if(!current())return false;
            CheckSequence(sequence);
            using(var png=await Task.Run(()=>bytes.Encode(bitmap,level))){
                if(!current())return false;
                if(!await PublishCopy(BitmapDataObject(bitmap,png),ValidFile,sequence))return false;
            }
        }
        TrackClipboard(GetClipboardSequenceNumber(),f.Path);
        Notice(T("Скопировано"));
        return true;
    });
    private static ProcessStartInfo ExploreSelection(string path){
        if(string.IsNullOrEmpty(path)||path.IndexOfAny(new[]{'"','\r','\n'})>=0||!Path.IsPathRooted(path))throw new InvalidDataException();
        return new ProcessStartInfo(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"explorer.exe"),
            "/select,\""+path+"\""){UseShellExecute=false};
    }
    private void Reveal(MediaFile f){
        if(!f.SameFile())throw new FileNotFoundException();
        var target=ExploreSelection(f.Path);
#if PREVIEW_TEST
        if(Program.Quiet){testRevealed=f.Path;testLaunch=target;return;}
#endif
        Process.Start(target)?.Dispose();
    }
 }
}
