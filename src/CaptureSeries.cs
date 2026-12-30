using System;
using System.IO;
using System.Collections.Generic;
using System.Drawing;
using System.Windows.Forms;
using System.Runtime.InteropServices;
using System.Threading;
using SkiaSharp;

internal static partial class LiteCapture {
    // Only the short-lived worker holds the selected pixels. Do not retain a
    // subset view: it would keep the entire desktop alive for each fragment.
    [DllImport("MarkPaint.dll",ExactSpelling=true)]
    static extern int markSeriesFits(int count,int width,int height);
    [DllImport("MarkPaint.dll",ExactSpelling=true)]
    static extern int markOverlapRows(byte[] previous,byte[] current,int height);

    sealed class SeriesLimitException : IOException {
        public SeriesLimitException():base(NativeExport.SizeLimit){}
    }
    sealed class SeriesParts : IDisposable {
        // Reserve address space only. Commit accepted rows as they arrive,
        // without retaining the desktop mapping or duplicating the final image.
        sealed class Storage : SafeHandle {
            [DllImport("kernel32.dll")] static extern IntPtr VirtualAlloc(IntPtr address,nuint size,uint type,uint access);
            [DllImport("kernel32.dll")] static extern bool VirtualFree(IntPtr address,nuint size,uint type);
            const uint Reserve=0x2000,Commit=0x1000,NoAccess=1,ReadWrite=4,Release=0x8000;
            const int MaxPixels=48_000_000; // Upper bound enforced by markSeriesFits.
            int committed;
            public Storage():base(IntPtr.Zero,true){
                // Keep a trailing page inaccessible even at the pixel limit.
                SetHandle(VirtualAlloc(IntPtr.Zero,(nuint)(MaxPixels*4+Environment.SystemPageSize),Reserve,NoAccess));
                if(IsInvalid)throw new SeriesLimitException();
            }
            public override bool IsInvalid=>handle==IntPtr.Zero;
            protected override bool ReleaseHandle()=>VirtualFree(handle,0,Release);
            public IntPtr Ensure(int pixels){
                if(pixels<1||pixels>MaxPixels)throw new SeriesLimitException();
                if(pixels>committed){
                    if(VirtualAlloc(handle+committed*4,(nuint)(pixels-committed)*4,Commit,ReadWrite)==IntPtr.Zero)
                        throw new SeriesLimitException();
                    committed=pixels;
                }
                return handle;
            }
        }
        readonly List<(int Width,int Height)> parts=new();
        Storage storage;
        int packed;
        readonly bool scrolling;
        byte[] previous;
        int firstWidth,firstHeight;
        public int Width { get;private set; }
        public int Height { get;private set; }
        public int Count=>parts.Count;
        public int Percent { get;private set; }
        public bool Masked { get;private set; }
        public SeriesParts(bool scroll){scrolling=scroll;}
        public void Dispose(){storage?.Dispose();storage=null;parts.Clear();previous=null;packed=0;}

        // Box-filter the row to 32 luminance samples. The common C code
        // rejects ties, pages that didn't move and insufficient overlap.
        static unsafe byte[] Rows(SKBitmap image){
            int w=image.Width,h=image.Height;
            var rows=new byte[h*32];
            using var converted=image.ColorType==SKColorType.Bgra8888?null:image.Copy(SKColorType.Bgra8888);
            var frame=converted??image;
            if(frame.ColorType!=SKColorType.Bgra8888)throw new IOException("Не удалось получить кадр.");
            for(int y=0;y<h;y++){
                byte* row=(byte*)frame.GetPixels()+y*frame.RowBytes;
                for(int i=0;i<32;i++){
                    int start=w*i/32,end=Math.Max(start+1,w*(i+1)/32);
                    long sum=0;
                    for(int x=start;x<end;x++)sum+=row[4*x+2]*77+row[4*x+1]*150+row[4*x]*29;
                    rows[y*32+i]=(byte)(sum/((end-start)*256L));
                }
            }
            return rows;
        }

