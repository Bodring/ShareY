using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // The track is wide enough to grab, while the visible thumb stays as
    // slim as the one beside a settings page.
    private sealed class DialogScroll:Control {
        private readonly Palette palette;
        private readonly Action<int> move;
        private int extent,viewport,offset,grip;
        private bool over,held;
        internal DialogScroll(Palette colors,Action<int> change){
            palette=colors;move=change;
            TabStop=false;AccessibleRole=AccessibleRole.ScrollBar;
            SetStyle(ControlStyles.Selectable,false);
            SetStyle(ControlStyles.UserPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);
        }
        internal void Sync(int position,int total,int page){
            extent=total;viewport=Math.Max(1,page);offset=Math.Max(0,Math.Min(Maximum,position));
            Visible=Maximum>0;Invalidate();
        }
        private int Maximum=>Math.Max(0,extent-viewport);
        private int Thumb=>Math.Min(Height,Math.Max((int)Math.Round(22*palette.Zoom),(int)((long)Height*viewport/Math.Max(1,extent))));
        private int Start=>(int)((long)(Height-Thumb)*offset/Math.Max(1,Maximum));
        protected override void OnPaint(PaintEventArgs e){
            if(Maximum==0||Height<=1)return;
            int w=Math.Max(3,(int)Math.Round(palette.Zoom*(over||held?5:3)));
            var rect=R((Width-w)/2,Start,w,Thumb);
            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            using(var fill=new SolidBrush(Blend(BackColor,palette.ink,over||held?.54:.29)))
            using(var path=Rounded(rect,w/2))e.Graphics.FillPath(fill,path);
        }
        protected override void OnMouseEnter(EventArgs e){over=true;Invalidate();base.OnMouseEnter(e);}
        protected override void OnMouseLeave(EventArgs e){over=false;Invalidate();base.OnMouseLeave(e);}
        protected override void OnMouseDown(MouseEventArgs e){
            base.OnMouseDown(e);
            if(e.Button!=MouseButtons.Left)return;
            if(e.Y<Start||e.Y>=Start+Thumb)move(offset+(e.Y<Start?-viewport:viewport));
            else{held=true;grip=e.Y-Start;Capture=true;}
        }
        protected override void OnMouseMove(MouseEventArgs e){
            base.OnMouseMove(e);
            if(held)move((int)Math.Round((e.Y-grip)*(double)Maximum/Math.Max(1,Height-Thumb)));
        }
        protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);held=false;Capture=false;Invalidate();}
        protected override void OnMouseCaptureChanged(EventArgs e){if(!Capture)held=false;base.OnMouseCaptureChanged(e);}
    }

