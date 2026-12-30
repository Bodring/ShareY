"""Keep the classic PDF source intact. Swap only its WinRT projection in Preview."""
from pathlib import Path
import shutil

# The native DLL is built in the variant. Never pick up an existing binary
# from the source edition. SkiaSharp still references WinRT.Runtime.dll.
def skip_pdf_component(name):
    return name.casefold() in ('microsoft.windows.sdk.net.dll','previewpdf.dll','sharey.pdf.dll')

def prepare_pdf_capture(src,patch,trim):
    here=Path(__file__).resolve().parent
    for name in ('PreviewPdf.cpp','PdfInput.h','PdfNative.cs'):
        shutil.copy2(here/name,src/name)
    shutil.copy2(here/'TestPdf.cs',src/'tests/TestPdf.cs')
    patch('tests/PdfChecks.cs',('    static void Main(){','    [STAThread] static void Main(){\n        PdfSource.CheckNative();'))
    patch('build.ps1',(' & "$PSScriptRoot/build-gallery.ps1"',r''' clang++ -std=c++17 -O2 -Wall -Wextra -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections '-Wl,--gc-sections' -shared -static -s @pdfVersion PreviewPdf.cpp -lruntimeobject -lshcore -lole32 -luuid -o ..\engine\ShareY.Pdf.dll
 if($LASTEXITCODE){throw 'Native PDF renderer failed to compile'}
 & "$PSScriptRoot/build-gallery.ps1"'''))
    patch('compile-engine.ps1',
          ("'Microsoft.Windows.SDK.NET','WinRT.Runtime',",''),
          (r'"$PSScriptRoot\PdfSource.cs"',r'"$PSScriptRoot\PdfSource.cs" "$PSScriptRoot\PdfNative.cs"'))
    patch('LiteCapture.cs',('                Report("PNG + JPEG OK");',
          '''                if(mode=="--self-test"&&PdfSource.RendererLoaded)throw new IOException("PDF renderer loaded for a screenshot");
                Report("PNG + JPEG OK");'''))

    # Preserve the native picker, crop geometry, DPI retry and Skia bitmap decoder.
    trim('PdfSource.cs','using Windows.Data.Pdf;', '    int previewWidth,previewHeight;',
         '\ninternal sealed partial class PdfSource : IDisposable {\n')
    trim('PdfSource.cs','            input.file=File.OpenRead(', '            input.SelectPage(page);',
         '''            using var file=File.OpenHandle(filename,FileMode.Open,FileAccess.Read,FileShare.Read);
            Check(pdfOpen(file,out input.document,out input.pageCount));
''')
    trim('PdfSource.cs','    void SelectPage(int index)', '    public static PdfSource Pick')
    trim('PdfSource.cs','    SKBitmap RenderPage(Windows.Foundation.Rect source,', '        if(codec==null)',
         '    SKBitmap DecodeFrame(SKCodec codec,bool probe){\n')
    trim('PdfSource.cs','    public void Dispose(){',None,'}\n')
    patch('PdfSource.cs',
          ('input.document.PageCount','input.pageCount'),
          ('if(page==null)','if(document==null||document.IsClosed)'),
          ('var size=page.Size;','var size=pageSize;'),
          ('Windows.Foundation.Rect','Rect'),
          ('''        int x=Math.Max(1,(width*96+renderDpi-49)/renderDpi);
        int y=Math.Max(1,(height*96+renderDpi-49)/renderDpi);
        for(int attempt=0;attempt<2;attempt++){''',
           '''        var (x,y)=RequestSize(source,width,height);
        for(int attempt=0;attempt<3;attempt++){'''),
          ('                if(dx < -1||dy < -1||dx>8||dy>8)break;',
           '''                if(dx < -1||dy < -1||dx>8||dy>8){
                    if(attempt!=0||Math.Max(width,height)>2048)break;
                    (x,y)=RequestSize(source,width,height,true);
                    continue;
                }'''))
