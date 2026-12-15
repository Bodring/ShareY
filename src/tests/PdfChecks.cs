// Compile alongside PdfSource.cs. Same page and crop geometry as CaptureChecks.swift.
using System;
using System.IO;
using SkiaSharp;

static class PdfChecks {
    static void Main(){
        const string file="halves.pdf";
        using(var stream=new FileStream(file,FileMode.CreateNew,FileAccess.Write))
        using(var doc=SKDocument.CreatePdf(stream)){
            var canvas=doc.BeginPage(160,100);
            canvas.Clear(SKColors.White);
            using var black=new SKPaint{Color=SKColors.Black};
            canvas.DrawRect(0,0,160,50,black);
            doc.EndPage();
            doc.Close();
        }
        using var pdf=PdfSource.Open(file,1);
        using var preview=pdf.Preview(320,200);
        if(preview.Width!=320||preview.Height!=200)throw new Exception("Preview size");
        foreach(int percent in new[]{100,150,200,300,400,600,800}){
            foreach(int y in new[]{10,120}){
                int height=percent*60/100;
                using var image=pdf.Render(10,y,100,60,percent,height);
                byte value=image.GetPixel(2,2).Red;
                if(image.Width!=percent||image.Height!=height||(y==10?value>4:value<251))
                    throw new Exception($"Wrong crop {y} at {percent}%");
            }
        }
        try{using var bad=pdf.Render(310,0,20,10,20,10);throw new Exception("Invalid crop");}
        catch(ArgumentOutOfRangeException){}
        Console.WriteLine("PDF preview, 14 crops and out-of-bounds check passed");
    }
}
