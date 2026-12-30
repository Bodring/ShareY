#if PREVIEW_TEST
using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private HashSet<string> languageReview;
    private Rectangle? reviewColumn;
    private int reviewedFields;
    private Size? numberSize;
    private void ReviewNumber(string key,Rectangle field,string text){
        if(languageReview==null)return;
        if(!numberSize.HasValue)numberSize=field.Size;
        if(field.Size!=numberSize.Value||field.Height!=InputHeight)
            languageReview.Add($"numeric column {language} {logicalW} {page} {key} {numberSize} {field.Size}");
        ReviewText(text,field.Width-16,14,true);
    }
    private void ReviewChoice(string id,Rectangle field,string text){
        if(languageReview==null)return;
        var actual=D(field);
        if(!reviewColumn.HasValue)reviewColumn=actual;
        var first=reviewColumn.Value;
        if(first.X!=actual.X||first.Right!=actual.Right||field.Height!=InputHeight)
            languageReview.Add($"column\t{language}\t{logicalW}\t{page}\t{id}\t{first}\t{actual}");
        ReviewText(text,field.Width-37,14,false);
        reviewedFields++;
    }
    private void ReviewText(string text,int width,int size,bool strong,string role=null){
        if(languageReview==null||string.IsNullOrEmpty(text))return;
        bool personal=text.Contains("\\")||text.IndexOf(".png",StringComparison.OrdinalIgnoreCase)>=0||
            text.IndexOf(".mp4",StringComparison.OrdinalIgnoreCase)>=0||text.IndexOf(".jp",StringComparison.OrdinalIgnoreCase)>=0||
            text.IndexOf(".gif",StringComparison.OrdinalIgnoreCase)>=0||text.Contains(".txt")||text.Contains("Пример ")||text.Contains("Рассвет");
        if(personal)return;
        bool russian=language!=0&&text.Any(ch=>ch>='\u0400'&&ch<='\u04ff');
        int need=width<=0?0:Measure(text,size,strong,role);
        if(russian||need>width+1)languageReview.Add($"{(russian?"RU":"fit")}\t{language}\t{logicalW}\t{page}\t{need}\t{width}\t{text}");
    }
    // Inspect the actual child controls after WinForms lays out the viewport.
    // Vertical scrolling is intentional. Horizontal clipping and obscured
    // footer actions are not.
    private void ReviewEditor(OptionsDialog form,string name,Action<bool,string> check){
        using(form){
            form.Show(this);form.Refresh();
            using(var g=form.CreateGraphics()){
                void Visit(Control panel){
                    var siblings=panel.Controls.Cast<Control>().Where(c=>c.Visible&&!(c is DialogScroll)).ToArray();
                    foreach(var item in siblings){
                        var label=item is DialogHeader?form.Text:item.Text;
                        if(item is TextBox)continue;
                        if(item.Left<0||item.Right>panel.ClientSize.Width||item.Width<=0||item.Height<=0||
                            siblings.Any(peer=>peer!=item&&peer.Bounds.IntersectsWith(item.Bounds)))
                            languageReview.Add($"bounds\t{language}\t{logicalW}\t{name}\t{item.GetType().Name}\t{item.Bounds}");
                        if(!string.IsNullOrEmpty(label)){
                            ReviewText(label,0,0,false);
                            int available=item.Width;
                            if(item is DialogHeader)available=item.Controls[0].Left-Px(Inset(20))*3/2;
                            else if(item is DialogChoice)available-=2+(int)Math.Round(16*c.Zoom)+(int)Math.Round(8*c.Zoom);
                            else if(item is DesktopButton)available-=6;
                            if(item is DialogParagraph
                                ?TextRenderer.MeasureText(label,item.Font,new Size(available,32767),paragraphStyle).Height>item.Height
                                :desktopText.Width(g,label,item.Font)>available+1)
                                languageReview.Add($"fit\t{language}\t{logicalW}\t{name}\t{available}\t{label}");
                        }
                        Visit(item);
                    }
                }
                Visit(form);
            }
            bool Inside(IButtonControl button)=>button is Control action&&action.Visible&&
                form.ClientRectangle.Contains(form.RectangleToClient(action.RectangleToScreen(action.ClientRectangle)));
            check(Screen.FromControl(this).WorkingArea.Contains(form.Bounds)&&Inside(form.AcceptButton)&&Inside(form.CancelButton)&&
                (!(form is ExpiryDialog expiry)||Inside(expiry.Approve)),
                "compact editor with visible actions "+language+" "+name);
        }
    }
    private async Task TestLocales(Action<bool,string> check,Action<string> say,Action<string> snap,
        Action<Keys> key,Func<Func<bool>,Task> until,string dir){
        if(!Program.Quiet||Value("Keys")!=0||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        var initial=Bounds;
        var screens=new[]{"label","gallery","record","settings","region","after","binds","format","files","profiles","look","colors","video","browser","about","cloud"};
        string[] terms={"вес файла","file size","dateigröße","tamaño de archivo","taille du fichier","文件大小"};
        var widths=new[]{1110,798,610,590};
        int tested=0,controls=0;var problems=new HashSet<string>();
        try{
            var displays=Screen.AllScreens.OrderBy(s=>s.Bounds.Width);
            var monitor=Environment.GetEnvironmentVariable("SHAREY_QA_LANGUAGES")=="144"?displays.Last():displays.First();
            Location=new Point(monitor.WorkingArea.Left+12,monitor.WorkingArea.Top+12);
            await Task.Delay(240);SetMinimum();Refresh();
            say("Language test DPI="+GetDpiForWindow(Handle));
            for(int i=1;i<=6;i++){
                int lang=i%6;
                Navigate("label");key(Keys.Control|Keys.K);
                check(search.Visible&&search.BackColor.ToArgb()==c.SearchSurface.ToArgb()&&
                    D(SearchTextArea).Contains(search.Bounds)&&(!c.LightPaper||search.BackColor.ToArgb()==Color.White.ToArgb()&&
                    Contrast(searchHint,search.BackColor)>=4.5&&Contrast(search.ForeColor,search.BackColor)>=4.5),
                    "coherent search input and frame "+languages[language]);
                foreach(string name in languages){
                    search.Text=name;Refresh();
                    check(spots.Any(s=>s.id.StartsWith("result-")&&s.name.StartsWith(T("Язык")+" ")),"Ctrl+K finds "+name+" in "+languages[language]);
                }
                search.Text=languages[lang];Refresh();key(Keys.Enter);Refresh();
                check(page=="settings"&&focusId=="lang"&&content.Contains(spots.Single(s=>s.id=="lang").r),
                    "Ctrl+K jumps to language selection "+lang);
                key(Keys.Enter);await until(()=>popup?.Visible==true);
                var options=popup.Items.OfType<MenuItemView>().ToArray();
                check(options.Select(item=>item.AccessibleName).SequenceEqual(languages)&&options.All(item=>item.Enabled),
                    "language menu preserves the six native names in "+languages[language]);
                check(options.Count(item=>item.Checked)==1&&options[language].Checked,
                    "language menu marks the active language "+language);
                using(var image=MenuFrame(popup))image.Save(Path.Combine(dir,"autonyms-"+language+"-"+GetDpiForWindow(Handle)+".png"),
                    System.Drawing.Imaging.ImageFormat.Png);
                options[lang].PerformClick();
                if(popup?.Visible==true)popup.Close();
                await until(()=>language==lang);Refresh();
                check(spots.Single(s=>s.id=="lang").name==T("Язык")+" · "+languages[lang],
                    "current language is shown by its native name "+lang);
                Navigate("label");SendTargets();Refresh();
                const string warning="Сначала завершите текущий захват.";
                check(ColdLabel(warning,lang)==T(warning)&&(lang==0||T(warning)!=warning)&&
                    ColdLabel("unknown test warning",lang)=="unknown test warning","tray warning uses the selected language "+lang);
                check((lang==0?words.Count==0:words.Count>250)&&T("Галерея")!=""&&
                    (lang==0||T("Предыдущий")!="Предыдущий"&&T("Сохранено")!="Сохранено"&&T("Сбросить параметр")!="Сбросить параметр"),
                    "active dictionary "+languages[lang]+" entries="+words.Count);
                foreach(var field in InterfaceValues.Fields)ReviewTranslation(field.Title);
                foreach(string group in InterfaceValues.Groups)ReviewTranslation(group);
                check(BuildLabel=="ShareY · 1.0.0 · Windows x64"&&Program.DisplayVersion=="1.0.0",
                    "stable application and About labels "+languages[lang]);
                foreach(string item in new[]{"Есть копия","Частичная копия","Копировать версию","Копировать отчёт","Последний захват области",
                    "От команды до рамки","Отсчёт после выделения","В оперативной памяти","Выделенная память"})ReviewTranslation(item);
                void ReviewTranslation(string source){
                    if(lang!=0&&T(source)==source)problems.Add("Missing tuning translation "+source+" "+lang);
                }
                string bin=new[]{"корзина","recycle bin","Papierkorb","papelera","corbeille","回收站"}[lang];
                ReviewTranslation("Снимки к очистке");
                ReviewTranslation("Срок хранения истёк. При следующей проверке эти снимки могут попасть в корзину.");
                key(Keys.Control|Keys.K);search.Text=bin;Refresh();
                check(spots.Any(s=>s.id.StartsWith("result-")&&s.name.StartsWith(T("Автоочистка снимков")+" ")),
                    "Ctrl+K finds automatic cleanup by localized recycle bin alias "+bin);
                search.Text=T("Срок хранения");Refresh();
                check(spots.Any(s=>s.id.StartsWith("result-")&&s.name.StartsWith(T("Автоочистка снимков")+" ")),
                    "Ctrl+K still accepts the previous retention name "+language);
                search.Text=terms[lang];Refresh();
                check(spots.Any(s=>s.id=="result-0"),"localized Ctrl+K "+terms[lang]);
                key(Keys.Enter);Refresh();
                check(page=="format"&&focusId!=null&&focusId.Contains("Quality"),"localized term focuses quality "+lang);
                key(Keys.Escape);Refresh();
                foreach(int width in widths){
                    Size=width==590?MinimumSize:new Size((int)Math.Round(width*baseScale),(int)Math.Round((width==1110?790:width==798?646:540)*baseScale));
                    foreach(string next in screens){
                        Navigate(next);Refresh();
                        if(next=="look")await until(()=>look!=null&&!lookPending);
                        if(next=="gallery")await until(()=>!refreshActive&&pendingPictures.Count==0);
                        if(next=="region")await until(()=>!barPending);
                        if(next=="format")await until(()=>encodePreview==null);
                        if(next=="settings")await until(()=>!systemWaiting);
                        if(next=="browser"){await until(()=>!browserBusy);browserDetails=browserRows.FirstOrDefault();}
                        Refresh();
                        ScrollTo(0);reviewColumn=null;numberSize=null;languageReview=problems;
                        if(next=="gallery"){
                            bool previous=galleryList;int originalZoom=galleryZoom;
                            try{
                                galleryList=true;
                                for(int zoom=0;zoom<4;zoom++){
                                    galleryZoom=zoom;Refresh();
                                    var columns=ListColumns(gallery.Width);
                                    if(columns.name<76||columns.left<=21||columns.date<=0||columns.left+columns.name+columns.kind+
                                        (columns.kind==0?14:28)+columns.date+91!=gallery.Width||gallery.Step<MinimumListStep)
                                        problems.Add($"gallery columns {lang} {width} {gallery.Width} zoom {zoom}");
                                }
                            }finally{galleryList=previous;galleryZoom=originalZoom;Refresh();}
                        }
                        if(next=="settings"&&width==590){
                            ReviewEditor(new ProfileDialog(this,0,false),"profile",check);
                            ReviewEditor(new FolderDialog(this),"folder",check);
                            ReviewEditor(new KeyDialog(this,0),"shortcut",check);
                            ReviewEditor(new ThemeConflict(this,"Demo"),"theme-conflict",check);
                            ReviewEditor(new ExpiryDialog(this,7,0,""),"cleanup-empty",check);
                            ReviewEditor(new ExpiryDialog(this,30,-2,""),"cleanup-paused",check);
                            ReviewEditor(new ExpiryDialog(this,90,34,string.Join("\n",Enumerable.Range(1,34)
                                .Select(i=>"Capture-"+i+".png"))+"\n"),"cleanup-samples",check);
                        }
                        if(next=="settings"&&width!=798){
                            using(var sidebar=new SidebarDialog(this))
                            using(var tools=new ToolsDialog(this,StandardTools(false),0)){
                                void ReviewOrder(OrderEditor form,string id){
                                    form.ReviewLabels();
                                    if(!form.TestBounds())problems.Add($"bounds\t{lang}\t{width}\t{id}");
                                    if(lang==2&&width==610){
                                        if(!form.Visible)form.Show(this);
                                        CheckOrderFrame(form,"locale-"+lang+"-"+id+"-"+GetDpiForWindow(Handle),check);
                                    }
                                }
                                ReviewOrder(sidebar,"sidebar-main");sidebar.Group(true);ReviewOrder(sidebar,"sidebar-settings");
                                ReviewOrder(tools,"tools-dialog");
                            }
                        }
                        if(next=="label"||next=="region"){
                            Refresh();
                            if(next=="label")captureMore=true;else regionAdvanced=true;
                            Refresh();
                        }
                        if(next=="binds"){
                            int previousTab=keyTab,previousConflicts=conflicts;
                            try{
                                for(int tab=0;tab<4;tab++){
                                    conflicts=tab==0?255:0;keyTab=tab;ScrollTo(0);Refresh();
                                    if(maxScroll>0){ScrollTo(maxScroll);Refresh();}
                                }
                            }finally{conflicts=previousConflicts;keyTab=previousTab;ScrollTo(0);}
                        }
                        if(next=="video"){
                            foreach(bool gif in new[]{false,true}){
                                movieGif=gif;
                                foreach(bool expanded in new[]{true,false}){
                                    QualityExpanded=expanded;
                                    Refresh();
                                    if(reviewColumn.HasValue)foreach(var field in VideoFields)
                                        foreach(var v in VideoChoices(field))
                                            ReviewText(VideoLabel(field,v),Unit(reviewColumn.Value.Width)-37,14,false);
                                }
                            }
                            movieGif=false;QualityExpanded=true;
                        }
                        if(next=="settings"){diagnosticOpen=true;lastTimings=new long[]{9500,15100,39000,40000,45000};}
                        for(int round=0;round<14;round++){
                            Refresh();
                            if(spots.Any(s=>s.r.Width<=0||s.r.Height<=0||s.r.Left<0||s.r.Right>logicalW||string.IsNullOrWhiteSpace(s.name))){
                                var bad=spots.First(s=>s.r.Width<=0||s.r.Height<=0||s.r.Left<0||s.r.Right>logicalW||string.IsNullOrWhiteSpace(s.name));
                                problems.Add($"bounds\t{lang}\t{width}\t{next}\t{bad.id}\t{bad.r}\t{bad.name}");
                            }
                            foreach(var spot in spots){
                                if(spot.media==null)ReviewText(spot.name,0,0,false);
                                controls++;
                            }
                            if(round==0&&(next=="label"&&width==1110||next=="video"&&width==610||lang==2&&width==610&&(next=="settings"||next=="region"||next=="look")))
                                snap("locale-"+lang+"-"+next+"-"+width+"-"+GetDpiForWindow(Handle));
                            if(scroll==maxScroll||next=="gallery")break;
                            ScrollTo(Math.Min(maxScroll,scroll+Math.Max(180,content.Height-92)));
                        }
                        if(next=="label")captureMore=false;
                        if(next=="settings"){diagnosticOpen=false;lastTimings=null;}
                        if(next=="region")regionAdvanced=false;
                        languageReview=null;tested++;
                        if(next=="video")fineTuning[0]=fineTuning[1]=null;
                    }
                }
                say("Views "+tested+" controls "+controls);
            }
            int issues=problems.Count(s=>s.StartsWith("RU\t")||s.StartsWith("bounds\t")||s.StartsWith("column\t"));
            check(reviewedFields>=languages.Length*widths.Length*20,"aligned dropdown columns including MP4, GIF, advanced and appearance fields, measured "+reviewedFields);
            say("Locale diagnostics="+problems.Count+" untranslated/bounds="+issues);
            check(problems.Count==0&&tested==screens.Length*widths.Length*languages.Length,$"six languages, {screens.Length} routes, {widths.Length} widths, label fit and bounds");
        }finally{
            languageReview=null;
            File.WriteAllLines(Path.Combine(dir,"layout-review.tsv"),problems.OrderBy(s=>s),Encoding.UTF8);
            Navigate("label");
            if(language!=0){Apply(("LanguageId",0));await until(()=>language==0);}
            Bounds=initial;SetMinimum();SendTargets();Refresh();
        }
    }
 }
}
#endif
