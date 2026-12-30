using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Collections.Generic;
using System.Linq;
using System.Windows.Forms;
using System.Threading;
using System.Threading.Tasks;
using Timer=System.Windows.Forms.Timer;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Only the text of one saved name starts a file drag. The caption's
    // spare width and its second line always remain window drag handles.
    private sealed class TitleDrag {
        private MediaFile armed;
        private Rectangle threshold;
        internal Rectangle Area {get;private set;}
        internal void Place(Rectangle header,int textWidth,int lineHeight,int step){
            int h=Math.Min(lineHeight,step);
            Area=R(header.X,(header.Top+header.Bottom-step-h)/2,Math.Min(textWidth,header.Width),h);
        }
        internal void Reset(){armed=null;}
        internal void Arm(Control owner,MouseEventArgs e,MediaFile current){
            Reset();
            if(e.Clicks!=1||e.Button!=MouseButtons.Left||!Area.Contains(e.Location)||current==null||current is ClipboardImage)return;
            Size d=SystemInformation.DragSize;
            threshold=R(e.X-d.Width/2,e.Y-d.Height/2,Math.Max(1,d.Width),Math.Max(1,d.Height));
            armed=current;owner.Capture=true;
        }
        internal bool Move(Control owner,MouseEventArgs e,MediaFile current){
            if(armed==null)return false;
            if(!owner.Capture||armed!=current||(e.Button&MouseButtons.Left)==0){Reset();return false;}
            if(threshold.Contains(e.Location))return true;
            Reset();
            try{
                if(!current.SameFile()||!owner.Capture||!Program.Quiet&&(Control.MouseButtons&MouseButtons.Left)==0)return true;
                var data=FileDropData(new[]{current});
                owner.Capture=false;
#if PREVIEW_TEST
                if(Program.Quiet){LastDrop=data;return true;}
#endif
                owner.DoDragDrop(data,DragDropEffects.Copy);
            }catch(Exception ex){Program.Log(ex);}
            finally{if(!owner.IsDisposed)owner.Capture=false;}
            return true;
        }
#if PREVIEW_TEST
        internal DataObject LastDrop;
#endif
    }
    // The document order is the published, immutable projection from the time
    // the viewer was opened. File identity is checked again on each command.
    private sealed class PhotoViewer : Form {
        private readonly Shell host;
        private readonly Palette colors;
        private readonly List<MediaFile> sequence;
        private readonly MediaFile pair;
        private readonly Dictionary<string,DesktopButton> buttons=new Dictionary<string,DesktopButton>();
        private readonly DesktopText viewerText=new DesktopText();
        private readonly TitleDrag titleDrag=new TitleDrag();
        private readonly Timer settle=new Timer{Interval=95};
        private readonly Timer messageTimer=new Timer{Interval=2400};
        private Font textFont,titleFont,smallFont,actionFont;
        private Rectangle comparison,statusRect;
        private double textScale;
        private ContextMenuStrip popup;
        private CancellationTokenSource loading;
        private ViewerFrame frame;
        private BufferDC surface;
        private Rectangle viewport,normal,titleRect;
        private Size documentSize;
        private double dpi,zoom=1,panX,panY,split=.5;
        private int index,mode,threshold=12;
        private bool fit=true,panning,dividing,full,ended,shown,queued;
        private Point previous;
        private string error="",message="",metadata="";
        internal MediaFile Current {get;private set;}
        private bool FromClip=>Current is ClipboardImage;
        internal bool Loaded=>frame!=null&&loading==null&&!settle.Enabled;
        internal int Mode=>mode;
        internal double Split=>split;
        internal int Level=>threshold;
        internal Rectangle DisplayArea=>viewport;
        internal ViewerFrame Decoded=>frame;
        private string T(string key)=>host.T(key);
        private int S(double x)=>(int)Math.Round(x*dpi);
        private DesktopButton Add(string id,string label,string help,Action action,string icon=null,bool accent=false){
            var b=new DesktopButton(colors){Name=id,Text=label,AccessibleName=T(help.Split('\t')[0]),FlatStyle=FlatStyle.Flat,ForeColor=accent?colors.onAccent:colors.ink,
                BackColor=accent?colors.accent:id=="edit"?colors.button:colors.paper,UseVisualStyleBackColor=false,TabStop=true,Cursor=Cursors.Hand,
                TextImageRelation=TextImageRelation.ImageBeforeText,ImageAlign=ContentAlignment.MiddleCenter,TextAlign=ContentAlignment.MiddleCenter};
            b.FlatAppearance.BorderSize=0;b.FlatAppearance.MouseOverBackColor=accent?Blend(colors.accent,Color.White,.14):colors.active;
            if(icon!=null)b.Tag=icon;
            var parts=help.Split('\t');
            b.AccessibleDescription=T(parts[0])+(parts.Length>1?"    "+parts[1]:"");
            b.MouseEnter+=(s,e)=>{if(host.mouseHints&&b.Text.Length<5&&popup?.Visible!=true){hover=b.AccessibleDescription;Invalidate();}};
            b.MouseLeave+=(s,e)=>{hover="";Invalidate();};
            b.Click+=(s,e)=>Safe(action);
            buttons.Add(id,b);Controls.Add(b);return b;
        }
        internal PhotoViewer(Shell owner,MediaFile file,MediaFile second,List<MediaFile> order){
            host=owner;colors=host.c;pair=second;sequence=order;
            Current=file;index=sequence.IndexOf(file);textScale=owner.baseScale;dpi=owner.scale;
            SetStyle(ControlStyles.AllPaintingInWmPaint|ControlStyles.UserPaint|ControlStyles.ResizeRedraw,true);
            AutoScaleMode=AutoScaleMode.None;FormBorderStyle=FormBorderStyle.None;
            Icon=host.Icon;KeyPreview=true;StartPosition=FormStartPosition.CenterParent;ShowInTaskbar=false;
            BackColor=colors.paper;ForeColor=colors.ink;
            var work=Screen.FromControl(owner).WorkingArea;
            MinimumSize=new Size(Math.Min(work.Width,S(505)),Math.Min(work.Height,S(365)));
            Size=new Size(Math.Min(work.Width-16,Math.Min(S(1160),Math.Max(S(690),owner.Width-S(56)))),
                Math.Min(work.Height-16,Math.Min(S(835),Math.Max(S(500),owner.Height-S(52)))));
#if PREVIEW_TEST
            if(Program.Quiet)Opacity=0;
#endif
            Add("close","×","Закрыть\tEsc",Close);
            Add("full","⛶","Во весь экран\tF",Fullscreen);
            Add("more","•••","Ещё",ViewerActions);
            if(pair==null){
                if(FromClip)Add("copy",T("Сохранить как…"),"Сохранить как…\tCtrl+S",SaveBuffer,"save",true);
                else Add("copy",T("Копировать"),"Копировать изображение\tCtrl+C",Copy,"copy",true);
                Add("edit",T("Разметить"),"Разметить\tE",()=>Edit(false),"tool-freehand");
                Add("ocr","","Скопировать текст\tCtrl+T",()=>Edit(true),"copy-text");
                Add("star","☆","В избранное",Star);
                Add("back","‹","Предыдущий\t←",()=>Step(-1));
                Add("next","›","Следующий\t→",()=>Step(1));
            }else{
                Add("side",T("Рядом"),"Рядом\t1",()=>ChangeMode(0));
                Add("wipe",T("Наложение"),"Наложение\t2",()=>ChangeMode(1));
                Add("diff",T("Отличия"),"Отличия\t3",()=>ChangeMode(2));
                var level=Add("level","","Порог различий",LevelMenu);
                level.DropList=true;level.BackColor=colors.button;
            }
            Add("minus","−","Уменьшить\t−",()=>ZoomAt(Centre,zoom/1.25));
            Add("percent","100%","Исходный размер\t1:1",()=>ZoomAt(Centre,1));
            Add("plus","+","Увеличить\t+",()=>ZoomAt(Centre,zoom*1.25));
            Add("fit","⛶","Вписать в окно\t0",Fit);
            settle.Tick+=(s,e)=>{settle.Stop();RequestFrame();};
            messageTimer.Tick+=(s,e)=>{message="";messageTimer.Stop();Invalidate();};
            SetFonts();SetFile(file);
            Shown+=(s,e)=>{shown=true;LayoutViewer();RequestFrame();};
        }
        private string hover="";
        protected override void OnHandleCreated(EventArgs e){
            base.OnHandleCreated(e);
            if(colors!=null)StyleWindow(Handle,colors.light);
        }
        private void SetFonts(){
            viewerText.ResetFonts();
            var oldBody=textFont;var oldTitle=titleFont;var oldSmall=smallFont;var oldAction=actionFont;
            Font Copy(int size,bool strong,string role)=>(Font)host.InterfaceFont(size,strong,role,textScale).Clone();
            textFont=Copy(14,false,"body");
            smallFont=Copy(13,false,"caption");
            titleFont=Copy(16,true,"section");
            actionFont=Copy(14,false,"action");
            viewerText.Tracking=colors.Metrics["tracking"]*textScale;
            foreach(var b in buttons.Values){
                b.DisplayZoom=textScale;b.DisplayScale=dpi;
                b.Font=b.Name=="percent"?textFont:actionFont;
                if(b.Tag is string icon){
                    var old=b.Image;
                    b.Image=host.Glyph(icon,colors.Metrics.IconPixels(textScale));
                    old?.Dispose();
                }
            }
            oldBody?.Dispose();oldTitle?.Dispose();oldSmall?.Dispose();oldAction?.Dispose();
        }
        private void Safe(Action action){
            try{action();}catch(Exception e){
                if(!(e is FileNotFoundException))Program.Log(e);
                Display(T(e is FileNotFoundException?"Файл изменён или перемещён.":"Не удалось выполнить действие."));
            }
        }
        private void Display(string text){
            if(ended)return;message=text;messageTimer.Stop();messageTimer.Start();Invalidate();
        }
        private void SetFile(MediaFile file){
            Current=file;Text=FromClip?T("Снимок в буфере"):Path.GetFileName(file.Path)+(pair==null?"":"  ·  "+Path.GetFileName(pair.Path));
            AccessibleName=Text;error=message="";
            documentSize=new Size(Math.Max(file.DisplayWidth,pair?.DisplayWidth??0),Math.Max(file.DisplayHeight,pair?.DisplayHeight??0));
            if(documentSize.Width<1||documentSize.Height<1)throw new InvalidDataException();
            fit=true;panX=panY=0;
            frame?.Dispose();frame=null;
            if(pair==null){
                buttons["back"].Enabled=FindNextImage(-1)>=0;buttons["next"].Enabled=FindNextImage(1)>=0;
                if(!FromClip)SetStarText();
            }
            LayoutViewer();
            if(shown)RequestFrame();
        }
        private int FindNextImage(int direction){
            if(index<0||pair!=null)return -1;
            for(int i=index+direction;i>=0&&i<sequence.Count;i+=direction)
                if(sequence[i].Type==null)return i;
            return -1;
        }
        private void Step(int direction){
            int n=FindNextImage(direction);
            if(n<0)return;
            var file=sequence[n];
            if(!file.SameFile()){Display(T("Файл изменён или перемещён."));host.RequestScan();return;}
            index=n;SetFile(file);
        }
        private void SetStarText(){
            bool on=(host.library.Mask(Current.Path)&1)!=0;
            var b=buttons["star"];b.Text=on?"★":"☆";b.ForeColor=on?RGB(0xf4bc48):colors.ink;
            b.AccessibleName=b.AccessibleDescription=T(on?"Убрать из избранного":"В избранное");
        }
        private void Star(){
            if(host.recycling){Display(T(GalleryBusy));return;}
            host.ToggleStars(new[]{Current});SetStarText();
        }
        private void RecycleImage(MediaFile file){
            if(host.RecycleBusy){Display(T(GalleryBusy));return;}
            if(file.Length>uint.MaxValue){Display(T(RecycleSizeLimit));return;}
            host.Trash(new[]{file});
            if(host.recycling)Close();
        }
        private void SaveBuffer(){
            if(!FromClip)return;
            host.Guard(()=>host.ExportMemory(Current.Id,this));
        }
        private void Edit(bool ocr,ImageTool tool=ImageTool.Markup){
            if(FromClip){
                var id=Current.Id;
                Close();
                if(ocr)host.Guard(()=>host.ReadMemory(id));else host.Guard(()=>host.EditMemory(id,tool));
                return;
            }
            host.Edit(Current,ocr,tool);Close();
        }
        private void Copy(){
            if(FromClip){Display(T("Снимок в буфере"));return;}
            var file=Current;
            host.Guard(async ()=>{
                await host.CopyFile(file);
                if(!ended&&file==Current)Display(T("Скопировано"));
            });
        }
        private void Drop(string id,List<MenuRow> rows){
            popup?.Dispose();hover="";
            popup=host.CreateMenu(this,rows,dpi,id=="level"?buttons[id].Width:0,textScale);
            OpenMenu(this,popup,buttons[id].Bounds,true,S(4));
        }
#if PREVIEW_TEST
        internal ContextMenuStrip TestMenu=>popup;
#endif
        internal MediaFile Follow {get;private set;}
        internal bool CompareOriginal {get;private set;}
        internal void FollowOriginal(MediaFile original,bool compare){
            host.Validate(Current);host.Validate(original);
            Follow=original;CompareOriginal=compare;Close();
        }
        private void ViewerActions(){
            var file=Current;
            var rows=new List<MenuRow>();
            void Item(string label,Action action,string shortcut=null,bool divider=false,string icon=null)=>
                rows.Add(new MenuRow(T(label),()=>Safe(action),icon:icon,keys:shortcut){divider=divider});
            if(pair==null){
                Item("Разметить",()=>Edit(false),"E",icon:"tool-freehand");
                Item("Скопировать текст",()=>Edit(true),"Ctrl+T",icon:"copy-text");
                Item("Считать QR-код",()=>host.Codes(file,this),"Ctrl+Shift+Q",icon:"qr");
                Item("Линейка на снимке",()=>Edit(false,ImageTool.Measure),"U",icon:"tool-line");
                Item("Найти личные данные",()=>Edit(false,ImageTool.Redact),"Ctrl+Shift+B",icon:"tool-blur");
                if(FromClip){
                    Item("Сохранить как…",SaveBuffer,"Ctrl+S",true,"save");
                    Drop("more",rows);return;
                }
                var original=ImageLinks.Original(host.catalog,file);
                if(original!=null){
                    Item("Открыть оригинал",()=>FollowOriginal(original,false),divider:true);
                    Item("Сравнить с оригиналом",()=>FollowOriginal(original,true));
                }
                rows.Add(new MenuRow(buttons["star"].AccessibleName,()=>Safe(Star),icon:buttons["star"].Text=="★"?"star-filled":"star"){divider=true});
                Item(host.references.ContainsKey(file.Id)?"Открепить":"Закрепить поверх окон",()=>host.Guard(()=>host.FloatPhoto(file)),"P",icon:"pin");
            }
            Item("Показать в папке",()=>host.Reveal(file),"Ctrl+Enter",pair==null,"open-folder");
            Item("Открыть в Windows",()=>host.OpenInWindows(file),"Ctrl+O",icon:"window");
            rows.Add(host.CopyFormats(file,n=>Safe(()=>host.CopyAs(file,n,()=>Display(T("Скопировано"))))));
            if(pair==null)Item("В корзину",()=>RecycleImage(file),divider:true,icon:"delete");
            Drop("more",rows);
        }
        private void LevelMenu(){
            var values=new[]{0,2,4,8,12,16,24,32,48,64}.Append(threshold).Distinct().OrderBy(n=>n);
            Drop("level",values.Select(n=>new MenuRow(n.ToString(),()=>LevelTo(n),n==threshold)).ToList());
        }
        private void LevelTo(int n){
            int next=Math.Min(64,Math.Max(0,n));
            if(frame!=null)frame.Difference(next);
            threshold=next;SetLevelCaption();
            Invalidate();
        }
        private void SetLevelCaption(){
            var button=buttons["level"];
            button.Text=T("Порог")+" "+threshold;
            button.AccessibleName=T("Порог различий")+" · "+threshold;
        }
        private void ChangeMode(int n){
            if(pair==null)return;
            // Keep the current mode and pan if a difference plane cannot be allocated.
            if(n==2&&frame!=null)frame.Difference(threshold);
            mode=n;fit=true;panX=panY=0;LayoutViewer();
            RequestFrame();
        }
        private Point Centre=>new Point(viewport.X+viewport.Width/2,viewport.Y+viewport.Height/2);
        private int PaneWidth=>pair!=null&&mode==0?viewport.Width/2:viewport.Width;
        private double FitScale=>Math.Min(1d,Math.Min(PaneWidth/(double)Math.Max(1,documentSize.Width),viewport.Height/(double)Math.Max(1,documentSize.Height)));
        private string Metadata(Graphics g){
            string dimensions=Current.DisplayWidth+" × "+Current.DisplayHeight;
            if(pair!=null)return dimensions+"  ·  "+pair.DisplayWidth+" × "+pair.DisplayHeight;
            // Drop the time or the complete date first. A partially elided
            // timestamp is easy to misread, particularly at narrow widths.
            bool Fits(string s)=>viewerText.Width(g,s,smallFont)<=titleRect.Width-2;
            string basic=dimensions+"  ·  "+host.SizeLabel(Current.Length);
            if(!Fits(basic))return dimensions;
            string full=basic+"  ·  "+Current.Modified.ToString("g",host.Locale);
            if(Fits(full))return full;
            string date=basic+"  ·  "+Current.Modified.ToString("d",host.Locale);
            return Fits(date)?date:basic;
        }
        private void LayoutViewer(){
            if(!buttons.ContainsKey("fit")||ended||documentSize.IsEmpty)return;
            var design=colors.Metrics;
            using var measure=IsHandleCreated?CreateGraphics():null;
            int w=ClientSize.Width,h=ClientSize.Height;
            int inset=S(design.Padding),gap=S(design.Gap),smallGap=S(Math.Max(2,design.Gap/3));
            int minContent=Math.Max(Math.Max(textFont.Height,actionFont.Height),design.IconPixels(textScale));
            int bh=Math.Max(S(design.ControlHeight),minContent+S(8));
            int titleHeight=PairHeight(titleFont,smallFont,dpi,host.LineGap);
            int header=Math.Max(bh+S(22),titleHeight),footer=bh+S(18);
            viewport=R(1,header,w-2,h-header-footer);
            int right=w-inset,y=(header-bh)/2;
            int CaptionWidth(string id){
                var b=buttons[id];
                return viewerText.Width(measure,b.Text,b.Font)+(b.Image==null?0:b.Image.Width+b.ImageGap);
            }
            void Place(string id,int width,bool visible=true,int after=0){
                var b=buttons[id];b.Visible=visible;
                if(!visible)return;
                right-=width;b.Bounds=R(right,y,width,bh);right-=after==0?smallGap:after;
            }
            Place("close",bh);Place("full",bh,w>=S(558));Place("more",bh,true,gap);
            int titleRight=right;
            bool stacked=false;
            if(pair==null){
                int buttonWidth=Math.Max(CaptionWidth("copy"),CaptionWidth("edit"))+S(24);
                int minimum=S(155)+inset;
                bool canEdit=right-2*buttonWidth-gap>=minimum;
                buttons["copy"].ActionRow=buttons["edit"].ActionRow=canEdit;
                Place("copy",Math.Min(buttonWidth,Math.Max(S(85),right-inset-S(76))),true,gap);
                var copy=buttons["copy"];
                copy.FitCaption(measure,copy.Text,copy.Width-6-(copy.Image==null?0:copy.Image.Width+copy.ImageGap));
                Place("edit",buttonWidth,canEdit,gap);
                Place("ocr",bh,right-bh>=minimum);
                Place("star",bh,!FromClip&&right-bh>=minimum);
            }else{
                string[] ids={"side","wipe","diff"};
                int pad=S(InterfaceValues.GroupInset);
                var longest=ids.OrderByDescending(CaptionWidth).First();
                int width=CaptionWidth(longest)+S(22);
                int space=S(SegmentGap);
                int ideal=3*width+2*(space+pad);
                stacked=right-ideal-inset-gap<S(248);
                if(stacked){
                    y=header;header+=bh+gap;
                    viewport=R(1,header,w-2,h-header-footer);
                    right=w-inset;
                }
                int groupWidth=stacked?w-2*inset:ideal;
                comparison=R(right-groupWidth,y,groupWidth,bh);
                int step=groupWidth-2*pad+space;
                for(int i=0;i<ids.Length;i++){
                    var b=buttons[ids[i]];b.SetSegment(comparison,dpi);
                    int start=step*i/3;
                    b.Bounds=R(comparison.Left+pad+start,y+pad,step*(i+1)/3-start-space,bh-2*pad);
                    b.FitCaption(measure,buttons[longest].Text,step/3-space-10);
                    b.ForeColor=i==mode?colors.ink:colors.sub;b.BackColor=i==mode?colors.SegmentChoice:colors.SegmentTrack;
                }
                if(measure!=null){
                    int shift=DesktopButton.BalanceRow(buttons["side"].RowOffset(measure),
                        buttons["wipe"].RowOffset(measure),buttons["diff"].RowOffset(measure));
                    foreach(string id in ids)buttons[id].RowShift=shift;
                }
                right=comparison.Left-gap;
            }
            var close=buttons["close"].Bounds;
            titleRect=R(inset,0,(stacked?titleRight:right)-inset-gap,close.Top+close.Bottom);
            titleDrag.Place(titleRect,pair==null&&!FromClip?viewerText.Width(measure,Text,titleFont):0,
                titleFont.Height,PairStep(titleFont,smallFont,dpi,host.LineGap));
            metadata=Metadata(measure);
            right=w-inset;y=viewport.Bottom+(footer-bh)/2;
            Place("fit",bh,true,gap);
            Place("plus",bh);Place("percent",Math.Max(S(62),viewerText.Width(measure,"2400%",textFont)+S(12)));Place("minus",bh);
            int left=inset;
            if(pair==null){
                buttons["back"].Visible=buttons["next"].Visible=!FromClip;
                buttons["back"].Bounds=R(left,y,bh,bh);
                buttons["next"].Bounds=R(left+bh+smallGap,y,bh,bh);
                if(!FromClip)left+=2*bh+smallGap+gap;
            }else{
                SetLevelCaption();
                var level=buttons["level"];
                int text=viewerText.Width(measure,T("Порог")+" 88",actionFont);
                int width=Math.Min(right-left,Math.Max(S(125),text+bh*4/3+S(8)));
                level.Visible=mode==2;level.Bounds=R(left,y,width,bh);
                level.FitCaption(measure,T("Порог")+" 88",width-bh*4/3-2);
                if(mode==2)left+=width+gap;
            }
            statusRect=R(left,y,right-left-gap,bh);
            if(fit)zoom=FitScale;
            LimitPan();Invalidate();
        }
        private void LimitPan(){
            double x=Math.Max(0,(documentSize.Width*zoom-PaneWidth)/2d);
            double y=Math.Max(0,(documentSize.Height*zoom-viewport.Height)/2d);
            panX=Math.Max(-x,Math.Min(x,panX));panY=Math.Max(-y,Math.Min(y,panY));
            buttons["percent"].Text=zoom<.01?"<1%":Math.Round(100*zoom)+"%";
        }
        private void Fit(){fit=true;zoom=FitScale;panX=panY=0;LimitPan();RequestFrame();}
        private void ZoomAt(Point p,double value){
            if(viewport.IsEmpty)return;
            double next=Math.Max(Math.Min(.05,FitScale),Math.Min(24,value)),ratio=next/Math.Max(.000001,zoom);
            int x=viewport.X+PaneWidth/2;
            if(mode==0&&pair!=null&&p.X>Centre.X)x+=PaneWidth;
            if(p==Centre)x=p.X;
            panX=(p.X-x)-(p.X-x-panX)*ratio;
            panY=(p.Y-Centre.Y)-(p.Y-Centre.Y-panY)*ratio;
            fit=false;zoom=next;LimitPan();ScheduleFrame();
        }
        private void Fullscreen(){
            if(!full){normal=Bounds;full=true;Bounds=Screen.FromHandle(Handle).Bounds;}
            else{full=false;Bounds=normal;}
            LayoutViewer();ScheduleFrame();
        }
        private Rectangle NeededRegion(){
            if(fit)return new Rectangle(Point.Empty,documentSize);
            // Small overscan lets the user pan without decoding each mouse move.
            double cx=documentSize.Width/2d-panX/zoom,cy=documentSize.Height/2d-panY/zoom;
            double dx=.59*PaneWidth/zoom,dy=.59*viewport.Height/zoom;
            return Rectangle.FromLTRB(Math.Max(0,(int)Math.Floor(cx-dx)),Math.Max(0,(int)Math.Floor(cy-dy)),
                Math.Min(documentSize.Width,(int)Math.Ceiling(cx+dx)),Math.Min(documentSize.Height,(int)Math.Ceiling(cy+dy)));
        }
        // At 1:1 the existing WIC crop includes overscan on all four sides.
        // Only reuse it when DrawImageUnscaled places the very same pixels
        // on screen. Round-to-even can move an odd-origin crop by one pixel.
        private bool CanPan(Rectangle area,Size raster){
            if(fit||zoom!=1||pair!=null||FromClip||frame==null||frame.File!=Current||
               frame.A.Size!=frame.Region.Size||raster!=area.Size||frame.Region.Size!=area.Size)return false;
            bool Covers(int start,int size,int doc,double pan,int old,int length,int next){
                double origin=start+(size-doc)/2d;
                int at=(int)Math.Round(origin+old+pan)-old;
                if(at!=(int)Math.Round(origin+next+pan)-next)return false;
                return at+old<=Math.Max(start,at)&&at+old+length>=Math.Min(start+size,at+doc);
            }
            var crop=frame.Region;
            return Covers(viewport.X,viewport.Width,documentSize.Width,panX,crop.X,crop.Width,area.X)&&
                   Covers(viewport.Y,viewport.Height,documentSize.Height,panY,crop.Y,crop.Height,area.Y);
        }
        private void ScheduleFrame(){
            if(ended||!shown)return;
            settle.Stop();settle.Start();Invalidate();
        }
        private async void RequestFrame(){
            settle.Stop();
            if(ended||!shown||viewport.Width<2||viewport.Height<2)return;
            Invalidate();
            if(loading!=null){queued=true;loading.Cancel();return;}
            var area=NeededRegion();
            var raster=ViewerFrame.RasterSize(area,zoom,pair!=null);
            if(frame!=null&&frame.File==Current&&frame.Region==area&&frame.A.Size==raster)return;
            var job=loading=new CancellationTokenSource();
            var token=job.Token;
            var file=Current;var sourceSize=documentSize;int level=mode==2?threshold:-1;
            ViewerFrame result=null;
            try{
                if(CanPan(area,raster)){
                    // Recheck the original file identity off the UI thread,
                    // just as for a fresh decode. Do not lend the bitmap to it.
                    await Task.Run(()=>{using(NativeImage.OpenImage(file)){}},token);
                    return;
                }
                result=await Task.Run(()=>ViewerFrame.Load(file,pair,sourceSize,area,raster,level,token),token);
                if(token.IsCancellationRequested||ended||file!=Current)return;
                if(mode==2)result.Difference(threshold);
                frame?.Dispose();frame=result;result=null;error="";
            }catch(OperationCanceledException){}
            catch(Exception ex){
                if(!token.IsCancellationRequested&&!ended){
                    error=T(ex is FileNotFoundException?"Файл изменён или перемещён.":"Не удалось открыть изображение.");
                    frame?.Dispose();frame=null;
                    if(ex is FileNotFoundException)host.RequestScan();
                }
            }finally{
                result?.Dispose();loading=null;job.Dispose();
                if(!ended){
                    Invalidate();
                    if(queued){queued=false;RequestFrame();}
                }
            }
        }
        private void DrawImage(Graphics g,Bitmap image,Rectangle pane,Rectangle clip){
            if(image==null||clip.Width<=0||clip.Height<=0)return;
            var source=frame.Region;
            int x=(int)Math.Round(pane.X+(pane.Width-documentSize.Width*zoom)/2+source.X*zoom+panX);
            int y=(int)Math.Round(pane.Y+(pane.Height-documentSize.Height*zoom)/2+source.Y*zoom+panY);
            int w=Math.Max(1,(int)Math.Round(zoom*source.Width)),h=Math.Max(1,(int)Math.Round(zoom*source.Height));
            var save=g.Save();
            g.SetClip(clip,CombineMode.Intersect);
            if(w==image.Width&&h==image.Height)g.DrawImageUnscaled(image,x,y);
            else{
                g.InterpolationMode=zoom>=2?InterpolationMode.NearestNeighbor:InterpolationMode.Bilinear;
                g.PixelOffsetMode=PixelOffsetMode.Half;
                g.DrawImage(image,R(x,y,w,h),0,0,image.Width,image.Height,GraphicsUnit.Pixel);
            }
            g.Restore(save);
        }
        private int Divider=>viewport.Left+(int)Math.Round(viewport.Width*split);
        private Rectangle DividerHandle{
            get{
                int size=Math.Min(S(30),Math.Min(viewport.Width,viewport.Height));
                int x=Math.Max(viewport.Left,Math.Min(viewport.Right-size,Divider-size/2));
                return R(x,Centre.Y-size/2,size,size);
            }
        }
        private bool AtDivider(Point p)=>mode==1&&viewport.Contains(p)&&
            (DividerHandle.Contains(p)||Math.Abs(p.X-Divider)<S(15));
        private void DrawDivider(Graphics g){
            var handle=DividerHandle;
            float cx=handle.X+handle.Width*.5f,cy=handle.Y+handle.Height*.5f,step=handle.Width*.105f;
            using(var brush=new SolidBrush(colors.accent))g.FillEllipse(brush,handle);
            using(var pen=new Pen(colors.onAccent,Math.Max(1f,(float)(colors.Metrics["arrow"]*textScale)))){
                pen.StartCap=pen.EndCap=LineCap.Round;pen.LineJoin=LineJoin.Round;
                for(int dir=-1;dir<=1;dir+=2){
                    float x=cx+dir*step;
                    g.DrawLines(pen,new[]{new PointF(x,cy-step),new PointF(x+dir*step,cy),new PointF(x,cy+step)});
                }
            }
        }
        protected override void OnPaintBackground(PaintEventArgs e){}
        protected override void OnPaint(PaintEventArgs e){
            if(ended||ClientSize.Width<2||ClientSize.Height<2||WindowState==FormWindowState.Minimized)return;
            if(surface==null||surface.Size!=ClientSize){surface?.Dispose();surface=new BufferDC(e.Graphics,ClientSize);}
            using(var g=surface.Begin()){
                g.Clear(colors.paper);
                using(var area=new SolidBrush(Blend(colors.frame,Color.Black,colors.light?.08:.23)))g.FillRectangle(area,viewport);
                g.SmoothingMode=SmoothingMode.AntiAlias;
                using(var p=colors.OutlinePen(colors.line,textScale))
                    if(p!=null)g.DrawRectangle(p,0,0,ClientSize.Width-1,ClientSize.Height-1);
                if(pair!=null&&!comparison.IsEmpty){
                    DesktopButton.PaintTrack(g,comparison,colors,dpi,textScale);
                }
                void Caption(string text,Font font,Rectangle r,Color ink,bool center=false){
                    if(r.Width>0&&r.Height>0&&!string.IsNullOrEmpty(text))viewerText.Print(g,text,font,r,ink,center?1:0);
                }
                PrintPair(viewerText,g,titleRect,Text,metadata,titleFont,smallFont,colors.ink,colors.sub,dpi,host.LineGap);
                if(frame!=null){
                    if(pair==null)DrawImage(g,frame.A,viewport,viewport);
                    else if(mode==0){
                        var a=R(viewport.X,viewport.Y,PaneWidth,viewport.Height);
                        var b=R(a.Right,viewport.Y,PaneWidth,viewport.Height);
                        DrawImage(g,frame.A,a,a);DrawImage(g,frame.B,b,b);
                        using(var pen=new Pen(colors.line,S(2)))g.DrawLine(pen,a.Right,viewport.Top,a.Right,viewport.Bottom);
                    }else if(mode==1){
                        int at=Divider;
                        DrawImage(g,frame.A,viewport,R(viewport.X,viewport.Y,at-viewport.X,viewport.Height));
                        DrawImage(g,frame.B,viewport,R(at,viewport.Y,viewport.Right-at,viewport.Height));
                        using(var pen=new Pen(colors.accent,S(2)))g.DrawLine(pen,at,viewport.Top,at,viewport.Bottom);
                        DrawDivider(g);
                    }else if(frame.Delta!=null)DrawImage(g,frame.Delta,viewport,viewport);
                }else Caption(error==""?T("Загрузка…"):error,textFont,viewport,colors.sub,true);
                string status=FromClip?T("Без файла"):pair==null?(index<0?"":(index+1)+" / "+sequence.Count):
                    mode==2?frame==null||frame.Pixels<1?"":(100d*frame.Changed/frame.Pixels).ToString("0.00",host.Locale)+"%  ·  "+T("В кадре"):
                    mode==1?T("Перетащите разделитель"):T("Рядом");

                Caption(message!=""?message:hover!=""?hover:status,smallFont,
                    statusRect,message!=""?colors.ink:colors.sub);
            }
            surface.Draw(e.Graphics,ClientRectangle);
        }
        protected override void OnResize(EventArgs e){
            base.OnResize(e);
            if(!shown||ended||WindowState==FormWindowState.Minimized)return;
            LayoutViewer();ScheduleFrame();
        }
        protected override void WndProc(ref Message m){
            if(m.Msg==0x84&&shown&&!ended){
                Point p=PointToClient(new Point(unchecked((short)m.LParam.ToInt64()),unchecked((short)(m.LParam.ToInt64()>>16))));
                if(!full){
                    int a=S(5);
                    bool l=p.X<a,r=p.X>=ClientSize.Width-a,t=p.Y<a,b=p.Y>=ClientSize.Height-a;
                    if(l||r||t||b){
                        m.Result=(IntPtr)(t?(l?13:r?14:12):b?(l?16:r?17:15):l?10:11);
                        return;
                    }
                    if(p.Y<titleRect.Bottom&&p.X<titleRect.Right&&!titleDrag.Area.Contains(p)){m.Result=(IntPtr)2;return;}
                }
            }
            if(m.Msg==0xa3&&shown){Fullscreen();m.Result=IntPtr.Zero;return;}
            base.WndProc(ref m);
            if(m.Msg==0x2e0&&shown&&!ended)ApplyScale(GetDpiForWindow(Handle)/96d*host.requestedZoom/100d);
        }
        private void ApplyScale(double factor){
            popup?.Dispose();popup=null;hover="";
            var work=Screen.FromHandle(Handle).WorkingArea;
            textScale=factor;
            dpi=textScale*colors.Metrics.Density;
            SetFonts();
            MinimumSize=new Size(Math.Min(work.Width,S(505)),Math.Min(work.Height,S(365)));
            LayoutViewer();ScheduleFrame();
        }
#if PREVIEW_TEST
        internal byte[] TestPanPixels(){
            using(var image=new Bitmap(ClientSize.Width,ClientSize.Height))
            using(var bytes=new MemoryStream()){
                using(var g=Graphics.FromImage(image))DrawImage(g,frame.A,viewport,viewport);
                image.Save(bytes,System.Drawing.Imaging.ImageFormat.Png);
                return bytes.ToArray();
            }
        }
        internal void TestPan(int dx,int dy,bool fresh=false){
            if(fresh){frame?.Dispose();frame=null;}
            panX+=dx;panY+=dy;LimitPan();RequestFrame();
        }
        internal void TestDivider()=>OnMouseDown(new MouseEventArgs(MouseButtons.Left,2,Divider,Centre.Y,0));
        internal Rectangle TestDividerHandle=>DividerHandle;
        internal string TestMetadata=>metadata;
        internal bool TestBusyEdits(){
            Star();
            if(message!=T(GalleryBusy))return false;
            message="";
            RecycleImage(Current);
            return !ended&&Visible&&message==T(GalleryBusy);
        }
        internal Rectangle TestTitleArea=>titleRect;
        internal int TestTitleStep=>PairStep(titleFont,smallFont,dpi,host.LineGap);
        internal void TestScale(double factor)=>ApplyScale(factor);
        internal bool InspectTitleDrag(){
            if(!Program.Quiet)throw new InvalidOperationException();
            if(pair!=null||FromClip)return titleDrag.Area.Width==0;
            int x=titleDrag.Area.X+1,y=titleDrag.Area.Top+titleDrag.Area.Height/2;
            var down=new MouseEventArgs(MouseButtons.Left,1,x,y,0);
            var move=new MouseEventArgs(MouseButtons.Left,1,x+SystemInformation.DragSize.Width+1,y,0);
            OnMouseDown(down);OnMouseMove(down);
            if(titleDrag.LastDrop!=null)return false;
            Capture=false;
            OnMouseMove(move);
            if(titleDrag.LastDrop!=null)return false;
            OnMouseDown(down);OnMouseMove(move);
            return !Capture&&titleDrag.LastDrop?.GetFileDropList().Count==1&&titleDrag.LastDrop.GetFileDropList()[0]==Current.Path;
        }
#endif
        protected override bool ShowWithoutActivation=>Program.Quiet;
        protected override void OnMouseWheel(MouseEventArgs e){
            if(viewport.Contains(e.Location))ZoomAt(e.Location,zoom*Math.Pow(1.18,e.Delta/120d));
            base.OnMouseWheel(e);
        }
        protected override void OnMouseDown(MouseEventArgs e){
            base.OnMouseDown(e);
            if(e.Button==MouseButtons.Left&&titleDrag.Area.Contains(e.Location)){
                if(e.Clicks>1)Fullscreen();else titleDrag.Arm(this,e,Current);
                return;
            }
            if(!viewport.Contains(e.Location))return;
            if(e.Button==MouseButtons.Right){Safe(ViewerActions);return;}
            if(e.Button!=MouseButtons.Left)return;
            bool hit=AtDivider(e.Location);
            if(e.Clicks>1){
                if(hit){split=.5;Invalidate();}
                else if(fit)ZoomAt(e.Location,1);else Fit();
                return;
            }
            panning=!hit;dividing=hit;previous=e.Location;Capture=true;
        }
        protected override void OnMouseMove(MouseEventArgs e){
            if(titleDrag.Move(this,e,Current))return;
            if(dividing){
                split=Math.Max(.02,Math.Min(.98,(e.X-viewport.X)/(double)viewport.Width));Invalidate();
            }else if(panning){
                panX+=e.X-previous.X;panY+=e.Y-previous.Y;previous=e.Location;
                LimitPan();ScheduleFrame();
            }
            Cursor=AtDivider(e.Location)?Cursors.VSplit:panning?Cursors.SizeAll:
                titleDrag.Area.Contains(e.Location)?Cursors.Hand:Cursors.Default;
            base.OnMouseMove(e);
        }
        protected override void OnMouseUp(MouseEventArgs e){
            titleDrag.Reset();panning=dividing=false;Capture=false;base.OnMouseUp(e);
        }
        protected override void OnMouseCaptureChanged(EventArgs e){
            if(!Capture){titleDrag.Reset();panning=dividing=false;}base.OnMouseCaptureChanged(e);
        }
        internal bool HandleKey(Keys key){
            switch(key){
                case Keys.Escape:if(full)Fullscreen();else Close();return true;
                case Keys.F:case Keys.F11:Fullscreen();return true;
                case Keys.Left:if(pair==null)Step(-1);else if(mode==1){split=Math.Max(.02,split-.05);Invalidate();}else if(mode==2)LevelTo(threshold-1);return true;
                case Keys.Right:if(pair==null)Step(1);else if(mode==1){split=Math.Min(.98,split+.05);Invalidate();}else if(mode==2)LevelTo(threshold+1);return true;
                case Keys.D0:case Keys.NumPad0:Fit();return true;
                case Keys.D1:if(pair==null)ZoomAt(Centre,1);else ChangeMode(0);return true;
                case Keys.D2:ChangeMode(1);return true;
                case Keys.D3:ChangeMode(2);return true;
                case Keys.Add:case Keys.Oemplus:case Keys.Shift|Keys.Oemplus:ZoomAt(Centre,zoom*1.25);return true;
                case Keys.Subtract:case Keys.OemMinus:ZoomAt(Centre,zoom/1.25);return true;
                case Keys.Control|Keys.C:Copy();return true;
                case Keys.Control|Keys.S:if(FromClip)SaveBuffer();return true;
                case Keys.Control|Keys.O:if(!FromClip)host.OpenInWindows(Current);return true;
                case Keys.Control|Keys.Enter:if(!FromClip)host.Reveal(Current);return true;
                case Keys.P:if(!FromClip)host.Guard(()=>host.FloatPhoto(Current));return true;
                case Keys.Control|Keys.T:Edit(true);return true;
                case Keys.E:Edit(false);return true;
                case Keys.U:if(pair==null)Edit(false,ImageTool.Measure);return true;
                case Keys.Control|Keys.Shift|Keys.B:if(pair==null)Edit(false,ImageTool.Redact);return true;
                case Keys.Control|Keys.Shift|Keys.Q:if(pair==null)host.Codes(Current,this);return true;
                case Keys.Apps:ViewerActions();return true;
            }
            return false;
        }
        protected override bool ProcessCmdKey(ref Message msg,Keys key){
            try{if(HandleKey(key))return true;}
            catch(Exception e){Safe(()=>{throw e;});return true;}
            return base.ProcessCmdKey(ref msg,key);
        }
        protected override void Dispose(bool disposing){
            if(disposing&&!ended){
                ended=true;loading?.Cancel();settle.Dispose();messageTimer.Dispose();viewerText.Dispose();popup?.Dispose();
                frame?.Dispose();surface?.Dispose();
                foreach(var b in buttons.Values)b.Image?.Dispose();
                textFont?.Dispose();titleFont?.Dispose();smallFont?.Dispose();actionFont?.Dispose();
            }
            base.Dispose(disposing);
        }
    }

 }
}
