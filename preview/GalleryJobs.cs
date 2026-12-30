using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Drawing;
using System.Linq;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private static bool SaveOriginal(MediaFile f,string dir,byte[] buf,CancellationToken stop){
        var file=Path.GetFileName(f.Path);
        var dest=Path.Combine(dir,file);
        var temp=Path.Combine(dir,"."+Guid.NewGuid().ToString("N")+".tmp");
        bool created=false;
        try{
            using(var input=f.Open(FileShare.Read))
            using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                created=true;
                int n;
                while((n=input.Read(buf,0,buf.Length))>0){stop.ThrowIfCancellationRequested();output.Write(buf,0,n);}
            }
            stop.ThrowIfCancellationRequested();
            if(!f.SameFile())throw new IOException();
            File.SetLastWriteTimeUtc(temp,new DateTime(f.Version,DateTimeKind.Utc));
            for(int i=1;i<10000;i++){
                try{File.Move(temp,dest);created=false;return i>1;}
                catch(IOException)when(File.Exists(dest)){
                    dest=Path.Combine(dir,Path.GetFileNameWithoutExtension(file)+" ("+(i+1)+")"+Path.GetExtension(file));
                    stop.ThrowIfCancellationRequested();
                }
            }
            throw new IOException();
        }finally{if(created)try{File.Delete(temp);}catch(IOException){}}
    }
    // GalleryProtocol.h. Both request paths and each query stay in an anonymous pipe.
    private sealed class GalleryWorker : IDisposable {
        private readonly Process process;
        private readonly Stream send,receive;
        private readonly CancellationTokenRegistration abort;
        internal GalleryWorker(string language,bool reading,CancellationToken token){
            var info=new ProcessStartInfo(Path.Combine(Program.Home,"engine","GalleryWorker.exe"),"--preview-jobs "+language){
                UseShellExecute=false,CreateNoWindow=true,WindowStyle=ProcessWindowStyle.Hidden,RedirectStandardInput=true,RedirectStandardOutput=true};
            process=BinaryPipe.Start(info);
            send=process.StandardInput.BaseStream;receive=process.StandardOutput.BaseStream;
            if(reading)abort=token.Register(Stop);
        }
        private void Stop(){try{if(!process.HasExited)process.Kill();}catch(InvalidOperationException){}catch(System.ComponentModel.Win32Exception){}}
        internal int Run(string path,int limit,string value){
            if(path.Length>=260||value.Length>=260)return 2;
            var bytes=new byte[1044];
            Buffer.BlockCopy(BitConverter.GetBytes(limit),0,bytes,0,4);
            Encoding.Unicode.GetBytes(path,0,path.Length,bytes,4);
            Encoding.Unicode.GetBytes(value,0,value.Length,bytes,524);
            send.Write(bytes,0,bytes.Length);send.Flush();
            int code=receive.ReadByte();if(code<0)throw new EndOfStreamException();
            return code;
        }
        public void Dispose(){
            abort.Dispose();
            try{
                send.Close();receive.Close();
                if(!process.WaitForExit(2500)){Stop();process.WaitForExit(1500);}
            }finally{process.Dispose();}
        }
    }

    private enum WorkKind { Copy,Export,Move,ReadText }
    private sealed class BatchResult {
        internal int Completed,Successful,Skipped,Renamed;
        internal bool Canceled;
        internal readonly HashSet<long> Matches=new HashSet<long>();
        internal readonly List<(string name,string error)> Errors=new List<(string,string)>();
        internal readonly List<(string before,string after)> Moved=new List<(string,string)>();
        internal void Skip(MediaFile f,string reason){
            Skipped++;
            if(Errors.Count<60)Errors.Add((Path.GetFileName(f.Path),reason));
        }
    }
    private bool runningBatch;
    private CancellationTokenSource batchStop;
    private static BatchResult RunBatch(WorkKind kind,MediaFile[] files,string value,int limit,string tag,string root,
        IProgress<int> progress,CancellationToken stop,GalleryProfile expected=null){
        var result=new BatchResult();
        bool reading=kind==WorkKind.ReadText,convert=kind==WorkKind.Export;
        if(reading){
            if(value.Length==0||value.Length>259||value.Any(char.IsControl))throw new InvalidDataException();
        }else if(!GalleryProfile.LocalDirectory(value))throw new ApplicationException("Папка назначения недоступна");
        if(convert&&(limit==int.MinValue||!new[]{720,1080,1920,2560,3840}.Contains(Math.Abs(limit))))throw new InvalidDataException();
        var buffer=kind==WorkKind.Copy?new byte[81920]:null;
        var timer=Stopwatch.StartNew();
        try{
            stop.ThrowIfCancellationRequested();
            using(var worker=reading||convert?new GalleryWorker(tag,reading,stop):null){
                foreach(var f in files){
                    stop.ThrowIfCancellationRequested();
                    try{
                        if(!reading&&!GalleryProfile.LocalDirectory(value))throw new ApplicationException("Папка назначения недоступна");
                        if(!f.SameFile())throw new FileNotFoundException();
                        if(kind==WorkKind.Move){
                            string dest=RelocateOne(f,value,root,ref expected);
                            result.Moved.Add((f.Path,dest));result.Successful++;
                        }else if(kind==WorkKind.Copy){
                            if(SaveOriginal(f,value,buffer,stop))result.Renamed++;
                            result.Successful++;
                        }else if(f.Type!=null)result.Skip(f,"Для преобразования подходят только снимки");
                        else{
                            int reply;
                            using(f.Open(FileShare.Read))reply=worker.Run(f.Path,reading?0:limit,value);
                            if(reply==1){
                                if(reading)result.Matches.Add(f.Id);
                                result.Successful++;
                            }else if(reply!=0||!reading)result.Skip(f,reading?"Не удалось прочитать текст":"Не удалось преобразовать снимок");
                        }
                    }catch(EndOfStreamException){stop.ThrowIfCancellationRequested();throw;}
                    catch(FileNotFoundException){result.Skip(f,"Файл перемещён или изменён");}
                    catch(UnauthorizedAccessException){result.Skip(f,"Нет доступа");}
                    catch(PathTooLongException){result.Skip(f,"Слишком длинный путь");}
                    catch(IOException){stop.ThrowIfCancellationRequested();result.Skip(f,"Не удалось прочитать или записать файл");}
                    catch(ApplicationException e){result.Skip(f,e.Message);}
                    result.Completed++;
                    if(timer.ElapsedMilliseconds>100||result.Completed==files.Length){progress?.Report(result.Completed);timer.Restart();}
                }
            }
        }catch(OperationCanceledException){result.Canceled=true;}
        return result;
    }
    private void ChooseExport(string anchor,MediaFile[] files){
        var list=new List<(string,Action,bool)>();
        foreach(string format in new[]{"PNG","JPEG"})foreach(int size in new[]{720,1080,1920,2560,3840}){
            int limit=format=="JPEG"?-size:size;
            list.Add((format+"    ·    "+size+" px",()=>ChooseDestination(WorkKind.Export,files,limit),false));
        }
        MenuAt(anchor,list);
    }
    private string WorkName(WorkKind kind)=>T(kind==WorkKind.Copy?"Копировать в папку…":kind==WorkKind.Export?"Экспортировать копии…":kind==WorkKind.Move?"Переместить оригиналы…":"Искать внутри снимков");
    private void ChooseDestination(WorkKind kind,MediaFile[] files,int limit=0){
        if(runningBatch||recycling||files.Length==0)return;
        using(var dialog=new FolderBrowserDialog{Description=WorkName(kind),ShowNewFolderButton=true}){
            if(dialog.ShowDialog(this)!=DialogResult.OK)return;
            var dir=Path.GetFullPath(dialog.SelectedPath).TrimEnd('\\');
            if(!GalleryProfile.LocalDirectory(dir))throw new ApplicationException("Выберите доступную локальную папку вне каталога программы.");
            int slot=kind==WorkKind.Move?SourceSlot(dir,catalog.Root,GalleryProfile.Load(library)):0;
            var text=T("Выбрано")+"  "+GalleryCount(files.Length)+"\n"+dir+"\n\n"+
                T(kind==WorkKind.Move?"Файлы с занятыми именами будут пропущены.":"Если имя занято, копия получит новый номер.");
            if(slot!=0)text+="\n"+T("Папка будет подключена к галерее.");
            if(!Confirm(WorkName(kind),text))return;
            RunProgress(kind,files,dir,limit);
        }
    }
    private void SearchInside(){
        string query=GalleryQuery.Trim();
        if(query.Length==0){StartSearch();Notice(T("Введите запрос для поиска."));return;}
        var scope=filter;scope.Query=null;scope.Hits=null;
        var list=files.Where(f=>f.Type==null&&scope.Match(f,library)).ToArray();
        if(list.Length==0){Notice(T("Ничего не найдено"));return;}
        RunProgress(WorkKind.ReadText,list,query,0);
    }
    private sealed class GalleryProgressDialog:OptionsDialog {
        private readonly CancellationTokenSource stop;
        private readonly DesktopButton command;
        private readonly DesktopLabel errorTitle;
        private readonly ReadField errors;
        private readonly TextBox log;
        private readonly WorkKind kind;
        private readonly int total;
        private readonly Panel meter;
        private int completed;
        private string summary,detail,count;
        private bool working=true;
        internal GalleryProgressDialog(Shell owner,WorkKind work,string target,int length,CancellationTokenSource cancellation)
            :base(owner,owner.WorkName(work).TrimEnd('…'),492,166){
            kind=work;stop=cancellation;total=length;
            summary=L(work==WorkKind.ReadText?"Поиск в галерее":"Папка назначения");detail=target;
            meter=new Panel{TabStop=false,AccessibleRole=AccessibleRole.ProgressBar,AccessibleName=Text,BackColor=palette.paper};
            meter.Paint+=(s,e)=>PaintMeter(e.Graphics);
            errorTitle=new DesktopLabel{Visible=false,ForeColor=palette.ink,Font=host.Face(15,true),
                Tracking=host.ui["tracking"]*host.baseScale};
            log=new TextBox{AccessibleName=L("Ошибки"),ForeColor=palette.sub,Font=host.Face(13)};
            errors=new ReadField(palette,log){Visible=false,TabIndex=1};
            command=new DesktopButton(palette){Text=L("Отмена"),AccessibleName=L("Отмена"),TabIndex=0};
            Controls.AddRange(new Control[]{meter,errorTitle,errors,command});
            CancelButton=command;command.DialogResult=DialogResult.None;
            command.Click+=(s,e)=>{if(working)Cancel();else Close();};
            FormClosing+=(s,e)=>{
                if(working){e.Cancel=true;DialogResult=DialogResult.None;Cancel();}
            };
            Report(0);Arrange(0);FooterRule(command);
        }
        private void Arrange(int lines){
            int pad=host.Inset(20),gap=host.ui.Gap,w=Math.Min(width,host.Unit(BodyLimit.Width)),inner=w-2*pad;
            int h=Math.Max(host.FieldHeight,host.Unit(command.Font.Height)+10);
            int bar=host.PairHeight(46)+gap+5;
            int footer=host.Inset(16)+14;
            int y=host.Inset(16);
            meter.Bounds=BodyAt(pad,y,inner,bar);y+=bar;
            if(lines>0){
                y+=host.Inset(14);
                int label=Math.Max(22,host.Unit(errorTitle.Font.Height)+3);
                errorTitle.Bounds=BodyAt(pad,y,inner,label);y+=label+gap;
                int rows=Math.Min(9,Math.Max(3,lines*3-1));
                int desired=host.Unit(rows*log.Font.Height)+24;
                int height=Math.Max(68,Math.Min(desired,host.Unit(BodyLimit.Height)-y-h-pad-footer));
                errors.Bounds=BodyAt(pad,y,inner,height);y+=height;
                errorTitle.Visible=errors.Visible=true;
            }
            y+=footer;
            int bw=ActionWidth(host.Px(w)-2*host.Px(pad),command);
            command.Bounds=R(host.Px(w)-host.Px(pad)-bw,BodyTop+host.Px(y),bw,host.Px(h));
            FitBody(host.Px(w),command.Bottom+host.Px(pad)-BodyTop);
        }
        private void PaintMeter(Graphics g){
            var labels=host.desktopText;
            int width=meter.ClientSize.Width,bar=Math.Max(3,host.Px(5)),top=meter.Height-bar,h=top-host.Px(host.ui.Gap);
            int amount=Math.Min(width/2,labels.Width(g,count,Font)+host.Px(4));
            PrintPair(labels,g,R(0,0,width-amount-host.Px(8),h),summary,detail,host.Face(15,true),host.Face(13),
                palette.ink,palette.sub,host.scale,host.LineGap);
            labels.Print(g,count,Font,R(width-amount,0,amount,h),palette.sub,2,true);
            g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
            void PaintBar(int span,Color color){
                if(span<2)return;
                using(var path=Rounded(R(0,top,span,bar),bar/2))
                using(var brush=new SolidBrush(color))g.FillPath(brush,path);
            }
            PaintBar(width,Blend(palette.paper,palette.ink,.16));
            if(completed>0)PaintBar(Math.Max(2,(int)Math.Round(width*(double)completed/total)),palette.accent);
        }
        private void Cancel(){
            if(stop.IsCancellationRequested)return;
            stop.Cancel();command.Enabled=false;
            summary=L("Отмена")+"…";Report(completed);
        }
        internal void Report(int n){
            if(IsDisposed||!working||n<completed)return;
            completed=Math.Min(total,n);
            count=host.GalleryCount(completed)+" / "+host.GalleryCount(total);
            meter.AccessibleDescription=summary+" · "+detail+" · "+count;
            meter.Invalidate();
        }
        internal void Finish(BatchResult result){
            if(IsDisposed||!working)return;
            int lines=0;
            if(result==null){
                summary=L(stop.IsCancellationRequested?"Отменено":"Не удалось выполнить действие.");
                detail=L(kind==WorkKind.ReadText?"Проверьте язык распознавания в Windows.":"Проверьте доступ к папке.");
            }else{
                summary=result.Canceled?L("Отменено"):L(kind==WorkKind.ReadText?"Совпадений в тексте":
                    kind==WorkKind.Move?"Перемещено":"Сохранено копий")+"  "+host.GalleryCount(result.Successful);
                if(result.Skipped!=0||result.Renamed!=0){
                    detail=string.Join("   ·   ",new[]{result.Skipped>0?L("Пропущено")+"  "+host.GalleryCount(result.Skipped):null,
                        result.Renamed>0?L("Переименовано")+"  "+host.GalleryCount(result.Renamed):null}.Where(s=>s!=null));
                }
                lines=result.Errors.Count;
                if(lines>0){
                    errorTitle.Text=L("Ошибки")+"  ·  "+(lines<result.Skipped?L("первые")+" ":"")+host.GalleryCount(lines);
                    log.Text=string.Join("\r\n\r\n",result.Errors.Select(e=>e.name+"\r\n"+L(e.error)));
                    log.Select(0,0);
                }
            }
            Report(Math.Max(completed,result?.Completed??0));working=false;
            command.Text=command.AccessibleName=L("Закрыть");command.Enabled=true;AcceptButton=command;
            Arrange(lines);
        }
    }
    private void RunProgress(WorkKind kind,MediaFile[] snapshot,string value,int limit){
        if(runningBatch||recycling||!historyEnabled||snapshot.Length==0)return;
        int generation=catalog.Revision;string root=catalog.Root,tag=Locale.Name;
        bool reading=kind==WorkKind.ReadText;
        var expected=library;
        using(var stop=new CancellationTokenSource())
        using(var d=new GalleryProgressDialog(this,kind,value,snapshot.Length,stop)){
            IProgress<int> progress=new Progress<int>(d.Report);
            runningBatch=true;batchStop=stop;
            BatchResult result=null;
            d.Shown+=async (s,e)=>{
                try{
                    result=await Task.Run(()=>RunBatch(kind,snapshot,value,limit,tag,root,progress,stop.Token,expected));
                }catch(Exception ex){
                    if(!stop.IsCancellationRequested)Program.Log(ex);
                }finally{
                    if(!d.IsDisposed){
                        d.Finish(result);
                        if(closing||stop.IsCancellationRequested||reading&&result!=null&&result.Skipped==0)d.Close();
                    }
                }
            };
            try{d.ShowDialog(this);}
            finally{
                runningBatch=false;batchStop=null;
                if(ready&&!closing&&generation==catalog.Revision){
                    if(reading&&result!=null&&!result.Canceled&&GalleryQuery.Trim()==value)
                        SetFilter(f=>{f.Hits=result.Matches;return f;});
                    if(kind==WorkKind.Move&&result!=null){
                        foreach(var move in result.Moved){
                            if(lastSaved==move.before)lastSaved=move.after;
                            if(clipboardFile==move.before)clipboardFile=move.after;
                        }
                        LoadOptions(true);
                    }
                    if(!reading||refreshNext){refreshNext=false;RefreshFiles(true);}
                }
            }
        }
    }
 }
}
