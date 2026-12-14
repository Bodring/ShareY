using System;
using System.IO;
using System.Runtime.InteropServices;
using SkiaSharp;
using ShareX.HelpersLib;

internal static partial class LiteCapture {
    const int ShotCopied=Done+4,ShotPreview=Done+5;
    const int AfterOptions=608,AfterRevision=612,AfterSection=616,AfterSize=624,AfterWidth=628,AfterHeight=632;
    const int MaxPreviewBytes=256*1024*1024;
    static int AfterFlags=>shared==IntPtr.Zero?0:ReadInt(AfterOptions);
    [DllImport("MarkPaint.dll",ExactSpelling=true)]
    static extern ulong markCopyShot(IntPtr owner,IntPtr png,uint size,IntPtr pixels,int width,int height,int stride);

    static void CopyResult(SKBitmap image,SKData png,bool expires){
        bool ok;
        if(expires){
            // This native writer returns the sequence from inside OpenClipboard.
            // Reading the sequence after a separate library call can race another copy.
            using var converted=image.ColorType==SKColorType.Bgra8888?null:image.Copy(SKColorType.Bgra8888);
            var b=converted??image;
            ulong revision=markCopyShot(trayWindow,png.Data,checked((uint)png.Size),b.GetPixels(),b.Width,b.Height,b.RowBytes);
            ok=revision!=0;
            if(ok){
                Marshal.WriteInt32(shared,AfterRevision,unchecked((int)revision));
                if(Notify(ShotCopied)!=1)throw new IOException(CaptureText("Снимок скопирован, но таймер очистки недоступен.",
                    "Copied, but the clear timer is unavailable.","Kopiert, aber Timer nicht verfügbar.",
                    "Copiado, pero el temporizador no está disponible.","Copié, mais minuteur indisponible.","已复制，无法启动清除计时器。"));
            }
        }else ok=ClipboardHelpers.CopyImage(image);
        if(!ok)throw new IOException("Буфер обмена занят. Не удалось скопировать снимок.");
    }

    // The tray duplicates this handle while the synchronous notification is
    // in flight. The worker keeps neither the mapping nor a reference to the capture.
    static unsafe void PublishPreview(SKBitmap image,SKData png,FileStream streamed=null){
        long length=streamed?.Length??png?.Size??0;
        if(length<33||length>MaxPreviewBytes)throw new IOException(OutputScale.SizeLimit);
        float ratio=Math.Min(1f,Math.Min(960f/image.Width,560f/image.Height));
        int w=Math.Max(1,(int)Math.Round(image.Width*ratio)),h=Math.Max(1,(int)Math.Round(image.Height*ratio));
        int pixels=w*h*4;
        uint size=checked((uint)(pixels+length));
        IntPtr mapping=CreateFileMappingW(new IntPtr(-1),IntPtr.Zero,4,0,size,null);
        if(mapping==IntPtr.Zero)throw new IOException(OutputScale.SizeLimit);
        IntPtr view=IntPtr.Zero;
        try{
            view=MapViewOfFile(mapping,2,0,0,(UIntPtr)size);
            if(view==IntPtr.Zero)throw new IOException(OutputScale.SizeLimit);
            // Scale from the crop's true stride without cloning the full bitmap.
            using(var source=image.PeekPixels())
            using(var small=new SKPixmap(new SKImageInfo(w,h,SKColorType.Bgra8888,SKAlphaType.Premul),view,w*4)){
                if(source==null||!source.ScalePixels(small,new SKSamplingOptions(SKFilterMode.Linear)))
                    throw new IOException(OutputScale.SizeLimit);
                // GDI needs opaque thumbnail pixels. Keep alpha in the full PNG.
                if(image.AlphaType!=SKAlphaType.Opaque){
                    byte* row=(byte*)view;
                    for(int j=0;j<pixels;j+=4){
                        int white=255-row[j+3];
                        for(int k=0;k<3;k++)row[j+k]=(byte)Math.Min(255,row[j+k]+white);
                        row[j+3]=255;
                    }
                }
            }
            if(streamed!=null)streamed.ReadExactly(new Span<byte>((byte*)view+pixels,(int)length));
            else CopyPixels(IntPtr.Add(view,pixels),png.Data,(UIntPtr)length);
            Marshal.WriteIntPtr(shared,AfterSection,mapping);
            Marshal.WriteInt32(shared,AfterSize,(int)length);
            Marshal.WriteInt32(shared,AfterWidth,w);
            Marshal.WriteInt32(shared,AfterHeight,h);
            if(Notify(ShotPreview)!=1)throw new IOException(CaptureText("Не удалось создать миниатюру.",
                "Could not create preview.","Vorschau fehlgeschlagen.","Error de miniatura.","Échec de la miniature.","无法创建预览。"));
        }finally{
            Marshal.WriteIntPtr(shared,AfterSection,IntPtr.Zero);
            if(view!=IntPtr.Zero)UnmapViewOfFile(view);
            CloseHandle(mapping);
        }
    }
}
