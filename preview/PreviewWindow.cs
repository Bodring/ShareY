using System;
using System.Drawing;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using SkiaSharp;

internal static partial class LiteCapture {
    [DllImport("user32.dll",CharSet=CharSet.Unicode,ExactSpelling=true)]
    static extern int GetWindowTextW(IntPtr hwnd,StringBuilder title,int capacity);
    static string ProcessName(IntPtr h){
        try{
            var title=new StringBuilder(512);
            if(h==IntPtr.Zero||GetWindowTextW(h,title,title.Capacity)==0||string.IsNullOrWhiteSpace(title.ToString())||
               GetWindowThreadProcessId(h,out uint pid)==0||pid==0)return null;
            using var process=Process.GetProcessById((int)pid);
            return process.ProcessName;
        }catch{return null;}
    }
    sealed partial class HdrCamera {
        [StructLayout(LayoutKind.Sequential)]
        struct WindowSource {
            internal Box Area;
            internal uint Pid;
        }
        [DllImport(Library,ExactSpelling=true)]
        static extern int screenWindowSource(IntPtr window,out WindowSource source);
        static IOException UnavailableWindow()=>new IOException(CaptureText(
            "Окно недоступно или изменилось. Повторите снимок.","Window unavailable or changed. Try again.",
            "Fenster nicht verfügbar oder geändert. Erneut versuchen.","La ventana ha cambiado o no está disponible. Inténtelo de nuevo.",
            "La fenêtre a changé ou est indisponible. Réessayez.","窗口不可用或已更改。请重试。"));
        public SKBitmap CaptureWindow(IntPtr window){
            if(screenWindowSource(window,out var before)!=0)throw UnavailableWindow();
            // CaptureWindow used the desktop composite. ShadowOffset applies
            // only to a transparent capture and must never expose adjacent pixels.
            Rectangle area=before.Area.Bounds;
            var frame=CaptureArea(area);
            try{
                if(screenWindowSource(window,out var after)!=0||before.Pid!=after.Pid||after.Area.Bounds!=area)
                    throw UnavailableWindow();
                return frame;
            }catch{frame.Dispose();throw;}
        }
    }
}
