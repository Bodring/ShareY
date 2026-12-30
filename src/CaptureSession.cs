// Local IPC is limited to inherited anonymous handles and a single in-flight frame.
// Both live paths write the shared DIB directly. Synthetic frames use the copy path.
using System;
using System.Threading;
using System.Runtime.InteropServices;
using System.Drawing;
using System.Globalization;
using System.IO;
using SkiaSharp;
using ShareX.HelpersLib;

internal static partial class LiteCapture {
    const int Ready=0x8000+92,Done=Ready+2;
    const int NativeShown=1,Cancelled=2,Cropped=3,Dragging=4;
    static IntPtr shared,wake,section,decision;
    static bool presentedNative;
    [DllImport("user32.dll")]static extern bool IsWindow(IntPtr window);
    [DllImport("kernel32.dll")]static extern IntPtr MapViewOfFile(IntPtr h,uint acc,uint high,uint low,UIntPtr count);
    [DllImport("kernel32.dll")]static extern bool UnmapViewOfFile(IntPtr p);
    [DllImport("kernel32.dll")]static extern bool CloseHandle(IntPtr handle);
    [DllImport("kernel32.dll")]static extern uint WaitForSingleObject(IntPtr h,uint ms);
    [DllImport("kernel32.dll",EntryPoint="RtlMoveMemory")]static extern void CopyPixels(IntPtr dest,IntPtr src,UIntPtr n);
    [DllImport("user32.dll")]static extern IntPtr SendMessageTimeoutW(IntPtr h,int m,UIntPtr wp,IntPtr lp,uint flags,uint timeout,out UIntPtr result);
    static int ReadInt(int offset)=>Marshal.ReadInt32(shared,offset);
    static int Phase=>ReadInt(4);
    static int Notify(int message,IntPtr arg=default) {
        if(SendMessageTimeoutW(trayWindow,message,(UIntPtr)(uint)Environment.ProcessId,arg,2,4500,out var result)==IntPtr.Zero)return Cancelled;
        return (int)result;
    }
    static bool SessionArg(string s,out IntPtr value) {
        bool ok=ulong.TryParse(s,NumberStyles.None,CultureInfo.InvariantCulture,out var h);
        value=(IntPtr)unchecked((long)h);return ok&&h!=0;
    }
    static unsafe int State(int from,int to)=>Interlocked.CompareExchange(ref *(int*)shared,to,from);
    static Rectangle bounds;
    static int pass;
    static SKBitmap ReuseFrame(SKBitmap original,ref IntPtr address){
        var view=new SKBitmap();
        var info=original.Info;
        var stride=original.RowBytes;
        var p=address;address=IntPtr.Zero;
        // Skia releases the mapped address with the last subset, or on installation failure.
        if(view.InstallPixels(info,p,stride,static (ptr,_)=>UnmapViewOfFile(ptr))){
            original.Dispose();
            return view;
        }
        view.Dispose();
        return original;
    }
    // The editor uses a read-only duplicate of this anonymous section. Keep it
    // live until the current selection is confirmed or cancelled.
    static IntPtr denseSection;
    static bool PublishDensity(SKBitmap image){
        if(image==null||image.RowBytes!=image.Width*4)return false;
        uint bytes=checked((uint)(image.RowBytes*image.Height));
        denseSection=CreateFileMappingW(new IntPtr(-1),IntPtr.Zero,4,0,bytes,null);
        if(denseSection==IntPtr.Zero)return false;
        var ptr=MapViewOfFile(denseSection,2,0,0,(UIntPtr)bytes);
        if(ptr==IntPtr.Zero)return false;
        try{CopyPixels(ptr,image.GetPixels(),(UIntPtr)bytes);}
        finally{UnmapViewOfFile(ptr);}
        Marshal.WriteIntPtr(shared,656,denseSection);
        return true;
    }
    static SKBitmap StartFrame(){
        presentedNative=false;
        bool direct=false;
        IntPtr mapping=Marshal.ReadIntPtr(shared,24);
        SKBitmap image=null;
        try{
            if(Phase==Cancelled)return null;
#if !PREVIEW_SHIPPING
            if(testing){
                bounds=new Rectangle(ReadInt(32),ReadInt(36),ReadInt(40),ReadInt(44));
                image=new SKBitmap(bounds.Width,bounds.Height,SKColorType.Bgra8888,SKAlphaType.Opaque);
                image.Erase(new SKColor(12,130,200));
            }else
#endif
            if((AfterFlags&AF_WINDOW_AREA)!=0){
                bounds=new Rectangle(ReadInt(32),ReadInt(36),ReadInt(40),ReadInt(44));
                image=HdrCamera.WindowRegion(foreground,bounds,(AfterFlags&AF_DENSE_REQUEST)!=0,out var denseWindow);
                using(denseWindow){
                    if(PublishDensity(denseWindow))Marshal.WriteInt32(shared,AfterOptions,AfterFlags|AF_DENSE_READY);
                }
            }else{
                var expected=new Rectangle(ReadInt(32),ReadInt(36),ReadInt(40),ReadInt(44));
                bounds=HdrCamera.DesktopBounds(expected);
                if(bounds!=expected)throw new IOException("Во время выделения изменилась конфигурация дисплеев. Повторите снимок.");
                image=Camera().CaptureFullscreen(bounds,ReadInt(8) is MultiRegion or ScrollRegion,mapping,out direct);
            }
            if(image==null||image.IsEmpty)throw new IOException("Не удалось получить кадр.");
            if(mapping!=IntPtr.Zero&&Phase!=Cancelled&&Phase!=Cropped&&bounds.Left==ReadInt(32)&&bounds.Top==ReadInt(36)&&
               image.Width==ReadInt(40)&&image.Height==ReadInt(44)){
                if(direct){
                    int state=Notify(Ready);
                    presentedNative=state is NativeShown or Dragging;
                    return image;
                }
                using SKBitmap converted=image.ColorType!=SKColorType.Bgra8888?image.Copy(SKColorType.Bgra8888):null;
                var bgra=converted??image;
                int size=checked(image.Width*image.Height*4);
                if(bgra.ColorType==SKColorType.Bgra8888&&bgra.RowBytes==image.Width*4){
                    IntPtr dst=MapViewOfFile(mapping,2,0,0,(UIntPtr)(uint)size);
                    if(dst!=IntPtr.Zero){
                        try{
                            CopyPixels(dst,bgra.GetPixels(),(UIntPtr)(uint)size);
                            // Notify waits for the first editor paint. Drop the redundant source
                            // before that paint, keeping the shared mapping alive for the crop.
                            if(converted==null&&Phase!=Cancelled)
                                image=ReuseFrame(image,ref dst);
                            int phase=Notify(Ready);
                            presentedNative=phase is NativeShown or Dragging;
                        }finally{if(dst!=IntPtr.Zero)UnmapViewOfFile(dst);}
                    }
                }
            }
            return image;
        }catch{image?.Dispose();throw;}
        finally{if(mapping!=IntPtr.Zero)CloseHandle(mapping);}
    }
    // The native editor publishes a separate, final crop only when it actually
    // changed pixels. Original pixels, rulers, grips and UI never enter this mapping.
    static void NativeResult(IntPtr handle,int w,int h,int percent,SeriesParts series){
        try{
            bool masked=ReadInt(3956)!=0;
            var ptr=MapViewOfFile(handle,4,0,0,(UIntPtr)checked((uint)(w*h*4)));
            if(ptr==IntPtr.Zero)throw new IOException("Не удалось прочитать разметку.");
            using var bitmap=new SKBitmap();
            if(!bitmap.InstallPixels(new SKImageInfo(w,h,SKColorType.Bgra8888,masked?SKAlphaType.Premul:SKAlphaType.Opaque),
                ptr,w*4,static(address,_)=>UnmapViewOfFile(address)))throw new IOException("Не удалось прочитать разметку.");
            if(series!=null){series.Append(bitmap,percent,masked);return;}
#if !PREVIEW_SHIPPING
            if(testing){
                int originalWidth=w,originalHeight=h;
                using var resized=NativeExport.Resize(bitmap,percent,0);
                var name=Save(resized??bitmap,root,"Native",0,2048);
                w=(w*percent+50)/100;h=(h*percent+50)/100;
                using var check=SKBitmap.Decode(name);
                if(check==null||check.Width!=w||check.Height!=h)throw new Exception("Native PNG size");
                if(masked){
                    if(check.GetPixel(0,0).Alpha!=0||check.GetPixel(w/2,h/2).Alpha!=255)throw new Exception("Native mask alpha");
                }else{
                    int changed=0;
                    for(int y=0;y<h;y++)for(int x=0;x<w;x++)if(check.GetPixel(x,y)!=new SKColor(12,130,200))changed++;
                    if(changed<100||check.GetPixel(2,2)!=new SKColor(12,130,200))throw new Exception("Native mark missing");
                }
                Trace($"Native PNG round trip {originalWidth}x{originalHeight} {percent}% -> {w}x{h}, masked={masked}, pixels OK");return;
            }
#endif
            Finish(bitmap,ProcessName(foreground),percent,masked);
        }finally{CloseHandle(handle);Marshal.WriteIntPtr(shared,3960,IntPtr.Zero);}
    }
    static bool RequiresComposite(int flags,bool shaped,int scale)=>
        shaped||(flags&(AF_COMPOSITED|AF_LOGICAL))!=0||((flags&AF_DENSE_READY)!=0&&scale>100);
    static void QuickResult(SKBitmap screen,SeriesParts series){
        int x=ReadInt(48),y=ReadInt(52),w=ReadInt(56),h=ReadInt(60);
        if(x<0||y<0||w<1||h<1||x>screen.Width-w||y>screen.Height-h||bounds.Left!=ReadInt(32)||bounds.Top!=ReadInt(36))
            throw new IOException("Во время выделения изменилась конфигурация дисплеев. Повторите снимок.");
        int scale=ReadInt(3968);if(scale<100||scale>800)scale=ExportPercent();
        var flattened=Marshal.ReadIntPtr(shared,3960);
        if(flattened!=IntPtr.Zero){
            if((AfterFlags&AF_LOGICAL)!=0){
                int dw=ReadInt(664),dh=ReadInt(668);
                if(dw<1||dh<1||dw>w||dh>h){CloseHandle(flattened);throw new IOException(NativeExport.SizeLimit);}
                NativeResult(flattened,dw,dh,100,series);
            }else if((AfterFlags&AF_DENSE_READY)!=0&&scale>100){
                int dw=ReadInt(664),dh=ReadInt(668);
                if(dw<w||dh<h||dw>w*2||dh>h*2){CloseHandle(flattened);throw new IOException(NativeExport.SizeLimit);}
                NativeResult(flattened,dw,dh,100,series);
            }else NativeResult(flattened,w,h,scale,series);
            return;
        }
        // An edited capture is never allowed to fall back to the desktop.
        // "masked" indicates a nonrectangular alpha crop, not opaque covers.
        if(RequiresComposite(AfterFlags,ReadInt(3956)!=0,scale))
            throw new IOException("Не удалось прочитать разметку.");
        using var subset=new SKBitmap();
        if(!screen.ExtractSubset(subset,new SKRectI(x,y,x+w,y+h)))throw new IOException("Не удалось выделить область.");
        if(series!=null){series.Append(subset,scale,false);return;}
#if !PREVIEW_SHIPPING
        if(testing){
            if(w!=90||h!=45||subset.GetPixel(20,20)!=new SKColor(12,130,200))throw new Exception("Quick crop");
            Trace("Early crop: 90x45, pixels OK");return;
        }
#endif
        Finish(subset,ProcessName(foreground),scale);
    }
    static void PlainCapture(int cmd){
        if(testing)throw new Exception("Synthetic test may not capture desktop");
        if(cmd is RepeatRegion or MonitorChoice){
            using var area=GrabArea(false);
            Finish(area,ProcessName(foreground),cmd==RepeatRegion?ExportPercent():WholePercent());return;
        }
        // Compatibility for old trays. New monitor requests use MonitorChoice above.
        if(cmd==110){
            var rect=HdrCamera.ActiveBounds();
            using var screen=Camera().CaptureArea(rect);
            if(screen.Width!=rect.Width||screen.Height!=rect.Height)throw new IOException("Monitor size changed");
            Finish(screen,ProcessName(foreground),WholePercent());return;
        }
        using var image=Camera().CaptureWindow(foreground);
        Finish(image,ProcessName(foreground),WholePercent());
    }
    static void ReleaseIdleMemory(){
        // Background collections can leave large committed segments with few live
        // objects. Check both after the pause, outside the input and capture path.
        if(GC.GetTotalMemory(false)>8*1024*1024 || GC.GetGCMemoryInfo().TotalCommittedBytes>12*1024*1024)
            GC.Collect(2,GCCollectionMode.Aggressive,true,true);
    }
    // Auto is sampled only at the end of a capture, never in the idle tray.
    [StructLayout(LayoutKind.Sequential)]
    struct MemoryStatus {
        public uint Length,Load;
        public ulong TotalPhysical,AvailablePhysical,TotalPageFile,AvailablePageFile,TotalVirtual,AvailableVirtual,Extended;
    }
    [DllImport("kernel32.dll")]
    static extern bool GlobalMemoryStatusEx(ref MemoryStatus status);
    static uint AutoWait(int requests,long total,long used){
        if(total>0&&used>total*0.86)return 1000;
        return requests<=1?3000u:requests<=3?8000u:20000u;
    }
    static bool WaitForRequest(){
        // Don't run a full collection in a burst of screenshots. Release closed
        // controls and temporary memory once the user pauses, before the idle timeout.
        uint timeout=(uint)Number("WarmSeconds",0,0,20)*1000u;
        if(timeout==0){
            var memory=new MemoryStatus{Length=(uint)Marshal.SizeOf<MemoryStatus>()};
            timeout=GlobalMemoryStatusEx(ref memory)?AutoWait(pass,100,memory.Load):3000u;
        }
        uint result=WaitForSingleObject(wake,180);
        if(result==258){
            if(ReadInt(0)==1)ReleaseIdleMemory();
            result=WaitForSingleObject(wake,timeout-180);
        }
        if(result==258){
            if(State(1,2)==1)return false;
            result=WaitForSingleObject(wake,2000);
        }
        return result==0&&ReadInt(0)==0;
    }
    // This map contains a second, explicitly requested shot of the toolbar.
    // No camera call and no second full-size image for a small region.
    static void ConsumePanelCopy(){
        int command=ReadInt(12);
        if(command is not (109 or 110))return;
        var handle=Marshal.ReadIntPtr(shared,3936);
        try{
            int w=ReadInt(3944),h=ReadInt(3948);
            if(handle==IntPtr.Zero||w<=0||h<=0||(long)w*h>67108864)
                throw new IOException("Не удалось получить кадр.");
            var ptr=MapViewOfFile(handle,4,0,0,(UIntPtr)(uint)(w*h*4));
            if(ptr==IntPtr.Zero)throw new IOException("Не удалось получить кадр.");
            using var image=new SKBitmap();
            if(!image.InstallPixels(new SKImageInfo(w,h,SKColorType.Bgra8888,SKAlphaType.Opaque),ptr,w*4,
                                    static (address,_)=>UnmapViewOfFile(address)))
                throw new IOException("Не удалось получить кадр.");
#if !PREVIEW_SHIPPING
            if(testing){
                if(w<6||h<6||image.GetPixel(4,4)==new SKColor(12,130,200))
                    throw new Exception("No toolbar rendered into nested shot");
                Trace("Native nested shot contains toolbar, original selection retained");
            }else
#endif
            Finish(image,"ShareY",command==109?ExportPercent():WholePercent());
        }catch(Exception ex){
            if(testing)throw;
            MessageBox(IntPtr.Zero,LiteMessages.Localized(ex.GetBaseException().Message,Pref("Language","ru")),"ShareY",0x30);
        }finally{
            if(handle!=IntPtr.Zero)CloseHandle(handle);
            Marshal.WriteIntPtr(shared,3936,IntPtr.Zero);
            Marshal.WriteInt32(shared,12,0);
        }
    }
    static bool NativeFrame(SeriesParts series){
        foreground=Marshal.ReadIntPtr(shared,16);
        // Advertise the DIB handshake before FRAME_READY. Older trays leave
        // the optional handle at zero and use the original serial path.
        if(series==null&&!testing)Marshal.WriteInt32(shared,684,1);
        using(var screen=StartFrame()){
            if(testing)Report("native "+(pass+1));
            while(presentedNative&&(Phase is NativeShown or Dragging)){
                ConsumePanelCopy();
                if(Phase is not (NativeShown or Dragging))break;
                uint result=WaitForSingleObject(decision,1000);
                if(result==258){if(!IsWindow(trayWindow))return false;continue;}
                if(result!=0)throw new IOException("Не удалось дождаться результата выделения.");
            }
            ConsumePanelCopy();
            if(screen!=null&&Phase==Cropped)QuickResult(screen,series);
            else if(Phase!=Cancelled)throw new IOException("Не удалось получить кадр.");
        }
        return Phase==Cropped;
    }
    static void NativeRegions(){
        do{
            try{NativeFrame(null);}finally{if(denseSection!=IntPtr.Zero){CloseHandle(denseSection);denseSection=IntPtr.Zero;}}
            ++pass;
            if(testing)Report("native done "+pass);
            if(!testing&&!Flag("KeepWarm"))break;
            State(0,1);
            if(Notify(Done)!=1)break;
        }while(WaitForRequest());
        if(testing)Trace("Native idle shutdown OK");
    }
    static int SessionMain(string[] args){
        if(args.Length!=4||!SessionArg(args[1],out trayWindow)||!SessionArg(args[2],out section)||!SessionArg(args[3],out wake))return 2;
#if !PREVIEW_SHIPPING
        testing=args[0]=="--session-test";
        if(testing){root=Path.GetFullPath("engine-test");File.WriteAllText(testlog,"Synthetic session\n");Report("begin");}
#endif
        shared=MapViewOfFile(section,2,0,0,(UIntPtr)4096u);
        if(shared==IntPtr.Zero)return 3;
        try{
            foreground=Marshal.ReadIntPtr(shared,16);
            int cmd=ReadInt(8);
            if(cmd is 109 or MultiRegion or ScrollRegion){
                decision=Marshal.ReadIntPtr(shared,64);
                if(decision==IntPtr.Zero)return 3;
                if(cmd==109)NativeRegions();
#if !PREVIEW_SHIPPING
                else if(testing && cmd==MultiRegion)CheckSeries();
#endif
                else CaptureSeries(cmd==ScrollRegion);
            }else if(cmd is 110 or 111 or MonitorChoice or RepeatRegion)PlainCapture(cmd);
            else return 2;
        }catch(Exception ex){Fail(ex);}
        finally{
            if(decision!=IntPtr.Zero)CloseHandle(decision);
            UnmapViewOfFile(shared);CloseHandle(section);CloseHandle(wake);
        }
        return failed;
    }
}

