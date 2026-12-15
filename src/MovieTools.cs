using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

// Invoked only by an explicit gallery or MP4 settings action. Session
// directories are the journal. Never trust a playlist left by another process.
internal static class MovieTools {
    static readonly string[][] labels={
        new[]{"Обрезать копию MP4","Восстановить MP4","Начало, с","Конец, с (0 — до конца)","Сохранить копию","Отмена","Нет незавершённых записей","Не удалось сохранить копию. Проверьте время и свободное место.","Исходные файлы сохранятся."},
        new[]{"Trim MP4 copy","Recover MP4","Start, s","End, s (0 for entire tail)","Save copy","Cancel","No interrupted recordings","Cannot save a copy. Check times and free space.","Source files will be kept."},
        new[]{"MP4-Kopie kürzen","MP4 wiederherstellen","Start, s","Ende, s (0 bis Ende)","Kopie speichern","Abbrechen","Keine offenen Aufnahmen","Zeiten und Speicherplatz prüfen.","Die Originaldateien bleiben erhalten."},
        new[]{"Recortar copia MP4","Recuperar MP4","Inicio, s","Fin, s (0 hasta el final)","Guardar copia","Cancelar","No hay grabaciones pendientes","Comprueba los tiempos y el espacio.","Se conservan los originales."},
        new[]{"Découper une copie MP4","Récupérer MP4","Début, s","Fin, s (0 jusqu’à la fin)","Enregistrer la copie","Annuler","Aucun enregistrement interrompu","Vérifiez les durées et l’espace libre.","Les originaux sont conservés."},
        new[]{"剪辑 MP4 副本","恢复 MP4","开始（秒）","结束（秒，0 到结尾）","保存副本","取消","没有中断的录制","请检查时间和磁盘空间。","将保留源文件。"}
    };
    static bool Safe(string path,bool directory){
        if(!Path.IsPathFullyQualified(path)||path.StartsWith(@"\\",StringComparison.Ordinal))return false;
        var attrs=File.GetAttributes(path);
        if(((attrs&FileAttributes.Directory)!=0)!=directory||(attrs&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)return false;
        for(var parent=Directory.GetParent(path);parent!=null;parent=parent.Parent)
            if((parent.Attributes&FileAttributes.ReparsePoint)!=0)return false;
        return true;
    }
    static bool Session(string dir){
        var name=Path.GetFileName(dir);
        return name.Length==24&&name.StartsWith(".ShareY-",StringComparison.Ordinal)&&name.Skip(8).All(Uri.IsHexDigit)&&
            Safe(dir,true)&&!File.Exists(Path.Combine(dir,"active.lock"));
    }
    internal static IEnumerable<string> Sessions(string root){
        if(!Safe(root,true))yield break;
        var options=new EnumerationOptions{IgnoreInaccessible=true,AttributesToSkip=FileAttributes.ReparsePoint|FileAttributes.Offline};
        foreach(string month in Directory.EnumerateDirectories(root,"????-??",options)){
            if(!DateTime.TryParseExact(Path.GetFileName(month),"yyyy-MM",CultureInfo.InvariantCulture,DateTimeStyles.None,out _)||!Safe(month,true))continue;
            foreach(string dir in Directory.EnumerateDirectories(month,".ShareY-*",options))
                if(Session(dir)&&File.Exists(Path.Combine(dir,"take0000.mp4")))yield return dir;
        }
    }
    static string Quote(string path)=>"\""+path+"\"";
    static string Number(decimal value)=>value.ToString(CultureInfo.InvariantCulture);
    static string Publish(string temp,string stem){
        for(int n=1;n<=10000;n++){
            string path=stem+(n==1?"":$" ({n})")+".mp4";
            try{File.Move(temp,path);return path;}catch(IOException)when(File.Exists(path)){}
        }
        throw new IOException();
    }
    internal static string Export(string source,bool recover,decimal start,decimal end,CancellationToken cancel){
        cancel.ThrowIfCancellationRequested();
        if(start<0||end<0||(end!=0&&end<=start))throw new ArgumentException();
        if(recover?!Session(source):!Safe(source,false)||!Path.GetExtension(source).Equals(".mp4",StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException();
        string folder=Path.GetDirectoryName(source);
        string stem=Path.Combine(folder,recover?"Recovered-"+Path.GetFileName(source).Substring(8):Path.GetFileNameWithoutExtension(source)+"-clip");
        string temp=Path.Combine(folder,$".{Guid.NewGuid():N}.tmp");
        string list=null;
        try{
            string args;
            if(recover){
                var parts=new List<string>();
                for(int i=0;i<10000;i++){
                    string name="take"+i.ToString("D4",CultureInfo.InvariantCulture)+".mp4";
                    string path=Path.Combine(source,name);
                    if(!File.Exists(path))break;
                    if(!Safe(path,false))throw new InvalidDataException();
                    if(new FileInfo(path).Length>128)parts.Add("file "+name);
                }
                if(parts.Count==0)throw new InvalidDataException();
                string manifest=Path.Combine(source,$"join-{Guid.NewGuid():N}.txt");
                using(var stream=new FileStream(manifest,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                    list=manifest;
                    using var writer=new StreamWriter(stream);
                    foreach(var part in parts)writer.WriteLine(part);
                }
                args="-protocol_whitelist file -format_whitelist concat,mov -f concat -safe 1 -i "+Quote(list)+" -map 0:v:0 -map 0:a? -c copy";
            }else{
                args="-protocol_whitelist file -ss "+Number(start)+" -f mov -i "+Quote(source)+
                    (end>0?" -t "+Number(end-start):"")+" -map 0:v:0 -map 0:a:0? -c:v libx264 -preset veryfast -threads 4 -crf 18 -c:a aac";
            }
            using var proc=Process.Start(new ProcessStartInfo(Path.Combine(AppContext.BaseDirectory,"ffmpeg.exe"),
                "-hide_banner -loglevel error -nostdin -n -abort_on empty_output "+args+" -f mp4 "+Quote(temp)){
                UseShellExecute=false,CreateNoWindow=true});
            using var registration=cancel.Register(()=>{try{if(!proc.HasExited)proc.Kill();}catch(InvalidOperationException){}});
            proc.WaitForExit();
            cancel.ThrowIfCancellationRequested();
            if(proc.ExitCode!=0||new FileInfo(temp).Length<=128)throw new IOException();
            return Publish(temp,stem);
        }finally{
            if(list!=null)File.Delete(list);
            File.Delete(temp);
        }
    }
    public static int Run(string[] args){
        int lang=Array.IndexOf(new[]{"ru","en","de","es","fr","zh-CN"},args[2]);
        var t=labels[lang<0?1:lang];
        bool recover=args[0]=="--movie-recover";
        try{
            Application.SetHighDpiMode(HighDpiMode.PerMonitorV2);
            Application.EnableVisualStyles();
            using var dialog=new Form{Text="ShareY  ·  "+t[recover?1:0],ClientSize=new Size(504,210),FormBorderStyle=FormBorderStyle.FixedDialog,
                MaximizeBox=false,MinimizeBox=false,StartPosition=FormStartPosition.CenterScreen,AutoScaleMode=AutoScaleMode.Dpi};
            var status=new Label{Left=16,Top=14,Width=472,Height=42,AutoEllipsis=true,Text=recover?t[8]:Path.GetFileName(args[1])};
            var start=new NumericUpDown{Left=16,Top=90,Width=209,DecimalPlaces=2,Maximum=604800};
            var end=new NumericUpDown{Left=257,Top=90,Width=209,DecimalPlaces=2,Maximum=604800};
            var list=new ComboBox{Left=16,Top=76,Width=472,DropDownStyle=ComboBoxStyle.DropDownList};
            var save=new Button{Left=152,Top=154,Width=196,Height=36,Text=t[4]};
            var close=new Button{Left=356,Top=154,Width=132,Height=36,Text=t[5]};
            dialog.Controls.AddRange(new Control[]{status,save,close});
            string[] sessions=Array.Empty<string>();
            if(recover){
                sessions=Sessions(args[1]).OrderByDescending(Directory.GetLastWriteTimeUtc).ToArray();
                if(sessions.Length==0){MessageBox.Show(t[6],dialog.Text);return 0;}
                foreach(var dir in sessions)list.Items.Add(Directory.GetLastWriteTime(dir).ToString("g")+"     "+Path.GetFileName(dir));
                list.SelectedIndex=0;dialog.Controls.Add(list);
            }else dialog.Controls.AddRange(new Control[]{new Label{Left=16,Top=62,Width=210,Text=t[2]},
                new Label{Left=257,Top=62,Width=230,Text=t[3]},start,end});
            using var cancellation=new CancellationTokenSource();
            bool running=false;
            dialog.FormClosing+=(_,e)=>{if(running){e.Cancel=true;cancellation.Cancel();}};
            close.Click+=(_,_)=>dialog.Close();
            save.Click+=async (_,_)=>{
                string source=recover?sessions[list.SelectedIndex]:args[1];
                decimal first=start.Value,last=end.Value;
                running=true;save.Enabled=start.Enabled=end.Enabled=list.Enabled=false;status.Text="…";
                try{
                    string target=await Task.Run(()=>Export(source,recover,first,last,cancellation.Token));
                    running=false;MessageBox.Show(dialog,target,dialog.Text);dialog.Close();
                }catch(OperationCanceledException){running=false;dialog.Close();}
                catch(Exception){running=false;status.Text=t[7];save.Enabled=start.Enabled=end.Enabled=list.Enabled=true;}
            };
            dialog.AcceptButton=save;dialog.CancelButton=close;Application.Run(dialog);return 0;
        }catch(Exception){MessageBox.Show(t[7],"ShareY");return 1;}
    }
}
