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
    private static double Contrast(Color a,Color b){
        double Luminance(Color col){
            double Channel(double n)=>n<=.04045?n/12.92:Math.Pow((n+.055)/1.055,2.4);
            return .2126*Channel(col.R/255d)+.7152*Channel(col.G/255d)+.0722*Channel(col.B/255d);
        }
        double x=Luminance(a),y=Luminance(b);
        return (Math.Max(x,y)+.05)/(Math.Min(x,y)+.05);
    }
    private static Color ReadableInk(Color paper,Color ink,double minimum=4.5,Color? second=null){
        // Keep a shared thumb legible on both of its possible backgrounds.
        double Ratio(Color candidate){
            double ratio=Contrast(paper,candidate);
            return second.HasValue?Math.Min(ratio,Contrast(second.Value,candidate)):ratio;
        }
        if(Ratio(ink)>=minimum)return ink;
        // Pick the closest mix on a straight line towards the more legible endpoint.
        var end=Ratio(Color.White)>Ratio(Color.Black)?Color.White:Color.Black;
        int lo=0,hi=255;
        while(lo+1<hi){
            int mid=(lo+hi)/2;
            if(Ratio(Blend(ink,end,mid/255d))>=minimum)hi=mid;
            else lo=mid;
        }
        return Blend(ink,end,hi/255d);
    }
    // An inset keyboard cue remains distinct from selection and the optional
    // decorative outline. Contrast is measured against the actual hover fill.
    private static void DrawButtonFocus(Graphics g,Rectangle bounds,int radius,double scale,Color fill,Color ink){
        int pad=Math.Min((int)Math.Round(2*scale),(Math.Min(bounds.Width,bounds.Height)-2)/2);
        using(var path=Rounded(Rectangle.Inflate(bounds,-pad,-pad),InterfaceValues.InsetRadius(radius,pad)))
        using(var pen=new Pen(ReadableInk(fill,ink),Math.Max(2,(int)Math.Round(scale))))g.DrawPath(pen,path);
    }
    internal sealed class Palette {
        internal Color frame,paper,card,button,line,ink,sub,muted,accent,active,hover,field,onAccent;
        internal readonly Color accentText,nav,navInk;
        internal Color offTrack,offHover,offEdge,offThumb,onThumb,rangeTrack,rangeAccent,disabledTrack,disabledFill;
        internal Color navSub;
        internal readonly bool LightPaper;
        internal Color TargetSurface=>LightPaper?card:button;
        // The title bar is darker than the page. Use the same background for
        // the owner-drawn field and the child edit control, including on hover.
        internal Color SearchSurface=>LightPaper?Color.White:this.field;
        internal Color SearchEdge(bool focused,bool hot)=>focused?(LightPaper?accentText:accent):
            LightPaper?Blend(paper,ink,hot?.40:.26):line;
        internal Color SegmentTrack=>LightPaper?this.field:frame;
        internal Color SegmentChoice=>LightPaper?button:active;
        internal Color ControlEdge=>LightPaper?sub:muted;
        // Blend once per palette, never per row. Off, on and locked controls
        // share one hue but keep different thumb positions and fill strengths.
        // Match captureSwitch and captureSlider in CaptureStyle.h.
        internal void ResolveControls(){
            var tone=ReadableInk(paper,accent,3);
            offTrack=Blend(paper,tone,.16);
            offHover=Blend(paper,tone,.24);
            offEdge=Blend(paper,tone,.38);
            offThumb=ReadableInk(offTrack,Blend(paper,tone,.84),3,offHover);
            onThumb=ReadableInk(accent,onAccent,3,HoverFill(accent,ink,.15));
            rangeTrack=Blend(paper,tone,.25);
            rangeAccent=ReadableInk(rangeTrack,tone,3,paper);
            disabledTrack=Blend(paper,tone,.12);
            disabledFill=Blend(paper,tone,.58);
        }
        internal Color LightCard(int lift)=>LightOffset(paper,(lift*3+50)/100);
        internal Color HoverFill(Color fill,Color towards,double amount){
            if(!LightPaper)return Blend(fill,towards,amount);
            // Never wash out a primary label by mixing its own colour into its fill.
            if(fill==accent)return Blend(fill,onAccent.GetBrightness()>.5?Color.Black:Color.White,amount);
            var value=Blend(fill,towards,amount*.55);
            return Contrast(value,ink)<4.5||Contrast(value,sub)<4.5?Blend(fill,Color.White,amount):value;
        }
        internal Color AreaHighlight(bool tint)=>LightPaper?(tint?active:HoverFill(card,ink,.05)):
            Blend(card,tint?accent:ink,tint?.13:.025);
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
            onAccent=brand.GetBrightness()>.57?RGB(0x101122):Color.White;
            // Use a light scale only with actual light paper. Keep the hue of
            // cream and coloured themes across the rail, content and rows.
            if(day&&299*(bg.R-text.R)+587*(bg.G-text.G)+114*(bg.B-text.B)>0){
                LightPaper=true;
                int peak=Math.Max(bg.R,Math.Max(bg.G,bg.B));
                paper=LightOffset(bg,Math.Min(0,251-peak));
                frame=LightOffset(paper,-6);
                card=LightCard(100);
                button=Blend(paper,Color.White,.72);
                field=Blend(paper,ink,.062);
                line=Blend(paper,ink,.145);
                nav=Blend(frame,ink,.075);
                navInk=ReadableInk(nav,ink);
                active=Blend(paper,brand,.072);
                if(Contrast(active,ink)<4.5)active=Blend(paper,brand,.045);
                onAccent=ReadableInk(accent,onAccent);
                Color background=Contrast(active,Color.Black)<Contrast(frame,Color.Black)?active:frame;
                if(Contrast(field,Color.Black)<Contrast(background,Color.Black))background=field;
                accentText=ReadableInk(background,accent);
                sub=ReadableInk(background,Blend(text,paper,.285));
                navSub=ReadableInk(nav,sub);
                muted=Blend(text,paper,.48);
                hover=HoverFill(button,ink,.07);
                ResolveControls();
                return;
            }
            frame=Blend(bg,text,.012);paper=Blend(bg,text,.045);card=Blend(bg,text,.08);
            button=Blend(bg,text,.095);field=Blend(bg,text,.06);
            line=Blend(bg,text,.15);sub=Blend(text,bg,.27);muted=Blend(text,bg,.52);
            active=Blend(frame,brand,day?.18:.14);hover=Blend(button,text,.065);
            if(linear&&!day){
                frame=RGB(0x121319);paper=RGB(0x191a22);card=RGB(0x20212b);
                button=RGB(0x252630);field=RGB(0x1d1e26);line=RGB(0x30313d);
                active=RGB(0x25273a);sub=RGB(0xb1b5cf);ink=RGB(0xf2f2f8);
            }
            nav=active;navInk=ink;navSub=sub;accentText=accent;
            ResolveControls();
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
    // Same channel offset and headroom as PreviewPanelPalette.h.
    private static Color LightOffset(Color bg,int offset){
        int Channel(int a)=>Math.Max(0,Math.Min(255,a+offset));
        return Color.FromArgb(Channel(bg.R),Channel(bg.G),Channel(bg.B));
    }
    private static void TunePalette(Palette palette){
        var ui=palette.Metrics;
        bool day=palette.LightPaper;
        if(ui.Original&&!day)return;
        Color Adjust(Color original,Color backdrop,double f)=>f<=1?
            Blend(backdrop,original,f):Blend(original,palette.ink,(f-1)*.23);
        palette.card=day?palette.LightCard(ui.Int("lift")):Adjust(palette.card,palette.paper,ui.Factor("lift"));
        // The shipped M1 preset sets dim to 80%. Use the tested contrast as
        // its starting point while preserving deliberate user adjustments.
        double dim=ui.Factor("dim")/(day?.8:1);
        palette.sub=Adjust(palette.sub,palette.paper,dim);
        palette.navSub=!day?palette.sub:dim<=1?Blend(palette.nav,palette.navSub,dim):
            Blend(palette.navSub,palette.navInk,(dim-1)*.23);
        palette.muted=Adjust(palette.muted,palette.paper,ui.Factor("dim"));
    }
 }
}
