using System;
using System.Collections.Generic;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private DateTime sampleDate;
    private static readonly string[] dateStyles={"","yyyy-MM-dd","dd.MM.yyyy","yyyyMMdd"};
    private static readonly string[] timeStyles={"","HH-mm-ss","HH-mm-ss-fff","HHmmss"};
    private static readonly string[] folders={"yyyy-MM","yyyy-MM-dd","yyyy'/'MM","yyyy'/'MM'/'dd","yyyy",""};
    private static readonly string[] separators={"_","-"," ","."};
    private static readonly int[] randomSize={10,0,4,6,8,12,16};
    private static string DatePart(DateTime stamp,string style)=>style.Length==0?"":stamp.ToString(style,CultureInfo.InvariantCulture).Replace('/','\\');
    private string ExampleName(bool app,bool duplicate=false){
        var parts=new List<string>();
        if(Value("FileNoApp")==0&&app)parts.Add(T("Блокнот"));
        if(Value("FileDate")!=0)parts.Add(DatePart(sampleDate,dateStyles[Value("FileDate")]));
        if(Value("FileTime")!=0)parts.Add(DatePart(sampleDate,timeStyles[Value("FileTime")]));
        int random=randomSize[Value("FileRandom")];
        if(random>0)parts.Add("8C4D90FANm6Q3jaZ".Substring(0,random));
        string stem=parts.Count==0?"ShareY":string.Join(separators[Value("FileJoin")],parts);
        return stem+(duplicate?" (2)":"")+(Value("Format")==1?".jpg":".png");
    }
    private string ExamplePath(string root=null)=>Path.Combine(root??catalog.Root,DatePart(sampleDate,folders[Value("FileDir")]),ExampleName(true));
    private void ResetNames()=>Apply(("FileNoApp",0),("FileDate",0),("FileTime",0),("FileRandom",0),("FileJoin",0));
    private void SetHistory(){
        if(!historyEnabled)Apply(("ShowRecent",1));
        else{
            if(Value("ExpireDays")>0&&!Confirm(this,T("История"),T("Отключить историю и автоочистку?"),T("Отключить историю")))return;
            requestedAge=0;
            Apply(("ShowRecent",0),("ExpireDays",0));
        }
    }
    // Prefer complete folder components, including the slash. Split an
    // oversized component only at text elements, never at UTF-16 offsets.
    private string[] PathLines(string path,int width){
        if(Measure(path,13)<=width)return new[]{path};
        var breaks=new List<int>();
        int regional=0;
        foreach(int i in StringInfo.ParseCombiningCharacters(path)){
            int scalar=char.IsSurrogatePair(path,i)?char.ConvertToUtf32(path,i):path[i];
            // Framework 4.8 treats joined emoji, skin tones and flag pairs
            // as several text elements. Keep those sequences intact too.
            regional=scalar>=0x1f1e6&&scalar<=0x1f1ff?regional+1:0;
            if(i!=0&&(path[i]=='\u200d'||path[i-1]=='\u200d'||scalar>=0x1f3fb&&scalar<=0x1f3ff||regional!=0&&regional%2==0))continue;
            breaks.Add(i);
        }
        breaks.Add(path.Length);
        var lines=new List<string>();
        for(int start=0;start<breaks.Count-1;){
            int lo=start+1,hi=breaks.Count-1,offset=breaks[start];
            while(lo<hi){
                int mid=(lo+hi+1)/2;
                if(Measure(path.Substring(offset,breaks[mid]-offset),13)<=width)lo=mid;
                else hi=mid-1;
            }
            if(lo<breaks.Count-1){
                int slash=path.LastIndexOf('\\',breaks[lo]-1,breaks[lo]-offset);
                if(slash>=offset){
                    int cut=breaks.BinarySearch(slash+1);
                    if(cut>start)lo=cut;
                }
            }
            lines.Add(path.Substring(offset,breaks[lo]-offset));start=lo;
        }
        return lines.ToArray();
    }
    private int PathPitch{
        get{
            var font=Face(13);
            return (int)Math.Ceiling(Math.Max(font.Height,PairStep(font,font,scale,LineGap))/scale);
        }
    }
    private int PathExample(int x,int y,int w,string sample){
        int inset=Inset(),inner=w-2*inset,field=ChoiceWidth(w),left=inner-field-Math.Max(10,RowSpace());
        bool together=Measure(sample,13)<=left;
        var lines=together?new[]{sample}:PathLines(sample,inner);
        int head=Math.Max(FieldHeight+8,together?PairHeight(RowHeight(64)):RowHeight(53));
        int pitch=PathPitch;
        int height=together?head:head+lines.Length*pitch+Math.Max(8,(head-FieldHeight)/2);
        var card=R(x,y,w,height);var label=R(x+inset,y,left,head);
        Box(card,12,c.card,c.line);
        if(together)TextPair(label,T("Пример"),sample);
        else{
            Label(T("Пример"),label,15,c.ink,true);
            for(int i=0;i<lines.Length;i++)
                Label(lines[i],R(x+inset,y+head+i*pitch,inner,pitch),13,c.sub);
        }
        Command("reset-name",R(card.Right-inset-field,y+head/2-FieldHeight/2,field,FieldHeight),"refresh","Сбросить имя",ResetNames);
#if PREVIEW_TEST
        exampleCard=card;exampleInline=together;exampleLines=lines;
#endif
        return height+RowSpace();
    }
    private int FileSettingsPage(int x,int top,int w){
        if(sampleDate==default)sampleDate=DateTime.Now;
        SettingsHead(x,top,w,"Файлы и папки");
        int y=top+74;
        string root=catalog.Root;
#if PREVIEW_TEST
        if(testExampleRoot!=null)root=testExampleRoot;
#endif
        y+=SettingLine("choose","Папка снимков",root,x,y,w,ChooseFolder,"open-folder");
        y+=SettingLine("folder","Открыть папку","",x,y,w,()=>Run(104),"open-folder");
        y+=SettingLine("dest","Сохранение",SaveLabel,x,y,w,()=>RevealSetting("after","dest"),"save");
        y+=SettingLine("cloud","Облако и отправка",CloudActive?Provider(destination.kind):T("На компьютере"),x,y,w,()=>Navigate("cloud"),"open-folder");
        y+=SettingToggle("ShowRecent","История","ShowRecent",x,y,w,"Галерея, поиск файлов и недавние снимки.",action:SetHistory);
        if(historyEnabled)
            y+=SettingLine("ExpireDays","Автоочистка снимков",ExpiryCaption,x,y,w,()=>ShowExpiry("ExpireDays"),expanded:false);
        y=Category(x,y,w,"Папка и имя");
        y+=PathExample(x,y,w,ExamplePath(root));
        string[] DateList(string[] styles,string none)=>styles.Select(s=>s==""?T(none):DatePart(sampleDate,s)).ToArray();
        y+=ChoiceField("Подпапка","FileDir",x,y,w,DateList(folders,"Без подпапки"));
        var rect=R(x,y,w,RowHeight(53));
        bool on=Value("FileNoApp")==0;
        string title=T("Название приложения, если известно");
        Button("FileNoApp",rect,title+" · "+T(on?"Включено":"Выключено"),()=>Apply(("FileNoApp",on?1:0)),c.card,c.line);
        Label(title,R(x+Inset(),y,w-Inset()-75,rect.Height),15,c.ink,true);
        Switch(rect.Right-54,y+rect.Height/2,on);y+=rect.Height+RowSpace();
        y+=ChoiceField("Дата","FileDate",x,y,w,DateList(dateStyles,"Нет"));
        y+=ChoiceField("Время","FileTime",x,y,w,DateList(timeStyles,"Нет"));
        y+=ChoiceField("Случайные буквы и цифры","FileRandom",x,y,w,randomSize.Select(n=>n==0?T("Нет"):n.ToString()).ToArray());
        y+=ChoiceField("Разделитель","FileJoin",x,y,w,new[]{"Подчёркивание  _","Дефис  -","Пробел","Точка  ."})+RowSpace();
        void Example(string name,string value){
            int left=Inset(),width=w-2*left,h=PairHeight(RowHeight(59),14);
            var lines=PathLines(value,width);
            TextPair(R(x+left,y,width,h),T(name),lines[0],14);
            if(lines.Length>1){
                int offset=Unit(PairStep(Face(14,true),Face(13),scale,LineGap))/2;
                for(int i=1;i<lines.Length;i++){
                    y+=PathPitch;Label(lines[i],R(x+left,y+offset,width,h),13,c.sub);
                }
            }
            y+=h;
        }
        Example("Если приложение неизвестно",ExampleName(false));
        Example("При совпадении имени добавится номер",ExampleName(true,true));
        return y+24;
    }
    private int requestedAge,expiryStatus;
    private bool ExpiryPage=>ready&&!closing&&historyEnabled&&!globalSearch&&(page=="gallery"||page=="files");
    private string ExpiryCaption=>Value("ExpireDays")==0?T("Выключена"):
        expiryStatus<0?T("Приостановлена"):Value("ExpireDays")+" "+T("дней");
    private void QueryExpiry(){
        if(!ExpiryPage||requestedAge!=0)return;
        if(Value("ExpireDays")==0)expiryStatus=0;
        else if(!Program.Send(Op.Expiry))expiryStatus=-1;
    }
    private void StartExpiry(int days){
        if(requestedAge!=0||!ExpiryPage)return;
        if(days!=7&&days!=30&&days!=90)throw new ArgumentOutOfRangeException();
        if(!Program.Send(Op.Expiry,days))throw new IOException();
        requestedAge=days;
    }
    private void ShowExpiry(string anchor){
        var entries=new List<(string,Action,bool)>();
        int stored=Value("ExpireDays");
        entries.Add((T("Выключена"),()=>{requestedAge=0;Apply(("ExpireDays",0));},stored==0));
        foreach(int days in new[]{7,30,90})entries.Add((days+" "+T("дней")+"…",()=>StartExpiry(days),stored==days));
        MenuAt(anchor,entries);
    }
    private void ExpiryResult(int days,int count,string names){
        if(days==0){
            if(ExpiryPage&&requestedAge==0&&Value("ExpireDays")>0){expiryStatus=count;Invalidate();}
            return;
        }
        if(days<=0||(requestedAge!=days&&requestedAge!=-days))return;
        bool restarting=requestedAge<0;
        if((count==-3&&!restarting)||(restarting&&count!=-3&&count!=-1))return;
        requestedAge=0;
        if(!ExpiryPage)return;
        // Restart and its setting were committed together in the core.
        // PV_CONFIG already reported the effective policy, including rollback.
        if(restarting){
            expiryStatus=count==-3?0:-1;
            Invalidate();
            if(count!=-3){QueryExpiry();Warn(T("Не удалось сохранить параметры"));}
            return;
        }
        expiryStatus=Math.Min(0,count);Invalidate();
        if(count<0&&count!=-2){Warn(T("Не удалось проверить срок хранения."));return;}
        using(var prompt=new ExpiryDialog(this,days,count,names)){
#if PREVIEW_TEST
            if(Program.Quiet){testExpiry=prompt.Controls.OfType<Label>().Any(x=>x.Text==T("Избранное и подключённые архивы исключены."));return;}
#endif
            if(prompt.ShowDialog(this)!=DialogResult.OK||!ExpiryPage)return;
            if(count==-2){
                if(!Program.Send(Op.Expiry,days,1))throw new IOException();
                requestedAge=-days;
            }else Apply(("ExpireDays",days));
        }
    }
    private sealed class ExpiryDialog:OptionsDialog {
        internal readonly Button Approve;
        // Keep only the start offsets. The edit control never receives the
        // entire 2,048-path ledger or a partially displayed filename.
        internal const int PageSize=32;
        private static int[] PageOffsets(int count,string names){
            if(count<=0||count>2048||string.IsNullOrEmpty(names)||names.Length>count*260)return null;
            int pages=(count+PageSize-1)/PageSize;
            var offsets=new int[pages+1];
            int at=0;
            for(int row=0;row<count;row++){
                if(row%PageSize==0)offsets[row/PageSize]=at;
                int end=names.IndexOf('\n',at);
                if(end<=at||end-at>=260||names.IndexOf('\r',at,end-at)>=0)return null;
                at=end+1;
            }
            if(at!=names.Length)return null;
            offsets[pages]=at;
            return offsets;
        }
        private Action<int> flip;
        protected override bool ProcessCmdKey(ref Message msg,Keys key){
            if(flip!=null&&(key==(Keys.Control|Keys.PageUp)||key==(Keys.Control|Keys.PageDown))){
                flip(key==(Keys.Control|Keys.PageDown)?1:-1);return true;
            }
            return base.ProcessCmdKey(ref msg,key);
        }
        private void ReviewList(int count,string names,int[] offsets,ref int y){
            string caption=L("Снимки к очистке")+" · "+count.ToString("N0",host.Locale);
            Block(caption,ref y,true);
            y+=Gap/2;
            Block("Срок хранения истёк. При следующей проверке эти снимки могут попасть в корзину.",ref y);
            y+=Gap;
            var font=host.Face(13);
            int h=2*host.Inset(10)+host.Unit(Math.Min(5,count)*font.Height)+4;
            var list=new TextBox{AccessibleName=caption,ForeColor=palette.ink,Font=font};
            Controls.Add(new ReadField(palette,list){Bounds=BodyAt(Pad,y,Span,h)});
            y+=h;
            int page=0;
            void Display(){
                int start=offsets[page],end=offsets[page+1];
                if(names[end-1]=='\n')end--;
                list.Text=names.Substring(start,end-start).Replace("\n",Environment.NewLine);
                list.Select(0,0);
                if(list.IsHandleCreated)list.ScrollToCaret();
            }
            Display();
            if(count<=PageSize)return;
            y+=Gap;
            int right=width-Pad;
            var previous=ButtonAt("",right-2*FieldH-Gap,y,FieldH,()=>flip(-1));
            var next=ButtonAt("",right-FieldH,y,FieldH,()=>flip(1));
            PlaceActions(previous,next,host.Px(right),BodyTop+host.Px(y),host.Px(FieldH),host.Px(FieldH),host.Px(Gap));
            previous.Name="back";previous.AccessibleName=L("Предыдущая страница");
            next.Name="next";next.AccessibleName=L("Следующая страница");
            var range=new DesktopLabel{Tracking=host.desktopText.Tracking,UseMnemonic=false,ForeColor=palette.sub,
                Font=font,TextAlign=ContentAlignment.MiddleLeft,Bounds=BodyAt(Pad,y,Span-2*FieldH-2*Gap,FieldH)};
            Controls.Add(range);
            void UpdatePage(){
                int first=page*PageSize;
                range.Text=(first+1).ToString("N0",host.Locale)+"–"+Math.Min(first+PageSize,count).ToString("N0",host.Locale)+
                    " / "+count.ToString("N0",host.Locale);
                bool canGoBack=page>0,canAdvance=page<offsets.Length-2;
                if(!canGoBack&&previous.Focused)next.Focus();
                if(!canAdvance&&next.Focused)previous.Focus();
                previous.Enabled=canGoBack;next.Enabled=canAdvance;
            }
            flip=step=>{
                int target=page+step;
                if(target<0||target>=offsets.Length-1)return;
                page=target;Display();UpdatePage();
            };
            UpdatePage();y+=FieldH;
        }
        internal ExpiryDialog(Shell shell,int days,int count,string names):base(shell,"Автоочистка снимков",EditorWidth(shell,476),180){
            int y=Pad;
            if(count==-2){
                Block("Автоочистка приостановлена",ref y,true);
                y+=Gap/2;
                Block("Не удалось сверить старый список снимков с избранным. Прежние снимки останутся на месте.",ref y);
                y+=Pad;BodyRule(y);y+=Pad;
                Block(L("Перемещать новые снимки в корзину через {0} дней").Replace("{0}",days.ToString()),ref y,true);
            }else Block(L("Перемещать в корзину через {0} дней").Replace("{0}",days.ToString()),ref y,true);
            y+=Gap/2;
            Block("Только неизменённые снимки, сделанные при включённой автоочистке.",ref y);
            Block("Избранное и подключённые архивы исключены.",ref y);
            if(count>=0){y+=Pad;BodyRule(y);y+=Pad;}
            int[] offsets=PageOffsets(count,names);
            bool valid=count>0?offsets!=null:(count==0||count==-2)&&string.IsNullOrEmpty(names);
            if(!valid)Block("Не удалось проверить срок хранения.",ref y);
            else if(count==0)Block("Пока нет снимков для очистки.",ref y);
            else if(count>0)ReviewList(count,names,offsets,ref y);
            Approve=Footer(y+FooterGap,count==-2?"Только новые":shell.Value("ExpireDays")==0?"Включить":"Применить");
            Approve.Enabled=valid;
            // Enter may still be held down from the menu command.
            AcceptButton=CancelButton;
            Shown+=(s,e)=>((Control)CancelButton).Focus();
        }
    }
 }
}
