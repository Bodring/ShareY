using System;
using System.Drawing;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private sealed class ReportDialog : OptionsDialog {
        internal ReportDialog(Shell owner,string title,string report,bool ask=false):base(owner,title,EditorWidth(owner,555),442){
            var text=new TextBox{AccessibleName=L(title),Font=host.Face(13),
                ForeColor=palette.ink,BackColor=palette.field,Text=report.Replace("\r\n","\n").Replace("\n","\r\n")};
            int h=Math.Max(96,Math.Min(345,host.Unit(BodyLimit.Height)-2*Pad-FooterGap-FieldH));
            int y=Pad+h+FooterGap;
            Controls.Add(new ReadField(palette,text){Bounds=BodyAt(Pad,Pad,Span,h)});
            if(ask){Footer(y,"Применить");Shown+=(s,e)=>((Control)CancelButton).Focus();}
            else{
                int bw=FooterWidth("Закрыть");
                var close=ButtonAt("Закрыть",width-Pad-bw,y,bw);
                close.DialogResult=DialogResult.Cancel;CancelButton=AcceptButton=close;
                FooterRule(close);
                FitBody(host.Px(width),host.Px(y+FieldH+Pad));
                Shown+=(s,e)=>close.Focus();
            }
        }
    }
    private void SeeCredits(){
        string report=string.Join("\n",CreditFiles());
        using(var dialog=new ReportDialog(this,"Компоненты и лицензии",report))dialog.ShowDialog(this);
    }
    private string buildLabel,buildName,buildNumber,previewNumber,updateNumber;
    private string BuildLabel {get{LoadBuild();return buildLabel;}}
    private void LoadBuild(){
        if(buildLabel!=null)return;
        var info=FileVersionInfo.GetVersionInfo(Application.ExecutablePath);
        string version=info.ProductVersion??typeof(Shell).Assembly.GetName().Version.ToString();
        buildName=info.ProductName??"ShareY";
        buildLabel=buildName+" · "+version+" · Windows "+(Environment.Is64BitProcess?"x64":"x86");
        var parts=version.Split(new[]{"-preview.","+update."},StringSplitOptions.None);
        buildNumber=parts[0];
        if(parts.Length>=2)previewNumber=parts[1];
        if(parts.Length>=3)updateNumber=parts[2];
    }
    private bool mouseHints;
    private static string HintsFile=>Path.Combine(Program.Profile,"hints.txt");
    private void ToggleHints(){
        SetHints(!mouseHints);
        var saved=new PreferenceEdit{local=true};
        saved.after.Add("hints",mouseHints?1:0);
        KeepEdit(saved);
    }
    private void SetHints(bool value){
        GalleryProfile.Atomic(HintsFile,value?"1":"0",Encoding.ASCII);
        mouseHints=value;
        CancelHint();
        Invalidate();
    }
    private void NeedHint(){
        var spot=spots.FirstOrDefault(s=>s.id==(keyFocus?focusId:hoverId));
        if(spot==null||spot.name.Length==0)Navigate("about");else Notice(spot.name);
    }
    private int StartupPanel(int x,int y,int w){
        y=Category(x,y,w,"При запуске");
        var states=new[]{"Выключен","Привязка к этой папке","Указана другая копия Preview","Запись занята другой командой",
            "Не удалось прочитать запись","Слишком длинный путь"};
        string status=launchState<0||launchState>=states.Length?"…":T(states[launchState]);
        if(launchState<=1){
            int h=PairHeight(RowHeight(64)),mid=y+h/2,left=Inset(16);
            bool available=!systemWaiting&&launchState>=0;
            Button("startup",R(x,y,w,h),T("Запускать Preview при входе в Windows")+" · "+status,ChooseLaunch,c.card,c.line,available);
            TextPair(R(x+left,y,w-74-left,h),T("Запускать Preview при входе в Windows"),T("Только для этой папки Preview."));
            Switch(x+w-54,mid,launchState==1,!available);y+=h+RowSpace();
            if(launchState==1)y=SettingTabs("launch-mode",new[]{"Запустить в трее","Открыть «Захват»"},startupWindow?1:0,x,y,w,n=>ChangeLaunch(true,n==1));
        }
        y+=SettingLine("launch-info","Сведения об автозапуске",status,x,y,w,()=>startupDetails=!startupDetails,expanded:startupDetails)+1;
        if(startupDetails){
            int PathLabel(string title,string path,int pos){
                int height=PairHeight(52,14,13);
                int step=Unit(PairStep(Face(14,true),Face(13),scale,LineGap));
                int continuation=Unit(PairStep(Face(13),Face(13),scale,LineGap));
                int length=path.Length;
                for(int at=0;at<length;){
                    int lo=1,hi=length-at;
                    while(lo<hi){int mid=(lo+hi+1)/2;if(Measure(path.Substring(at,mid),13)>w-15)hi=mid-1;else lo=mid;}
                    string part=path.Substring(at,lo);
                    if(at==0)TextPair(R(x+4,pos,w-8,height),T(title),part,14);
                    else{
                        pos+=continuation;
                        Label(part,R(x+4,pos+step/2,w-8,height),13,c.sub);
                    }
                    at+=lo;
                }
                return pos+height+10;
            }
            y=PathLabel("Эта копия",Application.ExecutablePath,y);
            if(launchState==2)y=PathLabel("Другая копия в автозапуске",otherPreview,y);
            if(launchState==2)Command("replace-launch",R(x+w-213,y+3,213,36),null,"Сменить копию…",ChooseLaunch,!systemWaiting,rowSize:14);
            Command("refresh-launch",R(x,y+3,168,36),"refresh","Обновить",()=>QuerySystem(),!systemWaiting,rowSize:launchState==2?14:0);y+=52;
        }
        return y;
    }
    private static readonly string[] TimingNames={"От команды до рамки","Буфер обмена","Кодирование PNG","Миниатюра","Файл записан"};
    private bool HasTimes=>lastTimings?.Length==TimingNames.Length&&lastTimings.Any(t=>t>0);
    private string MiB(long bytes)=>bytes>0?(bytes/1048576d).ToString("0.0",Locale)+" "+T("МиБ"):"—";
    private string ElapsedText(int i)=>lastTimings[i]>0?(lastTimings[i]/1000d).ToString("0.0",Locale)+" "+T("мс"):"—";
    // Explicit allow-list. No paths, file names, window titles, destinations,
    // clipboard contents or other identifying strings belong in this report.
    private string DiagnosticsReport(){
        var b=new StringBuilder(BuildLabel);
        b.AppendLine().Append(languages[language]).Append(" · ").Append(GetDpiForWindow(Handle)).Append(" DPI · ")
            .Append(T("Масштаб интерфейса")).Append(' ').Append(Math.Round(baseScale*9600/GetDpiForWindow(Handle))).AppendLine("%");
        b.AppendLine(T("Основной процесс ShareY"));
        b.Append(T("В оперативной памяти")).Append(" · ").AppendLine(MiB(residentBytes));
        b.Append(T("Выделенная память")).Append(" · ").Append(MiB(privateBytes));
        if(HasTimes){
            b.AppendLine().Append(T("Последний захват области"));
            for(int i=0;i<TimingNames.Length;i++){
                if(i==1)b.AppendLine().Append(T("Отсчёт после выделения"));
                if(lastTimings[i]>0)b.AppendLine().Append(T(TimingNames[i])).Append(" · ").Append(ElapsedText(i));
            }
        }
        return b.ToString();
    }
