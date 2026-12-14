// Standalone on-demand worker. No clipboard reads, network calls or OCR history.
using System;
using System.Drawing;
using System.IO;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Forms;
using Windows.Graphics.Imaging;
using Windows.Media.Ocr;
using Windows.Storage.Streams;
using Language=Windows.Globalization.Language;

internal static class LocalOcr {
    static readonly string[][] labels={
        new[]{"Распознать текст","Язык текста","Распознавание…","Копировать текст","Скопировано","Закрыть","Текст не найден. Попробуйте другой язык.","Не удалось распознать изображение.","Установите языковой пакет с распознаванием текста в параметрах Windows.","Буфер обмена занят."},
        new[]{"Recognize text","Text language","Recognizing…","Copy text","Copied","Close","No text found. Try another language.","Could not recognize the image.","Install a language with OCR in Windows Settings.","Clipboard unavailable."},
        new[]{"Text erkennen","Textsprache","Erkennung…","Text kopieren","Kopiert","Schließen","Kein Text gefunden. Andere Sprache versuchen.","Bild konnte nicht erkannt werden.","Bitte eine Sprache mit OCR in Windows installieren.","Zwischenablage nicht verfügbar."},
        new[]{"Reconocer texto","Idioma del texto","Reconociendo…","Copiar texto","Copiado","Cerrar","No se encontró texto. Prueba otro idioma.","No se pudo reconocer la imagen.","Instala un idioma con OCR en Windows.","Portapapeles no disponible."},
        new[]{"Reconnaître le texte","Langue du texte","Reconnaissance…","Copier le texte","Copié","Fermer","Aucun texte. Essayez une autre langue.","Impossible de lire cette image.","Installez une langue avec OCR dans Windows.","Presse-papiers indisponible."},
        new[]{"识别文字","文字语言","识别中…","复制文字","已复制","关闭","未找到文字，请尝试其他语言。","无法识别图像。","请在 Windows 设置中安装带 OCR 的语言包。","剪贴板不可用。"}
    };
    static async Task<string> Read(string path,Language language){
        var engine=OcrEngine.TryCreateFromLanguage(language);
        if(engine==null)throw new NotSupportedException();
        using var file=File.Open(path,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete);
        using var input=file.AsRandomAccessStream();
        var decoder=await BitmapDecoder.CreateAsync(input);
        double w=decoder.PixelWidth,h=decoder.PixelHeight;
        if(w<1||h<1||w*h>128000000)throw new InvalidDataException();
        double scale=Math.Min(1,Math.Min(OcrEngine.MaxImageDimension/Math.Max(w,h),Math.Sqrt(8000000/(w*h))));
        var size=new BitmapTransform{ScaledWidth=(uint)Math.Max(1,w*scale),ScaledHeight=(uint)Math.Max(1,h*scale)};
        using var pixels=await decoder.GetSoftwareBitmapAsync(BitmapPixelFormat.Bgra8,BitmapAlphaMode.Ignore,size,
            ExifOrientationMode.RespectExifOrientation,ColorManagementMode.DoNotColorManage);
        var result=await engine.RecognizeAsync(pixels);
        var text=new StringBuilder();
        foreach(var line in result.Lines)text.AppendLine(line.Text);
        return text.ToString().TrimEnd();
    }
    internal static string ReadLatest(string path,string tag,bool allowEmpty=false){
        var s=labels[Math.Max(0,Array.IndexOf(new[]{"ru","en","de","es","fr","zh-CN"},tag))];
        string text;
        try{
            var available=OcrEngine.AvailableRecognizerLanguages;
            if(available.Count==0)throw new NotSupportedException();
            var preferred=new Language(tag);
            var lang=OcrEngine.IsLanguageSupported(preferred)?preferred:available[0];
            text=Task.Run(()=>Read(path,lang)).GetAwaiter().GetResult();
        }catch(NotSupportedException){throw new IOException(s[8]);}
        catch(Exception){throw new IOException(s[7]);}
        if(!allowEmpty&&string.IsNullOrWhiteSpace(text))throw new IOException(s[6]);
        return text;
    }
    internal static void CopyLatest(string path,string tag){
        string text=ReadLatest(path,tag);
        try{Clipboard.SetText(text);}
        catch(System.Runtime.InteropServices.ExternalException){throw new IOException("Буфер обмена занят. Не удалось скопировать снимок.");}
    }
    static Color ColorArg(string arg){
        int n=int.Parse(arg,System.Globalization.CultureInfo.InvariantCulture);
        return Color.FromArgb(n&255,(n>>8)&255,(n>>16)&255);
    }
    public static int Run(string[] args){
        bool test=args[0]=="--ocr-test";
        if(args.Length!=(test?4:8))return 2;
        var lang=args[2];
        var s=labels[Math.Max(0,Array.IndexOf(new[]{"ru","en","de","es","fr","zh-CN"},lang))];
        try{
            if(test){
                var result=ReadLatest(args[1],lang);
                return result.Contains(args[3],StringComparison.OrdinalIgnoreCase)?0:4;
            }
            Application.SetHighDpiMode(HighDpiMode.PerMonitorV2);
            Application.EnableVisualStyles();
            var languages=OcrEngine.AvailableRecognizerLanguages;
            if(languages.Count==0)throw new NotSupportedException();
            using var dialog=new Form{Text="ShareY  ·  "+s[0]+"  —  "+Path.GetFileName(args[1]),
                StartPosition=FormStartPosition.CenterScreen,ClientSize=new Size(620,410),MinimumSize=new Size(490,265),
                BackColor=ColorArg(args[3]),ForeColor=ColorArg(args[4]),AutoScaleMode=AutoScaleMode.Dpi};
            var rows=new TableLayoutPanel{Dock=DockStyle.Fill,ColumnCount=1,RowCount=3,Padding=new Padding(15)};
            rows.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            rows.RowStyles.Add(new RowStyle(SizeType.Percent,100));
            rows.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            var top=new FlowLayoutPanel{AutoSize=true,Dock=DockStyle.Fill};
            var picker=new ComboBox{DropDownStyle=ComboBoxStyle.DropDownList,Width=240,AccessibleName=s[1]};
            int chosen=0;
            for(int i=0;i<languages.Count;i++){
                var l=languages[i];picker.Items.Add(l.NativeName);
                if(l.LanguageTag.Split('-')[0].Equals(lang.Split('-')[0],StringComparison.OrdinalIgnoreCase))chosen=i;
            }
            picker.SelectedIndex=chosen;
            top.Controls.Add(new Label{AutoSize=true,Text=s[1],Margin=new Padding(3,7,8,6)});
            top.Controls.Add(picker);
            var output=new TextBox{Dock=DockStyle.Fill,Multiline=true,ReadOnly=true,ScrollBars=ScrollBars.Vertical,
                BackColor=ColorArg(args[5]),ForeColor=dialog.ForeColor,BorderStyle=BorderStyle.FixedSingle,
                AccessibleName=s[0],Margin=new Padding(3,10,3,10)};
            var actions=new FlowLayoutPanel{AutoSize=true,Dock=DockStyle.Fill,FlowDirection=FlowDirection.RightToLeft};
            var close=new Button{Text=s[5],AutoSize=true,FlatStyle=FlatStyle.Flat,Padding=new Padding(10,3,10,3)};
            var copy=new Button{Text=s[3],AutoSize=true,FlatStyle=FlatStyle.Flat,Padding=close.Padding,Enabled=false,
                BackColor=ColorArg(args[6]),ForeColor=ColorArg(args[7])};
            actions.Controls.Add(copy);actions.Controls.Add(close);
            rows.Controls.Add(top,0,0);rows.Controls.Add(output,0,1);rows.Controls.Add(actions,0,2);
            dialog.Controls.Add(rows);dialog.CancelButton=close;
            close.Click+=(_,_)=>dialog.Close();
            copy.Click+=(_,_)=>{
                try{Clipboard.SetText(output.Text);copy.Text=s[4];}
                catch{MessageBox.Show(dialog,s[9],"ShareY");}
            };
            async void Recognize(object sender,EventArgs e){
                picker.Enabled=copy.Enabled=false;copy.Text=s[3];output.Text=s[2];
                var language=languages[picker.SelectedIndex];
                string text;
                try{text=await Task.Run(()=>Read(args[1],language));}
                catch(Exception ex){text=null;if(!dialog.IsDisposed)output.Text=ex is NotSupportedException?s[8]:s[7];}
                if(dialog.IsDisposed)return;
                if(text!=null)output.Text=text.Length>0?text:s[6];
                picker.Enabled=true;copy.Enabled=!string.IsNullOrWhiteSpace(text);
            }
            dialog.Shown+=Recognize;picker.SelectedIndexChanged+=Recognize;
            Application.Run(dialog);return 0;
        }catch(Exception ex){
            if(!test)MessageBox.Show(s[8],"ShareY");
            else Console.Error.WriteLine(ex);
            return 3;
        }
    }
}