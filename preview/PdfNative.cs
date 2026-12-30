using System;
using System.IO;
using System.Runtime.InteropServices;
using SkiaSharp;

internal sealed partial class PdfSource {
    const string Library="PreviewPdf.dll";
    sealed class PdfHandle:SafeHandle {
        public PdfHandle():base(IntPtr.Zero,true){}
        public override bool IsInvalid=>handle==IntPtr.Zero;
        protected override bool ReleaseHandle(){pdfClose(handle);return true;}
    }
    [StructLayout(LayoutKind.Sequential)]
    struct Dimensions {
        float width,height;
        internal double Width=>width;
        internal double Height=>height;
    }
    [StructLayout(LayoutKind.Sequential)]
    readonly struct Rect {
        readonly float x,y,w,h;
        internal Rect(double left,double top,double width,double height){
            x=(float)left;y=(float)top;w=(float)width;h=(float)height;
        }
    }
    delegate void Decode(IntPtr data,int size);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,ExactSpelling=true)]
    static extern IntPtr GetModuleHandleW(string module);
    internal static bool RendererLoaded=>GetModuleHandleW(Library)!=IntPtr.Zero;
    [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
    [DllImport(Library,ExactSpelling=true)]
    static extern int pdfOpen(Microsoft.Win32.SafeHandles.SafeFileHandle file,out PdfHandle handle,out uint pageCount);
    [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
    [DllImport(Library,ExactSpelling=true)]
    static extern int pdfSelect(PdfHandle handle,uint page,out Dimensions size);
    [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
    [DllImport(Library,ExactSpelling=true)]
    static extern int pdfRender(PdfHandle handle,in Rect source,int width,int height,Decode read);
    [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
    [DllImport(Library,ExactSpelling=true)]
    static extern void pdfClose(IntPtr handle);
    PdfHandle document;
    uint pageCount;
    Dimensions pageSize;
    static void Check(int code){
        if(code<0)Marshal.ThrowExceptionForHR(code,new IntPtr(-1));
    }
    int calibrated;
    (int x,int y) RequestSize(Rect source,int width,int height,bool precise=false){
        int basis=96,pixels=renderDpi;
        if(precise||Math.Max(width,height)>2048){
            // 96 DIPs alone cannot represent e.g. 140% exactly. A narrow strip
            // measures integer percentages and standard DPI increments.
            basis=renderDpi<=576?2400:1200;
            if(calibrated==0){
                using var strip=RenderPage(source,basis,24,false);
                if(strip.Width<basis||strip.Width>basis*8)throw new InvalidDataException("Invalid PDF render density.");
                calibrated=strip.Width;
            }
            pixels=calibrated;
        }
        int Convert(int n)=>Math.Max(1,(n*basis+pixels-basis/2-1)/pixels);
        return (Convert(width),Convert(height));
    }
    void SelectPage(int index){
        if(index<1||index>pageCount)throw new ArgumentOutOfRangeException(nameof(index));
        Check(pdfSelect(document,(uint)index,out pageSize));
        previewWidth=previewHeight=0;
    }
    SKBitmap RenderPage(Rect source,int width,int height,bool probe){
        SKBitmap result=null;
        Exception failure=null;
        int code=pdfRender(document,in source,width,height,(p,len)=>{
            try{
                // The native stream owns the BMP until this synchronous callback returns.
                using var data=SKData.Create(p,len,static(_,_)=>{});
                using var codec=SKCodec.Create(data);
                result=DecodeFrame(codec,probe);
            }catch(Exception error){failure=error;}
        });
        if(failure!=null)throw failure;
        Check(code);
        return result;
    }
    public void Dispose()=>document?.Dispose();
}
