using System;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private static readonly int[] providerOrder={0,1,4,2,3,9};
    private string Provider(int kind){
        switch(kind){
            case 1:return T("Яндекс Диск");
            case 2:return "WebDAV";
            case 3:return T("Свой сервер")+" · HTTPS";
            case 4:return T("Облако Mail");
            case 5:return "Google Drive";
            case 6:return "OneDrive";
            case 7:return "Dropbox";
            case 8:return "MEGA";
            case 9:return "rclone";
            default:return T("Папка синхронизации или NAS");
        }
    }
    private static string StoreAddress(int kind,string text){
        var host=FixedHost(kind);
        text=text.Trim();
        return host==""||text.Contains("://")?text:"https://"+host+"/"+text.TrimStart('/');
    }
    private sealed class ConnectionForm : OptionsDialog {
        private sealed class NoteLabel : Label {
            private readonly DesktopText renderer;
            internal NoteLabel(DesktopText labels){renderer=labels;UseMnemonic=false;}
            protected override void OnPaint(PaintEventArgs e){
                if(string.IsNullOrEmpty(Text))return;
                if(renderer.Width(e.Graphics,Text,Font)<=Width&&
                    renderer.Print(e.Graphics,Text,Font,ClientRectangle,ForeColor,0))return;
                var rect=ClientRectangle;
                rect.Y+=(rect.Height-TextRenderer.MeasureText(Text,Font,rect.Size,paragraphStyle).Height)/2;
                TextRenderer.DrawText(e.Graphics,Text,Font,rect,ForeColor,paragraphStyle|TextFormatFlags.PreserveGraphicsClipping);
            }
        }
        private readonly DesktopButton provider,browse,test,save,cancel;
        private readonly Panel fields,bodyClip;
        private readonly DialogScroll fieldScroll;
        private int wheel;
        private DesktopMenu selection;
        private readonly TextBox address,user,password;
        private readonly DesktopLabel providerCaption,addressCaption,userCaption,secretCaption;
        private readonly Label help,status,secretHint;
        private readonly DestinationState original;
        private readonly int[] providers;
        private int selected;
        private bool changed,busy,selecting;
        private TextBox problem;
        internal int Kind=>providers[selected];
        internal bool PasswordMasked=>password.UseSystemPasswordChar;
        internal bool HasPasswordField=>password.Parent!=null&&password.Visible;
        internal bool HasPathField=>Kind==9&&user.Visible&&browse.Visible;
        internal bool Changed=>changed;
        private bool NeedsUser=>UsesLogin(Kind)||Kind==9;
        private bool NeedsSecret=>UsesLogin(Kind)||Kind==3;
        private string DefaultStatus=>L(original.mode==0?"Автоотправка включается отдельно.":
            "При сохранении автоотправка остановится. Получатель старых заданий не изменится.");
        private bool ReuseSecret=>NeedsSecret&&original.HasSecret&&original.kind==Kind&&
            original.address==StoreAddress(Kind,address.Text)&&original.user==(UsesLogin(Kind)?user.Text.Trim():"");
        internal ConnectionForm(Shell window,int? initial=null):base(window,window.destination?.Exists==true?
            "Изменить подключение":"Настроить получателя",552,330){
            original=host.destination??new DestinationState();
            providers=original.kind>=5&&original.kind<=8?providerOrder.Concat(new[]{original.kind}).ToArray():providerOrder;
            bodyClip=new Panel{TabStop=false,TabIndex=0,BackColor=palette.paper};
            fields=new Panel{TabStop=false,TabIndex=0,BackColor=palette.paper};
            fieldScroll=new DialogScroll(palette,ScrollFields){BackColor=palette.paper,AccessibleName=Text};
            bodyClip.Controls.AddRange(new Control[]{fieldScroll,fields});
            Controls.Add(bodyClip);
            DesktopLabel Title(string text=""){
                var label=new DesktopLabel{Text=L(text),Font=host.Face(15,true),ForeColor=palette.ink,
                    Tracking=host.ui["tracking"]*host.baseScale,TabStop=false};
                fields.Controls.Add(label);return label;
            }
            Label Note(){
                var note=new NoteLabel(host.desktopText){ForeColor=palette.sub,
                    Font=host.Face(13),TabStop=false};
                fields.Controls.Add(note);return note;
            }
            TextBox Field(string name,int max,int tab){
                var edit=new TextBox{Name=name,MaxLength=max,AutoCompleteMode=AutoCompleteMode.None,
                    Font=host.Face(14),TabIndex=0};
                fields.Controls.Add(new DesktopField(palette,edit){TabIndex=tab});
                edit.TextChanged+=(s,e)=>FieldChanged(edit);
                return edit;
            }
            DesktopButton Action(string title,int tab){
                var b=new DesktopButton(palette){Text=L(title),AccessibleName=L(title),TabIndex=tab,UseMnemonic=false};
                (tab<4?fields.Controls:Controls).Add(b);return b;
            }
            providerCaption=Title("Способ отправки");
            provider=Action("Способ отправки",0);provider.DropList=true;
            provider.AccessibleRole=AccessibleRole.DropList;provider.Font=host.Face(14);
            provider.Click+=(s,e)=>OpenProviders(false);
            addressCaption=Title();address=Field("address",2048,1);
            userCaption=Title();user=Field("user",256,2);
            secretCaption=Title();password=Field("password",4096,3);
            password.UseSystemPasswordChar=true;
            password.ContextMenu=new ContextMenu();
            help=Note();status=Note();secretHint=Note();
            secretHint.Text=L("Оставьте пустым, чтобы сохранить прежний");
            browse=Action("Обзор…",3);test=Action("Проверить",4);cancel=Action("Отмена",5);save=Action("Сохранить",6);
            test.ActionRow=true;
            save.BackColor=palette.accent;save.ForeColor=palette.onAccent;
            browse.Click+=(s,e)=>Browse();
            test.Click+=(s,e)=>Submit(false);save.Click+=(s,e)=>Submit(true);
            cancel.Click+=(s,e)=>{
                if(busy){DialogResult=DialogResult.None;host.cancelTest?.Set();return;}
                DialogResult=DialogResult.Cancel;Close();
            };
            AcceptButton=save;CancelButton=cancel;
            // IButtonControl would otherwise set the result before the click,
            // closing the form while a cancellable test is still in flight.
            cancel.DialogResult=DialogResult.None;
            foreach(Control item in fields.Controls)item.Enter+=(s,e)=>Reveal(item);
            SelectProvider(Math.Max(0,Array.IndexOf(providers,initial??original.kind)));
            FooterRule(cancel);
            FormClosing+=(s,e)=>{
                if(busy&&e.CloseReason==CloseReason.UserClosing){
                    e.Cancel=true;DialogResult=DialogResult.None;host.cancelTest?.Set();
                }else{selecting=true;password.Clear();password.ClearUndo();}
            };
        }
        private void OpenProviders(bool keyboard){
            if(busy||!provider.Enabled||selection?.Visible==true)return;
            selection?.Dispose();
            var rows=providers.Select((kind,i)=>new MenuRow(host.Provider(kind),()=>{
                if(selected!=i)SelectProvider(i);
                provider.Focus();
            },selected==i)).ToList();
            selection=host.CreateMenu(this,rows,host.scale,provider.Width,host.baseScale);
            OpenMenu(this,selection,RectangleToClient(provider.RectangleToScreen(provider.ClientRectangle)),false,host.Px(4));
            if(keyboard&&selection.Visible)selection.Items[selected].Select();
        }
        protected override bool ProcessCmdKey(ref Message msg,Keys key){
            if(selection?.Visible!=true){
                if(provider.Focused&&(key==Keys.F4||key==Keys.Down||key==Keys.Up||
                    key==(Keys.Alt|Keys.Down)||key==Keys.Enter)){OpenProviders(true);return true;}
                if(key==(Keys.Control|Keys.Enter)){Submit(false);return true;}
            }
            return base.ProcessCmdKey(ref msg,key);
        }
        private void SelectProvider(int index){
            selecting=true;selected=index;
            int k=Kind;bool folder=SyncFolder(k),app=k==9;
            bool same=original.Exists&&!original.corrupt&&original.kind==k;
            string hh=FixedHost(k);
            provider.Text=host.Provider(k);
            provider.AccessibleName=providerCaption.Text+" · "+provider.Text;
            addressCaption.Text=L(folder?"Папка назначения":app?"Подключение и папка в rclone":hh!=""?"Папка в облаке":"Адрес HTTPS");
            address.AccessibleName=addressCaption.Text;
            userCaption.Text=L(app?"Программа rclone.exe":k==4?"Электронная почта":"Имя пользователя");
            user.AccessibleName=userCaption.Text;
            secretCaption.Text=L(k==3?"Токен доступа":"Пароль приложения");
            password.AccessibleName=secretCaption.Text;
            // Credentials must never leak across providers, including via Ctrl+Z.
            password.Clear();password.ClearUndo();
            user.Text=same?original.user:"";user.ClearUndo();
            address.Text=same?original.address:hh==""?"":"/";
            if(hh!=""&&address.Text.StartsWith("https://"+hh+"/",StringComparison.Ordinal))
                address.Text=address.Text.Substring(8+hh.Length);
            if(folder){
                var sources=ClientFolders();
                string clients=string.Join(", ",sources.Keys.Select(key=>host.Provider(int.Parse(key))));
                help.Text=clients==""?L("Выберите папку синхронизации или сетевого диска."):L("Найдены папки клиентов")+" · "+clients;
                if(!same&&sources.Count==1)address.Text=sources.Values.First();
            }else help.Text=L(k==4?"Укажите полный адрес почты Mail и пароль для внешнего приложения.":app?
                "Сначала подключите облако в rclone config. Укажите путь вида drive:Screenshots.":k==3?
                "Сервер принимает PNG или JPEG в поле file. Токен передаётся отдельно.":k==1?
                "Для Яндекс Диска нужен пароль приложения WebDAV.":"Укажите адрес папки WebDAV и пароль приложения.");
            address.ClearUndo();selecting=false;
            SetStatus(DefaultStatus);
        }
        private void FieldChanged(TextBox edit){
            if(selecting||busy||Disposing||IsDisposed)return;
            if(problem!=null||status.Text!=DefaultStatus)SetStatus(DefaultStatus);
            else if(edit!=password&&secretHint.Visible!=ReuseSecret)Arrange();
        }
        private void SetStatus(string text,TextBox field=null,bool error=false){
            problem=field;
            status.Text=text;status.AccessibleName=text;
            status.ForeColor=error?palette.accentText:palette.sub;
            Arrange();
            if(field!=null){field.Focus();field.SelectAll();}
            if(field!=null||text!=DefaultStatus)Reveal(status);
        }
        private void ScrollFields(int value){
            int top=Math.Max(0,Math.Min(value,fields.Height-bodyClip.Height));
            fields.Top=-top;
            fieldScroll.Sync(top,fields.Height,bodyClip.Height);
        }
        private void Reveal(Control field){
            if(field==null||!fields.Contains(field))return;
            while(field.Parent!=fields)field=field.Parent;
            if(field==provider){ScrollFields(0);return;}
            int margin=host.Px(5);
            int top=field==address.Parent?addressCaption.Top:field==user.Parent?userCaption.Top:
                field==password.Parent?secretCaption.Top:field.Top;
            if(top+fields.Top<margin)ScrollFields(top-margin);
            else if(field.Bottom+fields.Top>bodyClip.Height-margin)ScrollFields(field.Bottom-bodyClip.Height+margin);
        }
        protected override void OnMouseWheel(MouseEventArgs e){
            if(fields==null||fields.Height<=bodyClip.Height){base.OnMouseWheel(e);return;}
            wheel+=e.Delta;
            ScrollFields(-fields.Top-wheel/120*host.Px(48));wheel%=120;
            if(e is HandledMouseEventArgs wheelEvent)wheelEvent.Handled=true;
        }
        private void Arrange(){
            int P(int n)=>host.Px(n);
            int gap=P(host.ui.Gap),pad=P(host.Inset(20));
            int total=Math.Min(P(width),BodyLimit.Width),inner=total-2*pad;
            int spacing=P(host.Inset(16)),y=spacing,lh=Math.Max(P(21),providerCaption.Font.Height+P(2));
            int field=Math.Max(P(host.FieldHeight),Math.Max(Math.Max(save.Font.Height,provider.Font.Height),address.Height)+P(10));
            int small=Math.Max(1,gap/2);
            int NoteHeight(Label label)=>TextRenderer.MeasureText(label.Text,label.Font,
                new Size(Math.Max(1,inner),int.MaxValue),paragraphStyle).Height+P(5);
            SuspendLayout();fields.SuspendLayout();
            bool endsWithNote=false;
            void Place(Control item,int h){
                item.Bounds=R(pad-1,y,inner,h);y+=h;
            }
            void MessageBelow(Label label,int space){
                y+=space;Place(label,NoteHeight(label));endsWithNote=true;
            }
            void Row(DesktopLabel title,Control item,bool visible,bool chooser=false){
                title.Visible=item.Visible=visible;
                if(!visible)return;
                if(item!=provider)y+=endsWithNote?gap-small:gap;
                Place(title,lh);y+=small;
                int button=chooser?Math.Min(inner/2,Math.Max(P(96),TextRenderer.MeasureText(browse.Text,browse.Font).Width+P(20))):0;
                item.Bounds=R(pad-1,y,inner-(chooser?button+gap:0),field);
                if(chooser)browse.Bounds=R(pad-1+inner-button,y,button,field);
                y+=field;endsWithNote=false;
                if(item==provider)MessageBelow(help,small);
                if(item==password.Parent&&ReuseSecret)MessageBelow(secretHint,small);
                if(problem!=null&&item==problem.Parent)MessageBelow(status,gap);
            }
            browse.Visible=Kind==9||SyncFolder(Kind);
            secretHint.Visible=ReuseSecret;
            Row(providerCaption,provider,true);
            Row(addressCaption,address.Parent,true,SyncFolder(Kind));
            Row(userCaption,user.Parent,NeedsUser,Kind==9);
            Row(secretCaption,password.Parent,NeedsSecret);
            if(problem==null)MessageBelow(status,endsWithNote?0:gap);
            // Keep the clipped viewport above the footer rule. A final text
            // line contributes its own leading to the visible bottom gap.
            int footer=P(18),fullHeight=y+Math.Max(0,spacing-P(4)-(endsWithNote?small:0));
            int visibleHeight=Math.Max(1,Math.Min(fullHeight,BodyLimit.Height-field-pad-footer));
            bodyClip.Bounds=R(1,BodyTop,total-2,visibleHeight);
            fields.Bounds=R(0,0,bodyClip.Width,fullHeight);
            fieldScroll.Bounds=R(bodyClip.Width-P(12),P(4),P(12),visibleHeight-P(8));
            ScrollFields(0);
            y=BodyTop+visibleHeight+footer;
            int action=ActionWidth(inner-gap,test,cancel,save);
            test.Bounds=R(pad,y,action,field);
            PlaceActions(cancel,save,total-pad,y,action,field,gap);
            FitBody(total,y+field+pad-BodyTop);
            fields.ResumeLayout(true);ResumeLayout(true);
            if(problem==null&&Visible&&fields.ContainsFocus)Reveal(ActiveControl);
        }
        protected override void Dispose(bool disposing){
            if(disposing){selection?.Dispose();password?.ContextMenu?.Dispose();}
            base.Dispose(disposing);
        }
        private void Browse(){
            if(Kind==9){
                using(var picker=new OpenFileDialog{Title=host.T("Программа rclone.exe"),Filter="rclone.exe|rclone.exe",
                    DereferenceLinks=false,RestoreDirectory=true,CheckFileExists=true}){
                    if(picker.ShowDialog(this)==DialogResult.OK)user.Text=picker.FileName;
                }
            }else if(SyncFolder(Kind)){
                using(var picker=new FolderBrowserDialog{Description=host.T("Папка назначения"),ShowNewFolderButton=true}){
                    if(picker.ShowDialog(this)==DialogResult.OK)address.Text=picker.SelectedPath;
                }
            }
        }
        private DestinationDraft Draft()=>new DestinationDraft{kind=Kind,revision=original.version,
            address=StoreAddress(Kind,address.Text),user=NeedsUser?user.Text.Trim():"",
            password=NeedsSecret?password.Text:""};
        private bool Valid(DestinationDraft draft){
            try{
                if(string.IsNullOrWhiteSpace(address.Text))throw new ApplicationException(SyncFolder(Kind)?
                    "Укажите полный путь к папке.":Kind==9?"Введите адрес вида drive:Screenshots.":FixedHost(Kind)!=""?
                    "Укажите получателя.":"Укажите полный адрес, начинающийся с https://");
                host.CheckDestination(draft);
                return true;
            }catch(ApplicationException ex){
                TextBox field;
                switch(ex.Message){
                    case "Выберите локальный файл rclone.exe.":
                    case "Введите полный адрес электронной почты.":
                    case "Укажите имя пользователя.":field=user;break;
                    case "Введите пароль приложения.":field=password;break;
                    default:field=address;break;
                }
                SetStatus(L(ex.Message),field,true);
                return false;
            }
        }
        private async void Submit(bool persist){
            if(busy)return;
            if(host.storeActive){SetStatus(L("Подключение занято или недоступно. Изменений нет."),error:true);return;}
            var draft=Draft();
            try{
                if(!Valid(draft))return;
                string question=persist?(original.mode!=0?"Сохранить подключение и выключить автоотправку?":"Сохранить подключение без автоотправки?"):
                    "Отправить пример ShareY-test.png этому получателю?";
                string prompt=L(question)+"\n\n"+host.Provider(Kind)+"\n"+TargetName(Kind,draft.address);
                if(Kind==9)prompt+="\n"+draft.user;
                if(!persist)prompt+="\n\n"+L("Отправится только созданный программой ShareY-test.png. Ваши снимки не будут использованы.");
                if(persist&&original.HasQueue&&!draft.Existing(original))prompt+="\n\n"+L("Прежняя очередь останется без отправки новому получателю.");
                if(!host.Confirm(this,persist?Text:L("Отправить пример?"),prompt,L(persist?"Сохранить":"Отправить PNG")))return;
                busy=true;SetStatus(L(persist?"Сохранение":"Проверка подключения…"));
                foreach(var control in new Control[]{address,user,password,browse,provider,save,test})control.Enabled=false;
                cancel.Enabled=!persist;
                int code=await host.Exchange(persist?6:3,draft);
                if(IsDisposed||host.closing)return;
                if(code!=0){SetStatus(L(StoreError(code)),error:true);return;}
                if(persist){changed=true;busy=false;DialogResult=DialogResult.OK;Close();}
                else SetStatus(L("Тестовый PNG отправлен. Проверьте его в хранилище."));
            }catch(ApplicationException ex){if(!IsDisposed&&!host.closing)SetStatus(L(ex.Message),error:true);}
            catch(Exception){if(!IsDisposed&&!host.closing)SetStatus(L("Проверьте поля подключения."),error:true);}
            finally{
                draft.password="";busy=false;
                if(!IsDisposed)foreach(var control in new Control[]{address,user,password,browse,provider,save,test,cancel})control.Enabled=true;
            }
        }
#if PREVIEW_TEST
        internal bool InspectLayout(){
            var controls=fields.Controls.Cast<Control>().Where(c=>c.Visible).ToArray();
            return controls.All(a=>controls.All(b=>a==b||!a.Bounds.IntersectsWith(b.Bounds)))&&
                (new Control[]{address.Parent,user.Parent,password.Parent,browse,test,cancel,save})
                    .All(c=>!c.Visible||c.Height==provider.Height)&&test.Width==save.Width&&save.Width==cancel.Width&&
                test.Top-bodyClip.Bottom>=host.Px(17)&&save.Bottom<=ClientSize.Height&&bodyClip.Top==BodyTop&&
                fieldScroll.Visible==(fields.Height>bodyClip.Height)&&(problem==null||
                    problem.Parent.Top+fields.Top>=0&&status.Bottom+fields.Top<=bodyClip.Height);
        }
        internal bool InspectFieldScroll(){
            if(!Program.Quiet)throw new InvalidOperationException();
            if(!fieldScroll.Visible)return true;
            int footer=save.Top;
            OnMouseWheel(new MouseEventArgs(MouseButtons.None,0,0,0,1200));
            if(fields.Top!=0)return false;
            OnMouseWheel(new MouseEventArgs(MouseButtons.None,0,0,0,-1200));
            if(fields.Bottom!=bodyClip.Height)return false;
            provider.Focus();
            return fields.Top==0&&save.Top==footer;
        }
        internal bool InspectSecretHint=>secretHint.Visible;
        internal string InspectValidation(){
            if(!Program.Quiet)throw new InvalidOperationException();
            var draft=Draft();
            try{return Valid(draft)?null:problem.Name;}
            finally{draft.password="";}
        }
        internal ContextMenuStrip InspectMenu(){
            if(!Program.Quiet)throw new InvalidOperationException();
            provider.Focus();
            var msg=new Message();ProcessCmdKey(ref msg,Keys.F4);
            return selection;
        }
        internal void InspectProvider(int kind){
            if(!Program.Quiet)throw new InvalidOperationException();
            SelectProvider(Array.IndexOf(providers,kind));
        }
#endif
    }
 }
}
