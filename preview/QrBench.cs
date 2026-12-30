using System;
using System.IO;
using System.Drawing;
using System.Drawing.Imaging;
using System.Diagnostics;
using System.Reflection;
using System.Threading;
class QrBench {
    static void Main(string[] args) {
        var asm=Assembly.LoadFrom("ShareY Preview.exe");
        var shell=asm.GetType("ShareYPreview.Shell");
        var type=asm.GetType("ShareYPreview.ClipboardImage");
        var flags=BindingFlags.Static|BindingFlags.NonPublic;
        var input=shell.GetMethod("QRInput",flags);
        var read=shell.GetMethod("ReadCodes",flags);
        Console.WriteLine("backgroundAlpha,round,inputMs,fullMs");
        foreach(int alpha in new[]{255,0}){
            byte[] png;
            using(var bmp=new Bitmap(2048,2048))
            using(var s=new MemoryStream()){
                using(var g=Graphics.FromImage(bmp)){
                    g.Clear(Color.FromArgb(alpha,255,255,255));
                    string[] rows=File.ReadAllLines(args[0]);
                    int start=Array.FindIndex(rows,l=>l.Contains("qrTest0[]"));
                    for(int i=start+1;rows[i].Contains("\"");i++){
                        string row=rows[i].Split('"')[1];
                        for(int j=0;j<row.Length;j++)if(row[j]=='#')g.FillRectangle(Brushes.Black,510+j*24,510+(i-start-1)*24,24,24);
                    }
                }
                bmp.Save(s,ImageFormat.Png);png=s.ToArray();
            }
            var file=Activator.CreateInstance(type,BindingFlags.Instance|BindingFlags.NonPublic,null,new object[]{-1L,png,DateTime.UtcNow,"synthetic"},null);
            for(int i=-2;i<9;i++){
                var sw=Stopwatch.StartNew();
                input.Invoke(null,new object[]{file,Stream.Null,CancellationToken.None});
                double write=sw.Elapsed.TotalMilliseconds;
                sw.Restart();
                var codes=(string[])read.Invoke(null,new object[]{file,"en-US",CancellationToken.None});
                double full=sw.Elapsed.TotalMilliseconds;
                if(codes.Length!=1||!codes[0].Contains("ShareY"))throw new Exception("wrong payload");
                if(i>=0)Console.WriteLine(FormattableString.Invariant($"{alpha},{i},{write:F3},{full:F3}"));
            }
        }
    }
}
