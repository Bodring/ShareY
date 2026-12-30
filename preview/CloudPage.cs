using System;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private void Connection(int? initial=null){
        if(storeActive||destination==null)return;
        using(var dialog=new ConnectionForm(this,initial)){
            if(dialog.ShowDialog(this)==DialogResult.OK&&dialog.Changed)Notice(T("Подключение сохранено. Автоотправка выключена."));
        }
        RefreshDelivery(true);
    }
    private string DestinationLabel(DestinationState state,int width){
        // A clipped path should still tell apart sibling folders in the same
        // sync tree. Keep the full target in the confirmation and the editor.
        string path=state.Name;
        if(!SyncFolder(state.kind)||Measure(path,13)<=width)return path;
        path=path.TrimEnd('\\');
        int last=path.LastIndexOf('\\');
        if(last<3)return path;
        string prefix=path.Substring(0,path.IndexOf('\\',2)+1);
        string tail="…"+path.Substring(last);
        return Measure(prefix+tail,13)<=width?prefix+tail:tail;
    }
    private string DeliveryMode(int n)=>T(n==0?"На компьютере":n==1?"Только в облаке":"На компьютере и в облаке");
    private void ChangeDelivery(int action,int mode=0){
        var current=destination;
        if(storeActive||current==null||!current.Exists)return;
        string question=T(action==2?"Отключить автоотправку?":action==4?"Удалить подключение?":
            action==5?"Повторить отправку?":"Включить автоотправку?");
        string note=T(action==2?"Подключение останется. Ожидающие копии останутся в очереди, уже начатая передача может завершиться.":
            action==4?"Сохранённые реквизиты будут удалены. Файлы в облаке и временные копии останутся. Задания этой очереди нельзя будет повторить через новое подключение.":
            action==5?"Если получатель уже принял файл без подтверждения, может появиться копия.":
            mode==1?"Новые снимки с сохранением файла будут отправляться в облако. После подтверждения временная копия удаляется, в галерее файла не останется.":
            "Новые снимки с сохранением файла останутся на диске, копии будут отправляться получателю.");
        if(!current.corrupt)note=Provider(current.kind)+"\n"+current.Name+"\n\n"+note;
        if(action==7)note=DeliveryMode(mode)+"\n"+note;
        if((action==2||action==4)&&current.HasQueue)
            note+="\n\n"+T("Файлы очереди останутся на диске. Начатая отправка может завершиться.");
        if(!Confirm(this,question,note,T(action==4?"Удалить":action==5?"Повторить отправку":action==2?"Отключить":"Включить")))return;
        var info=new DestinationDraft{address=current.address,user=current.user,kind=current.kind,revision=current.version};
        Guard(async ()=>{
            int code=await Exchange(action,info,mode);
            if(code!=0)Warn(T(StoreError(code)));
            else Notice(T(action==5?"Повтор запрошен":action==2?"Автоотправка выключена":
                action==4?"Подключение удалено":"Автоотправка включена"));
        });
    }
    private int DeliveryPage(int x,int top,int w){
        int y=top+(wide?25:thin?12:17),right=x+w;
        string home=T("Настройки"),filesLabel=T("Файлы и папки");
        int a=Math.Min(w/2-20,Measure(home,13)+6);
        int b=Math.Min(w-a-28,Measure(filesLabel,13)+6);
        var settingsLink=R(x,y,a,24);
        var filesLink=R(x+a+23,y,b,24);
        Button("path-settings",settingsLink,home,()=>Navigate("settings"));
        Label(home,settingsLink,13,c.sub);
        Chevron(x+a+11,y+11,c.sub,size:3);
        Button("path-files",filesLink,filesLabel,()=>Navigate("files"));
        Label(filesLabel,filesLink,13,c.sub);
        y+=34;
        BackLink(R(x,y,36,36),"Назад",()=>Navigate("files"),y+3,"Облако и отправка");
        Heading(x+44,y+3,w-44,"Облако и отправка");y+=57;
        var s=destination;
        if(s==null){
            Command("cloud-refresh",R(x,y,196,36),"refresh",storeActive?"Загрузка…":"Обновить",()=>RefreshDelivery(true),!storeActive);
            return y+75;
        }
        bool has=s.Exists&&!s.corrupt,busy=storeActive;
        int gap=RowSpace(),pad=Inset(),field=Math.Max(FieldHeight,Unit(Face(14).Height)+10);
        int inner=w-2*pad;
        int Preferred(string label)=>Math.Max(124,Measure(T(label),14,false,"action")+32);
        void Explanation(string label){
            y+=ExplanationText(T(label),x+2,y,w-4)+gap;
        }
        void Section(string label){
            y+=ui.Int("group")-gap;
            int h=Math.Max(26,Unit(Face(16,true).Height)+4);
            Label(T(label),R(x,y,w,h),16,c.ink,true);y+=h+gap;
        }
        if(!s.Exists){
            // Pick the provider directly, without opening an empty editor
            // and changing the selection again in its first field.
            Label(T("Способ отправки"),R(x,y,w,26),16,c.ink,true);
            y+=26+gap;
            int row=PairHeight(RowHeight(64));
            Box(R(x,y,w,providerOrder.Length*row),14,c.card,c.line);
            foreach(int k in providerOrder){
                string name=Provider(k);
                string hint=k==0?"Google Drive · OneDrive · Dropbox · MEGA":
                    k==1?T("Пароль приложения")+" WebDAV":k==4?T("Электронная почта")+" · "+T("Пароль приложения"):
                    k==2?T("Адрес HTTPS")+" · "+T("Имя пользователя"):k==3?"POST · PNG / JPEG":"rclone.exe · drive:Screenshots";
                Button(k==0?"connection":"connection-"+k,R(x+4,y+3,w-8,row-6),name,()=>Connection(k),enabled:!busy);
                TextPair(R(x+pad,y,inner-24,row),name,hint);
                Chevron(right-pad-5,y+row/2,c.sub);
                y+=row;
                if(k!=providerOrder[providerOrder.Length-1])Line(x+pad,y,right-pad,y,c.line);
            }
            y+=gap;
            Explanation("Сохраните подключение, затем выберите, куда отправлять новые снимки.");
            return y+ui.Int("group");
        }
        // A single destination card. Let its actions move below the text
        // before a long translated label can push a button outside the card.
        string title=s.corrupt?T("Подключение недоступно"):Provider(s.kind);
        string detail=s.corrupt?T(StoreError(7)):s.Name;
        int count=has?2:1;
        int preferred=Math.Max(Preferred("Изменить"),Preferred("Удалить подключение"));
        bool buttonsStack=count==2&&2*preferred+gap>inner;
        int bw=Math.Min(preferred,buttonsStack?inner:(inner-(count-1)*gap)/count);
        int controls=buttonsStack?inner:count*bw+(count-1)*gap;
        bool stacked=buttonsStack||inner-controls-gap<Math.Max(225,Math.Max(Measure(title,16,true),Math.Min(Measure(detail,13),350)));
        int textWidth=stacked?inner:inner-controls-gap;
        if(has)detail=DestinationLabel(s,textWidth);
        bool wrap=!has&&Measure(detail,13)>textWidth;
        int titleHeight=Math.Max(24,Unit(Face(16,true).Height)+3);
        int groupHeight=wrap?titleHeight+ExplanationHeight(detail,textWidth)+gap:PairHeight(RowHeight(60),16,13);
        int block=stacked?groupHeight+gap+field+(buttonsStack?gap+field:0):Math.Max(groupHeight,field);
        int outer=stacked?pad:gap;
        var card=R(x,y,w,block+2*outer);
        Box(card,14,c.card,c.line);
        var text=R(x+pad,y+outer,textWidth,stacked?groupHeight:block);
        if(wrap){
            Label(title,R(text.X,text.Y,text.Width,titleHeight),16,c.ink,true);
            ExplanationText(detail,text.X,text.Y+titleHeight+gap/2,textWidth);
        }else TextPair(text,title,detail,16,13);
        int left=stacked?x+pad:right-pad-controls,at=stacked?text.Bottom+gap:y+outer+(block-field)/2;
        if(has){
            Command("connection",R(left,at,bw,field),null,"Изменить",()=>Connection(),!busy,rowSize:!buttonsStack?14:0);
            if(buttonsStack)at+=field+gap;else left+=bw+gap;
        }
        Command("disconnect",R(left,at,bw,field),null,"Удалить подключение",()=>ChangeDelivery(4),!busy,rowSize:has&&!buttonsStack?14:0);
        y=card.Bottom+gap;
        if(has){
            Section("Сохранять снимки");
            int rowHeight=Math.Max(RowHeight(53),Unit(Face(15,true).Height)+16);
            Box(R(x,y,w,rowHeight*3),14,c.card,c.line);
            for(int i=0;i<3;i++){
                int mode=i;
                bool on=s.mode==mode,enabled=!busy&&!on;
                var r=R(x+4,y+3,w-8,rowHeight-6);
                Button("delivery-"+i,r,DeliveryMode(i),()=>ChangeDelivery(mode==0?2:7,mode),null,null,enabled);
                int mid=y+rowHeight/2;
                Dot(x+pad,mid-8,17,on?c.accent:c.muted);
                Dot(x+pad+(on?5:1),mid-(on?3:7),on?7:15,c.card);
                Label(DeliveryMode(i),R(x+pad+17+IconDistance,y,inner-17-IconDistance,rowHeight),15,on||enabled?c.ink:c.muted,on);
                y+=rowHeight;
                if(i<2)Line(x+pad,y,right-pad,y,c.line);
            }
            y+=gap;
            if(s.mode==1)Explanation("До подтверждения отправки файл остаётся во временной папке.");
            if(Value("Save")==0)Explanation("В режиме «Только буфер» отправка не выполняется.");
        }
        if(has||s.HasQueue){
            Section("Очередь отправки");
            string status=T("Ожидают")+"  "+s.active+"    ·    "+T("Ошибки")+"  "+s.failed;
            int h=Math.Max(24,Unit(Face(14).Height)+5);
            Label(status,R(x,y,w,h),14,c.ink);y+=h+gap;
            if(s.other!=0)Explanation(T("Другие подключения")+"  "+s.other);
            if(s.last>2)Explanation(StoreError(s.last));
            else if(s.last==1&&!s.HasQueue)Explanation("Последняя отправка подтверждена");
            bool retry=s.failed>0;
            int button=Math.Min(w,Math.Max(Preferred("Обновить"),Preferred("Повторить отправку"))+IconSize(16)+IconDistance);
            int next=x;
            if(retry){
                Command("retry-delivery",R(x,y,button,field),"refresh","Повторить отправку",()=>ChangeDelivery(5),!busy&&s.mode!=0,rowSize:button*2+gap<=w?14:0);
                if(button*2+gap>w)y+=field+gap;else next+=button+gap;
            }
            Command("cloud-refresh",R(next,y,button,field),retry?null:"refresh","Обновить",()=>RefreshDelivery(true),!busy,rowSize:retry&&button*2+gap<=w?14:0);
            y+=field+gap;
        }
        return y+ui.Int("group");
    }
    private int RecipientBanner(int x,int y,int w){
        var state=destination;
        if(state==null||!state.Exists||!CloudActive&&!state.corrupt&&state.failed==0)return y;
        bool clipboard=Value("Save")==0;
        string label=state.corrupt?T("Подключение недоступно"):clipboard?T("Только буфер"):DeliveryMode(state.mode);
        string text=state.corrupt?T(StoreError(7)):clipboard?T("В режиме «Только буфер» отправка не выполняется."):Provider(state.kind)+" · "+state.Name;
        if(state.failed>0)label+="   ·   "+T("Ошибки")+" "+state.failed;
        else if(state.active!=0)label+="   ·   "+T("Ожидают")+" "+state.active;
        int h=PairHeight(RowHeight(62),14,13),pad=Inset(),tx=pad+IconSize(16)+IconDistance;
        var r=R(x,y,w,h);
        Button("recipient",r,T("Облако и отправка")+" · "+text,()=>Navigate("cloud"),c.active,c.line);
        IconAt("open-folder",x+pad,y+(h-16)/2);
        TextPair(R(x+tx,y,w-tx-pad-22,h),label,text,14,13);
        Chevron(r.Right-pad-5,y+h/2,c.sub);
        return r.Bottom+RowSpace(10);
    }
 }
}
