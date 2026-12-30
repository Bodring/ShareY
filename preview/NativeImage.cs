using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
using Microsoft.Win32.SafeHandles;

namespace ShareYPreview {
 // Image files use the inbox codecs on the already opened handle. Decoded
 // thumbnails stay in display orientation. Original files are never modified.
 internal static class NativeImage {
    [DllImport("ShareY.Core.dll",ExactSpelling=true)]
    private static extern bool PV_DecodeRegion(SafeFileHandle file,int format,int sourceWidth,int sourceHeight,
        int x,int y,int cropWidth,int cropHeight,int width,int height,int stride,int capacity,IntPtr pixels);
    [DllImport("ShareY.Core.dll",ExactSpelling=true)]
    private static extern bool PV_DecodePng([In] byte[] memory,int length,int sourceWidth,int sourceHeight,
        int x,int y,int cropWidth,int cropHeight,int width,int height,int stride,int capacity,IntPtr pixels);
    internal const long MaximumPixels=100000000;
    internal const long MaximumFile=256L*1024*1024;
    // WIC consumes the validated file handle (never reopens the path).
    // Permit renames during a thumbnail decode, while denying writes.
    // FFmpeg and external workers still need their exclusive path lease.
    internal static FileStream OpenImage(MediaFile file)=>file.Open(FileShare.Read|FileShare.Delete);
    internal static Bitmap Read(MediaFile file,int width,int height,CancellationToken stop=default)=>
        ReadRaw(file,new Rectangle(0,0,file.Width,file.Height),width,height,stop);
    // Display-space crop -> raw source rectangle. Mirrored EXIF frames must
    // select the opposite edge before rotating the small decoded bitmap.
    internal static Rectangle SourceRegion(MediaFile file,Rectangle r){
        int w=file.Width,h=file.Height;
        switch(file.Orientation){
            case 2:return new Rectangle(w-r.Right,r.Y,r.Width,r.Height);
            case 3:return new Rectangle(w-r.Right,h-r.Bottom,r.Width,r.Height);
            case 4:return new Rectangle(r.X,h-r.Bottom,r.Width,r.Height);
            case 5:return new Rectangle(r.Y,r.X,r.Height,r.Width);
            case 6:return new Rectangle(r.Y,h-r.Right,r.Height,r.Width);
            case 7:return new Rectangle(w-r.Bottom,h-r.Right,r.Height,r.Width);
            case 8:return new Rectangle(w-r.Bottom,r.X,r.Height,r.Width);
            default:return r;
        }
    }
    internal static Bitmap Region(MediaFile file,Rectangle region,int width,int height,CancellationToken stop){
        if(file.Type!=null||!new Rectangle(0,0,file.DisplayWidth,file.DisplayHeight).Contains(region))throw new InvalidDataException();
        var raw=SourceRegion(file,region);
        return file.Orientation>=5?ReadRaw(file,raw,height,width,stop):ReadRaw(file,raw,width,height,stop);
    }
    private static Bitmap ReadRaw(MediaFile file,Rectangle crop,int width,int height,CancellationToken stop){
        if(file.Width<1||file.Height<1||width<1||height<1||width>crop.Width||height>crop.Height||
           file.Width*(long)file.Height>MaximumPixels)throw new InvalidDataException();
        stop.ThrowIfCancellationRequested();
        if(file.Type=="mp4")return Video(file,width,height,stop);
        if(file.Length>MaximumFile)throw new InvalidDataException();
        var clip=file as ClipboardImage;
        using(var png=clip?.Borrow())
        using(var input=clip==null?OpenImage(file):null){
            int kind=file.Type=="gif"?3:file.Mime=="image/png"?2:1;
            var image=new Bitmap(width,height,PixelFormat.Format32bppPArgb);
            try{
                var data=image.LockBits(new Rectangle(0,0,width,height),ImageLockMode.WriteOnly,image.PixelFormat);
                try{
                    if(data.Stride<width*4)throw new InvalidDataException();
                    int capacity=checked(data.Stride*height);
                    bool ok=clip==null?PV_DecodeRegion(input.SafeFileHandle,kind,file.Width,file.Height,
                        crop.X,crop.Y,crop.Width,crop.Height,width,height,data.Stride,capacity,data.Scan0):
                        PV_DecodePng(png.Bytes,png.Bytes.Length,file.Width,file.Height,crop.X,crop.Y,crop.Width,crop.Height,
                            width,height,data.Stride,capacity,data.Scan0);
                    if(!ok)throw new InvalidDataException();
                }finally{image.UnlockBits(data);}
                stop.ThrowIfCancellationRequested();
                switch(file.Orientation){
                    case 2:image.RotateFlip(RotateFlipType.RotateNoneFlipX);break;
                    case 3:image.RotateFlip(RotateFlipType.Rotate180FlipNone);break;
                    case 4:image.RotateFlip(RotateFlipType.RotateNoneFlipY);break;
                    case 5:image.RotateFlip(RotateFlipType.Rotate90FlipX);break;
                    case 6:image.RotateFlip(RotateFlipType.Rotate90FlipNone);break;
                    case 7:image.RotateFlip(RotateFlipType.Rotate270FlipX);break;
                    case 8:image.RotateFlip(RotateFlipType.Rotate270FlipNone);break;
                }
                return image;
            }catch{image.Dispose();throw;}
        }
    }
    private static Bitmap Video(MediaFile file,int width,int height,CancellationToken stop){
        // Keep a read lease on the file while the decoder opens its name.
        if(width>1024||height>1024)throw new InvalidDataException();
        var start=new ProcessStartInfo(Path.Combine(Program.Home,"engine","ffmpeg.exe"),
            "-hide_banner -loglevel error -nostdin -protocol_whitelist file,pipe -threads 1 -filter_threads 1 -f mov -i \""+
            file.Path+"\" -an -sn -frames:v 1 -vf scale="+width+":"+height+
            " -threads 1 -pix_fmt bgra -f rawvideo pipe:1"){
            CreateNoWindow=true,WindowStyle=ProcessWindowStyle.Hidden,UseShellExecute=false,RedirectStandardOutput=true
        };
        using(var lease=file.Open(FileShare.Read))
        using(var job=Process.Start(start))
        using(var limit=CancellationTokenSource.CreateLinkedTokenSource(stop)){
            limit.CancelAfter(8000);
            using(limit.Token.Register(()=>{
                try{if(!job.HasExited)job.Kill();}catch(InvalidOperationException){}catch(System.ComponentModel.Win32Exception){}
            })){
                Bitmap image=null;
                try{
                    // FFmpeg emits straight BGRA, unlike WIC's premultiplied output.
                    image=new Bitmap(width,height,PixelFormat.Format32bppArgb);
                    var data=image.LockBits(new Rectangle(0,0,width,height),ImageLockMode.WriteOnly,image.PixelFormat);
                    try{
                        using var stream=job.StandardOutput.BaseStream;
                        var row=new byte[width*4];
                        for(int y=0;y<height;y++){
                            int loaded=0;
                            while(loaded<row.Length){
                                int n=stream.Read(row,loaded,row.Length-loaded);
                                if(n==0){limit.Token.ThrowIfCancellationRequested();throw new EndOfStreamException();}
                                loaded+=n;
                            }
                            Marshal.Copy(row,0,IntPtr.Add(data.Scan0,y*data.Stride),row.Length);
                        }
                    }finally{image.UnlockBits(data);}
                    job.WaitForExit();
                    limit.Token.ThrowIfCancellationRequested();
                    if(job.ExitCode!=0)throw new InvalidDataException();
                    return image;
                }catch{
                    try{if(!job.HasExited)job.Kill();}catch(Exception){}
                    image?.Dispose();throw;
                }
            }
        }
    }
 }
}
