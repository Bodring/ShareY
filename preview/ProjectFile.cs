using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;

namespace ShareYPreview {
 // Use the same binary property list writer and GDI+ picture codec as the
 // native editor. No JSON or browser state is added to a .sharey document.
 internal static class ProjectFile {
    internal sealed class Layer {
        public int tool{get;set;} public bool locked{get;set;} public double angle{get;set;}
        public double x{get;set;} public double y{get;set;} public double u{get;set;} public double v{get;set;}
        public double size{get;set;} public double width{get;set;} public double strength{get;set;}
        public string ink{get;set;} public string text{get;set;} public double opacity{get;set;}
        public int num{get;set;} public bool cover{get;set;} public double[] source{get;set;}
        public double[][] points{get;set;} public string picture{get;set;}
    }
    [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)]
    private struct Style {
        public int stroke,fill,alpha,fillAlpha,width,size,amount,radius,dash,bold;
        [MarshalAs(UnmanagedType.ByValTStr,SizeConst=32)]public string font;
        [MarshalAs(UnmanagedType.ByValTStr,SizeConst=16)]public string symbol;
        public int outline,outlineAlpha,pointer;
    }
    [StructLayout(LayoutKind.Sequential)]
    private struct Mark {
        public int tool;
        public Style style;
        public Point a,b,src;
        public int number;
        public IntPtr points;
        public int count;
        public IntPtr text,image;
        public double angle;
        public int locked,origin;
    }
    [StructLayout(LayoutKind.Sequential)]
    private struct Frame {
        public int width,height,count;
        public IntPtr pixels,marks,owner;
    }
    private const string Project=@"engine\MarkProject.dll",Paint=@"engine\MarkPaint.dll";
    [DllImport(Paint,ExactSpelling=true)]private static extern bool markPaintStart();
    [DllImport(Paint,ExactSpelling=true)]private static extern void markFreeImage(IntPtr image);
    [DllImport(Paint,ExactSpelling=true)]private static extern IntPtr markPngStream([MarshalAs(UnmanagedType.Interface)]System.Runtime.InteropServices.ComTypes.IStream stream,out int width,out int height);
    [DllImport("shlwapi.dll")]private static extern System.Runtime.InteropServices.ComTypes.IStream SHCreateMemStream(byte[] data,uint length);
    [DllImport(Project,CharSet=CharSet.Unicode,ExactSpelling=true)]private static extern bool projectWrite(string file,ref Frame frame);
    [DllImport(Project,CharSet=CharSet.Unicode,ExactSpelling=true)]private static extern bool projectRead(string file,out Frame frame);
    [DllImport(Project,ExactSpelling=true)]private static extern void projectClose(ref Frame frame);
    private static readonly object writer=new object();
    private static int Clamp(double n,int min,int max)=>(int)Math.Min(max,Math.Max(min,Math.Round(n)));
    private static Point ToPoint(double x,double y){
        if(double.IsNaN(x)||double.IsNaN(y)||Math.Abs(x)>65536||Math.Abs(y)>65536)throw new InvalidDataException();
        return new Point((int)Math.Round(x),(int)Math.Round(y));
    }
    private static int Ink(string s){
        if(s?.Length!=7||s[0]!='#')throw new InvalidDataException();
        int rgb=int.Parse(s.Substring(1),NumberStyles.HexNumber,CultureInfo.InvariantCulture);
        return (rgb>>16)|(rgb&0xff00)|((rgb&255)<<16);
    }
    private static Mark ConvertLayer(Layer l,List<IntPtr> owned,List<IntPtr> pictures){
        if(l.tool<1||l.tool>22||l.tool==4||Math.Abs(l.angle)>100||l.text?.Length>65536||l.text?.Contains('\0')==true)throw new InvalidDataException();
        int ink=Ink(l.ink),opacity=l.cover?255:Clamp(l.opacity*255/100,0,255);
        bool text=l.tool==10||l.tool==11;
        var m=new Mark{tool=l.tool,angle=l.angle,locked=l.locked?1:0,
            a=ToPoint(l.x,l.y),b=ToPoint(l.u,l.v),number=l.num,
            style=new Style{stroke=text?(((ink&255)*.30+((ink>>8)&255)*.59+(ink>>16)*.11>142)?0x1c1512:0xffffff):ink,
              fill=ink,alpha=opacity,fillAlpha=l.cover||text?opacity:0,width=Clamp(l.width,0,40),size=Clamp(l.size,8,160),amount=Clamp(l.strength,1,50),
              radius=text?7:0,bold=1,font="Segoe UI",symbol="🙂"}};
        if(l.source!=null)m.src=ToPoint(l.source[0],l.source[1]);
        if(l.tool==9||l.tool==3){
            if(l.points==null||l.points.Length<1||l.points.Length>32768)throw new InvalidDataException();
            m.count=l.points.Length;m.points=Marshal.AllocHGlobal(checked(m.count*8));owned.Add(m.points);
            for(int j=0;j<m.count;j++){
                var v=l.points[j];var pt=ToPoint(v[0],v[1]);
                Marshal.WriteInt32(m.points,j*8,pt.X);Marshal.WriteInt32(m.points,j*8+4,pt.Y);
            }
        }else if(l.tool!=7&&l.tool!=8){
            if(m.a.X==m.b.X)m.b.X++;if(m.a.Y==m.b.Y)m.b.Y++;
        }
        if(l.tool==13){
            int split=l.picture?.IndexOf(',')??-1;
            if(split<1||l.picture.Length>32*1024*1024)throw new InvalidDataException();
            var bytes=Convert.FromBase64String(l.picture.Substring(split+1));
            var stream=SHCreateMemStream(bytes,(uint)bytes.Length);
            if(stream==null)throw new IOException();
            try{m.image=markPngStream(stream,out _,out _);}
            finally{Marshal.ReleaseComObject(stream);}
            if(m.image==IntPtr.Zero)throw new InvalidDataException();
            pictures.Add(m.image);
        }
        m.text=Marshal.StringToHGlobalUni(l.text??"");owned.Add(m.text);
        return m;
    }
    internal static void Save(string path,byte[] png,Layer[] layers){
        if(layers==null||layers.Length>256||layers.Count(l=>l.tool<=3)>1)throw new InvalidDataException();
        lock(writer){
            if(!markPaintStart())throw new IOException();
            int stride=Marshal.SizeOf<Mark>();
            var owned=new List<IntPtr>();var pictures=new List<IntPtr>();
            string temp=Path.Combine(Path.GetDirectoryName(path),".sy-"+Guid.NewGuid().ToString("N")+".sharey");
            try{
                var marks=Marshal.AllocHGlobal((layers.Length+1)*stride);owned.Add(marks);
                for(int i=0;i<layers.Length;i++)
                    Marshal.StructureToPtr(ConvertLayer(layers[i],owned,pictures),IntPtr.Add(marks,i*stride),false);
                using(var bytes=new MemoryStream(png))
                using(var bitmap=new Bitmap(bytes)){
                    var data=bitmap.LockBits(new Rectangle(0,0,bitmap.Width,bitmap.Height),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
                    try{
                        var f=new Frame{width=bitmap.Width,height=bitmap.Height,count=layers.Length,pixels=data.Scan0,marks=marks};
                        if(data.Stride!=bitmap.Width*4||!projectWrite(temp,ref f))throw new IOException();
                        if(!projectRead(temp,out var back))throw new InvalidDataException();
                        try{if(back.width!=f.width||back.height!=f.height||back.count!=f.count)throw new InvalidDataException();}
                        finally{projectClose(ref back);}
                    }finally{bitmap.UnlockBits(data);}
                }
                if(File.Exists(path))File.Replace(temp,path,null);else File.Move(temp,path);
            }finally{
                foreach(var p in pictures)markFreeImage(p);
                foreach(var p in owned)Marshal.FreeHGlobal(p);
                if(File.Exists(temp))File.Delete(temp);
            }
        }
    }
 }
}
