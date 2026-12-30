using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // All switches use the same centre, diameter, stroke and palette on
    // the main surface, in a row editor and in its local preferences.
    private static void PaintSwitch(Graphics g,Palette colors,double scale,int cx,int cy,bool on,bool hot=false,bool locked=false){
        int S(double value)=>(int)Math.Round(value*scale);
        int size=colors.Metrics.Int("toggle"),width=S(size);
        int half=Math.Min(11,(int)Math.Round(size*9d/32));
        int h=S(2*half),dot=S(2*half-8);
        var r=R(cx-width/2,cy-h/2,width,h);
        Color fill=on?colors.accent:hot?colors.offHover:colors.offTrack;
        if(locked)fill=on?colors.offEdge:colors.disabledTrack;
        else if(hot&&on)fill=colors.HoverFill(fill,colors.ink,.15);
        Color thumb=locked?(on?colors.paper:colors.disabledFill):on?colors.onThumb:colors.offThumb;
        using(var path=Rounded(r,h/2))
        using(var brush=new SolidBrush(fill))
        using(var pen=colors.OutlinePen(on||locked?fill:colors.offEdge,colors.Zoom)){
            g.FillPath(brush,path);
            if(pen!=null)g.DrawPath(pen,path);
        }
        using(var brush=new SolidBrush(thumb))
            g.FillEllipse(brush,R((on?r.Right-h:r.Left)+(h-dot)/2,r.Top+(h-dot)/2,dot,dot));
    }
    // Shared chrome and interactions. The two editors keep their own draft
    // and are the only places that know which entries must stay enabled.
    private abstract class OrderEditor : OptionsDialog {
        protected sealed class Item {
            internal readonly string name,icon,category;
            internal readonly bool on,locked;
            internal Item(string label,string glyph,bool visible,bool pinned=false,string group=null){
                name=label;icon=glyph;on=visible;locked=pinned;category=group;
            }
        }
        private Palette colors=>palette;
        private InterfaceValues ui=>colors.Metrics;
        private readonly bool tools;
        private readonly DesktopText labels=new DesktopText();
        private readonly List<Action> history=new List<Action>();
        private readonly Dictionary<string,Bitmap> images=new Dictionary<string,Bitmap>();
        private readonly DesktopButton first,second,undo,reset,accept,cancel;
        private readonly OrderSwitch option;
        private readonly OrderList list;
        private Font rowFont,noteFont,actionFont;
        private Rectangle track,noteBox;
        private double zoom,density;
        private int S(double n)=>(int)Math.Round(n*density);
        private int gap=>S(ui.Gap);
        private int iconSize=>ui.IconPixels(zoom);
        protected int Selected=>list.selected;
        protected bool Option=>option.Checked;
        protected virtual bool SecondGroup=>false;
        protected virtual bool CanApply=>true;
        protected virtual string Hint=>L("Пробел меняет видимость. Ctrl + ↑/↓ меняет порядок.");
        protected abstract Item[] ReadRows();
        protected abstract void Choose(bool other);
        protected abstract void RestoreDefault();
        protected abstract void Reorder(int from,int to);
        protected abstract void Toggle(int index,bool on);
        protected abstract void ChangeOption(bool on);
        private string warning;
        private bool arranging;
        private DesktopButton AddAction(string name,Action run,string glyph=""){
            var button=new DesktopButton(colors){Text=glyph==""?L(name):"",Name=glyph,UseMnemonic=false,ActionRow=true,
                AccessibleName=L(name),TabIndex=Controls.Count};
            if(run!=null)button.Click+=(s,e)=>run();
            Controls.Add(button);return button;
        }
        protected OrderEditor(Shell owner,string title,bool markup):base(owner,title,markup?582:510,markup?505:306){
            tools=markup;
            first=AddAction(tools?"Только основные":"Основные",()=>Choose(false));
            second=AddAction(tools?"Показать все":"Настройки",()=>Choose(true));
            if(!tools){
                first.AccessibleRole=second.AccessibleRole=AccessibleRole.PageTab;
            }
            option=new OrderSwitch(this,L(tools?"Повышенный контраст значков":"Компактная"));
            option.Click+=(s,e)=>ChangeOption(!Option);
            Controls.Add(option);
            list=new OrderList(this);
            Controls.Add(list);
            reset=AddAction("Сбросить",RestoreDefault);
            undo=AddAction("Отменить",Undo,"tune-back");undo.AccessibleDescription="Ctrl + Z";
            cancel=AddAction("Отмена",null);cancel.DialogResult=DialogResult.Cancel;CancelButton=cancel;
            accept=AddAction("Применить",null);accept.DialogResult=DialogResult.OK;AcceptButton=accept;
            accept.BackColor=colors.accent;accept.ForeColor=colors.onAccent;
            FooterRule(cancel);
            reset.BackColor=undo.BackColor=colors.paper;
            undo.Enabled=false;
#if PREVIEW_TEST
            if(Program.Quiet)Opacity=0;
#endif
        }
        protected void Remember(Action restore){
            if(history.Count==32)history.RemoveAt(0);
            history.Add(restore);undo.Enabled=true;
        }
        internal void Undo(){
            if(history.Count==0)return;
            int i=history.Count-1;var restore=history[i];history.RemoveAt(i);
            restore();undo.Enabled=history.Count>0;
        }
        protected void WarnRow(string text){
            warning=L(text);list.AccessibleDescription=warning;Invalidate(noteBox);
            list.Announce();
        }
        protected void UpdateRows(int selected,bool optionOn){
            var rows=ReadRows();
            bool resize=list.rows.Length!=rows.Length;
            option.Checked=optionOn;accept.Enabled=CanApply;warning=null;
            if(!tools){
                first.BackColor=SecondGroup?colors.SegmentTrack:colors.SegmentChoice;
                second.BackColor=SecondGroup?colors.SegmentChoice:colors.SegmentTrack;
                first.ForeColor=SecondGroup?colors.sub:colors.ink;
                second.ForeColor=SecondGroup?colors.ink:colors.sub;
            }
            list.AccessibleName=L("Порядок и видимость")+" · "+(tools?Text:SecondGroup?second.Text:first.Text);
            list.AccessibleDescription=Hint;
            list.CancelDrag();
            list.rows=rows;
            if(rowFont==null)SetScale(host.baseScale,host.scale);
            else if(resize)Arrange();
            if(IsDisposed)return;
            list.Choose(selected);list.Reordered();
            Invalidate(true);
        }
        private void ClearArt(){
            reset.Image?.Dispose();reset.Image=null;
            foreach(var image in images.Values)image?.Dispose();
            images.Clear();
        }
        private void SetScale(double text,double layout){
            zoom=text;density=layout;
            labels.ResetFonts();labels.Tracking=ui["tracking"]*zoom;
            Font Copy(int size,bool strong,string role)=>(Font)host.InterfaceFont(size,strong,role,zoom).Clone();
            rowFont?.Dispose();noteFont?.Dispose();var previous=actionFont;
            rowFont=Copy(14,false,tools?"body":"side");
            noteFont=Copy(13,false,"caption");actionFont=Copy(14,false,"action");
            foreach(var button in Controls.OfType<DesktopButton>()){
                button.DisplayZoom=zoom;button.DisplayScale=density;button.Font=actionFont;
            }
            previous?.Dispose();ClearArt();reset.Image=host.Glyph("refresh",iconSize);
            Arrange();
        }
        protected override void Dispose(bool disposing){
            if(disposing&&reset!=null){
                ClearArt();labels.Dispose();
                rowFont?.Dispose();noteFont?.Dispose();actionFont?.Dispose();
            }
            base.Dispose(disposing);
        }
        private int widthOverride=0;
        private int HintHeight(string text,int width)=>TextRenderer.MeasureText(text,noteFont,new Size(width,1000),paragraphStyle).Height;
        protected override void OnClientSizeChanged(EventArgs e){
            base.OnClientSizeChanged(e);
            if(arranging||rowFont==null||IsDisposed||Disposing)return;
            if(host.baseScale!=zoom||host.scale!=density)SetScale(host.baseScale,host.scale);
            else Arrange();
        }
        private void Arrange(){
            if(arranging||IsDisposed)return;
            arranging=true;
            try{ArrangeRows();}finally{arranging=false;}
        }
        private void ArrangeRows(){
            // Keep the main tab compact. Only the list scrolls on shorter
            // displays. Both tabs keep the same header and footer controls.
            foreach(var row in list.rows)
                if(row.icon!=null&&!images.ContainsKey(row.icon))images.Add(row.icon,host.Glyph(row.icon,iconSize));
            var screen=BodyLimit;
            int pad=S(ui.Padding+3),space=Math.Max(S(8),gap);
            int group=Math.Max(S(14),space+S(4)),footSpace=S(20);
            int WidthOf(string text,Font font)=>labels.Width(null,text,font);
            int h=Math.Max(ui.Height(density),actionFont.Height+S(12));
            int toggle=S(ui.Int("toggle"));
            int optWidth=WidthOf(option.Text,actionFont)+toggle/2+S(15)+list.switchInset;
            int firstWidth=WidthOf(first.Text,actionFont)+S(34),secondWidth=WidthOf(second.Text,actionFont)+S(34);
            int cellWidth=Math.Max(S(104),Math.Max(firstWidth,secondWidth));
            int minButtons=cellWidth*2+(tools?space:2*S(SegmentInset)+S(SegmentGap));
            int applyWidth=Math.Max(S(MinimumActionWidth),Math.Max(WidthOf(accept.Text,actionFont),WidthOf(cancel.Text,actionFont))+S(32));
            int resetWidth=WidthOf(reset.Text,actionFont)+iconSize+S(ui.IconGap+20);
            int ideal=Math.Max(S(tools?582:510),Math.Max(2*applyWidth+resetWidth+h+space*3,minButtons+optWidth+space*2)+2*pad);
            int width=Math.Min(screen.Width,widthOverride==0?ideal:widthOverride);
            int usable=width-2*pad;
            int y=BodyTop+group;
            bool stack=minButtons+space+optWidth>usable;
            int buttonWidth=stack?usable:tools?minButtons:Math.Min(usable-optWidth-space*2,Math.Max(minButtons,S(284)));
            int inset=tools?0:S(SegmentInset),between=tools?space:S(SegmentGap);
            track=R(pad,y,buttonWidth,Math.Max(h,actionFont.Height+S(6)+2*inset));
            if(!tools){first.SetSegment(track,density);second.SetSegment(track,density);}
            int half=(track.Width-2*inset-between)/2;
            first.Bounds=R(track.X+inset,track.Y+inset,half,track.Height-inset*2);
            second.Bounds=R(first.Right+between,first.Top,track.Right-inset-first.Right-between,first.Height);
            if(!stack)option.Bounds=R(width-pad-optWidth,y,optWidth,track.Height);
            y=track.Bottom+group;
            int footer=Math.Max(h,S(36));
            int noteHeight=Math.Max(HintHeight(Hint,usable)+S(4),S(24));
            int fixedHeight=y-BodyTop+space+footSpace+noteHeight+footer+pad+(stack?h+space:0);
            list.step=Math.Max(Math.Max(S(ui.Int("step")),rowFont.Height+S(12)),iconSize+S(10));
            int maxRows=Math.Max(1,(screen.Height-fixedHeight-list.padding*2)/list.step);
            int count=Math.Min(Math.Min(tools?9:10,maxRows),list.rows.Length);
            list.Bounds=R(pad,y,usable,count*list.step+list.padding*2);
            y=list.Bottom+space;
            if(stack){option.Bounds=R(pad,y,usable,h);y+=h+space;}
            noteBox=R(pad,y,usable,noteHeight);
            y=noteBox.Bottom+footSpace;
            if(2*applyWidth+resetWidth+h+space*3>usable)applyWidth=(usable-resetWidth-h-space*3)/2;
            reset.Bounds=R(pad,y,resetWidth,footer);
            undo.Bounds=R(reset.Right+space/2,y,footer,footer);
            PlaceActions(cancel,accept,width-pad,y,applyWidth,footer,space);
            FitBody(width,y+footer+pad-BodyTop);
            if(IsDisposed)return;
            list.Reveal();Invalidate(true);
        }
        protected override void OnShown(EventArgs e){
            base.OnShown(e);list.Focus();
        }
        protected override bool ProcessCmdKey(ref Message msg,Keys key){
            if(key==Keys.Escape&&list.CancelDrag())return true;
            if(key==(Keys.Control|Keys.Z)){Undo();return true;}
            if(list.Focused&&list.KeyAction(key))return true;
            if(!tools&&(first.Focused||second.Focused)&&(key==Keys.Left||key==Keys.Right)){
                bool right=key==Keys.Right;
                Choose(right);(right?second:first).Focus();return true;
            }
            return base.ProcessCmdKey(ref msg,key);
        }
        private void TextAt(Graphics g,string text,Rectangle r,Font f,Color ink,int align=0){
            if(r.Width>0&&!string.IsNullOrEmpty(text)&&!labels.Print(g,text,f,r,ink,align,true))
                TextRenderer.DrawText(g,text,f,r,ink,StyleText|(align==2?TextFormatFlags.Right:TextFormatFlags.Left));
        }
        private void Plate(Graphics g,Rectangle box,int radius,Color fill,Color? outline=null,bool focus=false){
            using(var path=Rounded(box,radius)){
                using(var brush=new SolidBrush(fill))g.FillPath(brush,path);
                if(outline.HasValue)using(var pen=focus?new Pen(colors.accent,(float)Math.Max(1,zoom)):colors.OutlinePen(outline.Value,zoom))
                    if(pen!=null)g.DrawPath(pen,path);
            }
        }
        protected override void OnPaint(PaintEventArgs e){
            base.OnPaint(e);
            if(rowFont==null)return;
            var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
            if(!tools)DesktopButton.PaintTrack(g,track,colors,density,zoom);
            string note=warning??Hint;
            var ink=warning==null?colors.sub:colors.accent;
            if(labels.Width(g,note,noteFont)<=noteBox.Width)TextAt(g,note,noteBox,noteFont,ink);
            else{
                var box=noteBox;box.Y+=Math.Max(0,(box.Height-HintHeight(note,box.Width))/2);
                TextRenderer.DrawText(g,note,noteFont,box,ink,paragraphStyle|TextFormatFlags.PreserveGraphicsClipping);
            }
        }
        private sealed class OrderSwitch : CheckBox {
            private readonly OrderEditor editor;
            private bool hot;
            internal OrderSwitch(OrderEditor owner,string text){
                editor=owner;Text=AccessibleName=text;TabIndex=owner.Controls.Count;
                Cursor=Cursors.Hand;AutoCheck=false;UseMnemonic=false;
                SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);
            }
            protected override void OnPaint(PaintEventArgs e){
                var g=e.Graphics;var c=editor.colors;
                g.Clear(c.paper);g.SmoothingMode=SmoothingMode.AntiAlias;
                int pad=editor.S(3),w=editor.S(editor.ui.Int("toggle"));
                if(Focused&&ShowFocusCues)editor.Plate(g,ClientRectangle,editor.ui.ControlRadius(editor.density),c.paper,c.accent,true);
                int cx=Width-editor.list.switchInset;
                editor.TextAt(g,Text,R(pad,0,cx-w/2-editor.S(11),Height),editor.actionFont,c.ink);
                PaintSwitch(g,c,editor.density,cx,Height/2,Checked,hot);
            }
            protected override void OnMouseEnter(EventArgs e){base.OnMouseEnter(e);hot=true;Invalidate();}
            protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);hot=false;Invalidate();}
        }
        private sealed class OrderList : Control {
            private enum Part {None,Body,Up,Down,Check,Scroll}
            private readonly OrderEditor editor;
            internal Item[] rows=Array.Empty<Item>();
            internal int selected,step;
            internal int padding=>S(SegmentInset);
            private int S(double value)=>editor.S(value);
            private int top,wheel,from=-1,to=-1,over=-1;
            private Part hover,pressed;
            private Point origin;
            private int scrollGrip;
            private readonly Timer repeat=new Timer{Interval=140};
            private int direction;
            private Palette c=>editor.colors;
            private int page=>Math.Max(1,(Height-2*padding)/Math.Max(1,step));
            private int maximum=>Math.Max(0,rows.Length-page);
            // Keep the switch axis fixed when changing tabs, including when
            // only one of the lists has a scrollbar.
            private Rectangle Row(int i)=>R(padding,padding+(i-top)*step,Width-2*padding-(maximum>0?S(8):0),step);
            internal int switchInset=>padding+S(6)+checkWidth-checkWidth/2;
            private int CheckStart=>Width-switchInset-checkWidth/2;
            private Rectangle Thumb{
                get{
                    int h=Height-2*padding;
                    int size=Math.Min(h,Math.Max(S(22),h*page/Math.Max(1,rows.Length)));
                    return R(Width-padding-S(4),padding+(h-size)*top/Math.Max(1,maximum),S(4),size);
                }
            }
            internal OrderList(OrderEditor owner){
                editor=owner;TabIndex=owner.Controls.Count;TabStop=true;AccessibleRole=AccessibleRole.List;
                SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|
                    ControlStyles.Selectable|ControlStyles.ResizeRedraw,true);
                repeat.Tick+=(s,e)=>ScrollDrag();
            }
            protected override void Dispose(bool disposing){if(disposing)repeat.Dispose();base.Dispose(disposing);}
            private void ScrollDrag(){
                if(pressed!=Part.Body||from<0||direction==0){repeat.Stop();return;}
                ScrollBy(direction);
                to=direction<0?top:Math.Min(rows.Length-1,top+page-1);
                if(top==0&&direction<0||top==maximum&&direction>0)repeat.Stop();
            }
            private void ScrollBy(int delta){top=Math.Max(0,Math.Min(maximum,top+delta));over=-1;Invalidate();}
            internal void Reveal(){
                top=Math.Max(0,Math.Min(maximum,Math.Max(selected-page+1,Math.Min(top,selected))));
                Invalidate();
            }
            internal void Announce(){if(IsHandleCreated)AccessibilityNotifyClients(AccessibleEvents.DescriptionChange,-1);}
            internal void Reordered(){
                hover=Part.None;over=-1;
                if(IsHandleCreated)AccessibilityNotifyClients(AccessibleEvents.Reorder,-1);
            }
            internal void Choose(int index){
                selected=Math.Max(0,Math.Min(index,rows.Length-1));Reveal();
                if(IsHandleCreated){
                    AccessibilityNotifyClients(AccessibleEvents.Selection,selected);
                    if(Focused)AccessibilityNotifyClients(AccessibleEvents.Focus,selected);
                }
            }
            protected override void OnGotFocus(EventArgs e){base.OnGotFocus(e);Reveal();}
            protected override void OnLostFocus(EventArgs e){base.OnLostFocus(e);Invalidate();}
            protected override void OnKeyPress(KeyPressEventArgs e){
                base.OnKeyPress(e);
                if(e.Handled||char.IsControl(e.KeyChar)||char.IsWhiteSpace(e.KeyChar))return;
                for(int i=1;i<=rows.Length;i++){
                    int index=(selected+i)%rows.Length;
                    if(!rows[index].name.StartsWith(e.KeyChar.ToString(),StringComparison.CurrentCultureIgnoreCase))continue;
                    Choose(index);e.Handled=true;break;
                }
            }
            private void ToggleAt(int i){
                if(i<0||i>=rows.Length)return;
                editor.Toggle(i,!rows[i].on);
                if(IsHandleCreated)AccessibilityNotifyClients(AccessibleEvents.StateChange,i);
            }
            internal bool KeyAction(Keys key){
                switch(key){
                    case Keys.Space:ToggleAt(selected);break;
                    case Keys.Home:Choose(0);break;
                    case Keys.End:Choose(rows.Length-1);break;
                    case Keys.PageUp:Choose(selected-page);break;
                    case Keys.PageDown:Choose(selected+page);break;
                    case Keys.Up:Choose(selected-1);break;
                    case Keys.Down:Choose(selected+1);break;
                    case Keys.Alt|Keys.Up:case Keys.Control|Keys.Up:editor.Reorder(selected,selected-1);break;
                    case Keys.Alt|Keys.Down:case Keys.Control|Keys.Down:editor.Reorder(selected,selected+1);break;
                    default:return false;
                }
                return true;
            }
            protected override void OnMouseWheel(MouseEventArgs e){
                if(pressed!=Part.None)return;
                wheel+=e.Delta;int stepCount=wheel/120;wheel%=120;
                int lines=SystemInformation.MouseWheelScrollLines;
                ScrollBy(-stepCount*(lines<0?page:Math.Max(1,lines)));
            }
            private int checkWidth=>S(editor.ui.Int("toggle")+22);
            private int arrowWidth=>Math.Min(step,S(32));
            private Part Hit(Point p,out int index){
                index=-1;
                if(!ClientRectangle.Contains(p))return Part.None;
                if(maximum>0&&p.X>=Row(top).Right)return Part.Scroll;
                if(p.Y<padding||p.Y>=Height-padding)return Part.None;
                int i=top+(p.Y-padding)/Math.Max(1,step);
                if(i>=rows.Length||!Row(i).Contains(p))return Part.None;
                index=i;
                int distance=CheckStart-p.X;
                if(distance<=0)return Part.Check;
                if(distance<=arrowWidth)return Part.Down;
                if(distance<=arrowWidth*2)return Part.Up;
                return Part.Body;
            }
            private void Hover(Point p){
                var hit=Hit(p,out int index);
                if(index==over&&hover==hit)return;
                over=index;hover=hit;
                Cursor=hit==Part.Body?Cursors.SizeNS:hit==Part.None||hit==Part.Scroll?Cursors.Default:Cursors.Hand;
                Invalidate();
            }
            protected override void OnMouseLeave(EventArgs e){
                base.OnMouseLeave(e);over=-1;hover=Part.None;Invalidate();
            }
            protected override void OnMouseDown(MouseEventArgs e){
                base.OnMouseDown(e);
                if(e.Button!=MouseButtons.Left)return;
                var part=Hit(e.Location,out int index);
                if(part==Part.None)return;
                // Keep the row under the pointer even if keyboard selection
                // had been scrolled out of view before the list gained focus.
                if(index>=0)Choose(index);
                Focus();origin=e.Location;
                if(part==Part.Scroll){
                    var thumb=Thumb;
                    if(e.Y<thumb.Top||e.Y>=thumb.Bottom){ScrollBy(e.Y<thumb.Top?-page:page);return;}
                    scrollGrip=e.Y-thumb.Top;
                }
                pressed=part;from=index;
                if(!Program.Quiet)Capture=true;
                Invalidate();
            }
            protected override void OnMouseMove(MouseEventArgs e){
                base.OnMouseMove(e);
                if(pressed==Part.Scroll){
                    int travel=Height-2*padding-Thumb.Height;
                    if(travel>0)ScrollBy((int)Math.Round((e.Y-padding-scrollGrip)*(double)maximum/travel)-top);
                    return;
                }
                if(pressed!=Part.Body||from<0){Hover(e.Location);return;}
                if(to<0&&Math.Abs(e.Y-origin.Y)<SystemInformation.DragSize.Height/2)return;
                int edge=padding+step/4;
                direction=e.Y<edge&&top>0?-1:e.Y>=Height-edge&&top<maximum?1:0;
                repeat.Enabled=direction!=0&&e.X>=0&&e.X<Width;
                to=Math.Min(rows.Length-1,top+Math.Max(0,Math.Min(page-1,(e.Y-padding)/step)));
                Cursor=Cursors.SizeNS;
                Invalidate();
            }
            internal bool CancelDrag(bool restore=true){
                if(pressed==Part.None)return false;
                if(restore&&from>=0)Reveal();
                repeat.Stop();from=to=-1;pressed=Part.None;
                if(Capture)Capture=false;Invalidate();return true;
            }
            protected override void OnMouseCaptureChanged(EventArgs e){
                if(!Capture)CancelDrag();
                base.OnMouseCaptureChanged(e);
            }
            protected override void OnMouseUp(MouseEventArgs e){
                base.OnMouseUp(e);
                if(e.Button!=MouseButtons.Left)return;
                var part=pressed;int start=from,finish=to;
                CancelDrag(false);
                if(start<0)return;
                if(part==Part.Body&&finish>=0&&e.X>=0&&e.X<Width){
                    editor.Reorder(start,finish);Reveal();
                }
                else if(part==Hit(e.Location,out int index)&&index==start){
                    if(part==Part.Check)ToggleAt(start);
                    if(part==Part.Up||part==Part.Down)editor.Reorder(start,start+(part==Part.Up?-1:1));
                }
                Hover(e.Location);
            }
            private void Arrow(Graphics g,Rectangle r,int i,bool up){
                bool enabled=up?i>0:i<rows.Length-1;
                var part=up?Part.Up:Part.Down;
                bool hot=enabled&&over==i&&hover==part;
                if(hot)editor.Plate(g,Inside(r,Math.Max(1,S(2))),editor.ui.ItemRadius(editor.density),
                    Blend(c.card,c.ink,pressed==part?.2:.1));
                float cx=r.X+(r.Width-1)*.5f,cy=r.Y+(r.Height-1)*.5f,leg=S(4),dy=(up?1:-1)*leg*.5f;
                using(var pen=new Pen(!enabled?c.muted:hot?c.ink:c.sub,(float)Math.Max(1,editor.zoom*editor.ui["arrow"]))){
                    pen.StartCap=pen.EndCap=LineCap.Round;pen.LineJoin=LineJoin.Round;
                    g.DrawLines(pen,new[]{new PointF(cx-leg,cy+dy),new PointF(cx,cy-dy),new PointF(cx+leg,cy+dy)});
                }
            }
            protected override void OnPaint(PaintEventArgs e){
                if(step<1)return;
                var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(c.paper);
                int radius=S(editor.ui.Corner(12)),inner=InterfaceValues.InsetRadius(radius,padding);
                bool focus=Focused&&ShowFocusCues;
                editor.Plate(g,ClientRectangle,radius,c.card,focus?c.accent:c.line,focus);
                int glyph=editor.iconSize;
                int end=Math.Min(rows.Length,top+page);
                for(int i=top;i<end;i++){
                    var r=Row(i);int mid=r.Top+r.Height/2;
                    var item=rows[i];bool chosen=selected==i,hot=over==i;
                    bool active=chosen||hot;
                    int right=CheckStart;
                    if(active)editor.Plate(g,Inside(r,S(1)),inner,chosen?c.active:c.hover);
                    if(chosen)editor.Plate(g,R(r.X+S(1),mid-S(8),Math.Max(2,S(2)),S(16)),S(1),c.accent);
                    int grip=r.Left+S(14);
                    using(var brush=new SolidBrush(chosen?c.sub:c.muted)){
                        float size=Math.Max(1,(float)(editor.zoom*1.8));
                        for(int a=0;a<2;a++)for(int b=-1;b<=1;b++)
                            g.FillEllipse(brush,grip+a*S(4)-size/2,mid+b*S(4)-size/2,size,size);
                    }
                    int x=grip+S(18);
                    if(item.icon!=null&&editor.images.TryGetValue(item.icon,out var image)&&image!=null){
                        var icon=R(x,mid-glyph/2,glyph,glyph);
                        if(editor.tools&&editor.Option)editor.Plate(g,Inside(icon,-S(4)),editor.ui.ControlRadius(editor.density),c.frame,c.line);
                        g.DrawImageUnscaled(image,icon.Location);
                    }
                    x+=glyph+S(editor.ui.IconGap+2);
                    int textEnd=right-(active?2*arrowWidth:0)-S(6);
                    if(chosen&&!string.IsNullOrEmpty(item.category)){
                        int width=editor.labels.Width(g,item.category,editor.noteFont);
                        if(textEnd-x-width-S(16)>=editor.labels.Width(g,item.name,editor.rowFont)){
                            editor.TextAt(g,item.category,R(textEnd-width,r.Top,width,r.Height),editor.noteFont,c.sub,2);
                            textEnd-=width+S(16);
                        }
                    }
                    editor.TextAt(g,item.name,R(x,r.Y,textEnd-x,r.Height),editor.rowFont,item.on?c.ink:c.sub);
                    if(active){
                        Arrow(g,R(right-2*arrowWidth,mid-arrowWidth/2,arrowWidth,arrowWidth),i,true);
                        Arrow(g,R(right-arrowWidth,mid-arrowWidth/2,arrowWidth,arrowWidth),i,false);
                    }
                    PaintSwitch(g,c,editor.density,right+checkWidth/2,mid,item.on,hot&&hover==Part.Check,item.locked);
                }
                if(maximum>0)editor.Plate(g,Thumb,S(2),Blend(c.card,c.ink,pressed==Part.Scroll||hover==Part.Scroll?.55:.27));
                if(to>=top&&to<end&&from!=to){
                    var r=Row(to);int y=from<to?r.Bottom:r.Top;
                    using(var pen=new Pen(c.accent,Math.Max(2,S(2))))g.DrawLine(pen,r.Left+S(4),y,r.Right-S(4),y);
                }
            }
            protected override AccessibleObject CreateAccessibilityInstance()=>new ListAccess(this);
            private sealed class ListAccess : ControlAccessibleObject {
                private readonly OrderList owner;
                internal ListAccess(OrderList list):base(list){owner=list;}
                public override int GetChildCount()=>owner.rows.Length;
                public override AccessibleObject GetChild(int i)=>i<0||i>=GetChildCount()?null:new RowAccess(owner,i);
                public override AccessibleObject GetSelected()=>GetChild(owner.selected);
                public override AccessibleObject GetFocused()=>owner.Focused?GetSelected():null;
                public override AccessibleObject HitTest(int x,int y){
                    owner.Hit(owner.PointToClient(new Point(x,y)),out int index);
                    return GetChild(index)??base.HitTest(x,y);
                }
            }
            private sealed class RowAccess : AccessibleObject {
                private readonly OrderList list;
                private readonly int index;
                internal RowAccess(OrderList owner,int row){list=owner;index=row;}
                private Item item=>index<list.rows.Length?list.rows[index]:null;
                public override string Name{get=>item?.name??"";set{}}
                public override string Description=>list.AccessibleDescription;
                public override string DefaultAction=>item==null||item.locked?"":list.editor.L(item.on?"Скрыть":"Показать");
                public override AccessibleRole Role=>AccessibleRole.CheckButton;
                public override AccessibleObject Parent=>list.AccessibilityObject;
                public override Rectangle Bounds=>item==null?Rectangle.Empty:list.RectangleToScreen(list.Row(index));
                public override AccessibleStates State{
                    get{
                        if(item==null)return AccessibleStates.Unavailable;
                        var state=AccessibleStates.Selectable|AccessibleStates.Focusable;
                        if(item.on)state|=AccessibleStates.Checked;
                        if(item.locked)state|=AccessibleStates.ReadOnly;
                        if(index<list.top||index>=list.top+list.page)state|=AccessibleStates.Offscreen;
                        if(index==list.selected)state|=AccessibleStates.Selected|(list.Focused?AccessibleStates.Focused:0);
                        return state;
                    }
                }
                public override void DoDefaultAction(){
                    if(item!=null&&!item.locked)list.BeginInvoke(new Action(()=>{list.Choose(index);list.ToggleAt(index);}));
                }
                public override void Select(AccessibleSelection flags){
                    if(item!=null)list.BeginInvoke(new Action(()=>{
                        list.Choose(index);if((flags&AccessibleSelection.TakeFocus)!=0)list.Focus();
                    }));
                }
            }
