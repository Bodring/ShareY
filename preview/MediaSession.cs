using System;
using System.Drawing;
using System.IO;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Only the optional playback process loads platform media components.
    // A direct launch with a pathname is not an entry point. Transfer one
    // bounded request over a private input pipe, and check identity twice.
    private readonly Dictionary<long,Process> players=new Dictionary<long,Process>();
    private const int MediaProtocol=0x334D5953;
    [DllImport("kernel32.dll")]private static extern IntPtr GetStdHandle(int kind);
    [DllImport("kernel32.dll")]private static extern uint GetFileType(IntPtr handle);
    private Process StartMedia(MediaFile file){
        string option="--media-pipe";
#if PREVIEW_TEST
        if(Program.Quiet)option="--media-fixture";
#endif
        var info=new ProcessStartInfo(Application.ExecutablePath,option){UseShellExecute=false,CreateNoWindow=true,
            WorkingDirectory=Program.Home,RedirectStandardInput=true,RedirectStandardOutput=Program.Quiet,
            WindowStyle=Program.Quiet?ProcessWindowStyle.Hidden:ProcessWindowStyle.Normal};
        var p=BinaryPipe.Start(info);
        try{
            using(var send=new BinaryWriter(p.StandardInput.BaseStream,Encoding.Unicode)){
                void PathField(string name){
                    if(string.IsNullOrEmpty(name)||name.Length>259)throw new InvalidDataException();
                    send.Write((ushort)name.Length);send.Write(Encoding.Unicode.GetBytes(name));
                }
                send.Write(MediaProtocol);send.Write(file.Id);send.Write(file.Length);send.Write(file.Version);
                PathField(file.Root);PathField(file.Path);send.Write(language);send.Write(requestedZoom);
                var screen=Screen.FromControl(this).WorkingArea;
                send.Write(screen.Left+screen.Width/2);send.Write(screen.Top+screen.Height/2);
                // Font files stay local to the trusted profile. Never accept
                // a pathname supplied by the other process.
                void Typeface(PrivateTypeface face,int fallback){
                    send.Write(face?.Index??fallback);
                    send.Write(face?.Digest!=null);
                    if(face?.Digest!=null)send.Write(Encoding.ASCII.GetBytes(face.Digest));
                }
                Typeface(typeface,11);Typeface(headingFace,-1);
                // Include the same validated draft as the parent (including unsaved trials).
                var metrics=Encoding.UTF8.GetBytes(c.Metrics.Export());
                if(metrics.Length>4096)throw new InvalidDataException();
                send.Write((ushort)metrics.Length);send.Write(metrics);
                foreach(var color in new[]{c.frame,c.paper,c.ink,c.sub,c.accent,c.onAccent,c.button,c.line,c.active,c.field,c.muted})send.Write(color.ToArgb());
            }
            return p;
        }catch{p.Dispose();throw;}
    }
    private void Play(MediaFile file){
        Validate(file);
        if(players.TryGetValue(file.Id,out var previous)){
            if(!previous.HasExited){
                previous.Refresh();
                if(previous.MainWindowHandle!=IntPtr.Zero)SetForegroundWindow(previous.MainWindowHandle);
                return;
            }
            previous.Dispose();players.Remove(file.Id);
        }
        var p=StartMedia(file);players.Add(file.Id,p);
        p.Exited+=(s,e)=>{
            if(closing||!IsHandleCreated)return;
            try{BeginInvoke(new Action(()=>{
                if(closing||!players.TryGetValue(file.Id,out var live)||live!=p)return;
                players.Remove(file.Id);
                int code=p.ExitCode;p.Dispose();
                if(code!=0)Notice(T("Не удалось открыть запись."));
                if(ready&&historyEnabled)RequestScan();
            }));}catch(InvalidOperationException){}
        };
        p.EnableRaisingEvents=true;
    }
    private sealed class PlaybackRequest {
        internal MediaFile File;
        internal Palette Colors;
        internal int Language,Zoom;
        internal int Body,Title;
        internal string BodyHash,TitleHash;
        internal Point Center;
        internal static PlaybackRequest Read(){
            using(var r=new BinaryReader(Console.OpenStandardInput(),Encoding.Unicode)){
                string PathField(){
                    int n=r.ReadUInt16();
                    if(n==0||n>=260)throw new InvalidDataException();
                    var b=r.ReadBytes(n*2);
                    if(b.Length!=n*2)throw new EndOfStreamException();
                    return Encoding.Unicode.GetString(b);
                }
                if(r.ReadInt32()!=MediaProtocol)throw new InvalidDataException();
                var file=new MediaFile{Id=r.ReadInt64(),Length=r.ReadInt64(),Version=r.ReadInt64(),Root=PathField(),Path=PathField()};
                string ext=Path.GetExtension(file.Path).ToLowerInvariant();
                if((ext!=".mp4"&&ext!=".gif")||file.Id<=0||file.Length<26||
                    !GalleryProfile.LocalDirectory(file.Root)||!file.Path.StartsWith(file.Root.TrimEnd('\\')+"\\",StringComparison.OrdinalIgnoreCase)||
                    file.Path.IndexOf(':',2)>=0||file.Path!=Path.GetFullPath(file.Path))throw new InvalidDataException();
#if PREVIEW_TEST
                if(Program.Quiet&&!file.Root.StartsWith(Program.Profile+"\\",StringComparison.OrdinalIgnoreCase))throw new InvalidDataException();
#endif
                file.Type=ext==".mp4"?"mp4":"gif";file.Mime=ext==".mp4"?"video/mp4":"image/gif";
                using(var stream=file.Open(FileShare.Read))file.ReadHeader(stream);
                if(file.Width<1||file.Height<1||(long)file.Width*file.Height>NativeImage.MaximumPixels)throw new InvalidDataException();
                var data=new PlaybackRequest{File=file,Language=r.ReadInt32(),Zoom=r.ReadInt32(),Center=new Point(r.ReadInt32(),r.ReadInt32())};
                if(data.Language<0||data.Language>5||data.Zoom<75||data.Zoom>200)throw new InvalidDataException();
                void Typeface(bool optional,out int index,out string digest){
                    index=r.ReadInt32();
                    digest=r.ReadBoolean()?Encoding.ASCII.GetString(r.ReadBytes(64)):null;
                    if(digest!=null){
                        if(digest.Length!=64||!digest.All(Uri.IsHexDigit))throw new InvalidDataException();
                        index=0;
                    }else if(index<(optional?-1:0)||index>=familyNames.Length)throw new InvalidDataException();
                }
                Typeface(false,out data.Body,out data.BodyHash);
                Typeface(true,out data.Title,out data.TitleHash);
                int count=r.ReadUInt16();
                if(count==0||count>4096)throw new InvalidDataException();
                var bytes=r.ReadBytes(count);
                if(bytes.Length!=count)throw new EndOfStreamException();
                var metrics=InterfaceValues.Parse(new UTF8Encoding(false,true).GetString(bytes));
                Color ReadColor()=>Color.FromArgb(unchecked((int)0xff000000)|r.ReadInt32());
                var frame=ReadColor();var paper=ReadColor();var ink=ReadColor();var sub=ReadColor();var accent=ReadColor();
                data.Colors=new Palette(frame,ink,accent,paper.GetBrightness()>.5,false){
                    frame=frame,paper=paper,ink=ink,sub=sub,accent=accent,onAccent=ReadColor(),button=ReadColor(),
                    line=ReadColor(),active=ReadColor(),field=ReadColor(),muted=ReadColor(),Metrics=metrics};
                // Derive the timeline from the transmitted surface, not from
                // the temporary paper computed for the window frame above.
                data.Colors.ResolveControls();
                return data;
            }
        }
    }
    internal static int MediaMain(){
        if(GetFileType(GetStdHandle(-10))!=3)return 2;
        try{
            var reading=Task.Run(()=>PlaybackRequest.Read());
            if(!reading.Wait(5000))return 3;
            var data=reading.Result;
            using(var lease=data.File.Open(FileShare.Read))
            using(var body=new PrivateTypeface(data.Body,FontPath(data.BodyHash),data.BodyHash))
            using(var heading=data.Title<0?null:new PrivateTypeface(data.Title,FontPath(data.TitleHash),data.TitleHash))
            using(var window=new MovieWindow(data,body,heading??body)){
                Application.Run(window);
                return window.Result;
            }
        }catch(Exception e){
#if PREVIEW_TEST
            if(Program.Quiet)Console.WriteLine(e.ToString());
#endif
            return e is FileNotFoundException?4:5;
        }
    }
 }
}
