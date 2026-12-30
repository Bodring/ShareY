using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private static bool TransparentEffects {
        get{
            if(SystemInformation.HighContrast)return false;
            try{
                using(var key=Microsoft.Win32.Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize"))
                    return !(key?.GetValue("EnableTransparency") is int enabled)||enabled!=0;
            }catch(UnauthorizedAccessException){}catch(System.Security.SecurityException){}catch(IOException){}
            return true;
        }
    }
    private sealed partial class BufferDC {
        // Only our opaque, owned dialog backdrop exposes a writable DIB.
        // The native call completes both passes before GDI can reuse it.
        [DllImport("ShareY.Core.dll",ExactSpelling=true)] private static extern IntPtr PV_ModalSurface(int width,int height);
        [DllImport("ShareY.Core.dll",ExactSpelling=true)] private static extern bool PV_BlurBackdrop(IntPtr bitmap,int radius);
        internal readonly bool modal;
        internal bool Blur(int radius)=>modal&&PV_BlurBackdrop(bmp,radius);
        private static void Tint(Graphics g,Rectangle bounds,Color shade){
            // A fixed, monochrome grain prevents banding without sparkling on
            // activation, hover, or moving a slider in front of the backdrop.
            const int n=128;
            using(var tile=new Bitmap(n,n,PixelFormat.Format32bppArgb)){
                var bits=tile.LockBits(new Rectangle(0,0,n,n),ImageLockMode.WriteOnly,PixelFormat.Format32bppArgb);
                try{
                    var random=new Random(711);var row=new int[n];
                    for(int y=0;y<n;y++){
                        for(int x=0;x<n;x++){
                            int k=random.Next(6)-random.Next(6);
                            row[x]=Color.FromArgb(shade.A,shade.R+k,shade.G+k,shade.B+k).ToArgb();
                        }
                        Marshal.Copy(row,0,IntPtr.Add(bits.Scan0,y*bits.Stride),n);
                    }
                }finally{tile.UnlockBits(bits);}
                using(var brush=new TextureBrush(tile))g.FillRectangle(brush,bounds);
            }
        }
#if PREVIEW_TEST
        internal bool blurred;
        internal long lastPass,blurTime;
        internal int passes;
#endif
        internal void Backdrop(Shell host){
#if PREVIEW_TEST
            var watch=System.Diagnostics.Stopwatch.StartNew();
#endif
            const int blurRadius=6;
            bool soft=TransparentEffects&&Blur(Math.Max(1,(int)Math.Round(blurRadius*host.baseScale)));
#if PREVIEW_TEST
            blurTime=watch.ElapsedMilliseconds;
#endif
            bool light=host.c.light;
            using(var g=Begin()){
                g.CompositingQuality=CompositingQuality.HighSpeed;
                var area=new Rectangle(Point.Empty,Size);
                if(soft)Tint(g,area,light?Color.FromArgb(92,32,35,50):Color.FromArgb(132,7,8,16));
                else using(var shade=new SolidBrush(Color.FromArgb(light?114:164,5,6,12)))g.FillRectangle(shade,area);
                var sheet=host.modalSheet;
                if(sheet!=null&&!sheet.IsDisposed&&!SystemInformation.HighContrast){
                    var r=new Rectangle(host.PointToClient(sheet.Location),sheet.Size);
                    int corner=DialogCorner(host.c,host.scale);
                    // The opaque sheet covers this area. Only draw the penumbra.
                    if(r.Width>corner*2&&r.Height>corner*2)g.ExcludeClip(Rectangle.Inflate(r,-corner,-corner));
                    g.SmoothingMode=SmoothingMode.AntiAlias;
                    for(int step=18;step>0;step--){
                        var box=Rectangle.Inflate(r,host.Px(step),host.Px(step));
                        box.Offset(0,host.Px(step*.42));
                        using(var path=Rounded(box,corner+host.Px(step)))
                        using(var layer=new SolidBrush(Color.FromArgb((light?3:5)*(21-step)/10,0,0,6)))
                            g.FillPath(layer,path);
                    }
                }
            }
#if PREVIEW_TEST
            blurred=soft;lastPass=watch.ElapsedMilliseconds;passes++;
#endif
        }
    }
 }
}
