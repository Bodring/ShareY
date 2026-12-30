using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using SkiaSharp;

// Lifetime adapter between the existing capture provider and ImageExport.
// Native calls are synchronous and borrow only the final, redacted selection.
internal static class NativeExport {
    internal const string BufferLimit = "Для этого масштаба нужно больше 128 МиБ. Уменьшите масштаб или выберите PNG и отключите копирование.";
    internal const string SizeLimit = "Снимок слишком большой. Уменьшите область или масштаб.";
    const string Library="ImageExport.dll";
    [StructLayout(LayoutKind.Sequential)]
    struct Pixels {
        internal IntPtr Data;
        internal long Bytes;
        internal int Width,Height,Stride,Opaque;
        internal Pixels(SKBitmap bitmap){
            Data=bitmap.GetPixels(out var bytes);
            Bytes=bytes.ToInt64();
            Width=bitmap.Width;Height=bitmap.Height;Stride=bitmap.RowBytes;
            Opaque=bitmap.AlphaType==SKAlphaType.Opaque?1:0;
        }
    }
    [StructLayout(LayoutKind.Sequential)]
    internal struct Settings {
        internal int Format,Quality,Compression,Threshold,Percent,Filter;
        internal Settings(int format,int quality,int compression,int threshold,int percent=100,int filter=0){
            Format=format;Quality=quality;Compression=compression;Threshold=threshold;Percent=percent;Filter=filter;
        }
    }
    [StructLayout(LayoutKind.Sequential)]
    struct Size { public int Width,Height; }
    [DllImport(Library,ExactSpelling=true)]
    static extern int imageSize(int w,int h,int percent,int stream,out Size size);
    [DllImport(Library,ExactSpelling=true)]
    static extern int imageResize(in Pixels source,in Pixels dest,int percent,int filter);
    [DllImport(Library,ExactSpelling=true)]
    static extern int imageThumbnail(in Pixels source,in Pixels dest);
    [DllImport(Library,ExactSpelling=true,CharSet=CharSet.Unicode)]
    static extern int imagePublish(in Pixels source,in Settings settings,string dir,string stem,[Out] StringBuilder path,int capacity,IntPtr cached,int bytes);
    [DllImport(Library,ExactSpelling=true)]
    static extern ulong imageClipboard(IntPtr owner,IntPtr png,uint size,in Pixels source);
    [DllImport(Library,ExactSpelling=true)]
    static extern int imagePngBuffer(in Pixels source,in Settings settings,out PngBuffer data,out int bytes,int quick);
    sealed class PngBuffer : SafeHandle {
        [DllImport("kernel32.dll")] static extern bool VirtualFree(IntPtr address,nuint size,uint type);
        public PngBuffer():base(IntPtr.Zero,true){}
        public override bool IsInvalid=>handle==IntPtr.Zero;
        protected override bool ReleaseHandle()=>VirtualFree(handle,0,0x8000);
    }
    [DllImport(Library,ExactSpelling=true)]
    static extern int imageBuffer(in Pixels source,in Settings settings,out IntPtr data,out int bytes);
    static void Check(int status){
        if(status==0)return;
        if(status==2||status==3)throw new InvalidOperationException(status==3?BufferLimit:SizeLimit);
        throw new IOException(status==1?"Не удалось получить пиксели.":"Не удалось записать изображение.");
    }
    internal static (int Width,int Height) Validate(int width,int height,int percent,bool streaming){
        Check(imageSize(width,height,percent,streaming?1:0,out var size));
        return (size.Width,size.Height);
    }
    // Captures are normally already BGRA in sRGB. Convert an unusual camera
    // layout once, before giving native code a pointer and its readable extent.
    internal static SKBitmap Normalize(SKBitmap source){
        if(source.ColorType==SKColorType.Bgra8888&&
           (source.AlphaType==SKAlphaType.Opaque||source.AlphaType==SKAlphaType.Premul)&&
           (source.ColorSpace==null||source.ColorSpace.IsSrgb))return null;
        using var space=SKColorSpace.CreateSrgb();
        var alpha=source.AlphaType==SKAlphaType.Opaque?SKAlphaType.Opaque:SKAlphaType.Premul;
        var converted=new SKBitmap(new SKImageInfo(source.Width,source.Height,SKColorType.Bgra8888,alpha,space));
        try{
            using var pixels=source.PeekPixels();
            if(pixels==null||!pixels.ReadPixels(converted.Info,converted.GetPixels(),converted.RowBytes,0,0))
                throw new IOException("Не удалось получить пиксели.");
            return converted;
        }catch{converted.Dispose();throw;}
    }
    internal static SKBitmap Resize(SKBitmap image,int percent,int filter){
        if(percent==100)return null;
        var (w,h)=Validate(image.Width,image.Height,percent,false);
        using var converted=Normalize(image);
        var source=converted??image;
        using var space=SKColorSpace.CreateSrgb();
        var result=new SKBitmap(new SKImageInfo(w,h,SKColorType.Bgra8888,source.AlphaType,space));
        try{
            Check(imageResize(new Pixels(source),new Pixels(result),percent,filter));
            result.NotifyPixelsChanged();
            return result;
        }catch{result.Dispose();throw;}
        finally{GC.KeepAlive(source);}
    }
    internal static void Thumbnail(SKBitmap image,IntPtr view,int w,int h){
        using var converted=Normalize(image);
        var source=converted??image;
        var dest=new Pixels{Data=view,Width=w,Height=h,Stride=w*4,Bytes=4L*w*h,Opaque=1};
        int status=imageThumbnail(new Pixels(source),dest);
        GC.KeepAlive(source);Check(status);
    }
    internal static ulong Copy(IntPtr owner,SKBitmap image,SKData png){
        using var converted=Normalize(image);
        var source=converted??image;
        ulong revision=imageClipboard(owner,png.Data,checked((uint)png.Size),new Pixels(source));
        GC.KeepAlive(png);GC.KeepAlive(source);
        return revision;
    }
    internal static string Publish(SKBitmap image,Settings settings,string dir,string stem,SKData cached){
        using var converted=Normalize(image);
        var source=converted??image;
        // ImageExport::publish appends at most a separator, " (9999)",
        // a four-character extension and the terminating NUL. Lengths
        // use UTF-16 code units on both sides of the Windows ABI.
        int capacity=(int)Math.Min(32768L,(long)dir.Length+stem.Length+13);
        var path=new StringBuilder(capacity);
        int status=imagePublish(new Pixels(source),settings,dir,stem,path,path.Capacity,
            cached?.Data??IntPtr.Zero,checked((int)(cached?.Size??0)));
        GC.KeepAlive(cached);
        GC.KeepAlive(source);Check(status);
        return path.ToString();
    }
    internal static SKData Encode(SKBitmap image,Settings settings,bool simple=false){
        using var converted=Normalize(image);
        var source=converted??image;
        if(settings.Format==0){
            int code=imagePngBuffer(new Pixels(source),settings,out var pages,out var bytes,simple?1:0);
            GC.KeepAlive(source);
            try{
                Check(code);
                return SKData.Create(pages.DangerousGetHandle(),bytes,static(_,owner)=>((PngBuffer)owner).Dispose(),pages)
                    ??throw new IOException(SizeLimit);
            }catch{pages?.Dispose();throw;}
        }
        int status=imageBuffer(new Pixels(source),settings,out var data,out var count);
        GC.KeepAlive(source);Check(status);
        try{
            return SKData.Create(data,count,static(ptr,_)=>Marshal.FreeCoTaskMem(ptr))??throw new IOException(SizeLimit);
        }catch{Marshal.FreeCoTaskMem(data);throw;}
    }
    internal static SKData Png(SKBitmap image)=>Encode(image,new Settings(0,100,1,2048));
}
