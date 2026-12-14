using System;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;
using SkiaSharp;

internal static partial class LiteCapture {
    // Keep these identifiers in sync with Commands.h, CaptureLabels.h and quick.h.
    const int MonitorChoice=118,MultiRegion=119,ScrollRegion=120,LastOcr=1000,RepeatRegion=1001;
    const int NextRegion=Done+1,ShotSaved=Done+2,CheckLayout=Done+3;
    const int FileOffset=84,PathCapacity=260;

    static string CaptureText(string ru,string en,string de,string es,string fr,string zh)=>
        Pref("Language","ru") switch {"ru"=>ru,"de"=>de,"es"=>es,"fr"=>fr,"zh-CN"=>zh,_=>en};
    static void ReportSavedShot(string path){
        if(testing||shared==IntPtr.Zero||path.Length>=PathCapacity)return;
        var chars=(path+"\0").ToCharArray();
        Marshal.Copy(chars,0,IntPtr.Add(shared,FileOffset),chars.Length);
        Notify(ShotSaved);
    }
    static string LatestPath(){
        string path=Marshal.PtrToStringUni(IntPtr.Add(shared,FileOffset),PathCapacity).Split('\0')[0];
        if(path.Length==0&&Flag("ShowRecent")){
            var index=new FileInfo(Path.Combine(root,"recent-files.txt"));
            if(index.Exists&&index.Length<=4096){
                using var lines=new StreamReader(index.FullName,System.Text.Encoding.Unicode);
                path=lines.ReadLine()??path;
            }
        }
        if(!Path.IsPathFullyQualified(path)||!File.Exists(path)||
           Path.GetExtension(path).ToLowerInvariant() is not (".png" or ".jpeg" or ".jpg"))
            throw new IOException(CaptureText("Сначала сохраните снимок на диск.","Save a screenshot to disk first.",
                "Speichern Sie zuerst eine Aufnahme.","Primero guarda una captura.","Enregistrez d’abord une capture.","请先保存截图。"));
        return path;
    }
    static Rectangle SessionArea(){
        var desktop=new Rectangle(ReadInt(32),ReadInt(36),ReadInt(40),ReadInt(44));
        int x=ReadInt(48),y=ReadInt(52),w=ReadInt(56),h=ReadInt(60);
        if(x<0||y<0||w<1||h<1||x>desktop.Width-w||y>desktop.Height-h)
            throw new IOException("Не удалось выделить область.");
        return new Rectangle(checked(desktop.Left+x),checked(desktop.Top+y),w,h);
    }
    static void VerifyLayout(){
        var expected=new Rectangle(ReadInt(32),ReadInt(36),ReadInt(40),ReadInt(44));
        if(Notify(CheckLayout)!=1||HdrCamera.DesktopBounds(expected)!=expected)
            throw new IOException("Во время выделения изменилась конфигурация дисплеев. Повторите снимок.");
    }
    static SKBitmap GrabArea(bool hidePointer){
        if(testing)throw new InvalidOperationException("No live capture in tests");
        VerifyLayout();
        var area=SessionArea();
        var frame=Camera().CaptureArea(area,hidePointer);
        try{
            VerifyLayout();
            if(frame==null||frame.Width!=area.Width||frame.Height!=area.Height)
                throw new IOException("Не удалось получить кадр.");
            return frame;
        }catch{frame?.Dispose();throw;}
    }
}
