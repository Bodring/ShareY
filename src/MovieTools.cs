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
        new[]{"Обрезать копию MP4","Восстановить MP4","Начало, с","Конец, с (0 — до конца)","Сохранить копию","Отмена","Нет незавершённых записей","Не удалось сохранить копию. Проверьте время и свободное место.","Исходные файлы сохранятся.","Запись восстановлена частично. Исходные части сохранены.","Не удалось прочитать части записи. Исходные файлы сохранены."},
        new[]{"Trim MP4 copy","Recover MP4","Start, s","End, s (0 for entire tail)","Save copy","Cancel","No interrupted recordings","Cannot save a copy. Check times and free space.","Source files will be kept.","Recording partially recovered. Original segments were kept.","Could not read the recording segments. The original files were kept."},
        new[]{"MP4-Kopie kürzen","MP4 wiederherstellen","Start, s","Ende, s (0 bis Ende)","Kopie speichern","Abbrechen","Keine offenen Aufnahmen","Zeiten und Speicherplatz prüfen.","Die Originaldateien bleiben erhalten.","Aufnahme teilweise wiederhergestellt. Die Originalteile bleiben erhalten.","Aufnahmeteile konnten nicht gelesen werden. Die Originaldateien bleiben erhalten."},
        new[]{"Recortar copia MP4","Recuperar MP4","Inicio, s","Fin, s (0 hasta el final)","Guardar copia","Cancelar","No hay grabaciones pendientes","Comprueba los tiempos y el espacio.","Se conservan los originales.","Grabación recuperada en parte. Se conservaron los fragmentos originales.","No se pudieron leer los fragmentos de la grabación. Se conservaron los archivos originales."},
        new[]{"Découper une copie MP4","Récupérer MP4","Début, s","Fin, s (0 jusqu’à la fin)","Enregistrer la copie","Annuler","Aucun enregistrement interrompu","Vérifiez les durées et l’espace libre.","Les originaux sont conservés.","Enregistrement récupéré en partie. Les segments d’origine sont conservés.","Impossible de lire les segments de l’enregistrement. Les fichiers d’origine sont conservés."},
        new[]{"剪辑 MP4 副本","恢复 MP4","开始（秒）","结束（秒，0 到结尾）","保存副本","取消","没有中断的录制","请检查时间和磁盘空间。","将保留源文件。","录制内容仅恢复了一部分。原始片段已保留。","无法读取录制片段。原始文件已保留。"}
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
    const int MaxTakes=10000;
    // Only names that record.h can generate may appear in an FFmpeg manifest.
    internal static IEnumerable<string> Takes(string dir){
        int count=0;
        foreach(string file in Directory.EnumerateFiles(dir,"take????.mp4")){
            if(++count>MaxTakes)throw new InvalidDataException();
            string name=Path.GetFileName(file);
            if(name.Length==12&&name.StartsWith("take",StringComparison.Ordinal)&&name.EndsWith(".mp4",StringComparison.Ordinal)&&
               name.Skip(4).Take(4).All(c=>c>='0'&&c<='9'))yield return name;
        }
    }
    internal static IEnumerable<string> Sessions(string root){
        if(!Safe(root,true))yield break;
        int remaining=MaxTakes;
        var options=new EnumerationOptions{IgnoreInaccessible=true,AttributesToSkip=FileAttributes.ReparsePoint|FileAttributes.Offline};
        foreach(string month in Directory.EnumerateDirectories(root,"????-??",options).Take(2048)){
            if(!DateTime.TryParseExact(Path.GetFileName(month),"yyyy-MM",CultureInfo.InvariantCulture,DateTimeStyles.None,out _)||!Safe(month,true))continue;
            foreach(string dir in Directory.EnumerateDirectories(month,".ShareY-*",options)){
                if(--remaining<0)yield break;
                bool found;
                try{found=Session(dir)&&Takes(dir).Any();}
                catch(Exception e)when(e is IOException||e is UnauthorizedAccessException||e is InvalidDataException){continue;}
                if(found)yield return dir;
            }
        }
    }
    static string Quote(string path)=>"\""+path+"\"";
    static string Number(decimal value)=>value.ToString(CultureInfo.InvariantCulture);
    static string Publish(string temp,string stem,CancellationToken cancel){
        for(int n=1;n<=10000;n++){
            cancel.ThrowIfCancellationRequested();
            string path=stem+(n==1?"":$" ({n})")+".mp4";
            try{File.Move(temp,path);return path;}catch(IOException)when(File.Exists(path)){}
        }
        throw new IOException();
    }
    static bool Encoder(string args,CancellationToken cancel,int timeout=Timeout.Infinite,bool strict=false){
        cancel.ThrowIfCancellationRequested();
        using var proc=Process.Start(new ProcessStartInfo(Path.Combine(AppContext.BaseDirectory,"ffmpeg.exe"),
            "-hide_banner -loglevel error -nostdin -n -abort_on empty_output "+args){
            UseShellExecute=false,CreateNoWindow=true,RedirectStandardError=strict});
        void Stop(){
            try{if(!proc.HasExited)proc.Kill();}
            catch(InvalidOperationException){}
            catch(System.ComponentModel.Win32Exception)when(proc.HasExited){}
        }
        using var registration=cancel.Register(Stop);
        // The concat demuxer can log an input error and still return success.
        // Drain the pipe without retaining filenames, lines or a growing log.
        var stderr=strict?proc.StandardError:null;
        var errors=strict?Task.Run(()=>{
            using var pipe=stderr.BaseStream;
            byte[] buffer=new byte[2048];
            bool any=false;
            while(pipe.Read(buffer,0,buffer.Length)>0)any=true;
            return any;
        }):null;
        if(!proc.WaitForExit(timeout)){
            Stop();proc.WaitForExit(5000);
            throw new IOException();
        }
        bool reported=errors!=null&&errors.GetAwaiter().GetResult();
        cancel.ThrowIfCancellationRequested();
        if(proc.ExitCode==0)return !reported;
        // AVERROR_INVALIDDATA, AVERROR_EOF, EINVAL and the bundled AAC decoder's
        // malformed-frame error occur on interrupted MP4.
        // Never interpret a crash, failed write or lack of disk space as a bad take.
        if(timeout!=Timeout.Infinite&&(proc.ExitCode==-1094995529||proc.ExitCode==-541478725||
                                      proc.ExitCode==-22||(reported&&proc.ExitCode==-50531338)))return false;
        throw new IOException();
    }
    enum TakeState { Empty, Broken, NoTrailer, Complete }
    // A recorder fragment contains moof/mdat pairs and gets a final mfra on
    // clean close. A plain MP4 has no such trailer. Inspect only box headers.
    static TakeState Inspect(Stream file,ref int budget,CancellationToken cancel,List<long> cuts=null){
        var header=new byte[8];
        bool ReadHeader(){
            for(int n=0;n<header.Length;){
                int seen=file.Read(header,n,header.Length-n);
                if(seen==0)return false;
                n+=seen;
            }
            return true;
        }
        bool media=false,movie=false,fragment=false,trailer=false;
        long end=file.Length;
        while(file.Position<end){
            if(--budget<0)throw new InvalidDataException();
            cancel.ThrowIfCancellationRequested();
            long start=file.Position;
            if(!ReadHeader())return media&&movie?TakeState.Broken:TakeState.Empty;
            long size=0;
            for(int n=0;n<4;n++)size=(size<<8)|header[n];
            string type=System.Text.Encoding.ASCII.GetString(header,4,4);
            if(size==1){
                if(!ReadHeader()||header[0]>=128)return media&&movie?TakeState.Broken:TakeState.Empty;
                size=0;
                for(int n=0;n<8;n++)size=(size<<8)|header[n];
            }else if(size==0)size=end-start;
            if(type=="mdat"&&file.Position<end&&size>file.Position-start)media=true;
            if(size<file.Position-start||size>end-start)return media&&movie?TakeState.Broken:TakeState.Empty;
            if(type=="moov")movie=true;
            if(type=="moof"){
                fragment=true;trailer=false;
                if(cuts!=null){
                    if(cuts.Count>=32){cuts.Clear();return TakeState.Broken;}
                    cuts.Add(start);
                }
            }
            if(type=="mfra"){
                trailer=true;
                if(cuts!=null){
                    if(!fragment||start+size!=end){cuts.Clear();return TakeState.Broken;}
                    cuts.Add(start);
                }
            }
            file.Position=start+size;
        }
        if(!media||!movie)return TakeState.Empty;
        if(fragment&&!trailer)cuts?.Add(end);
        return fragment&&!trailer?TakeState.NoTrailer:TakeState.Complete;
    }
    static bool Recover(string source,string temp,CancellationToken cancel){
        const string input="-protocol_whitelist file -format_whitelist mov -f mov -i ";
        const string streams=" -map 0:v:0 -map 0:a? -c copy";
        const string verify="-xerror -err_detect explode -filter_threads 1 -threads 1 -max_pixels 134217728 ";
        const string decode=" -map 0:v:0 -map 0:a? -threads 1 -f null -";
        var leases=new List<FileStream>();
        var cleanup=new List<string>();
        var parts=new List<string>();
        bool partial=false;
        int budget=1000000,attempts=0;
        var clock=Stopwatch.StartNew();
        long bytes=0;
        bool Run(string args,bool strict=true){
            int left=3600000-(int)clock.ElapsedMilliseconds;
            if(++attempts>256||left<=0)throw new IOException();
            int timeout=(int)Math.Min(left,60000L+Math.Min(3600000L,bytes/64));
            return Encoder(args,cancel,timeout,strict);
        }
        // Remux only an interrupted take. Keep even an empty audio track in
        // the first take, otherwise concat loses the sound of all later ones.
        string Salvage(string name,bool intact=false){
            string path=Path.Combine(source,"part-"+Guid.NewGuid().ToString("N")+".tmp");
            cleanup.Add(path);
            if(!Run((intact?verify:"-fflags +discardcorrupt ")+input+Quote(Path.Combine(source,name))+streams+
                    " -movflags +frag_keyframe+empty_moov+default_base_moof -f mp4 "+Quote(path)+(intact?decode:""),intact))return null;
            if(!Safe(path,false))throw new InvalidDataException();
            var stream=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read,1);
            leases.Add(stream);
            return Inspect(stream,ref budget,cancel)==TakeState.Complete?Path.GetFileName(path):null;
        }
        // A damaged compressed packet can pass stream copy. For short failed
        // takes, salvage independent keyframe fragments on either side. Never
        // decode a long take a second time or allocate an entire take in RAM.
        void KeepFragments(string name){
            using var file=new FileStream(Path.Combine(source,name),FileMode.Open,FileAccess.Read,FileShare.Read);
            if(file.Length>64L*1024*1024)return;
            var cuts=new List<long>();
            Inspect(file,ref budget,cancel,cuts);
            if(cuts.Count<3||cuts[0]>1048576||attempts+cuts.Count>128)return;
            var buffer=new byte[65536];
            void Copy(Stream to,long start,long end){
                file.Position=start;
                while(file.Position<end){
                    cancel.ThrowIfCancellationRequested();
                    int n=file.Read(buffer,0,(int)Math.Min(buffer.Length,end-file.Position));
                    if(n<=0)throw new EndOfStreamException();
                    to.Write(buffer,0,n);
                }
            }
            for(int i=1;i<cuts.Count;i++){
                string slice=Path.Combine(source,"slice-"+Guid.NewGuid().ToString("N")+".tmp");
                using(var output=new FileStream(slice,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                    cleanup.Add(slice);
                    Copy(output,0,cuts[0]);
                    Copy(output,cuts[i-1],cuts[i]);
                }
                string clean=Salvage(Path.GetFileName(slice),true);
                File.Delete(slice);
                cleanup.Remove(slice);
                if(clean!=null)parts.Add(clean);
            }
        }
        bool Join(bool validate){
            if(parts.Count==0)throw new InvalidDataException();
            string list=Path.Combine(source,"join-"+Guid.NewGuid().ToString("N")+".txt");
            using(var stream=new FileStream(list,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                cleanup.Add(list);
                using var writer=new StreamWriter(stream);
                foreach(string part in parts)writer.WriteLine("file "+part);
            }
            return Run((validate?verify:"-xerror ")+"-protocol_whitelist file -format_whitelist concat,mov -f concat -safe 1 -i "+
                       Quote(list)+streams+" -f mp4 "+Quote(temp)+(validate?decode:""));
        }
        try{
            string[] names=Takes(source).OrderBy(n=>n,StringComparer.Ordinal).ToArray();
            // Bound process starts even for sessions with thousands of pauses.
            bool batch=names.Length>96;
            for(int i=0;i<names.Length;i++){
                cancel.ThrowIfCancellationRequested();
                string name=names[i],path=Path.Combine(source,name);
                if(!Safe(path,false))throw new InvalidDataException();
                var stream=new FileStream(path,FileMode.Open,FileAccess.Read,FileShare.Read,1);
                leases.Add(stream);
                bytes=Math.Min(4L<<30,bytes+Math.Min(4L<<30,stream.Length));
                if(name!="take"+i.ToString("D4",CultureInfo.InvariantCulture)+".mp4")partial=true;
                TakeState state=Inspect(stream,ref budget,cancel);
                if(state!=TakeState.Complete)partial=true;
                if(state==TakeState.Empty)continue;
                if(state==TakeState.Broken)name=Salvage(name);
                if(name==null)continue;
                if(batch||Run(verify+input+Quote(Path.Combine(source,name))+decode))parts.Add(name);
                else{partial=true;KeepFragments(name);}
            }
            if(!Session(source))throw new InvalidDataException();
            if(!Join(batch))throw new InvalidDataException();
            cancel.ThrowIfCancellationRequested();
            if(!Session(source)||!names.SequenceEqual(Takes(source).OrderBy(n=>n,StringComparer.Ordinal)))throw new InvalidDataException();
            if(!Safe(temp,false))throw new InvalidDataException();
            using(var output=new FileStream(temp,FileMode.Open,FileAccess.Read,FileShare.Read,1))
                if(Inspect(output,ref budget,cancel)!=TakeState.Complete)throw new InvalidDataException();
            return partial;
        }finally{
            foreach(var stream in leases)stream.Dispose();
            foreach(var path in cleanup)File.Delete(path);
        }
    }
    internal static string Export(string source,bool recover,decimal start,decimal end,CancellationToken cancel)=>
        Export(source,recover,start,end,cancel,out _);
    internal static string Export(string source,bool recover,decimal start,decimal end,CancellationToken cancel,out bool partial){
        partial=false;
        cancel.ThrowIfCancellationRequested();
        if(start<0||end<0||(end!=0&&end<=start))throw new ArgumentException();
        if(recover?!Session(source):!Safe(source,false)||!Path.GetExtension(source).Equals(".mp4",StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException();
        string folder=Path.GetDirectoryName(source);
        string stem=Path.Combine(folder,recover?"Recovered-"+Path.GetFileName(source).Substring(8):Path.GetFileNameWithoutExtension(source)+"-clip");
        string temp=Path.Combine(folder,$".{Guid.NewGuid():N}.tmp");
        try{
            if(recover)partial=Recover(source,temp,cancel);
            else{
                string args="-protocol_whitelist file -ss "+Number(start)+" -f mov -i "+Quote(source)+
                    (end>0?" -t "+Number(end-start):"")+" -map 0:v:0 -map 0:a:0? "+
                    "-vf scale=ceil(iw/hsub)*hsub:ceil(ih/vsub)*vsub:flags=neighbor -c:v libx264 -preset veryfast -threads 4 -crf 18 -c:a aac";
                Encoder(args+" -f mp4 "+Quote(temp),cancel);
            }
            cancel.ThrowIfCancellationRequested();
            if(new FileInfo(temp).Length<=128)throw new IOException();
            return Publish(temp,partial?stem+"-partial":stem,cancel);
        }finally{File.Delete(temp);}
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
                    bool partial=false;
                    string target=await Task.Run(()=>Export(source,recover,first,last,cancellation.Token,out partial));
                    running=false;
                    if(partial)MessageBox.Show(dialog,t[9]+Environment.NewLine+target,dialog.Text,MessageBoxButtons.OK,MessageBoxIcon.Warning);
                    else MessageBox.Show(dialog,target,dialog.Text);
                    dialog.Close();
                }catch(OperationCanceledException){running=false;dialog.Close();}
                catch(Exception e){running=false;status.Text=t[recover&&e is InvalidDataException?10:7];save.Enabled=start.Enabled=end.Enabled=list.Enabled=true;}
            };
            dialog.AcceptButton=save;dialog.CancelButton=close;Application.Run(dialog);return 0;
        }catch(Exception){MessageBox.Show(t[7],"ShareY");return 1;}
    }
}
