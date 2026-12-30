// Native messaging terminates here. Only two PNG messages are accepted, no
// script, URL or file names. The editor is a separate, short-lived process.
using System;
using System.IO;
using System.Text;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Buffers;
using System.Buffers.Text;
using System.Buffers.Binary;
using SkiaSharp;
internal static partial class LiteCapture {
    const string ChromiumOrigin="chrome-extension://hbcfmjnpkalbhmkajkclhcehjihongek/";
    const string GeckoId="render@sharey.local";
    static bool SourceCommand(string[] args)=>args.Length>0&&(
        args[0]==ChromiumOrigin||(args.Length==2&&args[1]==GeckoId&&Path.IsPathFullyQualified(args[0]))||
#if !PREVIEW_SHIPPING
        args[0]=="--web-test"||args[0]=="--web-test-mark"||args[0]=="--web-test-cancel"||
        args[0]=="--pdf-test"||args[0]=="--browser-setup"||
#endif
        args[0]=="--pdf");
    [DllImport("kernel32.dll")] static extern bool DuplicateHandle(IntPtr from,IntPtr handle,IntPtr to,out IntPtr result,uint access,bool inherit,uint options);
    [DllImport("kernel32.dll")] static extern IntPtr GetStdHandle(int index);
    [DllImport("kernel32.dll")] static extern bool SetHandleInformation(IntPtr h,uint mask,uint flags);
    [DllImport("kernel32.dll")] static extern bool PeekNamedPipe(IntPtr h,IntPtr data,uint size,IntPtr read,out uint ready,IntPtr left);
    [DllImport("user32.dll")] static extern bool AllowSetForegroundWindow(uint pid);
    [DllImport("winmm.dll",CharSet=CharSet.Unicode)]static extern bool PlaySoundW(string path,IntPtr module,uint flags);
    static void SizeLimit(int w,int h){
        if(w<1||h<1||w>16384||h>16384||(long)w*h>24000000)throw new InvalidDataException("size");
    }
    // Only one pixel section per stage. The browser preview is freed before
    // the request for final content is issued.
    sealed class RenderPixels : IDisposable {
        public readonly int W,H;
        IntPtr map,address;
        public RenderPixels(int width,int height){
            SizeLimit(width,height);W=width;H=height;
            uint bytes=checked((uint)(W*H*4));
            map=CreateFileMappingW((IntPtr)(-1),IntPtr.Zero,4,0,bytes,null);
            if(map!=IntPtr.Zero)address=MapViewOfFile(map,6,0,0,(UIntPtr)bytes);
            if(address==IntPtr.Zero){Dispose();throw new IOException("memory");}
        }
        public void Dispose(){
            if(address!=IntPtr.Zero){UnmapViewOfFile(address);address=IntPtr.Zero;}
            if(map!=IntPtr.Zero){CloseHandle(map);map=IntPtr.Zero;}
        }
        public void Send(Process child,BinaryWriter pipe){
            if(!DuplicateHandle((IntPtr)(-1),map,child.Handle,out var remote,0,false,2))throw new IOException("mapping");
            pipe.Write(W);pipe.Write(H);pipe.Write(remote.ToInt64());pipe.Flush();
        }
        public SKBitmap View(){
            var view=new SKBitmap();
            if(!view.InstallPixels(new SKImageInfo(W,H,SKColorType.Bgra8888,SKAlphaType.Premul),address,W*4)){
                view.Dispose();throw new IOException("pixels");
            }
            return view;
        }
        public static RenderPixels FromBitmap(SKBitmap image){
            var pixels=new RenderPixels(image.Width,image.Height);
            try{
                using var view=pixels.View();
                using var source=image.PeekPixels();
                if(source==null||!source.ReadPixels(view.Info,view.GetPixels(),view.RowBytes,0,0))throw new IOException("decode");
                return pixels;
            }catch{pixels.Dispose();throw;}
        }
        public static unsafe RenderPixels Incoming(BinaryReader input,bool preview,int w=0,int h=0){
            int size=input.ReadInt32();
            if(size<48||size>48*1024*1024)throw new InvalidDataException("size");
            // A large transport buffer must not linger on the LOH throughout
            // the selection or while encoding the final image.
            byte* bytes=(byte*)NativeMemory.Alloc((nuint)size);
            try{
                var buffer=new Span<byte>(bytes,size);
                input.BaseStream.ReadExactly(buffer);
                return Decode(bytes,buffer,preview,w,h);
            }finally{NativeMemory.Free(bytes);}
        }
        static unsafe RenderPixels Decode(byte* bytes,Span<byte> data,bool preview,int w,int h){
            int size=data.Length;
            ReadOnlySpan<byte> head=preview?"\"preview "u8:"\"render "u8;
            if(!data.StartsWith(head)||data[size-1]!='"')throw new InvalidDataException("protocol");
            var raw=data.Slice(head.Length,size-head.Length-1);
            if(Base64.DecodeFromUtf8InPlace(raw,out int length)!=OperationStatus.Done||length<33||
                BinaryPrimitives.ReadUInt64BigEndian(raw)!=0x89504e470d0a1a0aUL||
                BinaryPrimitives.ReadUInt32BigEndian(raw.Slice(12))!=0x49484452U)throw new InvalidDataException("png");
            int width=BinaryPrimitives.ReadInt32BigEndian(raw.Slice(16)),height=BinaryPrimitives.ReadInt32BigEndian(raw.Slice(20));
            SizeLimit(width,height);
            if(!preview&&(width!=w||height!=h))throw new InvalidDataException("dimensions");
            using var stream=new UnmanagedMemoryStream(bytes+head.Length,length);
            using var codec=SKCodec.Create(stream);
            if(codec==null||codec.Info.Width!=width||codec.Info.Height!=height||codec.EncodedFormat!=SKEncodedImageFormat.Png)
                throw new InvalidDataException("png");
            var pixels=new RenderPixels(width,height);
            try{
                var info=new SKImageInfo(width,height,SKColorType.Bgra8888,SKAlphaType.Premul);
                if(codec.GetPixels(info,pixels.address)!=SKCodecResult.Success)throw new InvalidDataException("decode");
                return pixels;
            }catch{pixels.Dispose();throw;}
        }
    }
    static void ToBrowser(BinaryWriter output,string json){
        if(output==null)return;
        byte[] buf=Encoding.UTF8.GetBytes(json);
        output.Write(buf.Length);output.Write(buf);output.Flush();
    }
    static int[] GetCrop(BinaryReader pipe,bool browser){
        int[] Read(){
            int[] values=new int[7];
            for(int i=0;i<values.Length;i++)values[i]=pipe.ReadInt32();
            return values;
        }
        if(!browser)return Read();
        // No per-frame loop or polling in the tray. A closed port must also
        // dismiss the native surface if the tab disappears during selection.
        var read=System.Threading.Tasks.Task.Run(Read);
        long limit=Environment.TickCount64+305000;
        while(!read.Wait(500)){
            if(!PeekNamedPipe(GetStdHandle(-10),IntPtr.Zero,0,IntPtr.Zero,out _,IntPtr.Zero)||
               Environment.TickCount64>=limit)throw new OperationCanceledException();
        }
        return read.GetAwaiter().GetResult();
    }
    static int SourceMain(string[] args){
        string command=args[0];
        bool ru=Pref("Language","ru")=="ru";
#if PREVIEW_SHIPPING
        bool browser=command!="--pdf";
#else
        if(command=="--browser-setup"){
            try{return BrowserSetup.Run(ru);}catch(Exception ex){Fail(ex);return 1;}
        }
        bool browser=command!="--pdf"&&command!="--pdf-test";
        testing=command.StartsWith("--web-test",StringComparison.Ordinal)||command=="--pdf-test";
        if(testing)root=Path.GetFullPath("engine-test");
#endif
        BinaryWriter toWeb=null;
        string stage="preview";
        try{
            if(browser){
                SetHandleInformation(GetStdHandle(-10),1,0);SetHandleInformation(GetStdHandle(-11),1,0);
                toWeb=new BinaryWriter(Console.OpenStandardOutput());
            }
            using var fromWeb=browser?new BinaryReader(Console.OpenStandardInput()):null;
            using PdfSource pdf=browser?null:testing?PdfSource.Open(args[1],1):PdfSource.Pick(ru);
            if(!browser&&pdf==null)return 0;
            RenderPixels ReadPreview(){
                if(browser)return RenderPixels.Incoming(fromWeb,true);
                var bounds=testing?new System.Drawing.Rectangle(0,0,840,660):
                    System.Windows.Forms.Screen.FromPoint(System.Windows.Forms.Cursor.Position).Bounds;
                using var page=pdf.Preview(Math.Min(bounds.Width,4096),Math.Min(bounds.Height,4096));
                return RenderPixels.FromBitmap(page);
            }
            string editorPath=Path.GetFullPath(Path.Combine(AppContext.BaseDirectory,"..","ShareY.exe"));
            string mode=
#if !PREVIEW_SHIPPING
                 testing?command=="--web-test-mark"?"--render-mark":command=="--web-test-cancel"?"--render-cancel":"--render-fixture":
#endif
                 browser?"--render-tab":"--render-page";
            using var editor=new Process{StartInfo=new ProcessStartInfo(editorPath,mode){
                UseShellExecute=false,CreateNoWindow=true,RedirectStandardInput=true,RedirectStandardOutput=true,
                StandardInputEncoding=new UTF8Encoding(false)
            }};
            int pw,ph;
            using(var initial=ReadPreview()){
                pw=initial.W;ph=initial.H;
                if(!editor.Start())throw new IOException("start");
                if(!testing)AllowSetForegroundWindow((uint)editor.Id);
                using var writer=new BinaryWriter(editor.StandardInput.BaseStream,Encoding.UTF8,true);
                initial.Send(editor,writer);
            }
            try{
                stage="selection";
                using var output=new BinaryReader(editor.StandardOutput.BaseStream);
                using var input=new BinaryWriter(editor.StandardInput.BaseStream,Encoding.UTF8,true);
                var request=GetCrop(output,browser&&!testing);
                if(request[0]==0){ToBrowser(toWeb,"{\"type\":\"cancel\"}");return 0;}
                int x=request[1],y=request[2],w=request[3],h=request[4],percent=request[5];
                if(request[0]!=1||x<0||y<0||w<=0||h<=0||w>pw||h>ph||x>pw-w||y>ph-h||
                   percent<100||percent>800||(uint)request[6]>1)throw new InvalidDataException("selection");
                int width=(w*percent+50)/100,height=(h*percent+50)/100;
                SizeLimit(width,height);
                stage="render";
                RenderPixels ReadResult(){
                    if(browser){
                        ToBrowser(toWeb,FormattableString.Invariant($"{{\"type\":\"render\",\"x\":{x},\"y\":{y},\"w\":{w},\"h\":{h},\"percent\":{percent},\"width\":{width},\"height\":{height}}}"));
                        return RenderPixels.Incoming(fromWeb,false,width,height);
                    }
                    using var part=pdf.Render(x,y,w,h,width,height);
                    if(part.Width!=width||part.Height!=height)throw new InvalidDataException("dimensions");
                    return RenderPixels.FromBitmap(part);
                }
                using var pixels=ReadResult();
                stage="annotations";
                pixels.Send(editor,input);
                if(output.ReadInt32()!=1||!editor.WaitForExit(15000)||editor.ExitCode!=0)throw new IOException("annotations");
                stage="save";
                using var final=pixels.View();
                string source=browser?(command==ChromiumOrigin?"chromium":"firefox"):"pdf";
                // Both sources already return the requested pixel grid.
#if !PREVIEW_SHIPPING
                if(testing){
                    if(pdf!=null){
                        // Include dimensions that the Windows PDF renderer can
                        // skip at fractional desktop scales.
                        foreach(int scale in new[]{1,2}){
                            int cw=Math.Min(w,107),ch=Math.Min(h,61);
                            using var sample=pdf.Render(x,y,cw,ch,cw*scale,ch*scale);
                            if(sample.Width!=cw*scale||sample.Height!=ch*scale)
                                throw new InvalidDataException("PDF test dimensions");
                            Trace($"PDF {scale}x crop {sample.Width}x{sample.Height} OK");
                        }
                    }
                    Directory.CreateDirectory(root);
                    var name=Save(final,root,source,0,2048);
                    using var check=SKBitmap.Decode(name);
                    if(check==null||check.Width!=width||check.Height!=height)throw new IOException("output");
                    Trace($"Source render {pw}x{ph} -> crop {x},{y} {w}x{h} -> {width}x{height} ({percent}%) OK");
                }else
#endif
                {
                    if(!Flag("Copy")&&!Flag("Save"))throw new InvalidOperationException("actions");
                    Finish(final,source,100,request[6]==1);
                    if(Flag("CaptureSound"))PlaySoundW(Path.Combine(AppContext.BaseDirectory,"sounds","CaptureSound.wav"),IntPtr.Zero,0x20002);
                }
                ToBrowser(toWeb,"{\"type\":\"saved\"}");
                return 0;
            }finally{
                try{editor.StandardInput.Close();}catch{}
            }
        }catch(OperationCanceledException){return 0;}
        catch(Exception e){
            if(testing)Trace(stage+" "+e);
            if(browser){try{ToBrowser(toWeb,"{\"type\":\"error\",\"message\":\""+stage+"\"}");}catch{}}
            else if(!testing){
                string text=stage switch{
                    "save"=>ru?"Проверьте папку сохранения и доступ к буферу обмена.":"Check the output folder and clipboard.",
                    "annotations"=>ru?"Поместите эффект и его образец целиком в рамку.":"Keep effects and their sample areas inside the selection.",
                    "selection"=>ru?"Не удалось открыть выделение. Проверьте размер страницы.":"Cannot open the selection. Check the page size.",
                    _=>ru?"Не удалось отрисовать PDF. Проверьте файл и размер области.":"Cannot render this PDF. Check the file and selection size."
                };
                MessageBox(IntPtr.Zero,text,"ShareY",0x30);
            }
            return 1;
        }
    }
}
