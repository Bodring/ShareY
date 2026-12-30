using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // The save mask mirrors pvPresetField. Credentials, output directory,
    // hotkeys, video and microphone options are deliberately absent.
    private static readonly (string key,int mask)[] profileFields={
        ("HDR",32),("Cursor",8),("Shadow",16),("FinishOnRelease",1),("Detect",64),("Magnifier",64),
        ("Save",2),("Copy",2),("Format",4),("Quality",4),("Compression",4),("Threshold",4),
        ("CaptureSound",256),("KeepWarm",256),("WarmSeconds",256),("ExportScale",128),
        ("ExportFilter",128),("ScaleAll",128),("NativeEditor",0),("FrameRatio",64)
    };
    private static readonly string[] profileChoices={"Режим области","Сохранение","Формат и качество","Курсор",
        "Тень окна","Коррекция HDR","Рамка и лупа","Масштаб результата","Звук и подготовка"};
    private string ProfileName(int slot){
        var name=Option("ProfileName"+(slot+1));
        return string.IsNullOrWhiteSpace(name)?T("Профиль")+" "+(slot+1):name;
    }
    private bool Saved(int slot)=>Option("Preset"+(slot+1)).Length!=0;
    private int ProfileMask(int slot){
        int mask=Value("PresetMask"+(slot+1),511);
        return Saved(slot)?(mask>0&&mask<512?mask:511):7;
    }
    private int[] SlotValues(int slot){
        var fields=Option("Preset"+(slot+1)).TrimEnd(',').Split(',');
        if(fields.Length!=profileFields.Length)return null;
        var values=new int[fields.Length];
        for(int n=0;n<values.Length;n++)if(!int.TryParse(fields[n],out values[n]))return null;
        return values;
    }
    private bool SlotMatches(int slot){
        var values=SlotValues(slot);int mask=ProfileMask(slot);
        if(values==null)return false;
        for(int n=0;n<values.Length;n++)if((mask&profileFields[n].mask)!=0&&Value(profileFields[n].key)!=values[n])return false;
        return true;
    }
    private string DestinationLabel(int save,int copy)=>T(save==0?"Только буфер":copy==0?"Только файл":"Файл и буфер");
    private string ProfileSummary(int slot){
        var values=SlotValues(slot);if(values==null)return T("Свободно");
        int mask=ProfileMask(slot);
        var items=new List<string>();
        if((mask&4)!=0)items.Add(values[8]==0?"PNG":values[8]==1?"JPEG "+values[9]+"%":T("Авто"));
        if((mask&2)!=0)items.Add(DestinationLabel(values[6],values[7]));
        if((mask&8)!=0)items.Add(T(values[1]!=0?"С курсором":"Без курсора"));
        if((mask&1)!=0)items.Add(T(values[3]!=0?"Быстрый снимок":"С разметкой"));
        for(int j=4;j<9;j++)if((mask&(1<<j))!=0)items.Add(T(profileChoices[j]));
        return string.Join(" · ",items);
    }
    private string SaveNotice(int save,int copy,bool preset){
        bool enable=save!=0&&Value("Save")==0;
        if(!enable&&(!preset||copy==Value("Copy")&&save==Value("Save")))return "";
        string message=SaveLabel+"  →  "+DestinationLabel(save,copy);
        if(!enable)return message;
        if(CloudActive)message+="\n\n"+DeliveryMode(destination.mode)+" · "+Provider(destination.kind);
        if(!CloudActive||destination.mode!=1)message+="\n\n"+T("Папка снимков")+"\n"+catalog.Root;
        if(File.Exists(StoreFile)&&(destination==null||destination.corrupt||destination.version!=DestinationVersion()))
            message+="\n\n"+T("Проверьте отправку в облако перед сохранением.");
        return message;
    }
    private bool AllowOutput(int save,int copy,bool preset){
        var message=SaveNotice(save,copy,preset);
        if(message.Length==0)return true;
#if PREVIEW_TEST
        if(Program.Quiet){testOutputWarning=message;return false;}
#endif
        return Confirm(this,T("Изменить сохранение?"),message,T("Применить"));
    }
    private void ApplySlot(int slot){
        int[] values=SlotValues(slot);
        if(values==null)throw new InvalidDataException();
        if((ProfileMask(slot)&2)!=0&&!AllowOutput(values[6],values[7],true))return;
        Preset(slot,-2);
    }
    private static readonly (string title,string detail,string icon,int quick,int save,int copy,int format)[] builtins={
        ("Стандартный","Сохранить файл и скопировать снимок","capture",1,1,1,2),
        ("С разметкой","Разметить, сохранить в PNG и скопировать","tool-freehand",0,1,1,0),
        ("Только буфер","Только скопировать, без файла","copy",1,0,1,-1),
        ("Только файл","Сохранить в PNG, не меняя буфер","save",1,1,0,0)
    };
    private int CurrentBuiltin(){
        if(profileSlot>=0&&SlotMatches(profileSlot))return -1;
        for(int i=0;i<builtins.Length;i++){
            var p=builtins[i];
            if(Value("FinishOnRelease")==p.quick&&Value("Save")==p.save&&Value("Copy")==p.copy&&
                (p.format<0||Value("Format")==p.format))return i;
        }
        return -1;
    }
    private int quickProfileChange;
    private void ActivatePreset(int kind){
        var p=builtins[kind];
        if(!AllowOutput(p.save,p.copy,true))return;
        // Clipboard-only does not change the remembered file format.
        if(p.format<0)Apply(("FinishOnRelease",p.quick),("Save",p.save),("Copy",p.copy));
        else Apply(("FinishOnRelease",p.quick),("Save",p.save),("Copy",p.copy),("Format",p.format));
        quickProfileChange=changeId;
    }
    private void SetSave(int save,int copy){
        if(save!=0&&Value("Save")==0&&File.Exists(StoreFile)&&!AllowOutput(save,copy,false))return;
        Apply(("Save",save),("Copy",copy));
    }
    private static int ProfileKey(Keys key){
        if((key&Keys.Modifiers)!=Keys.Control)return -1;
        int i=(int)(key&Keys.KeyCode)-(int)Keys.D1;
        return i>=0&&i<3?i:-1;
    }
    private sealed class ProfileDialog : OptionsDialog {
        private readonly TextBox title;
        private readonly CheckBox[] choices=new CheckBox[9];
        private readonly DesktopButton[] tabs=new DesktopButton[3];
        private readonly DesktopButton ok;
        private readonly bool rename;
        private readonly string[] draftNames=new string[3];
        private readonly int[] draftMasks=new int[3];
        internal int Slot {get;private set;}=-1;
        internal string Title=>title.Text.Trim(' ','\t','\'','"');
        internal int Mask=>rename?-1:Enumerable.Range(0,choices.Length).Where(i=>choices[i].Checked).Sum(i=>1<<i);
        internal bool CanCommit=>ok.Enabled;
        internal ProfileDialog(Shell owner,int index,bool renameOnly):base(owner,renameOnly?"Переименовать":"Сохранить профиль",EditorWidth(owner,510),150){
            rename=renameOnly;
            int y=Pad;
            if(!rename){SlotButtons(y);y+=FieldH+Gap;}
            Block("Название",ref y,true);y+=Math.Max(4,Gap/2);
            title=Input("Название",y,"",24);y+=FieldH;
            if(!rename){
                y+=Pad;
                Block("Какие параметры применять",ref y,true);y+=Math.Max(4,Gap/2);
                int first=profileChoices.Where((s,i)=>i%2==0).Max(CheckWidth);
                int second=profileChoices.Where((s,i)=>i%2!=0).Max(CheckWidth);
                int cols=first+second+Gap<=Span?2:1;
                int split=cols==1?Span:Math.Max(first,Math.Min((Span-Gap)/2,Span-Gap-second));
                var choiceFace=EditorFace("body",host.Px(CheckH),host.Px(Span)-CheckMark,profileChoices);
                for(int i=0;i<choices.Length;i++){
                    int left=i%cols==0?0:split+Gap;
                    choices[i]=Check(profileChoices[i],Pad+left,y+i/cols*CheckH,left==0?split:Span-left,false);
                    choices[i].Font=choiceFace;
                }
                y+=((choices.Length+cols-1)/cols)*CheckH+Gap;
                Block("Папка снимков, адрес облака и клавиши в профиль не входят.",ref y);
            }
            ok=Footer(y+(rename?Pad:FooterGap),rule:!rename);
            title.TextChanged+=(s,e)=>ValidateInput();
            if(!rename)foreach(var item in choices)item.CheckedChanged+=(s,e)=>ValidateInput();
            SelectSlot(index);
            Shown+=(s,e)=>{title.Focus();title.SelectAll();};
        }
        private void SlotButtons(int y){
            var bounds=BodyAt(Pad,y,Span,FieldH);
            for(int i=0;i<tabs.Length;i++){
                int target=i;
                tabs[i]=new DesktopButton(palette){DisplayScale=host.scale,UseMnemonic=false,
                    Font=EditorFace("action",bounds.Height-2*host.Px(SegmentInset))};
                tabs[i].Click+=(s,e)=>SelectSlot(target);
            }
            Controls.Add(new DialogTabs(palette,host.scale,bounds,L("Профили"),tabs));
        }
        private void ValidateInput(){
            string name=Title;
            ok.Enabled=name.Length>0&&!name.Any(char.IsControl)&&!char.IsHighSurrogate(name[name.Length-1])&&Mask!=0;
        }
        protected override bool ProcessCmdKey(ref Message msg,Keys key){
            int slot=ProfileKey(key);
            if(rename||slot<0)return base.ProcessCmdKey(ref msg,key);
            SelectSlot(slot);title.Focus();title.SelectAll();return true;
        }
        internal void SelectSlot(int index){
            if(Slot==index)return;
            if(Slot>=0&&!rename){draftNames[Slot]=title.Text;draftMasks[Slot]=Mask;}
            Slot=index;title.Text=draftNames[index]??host.ProfileName(index);
            if(!rename){
                for(int i=0;i<3;i++){
                    var tab=tabs[i];tab.BackColor=i==index?palette.SegmentChoice:palette.SegmentTrack;
                    tab.ForeColor=i==index?palette.ink:palette.sub;
                    string shortcut="Ctrl+"+(i+1);
                    string name=host.Saved(i)?host.ProfileName(i):L("Свободно");
                    tab.AccessibleName=shortcut+"  ·  "+name;
                    tab.Text=LabelPixels(tab.AccessibleName,tab.Font)<=tab.Width-8?tab.AccessibleName:
                        host.Saved(i)?name:shortcut;
                }
                int mask=draftNames[index]==null?host.ProfileMask(index):draftMasks[index];
                for(int i=0;i<choices.Length;i++)choices[i].Checked=(mask&(1<<i))!=0;
            }
            ValidateInput();
        }
    }
    private void EditSlot(int slot=-1,bool rename=false){
        if(slot<0){slot=0;while(slot<2&&Saved(slot))slot++;}
        using(var dialog=new ProfileDialog(this,slot,rename)){
            if(dialog.ShowDialog(this)!=DialogResult.OK||!dialog.CanCommit)return;
            slot=dialog.Slot;
            if(!rename&&Saved(slot)&&!Confirm(this,T("Обновить сохранённый профиль?"),
                ProfileName(slot)+"\n"+ProfileSummary(slot),T("Обновить профиль")))return;
            Preset(slot,dialog.Mask,dialog.Title);
        }
    }
    private void ProfileActions(int slot){
        if(!Saved(slot)){EditSlot(slot);return;}
        MenuAt("slot-"+slot,("Применить",()=>ApplySlot(slot)),("Переименовать",()=>EditSlot(slot,true)),
            ("Сохранить текущие параметры",()=>EditSlot(slot)),
            ("Удалить",()=>{if(Confirm(this,T("Удалить профиль?"),ProfileName(slot),T("Удалить")))Preset(slot,0);}));
    }
    // These captions are localized, and the saved summary may contain all
    // nine options. Keep whole words where possible and allow CJK wrapping.
    private string[] ProfileLines(string text,int width){
        if(Measure(text,13)<=width)return new[]{text};
        var lines=new List<string>();
        while(text.Length!=0){
            int lo=1,hi=text.Length;
            while(lo<hi){
                int mid=(lo+hi+1)/2;
                if(Measure(text.Substring(0,mid),13)<=width)lo=mid;else hi=mid-1;
            }
            int space=lo==text.Length?-1:text.LastIndexOf(' ',lo);
            int length=space>0?space:lo;
            lines.Add(text.Substring(0,length));
            text=text.Substring(length).TrimStart();
        }
        return lines.ToArray();
    }
    private int ProfileContinuation=>Unit(PairStep(Face(13),Face(13),scale,LineGap));
    private void ProfilePair(Rectangle bounds,string title,string[] lines,int size){
        // Centre the complete block, including any continuation lines.
        int continuation=ProfileContinuation;
        bounds.Height-=(lines.Length-1)*continuation;
        TextPair(bounds,title,lines[0],size);
        if(lines.Length==1)return;
        bounds.Y+=Unit(PairStep(Face(size,true),Face(13),scale,LineGap))/2;
        for(int i=1;i<lines.Length;i++){
            bounds.Y+=continuation;
            Label(lines[i],bounds,13,c.sub);
        }
    }
    private int ProfileButtons(int x,int y,int w){
        const int gap=10;
        int cols=w>=900?4:2;
        int minimum=builtins.Max(p=>Measure(T(p.title),14,true))+56;
        while(cols>1&&(w+gap)/cols-gap<minimum)cols/=2;
        int width=(w+gap)/cols-gap;
        int current=CurrentBuiltin();
        var details=builtins.Select(p=>ProfileLines(T(p.detail),width-56)).ToArray();
        int height=PairHeight(72,14)+(details.Max(lines=>lines.Length)-1)*ProfileContinuation;
        for(int n=0;n<builtins.Length;n++){
            int index=n;
            var preset=builtins[n];
            int left=x+n%cols*(width+gap),top=y+n/cols*(height+gap);
            bool on=current==n;
            var r=R(left,top,n%cols==cols-1?x+w-left:width,height);
            Button("preset-"+n,r,T(preset.title)+" · "+T(preset.detail),()=>ActivatePreset(index),on?c.active:c.card,on?c.accent:c.line);
            IconAt(preset.icon,left+15,top+height/2-8);
            ProfilePair(R(left+41,top,r.Width-56,height),T(preset.title),details[n],14);
        }
        return y+(builtins.Length/cols)*(height+gap);
    }
    private int ProfilesPage(int x,int top,int w){
        SettingsHead(x,top,w,"Профили",OpenParent);
        int y=ProfileButtons(x,top+75,w);
        y=Category(x,y,w,"Мои профили");
        for(int n=0;n<3;n++){
            int slot=n;
            string name=ProfileName(n),summary=ProfileSummary(n);
            string keys="Ctrl + "+(n+1);
            int keyWidth=Math.Min(95,KeyCapsWidth(keys)),width=w-48-18-keyWidth-14;
            var lines=ProfileLines(summary,width);
            int height=PairHeight(80,16)+(lines.Length-1)*ProfileContinuation;
            var rect=R(x,y,w,height);
            bool current=profileSlot==n&&SlotMatches(n);
            Button("slot-"+slot,rect,name+" · "+summary,()=>ProfileActions(slot),current?c.active:c.card,current?c.accent:c.line);
            IconAt("save",x+18,y+height/2-8);
            ProfilePair(R(x+48,y,width,height),name,lines,16);
            KeyCaps(rect.Right-18,y+height/2,keys,keyWidth);
            y=rect.Bottom+10;
        }
        Command("save-profile",R(x,y+15,Math.Min(w,310),39),"save","Сохранить текущие параметры",()=>EditSlot(),primary:true);
        return y+82;
    }
 }
}
