using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private void SelectionBar(int x,int w){
        int y=galleryArea.Bottom+14;
        Line(x,y-8,x+w,y-8,c.line);
        var close=R(x,y,32,36);
        Button("gallery-clear",close,T("Снять выделение"),Deselect,c.button);
        IconAt("close",x+9,y+11,14);
        int right=x+w;
        var target=selectedFiles.Count==1?catalog.Find(selectedFiles.First()):null;
        bool compare=selectedFiles.Count==2&&selectedFiles.All(id=>catalog.Find(id)?.Type==null);
        int rowSize=w>=450&&(target!=null||compare||w>=548)?13:0;
        void ActionButton(string id,string label,int width,Action action,string icon=null,bool primary=false){
            right-=width;
            Command(id,R(right,y,width,36),icon,label,action,primary:primary,size:13,rowSize:label=="•••"?0:rowSize);
            right-=7;
        }
        ActionButton("selection-more","•••",41,()=>SelectionMenu("selection-more",Selection()));
        if(target!=null){
            if(w>=660&&target.Type==null)ActionButton("selection-ocr","Скопировать текст",157,()=>Edit(target,true),"copy-text");
            if(w>=516&&target.Type==null)ActionButton("selection-edit","Разметить",120,()=>Edit(target),"tool-freehand");
            ActionButton("selection-open","Открыть",105,()=>View(target),null,true);
        }else if(compare){
            ActionButton("compare","Сравнить",110,()=>{var pair=Selection();if(pair.Length==2)ShowPhotos(pair[0],pair[1]);},null,true);
        }else if(w>=548)ActionButton("selection-album","В подборку",123,()=>AddToAlbum(Selection(),"selection-album"));
        if(w>=450)ActionButton("selection-copy","Копировать",119,()=>CopyGallery(Selection(),false),"copy");
        string count=GalleryCount(selectedFiles.Count);
        string labelText=T("Выбрано")+"  "+count;
        Label(Measure(labelText,14,true)<right-x-53?labelText:count,R(x+45,y,right-x-48,36),14,c.ink,true);
    }
    private void ShowFileMenu(MediaFile f,string anchor=null){
        if(!selectedFiles.Contains(f.Id))SelectFile(f,Keys.None);
        SelectionMenu(anchor,Selection());
    }
    private void SelectionMenu(string anchor,MediaFile[] selected){
        if(selected.Length==0)return;
        var f=selected[0];bool one=selected.Length==1;
        var entries=new List<MenuRow>();
        MenuRow Command(string label,Action action,string key=null,bool split=false,string icon=null)=>
            new MenuRow(T(label),action,icon:icon,keys:key){divider=split};
        string target=one?Path.GetFileName(f.Path):T("Выбрано")+"  "+GalleryCount(selected.Length);
        entries.Add(new MenuRow(target.Length>48?target.Substring(0,45)+"…":target,null));
        bool photo=one&&f.Type==null;
        if(one)entries.Add(Command("Открыть",()=>View(f),"Enter",icon:"open"));
        if(photo){
            entries.Add(Command("Разметить",()=>Edit(f),"E",icon:"tool-freehand"));
            var tools=new List<MenuRow>{
                Command("Скопировать текст",()=>Edit(f,true),"Ctrl+T",icon:"copy-text"),
                Command("Считать QR-код",()=>Codes(f),"Ctrl+Shift+Q",icon:"qr"),
                Command("Линейка на снимке",()=>Edit(f,false,ImageTool.Measure),"U",icon:"tool-line"),
                Command("Найти личные данные",()=>Edit(f,false,ImageTool.Redact),"Ctrl+Shift+B",icon:"tool-blur")
            };
            var original=ImageLinks.Original(catalog,f);
            if(original!=null){
                tools.Add(Command("Открыть оригинал",()=>View(original),split:true));
                tools.Add(Command("Сравнить с оригиналом",()=>ShowPhotos(original,f)));
            }
            entries.Add(new MenuRow(T("Инструменты снимка"),null,icon:"settings"){children=tools});
            entries.Add(Command("Копировать изображение",()=>Guard(()=>CopyFile(f)),split:true,icon:"tool-image"));
            entries.Add(CopyFormats(f,n=>CopyAs(f,n)));
        }
        if(selected.Length==2&&selected.All(a=>a.Type==null))
            entries.Add(Command("Сравнить",()=>ShowPhotos(selected[0],selected[1])));
        entries.Add(Command("Копировать файлы",()=>CopyGallery(selected,false),"Ctrl+C",!photo&&entries.Count>1,"copy"));
        entries.Add(Command(one?"Копировать путь":"Копировать пути",()=>CopyGallery(selected,true),"Ctrl+Shift+C",icon:"copy-path"));
        entries.Add(Command(selected.All(item=>(library.Mask(item.Path)&1)!=0)?"Убрать из избранного":"В избранное",()=>ToggleStars(selected),"F",true,"star"));
        if(photo)entries.Add(Command(references.ContainsKey(f.Id)?"Открепить":"Закрепить поверх окон",()=>Guard(()=>FloatPhoto(f)),"P",icon:"pin"));
        entries.Add(Command("В подборку",()=>AddToAlbum(selected,anchor),icon:"folder-add"));
        if(filter.Bucket>0){int id=filter.Bucket;entries.Add(Command("Убрать из подборки",()=>Mark(selected,id,false)));}
        var actions=new List<MenuRow>();
        if(one){
            if(filter.Constrained||filter.Bucket>=0||filter.Oldest||filter.ByApp)entries.Add(Command("Показать в хронологии",()=>ShowInHistory(f)));
            entries.Add(Command("Показать в папке",()=>Reveal(f),"Ctrl+Enter",true,"open-folder"));
            actions.Add(Command("Открыть в Windows",()=>OpenInWindows(f),"Ctrl+O"));
            actions.Add(Command("Переименовать",()=>RenameFile(f),"F2"));
        }
        actions.Add(Command("Копировать в папку…",()=>ChooseDestination(WorkKind.Copy,selected),split:one));
        if(selected.Any(a=>a.Type==null))actions.Add(Command("Экспортировать копии…",()=>ChooseExport(anchor,selected)));
        actions.Add(Command("Переместить оригиналы…",()=>ChooseDestination(WorkKind.Move,selected)));
        entries.Add(new MenuRow(T(one?"Действия с файлом":"Действия с файлами"),null,icon:"folder-settings"){children=actions,divider=!one});
        entries.Add(Command("В корзину",()=>Trash(selected),"Del",icon:"delete"));
        MenuRows(anchor,entries);
    }
    private MenuRow CopyFormats(MediaFile file,Action<int> copy){
        bool canEncode=file.Length<=24*1024*1024;
        return new MenuRow(T("Копировать как…"),null,icon:"copy"){children=new List<MenuRow>{
            new MenuRow("Base64",canEncode?(Action)(()=>copy(0)):null),
            new MenuRow("Data URI",canEncode?(Action)(()=>copy(1)):null),
            new MenuRow("Markdown",()=>copy(2))
        }};
    }
    private void OpenInWindows(MediaFile file){
        Validate(file);
        var target=new ProcessStartInfo(file.Path){UseShellExecute=true,Verb="open"};
#if PREVIEW_TEST
        if(Program.Quiet){testLaunch=target;return;}
#endif
        Process.Start(target)?.Dispose();
    }
    private void RenameFile(MediaFile file){
        var name=AskName("Переименовать",Path.GetFileName(file.Path),165,true);
        if(name==null)return;
        RenameTo(file,name);
    }
    private void RenameTo(MediaFile file,string name){
        RequireGalleryEdit();
        Validate(file);
        var profile=GalleryProfile.Load(library);profile.Writable();
        var next=catalog.Rename(file,name);
        if(file.Path==next)return;
        try{
            CommitMove(file,next,file.Id,profile);
            library=profile;Invalidate();
        }finally{catalog.Touch(next);RefreshFiles(true);}
    }
