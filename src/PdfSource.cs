// Local vector input. The preview defines only the coordinate system.
// Every saved crop comes from a fresh Windows PDF render of the original.
using System;
using System.IO;
using System.Windows.Forms;
using SkiaSharp;
using Windows.Data.Pdf;
using Windows.Graphics.Imaging;
using Windows.Storage.Streams;

internal sealed class PdfSource : IDisposable {
    IRandomAccessStream file;
    PdfDocument document;
    PdfPage page;
    int previewWidth,previewHeight;

    PdfSource() {}

    public static PdfSource Open(string filename,int page){
        if(page<1)throw new ArgumentOutOfRangeException(nameof(page));
        var input=new PdfSource();
        try{
            // Keep the read-only stream open through preview and export so a
            // change to the path cannot silently replace the selected page.
            input.file=File.OpenRead(filename).AsRandomAccessStream();
            input.document=PdfDocument.LoadFromStreamAsync(input.file).AsTask().GetAwaiter().GetResult();
            input.SelectPage(page);
            return input;
        }catch{input.Dispose();throw;}
    }
    void SelectPage(int index){
        if(index<1||index>document.PageCount)throw new ArgumentOutOfRangeException(nameof(index));
        page?.Dispose();
        page=document.GetPage((uint)(index-1));
        previewWidth=previewHeight=0;
    }
    public static PdfSource Pick(bool ru=true){
        using var picker=new OpenFileDialog {
            Title=ru?"ShareY — Выберите документ":"ShareY — Select a document",
            Filter="PDF (*.pdf)|*.pdf",CheckFileExists=true,RestoreDirectory=true
        };
        if(picker.ShowDialog()!=DialogResult.OK)return null;
        var input=Open(picker.FileName,1);
        try{
            uint pages=input.document.PageCount;
            if(pages>1){
                using var dialog=new Form {
                    Text="ShareY · PDF",FormBorderStyle=FormBorderStyle.FixedDialog,
                    StartPosition=FormStartPosition.CenterScreen,MaximizeBox=false,MinimizeBox=false,
                    ShowIcon=false,AutoSize=true,AutoSizeMode=AutoSizeMode.GrowAndShrink,
                    AutoScaleMode=AutoScaleMode.Dpi,Padding=new Padding(12)
                };
                var table=new TableLayoutPanel {AutoSize=true,ColumnCount=2,RowCount=2,Dock=DockStyle.Fill};
                dialog.Controls.Add(table);
                var number=new NumericUpDown {Minimum=1,Maximum=pages,Value=1,TabIndex=0,Width=106};
                var ok=new Button {Text=ru?"Открыть":"Open",AutoSize=true,DialogResult=DialogResult.OK,TabIndex=1};
                var cancel=new Button {Text=ru?"Отмена":"Cancel",AutoSize=true,DialogResult=DialogResult.Cancel,TabIndex=2};
                table.Controls.Add(new Label{Text=ru?$"Страница (1–{pages})":$"Page (1–{pages})",
                    AutoSize=true,Anchor=AnchorStyles.Left},0,0);
                table.Controls.Add(number,1,0);
                table.Controls.Add(ok,0,1);
                table.Controls.Add(cancel,1,1);
                dialog.AcceptButton=ok;dialog.CancelButton=cancel;
                dialog.Shown+=(s,e)=>{number.Focus();number.Select(0,number.Text.Length);};
                if(dialog.ShowDialog()!=DialogResult.OK){input.Dispose();return null;}
                if(number.Value!=1)input.SelectPage((int)number.Value);
            }
            return input;
        }catch{input.Dispose();throw;}
    }
    public SKBitmap Preview(int maxWidth,int maxHeight){
        if(page==null)throw new ObjectDisposedException(nameof(PdfSource));
        if(maxWidth<1||maxHeight<1)throw new ArgumentOutOfRangeException();
        var size=page.Size;
        if(!(size.Width>0&&size.Height>0))throw new InvalidDataException("Invalid PDF page size.");
        double fit=Math.Min(maxWidth/size.Width,maxHeight/size.Height);
        int width=Math.Clamp((int)Math.Round(size.Width*fit),1,maxWidth);
        int height=Math.Clamp((int)Math.Round(size.Height*fit),1,maxHeight);
        var preview=Draw(new Windows.Foundation.Rect(0,0,size.Width,size.Height),width,height);
        previewWidth=width;previewHeight=height;
        return preview;
    }
    public SKBitmap Render(int x,int y,int w,int h,int width,int height){
        if(page==null)throw new ObjectDisposedException(nameof(PdfSource));
        if(previewWidth<1||previewHeight<1)throw new InvalidOperationException("PDF preview required.");
        if(x<0||y<0||w<1||h<1||w>previewWidth-x||h>previewHeight-y)throw new ArgumentOutOfRangeException();
        var size=page.Size;
        double sx=size.Width/previewWidth,sy=size.Height/previewHeight;
        return Draw(new Windows.Foundation.Rect(x*sx,y*sy,w*sx,h*sy),width,height);
    }
    // Some Windows PDF renderers apply desktop scaling to DestinationWidth
    // and DestinationHeight. Measure the renderer, not the picker monitor.
    int renderDpi;
    SKBitmap RenderPage(Windows.Foundation.Rect source,int width,int height,bool probe){
        using var output=new InMemoryRandomAccessStream();
        var settings=new PdfPageRenderOptions {
            SourceRect=source,DestinationWidth=(uint)width,DestinationHeight=(uint)height,
            BitmapEncoderId=BitmapEncoder.BmpEncoderId
        };
        page.RenderToStreamAsync(output,settings).AsTask().GetAwaiter().GetResult();
        output.Seek(0);
        using var stream=output.AsStreamForRead();
        using var codec=SKCodec.Create(stream);
        if(codec==null)throw new InvalidDataException("Invalid PDF bitmap.");
        int w=codec.Info.Width,h=codec.Info.Height;
        if(probe){
            if(w!=h||w<96||w>768)throw new InvalidDataException("Invalid PDF render density.");
            renderDpi=w;
            return null;
        }
        if(w<1||h<1||w>16392||h>16392||(long)w*h>24200000)
            throw new InvalidDataException("PDF render size mismatch.");
        var bitmap=new SKBitmap(new SKImageInfo(w,h,SKColorType.Bgra8888,SKAlphaType.Opaque));
        try{
            if(codec.GetPixels(bitmap.Info,bitmap.GetPixels())!=SKCodecResult.Success)
                throw new InvalidDataException("PDF render incomplete.");
            return bitmap;
        }catch{bitmap.Dispose();throw;}
    }
    SKBitmap Draw(Windows.Foundation.Rect source,int width,int height){
        if(width<1||height<1||width>16384||height>16384||(long)width*height>24000000)
            throw new ArgumentOutOfRangeException("PDF render size");
        if(renderDpi==0)RenderPage(source,96,96,true);
        // Request the smallest native raster covering the selection. Fractional
        // desktop scales can skip pixel counts or round a half-pixel down.
        int x=Math.Max(1,(width*96+renderDpi-49)/renderDpi);
        int y=Math.Max(1,(height*96+renderDpi-49)/renderDpi);
        for(int attempt=0;attempt<2;attempt++){
            var frame=RenderPage(source,x,y,false);
            if(frame.Width==width&&frame.Height==height)return frame;
            using(frame){
                int dx=frame.Width-width,dy=frame.Height-height;
                if(dx < -1||dy < -1||dx>8||dy>8)break;
                if(dx<0||dy<0){
                    if(dx<0)x++;
                    if(dy<0)y++;
                    continue;
                }
                // Only reduce a fresh, slightly oversized render of the exact
                // source rectangle. Never enlarge a preview or a short frame.
                var result=frame.Resize(new SKImageInfo(width,height,SKColorType.Bgra8888,SKAlphaType.Opaque),
                    new SKSamplingOptions(SKFilterMode.Linear));
                return result??throw new InvalidDataException("PDF pixel alignment failed.");
            }
        }
        throw new InvalidDataException("PDF render size mismatch.");
    }
    public void Dispose(){
        page?.Dispose();page=null;
        document=null;
        file?.Dispose();file=null;
    }
}
