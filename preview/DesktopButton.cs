using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Paint the existing stepper surface. Hit testing, keyboard input, held
    // buttons and accessibility all stay with the native NumericUpDown.
    private sealed class SpinGlyphs : Control {
        private readonly Palette palette;
        internal SpinGlyphs(Palette p){
            palette=p;Dock=DockStyle.Fill;TabStop=false;BackColor=p.field;
            SetStyle(ControlStyles.Selectable,false);
            SetStyle(ControlStyles.UserPaint|ControlStyles.ResizeRedraw|ControlStyles.OptimizedDoubleBuffer,true);
        }
        protected override void WndProc(ref Message m){
            if(m.Msg==0x84){m.Result=new IntPtr(-1);return;}
            base.WndProc(ref m);
        }
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;g.Clear(BackColor);g.SmoothingMode=SmoothingMode.AntiAlias;
            float mid=(Width-1)*.5f,leg=Math.Min(Width*.25f,Height*.14f);
            using(var p=new Pen(Enabled?palette.sub:palette.muted,Math.Max(1,(float)(palette.Zoom*palette.Metrics["arrow"])))){
                p.StartCap=p.EndCap=LineCap.Round;p.LineJoin=LineJoin.Round;
                for(int n=-1;n<=1;n+=2){
                    float cy=Height*(.5f+.23f*n),dy=n*leg*.48f;
                    g.DrawLines(p,new[]{new PointF(mid-leg,cy-dy),new PointF(mid,cy+dy),new PointF(mid+leg,cy-dy)});
                }
            }
        }
    }
    // A native edit owns selection, IME, caret and hotkeys. Its frame owns
    // the shared field height and places the native line on the same centre.
    private sealed class DesktopField : Panel {
        private readonly Palette palette;
        private readonly Control editor;
        private readonly bool actionRow,capitals;
        private int measuredHeight=int.MinValue,editorTop;
        private int rowShift;
        internal int RowShift {
            set{if(rowShift!=value){rowShift=value;PlaceEditor();}}
        }
        internal DesktopField(Palette colors,Control input,bool actionRow=false,bool capitals=false){
            palette=colors;editor=input;
            this.actionRow=actionRow;this.capitals=capitals;
            SetStyle(ControlStyles.UserPaint|ControlStyles.DoubleBuffer|ControlStyles.AllPaintingInWmPaint|ControlStyles.ResizeRedraw,true);
            TabStop=false;BackColor=colors.field;ForeColor=colors.ink;
            input.BackColor=colors.field;input.ForeColor=colors.ink;
            if(input is TextBox box)box.BorderStyle=BorderStyle.None;
            if(input is NumericUpDown number){
                number.BorderStyle=BorderStyle.None;
                foreach(Control child in number.Controls){
                    if(!(child is TextBoxBase))child.Controls.Add(new SpinGlyphs(colors));
                }
            }
            input.GotFocus+=(s,e)=>Invalidate();input.LostFocus+=(s,e)=>Invalidate();
            input.FontChanged+=(s,e)=>{measuredHeight=int.MinValue;PlaceEditor();};
            Controls.Add(input);PlaceEditor();
        }
        protected override void OnMouseDown(MouseEventArgs e){base.OnMouseDown(e);editor.Focus();}
        protected override void OnHandleCreated(EventArgs e){
            base.OnHandleCreated(e);measuredHeight=int.MinValue;PlaceEditor();
        }
        private void PlaceEditor(){
            if(editor==null)return;
            int pad=Math.Max(4,(int)Math.Round(10*palette.Zoom*palette.Metrics.Density));
            int free=ClientSize.Height-editor.Height;
            if(free!=measuredHeight){
                measuredHeight=free;editorTop=free/2;
                // Borderless EDIT starts drawing at its own top. Align that
                // line without changing the native selection, caret or IME.
                if(IsHandleCreated&&free>1&&(actionRow||editor is TextBox box&&!box.Multiline&&!box.UseSystemPasswordChar)){
                    using var g=CreateGraphics();
                    using var metrics=new DesktopText();
                    int ascent=metrics.Ascent(g,editor.Font);
                    var face=actionRow?palette.ActionFace??editor.Font:editor.Font;
                    int baseline=metrics.Baseline(g,face,ClientSize.Height,rowCase:capitals?RowCase.Capitals:RowCase.Mixed);
                    if(ascent>0&&baseline>0)editorTop=baseline-ascent;
                }
            }
            int top=free>1?Math.Max(1,Math.Min(free-1,editorTop+rowShift)):editorTop;
            editor.SetBounds(pad,top,Math.Max(1,ClientSize.Width-pad*2),editor.Height);
        }
        protected override void OnSizeChanged(EventArgs e){base.OnSizeChanged(e);PlaceEditor();}
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;g.Clear(Parent?.BackColor??palette.paper);
            if(Width<2||Height<2)return;
            g.SmoothingMode=SmoothingMode.AntiAlias;
            int curve=palette.Metrics.ControlRadius(palette.Zoom*palette.Metrics.Density);
            using(var shape=Rounded(ClientRectangle,curve))
            using(var fill=new SolidBrush(palette.field))
            using(var pen=ContainsFocus?new Pen(palette.accent,(float)Math.Max(1,palette.Zoom)):palette.OutlinePen(palette.line,palette.Zoom)){
                g.FillPath(fill,shape);
                if(pen!=null)g.DrawPath(pen,shape);
            }
        }
    }
    // Dialog actions use real focusable WinForms buttons with the same colour,
    // focus, hover and rounding tokens as the main window.
    internal sealed class DesktopButton : Button {
        private readonly Palette palette;
        private readonly DesktopText renderer=new DesktopText();
        protected override void OnFontChanged(EventArgs e){
            renderer?.ResetFonts();
            fitted?.Dispose();fitted=null;fitWidth=-1;
            base.OnFontChanged(e);
        }
        protected override void Dispose(bool disposing){
            if(disposing){renderer.Dispose();fitted?.Dispose();fitted=null;}
            base.Dispose(disposing);
        }
        private bool over,down;
        internal bool DropList;
        internal bool ActionRow;
        internal bool NumericRow;
        private int rowShift;
        internal int RowShift {
            set{if(rowShift!=value){rowShift=value;Invalidate();}}
        }
        // At layout time move the entire row one pixel only when that
        // reduces its worst error. Never move an individual caption.
        internal static int BalanceRow(params double[] offsets){
            double min=offsets[0],max=min;
            foreach(double y in offsets){min=Math.Min(min,y);max=Math.Max(max,y);}
            return min < -1&&min+max < -1?1:0;
        }
        private bool HanCaption {
            get{
                if(!NumericRow)foreach(char ch in Text)if(ch>=0x3400&&ch<=0x9fff)return true;
                return false;
            }
        }
        internal double RowOffset(Graphics g,string sample=null)=>renderer.RowOffset(g,fitted??Font,sample??Text,
            Height,NumericRow?RowCase.Mixed:RowCase.Normal,HanCaption,Segment&&fitted!=null?fitted:Font);
        // A narrow viewer may have less room than the largest configured
        // type. Keep the control's own font and accessibility text intact.
        private Font fitted;
        private int fitWidth=-1,fitHeight;
        private double fitZoom;
        private string fitText;
        internal void FitCaption(Graphics g,string sample,int width){
            if(g==null||width<1)return;
            double tracking=palette.Metrics["tracking"]*Zoom;
            if(fitHeight==Height&&fitWidth==width&&fitText==sample&&fitZoom==Zoom&&renderer.Tracking==tracking)return;
            fitText=sample;fitWidth=width;fitHeight=Height;fitZoom=Zoom;
            if(fitted!=null){renderer.ResetFonts();fitted.Dispose();fitted=null;}
            renderer.Tracking=tracking;
            int pixels=(int)Font.Size;
            while(pixels>8){
                int need=renderer.Width(g,sample,fitted??Font);
                // The inset track reduces the height available to all three
                // segments. Fit their shared sample against both dimensions.
                if(need<=width){
                    if(!Segment||renderer.Baseline(g,fitted??Font,Height)>=0)break;
                    pixels--;
                }else pixels=Math.Max(8,Math.Min(pixels-1,(int)Math.Ceiling((double)pixels*width/need)));
                if(fitted!=null){renderer.ResetFonts();fitted.Dispose();fitted=null;}
                fitted=new Font(Font.FontFamily,pixels,Font.Style,GraphicsUnit.Pixel);
            }
            Invalidate();
        }
        private Rectangle segmentTrack;
        private double segmentScale;
        internal bool Segment=>!segmentTrack.IsEmpty;
        internal void SetSegment(Rectangle track,double scale){
            if(segmentTrack==track&&segmentScale==scale)return;
            segmentTrack=track;segmentScale=scale;Invalidate();
        }
        internal static void PaintTrack(Graphics g,Rectangle track,Palette colors,double scale,double zoom){
            var metrics=colors.Metrics;
            int radius=metrics.ButtonRadius(track.Width,track.Height,metrics.GroupRadius(scale));
            g.SmoothingMode=SmoothingMode.AntiAlias;
            using(var path=Rounded(track,radius))
            using(var fill=new SolidBrush(colors.SegmentTrack))
            using(var edge=colors.OutlinePen(colors.line,zoom)){
                g.FillPath(fill,path);
                if(edge!=null)g.DrawPath(edge,path);
            }
        }
        internal Color? ColorDot;
        internal bool Selected;
        internal double? DisplayZoom,DisplayScale;
        private double Zoom=>DisplayZoom??palette.Zoom;
        private double ScaleForControls=>DisplayScale??(Zoom*palette.Metrics.Density);
        internal int ImageGap=>string.IsNullOrEmpty(Text)?0:(int)Math.Round(palette.Metrics.IconGap*ScaleForControls);
        internal DesktopButton(Palette p){
            palette=p;
            if(p.ActionFace!=null)Font=p.ActionFace;
            FlatStyle=FlatStyle.Flat;FlatAppearance.BorderSize=0;
            UseVisualStyleBackColor=false;BackColor=p.button;ForeColor=p.ink;
            Cursor=Cursors.Hand;
            SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.ResizeRedraw,true);
        }
        protected override void OnMouseEnter(EventArgs e){over=true;Invalidate();base.OnMouseEnter(e);}
        protected override void OnMouseLeave(EventArgs e){over=false;down=false;Invalidate();base.OnMouseLeave(e);}
        protected override void OnMouseDown(MouseEventArgs e){down=true;Invalidate();base.OnMouseDown(e);}
        protected override void OnMouseUp(MouseEventArgs e){down=false;Invalidate();base.OnMouseUp(e);}
        protected override void OnPaintBackground(PaintEventArgs e){}
        private void PrintTitle(Graphics g,Rectangle bounds,Color ink,int align){
            // A row keeps its baseline as commands change (Play/Pause,
            // Save/Cancel). Standalone captions retain optical centring.
            Font row=ActionRow||Segment?(DisplayZoom.HasValue?Font:palette.ActionFace??Font):null;
            if(Segment&&fitted!=null)row=fitted;
            renderer.Print(g,Text,fitted??Font,bounds,ink,align,true,row,row!=null&&HanCaption,
                NumericRow?RowCase.Mixed:RowCase.Normal,rowShift);
        }
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;
            var metrics=palette.Metrics;
            renderer.Tracking=metrics["tracking"]*Zoom;
            var surface=Segment?palette.SegmentTrack:Parent?.BackColor??palette.paper;
            // Each child owns a rectangular DC. Repaint the same portion of
            // the parent track so the end buttons cannot erase its curved edge.
            if(Segment){
                var track=segmentTrack;
                track.Offset(-Left,-Top);
                g.Clear(palette.paper);
                PaintTrack(g,track,palette,segmentScale,Zoom);
            }else g.Clear(surface);
            int w=ClientSize.Width,h=ClientSize.Height;
            if(w<4||h<4)return;
            bool focus=Focused&&ShowFocusCues;
            var back=Enabled?BackColor:palette.paper;
            var ink=Enabled?ForeColor:palette.muted;
            if(Enabled&&(over||down))back=palette.HoverFill(back,ink,down?.16:.075);
            if(back!=surface||focus||Selected){
                g.SmoothingMode=SmoothingMode.AntiAlias;
                double scale=ScaleForControls;
                int radius=metrics.ButtonRadius(w,h,Segment?metrics.ItemRadius(scale):metrics.ControlRadius(scale));
                using(var outline=Rounded(ClientRectangle,radius)){
                    using(var fill=new SolidBrush(back))g.FillPath(fill,outline);
                    if(Selected||BackColor==palette.button||Segment&&BackColor==palette.SegmentChoice){
                        var stroke=Selected?palette.accent:palette.line;
                        using(var pen=palette.OutlinePen(stroke,Zoom))
                            if(pen!=null)g.DrawPath(pen,outline);
                    }
                }
                if(focus)DrawButtonFocus(g,ClientRectangle,radius,scale,back,
                    BackColor==palette.accent?palette.onAccent:palette.accent);
            }
            int y=down?1:0;
            if(Name=="back"||Name=="next"||Name=="more"||Name=="plus"||Name=="minus"||Name=="close"||Name=="star"||
                Name=="minimize"||Name=="maximize"||Name=="restore"){
                g.SmoothingMode=SmoothingMode.AntiAlias;
                float cx=(w-1)*.5f,cy=(h-1)*.5f+y,u=(float)(metrics.IconPixels(Zoom)/16d);
                using(var pen=new Pen(ink,Math.Max(1f,1.25f*(float)metrics["arrow"]*u)))
                using(var brush=new SolidBrush(ink)){
                    pen.StartCap=pen.EndCap=LineCap.Round;pen.LineJoin=LineJoin.Round;
                    if(Name=="more"){
                        for(int i=-1;i<=1;i++)g.FillEllipse(brush,cx+(i*6-1.5f)*u,cy-1.5f*u,3*u,3*u);
                    }else if(Name=="back"||Name=="next"){
                        float delta=(Name=="back"?1:-1)*2.75f*u;
                        g.DrawLines(pen,new[]{new PointF(cx+delta,cy-5.5f*u),new PointF(cx-delta,cy),new PointF(cx+delta,cy+5.5f*u)});
                    }else if(Name=="star"){
                        var points=new PointF[10];
                        for(int i=0;i<points.Length;i++){
                            double a=Math.PI*i/5,r=(i%2==0?8:4)*u;
                            points[i]=new PointF(cx+(float)(Math.Sin(a)*r),cy-(float)(Math.Cos(a)*r)+.35f*u);
                        }
                        if(Text=="★")g.FillPolygon(brush,points);
                        g.DrawPolygon(pen,points);
                    }else if(Name=="minimize"){
                        g.DrawLine(pen,cx-5*u,cy,cx+5*u,cy);
                    }else if(Name=="maximize"||Name=="restore"){
                        float side=(Name=="restore"?8:10)*u;
                        if(Name=="restore")g.DrawLines(pen,new[]{new PointF(cx-3*u,cy-5*u),new PointF(cx+5*u,cy-5*u),
                            new PointF(cx+5*u,cy+3*u)});
                        g.DrawRectangle(pen,cx-5*u,cy+5*u-side,side,side);
                    }else if(Name=="close"){
                        g.DrawLine(pen,cx-5*u,cy-5*u,cx+5*u,cy+5*u);g.DrawLine(pen,cx+5*u,cy-5*u,cx-5*u,cy+5*u);
                    }else{
                        g.DrawLine(pen,cx-6*u,cy,cx+6*u,cy);
                        if(Name=="plus")g.DrawLine(pen,cx,cy-6*u,cx,cy+6*u);
                    }
                }
                return;
            }
            if(Name=="tune-back"||Name=="tune-next"){
                g.SmoothingMode=SmoothingMode.AntiAlias;
                int side=Name=="tune-back"?1:-1;
                float cx=w*.5f,cy=h*.5f+y,d=h*.17f;
                using(var pen=new Pen(ink,Math.Max(1.4f,h*.046f))){
                    pen.StartCap=pen.EndCap=LineCap.Round;
                    g.DrawBezier(pen,cx-side*d,cy-d*.44f,cx+side*d,cy-d*.75f,cx+side*d*1.5f,cy+d*.08f,cx+side*d*.65f,cy+d*.8f);
                    g.DrawLine(pen,cx-side*d,cy-d*.44f,cx-side*d*.49f,cy-d);
                    g.DrawLine(pen,cx-side*d,cy-d*.44f,cx-side*d*.38f,cy+d*.12f);
                }
                return;
            }
            if(Name=="tune-menu"||DropList){
                g.SmoothingMode=SmoothingMode.AntiAlias;
                float d=h*.12f,mid=h*.5f+y,right=w-h*.5f;
                using(var pen=new Pen(palette.sub,Math.Max(1,(float)(metrics["arrow"]*Zoom)))){
                    pen.StartCap=pen.EndCap=LineCap.Round;
                    g.DrawLine(pen,right-d,mid-d*.42f,right,mid+d*.48f);
                    g.DrawLine(pen,right,mid+d*.48f,right+d,mid-d*.42f);
                }
                PrintTitle(g,R(h/3,y,w-h*4/3,h),ink,0);return;
            }
            if(Name=="full"||Name=="fit"){
                int half=Math.Max(5,(int)Math.Round(h*.18)),leg=half/2;
                using(var pen=new Pen(ink,Math.Max(1,half/6f))){
                    for(int a=-1;a<=1;a+=2)for(int b=-1;b<=1;b+=2){
                        int x=w/2+a*half,k=h/2+b*half+y;
                        g.DrawLine(pen,x,k,x-a*leg,k);g.DrawLine(pen,x,k,x,k-b*leg);
                    }
                    if(Name=="fit")g.DrawRectangle(pen,w/2-leg,h/2-leg+y,leg*2,leg*2);
                }
                return;
            }
            int left=3;
            if(ColorDot.HasValue){
                int dot=Math.Min((int)Math.Round(17*Zoom),h-8);
                int gap=Math.Max(4,(int)Math.Round(metrics.IconGap*ScaleForControls));
                int space=Math.Max(0,w-dot-gap-12);
                int tx=Math.Max(5,(w-dot-gap-Math.Min(space,renderer.Width(g,Text,Font)))/2);
                var circle=R(tx,(h-dot)/2+y,dot-1,dot-1);
                g.SmoothingMode=SmoothingMode.AntiAlias;
                using(var brush=new SolidBrush(ColorDot.Value))
                using(var pen=new Pen(Blend(ColorDot.Value,palette.ink,.3),1)){
                    g.FillEllipse(brush,circle);g.DrawEllipse(pen,circle);
                }
                PrintTitle(g,R(tx+dot+gap,y,w-tx-dot-gap-5,h),ink,0);
                return;
            }
            if(Image!=null){
                int gap=ImageGap;
                int shown=Math.Min(w-Image.Width-gap-6,renderer.Width(g,Text,fitted??Font));
                int x=Math.Max(1,(w-Image.Width-gap-shown)/2);
                g.DrawImageUnscaled(Image,x,(h-Image.Height)/2+y);left=x+Image.Width+gap;
            }
            if(Text.Length>0&&w>left+3)PrintTitle(g,R(left,y,w-left-3,h),ink,Image==null?1:0);
        }
    }
 }
}
