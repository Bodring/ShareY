using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Drawing.Drawing2D;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
using Timer=System.Windows.Forms.Timer;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private sealed class MovieWindow : Form {
        [DllImport("ShareY.Core.dll",ExactSpelling=true,CharSet=CharSet.Unicode)]private static extern IntPtr PV_StartPlayer(string path,IntPtr hwnd,bool silent);
        [DllImport("ShareY.Core.dll",ExactSpelling=true)]private static extern long PV_Player(IntPtr player,int operation,long value);
        private readonly Timer timer=new Timer{Interval=65};

        private readonly MediaFile file;
        private readonly Palette colors;
        private readonly bool movie;
        private IntPtr player;
        private readonly MediaPanel picture;
        private readonly Timeline slider;
        private readonly DesktopButton minimize,maximize,close;
        private readonly string fileName;
        private readonly Icon windowIcon;
        private readonly TitleDrag titleDrag=new TitleDrag();
        private Rectangle titleArea,viewport;
        private string status="",notice="";
        private long noticeUntil;
        private int LineGap=>colors.Metrics.Int("lineSpace")-5;
        private Color Matte=>Blend(colors.frame,Color.Black,colors.light?.08:.23);
        private readonly DesktopButton play,sound,inPoint,outPoint,preview,save;
        private readonly NumericUpDown start,end;
        private readonly Dictionary<string,string> words=new Dictionary<string,string>();
        private Font body,title,action,captionFont;
        private readonly PrivateTypeface regular,heading;
        private readonly int userZoom;
        private readonly DesktopText measure=new DesktopText();
        private double factor;
        private bool muted,playing,fragment,busy,finished,ready;
        private bool openFailed;
        private long duration,position;
        private CancellationTokenSource exportStop;
        internal int Result=0;
        private string T(string key)=>words.TryGetValue(key,out var value)?value:key;
        private int S(double value)=>(int)Math.Round(factor*value);
        private long Call(int op,long value=0)=>player==IntPtr.Zero?-1:PV_Player(player,op,value);
        private long InTime=>(long)(start.Value*1000);
        private long OutTime=>(long)(end.Value*1000);
        private sealed class MediaPanel : Panel {
            private readonly MovieWindow owner;
            internal Action Draw;
            internal Bitmap Image;
            internal MediaPanel(MovieWindow window){
                owner=window;TabStop=false;
                SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint,true);
            }
            protected override void WndProc(ref Message m){
                if(m.Msg==0x84&&owner!=null){
                    var p=owner.PointToClient(new Point(unchecked((short)m.LParam.ToInt64()),unchecked((short)(m.LParam.ToInt64()>>16))));
                    if(owner.Hit(p)>=10){m.Result=new IntPtr(-1);return;}
                }
                base.WndProc(ref m);
            }
            protected override void OnPaintBackground(PaintEventArgs e){}
            protected override void OnPaint(PaintEventArgs e){
                if(Image==null&&Draw!=null){Draw();return;}
                e.Graphics.Clear(BackColor);
                if(Image==null)return;
                double fit=Math.Min(Width/(double)Image.Width,Height/(double)Image.Height);
                int w=(int)(Image.Width*fit),h=(int)(Image.Height*fit);
                e.Graphics.InterpolationMode=InterpolationMode.Bilinear;e.Graphics.PixelOffsetMode=PixelOffsetMode.Half;
                e.Graphics.DrawImage(Image,R((Width-w)/2,(Height-h)/2,w,h));
            }
        }
        private sealed class Timeline : Control {
            private readonly MovieWindow owner;
            private readonly Color trimFill,trimHandle;
            private bool held,resume;
            internal bool Held=>held;
            internal Timeline(MovieWindow window){
                owner=window;Cursor=Cursors.Hand;AccessibleRole=AccessibleRole.Slider;AccessibleName=owner.T("Позиция");
                var palette=owner.colors;
                trimFill=Blend(palette.paper,palette.accent,48d/255);
                trimHandle=ReadableInk(trimFill,palette.rangeAccent,3,palette.paper);
                SetStyle(ControlStyles.UserPaint|ControlStyles.ResizeRedraw|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer,true);
                TabStop=true;
            }
            protected override void OnPaint(PaintEventArgs e){
                var g=e.Graphics;
                int inset=owner.S(9);
                int X(long value)=>Math.Max(inset,Math.Min(Width-inset,inset+(int)(value*(Width-2*inset)/Math.Max(1d,owner.duration))));
                int y=Height/2,h=Math.Max(2,owner.S(4));
                g.Clear(owner.colors.paper);
                g.SmoothingMode=SmoothingMode.AntiAlias;
                int at=X(owner.position),size=owner.S(held?7:6);
                Color played=Enabled?owner.colors.rangeAccent:owner.colors.disabledFill;
                bool trim=owner.movie&&(owner.InTime!=0||owner.OutTime!=owner.duration)&&owner.InTime<owner.OutTime;
                int a=0,b=0,d=owner.S(7);
                if(trim){
                    a=X(owner.InTime);b=X(owner.OutTime);
                    // Keep the progress line readable inside the selected fragment.
                    using(var active=new SolidBrush(trimFill))g.FillRectangle(active,a,y-d,b-a,d*2);
                }
                using(var edge=new Pen(Enabled?owner.colors.rangeTrack:owner.colors.disabledTrack,h)){
                    edge.StartCap=edge.EndCap=LineCap.Round;g.DrawLine(edge,inset,y,Width-inset,y);
                }
                using(var pen=new Pen(played,h)){
                    pen.StartCap=pen.EndCap=LineCap.Round;g.DrawLine(pen,inset,y,at,y);
                }
                if(trim){
                    using(var handle=new Pen(trimHandle,Math.Max(1,owner.S(2)))){
                        handle.StartCap=handle.EndCap=LineCap.Round;
                        g.DrawLine(handle,a,y-d,a,y+d);g.DrawLine(handle,b,y-d,b,y+d);
                    }
                }
                using(var knob=new SolidBrush(played))g.FillEllipse(knob,at-size,y-size,2*size,2*size);
                using(var fill=new SolidBrush(owner.colors.paper))g.FillEllipse(fill,at-size/2,y-size/2,size,size);
                if(Focused&&ShowFocusCues)ControlPaint.DrawFocusRectangle(g,ClientRectangle,owner.colors.accent,owner.colors.paper);
            }
            private long Time(int x)=>Math.Max(0,Math.Min(owner.duration,(x-owner.S(9))*owner.duration/Math.Max(1,Width-2*owner.S(9))));
            protected override void OnMouseDown(MouseEventArgs e){
                if(e.Button!=MouseButtons.Left||!owner.ready||!Enabled)return;
                Focus();resume=owner.playing;if(resume)owner.PauseNow();
                held=true;Capture=true;owner.Seek(Time(e.X));base.OnMouseDown(e);
            }
            protected override void OnMouseMove(MouseEventArgs e){
                if(held)owner.Seek(Time(e.X));base.OnMouseMove(e);
            }
            private void Release(){
                if(!held)return;
                held=false;Invalidate();
                if(resume&&!owner.finished&&owner.ready)owner.PlayNow();
            }
            protected override void OnMouseCaptureChanged(EventArgs e){if(!Capture)Release();base.OnMouseCaptureChanged(e);}
            protected override void OnMouseUp(MouseEventArgs e){
                if(e.Button==MouseButtons.Left&&held){owner.Seek(Time(e.X));Release();Capture=false;}
                base.OnMouseUp(e);
            }
#if PREVIEW_TEST
            internal void CheckScrub(){
                if(!Program.Quiet)throw new InvalidOperationException();
                bool before=owner.playing;
                var from=new MouseEventArgs(MouseButtons.Left,1,Width/3,Height/2,0);
                var to=new MouseEventArgs(MouseButtons.Left,1,Width/2,Height/2,0);
                OnMouseDown(from);OnMouseMove(to);owner.UpdatePosition();
                if(!Held||owner.playing||Math.Abs(owner.position-owner.duration/2)>20)
                    throw new InvalidOperationException("playback clock overrode scrub");
                OnMouseUp(to);
                if(Held||Capture||owner.playing!=before)throw new InvalidOperationException("scrub resume");
            }
#endif
        }
        internal MovieWindow(PlaybackRequest request,PrivateTypeface regular,PrivateTypeface heading){
            file=request.File;colors=request.Colors;movie=file.Type=="mp4";muted=Program.Quiet;
            Shell.LoadLocale(words,request.Language,true);
            SetStyle(ControlStyles.ResizeRedraw|ControlStyles.OptimizedDoubleBuffer,true);
            FormBorderStyle=FormBorderStyle.None;fileName=Path.GetFileName(file.Path);
            Icon=windowIcon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            AutoScaleMode=AutoScaleMode.None;Text=fileName+"  ·  ShareY";
            StartPosition=FormStartPosition.Manual;
            BackColor=colors.paper;ForeColor=colors.ink;KeyPreview=true;
            var work=Screen.FromPoint(request.Center).WorkingArea;
            Location=new Point(work.Left+20,work.Top+20);
            this.regular=regular;this.heading=heading;userZoom=request.Zoom;
            ApplyMetrics();
            Width=Math.Min(work.Width,S(938));Height=Math.Min(work.Height,S(675));
            Location=new Point(work.Left+(work.Width-Width)/2,work.Top+(work.Height-Height)/2);
            MinimumSize=new Size(Math.Min(work.Width,S(590)),Math.Min(work.Height,S(410)));
#if PREVIEW_TEST
            if(Program.Quiet){ShowInTaskbar=false;Opacity=0;}
#endif
            StyleWindow(Handle,colors.light);

            picture=new MediaPanel(this){BackColor=Matte};slider=new Timeline(this);
            Controls.AddRange(new Control[]{picture,slider});
            DesktopButton Add(string name,string text,Action click,bool primary=false){
                var b=new DesktopButton(colors){Name=name,Text=T(text),AccessibleName=T(text),Font=action,ActionRow=movie,
                    BackColor=primary?colors.accent:colors.button,ForeColor=primary?colors.onAccent:colors.ink};
                b.Click+=(s,e)=>click();b.TextChanged+=(s,e)=>b.AccessibleName=b.Text;
                Controls.Add(b);return b;
            }
            minimize=Add("minimize","Свернуть",()=>WindowState=FormWindowState.Minimized);
            maximize=Add("maximize","Развернуть",Maximize);
            close=Add("close","Закрыть",Close);
            foreach(var b in new[]{minimize,maximize,close}){b.BackColor=colors.paper;b.TabStop=false;}
            play=Add("play","Пуск",Toggle);
            sound=Add("audio",muted?"Без звука":"Звук",()=>{if(Call(4,muted?0:1)>=0){muted=!muted;sound.Text=T(muted?"Без звука":"Звук");}});
            start=TimeField("Начало, с");end=TimeField("Конец, с");
            inPoint=Add("in","Начало",()=>start.Value=Math.Min(start.Maximum,position/1000m));
            outPoint=Add("out","Конец",()=>end.Value=Math.Min(end.Maximum,position/1000m));
            preview=Add("fragment","Фрагмент",PreviewSegment);
            save=Add("save","Сохранить копию",()=>{if(busy)exportStop?.Cancel();else Export();},true);
            inPoint.AccessibleDescription=T("Указать начало по текущему кадру");
            outPoint.AccessibleDescription=T("Указать конец по текущему кадру");
            preview.AccessibleDescription=T("Просмотреть фрагмент");save.AccessibleDescription=T("Обрезать копию MP4");
            picture.Click+=(s,e)=>Toggle();picture.Resize+=(s,e)=>{if(player!=IntPtr.Zero)Call(3);};
            timer.Tick+=(s,e)=>UpdatePosition();
            duration=(long)Math.Round(file.Duration.TotalMilliseconds);
            start.ValueChanged+=(s,e)=>UpdateRange();end.ValueChanged+=(s,e)=>UpdateRange();
            Resize+=(s,e)=>Arrange();
            Arrange();Shown+=(s,e)=>OpenMovie();
        }
        private NumericUpDown TimeField(string label){
            var f=new NumericUpDown{Minimum=0,Maximum=604800,DecimalPlaces=2,Increment=.1m,AccessibleName=T(label),
                 BackColor=colors.field,ForeColor=colors.ink,Font=body,BorderStyle=BorderStyle.FixedSingle};
            Controls.Add(new DesktopField(colors,f,actionRow:true));return f;
        }
        // When even the minimum player would exceed the monitor, fit just
        // this window. Moving it to a larger display restores the user zoom.
        private static double PlayerZoom(double requested,Size work,double density)=>
            Math.Min(requested,Math.Min(work.Width/590d,work.Height/410d)/density);
        private void ApplyMetrics(){
            var work=Screen.FromHandle(Handle).WorkingArea.Size;
            double zoom=PlayerZoom(GetDpiForWindow(Handle)/96d*userZoom/100d,work,colors.Metrics.Density);
            if(body==null||colors.Zoom!=zoom)ApplyMetrics(zoom);
        }
        protected override void OnResizeEnd(EventArgs e){
            base.OnResizeEnd(e);
            if(start==null||finished)return;
            // Two monitors can share DPI while having different work areas.
            double previous=colors.Zoom;
            ApplyMetrics();
            if(previous!=colors.Zoom){Arrange();Invalidate(true);}
        }
        private void ApplyMetrics(double zoom){
            var design=colors.Metrics;
            colors.Zoom=zoom;factor=zoom*design.Density;
            var old=new[]{body,title,action,captionFont};
            Font Face(PrivateTypeface style,string role,int size,bool strong=false)=>
                style.Get(design.PhysicalFont(role,size,zoom),design.Weight(role,strong));
            body=Face(regular,"body",14);action=Face(regular,"action",14);
            title=Face(heading,"section",16,true);captionFont=Face(regular,"caption",13);
            measure.ResetFonts();measure.Tracking=design["tracking"]*zoom;
            colors.ActionFace=action;
            if(start!=null){
                start.Font=end.Font=body;
                foreach(var b in Controls.OfType<DesktopButton>())b.Font=action;
                var area=Screen.FromHandle(Handle).WorkingArea;
                MinimumSize=new Size(Math.Min(area.Width,S(590)),Math.Min(area.Height,S(410)));
            }
            foreach(var font in old)font?.Dispose();
        }
        protected override CreateParams CreateParams{
            get{
                var cp=base.CreateParams;
                cp.Style|=0x40000|0x10000|0x20000|0x80000; // resize, maximize, minimize, system menu
                if(Program.Quiet)cp.ExStyle|=0x08000000;
                return cp;
            }
        }
        private void Maximize()=>WindowState=WindowState==FormWindowState.Maximized?
            FormWindowState.Normal:FormWindowState.Maximized;
        private int Hit(Point p){
            if(WindowState==FormWindowState.Normal){
                int edge=Math.Max(1,S(5));
                bool l=p.X<edge,r=p.X>=ClientSize.Width-edge,t=p.Y<edge,b=p.Y>=ClientSize.Height-edge;
                if(t||b)return t?(l?13:r?14:12):(l?16:r?17:15);
                if(l||r)return l?10:11;
            }
            if(p.Y<viewport.Top&&p.X<minimize.Left&&!titleDrag.Area.Contains(p))return 2;
            return 1;
        }
        protected override void WndProc(ref Message m){
            if(m.Msg==0x83||m.Msg==0x85){m.Result=IntPtr.Zero;return;}
            if(m.Msg==0x86&&WindowState!=FormWindowState.Minimized)m.LParam=new IntPtr(-1);
            if(m.Msg==0x24&&m.LParam!=IntPtr.Zero){
                base.WndProc(ref m);
                var box=Marshal.PtrToStructure<Limits>(m.LParam);
                var screen=Screen.FromHandle(m.HWnd);
                var r=screen.WorkingArea;
                box.pos=new Point(r.Left-screen.Bounds.Left,r.Top-screen.Bounds.Top);box.size=new Point(r.Width,r.Height);
                Marshal.StructureToPtr(box,m.LParam,false);return;
            }
            if(m.Msg==0x84&&minimize!=null){
                var point=PointToClient(new Point(unchecked((short)m.LParam.ToInt64()),unchecked((short)(m.LParam.ToInt64()>>16))));
                m.Result=(IntPtr)Hit(point);return;
            }
            base.WndProc(ref m);
            if(m.Msg==0x2e0&&start!=null&&!finished){
                ApplyMetrics();Arrange();Invalidate(true);
            }
        }
        protected override void OnMouseDown(MouseEventArgs e){
            base.OnMouseDown(e);
            if(e.Button!=MouseButtons.Left)return;
            if(viewport.Contains(e.Location)){Toggle();return;}
            if(!titleDrag.Area.Contains(e.Location))return;
            if(e.Clicks>1)Maximize();else titleDrag.Arm(this,e,file);
        }
        protected override void OnMouseMove(MouseEventArgs e){
            if(titleDrag.Move(this,e,file))return;
            Cursor=titleDrag.Area.Contains(e.Location)?Cursors.Hand:Cursors.Default;
            base.OnMouseMove(e);
        }
        protected override void OnMouseCaptureChanged(EventArgs e){
            if(!Capture)titleDrag.Reset();base.OnMouseCaptureChanged(e);
        }
        protected override void OnMouseUp(MouseEventArgs e){
            titleDrag.Reset();Capture=false;base.OnMouseUp(e);
        }
        private void SetStatus(string value){
            if(status==value)return;
            status=value;slider.AccessibleDescription=value;Invalidate(titleArea);
        }
        private void SetNotice(string text){
            titleDrag.Reset();
            notice=text;noticeUntil=Stopwatch.GetTimestamp()+Stopwatch.Frequency*4;
            if(!movie||!ready)timer.Enabled=text!="";
            AccessibleDescription=text;Arrange();Invalidate(titleArea);
        }
        protected override void OnPaint(PaintEventArgs e){
            base.OnPaint(e);
            if(finished||title==null)return;
            using(var brush=new SolidBrush(Matte))e.Graphics.FillRectangle(brush,viewport);
            if(titleArea.IntersectsWith(e.ClipRectangle)){
                string detail=status;
                if(movie&&ready&&!busy&&!openFailed){
                    string full=file.DisplayWidth+" × "+file.DisplayHeight+"  ·  "+status;
                    if(measure.Width(e.Graphics,full,captionFont)<=titleArea.Width)detail=full;
                }
                PrintPair(measure,e.Graphics,titleArea,notice==""?fileName:notice,detail,title,captionFont,
                    colors.ink,colors.sub,factor,LineGap);
            }
        }
        private void Arrange(){
            if(WindowState==FormWindowState.Minimized||ClientSize.Width<16||ClientSize.Height<16)return;
            var design=colors.Metrics;
            int margin=S(design.Padding),space=S(design.Gap),w=ClientSize.Width-2*margin,h=ClientSize.Height;
            int field=Math.Max(S(design.ControlHeight),Math.Max(action.Height,start.Height)+S(8));
            int header=Math.Max(S(design.Int("cap")),Math.Max(field+S(22),PairHeight(title,captionFont,factor,LineGap)));
            int by=(header-field)/2,right=margin+w;
            maximize.Name=WindowState==FormWindowState.Maximized?"restore":"maximize";
            maximize.Text=T(maximize.Name=="restore"?"Восстановить":"Развернуть");
            foreach(var b in new[]{close,maximize,minimize}){
                b.Bounds=R(right-field,by,field,field);right-=field+Math.Max(1,space/3);
            }
            using var g=CreateGraphics();
            titleArea=R(margin,0,right-space-margin,2*by+field);
            titleDrag.Place(titleArea,notice==""?measure.Width(g,fileName,title):0,title.Height,PairStep(title,captionFont,factor,LineGap));
            int Need(params string[] names)=>names.Max(n=>measure.Width(g,T(n),action))+S(24);
            int control=Math.Max(S(96),Need("Пуск","Пауза","Звук","Без звука","Фрагмент","Начало","Конец"));
            int saveWidth=Math.Max(S(158),Need("Сохранить копию","Отмена"));
            // The Windows stepper does not shrink with M1 density.
            int timeInset=Math.Max(S(43),2*S(10)+SystemInformation.VerticalScrollBarWidth+5);
            int timeWidth=Math.Max(S(108),measure.Width(g,"604800,00",body)+timeInset);
            bool inline=movie&&3*control+2*timeWidth+saveWidth+6*space<=w;
            bool wrap=movie&&control*3+saveWidth+space*3>w;
            int lines=movie?(wrap?3:2):1;
            int half=(w-space)/2;
            int pointWidth=Need("Начало","Конец");
            bool split=movie&&!inline&&half<timeWidth+pointWidth+space&&
                h-margin-(lines+1)*(field+space)>header+S(34);
            if(split)lines++;
            int row=h-margin-lines*field-(lines-1)*space;
            int track=movie&&!inline?S(34):space;
            viewport=R(0,header,ClientSize.Width,Math.Max(1,row-track-header));
            double fit=Math.Min(viewport.Width/(double)file.DisplayWidth,viewport.Height/(double)file.DisplayHeight);
            int pw=Math.Max(1,(int)Math.Round(file.DisplayWidth*fit)),ph=Math.Max(1,(int)Math.Round(file.DisplayHeight*fit));
            picture.Bounds=R((viewport.Width-pw)/2,header+(viewport.Height-ph)/2,pw,ph);
            slider.Bounds=R(margin,row-track,w,track);slider.Visible=movie;
            sound.Visible=inPoint.Visible=outPoint.Visible=start.Parent.Visible=end.Parent.Visible=preview.Visible=save.Visible=movie;
            if(!movie){play.Bounds=R(margin+(w-control)/2,row,control,field);return;}
            int command=wrap?half:control;
            play.Bounds=R(margin,row,command,field);sound.Bounds=R(margin+command+space,row,command,field);
            if(inline){
                slider.Bounds=R(sound.Right+space,row,margin+w-sound.Right-space,field);
                row+=field+space;
            }
            if(wrap){row+=space+field;saveWidth=half;}
            preview.Bounds=R(margin+w-saveWidth-space-command,row,command,field);
            save.Bounds=R(margin+w-saveWidth,row,saveWidth,field);
            save.FitCaption(g,T("Сохранить копию"),saveWidth-6);
            preview.NumericRow=save.NumericRow=inline;
            if(!inline)row+=field+space;
            if(split)half=w;
            // A short screen may prevent stacking. Reserve the full clock
            // where possible, otherwise keep at least two thirds for editing.
            int room=half-space;
            int point=inline?control:Math.Min(control,Math.Max(1,Math.Max(Math.Min(pointWidth,room/3),room-timeWidth)));
            if(inline)half=point+space+timeWidth;
            int second=inline?margin+half+space:margin+w-half;
            inPoint.NumericRow=outPoint.NumericRow=true;
            inPoint.Bounds=R(margin,row,point,field);
            start.Parent.Bounds=R(margin+point+space,row,half-point-space,field);
            if(split)row+=field+space;
            outPoint.Bounds=R(second,row,point,field);
            end.Parent.Bounds=R(second+point+space,row,half-point-space,field);
            inPoint.FitCaption(g,inPoint.Text,point-6);
            outPoint.FitCaption(g,outPoint.Text,point-6);
            // Fixed samples keep scrubbing and export status changes from
            // moving the line under the pointer.
            double first=inPoint.RowOffset(g),last=outPoint.RowOffset(g);
            int baseline=measure.Baseline(g,action,field,rowCase:RowCase.Mixed);
            int digits=measure.Baseline(g,body,field,rowCase:RowCase.Capitals);
            // Very different user font sizes cannot share a baseline
            // without visibly displacing one of the two lines.
            bool separate=body.Size!=action.Size&&digits>0&&baseline>0&&Math.Abs(digits-baseline)>2;
            double clock=separate?first:measure.RowOffset(g,body,"604800.00",field,RowCase.Mixed,false,action);
            int shift=inline?DesktopButton.BalanceRow(first,last,clock,preview.RowOffset(g),
                save.RowOffset(g,T("Сохранить копию")),save.RowOffset(g,T("Отмена"))):
                DesktopButton.BalanceRow(first,last,clock);
            // Keep one pixel clear for the native field border.
            if(!separate&&baseline>0&&baseline==measure.Ascent(g,body))shift=1;
            inPoint.RowShift=outPoint.RowShift=shift;
            ((DesktopField)start.Parent).RowShift=((DesktopField)end.Parent).RowShift=separate?digits-baseline:shift;
            preview.RowShift=save.RowShift=inline?shift:0;
            slider.Invalidate();
        }
        private static string Timecode(long value){
            var t=TimeSpan.FromMilliseconds(Math.Max(0,value));
            return (t.TotalHours>=1?((int)t.TotalHours)+":":"")+t.ToString(@"mm\:ss\.ff");
        }
        private void UpdateRange(){
            if(!movie)return;
            bool valid=InTime>=0&&OutTime>InTime&&OutTime<=duration;
            preview.Enabled=ready&&valid&&!busy;save.Enabled=busy||valid;
            slider.Invalidate();
        }
        private void OpenMovie(){
            try{
                if(movie){
                    player=PV_StartPlayer(file.Path,picture.Handle,muted);
                    if(player!=IntPtr.Zero){
                        picture.Draw=()=>Call(3);ready=true;
                        long real=Call(7);if(real>0)duration=real;
                        if(duration<1)throw new InvalidDataException();
                        start.Maximum=end.Maximum=duration/1000m;
                        end.Value=end.Maximum;
                        PlayNow();timer.Start();UpdatePosition();
                    }else{
                        // Trimming a file in a Windows edition with no media
                        // components still works through the bundled encoder.
                        start.Maximum=end.Maximum=duration/1000m;end.Value=end.Maximum;
                        play.Enabled=sound.Enabled=slider.Enabled=inPoint.Enabled=outPoint.Enabled=false;
                        openFailed=true;SetStatus(T("Не удалось открыть запись."));
                        ShowPoster();
                    }
                }else OpenGif();
            }catch(Exception ex){
                openFailed=true;SetStatus(T("Не удалось открыть запись."));play.Enabled=false;
                if(movie&&!ready)slider.Enabled=false;
#if PREVIEW_TEST
                if(Program.Quiet)Console.WriteLine(ex.ToString());
#else
                Program.Log(ex);
#endif
            }
#if PREVIEW_TEST
            if(Program.Quiet)TestPlayback();
#endif
        }
        private async void ShowPoster(){
            try{
                var stop=gifStop.Token;
                double f=Math.Min(1,1024d/Math.Max(file.Width,file.Height));
                var b=await Task.Run(()=>NativeImage.Read(file,Math.Max(1,(int)(f*file.Width)),Math.Max(1,(int)(f*file.Height)),stop),stop);
                if(finished)b.Dispose();else{picture.Image=b;picture.Invalidate();}
            }catch(Exception){}
        }
        private void PlayNow(){
            if(movie){
                if(Call(1)<0)return;
            }else gifResume.Set();
            playing=true;play.Text=T("Пауза");
        }
        private void PauseNow(){
            if(movie)Call(2);else gifResume.Reset();
            playing=false;play.Text=T("Пуск");
        }
        private void Toggle(){
            if(!ready||openFailed)return;
            if(playing)PauseNow();
            else{
                if(position>=duration-25&&movie)Seek(0);
                PlayNow();
            }
        }
        private void Seek(long ms){
            if(!movie||!ready)return;
            position=Math.Max(0,Math.Min(Math.Max(0,duration-1),ms));
            fragment=false;Call(5,position);slider.Invalidate();
            ignorePositionUntil=Stopwatch.GetTimestamp()+Stopwatch.Frequency/7;
            if(!busy)SetStatus(Timecode(position)+"  /  "+Timecode(duration));
        }
        private long ignorePositionUntil;
        private void PreviewSegment(){
            if(!ready||InTime>=OutTime||busy||openFailed)return;
            Seek(InTime);fragment=true;
            PlayNow();
        }
        private void UpdatePosition(){
            if(finished)return;
            if(notice!=""&&Stopwatch.GetTimestamp()>noticeUntil)SetNotice("");
            if(!ready||!movie||slider.Held)return;
            if(Stopwatch.GetTimestamp()<ignorePositionUntil)return;
            long previous=position;
            long pos=Call(6);
            if(pos>=0)position=pos;
            if(fragment&&playing&&position>=OutTime&&Stopwatch.GetTimestamp()>ignorePositionUntil){
                PauseNow();Seek(OutTime);fragment=false;
            }else if(playing&&Call(8)==1&&position>=duration-125){PauseNow();position=duration;}
            if(previous!=position)slider.Invalidate();
            if(!busy&&(previous!=position||status==""))SetStatus(Timecode(position)+"  /  "+Timecode(duration));
        }
        private async void Export(){
            if(!movie||busy||InTime>=OutTime||OutTime>duration)return;
            if(playing)PauseNow();
            fragment=false;busy=true;start.Enabled=end.Enabled=inPoint.Enabled=outPoint.Enabled=false;UpdateRange();
            save.Text=T("Отмена");SetStatus(T("Сохранение…"));
            decimal a=InTime/1000m,b=OutTime/1000m;
            using(var stop=exportStop=new CancellationTokenSource()){
                try{
                    string path=await Task.Run(()=>MovieTools.Export(file.Path,false,a,b,stop.Token));
                    SetNotice(T("Копия сохранена")+"   ·   "+Path.GetFileName(path));
                    AccessibleDescription=path;
                }catch(OperationCanceledException){SetNotice(T("Экспорт отменён. Оригинал сохранён."));}
                catch(Exception){SetNotice(T("Не удалось создать копию. Проверьте свободное место и доступ к записи."));}
                finally{
                    busy=false;exportStop=null;start.Enabled=end.Enabled=true;inPoint.Enabled=outPoint.Enabled=ready;
                    save.Text=T("Сохранить копию");UpdateRange();
                    SetStatus(openFailed?T("Не удалось открыть запись."):Timecode(position)+"  /  "+Timecode(duration));
                    if(closeAfterExport)Close();
                }
            }
        }
        private readonly ManualResetEventSlim gifResume=new ManualResetEventSlim(true);
        private readonly CancellationTokenSource gifStop=new CancellationTokenSource();
        private int gifFrames;
        private async void OpenGif(){
            var token=gifStop.Token;
            int w=file.Width,h=file.Height;
            double scale=Math.Min(1d,Math.Min(1600d/Math.Max(w,h),Math.Sqrt(1600000d/((double)w*h))));
            w=Math.Max(1,(int)(w*scale));h=Math.Max(1,(int)(h*scale));
            SetStatus(file.DisplayWidth+" × "+file.DisplayHeight+"   ·   "+Timecode(duration));
            ready=true;PlayNow();
            try{
                await Task.Run(()=>ReadGif(w,h,token),token);
            }catch(OperationCanceledException){}
            catch(Exception){
                if(finished)return;
                ready=false;openFailed=true;SetStatus(T("Не удалось открыть запись."));play.Enabled=false;
            }finally{gifResume.Dispose();gifStop.Dispose();}
        }
        private void ReadGif(int width,int height,CancellationToken stop){
            var info=new ProcessStartInfo(Path.Combine(Program.Home,"engine","ffmpeg.exe"),
                "-hide_banner -loglevel error -nostdin -protocol_whitelist file,pipe -threads 1 -filter_threads 1 -stream_loop -1 -ignore_loop 1 -f gif -i \""+
                file.Path+"\" -an -sn -vf fps=24,scale="+width+":"+height+" -threads 1 -pix_fmt bgra -f rawvideo pipe:1"){
                CreateNoWindow=true,UseShellExecute=false,WindowStyle=ProcessWindowStyle.Hidden,RedirectStandardOutput=true};
            using(var job=Process.Start(info)){
                void Kill(){try{if(!job.HasExited)job.Kill();}catch(Exception){}}
                Bitmap back=null;
                try{
                    using(stop.Register(Kill)){
                        var bytes=new byte[65536];
                        using var inputStream=job.StandardOutput.BaseStream;
                        var clock=Stopwatch.StartNew();long next=0;
                        while(!stop.IsCancellationRequested){
                            gifResume.Wait(stop);
                            // FFmpeg writes straight BGRA. Allocate on the reader thread
                            // inside the cleanup scope, before transferring the bitmap to UI.
                            if(back==null)back=new Bitmap(width,height,PixelFormat.Format32bppArgb);
                            var data=back.LockBits(new Rectangle(0,0,width,height),ImageLockMode.WriteOnly,back.PixelFormat);
                            try{
                                int size=width*height*4;
                                if(data.Stride!=width*4)throw new InvalidDataException();
                                for(int at=0;at<size;){
                                    int n=inputStream.Read(bytes,0,Math.Min(size-at,bytes.Length));
                                    if(n<=0){stop.ThrowIfCancellationRequested();throw new EndOfStreamException();}
                                    Marshal.Copy(bytes,0,IntPtr.Add(data.Scan0,at),n);at+=n;
                                }
                            }finally{back.UnlockBits(data);}
                            long wait=next-clock.ElapsedMilliseconds;
                            if(wait>0)stop.WaitHandle.WaitOne((int)wait);
                            stop.ThrowIfCancellationRequested();
                            gifResume.Wait(stop);
                            Invoke(new Action(()=>{
                                if(finished)return;
                                var old=picture.Image;picture.Image=back;
                                back=old;
                                gifFrames++;picture.Invalidate();
                            }));
                            next=Math.Max(next+42,clock.ElapsedMilliseconds);
                        }
                    }
                }finally{back?.Dispose();Kill();job.WaitForExit(1300);}
            }
        }
        private bool copyingGif;
        private async void CopyAnimation(){
            if(copyingGif)return;
            copyingGif=true;
            bool Current()=>!finished&&!IsDisposed;
            try{
                if(await CopyGif(file,Current)&&Current())SetNotice(T("Файл скопирован"));
            }catch(Exception ex){
                if(Current())SetNotice(T(ex is ApplicationException?"Буфер обмена уже изменился.":"Не удалось выполнить действие."));
            }finally{copyingGif=false;}
        }
        protected override bool ProcessCmdKey(ref Message msg,Keys key){
            if(!movie&&key==(Keys.Control|Keys.C)){CopyAnimation();return true;}
            if(key==Keys.Escape){Close();return true;}
            if(key==Keys.Space){Toggle();return true;}
            if(movie&&ready&&!start.ContainsFocus&&!end.ContainsFocus){
                if(key==Keys.Left||key==Keys.Right){Seek(position+(key==Keys.Left?-5000:5000));return true;}
                if(key==Keys.Home){Seek(0);return true;}
                if(key==Keys.End){Seek(duration);return true;}
                if(key==Keys.OemOpenBrackets){inPoint.PerformClick();return true;}
                if(key==Keys.OemCloseBrackets){outPoint.PerformClick();return true;}
            }
            return base.ProcessCmdKey(ref msg,key);
        }
        private bool closeAfterExport;
        protected override void OnFormClosing(FormClosingEventArgs e){
            if(busy){e.Cancel=true;closeAfterExport=true;exportStop?.Cancel();return;}
            timer.Stop();finished=true;
            if(openFailed&&Result==0)Result=7;
            try{gifStop.Cancel();}catch(ObjectDisposedException){}
            if(player!=IntPtr.Zero){picture.Draw=null;Call(9);player=IntPtr.Zero;}
            base.OnFormClosing(e);
        }
        protected override void Dispose(bool disposing){
            if(disposing){
                timer.Dispose();
                if(movie){gifStop.Dispose();gifResume.Dispose();}
                picture?.Image?.Dispose();measure.Dispose();body?.Dispose();title?.Dispose();action?.Dispose();captionFont?.Dispose();
                windowIcon?.Dispose();
            }
            base.Dispose(disposing);
        }
