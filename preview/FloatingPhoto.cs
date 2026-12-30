using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Collections.Generic;
using System.Threading.Tasks;
using System.Windows.Forms;
namespace ShareYPreview {
 // A floating reference is a detached bitmap. The original file stays unlocked.
 internal sealed partial class Shell {
 private sealed class FloatingPhoto:Form {
    readonly Shell host;
    private double Factor=>(IsHandleCreated?GetDpiForWindow(Handle)/96d*host.requestedZoom/100d:host.baseScale)*host.ui.Density;
    private int S(double n)=>(int)Math.Round(n*Factor);
    readonly Bitmap photo;
    double zoom;
    private double Fit(Rectangle work)=>Math.Min(1,Math.Min(work.Width*.36/photo.Width,work.Height*.48/photo.Height));
    bool over,dragging;
    Point start,previous;
    private Rectangle Dismiss{
        get{
            int size=Math.Min(S(Math.Min(32,host.ui.ControlHeight)),Math.Min(ClientSize.Width,ClientSize.Height)-4);
            int pad=Math.Min(S(6),(Math.Min(ClientSize.Width,ClientSize.Height)-size)/2);
            return R(ClientSize.Width-size-pad,pad,size,size);
        }
    }
    internal FloatingPhoto(Shell owner,Bitmap bitmap,string name,Rectangle work,int offset){
        host=owner;StyleDialog(this,owner.c);
        photo=bitmap;Text=name+" — "+Program.Caption;
        AutoScaleMode=AutoScaleMode.None;FormBorderStyle=FormBorderStyle.None;
        ShowInTaskbar=false;TopMost=true;DoubleBuffered=true;KeyPreview=true;
        StartPosition=FormStartPosition.Manual;BackColor=host.c.frame;
        AccessibleName=Text;AccessibleDescription=host.T("Перетаскивайте снимок мышью. Колесо меняет размер. Esc закрывает.");
        var p=new Point(work.Right-S(28+offset),work.Top+S(28+offset));
        Adjust(Fit(work),p,1,0,work);
    }
    private void Adjust(double size,Point origin,double relativeX,double relativeY,Rectangle work){
        var cap=Math.Min(work.Width*.96/photo.Width,work.Height*.96/photo.Height);
        zoom=Math.Min(cap,Math.Max(Math.Min(1,80.0/Math.Max(photo.Width,photo.Height)),size));
        var width=Math.Min(work.Width,Math.Max(72,(int)Math.Round(photo.Width*zoom)+2));
        var height=Math.Min(work.Height,Math.Max(42,(int)Math.Round(photo.Height*zoom)+2));
        Bounds=new Rectangle(Math.Max(work.Left,Math.Min(work.Right-width,origin.X-(int)(width*relativeX))),
            Math.Max(work.Top,Math.Min(work.Bottom-height,origin.Y-(int)(height*relativeY))),width,height);
        Invalidate();
    }
    protected override void OnPaint(PaintEventArgs e){
        var g=e.Graphics;int w=Math.Max(1,(int)Math.Round(photo.Width*zoom)),h=Math.Max(1,(int)Math.Round(photo.Height*zoom));
        g.InterpolationMode=zoom>=1?InterpolationMode.NearestNeighbor:InterpolationMode.HighQualityBicubic;
        g.PixelOffsetMode=PixelOffsetMode.Half;
        g.DrawImage(photo,new Rectangle((ClientSize.Width-w)/2,(ClientSize.Height-h)/2,w,h),0,0,photo.Width,photo.Height,GraphicsUnit.Pixel);
        var palette=host.c;
        using(var outline=palette.OutlinePen(palette.line,Factor))
            if(outline!=null)g.DrawRectangle(outline,0,0,Width-1,Height-1);
        if(!over||dragging)return;
        g.SmoothingMode=SmoothingMode.AntiAlias;var r=Dismiss;
        using(var shape=Rounded(r,host.ui.ButtonRadius(r.Width,r.Height,host.ui.ControlRadius(Factor))))
        using(var brush=new SolidBrush(Color.FromArgb(228,palette.paper)))g.FillPath(brush,shape);
        using(var pen=new Pen(palette.ink,Math.Max(1,(float)(host.ui["arrow"]*Factor*1.2)))){
            pen.StartCap=pen.EndCap=LineCap.Round;
            float x=r.X+r.Width*.5f,y=r.Y+r.Height*.5f,d=r.Height*.17f;
            g.DrawLine(pen,x-d,y-d,x+d,y+d);g.DrawLine(pen,x+d,y-d,x-d,y+d);
        }
    }
    protected override void OnMouseEnter(EventArgs e){base.OnMouseEnter(e);over=true;Invalidate();}
    protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);over=false;Invalidate();}
    protected override void OnMouseDown(MouseEventArgs e){
        base.OnMouseDown(e);
        if(e.Button!=MouseButtons.Left)return;
        if(Dismiss.Contains(e.Location)){Close();return;}
        if(e.Clicks==2){ResizeToFit(e.Location,true);return;}
        Capture=true;dragging=true;start=Cursor.Position;previous=Location;Invalidate();
    }
    protected override void OnMouseMove(MouseEventArgs e){
        base.OnMouseMove(e);
        Cursor=Dismiss.Contains(e.Location)?Cursors.Hand:Cursors.SizeAll;
        if(!dragging)return;
        var p=Cursor.Position;var wa=Screen.FromPoint(p).WorkingArea;
        Location=new Point(Math.Max(wa.Left-Width+48,Math.Min(wa.Right-48,previous.X+p.X-start.X)),
            Math.Max(wa.Top,Math.Min(wa.Bottom-40,previous.Y+p.Y-start.Y)));
    }
    protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);Capture=false;}
    protected override void OnMouseCaptureChanged(EventArgs e){
        base.OnMouseCaptureChanged(e);if(!Capture){dragging=false;Invalidate();}
    }
    internal void ResizeAt(Point here,double factor){
        var world=PointToScreen(here);
        Adjust(factor,world,(double)here.X/Width,(double)here.Y/Height,Screen.FromPoint(world).WorkingArea);
    }
    private void ResizeToFit(Point here,bool toggle){
        var work=Screen.FromPoint(PointToScreen(here)).WorkingArea;
        double fit=Fit(work);
        ResizeAt(here,toggle&&Math.Abs(zoom-fit)<.001?1:fit);
    }
