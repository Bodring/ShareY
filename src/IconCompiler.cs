// Only invoked on explicit import/rebuild. No SVG parsing on the capture path.
// SYI1 stores ASCII role[48], int32 plane count and 48x48 alpha or premultiplied BGRA.
using System;
using System.IO;
using System.Linq;
using System.Xml;
using System.Xml.Linq;
using System.Text;
using System.Globalization;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using SkiaSharp;

internal static class IconCompiler {
    internal const int N=48;
    static readonly CultureInfo Inv=CultureInfo.InvariantCulture;
    static float F(string s,float v=0){
        if(s==null)return v;
        if(!float.TryParse(s.Trim().Replace("px",""),NumberStyles.Float,Inv,out var n)||!float.IsFinite(n)||Math.Abs(n)>65536)throw new FormatException();
        return n;
    }
    static string V(XElement e,string key,string def=null)=>(string)e.Attribute(key)??def;
    static float Nf(XElement e,string key,float def=0)=>F(V(e,key),def);
    static float[] Numbers(string text)=>text.Split(new[]{' ', ',', '\n','\r','\t'},StringSplitOptions.RemoveEmptyEntries).Select(s=>F(s)).ToArray();
    static SKColor Color(string value){
        if(value=="currentColor"||value=="white")return SKColors.White;
        if(value=="black")return SKColors.Black;
        if(value!=null&&value.StartsWith("#")&&SKColor.TryParse(value,out var c))return c;
        throw new FormatException("color");
    }
    static SKPath Geometry(XElement e){
        float x=Nf(e,"x"),y=Nf(e,"y"),w=Nf(e,"width"),h=Nf(e,"height"),cx=Nf(e,"cx"),cy=Nf(e,"cy"),rx=Nf(e,"rx"),ry=Nf(e,"ry",rx);
        var tag=e.Name.LocalName;
        if(tag=="path"){
            string d=V(e,"d","");
            if(d.Length>16384)throw new FormatException();
            var path=SKPath.ParseSvgPathData(d);
            if(path==null||path.PointCount>2400||path.Points.Any(pt=>!(Math.Abs(pt.X)<=65536&&Math.Abs(pt.Y)<=65536))){path?.Dispose();throw new FormatException("path");}
            return path;
        }
        var p=new SKPath();
        try{
            switch(tag){
            case "rect":p.AddRoundRect(SKRect.Create(x,y,w,h),rx,ry);break;
            case "circle":p.AddCircle(cx,cy,Nf(e,"r"));break;
            case "ellipse":p.AddOval(new SKRect(cx-rx,cy-ry,cx+rx,cy+ry));break;
            case "line":p.MoveTo(Nf(e,"x1"),Nf(e,"y1"));p.LineTo(Nf(e,"x2"),Nf(e,"y2"));break;
            case "polyline":case "polygon":{
                float[] a=Numbers(V(e,"points",""));if(a.Length<4||(a.Length&1)!=0||a.Length>1024)throw new FormatException();
                p.MoveTo(a[0],a[1]);for(int i=2;i<a.Length;i+=2)p.LineTo(a[i],a[i+1]);if(tag=="polygon")p.Close();break;
            }
            default:throw new FormatException(tag);
            }
            return p;
        }catch{p.Dispose();throw;}
    }
    static bool Vector(SKCanvas canvas,byte[] bytes){
        using var input=new MemoryStream(bytes);
        using var xml=XmlReader.Create(input,new XmlReaderSettings{DtdProcessing=DtdProcessing.Prohibit,XmlResolver=null,MaxCharactersInDocument=131072});
        XElement root=XElement.Load(xml);
        if(root.Name.LocalName!="svg"||root.Descendants().Take(257).Count()>256)throw new FormatException("svg");
        var b=Numbers(V(root,"viewBox","0 0 "+V(root,"width","24")+" "+V(root,"height","24")));
        if(b.Length!=4||b[2]<1||b[3]<1)throw new FormatException();
        float scale=N/Math.Max(b[2],b[3]);
        canvas.Translate((N-b[2]*scale)/2,(N-b[3]*scale)/2);canvas.Scale(scale);canvas.Translate(-b[0],-b[1]);
        bool tint=false,fixedColor=false;
        var gradients=new Dictionary<string,XElement>();
        foreach(var el in root.DescendantsAndSelf()){
            if(el.Ancestors().Take(12).Count()>10)throw new FormatException();
            if(el.Attributes().Any(a=>a.Name.LocalName=="href"||a.Name.LocalName.StartsWith("on",StringComparison.OrdinalIgnoreCase)))throw new FormatException();
            switch(el.Name.LocalName){
            case "svg":case "g":case "title":case "desc":case "defs":case "stop":case "path":case "circle":case "line":case "ellipse":case "rect":case "polyline":case "polygon":break;
            case "linearGradient":case "radialGradient":gradients["url(#"+V(el,"id")+")"]=el;break;
            default:throw new FormatException();
            }
        }
        void Draw(XElement el,float opacity){
            string tag=el.Name.LocalName;
            if(tag=="defs"||tag=="title"||tag=="desc"||tag=="linearGradient")return;
            canvas.Save();
            string transforms=V(el,"transform","");
            if(transforms.Length>512)throw new FormatException();
            foreach(var part in transforms.Split(')',StringSplitOptions.RemoveEmptyEntries)){
                var tx=part.Trim().TrimStart(',').Trim()+")";
                int k=tx.IndexOf('(');
                if(k<=0||!tx.EndsWith(")"))throw new FormatException();
                var a=Numbers(tx.Substring(k+1,tx.Length-k-2));
                switch(tx.Substring(0,k)){
                    case "translate":canvas.Translate(a[0],a.Length>1?a[1]:0);break;
                    case "scale":canvas.Scale(a[0],a.Length>1?a[1]:a[0]);break;
                    case "rotate":canvas.RotateDegrees(a[0],a.Length==3?a[1]:0,a.Length==3?a[2]:0);break;
                    default:throw new FormatException();
                }
            }
            opacity*=Math.Clamp(Nf(el,"opacity",1),0,1);
            if(tag=="g"||tag=="svg"){foreach(var c in el.Elements())Draw(c,opacity);canvas.Restore();return;}
            string Style(string key,string def)=>el.AncestorsAndSelf().Select(p=>V(p,key)).FirstOrDefault(v=>v!=null)??def;
            using var path=Geometry(el);
            if(Style("fill-rule","")=="evenodd")path.FillType=SKPathFillType.EvenOdd;
            for(int i=0;i<2;i++){
                string key=i==0?"fill":"stroke",value=Style(key,i==0?"#000":"none");
                if(value=="none")continue;
                float alpha=opacity*Math.Clamp(F(Style(key+"-opacity","1")),0,1);
                using var paint=new SKPaint{Style=i==0?SKPaintStyle.Fill:SKPaintStyle.Stroke,IsAntialias=true,
                    StrokeWidth=Math.Clamp(F(Style("stroke-width","1")),0,256),
                    StrokeCap=Style("stroke-linecap","")switch{"round"=>SKStrokeCap.Round,"square"=>SKStrokeCap.Square,_=>SKStrokeCap.Butt},
                    StrokeJoin=Style("stroke-linejoin","")switch{"round"=>SKStrokeJoin.Round,"bevel"=>SKStrokeJoin.Bevel,_=>SKStrokeJoin.Miter}};
                if(value=="currentColor")tint=true;else fixedColor=true;
                if(gradients.TryGetValue(value,out var g)){
                    var stops=g.Elements().ToArray();
                    if(stops.Length<2||stops.Length>32)throw new FormatException();
                    var colors=stops.Select(s=>Color(V(s,"stop-color")).WithAlpha((byte)(255*Math.Clamp(Nf(s,"stop-opacity",1),0,1)))).ToArray();
                    var positions=stops.Select(s=>Nf(s,"offset")).ToArray();
                    var r=path.Bounds;
                    bool units=V(g,"gradientUnits")=="userSpaceOnUse";
                    SKPoint Pt(float x,float y)=>units?new SKPoint(x,y):new SKPoint(r.Left+x*r.Width,r.Top+y*r.Height);
                    using var shader=g.Name.LocalName=="radialGradient"?SKShader.CreateRadialGradient(Pt(Nf(g,"cx",.5f),Nf(g,"cy",.5f)),Math.Max(r.Width,r.Height)*Nf(g,"r",.5f),colors,positions,SKShaderTileMode.Clamp):SKShader.CreateLinearGradient(Pt(Nf(g,"x1"),Nf(g,"y1")),Pt(Nf(g,"x2",1),Nf(g,"y2")),colors,positions,SKShaderTileMode.Clamp);
                    paint.Shader=shader;paint.Color=SKColors.White.WithAlpha((byte)(alpha*255));canvas.DrawPath(path,paint);
                }else{
                    var c=Color(value);paint.Color=c.WithAlpha((byte)(alpha*c.Alpha));canvas.DrawPath(path,paint);
                }
            }
            canvas.Restore();
        }
        Draw(root,1);return tint&&!fixedColor;
    }
    static bool SafeFile(string file)=>File.Exists(file)&&(File.GetAttributes(file)&FileAttributes.ReparsePoint)==0;
    static byte[] Render(string file,out bool tint){
        using var fs=new FileStream(file,FileMode.Open,FileAccess.Read,FileShare.Read);
        bool png=file.EndsWith(".png",StringComparison.OrdinalIgnoreCase);
        if(fs.Length<8||fs.Length>(png?1048576:131072))throw new FormatException("size");
        var bytes=new byte[(int)fs.Length];fs.ReadExactly(bytes);
        using var bitmap=new SKBitmap(N,N,SKColorType.Bgra8888,SKAlphaType.Premul);
        using var canvas=new SKCanvas(bitmap);canvas.Clear(SKColors.Transparent);
        tint=false;
        if(png){
            if(bytes.Length<24||BitConverter.ToUInt32(bytes,0)!=0x474e5089)throw new FormatException();
            using var codec=SKCodec.Create(new MemoryStream(bytes));
            if(codec==null||codec.EncodedFormat!=SKEncodedImageFormat.Png||codec.Info.Width>1024||codec.Info.Height>1024)throw new FormatException();
            using var source=SKBitmap.Decode(codec);
            float s=(float)N/Math.Max(source.Width,source.Height);
            using var img=SKImage.FromBitmap(source);
            canvas.DrawImage(img,SKRect.Create((N-s*source.Width)/2,(N-s*source.Height)/2,s*source.Width,s*source.Height),new SKSamplingOptions(SKFilterMode.Linear));
        }else tint=Vector(canvas,bytes);
        canvas.Flush();
        byte[] pixels=new byte[N*N*4],mask=new byte[N*N];
        Marshal.Copy(bitmap.GetPixels(),pixels,0,pixels.Length);
        for(int i=0;i<mask.Length;i++)mask[i]=pixels[4*i+3];
        if(mask.Max()==0)throw new FormatException("empty");
        return tint?mask:pixels;
    }
    internal static int Run(string[] args){
        if(args.Length<3||args.Length>4)return 2;
        string tmp=null;
        try{
            var output=Path.GetFullPath(args[2]);if(!output.EndsWith(".syi",StringComparison.OrdinalIgnoreCase))return 3;
            string input=Path.GetFullPath(args[1]);bool single=args.Length==4;
            if((File.GetAttributes(input)&FileAttributes.ReparsePoint)!=0)return 4;
            string cat=Path.Combine(AppContext.BaseDirectory,"icon-roles.txt");
            var roles=File.ReadAllLines(cat).Where(x=>x.Length>0&&x.Length<48&&x.Split('/').Length==2&&x.All(c=>c=='/'||c=='-'||char.IsAsciiLetterOrDigit(c))).Distinct().Take(128);
            tmp=output+"."+Guid.NewGuid().ToString("N")+".tmp";
            int count=0,skipped=0;
            using(var stream=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                stream.Write("SYI1"u8);
                foreach(string key in roles){
                    if(single&&key!=args[3])continue;
                    string path=input;
                    bool tint=false;byte[] data=null;
                    string[] candidates=single?new[]{input}:key.StartsWith("common/",StringComparison.Ordinal)?
                        new[]{"sharey/"+key.Substring(7),key}:new[]{key};
                    foreach(string candidate in candidates){
                        try{
                            if(!single){
                                var basePath=Path.Combine(input,candidate);
                                if(!Directory.Exists(Path.GetDirectoryName(basePath))||(File.GetAttributes(Path.GetDirectoryName(basePath))&FileAttributes.ReparsePoint)!=0)continue;
                                path=SafeFile(basePath+".svg")?basePath+".svg":basePath+".png";
                            }
                            if(!SafeFile(path))continue;
                            data=Render(path,out tint);
                            break;
                        }catch(Exception e){Console.Error.WriteLine(key+" "+e.Message);skipped++;}
                    }
                    if(data==null)continue;
                    var header=new byte[52];Encoding.ASCII.GetBytes(key).CopyTo(header,0);header[48]=(byte)(tint?1:4);
                    stream.Write(header);stream.Write(data);count++;
                }
                if(count==0)return 5;
            }
            File.Move(tmp,output,true);tmp=null;return skipped==0?0:6;
        }catch(Exception e){Console.Error.WriteLine(e.Message);return 7;}
        finally{if(tmp!=null)try{File.Delete(tmp);}catch{}}
    }
}
