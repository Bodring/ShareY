using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Use the same mirrored pixel mask for menus and dialog corners. A
    // GraphicsPath converted to HRGN quantizes opposite edges differently.
    private static void ClipCorners(Control control,int radius){
        int w=control.ClientSize.Width,h=control.ClientSize.Height;
        int r=Math.Min(radius,Math.Min(w,h)/2);
        if(r<=0){control.Region=null;return;}
        var region=new Region(R(0,r,w,h-2*r));
        for(int y=0;y<r;y++){
            double v=r-y-.5;
            int cut=(int)Math.Round(r-Math.Sqrt(r*r-v*v));
            region.Union(R(cut,y,w-2*cut,1));
            region.Union(R(cut,h-1-y,w-2*cut,1));
        }
        control.Region=region;
    }
    private static int DialogCorner(Palette colors,double scale)=>(int)Math.Round(colors.Metrics.Corner(15)*scale);
    private static void ClipDialog(Form window,Palette colors,double scale)=>ClipCorners(window,DialogCorner(colors,scale));
    private static void DrawDialogEdge(Graphics g,Rectangle bounds,Palette colors,double scale){
        if(bounds.Width<2||bounds.Height<2)return;
        var mode=g.SmoothingMode;g.SmoothingMode=SmoothingMode.AntiAlias;
        using(var pen=colors.OutlinePen(colors.line,colors.Zoom))
        using(var shape=Rounded(bounds,DialogCorner(colors,scale))){
            if(pen!=null)g.DrawPath(pen,shape);
        }
        g.SmoothingMode=mode;
    }
    private sealed class DialogHeader:Control {
        private readonly Form window;
        private readonly Palette palette;
        private readonly DesktopButton close;
        private readonly DesktopText labels=new DesktopText();
        private readonly int inset;
        private readonly bool drag;
        internal DialogHeader(Form window,Palette colors,Font title,string name,int inset,int height,Action cancel,bool drag=false){
            this.window=window;this.inset=inset;this.drag=drag;palette=colors;
            BackColor=colors.paper;ForeColor=colors.ink;Font=title;TabStop=false;
            SetStyle(ControlStyles.Selectable,false);
            SetStyle(ControlStyles.UserPaint|ControlStyles.ResizeRedraw|ControlStyles.OptimizedDoubleBuffer,true);
            Bounds=R(1,1,window.ClientSize.Width-2,height-1);
            Anchor=AnchorStyles.Left|AnchorStyles.Top|AnchorStyles.Right;
            int size=(int)Math.Round(height*.68);
            int right=Math.Max(2,inset-size/2+(int)Math.Round(5*colors.Zoom));
            close=new DesktopButton(colors){Name="close",AccessibleName=name,BackColor=colors.paper,ForeColor=colors.ink,
                Bounds=R(Width-size-right,(Height-size)/2,size,size),TabStop=false,
                Anchor=AnchorStyles.Top|AnchorStyles.Right};
            close.Click+=(s,e)=>cancel();
            Controls.Add(close);
            window.TextChanged+=TitleChanged;
            labels.Tracking=palette.Metrics["tracking"]*palette.Zoom;
        }
        private void TitleChanged(object sender,EventArgs e)=>Invalidate();
        protected override void OnMouseDown(MouseEventArgs e){
            base.OnMouseDown(e);
            if(drag&&e.Button==MouseButtons.Left){
                ReleaseCapture();
                var p=PointToScreen(e.Location);
                SendMessage(window.Handle,0xA1,(IntPtr)2,(IntPtr)((p.X&65535)|(p.Y<<16)));
            }
        }
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;
            labels.Print(g,window.Text,Font,R(inset-1,0,close.Left-inset*3/2,Height),palette.ink,0,true);
            using(var pen=palette.OutlinePen(palette.line,palette.Zoom,true))
                if(pen!=null)g.DrawLine(pen,inset-1,Height-1,Width-inset,Height-1);
        }
        protected override void Dispose(bool disposing){
            if(disposing){window.TextChanged-=TitleChanged;labels.Dispose();}
            base.Dispose(disposing);
        }
    }