#if !PREVIEW_ENGINE
    // Keep native selection, IME and Ctrl+C for long reports, QR codes and
    // errors. Only the frame and the scrollbar replace the Windows visuals.
    private sealed class ReadField:Panel {
        private readonly Palette palette;
        private readonly TextBox box;
        private readonly DialogScroll scroll;
        private int wheel;
        internal ReadField(Palette colors,TextBox value){
            palette=colors;box=value;
            SetStyle(ControlStyles.UserPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);
            TabStop=false;BackColor=colors.field;ForeColor=colors.ink;
            box.ReadOnly=true;box.Multiline=true;box.WordWrap=true;box.ShortcutsEnabled=true;
            box.BorderStyle=BorderStyle.None;box.ScrollBars=ScrollBars.None;box.BackColor=colors.field;
            scroll=new DialogScroll(colors,ShowLine){BackColor=colors.field,AccessibleName=box.AccessibleName};
            Controls.Add(box);Controls.Add(scroll);
            box.MouseWheel+=Roll;scroll.MouseWheel+=Roll;
            box.HandleCreated+=(s,e)=>Arrange();
            box.TextChanged+=(s,e)=>Arrange();
            box.FontChanged+=(s,e)=>Arrange();
            box.KeyUp+=(s,e)=>Sync();
            box.MouseUp+=(s,e)=>Sync();
            box.MouseMove+=(s,e)=>{if(e.Button==MouseButtons.Left)Sync();};
            box.GotFocus+=(s,e)=>Invalidate();box.LostFocus+=(s,e)=>Invalidate();
            Arrange();
        }
        private int lineHeight;
        private bool arranging;
        private void Arrange(){
            if(scroll==null||arranging||IsDisposed||box.IsDisposed)return;
            arranging=true;
            try{
                int edge=Math.Max(4,(int)Math.Round(10*palette.Zoom*palette.Metrics.Density));
                int area=Math.Max(1,Height-2*edge);
                box.Width=Math.Max(1,Width-edge*3);
                lineHeight=Math.Max(1,box.Font.Height);
                // A Win32 EDIT line can be shorter than Font.Height. Match
                // the actual baselines so the bottom never cuts a line in half.
                if(box.IsHandleCreated&&LineInfo(0xBA)>1){
                    int first=box.GetFirstCharIndexFromLine(1);
                    if(first>0&&first<box.TextLength){
                        int measured=box.GetPositionFromCharIndex(first).Y-box.GetPositionFromCharIndex(0).Y;
                        if(measured>0&&measured<=2*lineHeight)lineHeight=measured;
                    }
                }
                int h=area<lineHeight?area:area/lineHeight*lineHeight;
                box.Bounds=R(edge,(Height-h)/2,box.Width,h);
                scroll.Bounds=R(Width-2*edge+2,edge,2*edge-4,area);
                Sync();
            }finally{arranging=false;}
        }
        protected override void OnSizeChanged(EventArgs e){base.OnSizeChanged(e);Arrange();}
        private int LineInfo(int request)=>(int)SendMessage(box.Handle,request,IntPtr.Zero,IntPtr.Zero);
        private int PageLines=>Math.Max(1,box.ClientSize.Height/Math.Max(1,lineHeight));
        private void Sync(){
            if(!box.IsHandleCreated||box.IsDisposed||scroll.IsDisposed)return;
            scroll.Sync(LineInfo(0xCE),LineInfo(0xBA),PageLines); // EM_GETFIRSTVISIBLELINE / GETLINECOUNT
        }
        private void ShowLine(int n){
            if(!box.IsHandleCreated)return;
            int target=Math.Max(0,Math.Min(n,LineInfo(0xBA)-PageLines));
            SendMessage(box.Handle,0xB6,IntPtr.Zero,(IntPtr)(target-LineInfo(0xCE)));
            Sync();
        }
        private void Roll(object sender,MouseEventArgs e){
            if(!box.IsHandleCreated||LineInfo(0xBA)<=PageLines)return;
            if(e is HandledMouseEventArgs handled)handled.Handled=true;
            wheel+=e.Delta;int n=wheel/120;wheel%=120;
            int step=SystemInformation.MouseWheelScrollLines;
            if(n!=0)ShowLine(LineInfo(0xCE)-n*(step<0?PageLines:step));
        }
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;g.Clear(Parent?.BackColor??palette.paper);
            g.SmoothingMode=SmoothingMode.AntiAlias;
            using(var path=Rounded(ClientRectangle,palette.Metrics.ControlRadius(palette.Zoom*palette.Metrics.Density)))
            using(var bg=new SolidBrush(palette.field))
            using(var pen=ContainsFocus?new Pen(palette.accent,1):palette.OutlinePen(palette.line,palette.Zoom)){
                g.FillPath(bg,path);if(pen!=null)g.DrawPath(pen,path);
            }
        }
    }

    private partial class OptionsDialog {
        // Most editors already adapt to the owner. For short screens and
        // large text, clip only the content, leaving the title bar reachable.
        private DialogScroll overflow;
        private Panel viewport;
        private int offset,accumulator,scrollHeight,footerHeight;
        private int clipInset;
        private Control[] pinned=Array.Empty<Control>();
        private void FitOverflow(){
            int room=ClientSize.Height-BodyTop;
            if(viewport==null&&requestedHeight<=room)return;
            if(viewport==null){
                clipInset=Math.Min(host.Px(9),room/12);
                var confirm=AcceptButton;var dismiss=CancelButton;
                // Pin a complete action row, including Reset and Undo. Only
                // very short screens where no content would fit scroll it.
                var marker=footerAnchor??(dismiss as Control);
                if(marker!=null&&marker.Parent==this){
                    int height=requestedHeight-(marker.Top-BodyTop);
                    if(height>0&&room-height>=host.Px(72)){
                        footerHeight=height;
                        pinned=Controls.Cast<Control>().Where(item=>item.Top>=marker.Top-1).ToArray();
                        footerAnchor=marker;
                    }
                }
                viewport=new Panel{TabStop=false,BackColor=palette.paper};
                viewport.Paint+=(s,e)=>PaintFooter(viewport,e.Graphics);
                overflow=new DialogScroll(palette,ShowOffset){BackColor=palette.paper,AccessibleName=Text};
                foreach(var item in Controls.Cast<Control>().Where(item=>item!=header&&!pinned.Contains(item)).ToArray()){
                    item.Top-=BodyTop+clipInset;item.Left--;
                    viewport.Controls.Add(item);
                    item.Enter+=(s,e)=>RevealItem(item);
                }
                Controls.Add(viewport);Controls.Add(overflow);overflow.BringToFront();
                // Reparenting a WinForms button can clear the form bindings.
                AcceptButton=confirm;CancelButton=dismiss;
            }
            scrollHeight=requestedHeight-footerHeight-2*clipInset;
            if(footerHeight!=0){
                int delta=ClientSize.Height-footerHeight-footerAnchor.Top;
                foreach(var item in pinned)item.Top+=delta;
                room-=footerHeight+host.Px(14);
                scrollHeight-=host.Px(14);
            }
            foreach(Control child in viewport.Controls)scrollHeight=Math.Max(scrollHeight,child.Bottom+offset+host.Px(4));
            room=Math.Max(1,room-1-2*clipInset);
            viewport.Bounds=R(1,BodyTop+clipInset,ClientSize.Width-2,room);
            int bar=host.Px(12);
            overflow.Bounds=R(ClientSize.Width-bar-1,viewport.Top,bar,room);
            ShowOffset(offset);
        }
        private void RevealItem(Control item){
            int pad=host.Px(5);
            if(item.Top<pad){ShowOffset(offset+item.Top-pad);return;}
            if(item.Bottom<=viewport.Height-pad)return;
            int first=item.Bottom-viewport.Height+pad;
            // If revealing the focused row would leave half a title at the
            // top, move to the start of the next complete row as well.
            foreach(Control other in viewport.Controls)
                if(other.Top<first&&other.Bottom>first&&other.Bottom<=item.Top-pad)
                    first=other.Bottom;
            ShowOffset(offset+first);
        }
        private void ShowOffset(int y){
            int next=Math.Max(0,Math.Min(scrollHeight-viewport.Height,y));
            if(next!=offset){
                int shift=offset-next;offset=next;
                viewport.SuspendLayout();
                foreach(Control item in viewport.Controls)item.Top+=shift;
                viewport.ResumeLayout(false);viewport.Invalidate();
            }
            overflow.Sync(offset,scrollHeight,viewport.Height);
        }
        protected override void OnMouseWheel(MouseEventArgs e){
            if(viewport==null){base.OnMouseWheel(e);return;}
            accumulator+=e.Delta;
            ShowOffset(offset-accumulator/120*host.Px(48));accumulator%=120;
            if(e is HandledMouseEventArgs handled)handled.Handled=true;
        }
        protected override void OnLoad(EventArgs e){
            FitOverflow();
            base.OnLoad(e);
        }
    }
#endif
 }
}
