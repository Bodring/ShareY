using System;
using System.IO;
using System.Text;
using System.Drawing;
using System.Drawing.Imaging;
using System.Threading.Tasks;
using System.Linq;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
#if PREVIEW_TEST
    private string qaDocument,qaInsert;
    private byte[] qaPaste;
#endif
    private string ChooseArtFile(bool project){
#if PREVIEW_TEST
        if(Program.Quiet)return project?qaDocument:qaInsert;
#endif
        using(FileDialog dialog=project?(FileDialog)new SaveFileDialog{Title="Сохранить проект с исходником и слоями",FileName="ShareY "+DateTime.Now.ToString("yyyy-MM-dd HH-mm-ss")+".sharey",
            Filter="Проект ShareY (*.sharey)|*.sharey",AddExtension=true,DefaultExt="sharey",OverwritePrompt=true}:
            new OpenFileDialog{Title="Вставить изображение в разметку",Filter="Изображения (*.png, *.jpg, *.jpeg)|*.png;*.jpg;*.jpeg",CheckFileExists=true}){
            dialog.RestoreDirectory=true;dialog.ValidateNames=true;
            if(dialog.ShowDialog(this)!=DialogResult.OK)return null;
            string path=dialog.FileName;
            if(path.Length>=248||!GalleryProfile.LocalDirectory(Path.GetDirectoryName(path))||
                File.Exists(path)&&(File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0||
                !(project?Path.GetExtension(path).Equals(".sharey",StringComparison.OrdinalIgnoreCase):
                  new[]{".jpg",".jpeg",".png"}.Contains(Path.GetExtension(path),StringComparer.OrdinalIgnoreCase)))
                throw new ApplicationException("Проверьте расширение и выберите локальную папку.");
            return path;
        }
    }
    private static byte[] DecodePng(string uri,int maxPixels=80000000){
        const string header="data:image/png;base64,";
        if(uri==null||!uri.StartsWith(header,StringComparison.Ordinal)||uri.Length>44*1024*1024)throw new InvalidDataException();
        var png=Convert.FromBase64String(uri.Substring(header.Length));
        if(png.Length<33||BitConverter.ToUInt32(png,0)!=0x474e5089u)throw new InvalidDataException();
        using(var s=new MemoryStream(png))
        using(var image=Image.FromStream(s,false,true)){
            if(image.Width*(long)image.Height>maxPixels)throw new InvalidDataException();
        }
        return png;
    }
    private static byte[] NormalizeArt(Image image){
        if(image==null)throw new ApplicationException("В буфере нет изображения.");
        if((long)image.Width*image.Height>24000000)throw new ApplicationException("Для вставки подходит изображение до 24 Мп.");
        using(var temp=new MemoryStream()){
            image.Save(temp,ImageFormat.Png);
            if(temp.Length>24*1024*1024)throw new ApplicationException("Изображение больше 24 МБ.");
            return temp.ToArray();
        }
    }
    private async Task EditorOp(Dictionary<string,object> msg){
        string session=TextOf(msg,"session"),action=TextOf(msg,"action");
        if(!Guid.TryParse(session,out _))throw new InvalidDataException();
        void Result(string text,bool ok=false)=>Post(new{kind="art",session,action,text,ok});
        try{
            if(action=="insert"||action=="paste"){
                byte[] bytes;
                if(action=="insert"){
                    string file=ChooseArtFile(false);if(file==null)return;
                    bytes=await Task.Run(()=>{
                        using(var s=File.OpenRead(file)){
                            if(s.Length>24*1024*1024)throw new InvalidDataException();
                            using(var img=Image.FromStream(s,false,true))return NormalizeArt(img);
                        }
                    });
                }else{
#if PREVIEW_TEST
                    if(Program.Quiet)bytes=qaPaste;else
#endif
                    using(var img=Clipboard.GetImage())bytes=NormalizeArt(img);
                }
                Post(new{kind="art",session,action,image="data:image/png;base64,"+Convert.ToBase64String(bytes)});return;
            }
            if(action=="length"){
                string text=TextOf(msg,"text");
                if(text.Length>32||!text.EndsWith(" пкс")||text.IndexOfAny(new[]{'\r','\n'})>=0)throw new InvalidDataException();
#if PREVIEW_TEST
                if(Program.Quiet)lastCopyTest=text;else
#endif
                Clipboard.SetText(text);
                Result("Длина скопирована",true);return;
            }
            if(action=="clear"){ClearCode(session);return;}
            if(action=="visit"||action=="copyQR"){
                ReadCode(msg,session,action=="visit");if(action=="copyQR")Result("Скопировано",true);return;
            }
            if(action=="privacy"||action=="qr"){await ScanArt(msg,session,action);return;}
            if(action=="export"||action=="project"){
                bool project=action=="project";
                string target=project?ChooseArtFile(true):ChoosePng("ShareY "+DateTime.Now.ToString("yyyy-MM-dd HH-mm-ss")+" — разметка");
                if(target==null){Result("Сохранение отменено");return;}
                var layers=project?json.ConvertToType<ProjectFile.Layer[]>(msg["layers"]):null;
                string data=TextOf(msg,"png");
                await Task.Run(()=>{
                    var bytes=DecodePng(data);
                    if(project)ProjectFile.Save(target,bytes,layers);else SavePng(target,bytes);
                });
                if(!project)RefreshFiles(true);
                Result(project?"Проект сохранён. Продолжить можно через «Открыть проект».":"Копия сохранена",true);return;
            }
            throw new InvalidDataException();
        }catch(Exception e){
            if(e is OperationCanceledException)return;
            Result(e is ApplicationException?e.Message:"Не удалось выполнить операцию. Разметка сохранена в окне.");
#if PREVIEW_TEST
            if(Program.Quiet)LogStep("Editor exception "+e.GetType().Name+" "+e.StackTrace);
#endif
        }
    }
 }
}
