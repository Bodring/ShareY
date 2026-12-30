using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Drawing.Drawing2D;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;

namespace ShareYPreview {
 internal sealed class ViewerFrame : IDisposable {
    internal Bitmap A,B,Delta;
    internal Rectangle Region;
    internal int Changed,Threshold=-1;
    internal MediaFile File,Pair;
    internal const int MaxSingle=4500000,MaxPair=2150000;
    internal int Pixels=>A==null?0:A.Width*A.Height;
    [DllImport("ShareY.Core.dll",ExactSpelling=true)]
    private static extern int PV_Difference(IntPtr a,IntPtr b,IntPtr result,int width,int height,int stride,int threshold);
    internal static Size RasterSize(Rectangle crop,double scale,bool compare){
        double cap=Math.Sqrt((compare?MaxPair:MaxSingle)/((double)crop.Width*crop.Height));
        double ratio=Math.Min(1,Math.Min(scale,cap));
        return new Size(Math.Max(1,(int)(crop.Width*ratio)),Math.Max(1,(int)(crop.Height*ratio)));
    }
    private static Bitmap Section(MediaFile file,Size field,Rectangle crop,Size raster,CancellationToken stop){
        var bounds=new Rectangle((field.Width-file.DisplayWidth)/2,(field.Height-file.DisplayHeight)/2,file.DisplayWidth,file.DisplayHeight);
        var area=Rectangle.Intersect(crop,bounds);
        if(area==crop){
            area.Offset(-bounds.Left,-bounds.Top);
            return NativeImage.Region(file,area,raster.Width,raster.Height,stop);
        }
        var target=new Bitmap(raster.Width,raster.Height,PixelFormat.Format32bppPArgb);
        try{
            if(area.Width>0&&area.Height>0){
                double ax=raster.Width/(double)crop.Width,ay=raster.Height/(double)crop.Height;
                int x=(int)Math.Round(ax*(area.Left-crop.Left)),y=(int)Math.Round(ay*(area.Top-crop.Top));
                int w=Math.Min(area.Width,Math.Max(1,(int)Math.Round(ax*(area.Right-crop.Left))-x));
                int h=Math.Min(area.Height,Math.Max(1,(int)Math.Round(ay*(area.Bottom-crop.Top))-y));
                area.Offset(-bounds.Left,-bounds.Top);
                using(var part=NativeImage.Region(file,area,w,h,stop))
                using(var g=Graphics.FromImage(target)){
                    g.CompositingMode=CompositingMode.SourceCopy;
                    g.DrawImageUnscaled(part,x,y);
                }
            }
            return target;
        }catch{target.Dispose();throw;}
    }
    internal static ViewerFrame Load(MediaFile file,MediaFile pair,Size field,Rectangle crop,Size raster,int threshold,CancellationToken stop){
        var f=new ViewerFrame{Region=crop,File=file,Pair=pair};
        try{
            stop.ThrowIfCancellationRequested();
            f.A=Section(file,field,crop,raster,stop);
            if(pair!=null){
                stop.ThrowIfCancellationRequested();
                f.B=Section(pair,field,crop,raster,stop);
                stop.ThrowIfCancellationRequested();
                if(threshold>=0)f.Difference(threshold);
            }
            stop.ThrowIfCancellationRequested();
            return f;
        }catch{f.Dispose();throw;}
    }
    internal void Difference(int value){
        if(B==null||A.Size!=B.Size||value<0||value>64)throw new InvalidDataException();
        if(Threshold==value&&Delta!=null)return;
        if(Delta==null)Delta=new Bitmap(A.Width,A.Height,PixelFormat.Format32bppPArgb);
        var r=new Rectangle(Point.Empty,A.Size);
        var a=A.LockBits(r,ImageLockMode.ReadOnly,A.PixelFormat);
        try{
            var b=B.LockBits(r,ImageLockMode.ReadOnly,B.PixelFormat);
            try{
                var output=Delta.LockBits(r,ImageLockMode.WriteOnly,Delta.PixelFormat);
                try{
                    if(a.Stride!=b.Stride||a.Stride!=output.Stride)throw new InvalidDataException();
                    int changed=PV_Difference(a.Scan0,b.Scan0,output.Scan0,r.Width,r.Height,a.Stride,value);
                    if(changed<0)throw new InvalidDataException();
                    Changed=changed;Threshold=value;
                }finally{Delta.UnlockBits(output);}
            }finally{B.UnlockBits(b);}
        }finally{A.UnlockBits(a);}
    }
    public void Dispose(){A?.Dispose();B?.Dispose();Delta?.Dispose();A=B=Delta=null;}
 }
}
