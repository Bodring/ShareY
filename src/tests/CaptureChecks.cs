using System;
using System.IO;
using System.Runtime.InteropServices;
using SkiaSharp;

internal static partial class LiteCapture {
    // Reached only from the synthetic session. No desktop, real files or clipboard.
    static void CheckSeries(){
        if(!testing)throw new InvalidOperationException();
        static void Check(bool condition,string name){
            if(!condition)throw new Exception("Capture check: "+name);
        }
        using(var regions=new SeriesParts(false)){
            Check(NativeFrame(regions),"first area");
            Check(Notify(NextRegion)==1 && NativeFrame(regions),"second area");
            using var image=regions.Stack();
            Check(image.Width==90 && image.Height==90 && image.GetPixel(15,72)==new SKColor(12,130,200),"two native crops");
        }
        Trace("Two native regions, independent mappings and one composite OK");
        static SKBitmap Pattern(int start,int width=64){
            var b=new SKBitmap(width,128,SKColorType.Bgra8888,SKAlphaType.Opaque);
            for(int y=0;y<128;y++)for(int x=0;x<width;x++){
                int v=(y+start)*433+x*71;
                b.SetPixel(x,y,new SKColor((byte)(v>>4),(byte)(v*v>>8),(byte)v));
            }
            return b;
        }
        using var top=Pattern(0);
        using var next=Pattern(80);
        using var missing=Pattern(900);
        using var last=Pattern(150);
        using(var parts=new SeriesParts(true)){
            Check(parts.Append(top,100,false),"first band");
            Check(!parts.Append(top,100,false) && !parts.Append(missing,100,false) && parts.Count==1,"bad seam retry");
            Check(parts.Append(next,100,false) && parts.Append(last,100,false),"successive seams");
            using var result=parts.Stack();
            Check(result.Height==278 && result.Width==64,"merged size");
            for(int y=0;y<result.Height;y++)for(int x=0;x<64;x++){
                var expected=y<128?top.GetPixel(x,y):y<208?next.GetPixel(x,y-80):last.GetPixel(x,y-150);
                Check(expected==result.GetPixel(x,y),"seam pixels");
            }
        }
        using(var parts=new SeriesParts(false)){
            using var narrow=Pattern(80,23);
            parts.Append(top,100,false);parts.Append(narrow,100,false);
            using var result=parts.Stack();
            Check(parts.Masked&&result.GetPixel(50,150).Alpha==0,"transparent padding");
            for(int i=2;i<24;i++)parts.Append(top,100,false);
            bool rejected=false;
            try{parts.Append(top,100,false);}catch(IOException){rejected=true;}
            Check(rejected&&parts.Count==24,"limit");
        }
        Trace("Three scroll frames, 17,792 pixels, retry, transparency and 24-part limit OK");
        Marshal.WriteInt32(shared,32,-1920);Marshal.WriteInt32(shared,36,-50);
        Marshal.WriteInt32(shared,40,3840);Marshal.WriteInt32(shared,44,1080);
        var area=SessionArea();
        Check(area.Left==-1897&&area.Top==-32&&area.Width==90&&area.Height==45,"negative origin");
        Marshal.WriteInt32(shared,48,3839);
        try{SessionArea();throw new Exception("invalid rectangle accepted");}catch(IOException){}
        Trace("Desktop bounds, including negative origins and invalid crops OK");
        Directory.CreateDirectory(root);
        string shot=Path.Combine(root,"Снимок 1.png");
        using(var image=top.Encode(SKEncodedImageFormat.Png,100))
            File.WriteAllBytes(shot,image.ToArray());
        File.WriteAllText(Path.Combine(root,"recent-files.txt"),shot+"\r\n",System.Text.Encoding.Unicode);
        Check(LatestPath()==shot,"history lookup");
        File.WriteAllText(Path.Combine(root,"settings.ini"),"[Lite]\r\nShowRecent=0\r\n",System.Text.Encoding.Unicode);
        try{LatestPath();throw new Exception("history bypass");}catch(IOException){}
        char[] selected=(shot+"\0").ToCharArray();
        Marshal.Copy(selected,0,IntPtr.Add(shared,FileOffset),selected.Length);
        Check(LatestPath()==shot,"last session shot");
        File.Delete(shot);
        try{LatestPath();throw new Exception("missing screenshot");}catch(IOException){}
        Trace("OCR source selection, disabled history and missing file OK");
        if(AfterFlags==3){
            string dir=Path.Combine(root,"results");
            Directory.CreateDirectory(dir);
            string settings=Path.Combine(root,"settings.ini");
            void FolderForTest(string folder)=>File.WriteAllText(settings,"[Lite]\r\nFileDir=5\r\nFolder="+folder+"\r\n",System.Text.Encoding.Unicode);
            FolderForTest(dir);
            int writes=0;
            void Sink(SKBitmap image,SKData png,bool timed){
                Check(timed&&png!=null,"timed clipboard payload");
                using var read=SKBitmap.Decode(png);
                Check(read.Width==image.Width&&read.GetPixel(4,12)==image.GetPixel(4,12),"clipboard pixels");
                writes++;
            }
            int Files()=>Directory.GetFiles(dir,"*",SearchOption.AllDirectories).Length;
            FinishReady(top,"Copy",false,true,0,Sink);
            Check(writes==1&&Files()==0,"clipboard only");
            FinishReady(top,"Save",true,false,0,Sink);
            Check(writes==1&&Files()==1,"file only");
            FinishReady(top,"Both",true,true,0,Sink);
            Check(writes==2&&Files()==2,"both");
            try{
                FinishReady(top,"FailedCopy",true,true,0,(_,_,_)=>throw new IOException("busy"));
                throw new Exception("clipboard error swallowed");
            }catch(IOException e) when(e.Message=="busy"){}
            Check(Files()==3,"saved file survived clipboard error");
            FolderForTest(settings);
            try{FinishReady(top,"FailedSave",true,true,0,Sink);throw new Exception("save error swallowed");}
            catch(IOException){}
            Check(writes==3&&Files()==3,"copy survived save error");
            Trace("File, clipboard, both, independent failures and preview IPC OK");
        }
    }
}
