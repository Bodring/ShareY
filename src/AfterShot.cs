using System;
using System.IO;
using System.Runtime.InteropServices;
using SkiaSharp;

internal static partial class LiteCapture {
    const int ShotCopied=Done+4,ShotPreview=Done+5;
    const int AfterOptions=608,AfterRevision=612,AfterSection=616,AfterSize=624,AfterWidth=628,AfterHeight=632;
    const int MaxPreviewBytes=256*1024*1024;
    static int AfterFlags=>shared==IntPtr.Zero?0:ReadInt(AfterOptions);

    static void CopyResult(SKBitmap image,SKData png,bool expires){
        ulong revision=NativeExport.Copy(trayWindow,image,png);
        bool ok=revision!=0;
        if(expires&&ok){
            Marshal.WriteInt32(shared,AfterRevision,unchecked((int)revision));
            if(Notify(ShotCopied)!=1)throw new IOException(CaptureText("Снимок скопирован, но таймер очистки недоступен.",
                "Copied, but the clear timer is unavailable.","Kopiert, aber Timer nicht verfügbar.",
                "Copiado, pero el temporizador no está disponible.","Copié, mais minuteur indisponible.","已复制，无法启动清除计时器。"));
        }
        if(!ok)throw new IOException("Буфер обмена занят. Не удалось скопировать снимок.");
    }

    // The tray duplicates this handle while the synchronous notification is
    // in flight. The worker keeps neither the mapping nor a reference to the capture.
    static unsafe void PublishPreview(SKBitmap image,SKData png,FileStream streamed=null){
        long length=streamed?.Length??png?.Size??0;
        if(length<33||length>MaxPreviewBytes)throw new IOException(NativeExport.SizeLimit);
        float ratio=Math.Min(1f,Math.Min(960f/image.Width,560f/image.Height));
        int w=Math.Max(1,(int)Math.Round(image.Width*ratio)),h=Math.Max(1,(int)Math.Round(image.Height*ratio));
        int pixels=w*h*4;
        uint size=checked((uint)(pixels+length));
        IntPtr mapping=CreateFileMappingW(new IntPtr(-1),IntPtr.Zero,4,0,size,null);
        if(mapping==IntPtr.Zero)throw new IOException(NativeExport.SizeLimit);
        IntPtr view=IntPtr.Zero;
        try{
            view=MapViewOfFile(mapping,2,0,0,(UIntPtr)size);
            if(view==IntPtr.Zero)throw new IOException(NativeExport.SizeLimit);
            NativeExport.Thumbnail(image,view,w,h);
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
