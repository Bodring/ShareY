using System;
using System.IO;
using System.Runtime.InteropServices;
using SkiaSharp;

internal static partial class LiteCapture {
    // Explicit live probe in an isolated test profile. Compare views
    // in memory only. Never export screen contents or include pixels in logs.
    static void CheckScreenMapping(System.Drawing.Rectangle desktop){
        if(Flag("HDR")!=(mode=="--hdr-test"))throw new InvalidOperationException("Unexpected HDR test profile");
        int bytes=checked(desktop.Width*desktop.Height*4);
        if(bytes>256*1024*1024)throw new IOException("Screen test frame too large");
        IntPtr mapping=CreateFileMappingW(new IntPtr(-1),IntPtr.Zero,4,0,(uint)bytes,null);
        if(mapping==IntPtr.Zero)throw new IOException("Screen test mapping");
        try{
            using var crop=new SKBitmap();
            using(var frame=Camera().CaptureFullscreen(desktop,true,mapping,out bool direct)){
                if(!direct||frame.Width!=desktop.Width||frame.Height!=desktop.Height||
                   !frame.ExtractSubset(crop,new SKRectI(0,0,1,1)))throw new IOException("Screen mapped dimensions");
            }
            var view=MapViewOfFile(mapping,4,0,0,(UIntPtr)(uint)bytes);
            if(view==IntPtr.Zero)throw new IOException("Screen test second view");
            try{
                int first=Marshal.ReadInt32(view);
                if((first>>24)!=-1||first!=Marshal.ReadInt32(crop.GetPixels()))throw new IOException("Screen mapped pixels");
            }finally{UnmapViewOfFile(view);}
            CloseHandle(mapping);mapping=IntPtr.Zero;
            if(crop.GetPixel(0,0).Alpha!=255)throw new IOException("Screen subset lifetime");
        }finally{if(mapping!=IntPtr.Zero)CloseHandle(mapping);}
        using var corner=Camera().CaptureArea(new System.Drawing.Rectangle(desktop.Left,desktop.Top,1,1),true);
        if(corner.Width!=1||corner.Height!=1||corner.GetPixel(0,0).Alpha!=255)
            throw new IOException("Screen region");
        Trace("Direct editor mapping, subset after close and single-pixel region OK");
    }

