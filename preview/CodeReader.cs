using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
using System.Linq;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private static Uri QRLink(string text){
        if(string.IsNullOrEmpty(text)||text.Length>2048||
           text.Any(c=>c<=32||c>126||"\"\\<>^{}|".IndexOf(c)>=0)||
           !Uri.TryCreate(text,UriKind.Absolute,out var uri)||!uri.IsWellFormedOriginalString()||
           (uri.Scheme!=Uri.UriSchemeHttp&&uri.Scheme!=Uri.UriSchemeHttps)||
           !string.IsNullOrEmpty(uri.UserInfo)||uri.HostNameType!=UriHostNameType.Dns||
           !uri.Host.Contains(".")||uri.Host.EndsWith(".",StringComparison.Ordinal)||uri.Port<1)return null;
        return uri;
    }
    [DllImport("ShareY.Core.dll",ExactSpelling=true)]
    private static extern bool PV_QrLuma(IntPtr source,int count,[Out] byte[] output,int capacity);
    private static void QRInput(MediaFile image,Stream output,CancellationToken stop){
        // Bound the display bitmap to 16 MiB, then stream blocks straight to
        // the existing worker. No full-size managed copy, file or URL on disk.
        if(image.Type!=null||image.Width<1||image.Height<1)throw new InvalidDataException();
        double ratio=Math.Min(1,Math.Min(4096d/Math.Max(image.Width,image.Height),
            Math.Sqrt(4194304d/(image.Width*(long)image.Height))));
        int w=Math.Max(1,(int)(image.Width*ratio)),h=Math.Max(1,(int)(image.Height*ratio));
        using(var bitmap=NativeImage.Read(image,w,h,stop)){
            w=bitmap.Width;h=bitmap.Height;
            var header=new byte[16];
            const int qrLuma=0x315251; // QR1, private pipe only, one byte per pixel
            if(w>4096||h>4096||(long)w*h>4194304)throw new InvalidDataException();
            Buffer.BlockCopy(new int[]{12+w*h,w,h,qrLuma},0,header,0,header.Length);
            output.Write(header,0,header.Length);
            var data=bitmap.LockBits(new Rectangle(0,0,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppPArgb);
            try{
                if(data.Stride<w*4)throw new InvalidDataException();
                int rows=data.Stride==w*4?65536/w:1;
                var block=new byte[Math.Min(rows,h)*w];
                try{
                    for(int y=0;y<h;y+=rows){
                        stop.ThrowIfCancellationRequested();
                        int length=Math.Min(rows,h-y)*w;
                        if(!PV_QrLuma(IntPtr.Add(data.Scan0,checked(y*data.Stride)),length,block,block.Length))
                            throw new InvalidDataException();
                        output.Write(block,0,length);
                    }
                }finally{Array.Clear(block,0,block.Length);}
            }finally{bitmap.UnlockBits(data);}
        }
    }
    private static string[] ReadCodes(MediaFile image,string locale,CancellationToken stop){
        const int stride=17812;
        var reply=PixelWorker("--preview-scan "+locale,output=>QRInput(image,output,stop),8+16*stride,stop);
        try{
            if(reply.Length<8)throw new InvalidDataException();
            int status=BitConverter.ToInt32(reply,0),count=BitConverter.ToInt32(reply,4);
            if(status==2||status==1&&count==0)return Array.Empty<string>();
            if(status==4)throw new ApplicationException("Слишком много областей. Попробуйте на меньшем фрагменте.");
            if(status!=1||count<1||count>16||reply.Length!=8+stride*count)throw new InvalidDataException();
            var codes=new string[count];
            var utf16=new UnicodeEncoding(false,false,true);
            for(int i=0;i<count;i++){
                stop.ThrowIfCancellationRequested();
                int start=8+stride*i+16,n=0;
                while(n<17794&&(reply[start+n]!=0||reply[start+n+1]!=0))n+=2;
                if(n==0||n==17794)throw new InvalidDataException();
                codes[i]=utf16.GetString(reply,start,n);
            }
            return codes;
        }finally{Array.Clear(reply,0,reply.Length);}
    }
    private void Codes(MediaFile image,Form parent=null){
        if(image is ClipboardImage){
            if(ActiveClip(image.Id)!=image)throw new ApplicationException("Буфер обмена уже изменился.");
        }else Validate(image);
        using(var dialog=new CodeDialog(this,image))dialog.ShowDialog(parent??this);
    }
    private sealed class CodeDialog : OptionsDialog {
        private readonly MediaFile file;
        private readonly TextBox value;
        private readonly Label title,source;
        private readonly DesktopButton prev,next,copy,open;
        private CancellationTokenSource pending;
        private string[] codes=Array.Empty<string>();
        private int current;
        private bool stopped;
        internal CodeDialog(Shell owner,MediaFile media):base(owner,"Считать QR-код",EditorWidth(owner,528),323){
            file=media;
            int y=Pad,available=Span-2*(FieldH+Gap);
            title=BlockAt("Сканирование…",ref y,available,true,"Слишком много областей. Попробуйте на меньшем фрагменте.",
                "Буфер обмена уже изменился.","Файл изменён или перемещён.","Не удалось прочитать QR-код.");
            y=Math.Max(y,Pad+FieldH);
            title.Bounds=BodyAt(Pad,Pad,available,y-Pad);
            int top=Pad+(y-Pad-FieldH)/2;
            prev=ButtonAt("",width-Pad-FieldH*2-Gap,top,FieldH,()=>Change(-1));prev.Name="back";
            next=ButtonAt("",width-Pad-FieldH,top,FieldH,()=>Change(1));next.Name="next";
            PlaceActions(prev,next,host.Px(width-Pad),BodyTop+host.Px(top),host.Px(FieldH),host.Px(FieldH),host.Px(Gap));
            prev.AccessibleName=L("Предыдущий");next.AccessibleName=L("Следующий");
            prev.Enabled=next.Enabled=false;
            value=new TextBox{ReadOnly=true,WordWrap=true,Multiline=true,ShortcutsEnabled=true,ScrollBars=ScrollBars.None,
                ForeColor=palette.ink,BackColor=palette.field,Font=host.Face(14),AccessibleName=L("Содержимое QR-кода")};
            y+=Gap;
            int bw=FooterWidth("Закрыть","Скопировать","Открыть ссылку");
            bool stack=3*bw+2*Gap>Span;
            int sourceH=0;
            source=BlockAt("",ref sourceH,stack?Span-bw-Gap:Span,false,"Не удалось выполнить действие.");
            int row=stack?Math.Max(sourceH,FieldH):sourceH;
            int h=Math.Max(96,Math.Min(148,host.Unit(BodyLimit.Height)-y-Gap-row-FooterGap-FieldH-Pad));
            Controls.Add(new ReadField(palette,value){Bounds=BodyAt(Pad,y,Span,h)});
            y+=h+Gap;
            source.Top=BodyTop+host.Px(y+(row-sourceH)/2);
            int linkY=y+(row-FieldH)/2;
            y+=row+FooterGap;
            open=ButtonAt("Открыть ссылку",stack?width-Pad-bw:Pad,stack?linkY:y,bw,()=>Use(true));
            var close=ButtonAt("Закрыть",width-Pad-2*bw-Gap,y,bw,Close);
            copy=ButtonAt("Скопировать",width-Pad-bw,y,bw,()=>Use(false),true);
            PlaceActions(close,copy,host.Px(width-Pad),BodyTop+host.Px(y),host.Px(bw),host.Px(FieldH),host.Px(Gap));
            open.Size=copy.Size;open.ActionRow=!stack;
            copy.Enabled=false;open.Visible=false;
            FooterRule(close);
            CancelButton=close;
            FitBody(host.Px(width),host.Px(y+FieldH+Pad));
            Load+=(s,e)=>BeginRead();
            if(Program.Quiet)Opacity=0;
        }
        private bool CurrentSource()=>file is ClipboardImage?host.ActiveClip(file.Id)==file:
            host.catalog.Find(file.Id)==file&&file.SameFile();
        private async void BeginRead(){
            if(stopped)return;
            var clip=file as ClipboardImage;
            if(clip!=null&&!CurrentSource()){Stale();return;}
            string tag=host.ReadLanguage();
            using(var stop=clip==null?new CancellationTokenSource():CancellationTokenSource.CreateLinkedTokenSource(clip.Expired)){
                stop.CancelAfter(65000);
                pending=stop;
                try{
                    var reply=await Task.Run(()=>new PendingReply<string>(ReadCodes(file,tag,stop.Token),stop.Token));
                    var result=reply.Take();
                    if(stopped||host.closing||!CurrentSource()){
                        Array.Clear(result,0,result.Length);
                        if(!stopped&&!host.closing)Stale();
                        return;
                    }
                    if(result.Length==0){title.Text=L("QR-код не найден.");return;}
                    codes=result;Change(0);
                }catch(Exception ex){
                    if(stopped||host.closing)return;
                    if(clip!=null&&clip.Expired.IsCancellationRequested)Stale();
                    else title.Text=L(ex is ApplicationException?ex.Message:"Не удалось прочитать QR-код.");
                }finally{pending=null;}
            }
        }
        private void ClearContents(){
            Array.Clear(codes,0,codes.Length);codes=Array.Empty<string>();
            if(value!=null&&!value.IsDisposed)value.Clear();
            if(source!=null&&!source.IsDisposed)source.Text="";
        }
        private void Stale(){
            ClearContents();copy.Enabled=prev.Enabled=next.Enabled=open.Visible=false;
            title.Text=L(file is ClipboardImage?"Буфер обмена уже изменился.":"Файл изменён или перемещён.");
        }
        internal void Change(int delta){
            if(codes.Length<1||stopped)return;
            if(!CurrentSource()){Stale();return;}
            current=(current+delta+codes.Length)%codes.Length;
            prev.Enabled=next.Enabled=codes.Length>1;
            title.Text=L("Содержимое QR-кода")+(codes.Length>1?"    "+(current+1)+" / "+codes.Length:"");
            value.Text=codes[current].Replace("\r\n","\n").Replace('\r','\n').Replace("\n","\r\n");
            value.SelectionStart=0;value.SelectionLength=0;value.ScrollToCaret();
            var url=QRLink(codes[current]);
            source.Text=url?.IdnHost??"";open.Visible=url!=null;copy.Enabled=true;
        }
        internal void Use(bool visit){
            if(stopped||codes.Length==0)return;
            if(!CurrentSource()){Stale();return;}
            string text=codes[current];
            var url=QRLink(text);
            if(visit&&url==null)return;
            try{
#if PREVIEW_TEST
                if(Program.Quiet){host.lastCopyTest=visit?url.AbsoluteUri:text;return;}
#endif
                if(visit)Process.Start(new ProcessStartInfo(url.AbsoluteUri){UseShellExecute=true})?.Dispose();
                else{Clipboard.SetText(text);source.Text=L("Скопировано");}
            }catch(Exception){source.Text=L("Не удалось выполнить действие.");}
        }
#if PREVIEW_TEST
        internal bool Complete=>pending==null;
        internal int Count=>codes.Length;
        internal bool HasLink=>open.Visible;
        internal string Displayed=>value.Text;
        internal string Summary=>title.Text;
#endif
        protected override bool ProcessCmdKey(ref Message m,Keys k){
            if(k==Keys.Escape){Close();return true;}
            if(k==Keys.PageDown||k==Keys.PageUp){Change(k==Keys.PageUp?-1:1);return true;}
            if(k==(Keys.Control|Keys.C)&&value.SelectionLength==0){Use(false);return true;}
            return base.ProcessCmdKey(ref m,k);
        }
        private void Stop(){
            if(stopped)return;
            stopped=true;pending?.Cancel();ClearContents();
        }
        protected override void OnFormClosed(FormClosedEventArgs e){Stop();base.OnFormClosed(e);}
        protected override void Dispose(bool disposing){if(disposing)Stop();base.Dispose(disposing);}
    }
 }
}
