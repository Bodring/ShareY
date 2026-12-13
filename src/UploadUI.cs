// The native settings page owns the UI. A short-lived process reads one
// inherited anonymous section. Saved credentials never return to the page.
using System;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;

internal static partial class Upload {
    [DllImport("kernel32.dll",EntryPoint="MapViewOfFile")]
    static extern IntPtr Map(IntPtr h,uint access,uint high,uint low,UIntPtr size);
    [DllImport("kernel32.dll",EntryPoint="UnmapViewOfFile")]
    static extern bool Unmap(IntPtr view);
    static bool HasFailed(string id){
        if(!Directory.Exists(Jobs))return false;
        foreach(string job in Directory.EnumerateFiles(Jobs,"*.failed")){
            try{using var r=Open(job,2);if(r.ReadString()==id)return true;}catch{}
        }
        return false;
    }
    static void Retry(string id){
        var d=Load();if(d.Id!=id||d.Mode==0)return;
        foreach(string job in Directory.EnumerateFiles(Jobs,"*.failed")){
            using var r=Open(job,2);
            if(r.ReadString()==id)File.Move(job,Path.ChangeExtension(job,"job"));
        }
        Result(2);Start();
    }
    static void TestDestination(Destination d){
        using var image=new Bitmap(100,56);
        using(var g=Graphics.FromImage(image)){
            g.Clear(Color.FromArgb(24,26,32));g.DrawString("ShareY",SystemFonts.DefaultFont,Brushes.LightSkyBlue,24,19);
        }
        using var data=new MemoryStream();image.Save(data,System.Drawing.Imaging.ImageFormat.Png);data.Position=0;
        using var client=Client();
        Send(d,data,"ShareY-test.png",client,CancellationToken.None).GetAwaiter().GetResult();
    }
    // See StorageExchange in StorageUI.h. No password on the command line,
    // in logs, error strings or the clipboard.
    public static unsafe int Settings(string[] args){
        if(args.Length!=2||!long.TryParse(args[1],out long handle)||handle<=0)return 9;
        var view=Map((IntPtr)handle,2,0,0,(UIntPtr)16384);
        if(view==IntPtr.Zero)return 9;
        int* p=(int*)view;
        char* address=(char*)(p+5),user=address+2049,secret=user+257;
        try{
            int action=p[0];
            if(action==4){File.Delete(Config);Result(0);return 0;}
            var old=File.Exists(Config)?Load():new Destination();
            if(action==1){
                p[1]=old.Mode;p[2]=old.Kind;
                p[3]=(old.Kind!=Rclone&&old.Secret.Length>0?1:0)|(HasFailed(old.Id)?2:0)|(Directory.Exists(Pending)?4:0)|(File.Exists(Config)?8:0);
                old.Address.AsSpan().CopyTo(new Span<char>(address,2049));
                old.User.AsSpan().CopyTo(new Span<char>(user,257));
                if(File.Exists(Status)&&int.TryParse(File.ReadAllText(Status),out int last))p[4]=last;
                return 0;
            }
            if(action==5){if(old.Mode==0)return 9;Retry(old.Id);return 0;}
            if(action!=2&&action!=3)return 9;
            if(p[1]==0&&action==2){
                if(old.Address.Length!=0){old.Mode=0;Save(old);}
                return 0;
            }
            if(p[1]<1||p[1]>2||address[2048]!=0||user[256]!=0||secret[4096]!=0)return 9;
            var d=new Destination{Mode=(byte)p[1],Kind=p[2],Address=new string(address).Trim(),
                User=new string(user).Trim(),Secret=new string(secret)};
            if(d.Address==old.Address&&d.User==old.User&&d.Kind==old.Kind){
                d.Id=old.Id;
                if(d.Secret==""&&(p[3]&1)!=0)d.Secret=old.Secret;
            }
            d.Validate();
            if(d.Kind==Rclone)d.Secret=BinaryId(d.User);
            if(FolderKind(d.Kind)&&Path.TrimEndingDirectorySeparator(Path.GetFullPath(d.Address)).Equals(Pending,StringComparison.OrdinalIgnoreCase))return 11;
            if(action==2)Save(d);else TestDestination(d);
            return 0;
        }catch(FormatException){return 11;}catch(ArgumentException){return 11;}
        catch(Exception ex){return Error(ex);}
        finally{new Span<char>(secret,4097).Clear();Unmap(view);}
    }
}