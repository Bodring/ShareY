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
    // For a custom directory pattern the gallery only uses these ten outputs.
    // No directory crawl or full image cache. A gallery failure never invalidates
    // an otherwise successful capture.
    static void RememberOutput(string file){
        if(testing)return;
        try{
            if(!Flag("ShowRecent")||file.Length>=260)return;
            string index=Path.Combine(root,"recent-files.txt");
            var data=new List<string>(10){file};
            if(File.Exists(index)&&new FileInfo(index).Length<=8192)
                foreach(string old in File.ReadAllLines(index,Encoding.Unicode)){
                    if(data.Count>=10)break;
                    if(old.Length>0&&old.Length<260&&!string.Equals(old,file,StringComparison.OrdinalIgnoreCase))data.Add(old);
                }
            Directory.CreateDirectory(root);
            string tmp=index+"."+Guid.NewGuid().ToString("N");
            try{File.WriteAllLines(tmp,data,Encoding.Unicode);File.Move(tmp,index,true);}
            finally{if(File.Exists(tmp))File.Delete(tmp);}
        }catch(IOException){}catch(UnauthorizedAccessException){}
    }
    // Folder policy, delivery and the capture session belong to LiteCapture.
    // Native code owns encoding, staging and collision-safe publication.
    static string WriteShot(SKBitmap image,string folder,string process,NativeExport.Settings options,SKData cached=null){
        var now=DateTime.Now;
        bool temporary=false;
        string destination=testing?null:Upload.Plan(out temporary);
        string dir=temporary?Upload.Pending:ShotDir(folder,now,FileOption("FileDir",6));
        string name=ShotName(now,process);
        string path=NativeExport.Publish(image,options,dir,temporary?Guid.NewGuid().ToString("N"):name,cached);
        if(destination!=null)Upload.AfterSave(path,destination,temporary,
            temporary?name+Path.GetExtension(path):Path.GetFileName(path));
        if(!temporary){
            RememberOutput(path);
            ReportSavedShot(path);
        }
        return path;
    }
    static string Save(SKBitmap image,string folder,string process,int fmt,int threshold,SKData cached=null)=>
        WriteShot(image,folder,process,new NativeExport.Settings(fmt,fmt==0?100:Number("Quality",100,1,100),
            fmt==1?1:Number("Compression",1,0,9),threshold),cached);
    static string StreamPng(SKBitmap image,string folder,string process,int percent,int filter,int compression)=>
        WriteShot(image,folder,process,new NativeExport.Settings(0,100,compression,2048,percent,filter));
    static void FinishEnlarged(SKBitmap source,string process,int percent,int filter,bool save,bool copy,int format){
        var (width,height)=NativeExport.Validate(source.Width,source.Height,percent,true);
        bool stream=save&&!copy&&format==0;
        if(!stream&&(long)width*height>33554432){
            if(!save||testing)throw new InvalidOperationException(NativeExport.BufferLimit);
            var question=LiteMessages.Localized("Сохранить большой снимок как PNG без копирования?",Pref("Language","ru"));
            if(MessageBox(IntPtr.Zero,question,"ShareY · "+width+" × "+height,0x124)!=6)return;
            stream=true;
        }
        if(stream){
            string file=StreamPng(source,Folder(),process,percent,filter,Number("Compression",1,0,9));
            // Reuse the final PNG without expanding a potentially huge export.
            // A remote-only staging path is private to the delivery queue.
            if((AfterFlags&AF_PREVIEW)!=0&&string.Equals(Marshal.PtrToStringUni(IntPtr.Add(shared,FileOffset)),file,StringComparison.OrdinalIgnoreCase)){
                using var input=new FileStream(file,FileMode.Open,FileAccess.Read,FileShare.Read);
                // The file is already published. A larger PNG is valid on
                // disk but cannot fit the optional after-capture card.
                if(input.Length<=MaxPreviewBytes)PublishPreview(source,null,input);
            }
            CaptureChime();
            return;
        }
        using var enlarged=NativeExport.Resize(source,percent,filter);
        FinishReady(enlarged??source,process,save,copy,format);
    }

    // No camera, clipboard, sound, profile, window or global shortcuts.
    // Isolate PNG time from screen capture, decoding and disk I/O. Alternate
    // distinct synthetic frames and verify every decoded pixel on every run.
