using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.IO.Compression;
using System.Collections.Generic;
using System.Text;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private Palette c;
    private int language,pack,profileSlot=-1;
    private bool slim,wide,thin,drawer;
    private int bar,rail,rim,pad,logicalW,logicalH;
    // Share the glyph origin as well as the hit target axis. Never move the
    // icons on expansion, overlay, density change or a responsive breakpoint.
    private const int RailSlim=56,RailInset=10,RailAxis=RailSlim/2;
    private int RailFull=>Tuned?Math.Min(258,Math.Max(160,(int)Math.Round(ui["rail"]*baseScale/scale))):208;
    private const int RailIcon=RailAxis-8;
    private int RailText=>RailAxis+10+IconDistance+(IconSize(16)-16)/2;
    private Rectangle sheet,content,searchRect;
    private TextBox search;
    private Color searchHint;
    private Rectangle SearchTextArea=>R(searchRect.X+36,searchRect.Y,searchRect.Width-(wide?106:44),searchRect.Height);
    private string draft="";
    // Drawing text on a GDI+ bitmap makes GDI+ copy a temporary DIB each
    // time TextRenderer borrows its HDC. Share a single screen-compatible DC.
    private sealed partial class BufferDC : IDisposable {
        [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
        [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleBitmap(IntPtr dc,int w,int h);
        [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc,IntPtr obj);
        [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr obj);
        [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
        [DllImport("gdi32.dll")] static extern bool BitBlt(IntPtr dst,int x,int y,int w,int h,IntPtr src,int sx,int sy,uint rop);
        internal readonly Size Size;
        private IntPtr dc,bmp,previous;
        internal BufferDC(Graphics destination,Size size,bool forModal=false){
            Size=size;
            IntPtr target=destination.GetHdc();
            try{
                dc=CreateCompatibleDC(target);
                modal=forModal;
                if(forModal)bmp=PV_ModalSurface(size.Width,size.Height);
                if(bmp==IntPtr.Zero)bmp=CreateCompatibleBitmap(target,size.Width,size.Height);
                if(dc==IntPtr.Zero||bmp==IntPtr.Zero)throw new OutOfMemoryException();
                previous=SelectObject(dc,bmp);
                if(previous==IntPtr.Zero)throw new InvalidOperationException();
            }catch{Dispose();throw;}
            finally{destination.ReleaseHdc(target);}
        }
        internal Graphics Begin()=>Graphics.FromHdc(dc);
        internal void Draw(Graphics output,Rectangle dirty){
            IntPtr dst=output.GetHdc();
            try{BitBlt(dst,dirty.X,dirty.Y,dirty.Width,dirty.Height,dc,dirty.X,dirty.Y,0x00cc0020);}
            finally{output.ReleaseHdc(dst);}
        }
        public void Dispose(){
            if(previous!=IntPtr.Zero)SelectObject(dc,previous);
            if(bmp!=IntPtr.Zero)DeleteObject(bmp);
            if(dc!=IntPtr.Zero)DeleteDC(dc);
            dc=bmp=previous=IntPtr.Zero;
        }
    }
    private BufferDC surface,dimmedSurface;
    private Graphics canvas;
    private Rectangle paintBounds;
    private readonly Dictionary<(string,int,string),int> textWidths=new Dictionary<(string,int,string),int>();
    private bool Painting(Rectangle r)=>r.IntersectsWith(paintBounds);
    private readonly Dictionary<int,Font> fonts=new Dictionary<int,Font>();
    // Size 0 denotes the original bundled bitmap. A tuple avoids building
    // temporary “key.size” strings on every hover or thumbnail repaint.
    private readonly Dictionary<(string name,int size),Bitmap> icons=new Dictionary<(string,int),Bitmap>();
    private readonly Dictionary<string,string> words=new Dictionary<string,string>();
    private string[][] themes;
    private readonly string[] packFiles={"Classic","Mono",null,null,"Pixelarticons","HackerNoon","Retro16","Optics","Windows · Segoe"};
    internal string T(string key)=>words.TryGetValue(key,out var row)?row:key;
    private int Px(double n)=>(int)Math.Round(n*scale);
    private int Unit(int n)=>(int)Math.Round(n/scale);
    private Rectangle D(Rectangle r)=>Rectangle.FromLTRB(Px(r.Left),Px(r.Top),Px(r.Right),Px(r.Bottom));
    private static Rectangle Inside(Rectangle r,int n)=>Rectangle.Inflate(r,-n,-n);
    private Font Face(int size,bool strong=false,string role=null)=>Tuned?
        InterfaceFont(size,strong,role,baseScale):FacePx(Math.Max(8,Px(size)),strong);
    private Font FacePx(int size,bool strong=false){
        int k=strong?-size:size;
        if(!fonts.TryGetValue(k,out var f)){
            f=(strong?headingFace??typeface:typeface)?.Get(size,strong)??new Font(strong?"Segoe UI Semibold":"Segoe UI",size,FontStyle.Regular,GraphicsUnit.Pixel);
            fonts.Add(k,f);
        }
        return f;
    }
    internal static void LoadLocale(Dictionary<string,string> words,int id,bool player=false){
        words.Clear();
        ReadLabels(words,id,player,null);
    }
    // Resolve one warning before the UI exists or after it returned to the
    // tray. Do not restore the full translation table just for one message.
    internal static string ColdLabel(string source,int id){
        if(string.IsNullOrEmpty(source))return source;
        try{return ReadLabels(null,id,false,source);}
        catch(Exception e)when(e is IOException||e is InvalidDataException||e is ArgumentException){return source;}
    }
    private static string ReadLabels(Dictionary<string,string> words,int id,bool player,string find){
        if(id<1||id>5)return find;
        using(var zip=new ZipArchive(typeof(Shell).Assembly.GetManifestResourceStream("ShareY.Desktop")))
        using(var reader=new StreamReader(zip.GetEntry((player?"player":"labels")+id)?.Open()??throw new InvalidDataException(),Encoding.UTF8)){
            // bundle.py emits alternating key and translation lines. Reading
            // them directly avoids allocating a third string for every pair.
            string key;
            while((key=reader.ReadLine())!=null){
                string value=reader.ReadLine()??throw new InvalidDataException();
                if(find==null)words[key]=value;
                else if(key==find)return value;
            }
        }
        return find;
    }
    private void LoadData(){
        using(var zip=new ZipArchive(typeof(Shell).Assembly.GetManifestResourceStream("ShareY.Desktop"))){
            string[][] Table(string name){
                using(var r=new StreamReader(zip.GetEntry(name).Open(),Encoding.UTF8))
                    return r.ReadToEnd().Split('\n').Select(s=>s.Split('\t')).ToArray();
            }
            themes=Table("themes");
            foreach(var item in zip.Entries.Where(e=>e.Name.EndsWith(".png"))){
                using(var input=item.Open())using(var image=Image.FromStream(input))
                    icons.Add((Path.GetFileNameWithoutExtension(item.Name),0),new Bitmap(image));
            }
        }
    }
    // Index pack offsets once, then rasterise only the glyphs actually used at
    // this DPI. Each scaled image has a single owner and dies on a scale change.
    private readonly Dictionary<string,(BinaryReader input,long offset,int planes)> glyphs=
        new Dictionary<string,(BinaryReader,long,int)>();
    private readonly List<BinaryReader> packStreams=new List<BinaryReader>();
    [DllImport("ShareY.Core.dll",ExactSpelling=true,CharSet=CharSet.Unicode)]
    private static extern bool PV_Symbol(string key,int size,int ink,IntPtr pixels,int stride);
    private Bitmap SystemSymbol(string key,int size){
        var image=new Bitmap(size,size,PixelFormat.Format32bppPArgb);
        bool ok=false;
        try{
            var data=image.LockBits(new Rectangle(0,0,size,size),ImageLockMode.WriteOnly,image.PixelFormat);
            try{ok=PV_Symbol(key,size,ColorTranslator.ToWin32(c.ink),data.Scan0,data.Stride);}
            finally{image.UnlockBits(data);}
            return ok?image:null;
        }finally{if(!ok)image.Dispose();}
    }
    private byte[] glyphPixels;
    private Bitmap Glyph(string key,int size){
        if(key=="copy-data"){
            key="copy";
            if(pack==0){
                var plain=SystemSymbol(key,size);
                if(plain!=null)return plain;
            }
        }
        if(!glyphs.TryGetValue(key,out var slot))return null;
        if(pack==8){
            var symbol=SystemSymbol(key,size);
            if(symbol!=null)return symbol;
        }
        var input=slot.input;
        input.BaseStream.Position=slot.offset;
        // The UI thread owns both the seekable pack reader and this scratch
        // buffer. The bitmap gets its own copy before any other icon can draw.
        var b=glyphPixels??(glyphPixels=new byte[48*48*4]);
        int bytes=48*48*slot.planes;
        for(int pos=0;pos<bytes;){
            int n=input.Read(b,pos,bytes-pos);
            if(n==0)return null;
            pos+=n;
        }
        if(slot.planes==1){
            // Expand backwards so the output cannot overwrite unread alpha.
            var ink=c.ink;
            for(int i=48*48-1;i>=0;i--){
                int a=b[i];b[4*i+3]=(byte)a;
                b[4*i]=(byte)(ink.B*a/255);b[4*i+1]=(byte)(ink.G*a/255);b[4*i+2]=(byte)(ink.R*a/255);
            }
        }
        using(var image=new Bitmap(48,48,PixelFormat.Format32bppPArgb)){
            var locked=image.LockBits(new Rectangle(0,0,48,48),ImageLockMode.WriteOnly,image.PixelFormat);
            try{Marshal.Copy(b,0,locked.Scan0,b.Length);}finally{image.UnlockBits(locked);}
            var tile=new Bitmap(size,size,PixelFormat.Format32bppPArgb);
            using(var g=Graphics.FromImage(tile)){
                g.InterpolationMode=InterpolationMode.HighQualityBicubic;g.PixelOffsetMode=PixelOffsetMode.HighQuality;
                g.DrawImage(image,new Rectangle(0,0,size,size));
            }
            return tile;
        }
    }
    private string FramePath=>Path.Combine(Program.Profile,"frame.txt");
    private void Mount(){
        ReadFrameStyle();
        search=new TextBox{BorderStyle=BorderStyle.None,TabStop=true,MaxLength=160,Visible=false,Text=draft};
        search.TextChanged+=(s,e)=>{
            if(settingSearch)return;
            draft=search.Text;focusId="search";chosen=0;
            if(GalleryScope)SetFilter(f=>{f.Query=draft;return f;});
            else{
                scroll=0;
                if(draft.Length>0&&briefList)EnsureFresh();
            }
            Invalidate();
        };
        search.LostFocus+=(s,e)=>{if(search!=null&&draft.Length==0)search.Visible=false;Invalidate();};
        search.KeyDown+=(s,e)=>{
            if(e.KeyData==Keys.Down||e.KeyData==Keys.Up||e.KeyData==Keys.Enter||e.KeyData==Keys.Escape){
                var message=Message.Create(search.Handle,0x100,(IntPtr)e.KeyData,IntPtr.Zero);
                e.SuppressKeyPress=ProcessCmdKey(ref message,e.KeyData);
            }
        };
        search.GotFocus+=(s,e)=>{focusId="search";Invalidate();};
        Controls.Add(search);
        try{mouseHints=GalleryProfile.ReadSafe(HintsFile,Encoding.ASCII,8)!="0";}catch{mouseHints=true;}
        hintTimer=new Timer{Interval=520};
        hintTimer.Tick+=(s,e)=>ShowHint();
        noticeTimer=new Timer{Interval=3200};
        noticeTimer.Tick+=(s,e)=>{noticeTimer.Stop();notice="";undoPrompt=false;RedrawStatus();};
    }
    private int featureMode;
    private void Configure(){
        if(ui==null)ui=InterfaceValues.Read();
        bool reload=themes==null||c==null||pack!=Value("IconPack");
        bool reloadActions=features==null||language!=Value("LanguageId")||featureMode!=Value("FinishOnRelease");
        if(themes==null||language!=Value("LanguageId")){
            LoadLocale(words,Value("LanguageId"));
            if(memoryImage!=null)memoryImage.Path=T("Снимок в буфере");
        }
        language=Value("LanguageId");pack=Value("IconPack");
        if(reloadActions){featureMode=Value("FinishOnRelease");LoadFeatures();LoadNavigation();}
        SyncType();
        if(themes==null){c=new Palette(Color.Black,Color.White,Color.White,false,false);LoadData();}
        int theme=Math.Max(0,Math.Min(themes.Length-1,Value("Theme",14)));
        bool day=Value("Mode")==1||Value("Mode")==0&&SystemDay;
        Color Tone(string name,int k){
            int v=Value(name,16777216);
            return v>=0&&v<16777216?ColorTranslator.FromWin32(v):ColorTranslator.FromHtml(themes[theme][k+(day?3:0)]);
        }
        var next=new Palette(Tone("Background",1),Tone("Foreground",2),Tone("Accent",3),day,theme==14&&Value("Background")==16777216&&Value("Foreground")==16777216&&Value("Accent")==16777216);
        next.Metrics=ui;
        TunePalette(next);
        desktopText.Tracking=Tuned?ui["tracking"]*baseScale:0;
        reload|=next.ink!=c.ink;
        c=next;BackColor=c.frame;
        string custom=pack==2?look?.Custom??ActivePack:null;
        if(reload||custom!=loadedCustom)SyncIcons(custom);
        int dark=day?0:1;DwmSetWindowAttribute(Handle,20,ref dark,4);
        search.BackColor=c.SearchSurface;
        search.ForeColor=c.LightPaper?ReadableInk(c.SearchSurface,c.ink):c.ink;
        searchHint=c.LightPaper?ReadableInk(c.SearchSurface,c.sub):c.sub;
        search.AccessibleName=T("Поиск команд, настроек и файлов");
        SetWindowZoom(Value("Scale",100),look!=null?"trial":"apply");
        c.Zoom=baseScale;
        LayoutSearch();Invalidate();
    }
    private void ClearIcons(bool all=false){
        glyphs.Clear();glyphPixels=null;
        foreach(var stream in packStreams)stream.Dispose();
        packStreams.Clear();
        foreach(var key in icons.Keys.Where(s=>all||s.size!=0).ToArray()){icons[key].Dispose();icons.Remove(key);}
    }
    private void ResetDrawing(){
        CancelNumberEdit();
        surface?.Dispose();surface=dimmedSurface=null;
        fieldWidth=0;textWidths.Clear();paragraphSizes.Clear();desktopText.Dispose();
        galleryLabels.Clear();nextLabels.Clear();
        foreach(var key in icons.Keys.Where(k=>k.size!=0).ToArray()){icons[key].Dispose();icons.Remove(key);}
        if(search!=null)search.Font=Control.DefaultFont;
        foreach(var f in fonts.Values)f.Dispose();fonts.Clear();
    }
    private void Unmount(){
        interfacePanel?.Close();
        ForgetEdits();
        DropRecordScreen();movieScan++;sessionDirs=Array.Empty<string>();
        hintTimer?.Dispose();hintTimer=null;hoverHelp="";noticeTimer?.Dispose();noticeTimer=null;notice="";
        popup?.Dispose();popup=null;
        if(search!=null){search.Dispose();search=null;}
        ForgetResults();hdrScreens=null;DropSpecimen();activeRange=null;gallery=new GalleryLayout();timelineY=-1;zoomDragging=drag=false;
        layout=null;visibleMain=visibleSettings=cyclePages=null;features=null;ClearIcons(true);themes=null;words.Clear();DropPictures();ResetDrawing();ResetType();spots.Clear();accessibleRoot?.Reset();loadedCustom=null;
        // Clear() retains both arrays after a large Ctrl+A selection, even
        // if it was subsequently reduced to a single item. Preserve all IDs.
        if(selectedFiles.Count<1024)selectedFiles.TrimExcess();
        if(spots.Capacity>512)spots.TrimExcess();
        if(look!=null){look.fontLease?.Dispose();look.fontLease=null;}
        focusId=hoverId=pressed=null;
    }
    private void LayoutSearch(){
        if(!ready||search==null||ClientSize.Width<=0||WindowState==FormWindowState.Minimized)return;
        logicalW=Unit(ClientSize.Width);logicalH=Unit(ClientSize.Height);
        wide=logicalW>=920;thin=logicalW<694;
        slim=!wide||Value("SidebarSlim")!=0;
        bar=(wide?54:50)+(Tuned?ui.Int("cap")-54:0);rim=wide?10:thin?7:8;rail=slim?RailSlim:RailFull;
        sheet=R(rail,bar,logicalW-rail-rim,logicalH-bar-rim);
        pad=wide?Math.Min(36,Math.Max(22,(sheet.Width-660)/6)):thin?16:19;
        if(Tuned&&ui.Int("pad")!=34)pad=Math.Max(12,Math.Min(ui.Int("pad"),(sheet.Width-448)/2));
        int sw=Math.Max(140,Math.Min(440,thin?220:(int)(logicalW*.34)));
        int searchHeight=Math.Min(bar-6,FieldHeight-2);
        searchRect=R((logicalW-sw)/2,(bar-searchHeight-1)/2,sw,searchHeight);
        c.ActionFace=Face(14,false,"action");
        search.Font=Face(14);
        var area=D(SearchTextArea);
        int sh=search.PreferredHeight;
        search.Bounds=new Rectangle(area.Left,area.Top+(area.Height-sh)/2,area.Width,sh);
        if(draft.Length>0)search.Visible=true;
        if(wide)drawer=false;
    }
    private void Box(Rectangle r,int radius,Color fill,Color? stroke=null){
        if(Painting(r))PaintBox(D(r),CurvePixels(r,radius),fill,stroke);
    }
    private void PaintBox(Rectangle rect,int radius,Color fill,Color? stroke){
        if(rect.Width<2||rect.Height<2)return;
        using(var path=Rounded(rect,radius)){
            if(fill.A!=0){
                using(var b=new SolidBrush(fill)){
                    int arc=Math.Min(radius,Math.Min((rect.Width-1)/2,(rect.Height-1)/2));
                    // Keep anti-aliasing on the rounded caps only. A solid
                    // centre can be drawn without rasterising a large path.
                    if(rect.Height>arc*2+32&&rect.Width>180&&arc>0&&fill.A==255){
                        int l=rect.Left,t=rect.Top,z=rect.Right-1,y=rect.Bottom-1,d=arc*2;
                        canvas.FillRectangle(b,l,t+arc,z-l+1,y-t-2*arc+1);
                        using(var caps=new GraphicsPath()){
                            caps.AddArc(l,t,d,d,180,90);caps.AddArc(z-d,t,d,d,270,90);caps.CloseFigure();
                            caps.StartFigure();caps.AddArc(z-d,y-d,d,d,0,90);caps.AddArc(l,y-d,d,d,90,90);caps.CloseFigure();
                            canvas.FillPath(b,caps);
                        }
                    }else canvas.FillPath(b,path);
                }
            }
            if(stroke.HasValue){
                bool focus=fill.A==0&&stroke.Value==c.accent;
                using(var p=focus?new Pen(c.accent,Math.Max(1,Px(1))):Stroke(stroke.Value,Tuned?baseScale:scale))
                    if(p!=null)canvas.DrawPath(p,path);
            }
        }
    }
    private void Fill(Rectangle r,Color color){if(!Painting(r))return;using(var b=new SolidBrush(color))canvas.FillRectangle(b,D(r));}
    private void Line(int x,int y,int x2,int y2,Color ink,float width=1){
        if(!Painting(R(Math.Min(x,x2)-2,Math.Min(y,y2)-2,Math.Abs(x-x2)+5,Math.Abs(y-y2)+5)))return;
        bool divider=Tuned&&width==1&&(x==x2||y==y2)&&ink==c.line;
        using(var pen=divider?Stroke(ink,baseScale,true):new Pen(ink,Math.Max(1f,(float)(width*scale))))
            if(pen!=null)canvas.DrawLine(pen,Px(x),Px(y),Px(x2),Px(y2));
    }
    private void Arrow(int x,int y,bool up=false){
        int offset=up?-2:2;
        float weight=Tuned?(float)ui["arrow"]:1;
        Line(x-3,y-offset,x,y+offset,c.sub,weight);Line(x,y+offset,x+3,y-offset,c.sub,weight);
    }
    // Round the two edges once. A 35-unit row often has a half-pixel axis.
    private float RowAxis(Rectangle row)=>(Px(row.Top)+Px(row.Bottom))*.5f;
    private void RowArrow(int x,float axis,bool up=false){
        float half=(float)(3*scale),tip=(float)((up?-2:2)*scale);
        float weight=Tuned?(float)ui["arrow"]:1;
        int mid=Px(x);
        using(var pen=new Pen(c.sub,Math.Max(1f,(float)(weight*scale)))){
            canvas.DrawLine(pen,mid-half,axis-tip,mid,axis+tip);
            canvas.DrawLine(pen,mid,axis+tip,mid+half,axis-tip);
        }
    }
    private void Chevron(int x,int y,Color color,bool left=false,int size=4){
        int a=left?-size:size;
        float weight=Tuned?(float)ui["arrow"]*1.25f:1.25f;
        Line(x-a/2,y-size,x+a/2,y,color,weight);
        Line(x+a/2,y,x-a/2,y+size,color,weight);
    }
    private int Measure(string text,int size,bool strong=false,string role=null){
        var k=(text,strong?-size:size,role);
        if(textWidths.TryGetValue(k,out int width))return width;
        width=(int)Math.Ceiling(desktopText.Width(canvas,text,Face(size,strong,role))/scale);
        if(textWidths.Count>=512)textWidths.Clear();
        textWidths[k]=width;
        return width;
    }
    private RowCase MainRowCase=>language>=1&&language<=4?RowCase.Latin:RowCase.Normal;
    private void Label(string text,Rectangle r,int size,Color ink,bool strong=false,int align=0,string role=null,int rowSize=0,RowCase rowCase=RowCase.Normal,bool optical=false){
        if(string.IsNullOrEmpty(text)||r.Width<=0||r.Height<=0||!Painting(r))return;
        if(rowSize>0&&rowCase==RowCase.Normal)rowCase=MainRowCase;
        var font=Face(size,strong,role);
#if PREVIEW_TEST
        ReviewText(text,r.Width,size,strong,role);
        if(!standardText)
#endif
        if(desktopText.Print(canvas,text,font,D(r),ink,align,optical||role=="action",rowSize>0?Face(rowSize,false,role):null,language==5,rowCase))return;
        TextRenderer.DrawText(canvas,text,font,D(r),ink,StyleText|(align==1?TextFormatFlags.HorizontalCenter:align==2?TextFormatFlags.Right:TextFormatFlags.Left));
    }
    private void BackLink(Rectangle hit,string title,Action action,int headingY,string heading){
        Register("back",hit,T(title),action);
        if(!Painting(hit))return;
        float axis=desktopText.TitleAxis(canvas,Face(wide?27:24,true),D(R(hit.X,headingY-3,hit.Width,36)),T(heading));
        BackGlyph(hit,hoverId=="back"?c.accent:c.ink,18,axis);
    }
    private void BackGlyph(Rectangle hit,Color color,int size,float? axis=null){
        if(!Painting(hit))return;
        DrawBackGlyph(D(hit),color,size*scale,axis);
    }
    private void DrawBackGlyph(Rectangle r,Color color,double size,float? axis=null){
        float cx=r.X+r.Width*.5f,cy=axis??(r.Y+r.Height*.5f);
        float weight=(float)(scale*(Tuned?ui["arrow"]:1)*1.25);
        float a=(float)Math.Min(size*.42,(r.Width-weight)/2),b=a*.85f;
        using(var pen=new Pen(color,Math.Max(1,weight))){
            pen.StartCap=pen.EndCap=LineCap.Round;pen.LineJoin=LineJoin.Round;
            canvas.DrawLine(pen,cx-a,cy,cx+a,cy);
            canvas.DrawLines(pen,new[]{new PointF(cx-a+b,cy-b),new PointF(cx-a,cy),new PointF(cx-a+b,cy+b)});
        }
    }
    private void IconAt(string key,int x,int y,int n=16,bool disabled=false,float? axis=null){
        if(key==null)return;
        // The slot stays on its layout axis. All icon types and the disabled
        // overlay share one device-pixel rectangle, including at fractional DPI.
        bool tuned=Tuned&&n==16;
        int pixels=tuned?ui.IconPixels(baseScale):Px(n);
        var bounds=tuned?R((int)Math.Round((x+n*.5)*scale-pixels*.5),
            (int)Math.Round((y+n*.5)*scale-pixels*.5),pixels,pixels):R(Px(x),Px(y),pixels,pixels);
        if(axis.HasValue)bounds.Y=(int)Math.Round(axis.Value-pixels*.5);
        if(!D(paintBounds).IntersectsWith(bounds))return;
        if(key=="back")DrawBackGlyph(bounds,c.ink,pixels,axis);
        else if(key=="time"||key=="qr")DrawInlineIcon(key,bounds,axis);
        else if(pack==0&&pixels==16&&icons.TryGetValue((key,0),out var original)&&original.Width==16)
            canvas.DrawImageUnscaled(original,bounds.Location);
        else{
            var scaled=(key,pixels);
            if(!icons.TryGetValue(scaled,out var tile)){
                tile=Glyph(key,pixels);
                if(tile==null)return;
                icons.Add(scaled,tile);
            }
            canvas.DrawImageUnscaled(tile,bounds.Location);
        }
        if(disabled)using(var veil=new SolidBrush(Color.FromArgb(160,c.card)))canvas.FillRectangle(veil,bounds);
    }
    private void DrawInlineIcon(string key,Rectangle bounds,float? axis=null){
        int P(int v)=>(int)Math.Round(v*bounds.Width/16d);
        if(key=="time"){
            float unit=bounds.Width/16f,cx=bounds.X+8*unit,cy=axis??(bounds.Y+8*unit);
            using(var edge=new SolidBrush(RGB(0x5499c6)))canvas.FillEllipse(edge,cx-7*unit,cy-7*unit,14*unit,14*unit);
            canvas.FillEllipse(Brushes.WhiteSmoke,cx-5*unit,cy-5*unit,10*unit,10*unit);
            using(var pen=new Pen(RGB(0x203451),Math.Max(1,unit))){
                canvas.DrawLine(pen,cx,cy-4*unit,cx,cy);
                canvas.DrawLine(pen,cx,cy,cx+3*unit,cy+2*unit);
            }
            return;
        }
        using(var ink=new SolidBrush(c.light?c.ink:RGB(0xcce3f8)))
        using(var paper=new SolidBrush(c.button)){
            // Round each finder as a unit. Rounding six separate edges can
            // erase one side of a small square at fractional DPI.
            int rim=Math.Max(1,P(1)),side=Math.Min((bounds.Width-rim)/2,Math.Max(5,P(6)));
            int start=(bounds.Width-2*side-rim)/2,next=start+side+rim;
            void Finder(int x,int y){
                var outer=R(bounds.X+x,bounds.Y+y,side,side);
                canvas.FillRectangle(ink,outer);
                canvas.FillRectangle(paper,Inside(outer,rim));
                if(side>4*rim)canvas.FillRectangle(ink,Inside(outer,2*rim));
            }
            Finder(start,start);Finder(next,start);Finder(start,next);
            int x=bounds.X+next,y=bounds.Y+next,d=Math.Max(1,P(2));
            canvas.FillRectangle(ink,x,y,d,side/2);
            canvas.FillRectangle(ink,x+side-d,y,d,side-rim);
            canvas.FillRectangle(ink,x,y+side-d,side-d,d);
        }
    }
    private void DrawSpotFocus(Spot f){
        var pixels=f.segmentPixels.IsEmpty?D(f.r):f.segmentPixels;
        int radius=f.curvePixels??ui.ControlRadius(scale);
        if(!f.accentFill){OutlineInside(pixels,radius,2,c.accent);return;}
        var fill=hoverId==f.id?c.HoverFill(c.accent,c.ink,pressed==f.id?.14:.07):c.accent;
        DrawButtonFocus(canvas,pixels,radius,scale,fill,c.onAccent);
    }
#if !PREVIEW_TEST
    [System.Diagnostics.Conditional("PREVIEW_TEST")] private void PaintStage(string stage){}
#endif
    protected override void OnPaintBackground(PaintEventArgs e){}
    protected override void OnPaint(PaintEventArgs e){
        if(!ready||ClientSize.Width<1||ClientSize.Height<1||WindowState==FormWindowState.Minimized)return;
        if(logicalW!=Unit(ClientSize.Width)||logicalH!=Unit(ClientSize.Height))LayoutSearch();
        PaintStage(null);
        var dirty=Rectangle.Intersect(ClientRectangle,e.ClipRectangle);
        bool modal=modalDepth>0;
        if(surface==null||surface.Size!=ClientSize||surface.modal!=modal){
            surface?.Dispose();surface=dimmedSurface=null;
            surface=new BufferDC(e.Graphics,ClientSize,modal);dirty=ClientRectangle;
        }
        if(dirty.IsEmpty||dirty.Width<1||dirty.Height<1)return;
        if(modalDepth>0&&dimmedSurface==surface){
            surface.Draw(e.Graphics,dirty);return;
        }
        if(modalDepth>0||dimmedSurface!=null)dirty=ClientRectangle;
        dimmedSurface=null;
        paintBounds=Rectangle.FromLTRB(Unit(dirty.Left)-3,Unit(dirty.Top)-3,Unit(dirty.Right)+3,Unit(dirty.Bottom)+3);
        PaintStage("surface");
        using(canvas=surface.Begin()){
            if(dirty==ClientRectangle)canvas.Clear(c.frame);
            else{
                canvas.SetClip(dirty);
                using(var b=new SolidBrush(c.frame))canvas.FillRectangle(b,dirty);
            }
            canvas.SmoothingMode=SmoothingMode.AntiAlias;
            canvas.InterpolationMode=InterpolationMode.Bilinear;canvas.PixelOffsetMode=PixelOffsetMode.HighQuality;
            spots.Clear();BeginPictures();
            Box(sheet,15,c.paper,c.line);
            PaintStage("base");Header();if(!drawer)Sidebar(rail);PaintStage("nav");
            var save=canvas.Save();content=Inside(sheet,2);
            canvas.SetClip(D(content),CombineMode.Intersect);body=true;
            int gutter=page=="gallery"&&(GalleryScope||draft.Length==0)?(thin?12:wide?0:9):
                (maxScroll>0||page=="video"||page=="look")&&!wide?9:0;
            int end=Page(sheet.Left+pad,sheet.Top-scroll,sheet.Width-pad*2-gutter);
            body=false;canvas.Restore(save);EndPictures();PaintStage("page");
            int limit=Math.Max(0,end+scroll-sheet.Bottom);
            if(limit!=maxScroll){
                // Gallery reserves its gutter even without a timeline. A full
                // paint draws the new thumb below, using the updated limit.
                bool fullGallery=GalleryScope&&e.ClipRectangle.Contains(ClientRectangle);
                bool repaint=scroll>limit||(!fullGallery&&(limit==0)!=(maxScroll==0));
                maxScroll=limit;scroll=Math.Min(scroll,limit);
                if(repaint)Invalidate();
            }
            DrawScroll();
            if(drawer){
                Fill(R(RailFull,bar,logicalW-RailFull,logicalH-bar),Color.FromArgb(105,0,0,0));
                spots.RemoveAll(s=>s.body||s.r.Y>=bar);
                Sidebar(RailFull);
            }
            DrawStatus();
            if(modalDepth==0&&keyFocus&&focusId!=null&&focusId!="search"){
                var f=spots.Find(s=>s.id==focusId);
                if(f!=null&&f.media==null&&(!f.body||content.Contains(f.r))&&(!f.section||sectionArea.Contains(f.r)))
                    DrawSpotFocus(f);
            }
        }
        canvas=null;
        if(modalDepth>0){
            surface.Backdrop(this);
            dimmedSurface=surface;
        }
        if(numberInput!=null&&!NumberIsCurrent())CancelNumberEdit();
        accessibleRoot?.Rebind();
        PaintStage("finish");surface.Draw(e.Graphics,dirty);PaintStage("copy");
    }
    private Rectangle HeaderBrand(){
        int title=WindowTitle;
        if(title==3)return Rectangle.Empty;
        int width=thin||title==2?20:wide&&title==0?138:90;
        return R(RailSlim,0,width,bar);
    }
    private void Header(){
        var toggle=R(RailInset,(bar-36)/2,RailSlim-2*RailInset,36);
        Button("collapse",toggle,T("Боковая панель"),()=>{
            ToggleRail();
        });
        IconAt("toggle-sidebar",RailIcon,bar/2-8);
        var brand=HeaderBrand();
        if(!brand.IsEmpty)IconAt("logo",brand.Left,(bar-20)/2,20);
        if(brand.Width>=90)Label("ShareY",R(brand.Left+28,0,62,bar),16,c.ink,true);
        if(brand.Width==138){
            var tag=R(brand.Right-50,(bar-18)/2,50,18);
            Box(tag,5,c.active);Label(Program.DisplayVersion,tag,11,c.accentText,true,1);
        }
        var s=searchRect;
        string searchName=T(GalleryScope?"Поиск в галерее":"Поиск команд, настроек и файлов");
        if(search.AccessibleName!=searchName)search.AccessibleName=searchName;
        Button("search",s,searchName,StartSearch,c.SearchSurface,c.SearchEdge(search.Focused,hoverId=="search"),tintHover:!c.LightPaper);
        if(c.LightPaper&&search.Focused&&Painting(s)){
            var spot=spots[spots.Count-1];
            using(var outline=Rounded(D(s),spot.curvePixels.Value))
            using(var pen=new Pen(c.accentText,Math.Max(1,Px(1))))canvas.DrawPath(pen,outline);
        }
        int sy=s.Y+(s.Height-33)/2;
        using(var pen=new Pen(searchHint,(float)(1.3*scale)))canvas.DrawEllipse(pen,D(R(s.X+12,sy+10,11,11)));
        Line(s.X+22,sy+20,s.X+26,sy+24,searchHint,1.3f);
        if(!search.Visible&&Painting(s)){
            string hint=T(GalleryScope?"Поиск в галерее":wide?"Поиск команд, настроек и файлов":thin?"Поиск команд":"Поиск команд и файлов");
#if PREVIEW_TEST
            ReviewText(hint,SearchTextArea.Width,14,false);
#endif
            // The borderless Win32 edit draws from its top-left. Match its
            // origin and GDI font, even on an odd-height, fractional-DPI bar.
            TextRenderer.DrawText(canvas,hint,search.Font,search.Bounds,searchHint,StyleText&~TextFormatFlags.VerticalCenter);
        }
        if(wide){
            var keycap=c.LightPaper?c.field:c.paper;
            var ctrl=R(s.Right-61,s.Top+(s.Height-21)/2,31,21);Box(ctrl,5,keycap,c.line);Label("Ctrl",ctrl,11,c.ink,false,1);
            var k=R(s.Right-26,ctrl.Y,19,21);Box(k,5,keycap,c.line);Label(GalleryScope?"F":"K",k,11,c.ink,false,1);
        }
        int step=wide?44:thin?34:36;
        for(int j=0;j<3;j++){
            int i=j;var r=R(logicalW-(3-i)*step,0,step,bar-1);
            string label=i==0?"Свернуть":i==1?(WindowState==FormWindowState.Maximized?"Восстановить":"Развернуть"):"Закрыть";
            string action=i==0?"min":i==1?"max":"close";
            Button(action,r,T(label),()=>Frame(action,0));
            if(i==2&&hoverId==action)Fill(r,RGB(0xc42b1c));
            IconAt(i==0?"minimize":i==1?(WindowState==FormWindowState.Maximized?"restore":"maximize"):"close",r.X+(step-14)/2,(bar-14)/2,14);
        }
    }
    private void Sidebar(int width){
        bool compact=slim&&!drawer;
        int inset=RailInset,h=NavHeight,step=SectionStep,top=bar+rim;
        if(drawer){Fill(R(0,bar,width,logicalH-bar),c.frame);Line(width-1,bar,width-1,logicalH,c.line);}
        void Nav(string id,int y,string icon,string label,Action action,string value=""){
            var rect=R(inset,y,width-2*inset,h);
            bool on=(draft.Length==0||GalleryScope)&&(SectionId==id||compact&&id=="settings"&&SettingsSection);
            Button("nav-"+id,rect,T(label),()=>{drawer=false;action();},on?c.nav:(Color?)null);
            if(on)Box(R(rect.Left,y+(h-16)/2,3,16),1,c.accentText);
            IconAt(icon,RailIcon,y+(h-16)/2);
            if(!compact){
                int reserved=id=="settings"?30:8;
                if(value!=""){
                    int annotation=Math.Max(28,Measure(value,13)+20);
                    if(Measure(T(label),13,on,"side")+annotation<=rect.Right-RailText)reserved=annotation;
                    else value="";
                }
                int available=rect.Right-RailText-reserved;
                Label(T(label),R(RailText,y,available,h),Measure(T(label),14,on,"side")>available?13:14,on?c.navInk:c.ink,on,role:"side");
                if(id=="settings")Arrow(rect.Right-19,y+h/2,SettingsSection);
                else Label(value,R(rect.X+10,y,rect.Width-23,h),13,on?c.navSub:c.sub,false,2);
            }
        }
        int bottom=logicalH-rim-h,footer=bottom-step;
        int sectionTop=top+visibleMain.Length*step+GroupGap;
        LayoutSections(top,sectionTop,footer-2*DividerGap,width,compact);
        var clip=scrollMain?canvas.Save():null;
        if(scrollMain)canvas.SetClip(D(sectionArea),CombineMode.Intersect);
        int index=0;
        foreach(var item in visibleMain){
            int pos=top+index++*step-(scrollMain?sectionScroll:0);
            switch(item){
                case "label":Nav("label",pos,"capture","Захват",()=>Navigate("label"));break;
                case "record":Nav("record",pos,"record","Запись экрана",()=>Navigate("record"));break;
                case "gallery":Nav("gallery",pos,"recent","Галерея",()=>Navigate("gallery"),briefList||files.Count==0?"":GalleryCount(files.Count));break;
                case "picker":Nav("picker",pos,"eyedropper","Пипетка",features.All["picker"].Invoke,Value("Keys")==1?KeyLabel("KeyPicker"):"");break;
                default:
                    var feature=features.All[item];
                    Nav(item,pos,feature.Icon,feature.Caption,feature.Invoke);
                    break;
            }
            if(scrollMain)spots[spots.Count-1].section=true;
        }
        if(clip!=null)canvas.Restore(clip);
        DrawSections(sectionTop,width,inset);
        Line(inset,footer-DividerGap,width-inset,footer-DividerGap,Blend(c.frame,c.ink,.09));
        Nav("folder",footer,"open-folder","Папка снимков",()=>Run(104));
        Nav("settings",bottom,"settings","Настройки",()=>Navigate("settings"));
    }
 }
}
