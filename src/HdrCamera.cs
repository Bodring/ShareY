using System;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;
using ShareX.HelpersLib;
using ShareX.ScreenCaptureLib;
using SkiaSharp;

internal static partial class LiteCapture {
    // ScreenCapture.dll handles both color paths. Individual windows retain
    // the legacy camera's clipping, transparency and shadow policy.
    sealed class HdrCamera {
        const string Library="ScreenCapture.dll";
        [StructLayout(LayoutKind.Sequential)]
        struct Box {
            public int X,Y,W,H;
            public Box(Rectangle rect){X=rect.X;Y=rect.Y;W=rect.Width;H=rect.Height;}
            public Rectangle Bounds=>new Rectangle(X,Y,W,H);
        }
        [DllImport(Library,ExactSpelling=true)]
        static extern int screenBounds(int active,out Box area);
        [DllImport(Library,ExactSpelling=true,CharSet=CharSet.Unicode)]
        static extern int screenNeedsHdr(in Box area,int force,string rules,int length);
        [StructLayout(LayoutKind.Sequential)]
        struct Frame {
            internal IntPtr Pixels,Bitmap;
        }
        [DllImport("gdi32.dll",ExactSpelling=true)]
        static extern bool DeleteObject(IntPtr bitmap);
        [DllImport(Library,ExactSpelling=true)]
        static extern int screenGrab(in Box area,int full,int cursor,IntPtr section,out Frame frame);

        [StructLayout(LayoutKind.Sequential)]
        struct HdrStats { internal int Outputs,Fp16,Pq,Failed,Error; }
        [DllImport(Library,ExactSpelling=true)]
        static extern int screenGrabHdr(in Box area,int full,int cursor,IntPtr section,out Frame frame,out HdrStats stats);

        static bool NeedsHdr(Rectangle area){
            if(!Flag("HDR"))return false;
            var rules=Pref("HDRRules","");
            return screenNeedsHdr(new Box(area),Flag("HDRForce",false)?1:0,rules,rules.Length)!=0;
        }
        public static Rectangle DesktopBounds(Rectangle expected=default){
            if(screenBounds(0,out var area)==0&&(expected.IsEmpty||area.Bounds==expected))return area.Bounds;
            return CaptureHelpers.GetScreenBounds();
        }
        public static Rectangle ActiveBounds(){
            if(screenBounds(1,out var area)!=0||area.W<=0||area.H<=0)
                throw new IOException(CaptureText("Монитор недоступен. Повторите снимок.","Display unavailable. Try again.",
                    "Bildschirm nicht verfügbar.","Monitor no disponible.","Écran indisponible.","显示器不可用。"));
            return area.Bounds;
        }
        static SKBitmap CaptureBounded(Rectangle area,bool full,bool hidePointer,IntPtr mapping,out bool direct){
            direct=false;
            bool cursor=!hidePointer&&Flag("Cursor");
            bool hdr=NeedsHdr(area);

            var bitmap=new SKBitmap();
            try{
                var info=new SKImageInfo(area.Width,area.Height,SKColorType.Bgra8888,SKAlphaType.Opaque);
                HdrStats stats=default;
                Frame frame;
                int status=hdr?screenGrabHdr(new Box(area),full?1:0,cursor?1:0,mapping,out frame,out stats)
                              :screenGrab(new Box(area),full?1:0,cursor?1:0,mapping,out frame);
                if(status==2)throw new IOException("Во время выделения изменилась конфигурация дисплеев. Повторите снимок.");
                if(status!=0||frame.Pixels==IntPtr.Zero)throw new IOException("Не удалось получить кадр.");
                // Release the shared view or private DIB only with the final subset.
                if(!bitmap.InstallPixels(info,frame.Pixels,area.Width*4,static(ptr,context)=>{
                    var dib=(IntPtr)context;
                    if(dib==IntPtr.Zero)UnmapViewOfFile(ptr);
                    else DeleteObject(dib);
                },frame.Bitmap))
                    throw new IOException("Не удалось получить кадр.");
                if(hdr&&testing)Trace($"Native HDR outputs={stats.Outputs} fp16={stats.Fp16} pq={stats.Pq} failed={stats.Failed} error={stats.Error:X8}");
                direct=mapping!=IntPtr.Zero;
                return bitmap;
            }catch{bitmap.Dispose();throw;}
        }
        public SKBitmap CaptureFullscreen(Rectangle area,bool hidePointer,IntPtr mapping,out bool direct)=>
            CaptureBounded(area,true,hidePointer,mapping,out direct);
        public SKBitmap CaptureFullscreen(Rectangle area)=>CaptureFullscreen(area,false,IntPtr.Zero,out _);
        public SKBitmap CaptureArea(Rectangle area,bool hidePointer=false)=>
            CaptureBounded(area,false,hidePointer,IntPtr.Zero,out _);
        public SKBitmap CaptureActiveMonitor()=>CaptureArea(ActiveBounds());
        [DllImport(Library,ExactSpelling=true)]
        static extern int windowRedraw(IntPtr window,in Box expected,int scale,IntPtr original,out Frame frame);
        public static SKBitmap WindowRegion(IntPtr window,Rectangle area,bool high,out SKBitmap dense){
            SKBitmap Read(int scale,IntPtr original){
                if(windowRedraw(window,new Box(area),scale,original,out var frame)!=0)return null;
                var info=new SKImageInfo(area.Width*scale,area.Height*scale,SKColorType.Bgra8888,SKAlphaType.Opaque);
                var image=new SKBitmap();
                if(image.InstallPixels(info,frame.Pixels,info.RowBytes,static(_,h)=>DeleteObject((IntPtr)h),frame.Bitmap))return image;
                image.Dispose();return null;
            }
            var normal=Read(1,IntPtr.Zero)??throw new IOException(CaptureText(
                "Окно не поддерживает отдельный захват. Используйте захват области.",
                "Window capture unavailable. Use region capture.","Fensteraufnahme nicht verfügbar.",
                "Captura de ventana no disponible.","Capture de fenêtre indisponible.","窗口截图不可用。"));
            try{dense=high?Read(2,normal.GetPixels()):null;return normal;}
            catch{normal.Dispose();throw;}
        }
        public static Screenshot WindowCamera(bool hdr){
            return new Screenshot{HDRScreenshotColorCorrection=hdr,
                CaptureCursor=Flag("Cursor"),CaptureShadow=Flag("Shadow"),ShadowOffset=100};
        }
        public SKBitmap CaptureWindow(IntPtr window){
            var camera=WindowCamera(NeedsHdr(CaptureHelpers.GetWindowRectangle(window)));
            return camera.CaptureWindow(window);
        }
    }
}