        public bool Append(SKBitmap frame,int percent,bool masked){
            int w=frame.Width,h=frame.Height,skip=0;
            byte[] next=null;
            if(scrolling){
                if(h<48||h>16384||masked||(Count!=0&&(w!=firstWidth||h!=firstHeight)))
                    throw new IOException(CaptureText("Для прокрутки нужна одинаковая область высотой от 48 до 16 384 пикселей.",
                        "Use a fixed scrolling region 48–16,384 pixels high.","Gleicher Bereich mit 48–16.384 Pixel Höhe erforderlich.",
                        "Usa la misma región de 48 a 16 384 píxeles de alto.","Utilisez la même zone de 48 à 16 384 pixels de haut.","请选择固定区域，高度为 48 至 16,384 像素。"));
                next=Rows(frame);
                if(previous!=null){
                    skip=markOverlapRows(previous,next,h);
                    if(skip==0)return false;
                }
            }
            int width=Math.Max(Width,w),height=checked(Height+h-skip);
            if(markSeriesFits(Count+1,width,height)==0)throw new SeriesLimitException();
            int end=checked(packed+w*(h-skip));
            storage??=new Storage();
            var destination=storage.Ensure(end)+packed*4;
            var info=new SKImageInfo(w,h-skip,SKColorType.Bgra8888,SKAlphaType.Premul);
            using var pixels=frame.PeekPixels();
            if(pixels==null||!pixels.ReadPixels(info,destination,info.RowBytes,0,skip))
                throw new IOException("Не удалось получить кадр.");
            GC.KeepAlive(storage);
            GC.KeepAlive(frame);
            parts.Add((w,h-skip));
            packed=end;
            if(Count==1){firstWidth=w;firstHeight=h;Percent=percent;}
            previous=next;Masked|=masked;Width=width;Height=height;
            return true;
        }