    // Reached only from the synthetic session. No desktop, real files or clipboard.
    static void CheckSeries(){
        if(!testing)throw new InvalidOperationException();
        static void Check(bool condition,string name){
            if(!condition)throw new Exception("Capture check: "+name);
        }
        using(var regions=new SeriesParts(false)){
            Check(NativeFrame(regions),"first area");
            Check(Notify(NextRegion)==1 && NativeFrame(regions),"second area");
            using var image=regions.Stack(consume:true);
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
            using var result=parts.Stack(consume:true);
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
            using var subset=new SKBitmap();
            using(var final=parts.Stack(consume:true)){
                Check(parts.Count==0&&parts.Percent==100&&parts.Masked,"transfer preserves flags");
                parts.Dispose();
                Check(final.GetPixel(50,150).Alpha==0&&final.GetPixel(12,150)==narrow.GetPixel(12,22),"expanded padding");
                Check(final.GetPixel(50,256)==top.GetPixel(50,0),"rows following narrow band");
                Check(final.ExtractSubset(subset,new SKRectI(2,3,32,96)),"subset after transfer");
            }
            Check(subset.GetPixel(7,9)==top.GetPixel(9,12),"pixel lifetime after source and stack disposal");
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
        if(AfterFlags==3){
            string dir=Path.Combine(root,"results");
            Directory.CreateDirectory(dir);
            string settings=Path.Combine(root,"settings.ini");
            void FolderForTest(string folder)=>File.WriteAllText(settings,"[Lite]\r\nFileDir=5\r\nFolder="+folder+"\r\n",System.Text.Encoding.Unicode);
            // Keep the synthetic dual-display test off the live desktop and clipboard.
            int flags=AfterFlags;
            try{
                for(int mask=0;mask<8;mask++){
                    int cursor=mask&1,shadow=(mask>>1)&1;
                    bool hdr=(mask&4)!=0;
                    File.WriteAllText(settings,$"[Lite]\r\nCursor={cursor}\r\nShadow={shadow}\r\n",System.Text.Encoding.Unicode);
                    var camera=HdrCamera.WindowCamera(hdr);
                    Check(camera.CaptureCursor==(cursor==1)&&camera.CaptureShadow==(shadow==1)&&camera.ShadowOffset==100&&
                        camera.HDRScreenshotColorCorrection==hdr,"independent window capture options");
                }
                Trace("S09-04 S09-06 S10-06 window camera, 8 cursor, shadow and HDR combinations from isolated settings OK");
                Marshal.WriteInt32(shared,AfterOptions,AF_EXPIRE);
                using var desk=new SKBitmap(2104,2560,SKColorType.Bgra8888,SKAlphaType.Opaque);
                desk.Erase(SKColors.Black);
                foreach(bool right in new[]{false,true}){
                    int left=right?1024:0,y=right?0:378,w=right?1080:1024,h=right?2560:768;
                    SKColor expected=right?SKColors.Blue:SKColors.Red;
                    desk.Erase(expected,new SKRectI(left,y,left+w,y+h));
                }
                foreach(bool right in new[]{false,true}){
                    int left=right?1024:0,y=right?0:378,w=right?1080:1024,h=right?2560:768;
                    SKColor expected=right?SKColors.Blue:SKColors.Red;
                    int[] box={-1024,-378,2104,2560,left,y,w,h};
                    for(int n=0;n<box.Length;n++)Marshal.WriteInt32(shared,32+4*n,box[n]);
                    var monitor=SessionArea();
                    Check(monitor.Left==left-1024&&monitor.Top==y-378&&monitor.Width==w&&monitor.Height==h,"target");
                    using var image=new SKBitmap();
                    Check(desk.ExtractSubset(image,new SKRectI(left,y,left+w,y+h)),"one display");
                    var output=Path.Combine(root,right?"portrait":"landscape");Directory.CreateDirectory(output);FolderForTest(output);
                    void Verify(SKBitmap b){
                        Check(b.Width==w&&b.Height==h&&b.GetPixel(0,0)==expected&&b.GetPixel(w-1,h-1)==expected,"monitor bounds in PNG");
                        for(int i=0;i<h;i+=31)for(int j=0;j<w;j+=29)Check(b.GetPixel(j,i)==expected,"other monitor pixel");
                    }
                    bool copied=false;
                    FinishReady(image,"OneDisplay",true,true,0,(source,png,timed)=>{
                        using var decoded=SKBitmap.Decode(png);Verify(decoded);copied=timed;
                    });
                    var files=Directory.GetFiles(output,"*.png",SearchOption.AllDirectories);
                    Check(copied&&files.Length==1,"single monitor file and clipboard");
                    using var file=SKBitmap.Decode(files[0]);Verify(file);
                }
                Trace("Print Screen file + clipboard PNG: 1024x768 and 1080x2560. No other monitor or gap pixels OK");
                // Window and monitor captures both use WholePercent. Exercise
                // the final PNG path with odd source sizes and no clipboard.
                foreach(bool scaleAll in new[]{false,true}){
                    foreach(bool vertical in new[]{false,true}){
                        int w=vertical?101:213,h=vertical?213:101;
                        using var source=new SKBitmap(w,h,SKColorType.Bgra8888,SKAlphaType.Opaque);
                        source.Erase(SKColors.Green);
                        string output=Path.Combine(root,$"whole-{scaleAll}-{vertical}");
                        Directory.CreateDirectory(output);
                        FolderForTest(output);
                        File.AppendAllText(settings,$"Copy=0\r\nSave=1\r\nFormat=0\r\nExportScale=150\r\nScaleAll={(scaleAll?1:0)}\r\n",System.Text.Encoding.Unicode);
                        int percent=scaleAll?150:100;
                        Check(testing&&!Flag("Copy")&&Folder()==output&&ExportPercent()==150&&WholePercent()==percent,
                            "whole display scale is opt-in, independent of region scale");
                        Finish(source,"Whole",WholePercent());
                        var files=Directory.GetFiles(output,"*.png",SearchOption.AllDirectories);
                        Check(files.Length==1,"one whole target");
                        using var decoded=SKBitmap.Decode(files[0]);
                        Check(decoded.Width==(w*percent+50)/100&&decoded.Height==(h*percent+50)/100&&
                            decoded.GetPixel(decoded.Width-1,decoded.Height-1)==SKColors.Green,"saved whole target size");
                    }
                }
                Trace("S12-07 ScaleAll on and off, region scale 150%, both orientations and odd dimensions in four decoded PNGs OK");
            }finally{Marshal.WriteInt32(shared,AfterOptions,flags);}
            Check(RequiresComposite(AF_COMPOSITED,false,100)&&RequiresComposite(0,true,100)&&
                RequiresComposite(AF_DENSE_READY,false,150)&&!RequiresComposite(0,false,100),"missing output rejected");
            // The native fixture staged this exact crop through scanMasks and stageResult.
            // It contains only synthetic pixels. No upload plan or system clipboard.
            byte[] safe=File.ReadAllBytes("masked.bgra");
            Check(safe.Length==top.RowBytes*top.Height,"flattened length");
            Marshal.Copy(safe,0,top.GetPixels(),safe.Length);
            top.NotifyPixelsChanged();
            Check(top.GetPixel(32,50)==SKColors.Black,"flattened center");
            string delivery=Path.Combine(root,"delivery");
            foreach(int format in new[]{0,1}){
                string path=Save(top,delivery,"Redaction",format,2048);
                using var inspect=SKBitmap.Decode(path);
                var black=inspect.GetPixel(32,50);
                Check(black.Red<4&&black.Green<4&&black.Blue<4&&black.Alpha==255,"flattened PNG or JPEG delivery");
                Check(inspect.GetPixel(2,2).Red>180,"intact surrounding pixels");
            }
            using(var scaled=NativeExport.Resize(top,150,0))
                Check(scaled.Width==96&&scaled.Height==192&&scaled.GetPixel(48,75)==SKColors.Black,"masked scale 150");
            Trace("Redacted PNG, JPEG, scaled capture and missing-output guard OK");
            FolderForTest(dir);
            int writes=0;
            void Sink(SKBitmap image,SKData png,bool timed){
                Check(timed&&png!=null,"timed clipboard payload");
                using var read=SKBitmap.Decode(png);
                Check(read.Width==image.Width&&read.GetPixel(4,12)==image.GetPixel(4,12)&&read.GetPixel(32,50)==SKColors.Black,"clipboard pixels");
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
