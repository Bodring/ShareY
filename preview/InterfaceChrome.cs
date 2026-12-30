using System;
using System.IO;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private static Color RGB(int hex)=>Color.FromArgb(255,(hex>>16)&255,(hex>>8)&255,hex&255);
    private static Color Blend(Color a,Color b,double t)=>Color.FromArgb(
        (int)Math.Round(a.R+(b.R-a.R)*t),(int)Math.Round(a.G+(b.G-a.G)*t),(int)Math.Round(a.B+(b.B-a.B)*t));
    internal sealed class Palette {
        internal Color frame,paper,card,button,line,ink,sub,muted,accent,active,hover,field,onAccent;
        internal bool light;
        internal InterfaceValues Metrics=InterfaceValues.Default;
        internal double Zoom=1;
        internal Font ActionFace;
        internal Palette Copy()=> (Palette)MemberwiseClone();
        internal Pen OutlinePen(Color ink,double zoom,bool divider=false,bool popupLine=false){
            double original=popupLine?1:divider?Math.Max(1,zoom):Math.Max(1,Math.Round(zoom));
            if(Metrics.Original)return new Pen(ink,(float)original);
            double width=original*Metrics.Factor(divider?"divider":"stroke");
            double alpha=Metrics.Factor(divider?"separators":"contrast");
            if(width<=0||alpha<=0)return null;
            if(alpha>1)ink=Blend(ink,this.ink,(alpha-1)*.32);
            if(width<1||alpha<1)ink=Color.FromArgb((int)Math.Round(ink.A*Math.Min(1,width)*Math.Min(1,alpha)),ink);
            return new Pen(ink,(float)Math.Max(1,width));
        }
        internal Palette(Color bg,Color text,Color brand,bool day,bool linear){
            light=day;ink=text;accent=brand;
            frame=Blend(bg,text,.012);paper=Blend(bg,text,.045);card=Blend(bg,text,.08);
            button=Blend(bg,text,.095);field=Blend(bg,text,.06);
            line=Blend(bg,text,.15);sub=Blend(text,bg,.27);muted=Blend(text,bg,.52);
            active=Blend(frame,brand,day?.18:.14);hover=Blend(button,text,.065);
            onAccent=brand.GetBrightness()>.57?RGB(0x101122):Color.White;
            if(linear&&!day){
                frame=RGB(0x121319);paper=RGB(0x191a22);card=RGB(0x20212b);
                button=RGB(0x252630);field=RGB(0x1d1e26);line=RGB(0x30313d);
                active=RGB(0x25273a);sub=RGB(0xb1b5cf);ink=RGB(0xf2f2f8);
            }
        }
    }
    private static Rectangle R(int x,int y,int w,int h)=>new Rectangle(x,y,Math.Max(0,w),Math.Max(0,h));
    private const TextFormatFlags StyleText=TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding|TextFormatFlags.SingleLine|TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis|TextFormatFlags.PreserveGraphicsClipping;
    // All callers pass full device bounds. The stroke runs through the
    // first and last pixel centres, including in a child control's client.
    private static GraphicsPath Rounded(Rectangle r,int radius){
        r.Width=Math.Max(0,r.Width-1);r.Height=Math.Max(0,r.Height-1);
        var p=new GraphicsPath();int d=Math.Min(2*radius,Math.Min(r.Width,r.Height));
        if(d<2){p.AddRectangle(r);return p;}
        p.AddArc(r.X,r.Y,d,d,180,90);p.AddArc(r.Right-d,r.Y,d,d,270,90);
        p.AddArc(r.Right-d,r.Bottom-d,d,d,0,90);p.AddArc(r.X,r.Bottom-d,d,d,90,90);
        p.CloseFigure();return p;
    }
    [DllImport("dwmapi.dll")] private static extern int DwmSetWindowAttribute(IntPtr h,int key,ref int value,int size);
    private static void StyleWindow(IntPtr hwnd,bool light){
        int dark=light?0:1,round=2,customBorder=-2;
        DwmSetWindowAttribute(hwnd,20,ref dark,sizeof(int));
        DwmSetWindowAttribute(hwnd,33,ref round,sizeof(int));
        DwmSetWindowAttribute(hwnd,34,ref customBorder,sizeof(int));
    }
    private static void StyleDialog(Form window,Palette theme){
        window.HandleCreated+=(s,e)=>StyleWindow(window.Handle,theme.light);
    }
    private static bool SystemDay {
        get{
            try{
                using(var key=Microsoft.Win32.Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize")){
                    if(key?.GetValue("AppsUseLightTheme") is int apps&&(apps==0||apps==1))return apps==1;
                    if(key?.GetValue("SystemUsesLightTheme") is int system&&(system==0||system==1))return system==1;
                }
            }catch(UnauthorizedAccessException){}catch(System.Security.SecurityException){}catch(IOException){}
            return true;
        }
    }
    private static void TunePalette(Palette palette){
        var ui=palette.Metrics;
        if(ui.Original)return;
        Color Adjust(Color original,Color backdrop,double f)=>f<=1?
            Blend(backdrop,original,f):Blend(original,palette.ink,(f-1)*.23);
        palette.card=Adjust(palette.card,palette.paper,ui.Factor("lift"));
        palette.sub=Adjust(palette.sub,palette.paper,ui.Factor("dim"));
        palette.muted=Adjust(palette.muted,palette.paper,ui.Factor("dim"));
    }
 }
}
