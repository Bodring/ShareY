using System;
using System.IO;
using SkiaSharp;

// Compiled only with the standalone PDF checks in the private test directory.
internal sealed partial class PdfSource {
    static void Expect<T>(Action action,string check) where T:Exception {
        try{action();}catch(T){return;}
        throw new Exception("PDF check failed: "+check);
    }
    static void CheckScale(){
        // Isolate the conversion math from the monitor on the build machine.
        foreach(int percent in new[]{100,101,110,125,133,140,150,175,200,225,250,300,400,500,625,800}){
            int dpi=(96*percent+50)/100;
            using var pdf=new PdfSource{renderDpi=dpi,calibrated=(dpi<=576?2400:1200)*percent/100};
            for(int pixels=1;pixels<=16384;pixels++){
                int units=pdf.RequestSize(default,pixels,1,true).x;
                int actual=(units*percent+50)/100;
                if(actual==pixels-1)actual=((units+1)*percent+50)/100;
                if(actual<pixels||actual>pixels+8)throw new Exception($"PDF scale {percent}% at {pixels}px");
            }
        }
        Console.WriteLine("PDF size conversion: 1..16384 pixels at 16 simulated desktop scales OK");
    }
    internal static void CheckNative(){
        CheckScale();
        if(RendererLoaded)throw new Exception("PDF renderer loaded before opening a document");
        const string file="Pages — страницы.pdf";
        using(var stream=new FileStream(file,FileMode.CreateNew,FileAccess.Write))
        using(var doc=SKDocument.CreatePdf(stream)){
            var canvas=doc.BeginPage(600,400);
            canvas.Clear(SKColors.White);
            using var pen=new SKPaint{Color=SKColors.Red};
            canvas.DrawRect(0,0,600,110,pen);
            pen.Color=SKColors.Blue;canvas.DrawRect(0,290,600,110,pen);
            // These lines disappear in a small preview but resolve in a vector crop.
            pen.Color=SKColors.Black;
            for(int x=120;x<480;x+=4)canvas.DrawRect(x,150,2,100,pen);
            doc.EndPage();
            doc.BeginPage(300,600).Clear(SKColors.Blue);
            doc.EndPage();doc.Close();
        }
        const string broken="incomplete.pdf";
        File.WriteAllText(broken,"%PDF-1.5\n1 0 obj\n<< /Type /Page");
        Expect<Exception>(()=>Open(broken,1).Dispose(),"damaged document accepted");
        using(var check=File.Open(broken,FileMode.Open,FileAccess.ReadWrite,FileShare.None)){}
        using(var reader=File.OpenRead(file))
        using(var second=Open(file,1)){}
        var pdf=Open(file,1);
        using(pdf){
            if(!RendererLoaded||pdf.pageCount!=2)throw new Exception("PDF page count");
            Expect<IOException>(()=>File.Open(file,FileMode.Open,FileAccess.Write,FileShare.ReadWrite|FileShare.Delete).Dispose(),"writable input");
            Expect<IOException>(()=>File.Move(file,"moved.pdf"),"replaceable input");
            Expect<InvalidOperationException>(()=>pdf.Render(0,0,1,1,1,1).Dispose(),"no preview");
            using var thumb=pdf.Preview(150,100);
            if(thumb.GetPixel(60,10).Blue>5||thumb.GetPixel(60,90).Red>5)throw new Exception("Band colors");
            using var bands=pdf.Render(30,40,90,20,720,160);
            int transitions=0;
            for(int i=1;i<bands.Width;i++)
                if((bands.GetPixel(i,70).Red>128)!=(bands.GetPixel(i-1,70).Red>128))transitions++;
            if(transitions<175)throw new Exception("PDF crop lost vector detail");
            foreach(var size in new[]{(3840,96),(96,3840),(107,61),(77,95)}){
                using var part=pdf.Render(0,0,100,20,size.Item1,size.Item2);
                if(part.Width!=size.Item1||part.Height!=size.Item2||part.GetPixel(20,20).Blue>5)
                    throw new Exception("Wrong PDF output at "+size);
            }
            foreach(var size in new[]{(0,1),(16385,1),(1,16385),(6001,4000),(int.MaxValue,1)})
                Expect<ArgumentOutOfRangeException>(()=>pdf.Render(1,1,10,10,size.Item1,size.Item2).Dispose(),"size limit");
            pdf.SelectPage(2);
            Expect<InvalidOperationException>(()=>pdf.Render(0,0,1,1,1,1).Dispose(),"stale preview");
            using var portrait=pdf.Preview(180,240);
            if(portrait.Width!=120||portrait.Height!=240||portrait.GetPixel(40,90).Blue<250||portrait.GetPixel(40,90).Red>5)
                throw new Exception("Wrong portrait preview");
            Console.WriteLine($"Native PDF at {pdf.renderDpi} DPI, {transitions} vector edges, crop size, file lock and invalid input OK");
        }
        pdf.Dispose();
        Expect<ObjectDisposedException>(()=>pdf.Preview(100,100).Dispose(),"disposed document");
        using var exclusive=File.Open(file,FileMode.Open,FileAccess.ReadWrite,FileShare.None);
    }
}
