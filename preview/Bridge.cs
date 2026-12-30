using System;
using System.Collections.Generic;
using System.Collections.Specialized;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Forms;


namespace ShareYPreview {
 internal sealed partial class Shell {
    private int changeId;
    private int Value(string key,int fallback=0){
        if(look!=null){
            if(key=="IconPack")return look.Pack;
            if(look.Shown.Number(key,out int n))return n;
            if(key=="HeadingFontIndex")return -1;
            if(key=="RaisedButtons"||key=="FillOnly"||key=="AccentTitles"||key=="PixelStep")return 0;
        }
        return config!=null&&config.TryGetValue(key,out var s)&&int.TryParse(s,out int v)?v:fallback;
    }
    private string Option(string key,string fallback="")=>config!=null&&config.TryGetValue(key,out var s)?s:fallback;
    private void Apply(params (string key,int value)[] pairs)=>WriteChoices(pairs,false);
    private void WriteChoices((string key,int value)[] pairs,bool undo,bool section=false){
        if(pairs.Length<1||pairs.Length>100)throw new InvalidDataException();
        var text=new StringBuilder();
        foreach(var pair in pairs){
            if(pair.key.Length<1||pair.key.Length>32||pair.key.Any(c=>!(c>='A'&&c<='Z'||c>='a'&&c<='z'||c>='0'&&c<='9')))
                throw new InvalidDataException();
            text.Append(pair.key).Append('=').Append(pair.value).Append('\n');
        }
        if(!Program.Send(Op.Apply,++changeId,text:text.ToString()))throw new IOException();
        TrackEdit(changeId,pairs,undo,section);
    }
    private void Preset(int slot,int mask,string title=""){
        if(slot<0||slot>2||mask < -2||mask>511||title.Length>24||title.Any(char.IsControl))throw new InvalidDataException();
        if(!Program.Send(Op.Profile,slot,mask,text:title))throw new IOException();
    }
    private void Validate(MediaFile f){
        if(f==null||catalog.Find(f.Id)!=f||!f.SameFile()){RequestScan();throw new FileNotFoundException();}
    }
    private void Edit(MediaFile f,bool ocr=false,ImageTool tool=ImageTool.Markup){
        if(f is ClipboardImage){
            if(ocr)Guard(()=>ReadMemory(f.Id));else Guard(()=>EditMemory(f.Id,tool));
            return;
        }
        Validate(f);
        if(f.Type!=null)throw new InvalidDataException();
        if(ocr){
            if(!Program.Send(Op.Ocr,text:f.Path))throw new IOException();
        }else{
            // Pin the already validated file, even if its path is reused
            // before the editor has created its first window.
            using(var lease=NativeImage.OpenImage(f))
                if(!PV_EditFile(lease.SafeFileHandle,tool,historyEnabled?f.Id:0,historyEnabled?f.Version:0))throw new ApplicationException("Не удалось открыть файл в редакторе.");
        }
    }
    private async void Guard(Func<Task> operation){
        try{await operation();}
        catch(Exception ex){Restore();Problem(ex);}
    }
    private void Problem(Exception ex){
        Program.Log(ex);
        Warn(T(ex is ApplicationException?ex.Message:ex is FileNotFoundException?"Файл изменён или перемещён.":
             ex is UnauthorizedAccessException?"Нет доступа к файлу или папке.":"Не удалось выполнить действие."));
    }
    private static void CopyBitmap(Bitmap bitmap){
        // CF_BITMAP/DIB for desktop programs and PNG for alpha-aware editors.
        using(var png=new MemoryStream()){
            bitmap.Save(png,ImageFormat.Png);png.Position=0;
            var data=new DataObject();data.SetImage(bitmap);
            data.SetData("PNG",false,png);
            Clipboard.SetDataObject(data,true,6,45);
        }
    }
    private static Bitmap ReadBitmap(MediaFile f){
        if(f.Type!=null||f.Width*(long)f.Height>100000000)throw new ApplicationException("Откройте этот файл в редакторе.");
        return NativeImage.Read(f,f.Width,f.Height);
    }
    private async Task CopyFile(MediaFile f){
        Validate(f);
        if(Program.Quiet)return;
        if(f.Type!=null){
            var paths=new StringCollection{f.Path};Clipboard.SetFileDropList(paths);
            Notice(T("Файл скопирован"));return;
        }
        using(var bitmap=await Task.Run(()=>ReadBitmap(f))){
            if(closing)return;
            CopyBitmap(bitmap);
        }
        TrackClipboard(GetClipboardSequenceNumber(),f.Path);
        Notice(T("Скопировано"));
    }
    private static ProcessStartInfo ExploreSelection(string path){
        if(string.IsNullOrEmpty(path)||path.IndexOfAny(new[]{'"','\r','\n'})>=0||!Path.IsPathRooted(path))throw new InvalidDataException();
        return new ProcessStartInfo(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"explorer.exe"),
            "/select,\""+path+"\""){UseShellExecute=false};
    }
    private void Reveal(MediaFile f){
        if(!f.SameFile())throw new FileNotFoundException();
        var target=ExploreSelection(f.Path);
#if PREVIEW_TEST
        if(Program.Quiet){testRevealed=f.Path;testLaunch=target;return;}
#endif
        Process.Start(target)?.Dispose();
    }
 }
}