#if !PREVIEW_ENGINE
    // Use the same inset and nested corner radii as the owner-drawn tabs.
    // Keep real buttons here for tab stops and assistive technology.
    private sealed class DialogTabs:Panel {
        private readonly Palette palette;
        private readonly double scale;
        internal DialogTabs(Palette colors,double factor,Rectangle box,string label,params DesktopButton[] tabs){
            palette=colors;scale=factor;AccessibleName=label;AccessibleRole=AccessibleRole.PageTabList;
            SetStyle(ControlStyles.UserPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);
            TabStop=false;Bounds=box;BackColor=colors.paper;
            int border=(int)Math.Round(SegmentInset*scale),gap=(int)Math.Round(SegmentGap*scale);
            int span=Width-2*border+gap;
            for(int i=0;i<tabs.Length;i++){
                var button=tabs[i];
                button.Segment=true;button.AccessibleRole=AccessibleRole.PageTab;
                int start=span*i/tabs.Length;
                button.Bounds=R(border+start,border,span*(i+1)/tabs.Length-start-gap,Height-2*border);
                Controls.Add(button);
            }
        }
        protected override bool ProcessCmdKey(ref Message msg,Keys key){
            if(key==Keys.Left||key==Keys.Right){
                for(int i=0;i<Controls.Count;i++)if(Controls[i].Focused){
                    var target=(Button)Controls[(i+(key==Keys.Right?1:Controls.Count-1))%Controls.Count];
                    if(target.Enabled){target.Focus();target.PerformClick();}
                    return true;
                }
            }
            return base.ProcessCmdKey(ref msg,key);
        }
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
            using(var shape=Rounded(ClientRectangle,palette.Metrics.ButtonRadius(Width,Height,palette.Metrics.GroupRadius(scale))))
            using(var fill=new SolidBrush(palette.frame))
            using(var edge=palette.OutlinePen(palette.line,palette.Zoom)){
                g.FillPath(fill,shape);if(edge!=null)g.DrawPath(edge,shape);
            }
        }
    }
#endif
    // Keep the native check state, keyboard behaviour and accessibility.
    // Only its rendering is shared with ShareY.
    private sealed class DialogChoice:CheckBox {
        private readonly Palette palette;
        private readonly DesktopText labels=new DesktopText();
        private bool hover;
#if !PREVIEW_ENGINE
        internal bool SwitchAtEnd;
#endif
        internal DialogChoice(Palette colors){
            palette=colors;FlatStyle=FlatStyle.Flat;Cursor=Cursors.Hand;
            SetStyle(ControlStyles.UserPaint|ControlStyles.ResizeRedraw|ControlStyles.OptimizedDoubleBuffer,true);
            labels.Tracking=colors.Metrics["tracking"]*colors.Zoom;
        }
        protected override void OnMouseEnter(EventArgs e){base.OnMouseEnter(e);hover=true;Invalidate();}
        protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);hover=false;Invalidate();}
        protected override void OnCheckedChanged(EventArgs e){base.OnCheckedChanged(e);Invalidate();}
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;var c=palette;double zoom=c.Zoom;
            int d=Math.Min(Height-4,(int)Math.Round(16*zoom)),gap=Math.Max(3,(int)Math.Round(8*zoom));
            if(d<5)return;
            var box=R(2,(Height-d)/2,d,d);bool focus=Focused&&ShowFocusCues;
            g.Clear(BackColor);g.SmoothingMode=SmoothingMode.AntiAlias;
#if !PREVIEW_ENGINE
            if(SwitchAtEnd){
                double scale=c.Zoom*c.Metrics.Density;
                int width=(int)Math.Round(c.Metrics["toggle"]*scale);
                int cx=Width-width/2-2;
                PaintSwitch(g,c,scale,cx,Height/2,Checked,hover,!Enabled);
                labels.Print(g,Text,Font,R(0,0,Width-width-gap-3,Height),Enabled?c.ink:c.muted,2,true);
                if(focus)using(var path=Rounded(Inside(ClientRectangle,1),c.Metrics.ControlRadius(scale)))
                using(var pen=new Pen(c.accent,Math.Max(1,(float)zoom)))g.DrawPath(pen,path);
                return;
            }
#endif
            using(var path=Rounded(box,Math.Min(d/3,c.Metrics.ItemRadius(zoom*c.Metrics.Density))))
            using(var bg=new SolidBrush(Checked?(Enabled?c.accent:c.muted):hover&&Enabled?c.hover:c.field))
            using(var pen=new Pen(focus?c.ink:Checked?Color.Transparent:hover?c.accent:c.muted,Math.Max(1f,(float)zoom))){
                g.FillPath(bg,path);g.DrawPath(pen,path);
                if(Checked)using(var stroke=new Pen(c.onAccent,Math.Max(1.4f,d*.105f))){
                    stroke.LineJoin=LineJoin.Round;stroke.StartCap=stroke.EndCap=LineCap.Round;
                    g.DrawLines(stroke,new[]{new PointF(box.X+.23f*d,box.Y+d*.51f),new PointF(box.X+.42f*d,box.Y+.69f*d),
                        new PointF(box.X+.75f*d,box.Y+.31f*d)});
                }
            }
            labels.Print(g,Text,Font,R(box.Right+gap,0,Width-box.Right-gap,Height),Enabled?c.ink:c.muted,0,true);
        }
        protected override void Dispose(bool disposing){
            if(disposing)labels.Dispose();
            base.Dispose(disposing);
        }
    }

 }
}
