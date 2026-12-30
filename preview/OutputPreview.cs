using System;
using System.Diagnostics;
using System.IO;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;

using System.Linq;
using System.Collections.Generic;
using System.Threading;
using System.Threading.Tasks;
using System.Runtime.InteropServices;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private sealed class CodecResult : IDisposable {
        internal Bitmap Source,Output;
        internal int Bytes,Width,Height;
        internal bool Jpeg;
        public void Dispose(){Source?.Dispose();Output?.Dispose();Source=Output=null;}
    }
    // One local, redistributable photograph. No file from the user's gallery
    // or clipboard enters the comparison. Keep the same pixels at every DPI.
    private const int SampleWidth=672,SampleHeight=288;
    private static Bitmap SamplePhoto(){
        string path=Path.Combine(Program.Home,"engine","Sunrise.jpg");
        using(var file=File.OpenRead(path)){
            if(file.Length<1||file.Length>4*1024*1024)throw new InvalidDataException();
            using(var source=Image.FromStream(file,false,false)){
                if(source.Width!=1280||source.Height!=853)throw new InvalidDataException();
                var image=new Bitmap(SampleWidth,SampleHeight,PixelFormat.Format32bppRgb);
                try{
                    using(var g=Graphics.FromImage(image))
                    using(var attr=new ImageAttributes()){
                        attr.SetWrapMode(WrapMode.TileFlipXY);
                        g.InterpolationMode=InterpolationMode.HighQualityBicubic;
                        g.PixelOffsetMode=PixelOffsetMode.HighQuality;
                        int height=(source.Width*SampleHeight+SampleWidth/2)/SampleWidth;
                        // Include both the sunlit peaks and their reflections.
                        g.DrawImage(source,R(0,0,SampleWidth,SampleHeight),0,(source.Height-height)/3,
                            source.Width,height,GraphicsUnit.Pixel,attr);
                    }
                    return image;
                }catch{image.Dispose();throw;}
            }
        }
    }
    private static void WriteSpecimen(Stream stream,Bitmap image,byte[] chunk){
        const int row=SampleWidth*4;
        var data=image.LockBits(R(0,0,SampleWidth,SampleHeight),ImageLockMode.ReadOnly,image.PixelFormat);
        try{
            if(data.Stride!=row)throw new InvalidDataException();
            for(int line=0;line<SampleHeight;line+=8){
                Marshal.Copy(IntPtr.Add(data.Scan0,line*row),chunk,0,chunk.Length);
                stream.Write(chunk,0,chunk.Length);
            }
            stream.Flush();
        }finally{image.UnlockBits(data);}
    }
    private static Bitmap DecodeSpecimen(Stream stream,byte[] chunk){
        const int row=SampleWidth*4;
        var image=new Bitmap(SampleWidth,SampleHeight,PixelFormat.Format32bppRgb);
        try{
            var data=image.LockBits(new Rectangle(0,0,SampleWidth,SampleHeight),ImageLockMode.WriteOnly,image.PixelFormat);
            try{
                for(int line=0;line<SampleHeight;line+=8){
                    int at=0;
                    while(at<chunk.Length){
                        int n=stream.Read(chunk,at,chunk.Length-at);
                        if(n==0)throw new EndOfStreamException();
                        at+=n;
                    }
                    if(data.Stride!=row)throw new InvalidDataException();
                    Marshal.Copy(chunk,0,IntPtr.Add(data.Scan0,line*row),chunk.Length);
                }
            }finally{image.UnlockBits(data);}
            return image;
        }catch{image.Dispose();throw;}
    }
    private static void EncodeSpecimen(string args,CodecResult sample,CancellationToken cancel){
        var start=new ProcessStartInfo(Path.Combine(Program.Home,"engine","GalleryWorker.exe"),"--preview-encode "+args){
            UseShellExecute=false,CreateNoWindow=true,RedirectStandardOutput=true,RedirectStandardInput=true
        };
        cancel.ThrowIfCancellationRequested();
        var photo=sample.Source;
        try{
            using(var worker=BinaryPipe.Start(start))
            using(var stop=cancel.Register(()=>{try{if(!worker.HasExited)worker.Kill();}catch(InvalidOperationException){}catch(System.ComponentModel.Win32Exception){}}))
            using(var reader=new BinaryReader(worker.StandardOutput.BaseStream)){
                var chunk=new byte[SampleWidth*4*8];
                using(var input=worker.StandardInput)WriteSpecimen(input.BaseStream,photo,chunk);
                sample.Bytes=reader.ReadInt32();
                int jpeg=reader.ReadInt32();
                sample.Width=reader.ReadInt32();sample.Height=reader.ReadInt32();
                if(sample.Bytes<=0||jpeg<0||jpeg>1||sample.Width<SampleWidth||sample.Width>8*SampleWidth||sample.Height<SampleHeight||sample.Height>8*SampleHeight)throw new InvalidDataException();
                sample.Jpeg=jpeg==1;

                sample.Output=DecodeSpecimen(reader.BaseStream,chunk);
                if(reader.BaseStream.ReadByte()!=-1)throw new InvalidDataException();
                worker.WaitForExit();cancel.ThrowIfCancellationRequested();
                if(worker.ExitCode!=0)throw new InvalidDataException();
            }

        }catch{cancel.ThrowIfCancellationRequested();throw;}
    }
    private CancellationTokenSource encodePreview;
    private CodecResult specimen;
    private Dictionary<string,int> outputDraft;
    private bool inlineFormat,sampleFailed,scaleExpanded;
    private int comparePercent=50;
    private static readonly string[] outputKeys={"Format","Quality","Compression","Threshold","ExportScale","ExportFilter","ScaleAll"};
    private int Output(string key)=>outputDraft!=null&&outputDraft.TryGetValue(key,out var n)?n:Value(key);
    private void BeginFormat(bool inline){
        ClearFormat();inlineFormat=inline;
        outputDraft=outputKeys.ToDictionary(k=>k,k=>Value(k));
        scaleExpanded=Output("ExportScale")!=100;
        comparePercent=50;sampleFailed=false;UpdateSpecimen();
    }
    private void EditFormat(string key,int value){
        if(outputDraft==null||!outputDraft.ContainsKey(key)||outputDraft[key]==value)return;
        outputDraft[key]=value;
        if(key!="ScaleAll")UpdateSpecimen();
        Invalidate();
    }
    private void DefaultsFormat(){
        outputDraft=new Dictionary<string,int>{{"Format",2},{"Quality",92},{"Compression",1},{"Threshold",2048},
            {"ExportScale",100},{"ExportFilter",0},{"ScaleAll",0}};
        scaleExpanded=false;UpdateSpecimen();Invalidate();
    }
    private void DropSpecimen(){
        var pending=encodePreview;encodePreview=null;pending?.Cancel();
        specimen?.Dispose();specimen=null;
    }
    private void ClearFormat(){
        DropSpecimen();inlineFormat=false;outputDraft=null;
    }
    private void FinishFormat(bool apply){
        if(apply&&outputDraft!=null){
            var changes=outputDraft.Where(p=>p.Value!=Value(p.Key)).Select(p=>(p.Key,p.Value)).ToArray();
            if(changes.Length!=0)Apply(changes);
        }
        bool inline=inlineFormat;ClearFormat();
        if(!inline)Navigate("settings");
        else{focusId="format";scroll=0;Invalidate();}
    }
    private async void UpdateSpecimen(){
        if(!ready||outputDraft==null||closing)return;
        string args=string.Join(" ",outputKeys.Take(6).Select(Output).Concat(new[]{0}));
        var previous=encodePreview;
        using(var pending=encodePreview=new CancellationTokenSource(15000)){
            previous?.Cancel();sampleFailed=false;
            CodecResult result=null;
            try{
                await Task.Delay(260,pending.Token);
                // The visible sample can be disposed while an encode is pending.
                // Clone only the small crop, decode the full source once, off the UI thread.
                result=new CodecResult{Source=(Bitmap)specimen?.Source?.Clone()};
                await Task.Run(()=>{
                    if(result.Source==null)result.Source=SamplePhoto();
                    EncodeSpecimen(args,result,pending.Token);
                },pending.Token);
                if(closing||!ready||pending!=encodePreview)return;
                specimen?.Dispose();specimen=result;result=null;
            }catch(Exception e){
                if(pending==encodePreview){
                    sampleFailed=true;specimen?.Dispose();specimen=null;
                    Program.Log(e);
                }
            }finally{
                result?.Dispose();
                if(pending==encodePreview){encodePreview=null;if(ready&&!closing)Invalidate();}
            }
        }
    }
 }
}
