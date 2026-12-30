using System;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using SkiaSharp;

// Load the built worker in an isolated context. No live screen DLL, clipboard or tray.
static class TestWindow {
    [DllImport("ScreenCapture.dll")] static extern int qaGeometry();
    [DllImport("ScreenCapture.dll")] static extern void qaBegin(int mode);
    [DllImport("ScreenCapture.dll")] static extern int qaResult();
    [DllImport("user32.dll")] static extern uint GetGuiResources(IntPtr process,int kind);
    [DllImport("user32.dll",CharSet=CharSet.Unicode,ExactSpelling=true)]
    static extern IntPtr CreateWindowExW(uint ex,string cls,string title,uint style,int x,int y,int w,int h,
        IntPtr owner,IntPtr menu,IntPtr instance,IntPtr param);
    [DllImport("user32.dll")] static extern bool DestroyWindow(IntPtr window);
    static void Require(bool ok,string text){if(!ok)throw new Exception(text);}
    static void CheckProcessName(MethodInfo getName){
        string Read(IntPtr window)=>(string)getName.Invoke(null,new object[]{window});
        Require(Read(IntPtr.Zero)==null,"Missing handle has a process name");
        foreach(string title in new[]{"Fixture","   ",""}){
            var zero=IntPtr.Zero;
            var w=CreateWindowExW(0,"STATIC",title,0x80000000,20,20,160,90,zero,zero,zero,zero);
            Require(w!=zero,"Cannot create a hidden window");
            try{
                string expected=string.IsNullOrWhiteSpace(title)?null:Path.GetFileNameWithoutExtension(Assembly.GetExecutingAssembly().Location);
                var actual=Read(w);
                Require(actual==expected,$"Capture filename process '{actual}' instead of '{expected}'");
            }finally{DestroyWindow(w);}
            Require(Read(w)==null,"Expired handle has a process name");
        }
    }
    static int Main(){
        using var log=new StreamWriter("window-test.log"){AutoFlush=true};
        try{
            log.WriteLine($"Geometry: {qaGeometry()} boxes, hidden and stale window handles OK");
            var worker=Assembly.Load(File.ReadAllBytes("worker.bin"));
            foreach(var assembly in worker.GetReferencedAssemblies())
                Require(!assembly.Name.StartsWith("ShareX.")&&!assembly.Name.StartsWith("Avalonia."),"Legacy capture dependency");
            const BindingFlags flags=BindingFlags.NonPublic|BindingFlags.Static;
            var entry=worker.GetType("LiteCapture",true);
            entry.GetField("root",flags).SetValue(null,Environment.CurrentDirectory);
            CheckProcessName(entry.GetMethod("ProcessName",flags));
            log.WriteLine("Window process names, blank titles and invalid handles OK");
            var camera=entry.GetMethod("Camera",flags).Invoke(null,null);
            var capture=camera.GetType().GetMethod("CaptureWindow");
            SKBitmap Grab()=>(SKBitmap)capture.Invoke(camera,new object[]{new IntPtr(-793)});
            int count=0,invalid=0;
            uint baseline=0;
            for(int repeat=0;repeat<4;repeat++){
                for(int mask=0;mask<8;mask++){
                    int cursor=mask&1,shadow=(mask>>1)&1,hdr=(mask>>2)&1;
                    File.WriteAllText("settings.ini",$"[Lite]\r\nCursor={cursor}\r\nShadow={shadow}\r\nHDR={hdr}\r\nHDRForce=1\r\n");
                    qaBegin(0);
                    using(var bitmap=Grab()){
                        Require(qaResult()==21+cursor+4*hdr,"Wrong path or window revalidation");
                        Require(bitmap.Width==73&&bitmap.Height==48,"Window leaked outside its frame");
                        for(int y=0;y<bitmap.Height;y++)for(int x=0;x<bitmap.Width;x++){
                            int alpha=(x*23+y*11)%256;
                            var expected=cursor==1&&x>=6&&x<38&&y<28?SKColors.White:new SKColor((byte)alpha,(byte)y,(byte)(255-alpha));
                            Require(bitmap.GetPixel(x,y)==expected,"Wrong composite or clipped cursor");
                            count++;
                        }
                    }
                    for(int failure=1;failure<=7;failure++){
                        qaBegin(failure);
                        try{using var unexpected=Grab();throw new Exception("Invalid capture accepted: "+failure);}
                        catch(TargetInvocationException e) when(e.InnerException is IOException){invalid++;}
                        Require(qaResult()==(failure==1?10:(failure<=4?21:11)+cursor+4*hdr),"Unexpected capture after window failure");
                    }
                }
                uint objects=GetGuiResources(new IntPtr(-1),0);
                if(repeat==0)baseline=objects;
                Require(objects==baseline,"GDI resources leaked");
            }
            log.WriteLine($"Checked {count} composited pixels, all cursor/shadow/HDR settings, {invalid} failures and stable GDI resources");
            return 0;
        }catch(Exception error){log.WriteLine(error);return 1;}
    }
}
