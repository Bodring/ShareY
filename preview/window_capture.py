"""Prepare the Preview worker without the legacy ShareX/Avalonia window camera."""
from pathlib import Path
import shutil

# Exact names only. Remove matching satellites with their parent assemblies,
# keeping WinForms translations, the standalone Skia renderer and all notices.
_legacy = frozenset(name.casefold() for name in """
av_libglesv2 Avalonia.Base Avalonia.Controls.ColorPicker Avalonia.Controls
Avalonia.Desktop Avalonia.Dialogs Avalonia.Fonts.Inter Avalonia.HarfBuzz
Avalonia.Markup Avalonia.Markup.Xaml Avalonia.Metal Avalonia.MicroCom
Avalonia.OpenGL Avalonia.Remote.Protocol Avalonia.Skia Avalonia.Themes.Fluent
Avalonia.Vulkan Avalonia.Win32.Automation Avalonia.Win32 Avalonia.Win32.Interoperability
HarfBuzzSharp libHarfBuzzSharp MicroCom.Runtime Newtonsoft.Json ShareX.Avalonia
ShareX.HelpersLib ShareX.Icons ShareX.ScreenCaptureLib SharpGen.Runtime.COM
SharpGen.Runtime Vortice.Direct2D1 Vortice.Direct3D11 Vortice.DirectX Vortice.DXGI
Vortice.Mathematics
""".split())

def legacy_component(name):
    name=name.casefold()
    return name.endswith('.dll') and name[:-4].removesuffix('.resources') in _legacy

def prepare_window_capture(src,patch):
    here=Path(__file__).resolve().parent
    for name in ['PreviewWindow.cpp','PreviewWindow.cs']:
        shutil.copy2(here/name,src/name)

    helpers='using ShareX.HelpersLib;\n'
    patch('CaptureSession.cs',(helpers,''))
    patch('HdrCamera.cs',(helpers,''),('using ShareX.ScreenCaptureLib;\n',''),
          ('sealed class HdrCamera {','sealed partial class HdrCamera {'),
          ('return CaptureHelpers.GetScreenBounds();','return System.Windows.Forms.SystemInformation.VirtualScreen;'),
          ('''        public static Screenshot WindowCamera(bool hdr){
            return new Screenshot{HDRScreenshotColorCorrection=hdr,
                CaptureCursor=Flag("Cursor"),CaptureShadow=Flag("Shadow"),ShadowOffset=100};
        }
        public SKBitmap CaptureWindow(IntPtr window){
            var camera=WindowCamera(NeedsHdr(CaptureHelpers.GetWindowRectangle(window)));
            return camera.CaptureWindow(window);
        }''',''))
    patch('LiteCapture.cs',(helpers,''),
          ('''    static string ProcessName(IntPtr h){
        try { var win=new ShareX.HelpersLib.WindowInfo(h); return string.IsNullOrWhiteSpace(win.Text)?null:win.ProcessName; } catch {return null;}
    }''',''),
          ('CaptureHelpers.GetScreenBounds()','System.Windows.Forms.SystemInformation.VirtualScreen'),
          ('CaptureHelpers.GetActiveScreenBounds()','System.Windows.Forms.Screen.FromPoint(System.Windows.Forms.Cursor.Position).Bounds'),
          ('Native and ShareX screen bounds OK','Native and WinForms screen bounds OK'),
          ('Exercise the old path too. It remains necessary for window capture.','Exercise the independent fallback too.'))
    patch('compile-engine.ps1',("'ShareX.ScreenCaptureLib','ShareX.HelpersLib',",''),
          (r'"$PSScriptRoot\HdrCamera.cs"',r'"$PSScriptRoot\HdrCamera.cs" "$PSScriptRoot\PreviewWindow.cs"'))
    patch('build.ps1',('ScreenCapture.cpp -luser32 -lgdi32','ScreenCapture.cpp PreviewWindow.cpp -luser32 -lgdi32 -ldwmapi'),
          ("'ShareX.ScreenCaptureLib.dll',",''))
    (src/'capture-libraries.txt').write_text('SkiaSharp.dll\nlibSkiaSharp.dll\n','ascii')

    # The standalone test-window.ps1 drives all eight combinations on a memory
    # surface. Keep the session fixture independent of real windows as well.
    patch('tests/CaptureChecks.cs',
          (r'Shadow={shadow}\r\n"',r'Shadow={shadow}\r\nHDR={(hdr?1:0)}\r\n"'),
          ('''                    var camera=HdrCamera.WindowCamera(hdr);
                    Check(camera.CaptureCursor==(cursor==1)&&camera.CaptureShadow==(shadow==1)&&camera.ShadowOffset==100&&
                        camera.HDRScreenshotColorCorrection==hdr,"independent window capture options");''',
           '''                    try{using var image=Camera().CaptureWindow(IntPtr.Zero);throw new Exception("Empty window handle accepted");}
                    catch(IOException){}'''),
          ('window camera, 8 cursor, shadow and HDR combinations from isolated settings OK',
           'window capture, invalid handle rejected with all 8 combinations OK'))
