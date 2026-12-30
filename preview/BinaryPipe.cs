using System;
using System.Diagnostics;
using System.IO;
using System.Text;

// Shared by the desktop shell and the optional .NET Framework 4.8 worker.
// Never use text-mode stdio for graphics, headers or request records.
internal static class BinaryPipe {
    // Framework starts redirected stdin with an auto-flushed StreamWriter;
    // its preamble would corrupt a binary header before the first write.
    // In a worker with BOM-enabled input, use the framework's managed-only
    // console Unicode mode. It leaves the OS console code page untouched.
    // No text is written to this writer: all payloads use its BaseStream.
    // Browser stdin has already been opened as a separate binary stream.
    internal static void Prepare(){
        if(Console.InputEncoding.GetPreamble().Length!=0)
            Console.InputEncoding=new UnicodeEncoding(false,false,true);
        if(Console.InputEncoding.GetPreamble().Length!=0)
            throw new IOException("Cannot guarantee a byte-exact standard input pipe.");
    }
    internal static Process Start(ProcessStartInfo settings){
        if(settings.UseShellExecute||!settings.RedirectStandardInput)
            throw new ArgumentException(nameof(settings));
        Prepare();
        return Process.Start(settings)??throw new IOException("Could not start a binary worker.");
    }
}
