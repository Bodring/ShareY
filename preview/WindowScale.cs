using System;
using System.Drawing;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private int requestedZoom=100;
    private Rectangle? trialBounds;
    private bool sizingZoom;
    private void SetWindowZoom(int percent,string mode){
        if(percent<75||percent>200||closing)return;
        if(mode=="trial"&&percent!=requestedZoom&&!trialBounds.HasValue&&WindowState==FormWindowState.Normal)
            trialBounds=Bounds;
        bool restore=mode=="cancel"&&trialBounds.HasValue&&WindowState==FormWindowState.Normal;
        requestedZoom=percent;
        SetMinimum();
        if(restore){
            var rect=trialBounds.Value;
            if(Screen.FromRectangle(rect).WorkingArea.Contains(rect))Bounds=rect;
        }
        if(mode!="trial")trialBounds=null;
    }
    private double scale=1;
    private void SetMinimum(){
        if(sizingZoom||!IsHandleCreated||closing)return;
        sizingZoom=true;
        try{
            var area=Screen.FromHandle(Handle).WorkingArea;
            double fit=Math.Min((double)area.Width/ScalePx(590),(double)area.Height/ScalePx(440));
            double zoom=Math.Max(.75,Math.Min(requestedZoom/100.0,Math.Floor(fit*100)/100));
            Size limit=new Size(Math.Min(area.Width,(int)Math.Ceiling(ScalePx(590)*Math.Max(zoom,1))),
                                Math.Min(area.Height,(int)Math.Ceiling(ScalePx(474)*Math.Max(zoom,1))));
            bool adjust=WindowState==FormWindowState.Normal&&(Width<limit.Width||Height<limit.Height);
            MinimumSize=limit;
            if(adjust){
                var p=Location;
                p.X=Math.Max(area.Left,Math.Min(area.Right-Width,p.X));
                p.Y=Math.Max(area.Top,Math.Min(area.Bottom-Height,p.Y));
                Location=p;
            }
            baseScale=zoom*GetDpiForWindow(Handle)/96d;
            double density=ui?.Density??1;
            if(c!=null)c.Zoom=baseScale;
            if(ui!=null)desktopText.Tracking=ui["tracking"]*baseScale;
            // Density changes the workspace inside the current window. It
            // must not resize that window or silently shrink the chosen font.
            if(density>1){
                double available=Math.Min(ClientSize.Width/590d,ClientSize.Height/440d);
                density=Math.Max(1,Math.Min(density,available/baseScale));
            }
            double next=baseScale*density;
            if(Math.Abs(scale-next)>.0005){
                scale=next;
                if(ready){ResetDrawing();LayoutSearch();Invalidate();}
            }
        }finally{sizingZoom=false;}
    }
 }
}