#if PREVIEW_TEST
        private void CheckPlayerLayout(){
            if(!Program.Quiet)throw new InvalidOperationException();
            var previous=Size;var originalZoom=colors.Zoom;
            foreach(double zoom in new[]{1.0,1.75,originalZoom}){
                ApplyMetrics(zoom);Size=zoom==originalZoom?previous:MinimumSize;Arrange();
                var shown=Controls.Cast<Control>().Where(c=>c.Visible).ToArray();
                if(shown.Any(a=>!ClientRectangle.Contains(a.Bounds)||shown.Any(b=>a!=b&&a.Bounds.IntersectsWith(b.Bounds)))||
                    play.Font.Size!=colors.Metrics.PhysicalFont("action",14,zoom)||title.Size!=colors.Metrics.PhysicalFont("section",16,zoom)||
                    close.Height!=play.Height||movie&&(start.Parent.Height!=play.Height||end.Parent.Size!=start.Parent.Size)||
                    !viewport.Contains(picture.Bounds)||Hit(new Point(1,1))!=13||Hit(new Point(titleArea.X+2,titleArea.Bottom-2))!=2)
                    throw new InvalidOperationException("player layout "+Size+" zoom "+zoom);
            }
            var p=titleDrag.Area;
            var down=new MouseEventArgs(MouseButtons.Left,1,p.X+2,p.Y+p.Height/2,0);
            var move=new MouseEventArgs(MouseButtons.Left,1,down.X+SystemInformation.DragSize.Width+3,down.Y,0);
            OnMouseDown(down);OnMouseMove(move);
            if(Capture||titleDrag.LastDrop?.GetFileDropList().Count!=1||titleDrag.LastDrop.GetFileDropList()[0]!=file.Path)
                throw new InvalidOperationException("movie name drag");
            Console.WriteLine("M1 header, file drag and compact layout");
        }
        private void SavePlayerFrame(string name){
            using(var image=new Bitmap(ClientSize.Width,ClientSize.Height,PixelFormat.Format24bppRgb))
            using(var g=Graphics.FromImage(image)){
                bool captured;IntPtr dc=g.GetHdc();
                try{captured=PrintWindow(Handle,dc,3);}finally{g.ReleaseHdc(dc);}
                if(!captured)throw new InvalidOperationException("player PrintWindow");
                image.Save(Path.Combine(Program.Home,"..","qa",name+".png"),ImageFormat.Png);
            }
        }
        private async void TestPlayback(){
            try{
                if(openFailed||!ready)throw new InvalidDataException("playback initialisation");
                CheckPlayerLayout();
                if(movie){
                    for(int i=0;i<36&&position<110;i++){await Task.Delay(90);UpdatePosition();}
                    Console.WriteLine($"MP4 pos={position} duration={duration} state={Call(8)}");
                    if(position<40||duration<1000)throw new InvalidDataException("clock");
                    slider.CheckScrub();PauseNow();await Task.Delay(180);
                    if(Call(8)!=3)throw new InvalidDataException("pause");
                    slider.CheckScrub();
                    Console.WriteLine("timeline scrub both playing and paused");
                    Seek(850);await Task.Delay(230);UpdatePosition();
                    Console.WriteLine($"MP4 seek={position}");
                    if(Math.Abs(position-850)>200)throw new InvalidDataException("seek");
                    start.Value=.25m;end.Value=1.35m;PreviewSegment();
                    for(int i=0;i<35&&playing;i++){await Task.Delay(100);UpdatePosition();}
                    Console.WriteLine($"MP4 fragment={position}, playing={playing}");
                    if(playing||Math.Abs(position-1350)>230)throw new InvalidDataException("fragment");
                    SavePlayerFrame("movie-editor");
                    if(Path.GetFileName(file.Path)=="sample.mp4"&&file.Root.StartsWith(Path.Combine(Program.Profile,"ClipTest-"),StringComparison.OrdinalIgnoreCase)){
                        for(int pass=1;pass<=2;pass++){
                            save.PerformClick();
                            for(int i=0;busy&&i<150;i++)await Task.Delay(50);
                            if(status==T("Сохранение…"))throw new IOException("stale export status");
                            if(busy||Directory.GetFiles(file.Root,"sample-clip*.mp4").Length!=pass)throw new IOException("trim "+pass+" "+notice);
                        }
                        Console.WriteLine("MP4 exported two copies");
                    }
                }else{
                    for(int i=0;i<40&&gifFrames<6&&!openFailed;i++)await Task.Delay(100);
                    PauseNow();int n=gifFrames;await Task.Delay(200);
                    if(n<3||gifFrames>n+1)throw new InvalidDataException("GIF timing");
                    PlayNow();await Task.Delay(300);
                    Console.WriteLine($"GIF frames={gifFrames}, paused at {n}");
                    if(gifFrames<=n+1)throw new InvalidDataException("GIF restart");
                }
                SavePlayerFrame(movie?"movie-window":"gif-window");
                Console.WriteLine("PASS");
            }catch(Exception ex){Console.WriteLine(ex.ToString());Result=6;}
            finally{Close();}
        }
#endif
    }
 }
}
