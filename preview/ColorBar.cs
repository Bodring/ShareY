using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // A channel changes the active HEX field. Every input path therefore
    // shares validation, contrast checks, preview and cancellation.
    private sealed class ColorBar : Control {
        private readonly Palette palette;
        private readonly int index;
        private readonly Action<int> set;
        private readonly DesktopText labels=new DesktopText();
        private Color color;
        private bool dragging;
        private int S(int n)=>(int)Math.Round(n*palette.Zoom*palette.Metrics.Density);
        internal ColorBar(Palette p,Font font,int channel,Action<int> update){
            palette=p;index=channel;set=update;BackColor=p.paper;ForeColor=p.ink;Font=font;
            SetStyle(ControlStyles.UserPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw|ControlStyles.Selectable,true);
            Text="RGB"[index].ToString();Name="channel-"+Text;
            TabStop=true;AccessibleRole=AccessibleRole.Slider;Cursor=Cursors.Hand;
            labels.Tracking=p.Metrics["tracking"]*p.Zoom;
        }
        private int Part=>index==0?color.R:index==1?color.G:color.B;
        internal Color With(int value)=>Color.FromArgb(index==0?value:color.R,index==1?value:color.G,index==2?value:color.B);
        internal void ShowColor(string label,Color value,bool enabled){
            color=value;Enabled=enabled;AccessibleName=label+" · "+Text;
            if(IsHandleCreated)AccessibilityNotifyClients(AccessibleEvents.ValueChange,-1);
            Invalidate();
        }
        private int Length=>Math.Max(1,Width-S(88));
        private void UpdateChannel(int x)=>set(Math.Max(0,Math.Min(255,(int)Math.Round(255d*(x-S(32))/Length))));
        protected override void OnMouseDown(MouseEventArgs e){
            base.OnMouseDown(e);Focus();
            if(e.Button==MouseButtons.Left&&e.X>=S(23)&&e.X<=S(41)+Length){Capture=true;dragging=true;UpdateChannel(e.X);}
        }
        protected override void OnMouseMove(MouseEventArgs e){base.OnMouseMove(e);if(dragging)UpdateChannel(e.X);}
        protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);dragging=false;Capture=false;}
        protected override void OnMouseCaptureChanged(EventArgs e){base.OnMouseCaptureChanged(e);if(!Capture)dragging=false;}
        protected override void OnGotFocus(EventArgs e){base.OnGotFocus(e);Invalidate();}
        protected override void OnLostFocus(EventArgs e){base.OnLostFocus(e);Invalidate();}
        protected override bool ProcessCmdKey(ref Message msg,Keys keys){
            int delta=(keys&Keys.Shift)!=0?10:1;
            switch(keys&~Keys.Shift){
                case Keys.Left:case Keys.Down:set(Math.Max(0,Part-delta));return true;
                case Keys.Right:case Keys.Up:set(Math.Min(255,Part+delta));return true;
                case Keys.Home:set(0);return true;
                case Keys.End:set(255);return true;
            }
            return base.ProcessCmdKey(ref msg,keys);
        }
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
            bool focus=Focused&&ShowFocusCues;
            labels.Print(g,Text,Font,R(0,0,S(21),Height),focus?palette.accentText:palette.sub,0,true);
            labels.Print(g,Part.ToString(),Font,R(Width-S(43),0,S(43),Height),Enabled?palette.ink:palette.muted,2,true);
            int half=Math.Max(2,S(3)),mid=Height/2;
            var track=R(S(32),mid-half,Length+1,half*2);
            using(var path=Rounded(track,half))
            using(var gradient=new LinearGradientBrush(track,With(0),With(255),0f))
            using(var pen=palette.OutlinePen(palette.line,palette.Zoom)){
                g.FillPath(gradient,path);if(pen!=null)g.DrawPath(pen,path);
            }
            int x=track.X+(int)Math.Round(Part*Length/255d),r=S(7);
            using(var fill=new SolidBrush(color))
            using(var outline=new Pen(focus?palette.accent:palette.ink,Math.Max(1,S(2))))
            using(var rim=new Pen(palette.frame,Math.Max(2,S(4)))){
                var knob=R(x-r,mid-r,2*r,2*r);
                g.DrawEllipse(rim,knob);g.FillEllipse(fill,knob);g.DrawEllipse(outline,knob);
            }
        }
        private sealed class AccessibleBar:ControlAccessibleObject {
            private readonly ColorBar bar;
            internal AccessibleBar(ColorBar source):base(source){bar=source;}
            public override string Value{
                get=>bar.Part.ToString();
                set{if(bar.Enabled&&int.TryParse(value,out int n)&&n>=0&&n<=255)bar.set(n);}
            }
        }
        protected override AccessibleObject CreateAccessibilityInstance()=>new AccessibleBar(this);
        protected override void Dispose(bool disposing){if(disposing)labels.Dispose();base.Dispose(disposing);}
    }
 }
}
