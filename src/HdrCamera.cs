using System;
using System.Drawing;
using System.Runtime.InteropServices;
using ShareX.HelpersLib;
using ShareX.ScreenCaptureLib;
using SkiaSharp;

internal static partial class LiteCapture {
    // Decide once per request. A region capture uses one desktop image before
    // the selection exists. Never splice frames from different instants.
    sealed unsafe class HdrCamera {
        [StructLayout(LayoutKind.Explicit,Size=72)] struct DisplayPath {
            [FieldOffset(12)] public uint SourceMode;
            [FieldOffset(20)] public long TargetAdapter;
            [FieldOffset(28)] public uint Target;
        }
        [StructLayout(LayoutKind.Explicit,Size=64)] struct DisplayMode {
            [FieldOffset(0)] public uint Kind;
            [FieldOffset(16)] public int Width;
            [FieldOffset(20)] public int Height;
            [FieldOffset(28)] public int X;
            [FieldOffset(32)] public int Y;
        }
        [StructLayout(LayoutKind.Explicit,Size=420)] struct DisplayRequest {
            [FieldOffset(0)] public uint Type;
            [FieldOffset(4)] public uint Size;
            [FieldOffset(8)] public long Adapter;
            [FieldOffset(16)] public uint Target;
            [FieldOffset(20)] public uint Flags;
            [FieldOffset(32)] public uint ActiveMode;
            [FieldOffset(164)] public fixed char DevicePath[128];
        }
        [DllImport("user32.dll")] static extern int GetDisplayConfigBufferSizes(uint flags,out uint paths,out uint modes);
        [DllImport("user32.dll")] static extern int QueryDisplayConfig(uint flags,ref uint paths,DisplayPath* p,ref uint modes,DisplayMode* m,IntPtr topology);
        [DllImport("user32.dll")] static extern int DisplayConfigGetDeviceInfo(DisplayRequest* request);
        static bool MayNeedCorrection(DisplayPath path){
            var q=new DisplayRequest{Adapter=path.TargetAdapter,Target=path.Target,Type=15,Size=36};
            if(DisplayConfigGetDeviceInfo(&q)==0)return q.ActiveMode>=2;
            // Legacy advanced color cannot always distinguish WCG from HDR.
            q.Type=9;q.Size=32;
            return DisplayConfigGetDeviceInfo(&q)!=0||(q.Flags&2)!=0;
        }
        static int Override(DisplayPath path,string rules,int fallback){
            if(rules.Length==0||rules.Length>12*19||rules.Length%19!=0)return fallback;
            var q=new DisplayRequest{Adapter=path.TargetAdapter,Target=path.Target,Type=2,Size=420};
            if(DisplayConfigGetDeviceInfo(&q)!=0||q.DevicePath[0]==0)return fallback;
            ulong key=14695981039346656037UL;
            for(int i=0;i<128&&q.DevicePath[i]!=0;i++)key=unchecked((key^q.DevicePath[i])*1099511628211UL);
            var id=key.ToString("X16");
            for(int i=0;i<rules.Length;i+=19)
                if(string.CompareOrdinal(rules,i,id,0,16)==0&&rules[i+16]==':'&&rules[i+18]==','&&rules[i+17] is >= '0' and <= '2')
                    return rules[i+17]-'0';
            return fallback;
        }
        // Detection failures deliberately ask the existing ShareX HDR detector.
        static bool Resolve(Rectangle bounds,string rules,int mode){
            if(mode==1&&rules.Length==0)return true;
            const uint active=2;
            if(GetDisplayConfigBufferSizes(active,out var n,out var m)!=0||n==0||n>64||m==0||m>256)return true;
            DisplayPath* paths=stackalloc DisplayPath[(int)n];
            DisplayMode* modes=stackalloc DisplayMode[(int)m];
            if(QueryDisplayConfig(active,ref n,paths,ref m,modes,IntPtr.Zero)!=0)return true;
            int count=0,index=-1;
            for(int i=0;i<n;i++){
                uint k=paths[i].SourceMode;
                if(k>=m||modes[k].Kind!=1)return true;
                var d=modes[k];
                if(!bounds.IsEmpty&&!bounds.IntersectsWith(new Rectangle(d.X,d.Y,d.Width,d.Height)))continue;
                count++;index=i;
            }
            if(count==0)return true;
            if(count==1){
                mode=Override(paths[index],rules,mode);
                return mode==1||(mode==0&&MayNeedCorrection(paths[index]));
            }
            if(mode==1)return true;
            for(int i=0;i<n;i++)if(MayNeedCorrection(paths[i]))return true;
            return false;
        }
        public bool HDRScreenshotColorCorrection=>Flag("HDR");
        Screenshot For(Rectangle bounds){
            bool enabled=HDRScreenshotColorCorrection;
            if(enabled&&(!testing||mode=="--surface-test")){
                try{enabled=Resolve(bounds,Pref("HDRRules",""),Flag("HDRForce",false)?1:0);}
                catch(EntryPointNotFoundException){enabled=true;}
            }
            return new Screenshot{HDRScreenshotColorCorrection=enabled,CaptureCursor=Flag("Cursor"),CaptureShadow=Flag("Shadow"),ShadowOffset=100};
        }
        [DllImport("user32.dll")] static extern int GetSystemMetrics(int index);
        [DllImport("user32.dll")] static extern bool GetCursorPos(out Point point);
        [DllImport("user32.dll")] static extern IntPtr MonitorFromPoint(Point point,uint flags);
        [StructLayout(LayoutKind.Sequential)] struct MonitorInfo {
            public uint Size;
            public int Left,Top,Right,Bottom,WorkLeft,WorkTop,WorkRight,WorkBottom;
            public uint Flags;
        }
        [DllImport("user32.dll")] static extern bool GetMonitorInfoW(IntPtr monitor,ref MonitorInfo info);
        // Match the per-monitor-aware native selection window, including negative origins.
        public static Rectangle DesktopBounds(Rectangle expected=default){
            const int XVirtual=76,YVirtual=77,WidthVirtual=78,HeightVirtual=79;
            var area=new Rectangle(GetSystemMetrics(XVirtual),GetSystemMetrics(YVirtual),
                GetSystemMetrics(WidthVirtual),GetSystemMetrics(HeightVirtual));
            if(area.Width>0&&area.Height>0&&(expected.IsEmpty||area==expected))return area;
            return CaptureHelpers.GetScreenBounds();
        }
        public static Rectangle ActiveBounds(){
            const uint Nearest=2;
            var info=new MonitorInfo{Size=(uint)sizeof(MonitorInfo)};
            if(GetCursorPos(out var cursor)&&GetMonitorInfoW(MonitorFromPoint(cursor,Nearest),ref info)
               &&info.Right>info.Left&&info.Bottom>info.Top)
            {
                var monitor=Rectangle.FromLTRB(info.Left,info.Top,info.Right,info.Bottom);
                if(DesktopBounds().Contains(monitor))return monitor;
            }
            return CaptureHelpers.GetActiveScreenBounds();
        }
        public SKBitmap CaptureFullscreen(Rectangle area,bool hidePointer=false)=>CaptureBounded(area,Rectangle.Empty,hidePointer);
        public SKBitmap CaptureArea(Rectangle area,bool hidePointer=false)=>CaptureBounded(area,area,hidePointer);
        SKBitmap CaptureBounded(Rectangle area,Rectangle forHdr,bool hidePointer=false){
            var camera=For(forHdr);
            if(hidePointer)camera.CaptureCursor=false;
            // The caller already validated desktop bounds. ShareX would otherwise
            // start its desktop UI service to intersect this with the same bounds again.
            // Windows may extend off-screen, so CaptureWindow keeps the default clipping.
            camera.RemoveOutsideScreenArea=false;
            return camera.CaptureRectangle(area);
        }
        public SKBitmap CaptureWindow(IntPtr window)=>For(CaptureHelpers.GetWindowRectangle(window)).CaptureWindow(window);
        public SKBitmap CaptureActiveMonitor(){
            var bounds=ActiveBounds();
            return CaptureBounded(bounds,bounds);
        }
    }
}
