using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private string qrSession;
    private string[] qrPayload;
    private CancellationTokenSource artScan;
    private static byte[] ScanPixels(Stream source,bool qr,CancellationToken cancel){
        using(var bmp=new Bitmap(source)){
            int x=bmp.Width,y=bmp.Height;
            if((long)x*y>67108864||x>32768||y>32768)throw new ApplicationException("Сначала уменьшите изображение до 64 Мп.");
            cancel.ThrowIfCancellationRequested();
            var frame=new byte[12+x*y*4];
            Buffer.BlockCopy(new int[]{x,y,qr?2:1},0,frame,0,12);
            var data=bmp.LockBits(new Rectangle(0,0,x,y),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            try{
                for(int r=0;r<y;r++)Marshal.Copy(IntPtr.Add(data.Scan0,r*data.Stride),frame,12+r*x*4,x*4);
            }finally{bmp.UnlockBits(data);}
            return frame;
        }
    }
    private static Uri Website(string text){
        return Uri.TryCreate(text,UriKind.Absolute,out Uri url)&&text==text.Trim()&&
            !text.Any(Char.IsControl)&&!text.Any(Char.IsWhiteSpace)&&Uri.IsWellFormedUriString(text,UriKind.Absolute)&&!text.Contains("\\")&&
            (url.Scheme==Uri.UriSchemeHttp||url.Scheme==Uri.UriSchemeHttps)&&
            !string.IsNullOrEmpty(url.Host)&&string.IsNullOrEmpty(url.UserInfo)?url:null;
    }
    private void ReadCode(Dictionary<string,object> msg,string session,bool visit){
        int n=Number(msg,"index");
        if(qrSession!=session||qrPayload==null||n<0||n>=qrPayload.Length)throw new InvalidOperationException();
        string text=qrPayload[n];
        var website=Website(text);
        if(visit&&website==null)throw new InvalidOperationException();
#if PREVIEW_TEST
        if(Program.Quiet){lastCopyTest=visit?website.AbsoluteUri:text;return;}
#endif
        if(visit)Process.Start(new ProcessStartInfo(website.AbsoluteUri){UseShellExecute=true})?.Dispose();
        else Clipboard.SetText(text);
    }
    private void ClearCode(string session){
        if(qrSession==session){qrSession=null;qrPayload=null;}
        if(activeScan==session)artScan?.Cancel();
    }
    private string activeScan;
    private async Task ScanArt(Dictionary<string,object> msg,string session,string action){
        long id=Id(msg);
        byte[] clip=id<0?ActiveClip(id):null;
        if(id<0&&clip==null)throw new ApplicationException("Снимок в буфере изменился.");
        var file=id<0?null:FileFrom(msg);
        bool qr=action=="qr";string tag=ReadLanguage();
#if PREVIEW_TEST
        if(Program.Quiet)tag="en-US";
#endif
        artScan?.Cancel();
        using(var stop=new CancellationTokenSource(65000)){
            artScan=stop;activeScan=session;
            try{
                var reply=await Task.Run(()=>{
                    byte[] frame;
                    using(Stream s=clip!=null?(Stream)new MemoryStream(clip):file.Open())
                        frame=ScanPixels(s,qr,stop.Token);
                    return PixelWorker("--preview-scan "+tag,frame,310000,stop.Token);
                });
                if(closing||stop.IsCancellationRequested)return;
                if(reply.Length<8)throw new InvalidDataException();
                int status=BitConverter.ToInt32(reply,0),n=BitConverter.ToInt32(reply,4),stride=qr?17812:16;
                if(status==2||status==1&&n==0)throw new ApplicationException(qr?"QR-код не найден.":"Возможных личных данных не найдено. Проверьте снимок вручную.");
                if(status==4)throw new ApplicationException("Слишком много областей. Попробуйте на меньшем фрагменте.");
                if(status==5)throw new ApplicationException("Установите язык распознавания в параметрах Windows.");
                if(status!=1||n<1||n>(qr?16:256)||reply.Length!=8+n*stride)throw new ApplicationException(qr?"Не удалось прочитать QR-код.":"Не удалось проверить снимок. Просмотрите его вручную.");
                int ReadAt(int i,int delta)=>BitConverter.ToInt32(reply,8+i*stride+delta);
                if(qr){
                    var codes=new string[n];
                    for(int i=0;i<n;i++){
                        string value=Encoding.Unicode.GetString(reply,8+i*stride+16,17794);
                        int end=value.IndexOf('\0');if(end<=0)throw new InvalidDataException();
                        codes[i]=value.Substring(0,end);
                    }
                    qrSession=session;qrPayload=codes;
                    Post(new{kind="art",session,action,codes=codes.Select(s=>new{text=s,host=Website(s)?.IdnHost}).ToArray()});
                }else{
                    var areas=Enumerable.Range(0,n).Select(i=>new{x=ReadAt(i,0),y=ReadAt(i,4),w=ReadAt(i,8)-ReadAt(i,0),h=ReadAt(i,12)-ReadAt(i,4)}).ToArray();
                    if(areas.Any(a=>a.w<=0||a.h<=0||a.x<0||a.y<0))throw new InvalidDataException();
                    Post(new{kind="art",session,action,areas});
                }
            }catch(Exception)when(stop.IsCancellationRequested){
                if(activeScan==session&&!closing)Post(new{kind="art",session,action,text="Поиск прерван."});
            }finally{if(artScan==stop){artScan=null;activeScan=null;}}
        }
    }
 }
}
