using System;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;
using System.Runtime.InteropServices;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private enum RowCase { Normal, Mixed, Capitals, Latin, Acronyms }
    // Draw directly on the back buffer. Keep the small set of font handles
    // for the current face/scale only. No HDC is retained between calls.
    private sealed class DesktopText : IDisposable {
        [DllImport("gdi32.dll")] private static extern IntPtr SelectObject(IntPtr dc,IntPtr obj);
        [DllImport("gdi32.dll")] private static extern bool DeleteObject(IntPtr obj);
        [DllImport("gdi32.dll")] private static extern int SaveDC(IntPtr dc);
        [DllImport("gdi32.dll")] private static extern bool RestoreDC(IntPtr dc,int slot);
        [DllImport("gdi32.dll")] private static extern int SetBkMode(IntPtr dc,int mode);
        [DllImport("gdi32.dll",ExactSpelling=true,CharSet=CharSet.Unicode)]
        private static extern bool GetTextExtentExPointW(IntPtr dc,string text,int count,int max,IntPtr fit,[Out] int[] cumulative,out Size size);
        [DllImport("gdi32.dll",ExactSpelling=true,CharSet=CharSet.Unicode)]
        private static extern bool ExtTextOutW(IntPtr dc,int x,int y,uint flags,ref Rectangle rect,string text,uint count,[In] int[] advances);
        internal double Tracking;
#if PREVIEW_TEST
        internal int LastBaseline {get;private set;}
#endif
        private int[] advances=Array.Empty<int>();
        // Distribute fractional spacing across a line. Leave complex runs
        // to the normal shaping and ellipsis path, without splitting clusters.
        private int Spaced(IntPtr dc,string text){
            if(Tracking==0||text.Length<2||text.Length>512)return 0;
            foreach(char ch in text)if(ch<32||ch>=0x0300&&ch<0x0400||ch>=0x0590&&ch<0x2000||
                ch==0x200d||char.IsSurrogate(ch)||ch>=0xfe00&&ch<=0xfe0f)return 0;
            if(advances.Length<text.Length)advances=new int[Math.Max(64,text.Length)];
            if(!GetTextExtentExPointW(dc,text,text.Length,0,IntPtr.Zero,advances,out var size))return 0;
            int previous=0;
            for(int i=0;i<text.Length;i++){
                int end=advances[i]+(int)Math.Round(Math.Min(i+1,text.Length-1)*Tracking);
                advances[i]=Math.Max(0,end-previous);previous=end;
            }
            return previous;
        }
        [DllImport("gdi32.dll")] private static extern int SetTextColor(IntPtr dc,int color);
        [DllImport("gdi32.dll")] private static extern bool GetTextMetricsW(IntPtr dc,[Out] int[] metrics);
        [StructLayout(LayoutKind.Sequential)]
        private struct Glyph {
            internal uint width,height;
            internal Point origin;
            internal short incX,incY;
        }
        [DllImport("gdi32.dll",ExactSpelling=true)] private static extern uint GetGlyphOutlineW(IntPtr dc,uint code,uint flags,
            out Glyph glyph,uint length,IntPtr buffer,[In] int[] transform);
        private static readonly int[] identity={65536,0,0,65536};
        private readonly Dictionary<IntPtr,(int line,int ascent,double body,double caps)> centres=new Dictionary<IntPtr,(int,int,double,double)>();
        [DllImport("gdi32.dll")] private static extern int IntersectClipRect(IntPtr dc,int x,int y,int right,int bottom);
        [DllImport("user32.dll",CharSet=CharSet.Unicode)] private static extern int DrawTextW(IntPtr dc,string s,int length,ref Rectangle bounds,int options);
        [DllImport("gdi32.dll",CharSet=CharSet.Unicode)]
        private static extern IntPtr CreateFontW(int height,int width,int escape,int orientation,int weight,
            uint italic,uint underline,uint strike,uint charset,uint precision,uint clip,uint quality,uint pitch,string family);
        private readonly Dictionary<Font,IntPtr> handles=new Dictionary<Font,IntPtr>();
        internal static IntPtr MakeHandle(Font font){
            // The Windows family of the bundled static SemiBold is separate
            // and its GDI+ style is Regular. ToHfont requests 400, which can
            // select a different variable Inter with taller, tighter metrics.
            if(font.Unit==GraphicsUnit.Pixel&&(font.Name=="Inter SemiBold"||font.Name=="IBM Plex Sans SmBld")){
                var h=CreateFontW(-(int)Math.Round(font.Size),0,0,0,600,0,0,0,1,0,0,5,0,font.Name);
                if(h!=IntPtr.Zero)return h;
            }
            return font.ToHfont();
        }
        private IntPtr HandleFor(Font font){
            if(!handles.TryGetValue(font,out var handle)){
                handle=MakeHandle(font);
                if(handle!=IntPtr.Zero)handles.Add(font,handle);
            }
            return handle;
        }
        private const int Single=0x20,Center=0x4,NoPrefix=0x800,Ellipsis=0x8000,Calculate=0x400;
        // DT_VCENTER centres the font's line box, including space reserved
        // for accents and descenders. Cache visible heights in device pixels
        // for the actual selected GDI font, independently at each scale.
        private (int line,int ascent,double body,double caps) Centres(IntPtr dc,IntPtr font){
            if(centres.TryGetValue(font,out var metrics))return metrics;
            var tm=new int[16];
            double Mid(char ch){
                if(GetGlyphOutlineW(dc,ch,0,out var glyph,0,IntPtr.Zero,identity)==uint.MaxValue||
                   glyph.height==0||glyph.height>tm[0])return 0;
                return glyph.origin.Y-glyph.height*.5;
            }
            if(GetTextMetricsW(dc,tm)){
                double lower=Mid('x'),cap=Mid('H');
                if(lower>0&&cap>=lower&&tm[1]>cap)metrics=(tm[0],tm[1],tm[1]-(lower*.8+cap*.2),tm[1]-cap);
            }
            return centres[font]=metrics;
        }
        private readonly Dictionary<(IntPtr,string),double> inkCentres=new Dictionary<(IntPtr,string),double>();
        // A Latin face may be replaced by a different Windows font for Han
        // characters. Measure that fallback once per actual GDI font and DPI.
        private double InkCentre(IntPtr font,string text,int line,double latin,bool button=false){
            bool ideographs=false,accented=false;
            foreach(char ch in text){
                if(ch>=0x3400&&ch<=0x9fff){ideographs=true;break;}
                if(ch>=0xc0&&ch<=0x17f&&char.IsLetter(ch))accented=true;
            }
            // Use the actual ink for short UI labels whose accents or Han
            // fallback face put their centre above the regular body line.
            bool exact=button||((accented||ideographs)&&text.Length<=32&&text.IndexOf('.')<0);
            if(!exact&&!ideographs)return latin;
            if(text.Length>48&&!ideographs)return latin;
            string sample=ideographs&&(!exact||text.Length>48)?"显示设置":text;
            if(inkCentres.TryGetValue((font,sample),out double result))return result;
            if(sample.Length==0)return latin;
            int width=Math.Min(1600,line*(sample.Length+1)),height=line*2;
            if(line<=0||line>256)return latin;
            using(var sampleImage=new Bitmap(width,height,System.Drawing.Imaging.PixelFormat.Format32bppRgb)){
                using(var g=Graphics.FromImage(sampleImage)){
                    g.Clear(Color.Black);
                    var dc=g.GetHdc();
                    try{
                        var old=SelectObject(dc,font);
                        if(old==IntPtr.Zero)return latin;
                        try{
                            SetBkMode(dc,1);SetTextColor(dc,0xffffff);
                            var target=new Rectangle(0,0,width,height);
                            if(DrawTextW(dc,sample,sample.Length,ref target,Single|NoPrefix)==0)return latin;
                        }finally{SelectObject(dc,old);}
                    }finally{g.ReleaseHdc(dc);}
                }
                var bits=sampleImage.LockBits(new Rectangle(0,0,width,height),System.Drawing.Imaging.ImageLockMode.ReadOnly,sampleImage.PixelFormat);
                double total=0,sum=0;
                try{
                    var row=new byte[width*4];
                    for(int y=0;y<height;y++){
                        Marshal.Copy(IntPtr.Add(bits.Scan0,bits.Stride*y),row,0,row.Length);
                        int ink=0;
                        for(int x=0;x<row.Length;x+=4)ink+=row[x]+row[x+1]+row[x+2];
                        sum+=(y+.5)*ink;total+=ink;
                    }
                }finally{sampleImage.UnlockBits(bits);}
                result=total>0?sum/total:latin;
            }
            if(inkCentres.Count>=160)inkCentres.Clear();
            return inkCentres[(font,sample)]=result;
        }
        private static bool Capitals(string text){
            foreach(char ch in text){
                if(char.IsLower(ch))return false;
            }
            return true;
        }
        internal float TitleAxis(Graphics g,Font font,Rectangle rect,string text){
            var h=HandleFor(font);
            float fallback=rect.Y+rect.Height*.5f;
            if(h==IntPtr.Zero)return fallback;
            var dc=g.GetHdc();
            try{
                var old=SelectObject(dc,h);
                if(old==IntPtr.Zero)return fallback;
                try{
                    var m=Centres(dc,h);
                    if(m.line<=0||m.line>rect.Height)return fallback;
                    double centre=InkCentre(h,text,m.line,Capitals(text)?m.caps:m.body);
                    double glyph=InkCentre(h,text,m.line,m.caps*.8+m.body*.2);
                    double top=Math.Round(rect.Height*.5-centre,MidpointRounding.AwayFromZero);
                    return (float)(rect.Y+Math.Max(0,Math.Min(rect.Height-m.line,top))+glyph);
                }finally{SelectObject(dc,old);}
            }finally{g.ReleaseHdc(dc);}
        }
        internal int Width(Graphics g,string text,Font font){
            if(string.IsNullOrEmpty(text))return 0;
            var h=HandleFor(font);
            if(g!=null&&h!=IntPtr.Zero){
                var dc=g.GetHdc();
                try{
                    var old=SelectObject(dc,h);
                    if(old!=IntPtr.Zero)try{
                        int spaced=Spaced(dc,text);if(spaced>0)return spaced;
                        var bounds=Rectangle.Empty;
                        if(DrawTextW(dc,text,text.Length,ref bounds,Single|NoPrefix|Calculate)!=0)return bounds.Width;
                    }finally{SelectObject(dc,old);}
                }finally{g.ReleaseHdc(dc);}
            }
            return TextRenderer.MeasureText(text,font,new Size(5000,200),StyleText).Width;
        }
        private (int line,int ascent,double body,double caps) MeasureFont(Graphics g,IntPtr h){
            if(h==IntPtr.Zero)return default;
            if(centres.TryGetValue(h,out var metrics))return metrics;
            var dc=g.GetHdc();
            try{
                var old=SelectObject(dc,h);
                if(old==IntPtr.Zero)return default;
                try{return Centres(dc,h);}
                finally{SelectObject(dc,old);}
            }finally{g.ReleaseHdc(dc);}
        }
        internal int Ascent(Graphics g,Font font)=>MeasureFont(g,HandleFor(font)).ascent;
        // One baseline per row, independent of accents, descenders, selection
        // weight and any smaller font used to fit a long translation.
        internal int Baseline(Graphics g,Font font,int height,bool han=false,RowCase rowCase=RowCase.Normal){
            var h=HandleFor(font);
            var m=MeasureFont(g,h);
            if(m.line<=0||m.line>height)return -1;
            // Codec tabs mix a word with acronyms. A row of only MP4/GIF
            // uses the cap height even when the surrounding page is Chinese.
            double middle=rowCase==RowCase.Capitals?m.caps:han?InkCentre(h,"显示设置",m.line,m.caps):
                rowCase==RowCase.Mixed?(m.body+m.caps)*.5:m.body;
            // Limit jumps caused by whole-pixel hinting of x and H in Latin
            // labels. Blend towards 0.30 em, with a 0.4 px correction limit.
            if((rowCase==RowCase.Latin||rowCase==RowCase.Acronyms)&&!han&&font.Unit==GraphicsUnit.Pixel)
                middle+=.4*Math.Max(-1,Math.Min(1,m.ascent-.30*font.Size-middle));
            // The codec row has one translated word and two acronyms.
            if(rowCase==RowCase.Acronyms)middle=(middle+2*m.caps)/3;
            int top=(int)Math.Round(height*.5-middle,MidpointRounding.AwayFromZero);
            return m.ascent+Math.Max(0,Math.Min(height-m.line,top));
        }
        // Measure a fixed member of a row during layout. The font metrics
        // and the raster's centre use the same caches as Print.
        internal double RowOffset(Graphics g,Font font,string text,int height,RowCase rowCase=RowCase.Normal,bool han=false,Font rowFont=null){
            if(string.IsNullOrEmpty(text))return 0;
            var h=HandleFor(font);
            var m=MeasureFont(g,h);
            int baseline=Baseline(g,rowFont??font,height,han,rowCase);
            if(baseline<0||m.line<=0||m.line>height)return 0;
            int top=Math.Max(0,Math.Min(height-m.line,baseline-m.ascent));
            return top+InkCentre(h,text,m.line,m.body,true)-height*.5;
        }
        internal bool Print(Graphics canvas,string text,Font font,Rectangle rect,Color ink,int alignment,bool button=false,Font rowFont=null,bool han=false,RowCase rowCase=RowCase.Normal,int rowShift=0){
#if PREVIEW_TEST
            LastBaseline=-1;
#endif
            var handle=HandleFor(font);
            if(handle==IntPtr.Zero)return false;
            // All labels are inset from rounded corners. Preserve the current
            // dirty rectangle, scrolling viewport and any narrower panel clip.
            var clip=Rectangle.Truncate(canvas.VisibleClipBounds);
            if(!clip.IntersectsWith(rect))return true;
            int baseline=rowFont==null?-1:Baseline(canvas,rowFont,rect.Height,han,rowCase);
            if(baseline>=0)baseline+=rowShift;
            var dc=canvas.GetHdc();
            try{
                int slot=SaveDC(dc);
                if(slot==0)return false;
                try{
                    if(SelectObject(dc,handle)==IntPtr.Zero||IntersectClipRect(dc,clip.X,clip.Y,clip.Right,clip.Bottom)==0)return false;
                    SetBkMode(dc,1);
                    SetTextColor(dc,ColorTranslator.ToWin32(ink));
                    var bounds=new Rectangle(rect.Left,rect.Top,rect.Right,rect.Bottom);
                    var m=Centres(dc,handle);
                    int flags=Single|NoPrefix|Ellipsis|alignment;
                    if(m.line>0&&rect.Height>=m.line){
                        int offset=baseline-m.ascent;
                        if(baseline<0){
                            double middle=InkCentre(handle,text,m.line,Capitals(text)?m.caps:m.body,button);
                            offset=(int)Math.Round(rect.Height*.5-middle,MidpointRounding.AwayFromZero);
                        }
                        bounds.Y+=Math.Max(0,Math.Min(rect.Height-m.line,offset));
#if PREVIEW_TEST
                        LastBaseline=bounds.Y+m.ascent;
#endif
                    }else flags|=Center;
                    if(Tracking!=0){
                        int width=Spaced(dc,text);
                        if(width>0&&width<=rect.Width){
                            int x=bounds.Left+(alignment==1?(rect.Width-width)/2:alignment==2?rect.Width-width:0);
                            int y=(flags&Center)==0?bounds.Y:rect.Top+(rect.Height-m.line)/2;
                            var area=new Rectangle(rect.Left,rect.Top,rect.Right,rect.Bottom);
                            if(ExtTextOutW(dc,x,y,4,ref area,text,(uint)text.Length,advances))return true;
                        }
                    }
                    return DrawTextW(dc,text,text.Length,ref bounds,flags)!=0;
                }finally{RestoreDC(dc,slot);}
            }finally{canvas.ReleaseHdc(dc);}
        }
        internal void ResetFonts(){
            foreach(var h in handles.Values)DeleteObject(h);
            handles.Clear();centres.Clear();inkCentres.Clear();
        }
        public void Dispose()=>ResetFonts();
    }
    // Keep native label semantics for assistive technology. Single-line
    // dialog captions use exactly the same GDI cut as their page title.
    private sealed class DesktopLabel : Label {
        private readonly DesktopText renderer=new DesktopText();
        internal double Tracking {set{renderer.Tracking=value;Invalidate();}}
        internal DesktopLabel(){
            UseMnemonic=false;
            TextAlign=ContentAlignment.MiddleLeft;
            SetStyle(ControlStyles.UserPaint|ControlStyles.OptimizedDoubleBuffer,true);
        }
        protected override void OnFontChanged(EventArgs e){
            renderer?.ResetFonts();
            base.OnFontChanged(e);
        }
        protected override void OnPaint(PaintEventArgs e){
            if(string.IsNullOrEmpty(Text))return;
            int alignment=TextAlign==ContentAlignment.MiddleRight?2:TextAlign==ContentAlignment.MiddleCenter?1:0;
            if(!renderer.Print(e.Graphics,Text,Font,ClientRectangle,ForeColor,alignment))base.OnPaint(e);
        }
        protected override void Dispose(bool disposing){
            if(disposing)renderer.Dispose();
            base.Dispose(disposing);
        }
    }
    private readonly DesktopText desktopText=new DesktopText();
#if PREVIEW_TEST
    private bool standardText;
#endif
 }
}
