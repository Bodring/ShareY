using System;
using System.IO;
using System.IO.Pipes;
using System.Text;
using System.Threading.Tasks;
using Windows.Graphics.Imaging;
using SkiaSharp;

// Private anonymous pipes. A reply is one byte (miss, success, error).
// Neither the search string nor the file names are command-line arguments.
internal static class GalleryJob {
    static async Task ConvertCopy(string path,string folder,int limit,bool jpeg){
        if(limit is not (720 or 1080 or 1920 or 2560 or 3840))throw new InvalidDataException();
        using var source=File.Open(path,FileMode.Open,FileAccess.Read,FileShare.Read);
        using var input=source.AsRandomAccessStream();
        var decoder=await BitmapDecoder.CreateAsync(input);
        double w=decoder.PixelWidth,h=decoder.PixelHeight;
        if(w<1||h<1||w*h>128000000)throw new InvalidDataException();
        double scale=Math.Min(1,limit/Math.Max(w,h));
        uint width=(uint)Math.Max(1,Math.Round(w*scale)),height=(uint)Math.Max(1,Math.Round(h*scale));
        var size=new BitmapTransform{ScaledWidth=width,ScaledHeight=height,InterpolationMode=BitmapInterpolationMode.Fant};
        var data=await decoder.GetPixelDataAsync(BitmapPixelFormat.Bgra8,BitmapAlphaMode.Premultiplied,size,
            ExifOrientationMode.RespectExifOrientation,ColorManagementMode.ColorManageToSRgb);
        if(decoder.OrientedPixelWidth!=decoder.PixelWidth)(width,height)=(height,width);
        var bytes=data.DetachPixelData();
        using var pixels=new SKBitmap((int)width,(int)height,SKColorType.Bgra8888,SKAlphaType.Premul);
        if(bytes.Length!=pixels.ByteCount)throw new InvalidDataException();
        System.Runtime.InteropServices.Marshal.Copy(bytes,0,pixels.GetPixels(),bytes.Length);
        if(jpeg){
            using var canvas=new SKCanvas(pixels);
            canvas.DrawColor(SKColors.White,SKBlendMode.DstOver);
        }
        using var image=SKImage.FromBitmap(pixels);
        using var encoded=image.Encode(jpeg?SKEncodedImageFormat.Jpeg:SKEncodedImageFormat.Png,92)??throw new IOException();
        string temp=Path.Combine(folder,$".{Guid.NewGuid():N}.tmp");
        string stem=Path.GetFileNameWithoutExtension(path)+"-"+limit;
        string ext=jpeg?".jpg":".png";
        bool created=false;
        try{
            using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                created=true;
                encoded.SaveTo(output);
            }
            for(int n=1;n<=10000;n++){
                string target=Path.Combine(folder,stem+(n==1?"":$" ({n})")+ext);
                try{File.Move(temp,target);created=false;return;}
                catch(IOException)when(File.Exists(target)){}
            }
            throw new IOException();
        }finally{if(created)File.Delete(temp);}
    }
    static string Field(byte[] packet,int start)=>Encoding.Unicode.GetString(packet,start,520).TrimEnd('\0');
    public static int Run(string[] args){
        try{
            using var input=new AnonymousPipeClientStream(PipeDirection.In,args[1]);
            using var output=new AnonymousPipeClientStream(PipeDirection.Out,args[2]);
            byte[] packet=new byte[1044]; // AlRequest in GalleryJobs.h
            while(input.Read(packet,0,1)>0){
                input.ReadExactly(packet,1,packet.Length-1);
                int size=BitConverter.ToInt32(packet);
                string path=Field(packet,4),value=Field(packet,524);
                byte result=1;
                try{
                    if(size==0){
                        string text=LocalOcr.ReadLatest(path,args[3],allowEmpty:true);
                        if(!text.Contains(value,StringComparison.OrdinalIgnoreCase))result=0;
                    }else Task.Run(()=>ConvertCopy(path,value,Math.Abs(size),size<0)).GetAwaiter().GetResult();
                }catch(Exception){result=2;}
                output.WriteByte(result);
                output.Flush();
            }
            return 0;
        }catch(Exception){return 1;}
    }
}
