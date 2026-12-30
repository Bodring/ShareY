using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using System.Text;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Keep the order from shared/Commands.h. Map display order separately.
    private static readonly (string key,string name,string icon,int standard)[] keyActions={
        ("KeyRegion","Снимок области","region",556),("KeyMonitor","Монитор под курсором","capture-monitor",44),
        ("KeyWindow","Активное окно","capture-window",300),("KeyVideo","Видео MP4","record",1068),
        ("KeyGIF","GIF","record",1580),("KeyPicker","Пипетка","eyedropper",585),
        ("KeyOCR","Текст последнего снимка","copy-text",1589),("KeyRepeat","Повторить область","refresh",1592)
    };
    private int keyTab;
    private string KeyLabel(string key)=>ComboText(Value(key));
    private static string VirtualName(int vk){
        if(vk==44)return "PrtScr";
        if(vk>='A'&&vk<='Z'||vk>='0'&&vk<='9')return ((char)vk).ToString();
        if(vk>=112&&vk<=135)return "F"+(vk-111);
        uint scan=MapVirtualKeyW((uint)vk,4);
        var buffer=new StringBuilder(64);
        if(scan!=0&&GetKeyNameTextW((int)((scan&255)<<16|((scan&0xff00)!=0?1u<<24:0)),buffer,buffer.Capacity)>0)
            return buffer.ToString();
        return "VK "+vk.ToString("X2");
    }
    private static string ComboText(int value){
        if(value==0)return "—";
        return ((value&512)!=0?"Ctrl + ":"")+((value&256)!=0?"Alt + ":"")+((value&1024)!=0?"Shift + ":"")+
            ((value&2048)!=0?"Win + ":"")+VirtualName(value&255);
    }
    // Mirrors keyValid in the native core. It validates again atomically on
    // write and reports per-command RegisterHotKey failures through PV_CONFIG.
    private static bool ValidCombo(int value){
        int vk=value&255;
        if(value==0)return true;
        if(value<0||value>4095||vk<8||vk>254||vk==16||vk==17||vk==18||vk==91||vk==92||vk>=160&&vk<=165||
           vk==27||vk==9||vk==8||vk==20||vk==145||vk==144||vk==123||vk==115&&(value&256)!=0)return false;
        return vk==44||vk>=112&&vk<=135||(value&0xb00)!=0;
    }
    private string KeyError(int slot,int value){
        if(!ValidCombo(value))return T("Добавьте Ctrl, Alt или Win либо выберите другую клавишу.");
        for(int i=0;i<keyActions.Length;i++)if(value!=0&&i!=slot&&Value(keyActions[i].key)==value)
            return T("Уже назначено")+" · "+T(keyActions[i].name);
        return "";
    }
    private bool AssignKey(int slot,int value){
        if((uint)slot>=keyActions.Length||KeyError(slot,value)!="")return false;
        Apply((keyActions[slot].key,value));return true;
    }
    private void StandardKeys(){
        string summary=string.Join(Environment.NewLine,keyActions.Where(k=>Value(k.key)!=k.standard)
            .Select(k=>T(k.name)+"    "+KeyLabel(k.key)+"  →  "+ComboText(k.standard)));
        if(summary.Length==0)return;
        if(Confirm(this,T("Вернуть стандартные сочетания?"),summary,T("Применить")))RestoreKeys();
    }
    private void RestoreKeys()=>Apply(keyActions.Select(k=>(k.key,k.standard)).ToArray());
    private sealed class KeyDialog : OptionsDialog {
        private readonly int slot;
        private readonly TextBox entry;
        private readonly CheckBox[] modifiers=new CheckBox[4];
        private readonly int[] bits={512,256,1024,2048};
        private readonly Label status;
        private readonly DesktopButton ok;
        internal int Value {get;private set;}
        internal bool Valid=>ok.Enabled;
        internal KeyDialog(Shell host,int index):base(host,keyActions[index].name,EditorWidth(host,510),310){
            slot=index;
            int y=Pad;
            Block("Нажмите сочетание или выберите PrtScr.",ref y,true);y+=Gap;
            entry=Input("Сочетание клавиш",y);y+=FieldH+Gap;
            entry.ReadOnly=true;entry.ShortcutsEnabled=false;entry.TextAlign=HorizontalAlignment.Center;
            var names=new[]{"Ctrl","Alt","Shift","Win"};
            int print=Math.Max(86,ActionWidth("PrtScr")),minimum=names.Max(CheckWidth);
            bool inline=minimum*4+print+Gap<=Span;
            int columns=minimum*4<=Span?4:2;
            int available=inline?Span-print-Gap:Span;
            int step=Math.Max(FieldH,CheckH);
            for(int i=0;i<modifiers.Length;i++){
                int n=i,left=i%columns*available/columns,right=(i%columns+1)*available/columns;
                modifiers[i]=Check(names[i],Pad+left,y+i/columns*step,right-left,false,step);
                modifiers[i].Click+=(s,e)=>{Set((Value&255)|ModifierBits(),false);entry.Focus();};
            }
            if(!inline)y+=step*(4/columns)+Gap;
            ButtonAt("PrtScr",inline?width-Pad-print:Pad,y+(step-FieldH)/2,inline?print:Span,()=>Set(44|ModifierBits()));
            y+=step+Gap;
            var warnings=keyActions.Select(k=>L("Уже назначено")+" · "+L(k.name))
                .Concat(new[]{"Добавьте Ctrl, Alt или Win либо выберите другую клавишу."}).ToArray();
            status=Block("Backspace снимает назначение. Esc отменяет изменения.",ref y,false,warnings);
            y+=Gap;
            const string remove="Снять назначение",restore="Вернуть стандартное";
            int half=(Span-Gap)/2;
            bool stack=Math.Max(ActionWidth(remove),ActionWidth(restore))>half;
            ButtonAt(remove,Pad,y,stack?Span:half,()=>Set(0));
            if(stack)y+=FieldH+Gap;
            ButtonAt(restore,stack?Pad:width-Pad-half,y,stack?Span:half,()=>Set(keyActions[slot].standard));
            ok=Footer(y+FieldH+FooterGap);
            Set(host.Value(keyActions[slot].key));
            Shown+=(s,e)=>entry.Focus();
        }
        private int ModifierBits(){
            int result=0;for(int i=0;i<4;i++)if(modifiers[i].Checked)result|=bits[i];return result;
        }
        internal void Set(int value,bool sync=true){
            Value=value;
            if(sync)for(int i=0;i<4;i++)modifiers[i].Checked=(Value&bits[i])!=0;
            entry.Text=ComboText(value);
            string error=host.KeyError(slot,value);
            ok.Enabled=error.Length==0;
            status.Text=ok.Enabled?L("Backspace снимает назначение. Esc отменяет изменения."):error;
            status.ForeColor=ok.Enabled?palette.sub:palette.accent;
        }
        internal bool Record(Keys keys){
            int v=(int)(keys&Keys.KeyCode);
            if(v==27||v==9||keys==Keys.Enter||keys==(Keys.Alt|Keys.F4))return false;
            if(v==8){Set(0);return true;}
            if(v==16||v==17||v==18||v==91||v==92||v>=160&&v<=165)return true;
            int mods=((keys&Keys.Control)!=0?512:0)|((keys&Keys.Alt)!=0?256:0)|((keys&Keys.Shift)!=0?1024:0);
            Set(v|mods|(modifiers[3].Checked?2048:0));return true;
        }
        protected override bool ProcessCmdKey(ref Message msg,Keys keyData){
            if(entry.Focused&&Record(keyData))return true;
            return base.ProcessCmdKey(ref msg,keyData);
        }
    }
    private void EditKey(int index){
        using(var dialog=new KeyDialog(this,index)){
            if(dialog.ShowDialog(this)!=DialogResult.OK)return;
            if(!AssignKey(index,dialog.Value))Warn(KeyError(index,dialog.Value));
        }
    }
    private static readonly string[] keySeparator={" + "};
    private int KeyCapWidth(string label)=>Math.Max(23,Measure(label,12)+14);
    private int KeyCapsWidth(string name){
        int total=0;
        foreach(var part in name.Split(keySeparator,StringSplitOptions.RemoveEmptyEntries))
            total+=KeyCapWidth(part)+(total==0?0:4);
        return total;
    }
    private void KeyCaps(int right,int middle,string name,int limit){
        var parts=name.Split(keySeparator,StringSplitOptions.RemoveEmptyEntries);
        for(int i=parts.Length-1;i>=0;i--){
            string label=parts[i];int width=Math.Min(limit,KeyCapWidth(label));
            if(width<12)break;
            right-=width;Box(R(right,middle-12,width,24),5,c.field,c.line);
            Label(label,R(right+3,middle-12,width-6,24),12,c.ink,false,1);
            right-=4;limit-=width+4;
        }
    }
    private int ShortcutsPage(int x,int top,int w){
        var tabs=new[]{"Основные","Файлы","Просмотр","Окно"};
        int tabWidth=Math.Max(355,tabs.Length*(tabs.Max(t=>Measure(T(t),13,true,"action"))+12)+
            2*SegmentInset+(tabs.Length-1)*SegmentGap);
        bool inline=w>=710&&w-tabWidth-12>Measure(T("Горячие клавиши"),wide?27:24,true)+(wide?0:45);
        int y=top+74;
        SettingsHead(x,top,inline?w-tabWidth-5:w,"Горячие клавиши");
        int tabTop=inline?top+23:y;
        SettingTabs("key-tab",tabs,keyTab,inline?x+w-tabWidth:x,tabTop,inline?tabWidth:w,n=>{keyTab=n;scroll=0;});
        if(!inline)y+=FieldHeight+16;
        int block=w;
        bool Conflict(int index)=>index>=0&&(conflicts&(1<<index))!=0;
        string Warning(int index)=>T((Value(keyActions[index].key)&255)==44?
            "Проверьте PrtScr в параметрах «Ножниц».":"Сочетание занято другой программой");
        bool Fits((string title,string key,string icon)[] rows,int[] edit=null){
            for(int i=0;i<rows.Length;i++){
                int text=Measure(T(rows[i].title),14,edit!=null);
                if(edit!=null&&Conflict(edit[i]))text=Math.Max(text,Measure(Warning(edit[i]),12));
                if(text+KeyCapsWidth(rows[i].key)+72>(w-18)/2)return false;
            }
            return true;
        }
        int DrawGroup(int left,int start,string heading,(string title,string key,string icon)[] list,int[] edit=null){
            if(heading!=null){
                Label(T(heading),R(left,start,block,29),16,c.ink,true);start+=42;
            }
            int height=edit!=null&&edit.Any(Conflict)?PairHeight(70,14,12):56;
            Box(R(left,start,block,height*list.Length+4),12,c.card,c.line);
            for(int row=0;row<list.Length;row++){
                int sy=start+2+row*height,mid=sy+height/2;
                var item=list[row];string title=T(item.title);
                if(row>0)Line(left+15,sy,left+block-15,sy,c.line);
                int index=edit==null?-1:edit[row];
                bool failed=Conflict(index);
                if(index>=0){
                    string name=title+" · "+item.key+(failed?" · "+T("Сочетание занято другой программой"):"");
                    Button("binding-"+index,R(left+3,sy+2,block-6,height-4),name,()=>EditKey(index));
                }
                IconAt(item.icon,left+17,mid-8);
                int space=Math.Min(block-64,KeyCapsWidth(item.key));
                var text=R(left+44,sy,block-72-space,height);
                if(failed)TextPair(text,title,Warning(index),14,12,detailInk:c.accent);
                else Label(title,text,14,c.ink,index>=0);
                KeyCaps(left+block-16,mid,item.key,space);
            }
            return start+height*list.Length+24;
        }
        if(keyTab==0){
            y+=SettingToggle("Keys","Глобальные сочетания Preview","Keys",x,y,w,Value("Keys")==0?
                "Выключены, чтобы не мешать установленной ShareY.":"Действуют и при закрытом окне ShareY.");
            y+=14;
            Label(T("Назначения"),R(x,y,w-260,36),16,c.ink,true);
            Command("reset-keys",R(x+w-241,y,241,36),"refresh","Вернуть стандартные…",StandardKeys,keyActions.Any(k=>Value(k.key)!=k.standard),size:13);
            y+=47;
            (string title,string key,string icon)[] Bindings(int[] indices)=>indices.Select(i=>{
                var a=keyActions[i];return(a.name,KeyLabel(a.key),a.icon);
            }).ToArray();
            var a1=new[]{0,2,1,5};var a2=new[]{6,7,3,4};
            var leftRows=Bindings(a1);var rightRows=Bindings(a2);
            bool split=w>=710&&Fits(leftRows,a1)&&Fits(rightRows,a2);
            block=split?(w-18)/2:w;
            int end=DrawGroup(x,y,null,leftRows,a1);
            y=Math.Max(end,DrawGroup(split?x+w-block:x,split?y:end,null,rightRows,a2));
            if(conflicts!=0){
                Command("keys-retry",R(x,y,Math.Min(w,300),35),"refresh","Повторить регистрацию",()=>Apply(("Keys",Value("Keys"))));
                y+=54;
            }
        }
        var groups=new[]{
            ("Навигация",new[]{("Поиск команд","Ctrl + K","tool-magnify"),("Поиск в галерее","Ctrl + F","recent"),
                ("Боковая панель","Ctrl + B","toggle-sidebar"),("Выйти из ShareY","Ctrl + Q","exit")}),
            ("Галерея",new[]{("Открыть файл","Enter","tool-image"),("Добавить к выделению",T("Пробел"),"region"),
                ("Выделить всё","Ctrl + A","recent"),("Снять выделение","Esc","close"),
                ("В избранное","F","star"),("Обновить","Ctrl + R","refresh")}),
            ("Файлы",new[]{("Копировать","Ctrl + C","copy"),("Копировать путь","Ctrl + Shift + C","copy-text"),
                ("Переименовать","F2","tool-text"),("В корзину","Delete","delete"),
                ("Открыть в Windows","Ctrl + O","open"),("Показать в папке","Ctrl + Enter","open-folder")}),
            ("Действия",new[]{("Разметить","E","tool-freehand"),("Распознать текст","Ctrl + T","copy-text"),
                ("Закрепить поверх окон","P","tool-image"),("Линейка на снимке","U","tool-magnify"),
                ("Считать QR-код","Ctrl + Shift + Q","qr"),("Найти личные данные","Ctrl + Shift + B","tool-freehand")}),
            ("Просмотр",new[]{("Полный экран","F / F11","capture-monitor"),("Вписать","0","tool-image"),
                ("Предыдущий","←","back"),("Следующий","→","tool-image")}),
            ("Сравнение",new[]{("Рядом","1","tool-image"),("Наложение","2","tool-image"),("Отличия","3","tool-image")}),
            ("Окно",new[]{("Назад","Esc","back"),("Навигация","Tab","toggle-sidebar"),("Обновить","F5","refresh")}),
            ("Профили",new[]{("Профиль 1","Ctrl + 1","save"),("Профиль 2","Ctrl + 2","save"),("Профиль 3","Ctrl + 3","save")})
        };
        var first=groups[keyTab*2];var second=groups[keyTab*2+1];
        bool paired=w>=710&&Fits(first.Item2)&&Fits(second.Item2);
        block=paired?(w-18)/2:w;
        int bottom=DrawGroup(x,y,first.Item1,first.Item2);
        return Math.Max(bottom,DrawGroup(paired?x+w-block:x,paired?y:bottom,second.Item1,second.Item2))+10;
    }
 }
}
