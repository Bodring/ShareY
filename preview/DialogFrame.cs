using System;
using System.Drawing;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {

    // An approval must remain a deliberate action even if Enter was held
    // while the caller opened the prompt.
    private bool Confirm(Form owner,string heading,string description,string approve){
        using(var prompt=new DecisionDialog(this,heading,description,approve))
            return prompt.ShowDialog(owner)==DialogResult.OK;
    }
    private sealed class DecisionDialog:OptionsDialog {
        internal DecisionDialog(Shell shell,string heading,string description,string approve):base(shell,"",EditorWidth(shell,456),160){
            Text=heading;
            var font=host.Face(14);
            var room=TextRenderer.MeasureText(description,font,new Size(host.Px(Span)-2,32767),paragraphStyle);
            int h=Math.Max(26,host.Unit(room.Height)+6),line=host.FieldHeight;
            Controls.Add(new DialogParagraph{Text=description,AccessibleName=description,UseMnemonic=false,Font=font,
                TextAlign=ContentAlignment.MiddleLeft,Bounds=BodyAt(Pad,Pad,Span,h)});
            int y=Pad+h+Pad;
            int bw=FooterWidth("Отмена",approve);
            var accept=ButtonAt(approve,width-Pad-bw,y,bw,null,true);
            accept.Text=accept.AccessibleName=approve;accept.DialogResult=DialogResult.OK;
            var dismiss=ButtonAt("Отмена",width-Pad-Gap-bw*2,y,bw);
            PlaceActions(dismiss,accept,host.Px(width-host.Inset(20)),BodyTop+host.Px(y),host.Px(bw),host.Px(line),host.Px(host.ui.Gap));
            dismiss.DialogResult=DialogResult.Cancel;
            AcceptButton=CancelButton=dismiss;
            FitBody(host.Px(width),host.Px(y+line+Pad));
            Shown+=(s,e)=>dismiss.Focus();
        }
    }
    private int modalDepth;
    private OptionsDialog modalSheet;
    private partial class OptionsDialog {
        private Control anchor;
        private readonly DialogHeader header;
        private Control footerAnchor;
        private int sectionY=-1;
        internal void BodyRule(int y){sectionY=host.Px(y);Invalidate();}
        // Secondary actions belong to the content group they affect. Only
        // editors with multiple groups need a rule before the final actions.
        internal void FooterRule(Control action){footerAnchor=action;Invalidate();}
        private void PaintFooter(Control container,Graphics g){
            int inset=host.Px(host.Inset(20))-(container==this?0:1);
            using(var pen=palette.OutlinePen(palette.line,palette.Zoom,true)){
                if(pen==null)return;
                void Rule(int y)=>g.DrawLine(pen,inset,y,container.ClientSize.Width-inset-1,y);
                if(footerAnchor!=null&&footerAnchor.Parent==container)Rule(footerAnchor.Top-host.Px(14));
                if(sectionY>=0&&container==((Control)viewport??this))Rule(sectionY+(container==this?BodyTop:-offset-clipInset));
            }
        }
        internal int ActionWidth(int available,params Control[] buttons){
            int needed=host.Px(MinimumActionWidth);
            foreach(var button in buttons){
                var face=button.Font??palette.ActionFace??Font;
                needed=Math.Max(needed,LabelPixels(button.Text,face)+host.Px(24));
            }
            int count=Math.Max(1,buttons.Length);
            return Math.Max(1,Math.Min(needed,(available-(count-1)*host.Px(Gap))/count));
        }
        // Anchor from the right using one physical width and height, so
        // rounding at fractional DPI cannot make paired buttons unequal.
        internal void PlaceActions(Control dismiss,Control accept,int right,int top,int buttonWidth,int buttonHeight,int gap){
            if(dismiss is DesktopButton left)left.ActionRow=true;
            if(accept is DesktopButton rightButton)rightButton.ActionRow=true;
            accept.Bounds=R(right-buttonWidth,top,buttonWidth,buttonHeight);
            dismiss.Bounds=R(accept.Left-gap-buttonWidth,top,buttonWidth,buttonHeight);
        }
        protected int BodyTop {get;}
        protected Size BodyLimit {
            get{
                var area=OwnerArea();
                int pad=host.Px(12);
                return new Size(Math.Max(1,area.Width-2*pad),Math.Max(1,area.Height-2*pad-BodyTop));
            }
        }
        private Rectangle OwnerArea(){
            Control owner=anchor??host;
            var screen=Screen.FromControl(owner).WorkingArea;
            var bounds=Rectangle.Intersect(owner.RectangleToScreen(owner.ClientRectangle),screen);
            return bounds.Width>=host.Px(360)&&bounds.Height>=host.Px(280)?bounds:screen;
        }
        internal OptionsDialog(Shell owner,string title,int w,int h){
            host=owner;palette=owner.c;width=w;Text=L(title);
            ShowInTaskbar=ShowIcon=MaximizeBox=MinimizeBox=false;
            FormBorderStyle=FormBorderStyle.None;StartPosition=FormStartPosition.Manual;
            AutoScaleMode=AutoScaleMode.None;
            SetStyle(ControlStyles.ResizeRedraw|ControlStyles.OptimizedDoubleBuffer,true);
            Font=owner.Face(14);BackColor=palette.paper;ForeColor=palette.ink;
            BodyTop=Math.Max(owner.Px(48),owner.Face(16,true).Height+owner.Px(18));
            FitBody(owner.Px(w),owner.Px(h));
            header=new DialogHeader(this,palette,owner.Face(16,true),L("Закрыть"),owner.Px(owner.Inset(20)),BodyTop,Close);
            Controls.Add(header);
#if PREVIEW_TEST
            if(Program.Quiet)Opacity=0;
#endif
        }
        private int requestedHeight;
        internal void FitBody(int widthPx,int heightPx){
            requestedHeight=heightPx;
            var area=Screen.FromControl(anchor??host).WorkingArea;
            ClientSize=new Size(Math.Min(widthPx,area.Width),BodyTop+Math.Min(BodyLimit.Height,heightPx));
            if(Visible)FitOverflow();
            Centre();
        }
        private void Centre(){
            var r=OwnerArea();
            var area=Screen.FromControl(anchor??host).WorkingArea;
            Location=new Point(Math.Max(area.Left,Math.Min(area.Right-Width,r.X+(r.Width-Width)/2)),
                Math.Max(area.Top,Math.Min(area.Bottom-Height,r.Y+(r.Height-Height)/2)));
        }
        protected override void OnClientSizeChanged(EventArgs e){
            base.OnClientSizeChanged(e);
            if(host!=null)ClipDialog(this,palette,host.scale);
            if(host?.modalSheet==this&&Visible){
                host.dimmedSurface=null;
                host.Invalidate();
            }
        }
        protected override void OnHandleCreated(EventArgs e){
            base.OnHandleCreated(e);
            StyleWindow(Handle,palette.light);
            int custom=1;DwmSetWindowAttribute(Handle,33,ref custom,4);
        }
        protected override void OnPaint(PaintEventArgs e){
            base.OnPaint(e);DrawDialogEdge(e.Graphics,ClientRectangle,palette,host.scale);PaintFooter(this,e.Graphics);
        }
        protected override bool ProcessCmdKey(ref Message msg,Keys keys){
            if(keys==Keys.Escape&&CancelButton==null){Close();return true;}
            return base.ProcessCmdKey(ref msg,keys);
        }
        private void FollowOwner(object sender,EventArgs e){if(!IsDisposed)Centre();}
        internal new DialogResult ShowDialog(IWin32Window owner){
            anchor=owner as Control??host;
            var parent=anchor;
            bool veil=parent==host;
            // A follow-up question takes the place of its editor. Keep a
            // single dimmed surface and restore the exact draft on Cancel.
            var prior=parent as OptionsDialog;
            bool replace=prior!=null&&prior==host.modalSheet;
            double opacity=replace?prior.Opacity:0;
            bool hide=veil&&host.search!=null&&host.search.Visible;
            if(veil){
                host.CancelHint();host.modalDepth++;host.modalSheet=this;
                host.dimmedSurface=null;
                if(hide)host.search.Hide();
                host.Invalidate();
            }
            parent.LocationChanged+=FollowOwner;parent.SizeChanged+=FollowOwner;
            try{
                Centre();
                if(replace){
                    host.modalSheet=this;host.dimmedSurface=null;
                    prior.Opacity=0;host.Invalidate();
                }
                return base.ShowDialog(owner);
            }finally{
                parent.LocationChanged-=FollowOwner;parent.SizeChanged-=FollowOwner;anchor=null;
                if(replace){
                    host.modalSheet=prior;host.dimmedSurface=null;
                    if(!prior.IsDisposed)prior.Opacity=opacity;
                    if(!host.IsDisposed)host.Invalidate();
                }
                if(veil){
                    host.modalDepth--;host.modalSheet=null;
                    if(!host.IsDisposed&&!host.closing){
                        if(hide)host.LayoutSearch();
                        host.Invalidate();
                    }
                }
            }
        }
    }
 }
}