#if PREVIEW_TEST
    private string lastCopyTest;
    private ProcessStartInfo testLaunch;
#endif
    private void CopyGallery(MediaFile[] selected,bool paths)=>Guard(async ()=>{
        if(selected.Length==0)return;
        if(!paths&&selected.Length==1&&selected[0].Type=="gif"){await CopyFile(selected[0]);return;}
        await QueueCopy(null,async (current,sequence)=>{
            var data=await TransferData(selected,paths);
            if(data==null||!current())return false;
#if PREVIEW_TEST
            if(Program.Quiet)lastCopyTest=paths?data.GetText():ReadDropFiles(data);
            else
#endif
            if(!await PublishCopy(data,current,sequence,()=>TransferData(selected,paths)))return false;
            Notice(T(paths?"Скопировано путей":"Скопировано файлов")+"  ·  "+GalleryCount(selected.Length));
            return true;
        });
    });
    [DllImport("ShareY.Core.dll",CallingConvention=CallingConvention.Winapi,CharSet=CharSet.Unicode,ExactSpelling=true)]
    private static extern int PV_Recycle(SafeFileHandle handle,string path,string root);
    private bool recycling;
    private bool RecycleBusy=>recycling||runningBatch||refreshActive||fileGesture!=null||outgoing!=null;
    // Scans may relocate marks. Both the confirmation and the drag loop
    // can dispatch UI commands, so check again when the dialog returns.
    private bool CanRecycle(int count){
        if(count==0||!ready||closing||!historyEnabled)return false;
        if(!RecycleBusy)return true;
        Notice(T(GalleryBusy),true);
        return false;
    }
    // The native identity record can only describe lengths through UINT32_MAX.
    // State the exclusion before confirming instead of promising to move them.
    private const string RecycleSizeLimit="Файлы от 4 ГиБ останутся на диске.";
    private static MediaFile[] RecycleSelection(MediaFile[] items,out int skipped){
        skipped=items.Count(file=>file.Length>uint.MaxValue);
        return skipped==0?items:items.Where(file=>file.Length<=uint.MaxValue).ToArray();
    }
    private void Trash(MediaFile[] selected){
        if(!CanRecycle(selected.Length))return;
        selected=RecycleSelection(selected,out int skipped);
        if(selected.Length==0){Notice(T(RecycleSizeLimit),true);return;}
        string names=string.Join(Environment.NewLine,selected.Take(5).Select(f=>Path.GetFileName(f.Path)))+(selected.Length>5?"\n…":"");
        var plan=GalleryProfile.Load(library);
        if(plan.Damaged){Warn(T("Не удалось прочитать список подборок. Исходный список сохранён без изменений."));return;}
        int favorites=selected.Count(f=>(plan.Mask(f.Path)&1)!=0);
        string text=T(selected.Length==1?"Переместить файл в корзину?":"Переместить файлы в корзину?")+"\n"+T("Выбрано")+"  "+GalleryCount(selected.Length)+
            (favorites==0?"":"\n"+T("Избранное")+"  "+GalleryCount(favorites))+
            (skipped==0?"":"\n"+T(RecycleSizeLimit))+"\n\n"+names;
        if(Confirm("В корзину",text))Guard(()=>RecycleFiles(selected,plan));
    }
    // IFileOperation needs an STA. A pool thread may already be in the MTA.
    // Start one short-lived worker per batch, never one per file.
    private static Task<int> RecycleOnSta(Func<int> action){
        var result=new TaskCompletionSource<int>(TaskCreationOptions.RunContinuationsAsynchronously);
        var worker=new Thread(()=>{
            try{result.SetResult(action());}
            catch(Exception e){result.SetException(e);}
        }){IsBackground=true,Name="ShareY · Recycle"};
        worker.SetApartmentState(ApartmentState.STA);
        worker.Start();
        return result.Task;
    }
    private async Task<int> RecycleFiles(MediaFile[] snapshot,GalleryProfile plan=null){
        if(!CanRecycle(snapshot.Length))return 0;
        int generation=catalog.Revision;
        if(plan==null)plan=GalleryProfile.Load(library);
        recycling=true;
        try{
            bool marksChanged=false;
            int count=await RecycleOnSta(()=>{
                int moved=0;
                using(var held=plan.HoldConfirmed())
                foreach(var f in snapshot){
                    if(generation!=catalog.Revision)break;
                    if(catalog.Find(f.Id)!=f||!GalleryProfile.LocalDirectory(f.Root))continue;
                    // There is no handle to hold on a clean installation.
                    // Stop if an index appeared since the question was asked.
                    if(held==null)plan.HoldConfirmed()?.Dispose();
                    int code;
                    try{
                        using(var stream=f.Open(FileShare.Read|FileShare.Delete)){
                            code=PV_Recycle(stream.SafeFileHandle,f.Path,f.Root);
                        }
                    }catch(IOException){continue;}catch(UnauthorizedAccessException){continue;}
#if PREVIEW_TEST
                    if(code!=2)continue;
#else
                    if(code!=1)continue;
#endif
                    moved++;
                    // Marks are path-based. A different file created later
                    // under this name must not inherit a deleted file's tags.
                    if(plan.Mask(f.Path)!=0&&!File.Exists(f.Path))marksChanged|=plan.Tags.Remove(f.Path);
                }
                // Release the read lock first. Save rechecks the index digest.
                if(marksChanged)plan.Save();
                return moved;
            });
            if(!ready||closing||generation!=catalog.Revision)return count;
            if(marksChanged)library=GalleryProfile.Load(library);
            if(count==0)Notice(T("Не удалось переместить файлы в корзину."),true);
            else Notice(T("В корзине")+"  ·  "+GalleryCount(count)+
                (count<snapshot.Length?" / "+GalleryCount(snapshot.Length):""),count<snapshot.Length);
            return count;
        }finally{
            recycling=false;
            if(ready&&!closing){refreshNext=false;RefreshFiles(true);}
        }
    }
 }
}