#if PREVIEW_TEST
    private string qaReport;
#endif
    private void CopyInfo(string text){
#if PREVIEW_TEST
        if(Program.Quiet){qaReport=text;return;}
#endif
        try{Clipboard.SetText(text,TextDataFormat.UnicodeText);Notice(T("Скопировано"));}
        catch(System.Runtime.InteropServices.ExternalException){Warn(T("Буфер обмена недоступен"));}
    }
    private int Diagnostics(int x,int y,int w){
        y+=SettingLine("diagnostics","Диагностика","",x,y,w,()=>{
            diagnosticOpen=!diagnosticOpen;
            if(diagnosticOpen)QuerySystem();
            Invalidate();
        },"info",diagnosticOpen);
        if(!diagnosticOpen)return y;
        int pad=Inset(),gap=RowSpace(),left=x+pad,inner=w-2*pad,mid=x+w/2;
        int head=Math.Max(FieldHeight+14,RowHeight(53)),pair=PairHeight(RowHeight(70),17);
        int refreshWidth=Math.Max(124,Measure(T("Обновить"),14,false,"action")+53);
        bool tight=inner<refreshWidth+Measure(T("Основной процесс ShareY"),15,true)+gap;
        if(tight)refreshWidth=FieldHeight;
        int height=head+pair;
        Box(R(x,y,w,height),10,c.card,c.line);
        Label(T("Основной процесс ShareY"),R(left,y,inner-refreshWidth-gap,head),15,c.ink,true);
        var button=R(x+w-pad-refreshWidth,y+(head-FieldHeight)/2,refreshWidth,FieldHeight);
        if(tight)SmallCommand("timings-refresh",button,"refresh","Обновить",()=>QuerySystem(),!systemWaiting);
        else Command("timings-refresh",button,"refresh","Обновить",()=>QuerySystem(),!systemWaiting);
        y+=head;
        Line(left,y,x+w-pad,y,c.line);
        Line(mid,y+12,mid,y+pair-12,c.line);
        TextPair(R(left,y,mid-left-8,pair),MiB(residentBytes),T("В оперативной памяти"),17);
        TextPair(R(mid+pad,y,x+w-mid-2*pad,pair),MiB(privateBytes),T("Выделенная память"),17);
        y+=pair+gap;
        if(HasTimes){
            int row=Math.Max(32,RowHeight(43)),label=PairHeight(RowHeight(64));
            Box(R(x,y,w,label+row*5+pad),10,c.card,c.line);
            TextPair(R(left,y,inner,label),T("Последний захват области"),T(TimingNames[0])+" · "+ElapsedText(0));
            y+=label;
            Line(left,y,x+w-pad,y,c.line);y+=pad/2;
            Label(T("Отсчёт после выделения"),R(left,y,inner,row),14,c.ink,true);y+=row;
            for(int i=1;i<TimingNames.Length;i++){
                Label(T(TimingNames[i]),R(left,y,inner-124,row),14,c.sub);
                Label(ElapsedText(i),R(x+w-pad-120,y,120,row),14,c.ink,true,2);
                y+=row;
            }
            y+=pad-pad/2+gap;
        }else{
            string text=T("Здесь появится время последнего захвата области.");
            y+=gap;
            y+=ExplanationText(text,x+pad,y,inner)+gap;
        }
        int copyWidth=Math.Max(178,Measure(T("Копировать отчёт"),14,false,"action")+54);
        Command("copy-report",R(x+w-copyWidth,y,copyWidth,FieldHeight),"copy-data","Копировать отчёт",
            ()=>CopyInfo(DiagnosticsReport()),!systemWaiting);
        return y+FieldHeight+gap;
    }
    private void SmallCommand(string id,Rectangle r,string icon,string text,Action action,bool enabled=true){
        Button(id,r,T(text),action,c.button,c.line,enabled);
        IconAt(icon,r.X+(r.Width-16)/2,r.Y+(r.Height-16)/2);
    }
    private int GeneralPage(int x,int top,int w){
        Heading(x,top+22,w-207,"Общие");
        Command("look",R(x+w-198,top+20,198,36),"appearance","Внешний вид",()=>Navigate("look"));
        int y=top+76;
        y+=SettingLine("profiles","Профили",ProfileLabel,x,y,w,()=>Navigate("profiles"),"save")+3;
        y=StartupPanel(x,y,w);
        y=Category(x,y,w,"Подсказки");
        void Hint(string id,string name,string detail,bool on,Action change){
            int h=PairHeight(RowHeight(64)),mid=y+h/2,left=Inset(17);
            Button(id,R(x,y,w,h),T(name)+" · "+T(on?"Включено":"Выключено"),change,c.card,c.line);
            TextPair(R(x+left,y,w-68-left,h),T(name),T(detail));
            Switch(x+w-54,mid,on);y+=h+RowSpace();
        }
        Hint("mouse-hints","При наведении в окне","Для значков и недоступных команд. F1 работает всегда.",mouseHints,ToggleHints);
        Hint("capture-hints","При выделении области","Краткая инструкция при первом выделении.",Value("HideCaptureTips")==0,
            ()=>Apply(("HideCaptureTips",1-Value("HideCaptureTips"))));
        y=Category(x,y,w,"Интерфейс");
        // These are autonyms. Translating “Русский” a second time would
        // duplicate the active language and conceal the choice of Russian.
        void ChooseLanguage()=>MenuAt("lang",languages.Select((name,id)=>
            (name,(Action)(()=>Apply(("LanguageId",id))),id==language)));
        y+=SettingLine("lang","Язык",languages[Math.Max(0,Math.Min(languages.Length-1,language))],x,y,w,ChooseLanguage,"tool-text");
        if(!wide||slim)foreach(string id in visibleSettings){
            if(id=="settings"||id=="look"||id=="profiles")continue;
            var p=settingsPages.First(item=>item.id==id);
            y+=SettingLine(p.id,p.label,"",x,y,w,()=>Navigate(p.id),p.icon);
        }
        y=Category(x,y,w,"Дополнительные настройки");
        y=BrowserSettings(x,y,w);
        y=Category(x,y,w,"Перенос настроек");
        Label(T("INI не меняет папку снимков, клавиши и учётные данные."),R(x+3,y,w-6,24),13,c.sub);y+=31;
        Command("ini-import",R(x,y,(w-10)/2,40),null,"Импорт общих настроек",()=>ManageIni(false),!iniPending,rowSize:14);
        Command("ini-export",R(x+(w+10)/2,y,(w-10)/2,40),null,"Экспорт общих настроек",()=>ManageIni(true),!iniPending,rowSize:14);
        y=Diagnostics(x,y+60,w);
        return y+24;
    }
    private int AboutPage(int x,int top,int w){
        SettingsHead(x,top,w,"Справка");
        int y=top+76;
        LoadBuild();
        string title=buildName,note=buildNumber;
        if(previewNumber!=null){
            title+=" "+previewNumber;
            if(updateNumber!=null)title+=" · "+string.Format(Locale,T("Обновление {0}"),updateNumber);
        }
        note+=" · Windows "+(Environment.Is64BitProcess?"x64":"x86");
        int pad=Inset(),dx=pad+50,header=PairHeight(RowHeight(84),16);
        int buttonWidth=Measure(T("Копировать версию"),14,false,"action")+54;
        int available=w-dx-pad-RowSpace();
        bool compact=available-buttonWidth<Math.Max(Measure(title,16,true),Measure(note,13))+8;
        if(compact)buttonWidth=FieldHeight;
        int textWidth=available-buttonWidth;
        string edition=" · "+T("Переносимая версия");
        if(Measure(note+edition,13)+4<=textWidth)note+=edition;
        Box(R(x,y,w,header),10,c.card,c.line);
        IconAt("logo",x+pad,y+(header-36)/2,36);
        TextPair(R(x+dx,y,textWidth,header),title,note,16);
        var copy=R(x+w-pad-buttonWidth,y+(header-FieldHeight)/2,buttonWidth,FieldHeight);
        if(compact)SmallCommand("copy-version",copy,"copy-data","Копировать версию",()=>CopyInfo(BuildLabel));
        else Command("copy-version",copy,"copy-data","Копировать версию",()=>CopyInfo(BuildLabel));
        y+=header+RowSpace()+5;
        void Item(string id,string title,string note="",string icon="open-folder"){
            y+=SettingLine(id,title,note,x,y,w,()=>AboutAction(id),icon);
        }
        y=Category(x,y,w,"Сочетания клавиш");
        var keys=new[]{("Ctrl + K","Поиск команд, настроек и файлов"),("Tab   /   Shift + Tab","Навигация"),("Enter","Открыть"),("Esc","Назад"),("Ctrl + Q","Выйти из ShareY")};
        Box(R(x,y,w,keys.Length*42+12),12,c.card,c.line);y+=6;
        foreach(var item in keys){
            int length=Measure(item.Item1,13)+20;
            Label(T(item.Item2),R(x+17,y,w-length-45,42),14,c.ink);
            var key=R(x+w-17-length,y+7,length,28);
            Box(key,6,c.field,c.line);
            Label(item.Item1,key,13,c.sub,false,1);
            y+=42;
        }
        y+=13;
        y+=SettingLine("binds","Горячие клавиши","",x,y,w,()=>Navigate("binds"),"shortcuts");
        y=Category(x,y,w,"О программе");
        Item("author","Автор","@bodr1ng · Telegram","info");
        Item("program","Папка программы");Item("data","Папка данных");
        y=Category(x,y,w,"Компоненты и лицензии");
        Item("credits","Список компонентов","","info");Item("licenses","Лицензии");
        Item("fonts","Шрифты");Item("icons","Значки");
        SettingLine("quit","Выйти из ShareY","Ctrl + Q",x,y,w,()=>Program.Send(Op.Exit),"exit");
        return y+88;
    }
 }
}
