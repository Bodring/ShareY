using System;
using System.IO;
using SkiaSharp;
using System.Globalization;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;

internal static partial class LiteCapture {
    // Only allow the known components also shown by FileUI.h. No executable
    // name macros, arbitrary path components or environment expansion.
    static int FileOption(string key,int count) =>
        int.TryParse(Pref(key,"0"),NumberStyles.None,CultureInfo.InvariantCulture,out int value)&&
        value>=0&&value<count?value:0;

    static string ShotName(DateTime now,string process) {
        var parts=new List<string>(4);
        if(FileOption("FileNoApp",2)==0&&!string.IsNullOrWhiteSpace(process)){
            var app=new StringBuilder();
            foreach(char c in process){
                if(app.Length>=80)break;
                if(c>=32&&"<>:\"/\\|?*".IndexOf(c)<0)app.Append(c);
            }
            if(app.Length>0&&char.IsHighSurrogate(app[app.Length-1]))app.Length--;
            string part=app.ToString().Trim(' ','.');
            if(part.Length>0)parts.Add(part);
        }
        var date=new[]{"","yyyy-MM-dd","dd.MM.yyyy","yyyyMMdd"}[FileOption("FileDate",4)];
        var time=new[]{"","HH-mm-ss","HH-mm-ss-fff","HHmmss"}[FileOption("FileTime",4)];
        if(date.Length>0)parts.Add(now.ToString(date,CultureInfo.InvariantCulture));
        if(time.Length>0)parts.Add(now.ToString(time,CultureInfo.InvariantCulture));
        int length=new[]{10,0,4,6,8,12,16}[FileOption("FileRandom",7)];
        if(length>0){
            const string alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
            Span<char> token=stackalloc char[length];
            for(int i=0;i<length;i++)token[i]=alphabet[RandomNumberGenerator.GetInt32(alphabet.Length)];
            parts.Add(new string(token));
        }
        var name=parts.Count==0?"ShareY":string.Join(new[]{"_","-"," ","."}[FileOption("FileJoin",4)],parts);
        string device=name.Split('.')[0].TrimEnd().ToUpperInvariant();
        if(device=="CON"||device=="AUX"||device=="NUL"||device=="PRN"||device=="CONIN$"||device=="CONOUT$"||
            (device.Length==4&&(device.StartsWith("COM",StringComparison.Ordinal)||device.StartsWith("LPT",StringComparison.Ordinal))&&
             "0123456789¹²³".IndexOf(device[3])>=0))name="_"+name;
        return name;
    }
    static string ShotDir(string folder,DateTime now,int kind){
        string pattern=new[]{"yyyy-MM","yyyy-MM-dd","yyyy'/'MM","yyyy'/'MM'/'dd","yyyy",""}[kind];
        string dir=Path.GetFullPath(folder);
        Directory.CreateDirectory(dir);
        if(pattern.Length==0)return dir;
        foreach(string part in now.ToString(pattern,CultureInfo.InvariantCulture).Split('/')){
            dir=Path.Combine(dir,part);
            // The chosen root is user-controlled. Its generated descendants
            // must never redirect a capture through a junction or a symlink.
            if((Directory.CreateDirectory(dir).Attributes&FileAttributes.ReparsePoint)!=0)
                throw new IOException("Выбранная подпапка является ссылкой.");
        }
        return dir;
    }
    // For a custom directory pattern the gallery only uses these six outputs.
    // No directory crawl or full image cache. A gallery failure never invalidates
    // an otherwise successful capture.
    static void RememberOutput(string file){
        if(testing)return;
        try{
            if(!Flag("ShowRecent")||file.Length>=260)return;
            string index=Path.Combine(root,"recent-files.txt");
            var data=new List<string>(6){file};
            if(File.Exists(index)&&new FileInfo(index).Length<=4096)
                foreach(string old in File.ReadAllLines(index,Encoding.Unicode)){
                    if(data.Count>=6)break;
                    if(old.Length>0&&old.Length<260&&!string.Equals(old,file,StringComparison.OrdinalIgnoreCase))data.Add(old);
                }
            Directory.CreateDirectory(root);
            string tmp=index+"."+Guid.NewGuid().ToString("N");
            try{File.WriteAllLines(tmp,data,Encoding.Unicode);File.Move(tmp,index,true);}
            finally{if(File.Exists(tmp))File.Delete(tmp);}
        }catch(IOException){}catch(UnauthorizedAccessException){}
    }
    static string WriteShot(string folder,string process,string extension,Action<Stream> encode){
        var now=DateTime.Now;int kind=FileOption("FileDir",6);
        bool temporary=false;
        string destination=testing?null:Upload.Plan(out temporary);
        var dir=temporary?Upload.Pending:ShotDir(folder,now,kind);
        var name=ShotName(now,process);
        var temp=Path.Combine(dir,".sy-"+Guid.NewGuid().ToString("N")+".tmp");
        bool staged=false;
        try{
            using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None,65536)){
                staged=true;
                encode(output);
                if(output.Length<50)throw new IOException("Не удалось записать изображение.");
            }
            for(int i=1;;i++){
                string leaf=i==1?name:name+" ("+i.ToString(CultureInfo.InvariantCulture)+")";
                string path=Path.Combine(dir,(temporary?Guid.NewGuid().ToString("N"):leaf)+extension);
                try{File.Move(temp,path);}
                catch(IOException ex) when (i<9999&&((ex.HResult&65535)==80||(ex.HResult&65535)==183)){continue;}
                staged=false;
                if(destination!=null)Upload.AfterSave(path,destination,temporary,leaf+extension);
                if(!temporary){
                    RememberOutput(path);
                    ReportSavedShot(path);
                }
                return path;
            }
        }finally{if(staged)try{File.Delete(temp);}catch(IOException){}catch(UnauthorizedAccessException){}}
    }
    static string StreamPng(SKBitmap source,string folder,string process,int percent,int filter,int compression) {
        OutputScale.Validate(source.Width,source.Height,percent,true);
        return WriteShot(folder,process,".png",s=>OutputScale.WritePng(source,s,percent,filter,compression));
    }
    [DllImport("kernel32.dll",EntryPoint="MapViewOfFile")]
    static extern IntPtr SampleMap(IntPtr handle,uint access,uint high,uint low,UIntPtr size);
    [DllImport("kernel32.dll",EntryPoint="UnmapViewOfFile")]
    static extern bool SampleUnmap(IntPtr ptr);
    // Decode only the bundled example. Decode at the nearest useful JPEG
    // scale before fitting a centered crop, so large originals stay cheap.
    static bool SamplePhoto(SKBitmap sample){
        using var codec=SKCodec.Create(Path.Combine(AppContext.BaseDirectory,"Example.jpg"));
        if(codec==null||codec.EncodedFormat!=SKEncodedImageFormat.Jpeg)return false;
        int w=sample.Width,h=sample.Height;
        int sw=codec.Info.Width,sh=codec.Info.Height;
        if(sw<1||sh<1||(long)sw*sh>64000000)return false;
        float scale=Math.Max((float)w/sw,(float)h/sh);
        var size=codec.GetScaledDimensions(Math.Min(1f,scale));
        if(size.Width<1||size.Height<1||(long)size.Width*size.Height>4000000)return false;
        using var photo=new SKBitmap(size.Width,size.Height,SKColorType.Bgra8888,SKAlphaType.Opaque);
        if(codec.GetPixels(photo.Info,photo.GetPixels())!=SKCodecResult.Success)return false;
        using var image=SKImage.FromBitmap(photo);
        using var canvas=new SKCanvas(sample);
        float fit=Math.Max((float)w/size.Width,(float)h/size.Height);
        float x=(size.Width-w/fit)*.5f,y=(size.Height-h/fit)*.5f;
        var crop=new SKRect(x,y,size.Width-x,size.Height-y);
        canvas.DrawImage(image,crop,new SKRect(0,0,w,h),new SKSamplingOptions(SKFilterMode.Linear));
        return true;
    }
    // A one-shot preview. No preferences, clipboard or desktop access.
    // The parent passes only a bounded anonymous section.
    static unsafe int FormatPreview(string[] args){
        if(args.Length!=9||!long.TryParse(args[1],out var handle)||handle<=0)return 2;
        int[] low={0,1,0,1,100,0,0},high={2,100,9,100000,800,3,1},p=new int[7];
        for(int i=0;i<7;i++)if(!int.TryParse(args[2+i],out p[i])||p[i]<low[i]||p[i]>high[i])return 2;
        const int w=336,h=144,bytes=w*h*4;
        var view=SampleMap((IntPtr)handle,2,0,0,(UIntPtr)(16+2*bytes));if(view==IntPtr.Zero)return 3;
        try{
            var info=new SKImageInfo(w,h,SKColorType.Bgra8888,SKAlphaType.Opaque);
            using var sample=new SKBitmap(info);
            if(!SamplePhoto(sample))return 7;
            using var stream=new MemoryStream();
            bool jpeg=false;
            if(p[0]==0&&p[4]>100&&p[6]==0)OutputScale.WritePng(sample,stream,p[4],p[5],p[2]);
            else{
                using var enlarged=OutputScale.Resize(sample,p[4],p[5]);
                jpeg=EncodeShot(enlarged??sample,stream,p[0],p[3],p[1],p[2]);
            }
            int encodedBytes=checked((int)stream.Length);stream.Position=0;
            using var decoded=SKBitmap.Decode(stream);
            if(decoded==null)return 4;
            using var small=decoded.Resize(info,new SKSamplingOptions(SKFilterMode.Linear));
            if(small==null||small.RowBytes!=w*4||sample.RowBytes!=w*4)return 5;
            int* header=(int*)view;header[0]=encodedBytes;header[1]=jpeg?1:0;
            header[2]=decoded.Width;header[3]=decoded.Height;
            Buffer.MemoryCopy((void*)sample.GetPixels(),(byte*)view+16,bytes,bytes);
            Buffer.MemoryCopy((void*)small.GetPixels(),(byte*)view+16+bytes,bytes,bytes);
            return 0;
        }catch(Exception){return 6;}
        finally{SampleUnmap(view);}
    }
    static void FinishEnlarged(SKBitmap source,string process,int percent,int filter,bool save,bool copy,int format){
        var (width,height)=OutputScale.Validate(source.Width,source.Height,percent,true);
        bool stream=save&&!copy&&format==0;
        if(!stream&&(long)width*height>33554432){
            if(!save||testing)throw new InvalidOperationException(OutputScale.BufferLimit);
            var question=LiteMessages.Localized("Сохранить большой снимок как PNG без копирования?",Pref("Language","ru"));
            if(MessageBox(IntPtr.Zero,question,"ShareY · "+width+" × "+height,0x124)!=6)return;
            stream=true;
        }
        if(stream){
            string file=StreamPng(source,Folder(),process,percent,filter,Number("Compression",1,0,9));
            // Reuse the final PNG without expanding a potentially huge export.
            // A remote-only staging path is private to the delivery queue.
            if((AfterFlags&1)!=0&&string.Equals(Marshal.PtrToStringUni(IntPtr.Add(shared,FileOffset)),file,StringComparison.OrdinalIgnoreCase)){
                using var input=new FileStream(file,FileMode.Open,FileAccess.Read,FileShare.Read);
                PublishPreview(source,null,input);
            }
            CaptureChime();
            return;
        }
        using var enlarged=OutputScale.Resize(source,percent,filter);
        FinishReady(enlarged??source,process,save,copy,format);
    }

    // No camera, clipboard, sound, profile, window or global shortcuts.
    static int CheckExports(){
        testing=true;root=Path.GetFullPath("export-test");
        Directory.CreateDirectory(root);File.WriteAllText(testlog,"Synthetic export\n");
        try{
            if(AutoWait(1,100,40)!=3000||AutoWait(2,100,40)!=8000||AutoWait(4,100,40)!=20000||
               AutoWait(4,100,92)!=1000)throw new Exception("adaptive delay");
            Trace("Adaptive idle 1/3/8/20s OK");
            using var full=new SKBitmap(477,361,SKColorType.Bgra8888,SKAlphaType.Opaque);
            full.Erase(SKColors.Magenta);
            using var crop=new SKBitmap();
            if(!full.ExtractSubset(crop,new SKRectI(11,12,411,312)))throw new Exception("crop");
            crop.Erase(new SKColor(16,131,217));crop.SetPixel(6,8,SKColors.Yellow);
            if(OutputScale.Resize(crop,100,0)!=null)throw new Exception("1x allocation");
            for(int i=0;i<4;i++){
                using var scaled=OutputScale.Resize(crop,150,i);
                if(scaled.Width!=600||scaled.Height!=450||scaled.GetPixel(599,449)!=crop.GetPixel(399,299))
                    throw new Exception("scale or crop edge");
                if(i==3&&scaled.GetPixel(9,12)!=SKColors.Yellow)throw new Exception("nearest");
            }
            var path=StreamPng(crop,root,"Synthetic",400,1,1);
            using(var decoded=SKBitmap.Decode(path)){
                if(decoded.Width!=1600||decoded.Height!=1200||decoded.GetPixel(1599,1199)!=crop.GetPixel(399,299))
                    throw new Exception("PNG dimensions, stride or border");
            }
            using var image=OutputScale.Resize(crop,200,2);
            var jpg=Save(image,root,"JPEG",1,2048);
            using(var decoded=SKBitmap.Decode(jpg))if(decoded.Width!=800||decoded.Height!=600)throw new Exception("JPEG");
            var png=Save(image,root,"PNG",2,2048);
            if(!png.EndsWith(".png"))throw new Exception("automatic");
            bool limited=false;
            try{OutputScale.Validate(5120,1440,800,false);}catch(InvalidOperationException e){limited=e.Message==OutputScale.BufferLimit;}
            if(!limited||OutputScale.Validate(5120,1440,800,true).Width!=40960)throw new Exception("size limit");
            if(Directory.GetFiles(root,"*.tmp",SearchOption.AllDirectories).Length!=0)throw new Exception("partial file");
            Trace("1x no allocation, 4 filters, PNG 1600x1200, JPEG 800x600, automatic, limits, cleanup OK");
            return 0;
        }catch(Exception ex){Trace(ex.ToString());return 16;}
    }
}