#if PREVIEW_TEST
            private void BeginDrag(int a){
                Choose(a);
                var start=Row(a);
                OnMouseDown(new MouseEventArgs(MouseButtons.Left,1,start.Left+S(22),start.Top+step/2,0));
            }
            internal bool TestAutoScroll(){
                if(maximum==0)return false;
                BeginDrag(0);
                OnMouseMove(new MouseEventArgs(MouseButtons.Left,1,Width/2,Height-1,0));
                if(!repeat.Enabled)return false;
                ScrollDrag();bool down=top==1&&to==page;
                OnMouseMove(new MouseEventArgs(MouseButtons.Left,1,Width/2,0,0));
                ScrollDrag();CancelDrag();
                return down&&top==0&&!repeat.Enabled;
            }
            internal void Drag(int a,int b,int cancel=0){
                BeginDrag(a);
                if(b>top+page-1||b<top){
                    // Cross the drag threshold before advancing the viewport.
                    // Adjacent rows can occupy the same screen pixel afterwards.
                    OnMouseMove(new MouseEventArgs(MouseButtons.Left,1,Width/2,b<top?0:Height-1,0));
                    for(int i=0;i<rows.Length&&(b<top||b>top+page-1)&&repeat.Enabled;i++)ScrollDrag();
                }
                var end=Row(b);
                var ev=new MouseEventArgs(MouseButtons.Left,1,end.Left+S(22),end.Top+step/2,0);
                OnMouseMove(ev);
                if(cancel==1){var msg=Message.Create(Handle,0x100,(IntPtr)Keys.Escape,IntPtr.Zero);editor.ProcessCmdKey(ref msg,Keys.Escape);}
                if(cancel==2)OnMouseCaptureChanged(EventArgs.Empty);
                OnMouseUp(ev);
            }