#if !PREVIEW_SHIPPING
    static unsafe int CheckPngPerformance(){
        testing=true;
        try{
            Trace("PNG encode only, 10 samples after warmup, fixed compression level 1");
            foreach(int height in new[]{720,1080,2160}){
                int width=height*16/9;
                using var frame=new SKBitmap(width,height,SKColorType.Bgra8888,SKAlphaType.Opaque);
                var pixels=new Span<uint>((void*)frame.GetPixels(),width*height);
                for(int y=0;y<height;y++)for(int x=0;x<width;x++){
                    uint rgb=(uint)((x*255/width)<<16|(y*255/height)<<8|((x^y)&255));
                    pixels[y*width+x]=0xff000000u|(y%36<4?0x253240u:rgb);
                }
                foreach(bool fast in new[]{false,true}){
                    var samples=new double[10];long bytes=0;
                    for(int i=-1;i<samples.Length;i++){
                        pixels[0]^=0xffffffu;frame.NotifyPixelsChanged();
                        long start=System.Diagnostics.Stopwatch.GetTimestamp();
                        using var data=NativeExport.Encode(frame,new NativeExport.Settings(0,100,1,2048),fast);
                        if(i>=0){samples[i]=System.Diagnostics.Stopwatch.GetElapsedTime(start).TotalMilliseconds;bytes+=data.Size;}
                        using var decoded=SKBitmap.Decode(data);
                        if(decoded==null||decoded.Width!=width||decoded.Height!=height||decoded.RowBytes!=4*width||
                           !pixels.SequenceEqual(new ReadOnlySpan<uint>((void*)decoded.GetPixels(),pixels.Length)))
                            throw new InvalidDataException("PNG round-trip mismatch");
                    }
                    Array.Sort(samples);
                    Trace(FormattableString.Invariant($"{width}x{height} {(fast?"Sub":"default")} median_ms={(samples[4]+samples[5])/2:F2} mean_bytes={bytes/10} pixels=OK"));
                }
            }
            return 0;
        }catch(Exception e){Trace(e.ToString());return 1;}
    }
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
            using(var data=NativeExport.Encode(crop,new NativeExport.Settings(0,100,1,2048),true))
            using(var check=SKBitmap.Decode(data)){
                if(check.Width!=crop.Width||check.Height!=crop.Height)throw new Exception("fast PNG bounds");
                for(int y=0;y<crop.Height;y++)for(int x=0;x<crop.Width;x++)
                    if(check.GetPixel(x,y)!=crop.GetPixel(x,y))throw new Exception("fast PNG mismatch");
                Trace("Fixed Sub PNG: 120000 source pixels matched");
            }
            if(NativeExport.Resize(crop,100,0)!=null)throw new Exception("1x allocation");
            for(int i=0;i<4;i++){
                using var scaled=NativeExport.Resize(crop,150,i);
                if(scaled.Width!=600||scaled.Height!=450||scaled.GetPixel(599,449)!=crop.GetPixel(399,299))
                    throw new Exception("scale or crop edge");
                if(i==3&&scaled.GetPixel(9,12)!=SKColors.Yellow)throw new Exception("nearest");
            }
            var path=StreamPng(crop,root,"Synthetic",400,1,1);
            using(var decoded=SKBitmap.Decode(path)){
                if(decoded.Width!=1600||decoded.Height!=1200||decoded.GetPixel(1599,1199)!=crop.GetPixel(399,299))
                    throw new Exception("PNG dimensions, stride or border");
            }
            using var image=NativeExport.Resize(crop,200,2);
            var jpg=Save(image,root,"JPEG",1,2048);
            using(var decoded=SKBitmap.Decode(jpg))if(decoded.Width!=800||decoded.Height!=600)throw new Exception("JPEG");
            var png=Save(image,root,"PNG",2,2048);
            if(!png.EndsWith(".png"))throw new Exception("automatic");
            using var transparent=new SKBitmap(16,16,SKColorType.Bgra8888,SKAlphaType.Premul);
            transparent.Erase(SKColors.Transparent);
            using(var data=NativeExport.Encode(transparent,new NativeExport.Settings(1,100,1,2048)))
            using(var white=SKBitmap.Decode(data))
                if(white.GetPixel(8,8)!=SKColors.White)throw new Exception("JPEG matte");
            Trace("Transparent JPEG over white OK");
            bool limited=false;
            try{NativeExport.Validate(5120,1440,800,false);}catch(InvalidOperationException e){limited=e.Message==NativeExport.BufferLimit;}
            if(!limited||NativeExport.Validate(5120,1440,800,true).Width!=40960)throw new Exception("size limit");
            if(Directory.GetFiles(root,"*.tmp",SearchOption.AllDirectories).Length!=0)throw new Exception("partial file");
            Trace("1x no allocation, 4 filters, PNG 1600x1200, JPEG 800x600, automatic, limits, cleanup OK");
            return 0;
        }catch(Exception ex){Trace(ex.ToString());return 16;}
    }
#endif
}