#if PREVIEW_TEST
    internal void TestKey(Keys key)=>OnKeyDown(new KeyEventArgs(key));
#endif
    protected override void OnMouseWheel(MouseEventArgs e){
        base.OnMouseWheel(e);if(!dragging)ResizeAt(e.Location,zoom*Math.Pow(1.13,e.Delta/120.0));
    }
    protected override void OnKeyDown(KeyEventArgs e){
        base.OnKeyDown(e);
        if(e.KeyCode==Keys.Escape||e.KeyCode==Keys.P){Close();return;}
        var mid=new Point(Width/2,Height/2);
        if(e.KeyCode==Keys.D0||e.KeyCode==Keys.NumPad0)ResizeToFit(mid,false);
        if(e.KeyCode==Keys.Add||e.KeyCode==Keys.Oemplus)ResizeAt(mid,zoom*1.13);
        if(e.KeyCode==Keys.Subtract||e.KeyCode==Keys.OemMinus)ResizeAt(mid,zoom/1.13);
    }
    protected override void Dispose(bool disposing){if(disposing)photo?.Dispose();base.Dispose(disposing);}
 }
 }
 internal sealed partial class Shell {
    private readonly Dictionary<long,FloatingPhoto> references=new Dictionary<long,FloatingPhoto>();
    private readonly HashSet<long> floatingLoads=new HashSet<long>();
    private async Task FloatPhoto(MediaFile file){
        Validate(file);
        long id=file.Id;
        if(references.TryGetValue(id,out var other)){other.Close();return;}
        if(file.Type!=null||!floatingLoads.Add(id))return;
        Bitmap bitmap=null;
        try{
            var screen=Screen.FromControl(this).WorkingArea;
            double factor=Math.Min(1d,Math.Min(2048d/Math.Max(file.Width,file.Height),Math.Sqrt(2400000d/(file.Width*(double)file.Height))));
            bitmap=await Task.Run(()=>NativeImage.Read(file,Math.Max(1,(int)(file.Width*factor)),Math.Max(1,(int)(file.Height*factor))));
            if(closing)return;
            var photo=new FloatingPhoto(this,bitmap,Path.GetFileName(file.Path),screen,22*(references.Count%8));
            bitmap=null;
            try{
                references[id]=photo;
                photo.Disposed+=(s,e)=>references.Remove(id);
#if PREVIEW_TEST
                if(Program.Quiet){var handle=photo.Handle;return;}
#endif
                photo.Show();
            }catch{photo.Dispose();throw;}
        }finally{floatingLoads.Remove(id);bitmap?.Dispose();}
    }
 }
}