        // Expand from the last row up, so writing a wider row can only
        // overwrite source pixels already moved. Span.CopyTo permits overlap.
        unsafe void Expand(IntPtr data,IntPtr output,int total){
            var src=new ReadOnlySpan<uint>((void*)data,packed);
            var dst=new Span<uint>((void*)output,total);
            int from=packed,to=total;
            for(int i=Count-1;i>=0;i--){
                var (w,h)=parts[i];
                if(w==Width){
                    from-=w*h;to-=w*h;
                    if(data!=output||from!=to)src.Slice(from,w*h).CopyTo(dst.Slice(to,w*h));
                    continue;
                }
                Masked=true;
                for(int row=0;row<h;row++){
                    from-=w;to-=Width;
                    src.Slice(from,w).CopyTo(dst.Slice(to,w));
                    dst.Slice(to+w,Width-w).Clear();
                }
            }
        }
        public SKBitmap Stack(bool consume=false){
            if(Count==0)throw new InvalidOperationException();
            int total=checked(Width*Height);
            var data=storage.Ensure(consume?total:packed);
            var info=new SKImageInfo(Width,Height,SKColorType.Bgra8888,SKAlphaType.Premul);
            var image=consume?new SKBitmap():new SKBitmap(info);
            try{
                if(consume){
                    if(!image.InstallPixels(info,data,info.RowBytes,static(_,owner)=>((Storage)owner).Dispose(),storage))
                        throw new SeriesLimitException();
                    storage=null; // PixelRef now owns the reserve, even through subsets.
                }
                Expand(data,image.GetPixels(),total);
                image.NotifyPixelsChanged();
                GC.KeepAlive(storage);
                if(consume)Dispose();
                return image;
            }catch{image.Dispose();throw;}
        }
    }

    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd,out uint pid);
    static DialogResult ContinueSeries(SeriesParts parts,bool scrolling,bool retry){
        string next=scrolling?CaptureText("Снять продолжение","Capture next","Weiter aufnehmen","Capturar más","Capturer la suite","继续截图"):
            CaptureText("Ещё область","Add region","Bereich hinzufügen","Añadir región","Ajouter une zone","添加区域");
        string hint=scrolling?CaptureText("Прокрутите страницу вниз, оставив треть прошлого кадра. Не включайте неподвижные панели.",
            "Scroll down, leaving a third of the previous frame visible. Exclude fixed headers.",
            "Nach unten scrollen und ein Drittel sichtbar lassen. Feste Kopfzeilen aussparen.",
            "Desplázate dejando visible un tercio de la captura anterior. Evita cabeceras fijas.",
            "Faites défiler en laissant un tiers visible. Évitez les en-têtes fixes.","向下滚动，保留上一帧的三分之一，避开固定栏。"):
            CaptureText("Области будут расположены друг под другом.","Regions will be stacked vertically.",
            "Bereiche werden untereinander angeordnet.","Las regiones se apilarán verticalmente.","Les zones seront empilées verticalement.","区域将纵向拼接。");
        if(retry)hint=CaptureText("Нет точного совпадения. Последний кадр не добавлен.","No unique match. The last frame was skipped.",
            "Keine eindeutige Übereinstimmung. Bild übersprungen.","Coincidencia ambigua. Se omitió la captura.",
            "Correspondance incertaine. Capture ignorée.","未找到唯一匹配。已跳过最后一帧。")+"\n"+hint;
        using var dialog=new Form{Text=$"ShareY  ·  {parts.Count} / 24  ·  {parts.Width} × {parts.Height} px  ·  {parts.Percent}%",
            FormBorderStyle=FormBorderStyle.FixedDialog,MinimizeBox=false,MaximizeBox=false,
            StartPosition=FormStartPosition.Manual,AutoSize=true,AutoSizeMode=AutoSizeMode.GrowAndShrink,
            ShowInTaskbar=false,TopMost=true,Padding=new Padding(12)};
        var panel=new FlowLayoutPanel{AutoSize=true,WrapContents=false,FlowDirection=FlowDirection.TopDown};
        dialog.Controls.Add(panel);
        panel.Controls.Add(new Label{AutoSize=true,MaximumSize=new Size(420,0),Text=hint,Padding=new Padding(0,0,0,8)});
        var buttons=new FlowLayoutPanel{AutoSize=true,WrapContents=false};
        panel.Controls.Add(buttons);
        Button Add(string label,DialogResult action){
            var b=new Button{AutoSize=true,Text=label,DialogResult=action,Padding=new Padding(6,3,6,3)};
            buttons.Controls.Add(b);return b;
        }
        var more=Add(next,DialogResult.Yes);
        more.Enabled=parts.Count<24;
        var finish=Add(CaptureText("Готово","Finish","Fertig","Finalizar","Terminer","完成"),DialogResult.OK);
        dialog.CancelButton=Add(CaptureText("Отмена","Cancel","Abbrechen","Cancelar","Annuler","取消"),DialogResult.Cancel);
        dialog.AcceptButton=more.Enabled?more:finish;
        var work=Screen.FromRectangle(SessionArea()).WorkingArea;
        dialog.Shown+=(_,_)=>dialog.Location=new Point(work.Right-dialog.Width-12,work.Bottom-dialog.Height-12);
        using var timer=new System.Windows.Forms.Timer{Interval=500};
        timer.Tick+=(_,_)=>{if(!IsWindow(trayWindow))dialog.DialogResult=DialogResult.Cancel;};
        timer.Start();
        // The next region is selected by the tray process. Hand focus back
        // while the user is still interacting with this foreground dialog.
        dialog.FormClosing+=(_,_)=>{
            if(!scrolling && dialog.DialogResult==DialogResult.Yes &&
               GetWindowThreadProcessId(trayWindow,out uint pid)!=0)AllowSetForegroundWindow(pid);
        };
        return dialog.ShowDialog();
    }

    static void CaptureSeries(bool scrolling){
        if(testing)throw new InvalidOperationException("No live series in tests");
        using var parts=new SeriesParts(scrolling);
        bool retry=false;
        if(!NativeFrame(parts))return;
        string process=ProcessName(foreground);
        while(true){
            var choice=ContinueSeries(parts,scrolling,retry);
            if(choice==DialogResult.OK)break;
            if(choice!=DialogResult.Yes)return;
            Thread.Sleep(140); // Let the prompt leave the compositor before the camera reads the desktop.
            try{
                if(scrolling){
                    using var frame=GrabArea(true);
                    retry=!parts.Append(frame,parts.Percent,false);
                }else{
                    VerifyLayout();
                    if(Notify(NextRegion)!=1)throw new IOException("Не удалось получить кадр.");
                    if(!NativeFrame(parts))return;
                }
            }catch(SeriesLimitException){
                string warning=CaptureText("Лимит 48 Мп или 32 768 пикселей по высоте. Сохранить уже собранные фрагменты?",
                    "48 MP or 32,768 pixel height limit. Finish with the accepted frames?",
                    "Grenze von 48 MP oder 32.768 Pixel Höhe erreicht. Bisherige Bilder übernehmen?",
                    "Límite de 48 MP o 32 768 píxeles de alto. ¿Usar las capturas aceptadas?",
                    "Limite de 48 Mpx ou 32 768 pixels de haut. Garder les captures précédentes ?",
                    "已达到 4800 万像素或 32,768 像素高度限制。保留之前的截图？");
                if(MessageBox(IntPtr.Zero,warning,"ShareY",0x124)!=6)return;
                break;
            }
        }
        if(!IsWindow(trayWindow))return;
        using var result=parts.Stack(consume:true);
        Finish(result,process,parts.Percent,parts.Masked);
    }
}
