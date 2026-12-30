using System;
using System.IO;
using SkiaSharp;

internal static partial class LiteCapture {
    // Captured pixels reach the real file encoder and an in-process clipboard sink.
    // Only the distributed photograph is used, never the screen or system clipboard.
    static void CheckJpegCopy(string settings,Action<bool,string> check){
        if(!testing)throw new InvalidOperationException();
        using var photo=SKBitmap.Decode(Path.Combine(AppContext.BaseDirectory,"Sunrise.jpg"));
        using var source=new SKBitmap();
        const int w=480,h=224;
        int x=(photo.Width-w)/2,y=(photo.Height-h)/3;
        check(x>=0&&y>=0&&photo.ExtractSubset(source,new SKRectI(x,y,x+w,y+h)),"sample crop");
        long Difference(SKBitmap bitmap){
            check(bitmap.Width==w&&bitmap.Height==h,"output dimensions");
            long error=0;
            for(int j=0;j<h;j++)for(int i=0;i<w;i++){
                var p=source.GetPixel(i,j);var b=bitmap.GetPixel(i,j);
                error+=Math.Abs(p.Red-b.Red)+Math.Abs(p.Green-b.Green)+Math.Abs(p.Blue-b.Blue)+Math.Abs(p.Alpha-b.Alpha);
            }
            return error;
        }
        long Shot(int format,int quality,int threshold,bool jpeg){
            string dest=Path.Combine(root,$"sample-{format}-{quality}-{threshold}");
            Directory.CreateDirectory(dest);
            File.WriteAllText(settings,$"[Lite]\r\nFileDir=5\r\nFolder={dest}\r\nFormat={format}\r\nQuality={quality}\r\nThreshold={threshold}\r\n",System.Text.Encoding.Unicode);
            byte[] payload=null;
            FinishReady(source,"Sample",true,true,Number("Format",2,0,2),(frame,png,timed)=>{
                check(payload==null&&timed,"one clipboard handoff");
                payload=png.ToArray();
            });
            check(payload!=null&&payload.Length>8&&payload[0]==137&&payload[1]==80,"clipboard PNG");
            using var clip=SKBitmap.Decode(payload);
            check(Difference(clip)==0,"clipboard must be lossless");
            var files=Directory.GetFiles(dest);
            check(files.Length==1&&Path.GetExtension(files[0])==(jpeg?".jpg":".png"),"file type");
            using var file=SKBitmap.Decode(files[0]);
            long error=Difference(file);
            check(jpeg?error>0:error==0,"file pixels");
            int bytes=checked((int)new FileInfo(files[0]).Length);
            Trace($"Format={format} Q={quality} threshold={threshold} file={Path.GetExtension(files[0])} {bytes} bytes absError={error} clipboard=PNG {payload.Length} bytes absError=0 ({w}x{h})");
            if(format==1&&quality==1)File.WriteAllBytes(Path.Combine(root,"clipboard-sample.png"),payload);
            return error;
        }
        long low=Shot(1,1,2048,true),high=Shot(1,95,2048,true);
        check(low>high,"very low JPEG quality changes more pixels");
        check(Shot(2,1,1,true)==low,"Auto JPEG follows selected quality");
        Shot(2,1,2048,false);
        Trace("JPEG Q1 vs Q95, both Auto branches, lossless clipboard OK");
    }
}
