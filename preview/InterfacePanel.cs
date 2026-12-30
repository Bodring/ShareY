using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // A separate tool window keeps the target page at its real size and lets
    // the user inspect other pages, menus and DPI contexts during a trial.
    private sealed class InterfacePanel : Form {
        private readonly Shell host;
        private readonly Palette palette;
        private readonly InterfaceValues original;
        private InterfaceValues current,dragStart;
        private bool before,saved;
        private readonly List<InterfaceValues> undo=new List<InterfaceValues>(),redo=new List<InterfaceValues>();
        private readonly DesktopButton groups,previous,next,compare,paste,copy,cancel,save;
        private readonly DesktopLabel message;
        private readonly SliderList list;
        private readonly double[] positions=new double[InterfaceValues.Groups.Length];
        private DialogHeader header;
        private double factor=1;
        private Font regular,small,medium,action;
        private bool arranging;
        private Rectangle workArea;
        private readonly DesktopText painter=new DesktopText();
        private int chosen=-1;
        private ContextMenuStrip menu;
        private readonly InterfaceValues[] presets={InterfaceValues.Default,InterfaceValues.Preset(0),InterfaceValues.Preset(2)};
        private int S(double x)=>(int)Math.Round(x*factor);
        private string L(string s)=>host.T(s);
        private DesktopButton CommandAt(Control parent,string title,Rectangle bounds,Action run,string name=""){
            var button=new DesktopButton(palette){Text=L(title),Name=name,UseMnemonic=false,Bounds=bounds,
                AccessibleName=L(title),Font=action??Font};
            button.MouseWheel+=ScrollWheel;
            if(run!=null)button.Click+=(s,e)=>run();
            parent.Controls.Add(button);
            return button;
        }
        internal InterfacePanel(Shell owner){
            host=owner;palette=owner.c.Copy();original=current=owner.ui;
#if PREVIEW_TEST
            if(Program.Quiet)Opacity=0;
#endif
            Text=L("Размеры и линии");
            StartPosition=FormStartPosition.Manual;FormBorderStyle=FormBorderStyle.None;
            ShowInTaskbar=ShowIcon=MaximizeBox=MinimizeBox=false;
            AutoScaleMode=AutoScaleMode.None;
            SetStyle(ControlStyles.ResizeRedraw|ControlStyles.OptimizedDoubleBuffer,true);
            BackColor=palette.paper;ForeColor=palette.ink;KeyPreview=true;
            groups=CommandAt(this,"Основные",Rectangle.Empty,ShowGroups,"tune-menu");
            compare=CommandAt(this,"До",Rectangle.Empty,null,"tune-before");
            compare.AccessibleDescription=L("Удерживайте для сравнения.");
            compare.MouseDown+=(s,e)=>{if(e.Button==MouseButtons.Left)Hold(true);};
            compare.MouseUp+=(s,e)=>Hold(false);
            compare.MouseCaptureChanged+=(s,e)=>{if(!compare.Capture)Hold(false);};
            compare.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Space)Hold(true);};
            compare.KeyUp+=(s,e)=>{if(e.KeyCode==Keys.Space)Hold(false);};
            compare.LostFocus+=(s,e)=>Hold(false);
            previous=CommandAt(this,"Отменить изменение",Rectangle.Empty,()=>Undo(false),"tune-back");
            next=CommandAt(this,"Повторить изменение",Rectangle.Empty,()=>Undo(true),"tune-next");
            list=new SliderList(this);
            Controls.Add(list);
            message=new DesktopLabel{ForeColor=palette.sub,TextAlign=ContentAlignment.MiddleLeft};
            Controls.Add(message);
            paste=CommandAt(this,"Вставить",Rectangle.Empty,Paste,"tune-paste");
            copy=CommandAt(this,"Скопировать параметры",Rectangle.Empty,Copy,"tune-copy");
            cancel=CommandAt(this,"Отмена",Rectangle.Empty,Close,"tune-cancel");
            save=CommandAt(this,"Сохранить",Rectangle.Empty,Save,"tune-save");
            save.BackColor=palette.accent;save.ForeColor=palette.onAccent;
            CancelButton=cancel;
            Deactivate+=(s,e)=>Hold(false);
            Arrange(Screen.FromControl(owner).WorkingArea,GetDpiForWindow(owner.Handle)/96d,null);
        }
        private string Hint=>L("Число сбрасывает настройку. Удерживайте «До».");
        private void Arrange(Rectangle area,double dpi,Point? desired){
            if(arranging||IsDisposed||Disposing)return;
            arranging=true;
            SuspendLayout();
            try{
                workArea=area;
                menu?.Dispose();menu=null;
                if(chosen>=0)positions[chosen]=list.Offset/factor;
                string focus=list.Rows.Controls.Cast<Control>().FirstOrDefault(item=>item.ContainsFocus)?.Name;
                var stale=new[]{regular,small,medium,action};
                // A draft must never resize the slider under the pointer. Base
                // the tool itself on its opening values and its own monitor.
                factor=Math.Min(dpi,Math.Min(area.Width/390d,area.Height/378d));
                Font PanelFont(Font prior,string role,int size,bool bold=false){
                    double n=Math.Max(size-2,Math.Min(size+2,original.TextSize(role,size)));
                    var face=host.FacePx(Math.Max(8,S(n)),original.Weight(role,bold));
                    return face.Equals(prior)?prior:(Font)face.Clone();
                }
                regular=PanelFont(regular,"body",14);small=PanelFont(small,"caption",13);
                action=PanelFont(action,"action",14);medium=PanelFont(medium,"section",16,true);
                palette.ActionFace=action;palette.Zoom=factor;
                painter.ResetFonts();painter.Tracking=original["tracking"]*factor;
                Font=regular;
                foreach(var b in Controls.OfType<DesktopButton>())b.Font=action;
                message.Font=small;message.Tracking=painter.Tracking;
                int pad=S(14),h=S(35),gap=S(7),headerHeight=S(48),row=S(64);
                int top=headerHeight+S(12),viewTop=top+h+S(11),footer=S(34)+h*2+gap+pad;
                int beforeWidth,preferred;
                using(var image=new Bitmap(1,1))
                using(var g=Graphics.FromImage(image)){
                    int Measure(string s,Font f)=>painter.Width(g,s,f);
                    beforeWidth=Math.Max(S(60),Measure(compare.Text,action)+S(22));
                    int toolbar=InterfaceValues.Groups.Max(s=>Measure(L(s),action))+h*4/3+beforeWidth+2*h+3*gap;
                    int fields=InterfaceValues.Fields.Max(f=>Measure(L(f.Title),small)+S(f.Type?136:87));
                    preferred=2*pad+Math.Max(Math.Max(toolbar,fields),Math.Max(Measure(Hint,small),
                        2*(Measure(copy.Text,action)+S(20))+gap));
                }
                int width=Math.Min(area.Width,Math.Max(S(382),Math.Min(S(476),preferred)));
                int mainRows=1+InterfaceValues.Fields.Count(f=>f.Group==InterfaceValues.Groups[0]);
                int count=Math.Max(2,Math.Min(mainRows,(area.Height-S(16)-viewTop-footer)/row));
                int height=Math.Min(area.Height,viewTop+row*count+footer);
                int x=desired?.X??host.Right+S(10),y=desired?.Y??host.Top+(host.Height-height)/2;
                if(!desired.HasValue){
                    if(x+width>area.Right)x=host.Left-width-S(10);
                    if(x<area.Left)x=host.Right-width-S(16);
                }
                Bounds=R(Math.Max(area.Left,Math.Min(area.Right-width,x)),Math.Max(area.Top,Math.Min(area.Bottom-height,y)),width,height);
                header?.Dispose();
                header=new DialogHeader(this,palette,medium,L("Закрыть"),pad,headerHeight,Close,true);
                Controls.Add(header);
                int right=width-pad;
                next.Bounds=R(right-h,top,h,h);
                previous.Bounds=R(next.Left-gap-h,top,h,h);
                compare.Bounds=R(previous.Left-gap-beforeWidth,top,beforeWidth,h);
                groups.Bounds=R(pad,top,compare.Left-gap-pad,h);
                list.Bounds=R(1,viewTop,width-2,height-viewTop-footer);
                int bottom=height-pad-h,half=(width-2*pad-gap)/2;
                message.Bounds=R(pad,list.Bottom+1,width-2*pad,bottom-h-gap-list.Bottom-1);
                paste.Bounds=R(pad,bottom-h-gap,half,h);
                copy.Bounds=R(paste.Right+gap,paste.Top,right-paste.Right-gap,h);
                cancel.Bounds=R(pad,bottom,half,h);
                save.Bounds=R(copy.Left,bottom,copy.Width,h);
                ShowGroup(Math.Max(0,chosen),true);
                if(focus!=null)list.Rows.Controls[focus]?.Focus();
                foreach(var font in stale)if(font!=regular&&font!=small&&font!=action&&font!=medium)font?.Dispose();
                ClipDialog(this,palette,factor);
            }finally{ResumeLayout(true);arranging=false;}
        }
        protected override void OnDpiChanged(DpiChangedEventArgs e){
            e.Cancel=true;
            base.OnDpiChanged(e);
            if(list!=null)Arrange(Screen.FromRectangle(e.SuggestedRectangle).WorkingArea,e.DeviceDpiNew/96d,e.SuggestedRectangle.Location);
        }
        internal void FitToScreen(){
            if(!IsHandleCreated||arranging||Disposing||IsDisposed)return;
            var area=Screen.FromControl(this).WorkingArea;
            if(area!=workArea)Arrange(area,GetDpiForWindow(Handle)/96d,Location);
            else if(!area.Contains(Bounds))
                Location=new Point(Math.Max(area.Left,Math.Min(area.Right-Width,Left)),Math.Max(area.Top,Math.Min(area.Bottom-Height,Top)));
        }
        protected override void OnResizeEnd(EventArgs e){
            base.OnResizeEnd(e);FitToScreen();
        }
        protected override void WndProc(ref Message m){
            base.WndProc(ref m);
            if(list!=null&&(m.Msg==0x7e||m.Msg==0x1a&&m.WParam==(IntPtr)0x2f))FitToScreen();
        }
        protected override void OnClientSizeChanged(EventArgs e){
            base.OnClientSizeChanged(e);
            if(palette!=null&&!arranging)ClipDialog(this,palette,factor);
        }
        protected override void OnHandleCreated(EventArgs e){
            base.OnHandleCreated(e);
            if(palette==null)return;
            StyleWindow(Handle,palette.light);
            int custom=1;DwmSetWindowAttribute(Handle,33,ref custom,4);
        }
        protected override void OnPaint(PaintEventArgs e){
            base.OnPaint(e);
            DrawDialogEdge(e.Graphics,ClientRectangle,palette,factor);
            using(var line=palette.OutlinePen(palette.line,factor,true))
                if(line!=null)e.Graphics.DrawLine(line,S(14),list.Bottom,Width-S(14),list.Bottom);
        }
        private void ShowGroups(){
            menu?.Dispose();
            var rows=InterfaceValues.Groups.Select((name,i)=>new MenuRow(L(name),()=>ShowGroup(i),chosen==i)).ToList();
            menu=host.CreateMenu(this,rows,factor*current.Density,textScale:factor);
            OpenMenu(this,menu,groups.Bounds,false,S(4));
        }
        private DesktopButton[] presetButtons;
        internal void ShowGroup(int index,bool reflow=false){
            if(chosen>=0&&!reflow)positions[chosen]=list.Offset/factor;
            chosen=index;
            groups.Text=groups.AccessibleName=L(InterfaceValues.Groups[index]);
            var rows=list.Rows;
            rows.SuspendLayout();
            try{
                while(rows.Controls.Count>0)rows.Controls[0].Dispose();
                int height=0,width=ClientSize.Width-2*S(14);
                presetButtons=null;
                if(index==0){
                    var names=new[]{"Update 3","Update 2","Компактно"};
                    // On short displays keep the preset strip on the same
                    // row grid, so each wheel step exposes whole sliders.
                    bool compact=list.Height<(1+InterfaceValues.Fields.Count(f=>f.Group==InterfaceValues.Groups[0]))*S(64);
                    var track=new PresetStrip(this){Bounds=R(0,compact?S(6):0,width,S(37))};
                    rows.Controls.Add(track);
                    presetButtons=new DesktopButton[names.Length];
                    var outer=R(0,0,(int)Math.Round(width/factor),37);
                    for(int i=0;i<names.Length;i++){
                        int n=i;
                        var cell=SegmentPixels(outer,SegmentRect(outer,i,names.Length),factor);
                        var b=CommandAt(track,names[i],cell,()=>Change(presets[n]),"tune-preset-"+n);
                        b.Segment=true;b.Font=action;b.DisplayScale=factor;
                        b.Enter+=(s,e)=>list.Reveal(track);
                        presetButtons[i]=b;
                    }
                    height=compact?S(64):S(48);
                }
                foreach(var item in InterfaceValues.Fields.Where(f=>f.Group==InterfaceValues.Groups[index])){
                    var slider=new InterfaceSlider(this,item){Bounds=R(0,height,width,S(64))};
                    slider.Enter+=(s,e)=>list.Reveal(slider);
                    rows.Controls.Add(slider);
                    height+=slider.Height;
                }
                rows.Size=new Size(width,height);
                list.ScrollTo(S(positions[index]));
            }finally{rows.ResumeLayout(true);}
            RefreshValues();
        }
        private void RefreshValues(){
            // Keep the editor layout stable while showing the button shape live.
            if(palette.Metrics["buttonRound"]!=current["buttonRound"]){
                palette.Metrics=palette.Metrics.Copy();
                palette.Metrics.Set("buttonRound",current["buttonRound"]);
                Invalidate(true);
            }
            previous.Enabled=undo.Count!=0;next.Enabled=redo.Count!=0;
            foreach(var slider in list.Rows.Controls.OfType<InterfaceSlider>())slider.Sync();
            if(presetButtons!=null)for(int n=0;n<presetButtons.Length;n++){
                bool selected=current.Same(presets[n]);
                presetButtons[n].BackColor=selected?palette.active:palette.frame;
                presetButtons[n].ForeColor=selected?palette.ink:palette.sub;
            }
            message.Text=Hint;
        }
        private sealed class PresetStrip:Panel {
            private readonly InterfacePanel panel;
            internal PresetStrip(InterfacePanel owner){
                panel=owner;BackColor=owner.palette.paper;
                SetStyle(ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);
            }
            protected override void OnPaint(PaintEventArgs e){
                var p=panel.palette;var g=e.Graphics;
                g.SmoothingMode=SmoothingMode.AntiAlias;
                using(var track=Rounded(ClientRectangle,p.Metrics.ButtonRadius(Width,Height,p.Metrics.GroupRadius(panel.factor))))
                using(var fill=new SolidBrush(p.frame))
                using(var pen=p.OutlinePen(p.line,panel.factor)){
                    g.FillPath(fill,track);
                    if(pen!=null)g.DrawPath(pen,track);
                }
            }
        }
        // Clip native keyboard-accessible controls by moving a single child.
        // The standard Windows scroll bar can otherwise cover the last field.
        private sealed class SliderList:Panel {
            internal readonly Panel Rows=new Panel{TabStop=false};
            private readonly InterfacePanel panel;
            private int dragAt,wheel;
            private bool sliding;
            private int S(double n)=>panel.S(n);
            private int Limit=>Math.Max(0,Rows.Height-Height);
            internal int Offset=>-Rows.Top;
            internal SliderList(InterfacePanel owner){
                panel=owner;TabStop=false;
                MouseWheel+=owner.ScrollWheel;Rows.MouseWheel+=owner.ScrollWheel;
                SetStyle(ControlStyles.UserPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);
                Controls.Add(Rows);
            }
            private Rectangle Thumb{
                get{
                    int h=Math.Min(Height,Math.Max(S(28),Height*Height/Math.Max(1,Rows.Height)));
                    return R(Width-S(9),(Height-h)*Offset/Math.Max(1,Limit),S(5),h);
                }
            }
            internal void ScrollTo(int position){
                Rows.Location=new Point(S(14)-1,-Math.Min(Limit,Math.Max(0,position)));
                Invalidate();
            }
            internal void Reveal(Control row){
                if(MouseButtons!=MouseButtons.None)return;
                if(row.Top<Offset)ScrollTo(row.Top);
                else if(row.Bottom>Offset+Height)ScrollTo(row.Bottom-Height);
            }
            internal void Wheel(int delta){
                if(Limit==0||panel.dragStart!=null||sliding)return;
                wheel+=delta*S(64);
                ScrollTo(Offset-wheel/120);
                wheel%=120;
            }
            protected override void OnMouseDown(MouseEventArgs e){
                base.OnMouseDown(e);
                if(e.Button!=MouseButtons.Left||Limit==0||e.X<Rows.Right)return;
                var thumb=Thumb;
                dragAt=e.Y>=thumb.Top&&e.Y<thumb.Bottom?e.Y-thumb.Y:thumb.Height/2;
                sliding=true;Capture=true;Seek(e.Y);
            }
            private void Seek(int y)=>ScrollTo((int)Math.Round((y-dragAt)*(double)Limit/Math.Max(1,Height-Thumb.Height)));
            protected override void OnMouseMove(MouseEventArgs e){
                base.OnMouseMove(e);if(sliding)Seek(e.Y);
            }
            protected override void OnMouseUp(MouseEventArgs e){
                if(sliding&&e.Button==MouseButtons.Left){Seek(e.Y);Capture=false;}
                base.OnMouseUp(e);
            }
            protected override void OnMouseCaptureChanged(EventArgs e){
                base.OnMouseCaptureChanged(e);
                if(!Capture){sliding=false;Invalidate();}
            }
            protected override void OnPaint(PaintEventArgs e){
                base.OnPaint(e);
                if(Limit==0)return;
                var p=panel.palette;
                e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
                using(var thumb=Rounded(Thumb,S(3)))
                using(var brush=new SolidBrush(Blend(p.paper,p.ink,sliding?.52:.26)))e.Graphics.FillPath(brush,thumb);
            }
        }
        private void ScrollWheel(object sender,MouseEventArgs e){
            if(e is HandledMouseEventArgs prior&&prior.Handled)return;
            list.Wheel(e.Delta);
            if(e is HandledMouseEventArgs handled)handled.Handled=true;
        }
        protected override void OnMouseWheel(MouseEventArgs e){
            ScrollWheel(this,e);
            base.OnMouseWheel(e);
        }
        internal void Hold(bool flag){
            if(before==flag)return;
            before=flag;
            host.PreviewMetrics(before?original:current);
            compare.BackColor=flag?palette.active:palette.button;
        }
        private void Remember(InterfaceValues state){
            if(state==null||current.Same(state))return;
            if(undo.Count>=64)undo.RemoveAt(0);
            undo.Add(state);redo.Clear();
        }
        internal void Change(InterfaceValues updated){
            if(before||current.Same(updated))return;
            var old=current;
            current=updated;
            if(dragStart==null)Remember(old);
            host.PreviewMetrics(current);RefreshValues();
        }
        private void EndDrag(){
            if(dragStart==null)return;
            Remember(dragStart);dragStart=null;RefreshValues();
        }
        internal void Undo(bool forward){
            if(dragStart!=null||before)return;
            var history=forward?redo:undo;
            if(history.Count==0)return;
            (forward?undo:redo).Add(current);
            current=history[history.Count-1];history.RemoveAt(history.Count-1);
            host.PreviewMetrics(current);RefreshValues();
        }
        internal void Import(string value){
            try{Change(InterfaceValues.Parse(value));message.Text=L("Параметры загружены");}
            catch(FormatException){message.Text=L("Скопируйте параметры из настройки ShareY.");}
        }
        private void Paste(){
            if(Program.Quiet)return;
            try{Import(Clipboard.GetText(TextDataFormat.UnicodeText));}
            catch(ExternalException){message.Text=L("Буфер обмена недоступен");}
        }
        private void Copy(){
            if(Program.Quiet)return;
            try{
                Clipboard.SetDataObject(current.Export(),true,4,35);
                message.Text=L("Скопировано");
            }catch(ExternalException){message.Text=L("Буфер обмена недоступен");}
        }
        internal void Save(){
            Hold(false);
            try{
                current.Save();Program.Send(Op.Settings,1);saved=true;Close();
            }catch(Exception ex)when(ex is IOException||ex is UnauthorizedAccessException){
                Program.Log(ex);message.Text=L("Не удалось сохранить параметры");
            }
        }
        protected override bool ProcessCmdKey(ref Message msg,Keys key){
            switch(key){
                case Keys.Escape:Close();return true;
                case Keys.Control|Keys.C:Copy();return true;
                case Keys.Control|Keys.V:Paste();return true;
                case Keys.Control|Keys.Z:Undo(false);return true;
                case Keys.Control|Keys.Y:case Keys.Control|Keys.Shift|Keys.Z:Undo(true);return true;
            }
            return base.ProcessCmdKey(ref msg,key);
        }
        protected override void OnFormClosing(FormClosingEventArgs e){
            menu?.Dispose();menu=null;
            if(!saved)host.PreviewMetrics(original);
            base.OnFormClosing(e);
        }
        protected override void Dispose(bool disposing){
            base.Dispose(disposing);
            if(disposing){menu?.Dispose();painter.Dispose();regular?.Dispose();small?.Dispose();medium?.Dispose();action?.Dispose();}
        }
        private sealed class InterfaceSlider : Control {
            private readonly InterfacePanel panel;
            private readonly InterfaceValues.Field field;
            private readonly DesktopButton number,weight;
            private int S(double x)=>panel.S(x);
            private int TrackLeft=>S(8);
            private int TrackSize=>Math.Max(1,Width-2*TrackLeft);
            // The negative schema default means automatic. It is never a slider stop.
            private bool Rounding=>this.field.Key=="buttonRound";
            private double Minimum=>Rounding?0:this.field.Minimum;
            private double ValueOf(InterfaceValues data)=>Rounding?data.ButtonPercent:data[field.Key];
            internal InterfaceSlider(InterfacePanel owner,InterfaceValues.Field f){
                panel=owner;field=f;Name="tune-"+f.Key;TabStop=true;
                MouseWheel+=owner.ScrollWheel;
                Text=AccessibleName=owner.L(f.Title);AccessibleRole=AccessibleRole.Slider;
                Cursor=Cursors.Hand;BackColor=owner.BackColor;ForeColor=owner.ForeColor;
                SetStyle(ControlStyles.Selectable|ControlStyles.UserPaint|ControlStyles.OptimizedDoubleBuffer|
                    ControlStyles.ResizeRedraw|ControlStyles.AllPaintingInWmPaint,true);
                number=owner.CommandAt(this,"",Rectangle.Empty,ResetField);
                number.Font=owner.small;
                if(f.Type){
                    weight=owner.CommandAt(this,"",Rectangle.Empty,ToggleWeight);weight.Font=owner.small;
                }
            }
            protected override void OnResize(EventArgs e){
                base.OnResize(e);
                if(number==null)return;
                int right=Width;
                if(weight!=null){
                    weight.Bounds=new Rectangle(right-S(44),S(1),S(44),S(26));right-=S(49);
                }
                number.Bounds=new Rectangle(right-S(80),S(1),S(80),S(26));
            }
            internal void Sync(){
                var data=panel.current;
                number.Text=Rounding&&data[field.Key]<0?panel.L("авто"):
                    data.Effective(field).ToString("0.##",panel.host.Locale)+(field.Unit==""?" "+panel.L("пкс"):field.Unit);
                number.AccessibleName=panel.L("По умолчанию")+" · "+Text+" · "+number.Text;
                bool changed=data[field.Key]!=InterfaceValues.Default[field.Key];
                if(weight!=null){
                    bool strong=data.Weight(field.Key,field.Weight==600);
                    changed|=strong!=InterfaceValues.Default.Weight(field.Key,field.Weight==600);
                    weight.Text=strong?"600":"400";
                    weight.AccessibleName=panel.L("Начертание")+" · "+Text+" · "+weight.Text;
                    weight.BackColor=strong?panel.palette.active:panel.palette.button;
                }
                number.ForeColor=changed?panel.palette.accent:panel.palette.sub;
                Invalidate();
            }
            private void ResetField(){
                var data=panel.current.Copy();data.Set(field.Key,InterfaceValues.Default[field.Key]);
                if(field.Type)data.Set(field.Key+"Weight",InterfaceValues.Default.Weight(field.Key,field.Weight==600)?600:400);
                panel.Change(data);Focus();
            }
            private void ToggleWeight(){
                var data=panel.current.Copy();
                data.Set(field.Key+"Weight",data.Weight(field.Key,field.Weight==600)?400:600);
                panel.Change(data);Focus();
            }
            private void MoveTo(double value){
                double n=field.At(Math.Max(Minimum,value));
                if(panel.current[field.Key]==n)return;
                var data=panel.current.Copy();data.Set(field.Key,n);panel.Change(data);
            }
            private void Drag(int x)=>MoveTo(Minimum+(field.Maximum-Minimum)*(x-TrackLeft)/TrackSize);
            protected override void OnMouseDown(MouseEventArgs e){
                base.OnMouseDown(e);
                if(e.Button!=MouseButtons.Left||e.Y<S(28))return;
                Focus();panel.dragStart=panel.current;Capture=true;Drag(e.X);
            }
            protected override void OnMouseMove(MouseEventArgs e){
                base.OnMouseMove(e);
                if(Capture&&panel.dragStart!=null)Drag(e.X);
            }
            protected override void OnMouseUp(MouseEventArgs e){
                if(Capture&&e.Button==MouseButtons.Left&&panel.dragStart!=null){Drag(e.X);Capture=false;panel.EndDrag();}
                base.OnMouseUp(e);
            }
            protected override void OnMouseCaptureChanged(EventArgs e){base.OnMouseCaptureChanged(e);if(!Capture)panel.EndDrag();}
            protected override void OnGotFocus(EventArgs e){base.OnGotFocus(e);Invalidate();}
            protected override void OnLostFocus(EventArgs e){base.OnLostFocus(e);Invalidate();}
            protected override bool IsInputKey(Keys key){
                switch(key&Keys.KeyCode){
                    case Keys.Left:case Keys.Up:case Keys.Down:case Keys.Right:case Keys.Home:case Keys.End:
                    case Keys.PageUp:case Keys.PageDown:return true;
                    default:return base.IsInputKey(key);
                }
            }
            protected override void OnKeyDown(KeyEventArgs e){
                double n=ValueOf(panel.current),step=field.Step;
                switch(e.KeyCode){
                    case Keys.Home:MoveTo(Minimum);break;
                    case Keys.End:MoveTo(field.Maximum);break;
                    case Keys.Left:case Keys.Down:MoveTo(n-step);break;
                    case Keys.Right:case Keys.Up:MoveTo(n+step);break;
                    case Keys.PageUp:MoveTo(n+5*step);break;
                    case Keys.PageDown:MoveTo(n-5*step);break;
                    case Keys.Delete:ResetField();break;
                    default:base.OnKeyDown(e);return;
                }
                e.Handled=true;
            }
            protected override void OnPaint(PaintEventArgs e){
                var g=e.Graphics;var p=panel.palette;
                g.SmoothingMode=SmoothingMode.AntiAlias;
                int width=number.Left-S(5);
                var font=panel.painter.Width(g,Text,panel.regular)>width?panel.small:panel.regular;
                panel.painter.Print(g,Text,font,new Rectangle(0,0,width,S(28)),p.ink,0,true);
                int Position(double v)=>TrackLeft+(int)Math.Round(TrackSize*(v-Minimum)/(field.Maximum-Minimum));
                int home=Position(ValueOf(InterfaceValues.Default)),x=Position(ValueOf(panel.current)),y=S(44),radius=S(7);
                using(var a=new Pen(p.accent,S(3)))
                using(var b=new Pen(Blend(p.paper,p.ink,.23),S(3)))
                using(var tick=new Pen(p.sub,1))
                using(var brush=new SolidBrush(p.accent))
                using(var core=new SolidBrush(p.paper)){
                    a.StartCap=a.EndCap=b.StartCap=b.EndCap=LineCap.Round;
                    g.DrawLine(b,TrackLeft,y,TrackLeft+TrackSize,y);
                    g.DrawLine(a,TrackLeft,y,x,y);
                    if(Math.Abs(x-home)>radius)g.DrawLine(tick,home,y-S(4),home,y+S(4));
                    g.FillEllipse(brush,x-radius,y-radius,2*radius,2*radius);
                    int inner=S(3);g.FillEllipse(core,x-inner,y-inner,2*inner,2*inner);
                    if(Focused&&ShowFocusCues)
                        using(var path=Rounded(R(0,y-S(12),Width,S(24)),p.Metrics.ControlRadius(panel.factor)))g.DrawPath(tick,path);
                }
            }
            protected override AccessibleObject CreateAccessibilityInstance()=>new AccessibleSlider(this);
            private sealed class AccessibleSlider : ControlAccessibleObject {
                private readonly InterfaceSlider slider;
                internal AccessibleSlider(InterfaceSlider control):base(control){slider=control;}
                public override string Value{get=>slider.number?.Text;set{}}
            }
        }
    }
 }
}