#endif
        }
#if PREVIEW_TEST
        internal void Drag(int from,int to,int cancel=0)=>list.Drag(from,to,cancel);
        internal bool TestAutoScroll()=>list.TestAutoScroll();
        internal int PreviewCount=>images.Values.Count(i=>i!=null);
        internal void TestWidth(int w){widthOverride=S(w);Arrange();}
        internal void TestSelect(int index)=>list.Choose(index);
        internal bool TestKey(Keys key)=>list.KeyAction(key);
        internal AccessibleObject TestItems=>list.AccessibilityObject;
        internal void ReviewLabels(){
            foreach(var button in new[]{first,second,reset,cancel,accept})
                host.ReviewText(button.Text,host.Unit(button.Width-(button.Image?.Width??0)-button.ImageGap)-5,14,false,"action");
            host.ReviewText(option.Text,host.Unit(option.Width)-ui.Int("toggle")-12,14,false,"action");
            int available=host.Unit(list.Width-iconSize)-2*SegmentInset-10-32-ui.IconGap-8-ui.Int("toggle")-22-64;
            foreach(var row in list.rows)host.ReviewText(row.name,available,14,false,tools?"body":"side");
        }
        internal bool TestBounds(){
            var visible=new Control[]{first,second,option,list,undo,reset,cancel,accept};
            return list.Left==noteBox.Left&&list.Right==option.Right&&list.Right==accept.Right&&
                cancel.Size==accept.Size&&cancel.Top==accept.Top&&list.Left==reset.Left&&
                visible.All(a=>ClientRectangle.Contains(a.Bounds)&&!visible.Any(b=>a!=b&&a.Bounds.IntersectsWith(b.Bounds))
                &&!a.Bounds.IntersectsWith(noteBox)&&a.Top>=BodyTop&&a.Width>0&&a.Height>0);
        }
#endif
    }
 }
}
