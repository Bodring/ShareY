using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private static readonly int[] lensValues={6,8,10,12,16,20,24};
    private static readonly string[] frameChoices={"Свободные","1:1","4:3","16:9","9:16"};
    private bool? hasShadow;
    private bool regionAdvanced;
    private int RatioIndex=>Math.Max(0,Math.Min(frameChoices.Length-1,Value("FrameRatio")));
    private int RegionOptions(int x,int top,int w){
        SettingsHead(x,top,w,"Захват области");
        int y=top+74,field=ChoiceWidth(w);
        int row=RowHeight(58),detect=PairHeight(RowHeight(66));
        void Divider()=>Line(x+18,y,x+w-18,y,c.line);
        void Option(string name,string key,string[] labels,int[] values=null,string hint=null){
            var options=values??Enumerable.Range(0,labels.Length).ToArray();
            int index=Array.IndexOf(options,Value(key));
            string selected=index<0?Value(key).ToString():T(labels[index]);
            Button(key,R(x+2,y+2,w-4,row-4),T(name)+" · "+selected+(hint==null?"":" · "+T(hint)),
                ()=>SelectValue(key,key,options,labels));
            Label(T(name),R(x+18,y,w-field-48,row),15,c.ink,true);
            ChoiceField(key,x+w-18,y+row/2,field,selected);
            y+=row;
        }
        void Toggle(string name,string key,string hint=null){
            int h=hint==null?row:detect;
            SettingToggle(key,name,key,x,y,w,hint,h,grouped:true);
            y+=h;
        }
        bool quick=Value("FinishOnRelease")!=0;
        Box(R(x,y,w,(quick?3:2)*row),12,c.card,c.line);
        Option("После выделения","FinishOnRelease",new[]{"Быстрый снимок","С разметкой"},new[]{1,0});
        if(quick){
            Divider();
            Option("С пробелом","SpaceText",new[]{"Открыть разметку","Распознать текст"},
                hint:Value("SpaceText")!=0?"Ctrl + пробел открывает разметку.":"Ctrl + пробел распознаёт текст.");
        }
        Divider();Toggle("Курсор в кадре","Cursor");
        y=Category(x,y,w,"Выделение");
        bool magnifier=Value("Magnifier")!=0;
        Box(R(x,y,w,56+(magnifier?3:1)*row+detect),12,c.card,c.line);
        NumberField("Затемнение вокруг рамки","RegionDim",x,y,w,0,90,"%",grouped:true);y+=56;
        Divider();Toggle("Показывать лупу","Magnifier");
        if(magnifier){
            Divider();Option("Увеличение","LoupeZoom",lensValues.Select(v=>v+"×").ToArray(),lensValues);
            Divider();Toggle("Пиксельная сетка","LoupeGrid");
        }
        Divider();Toggle("Определять окна под курсором","Detect","Удерживайте Alt для точной рамки.");
        y+=10;
        int ratio=RatioIndex;
        string summary=ratio==0||regionAdvanced?"":T("Пропорции")+" · "+frameChoices[ratio];
        y+=SettingLine("region-advanced","Дополнительно",summary,x,y,w,()=>regionAdvanced=!regionAdvanced,expanded:regionAdvanced);
        y+=2;
        if(!regionAdvanced)return y+23;
        Box(R(x,y,w,row),10,c.card,c.line);
        Option("Пропорции области","FrameRatio",frameChoices);
        y+=RowSpace();
        if((hasShadow=hasShadow??WindowShadowAvailable())==true){
            y+=SettingToggle("Shadow","Сохранять тень окна","Shadow",x,y,w,"Только при снимке целого окна.");
        }
        y=Category(x,y,w,"Панель захвата");
        y+=SettingToggle("AutoMoveToolbar","Сдвигать панель за границы выделения","AutoMoveToolbar",x,y,w,"Ручное перемещение имеет приоритет.");
        y+=ChoiceField("Кнопки подтверждения","FrameButtons",x,y,w,new[]{"При разметке","Подтверждение","Отмена","Обе кнопки"});
        y+=SettingToggle("Compact","Компактная панель","Compact",x,y,w,height:53);
        y+=SettingToggle("ToolbarLinked","Масштаб как в основном окне","ToolbarLinked",x,y,w,height:53);
        if(Value("ToolbarLinked")==0){NumberField("Масштаб панели","Toolbar",x,y,w,75,200,"%");y+=62;}
        y=MarkupControls(x,y,w);
        y=Category(x,y,w,"Подготовка захвата");
        y+=SettingToggle("KeepWarm","Ускорить повторное выделение","KeepWarm",x,y,w,"Модуль захвата остаётся в памяти ненадолго.");
        if(Value("KeepWarm")!=0){
            int[] values=new[]{0}.Concat(Enumerable.Range(2,19)).ToArray();
            y+=ChoiceField("Время ожидания","WarmSeconds",x,y,w,values.Select(v=>v==0?T("Авто (1–20 с)"):v+" "+T("с")).ToArray(),values);
        }
        return y+23;
    }
    private static readonly string[] corners={"Справа внизу","Слева внизу","Справа вверху","Слева вверху"};
    private int AfterOptions(int x,int top,int w){
        SettingsHead(x,top,w,"После захвата");
        int y=top+73;
        bool copy=Value("Copy")==1,save=Value("Save")==1;
        y+=SettingLine("dest","Сохранение",SaveLabel,x,y,w,ChooseSave,"save");
        if(copy){
            y+=SettingToggle("ClearClipboard","Автоочистка буфера","ClearClipboard",x,y,w,"Очищается только последний снимок ShareY.");
            if(Value("ClearClipboard")!=0){
                int[] times={15,30,60,120,300};
                y+=ChoiceField("Очистить через","ClipboardSeconds",x,y,w,times.Select(t=>t+" "+T("с")).ToArray(),times);
            }
        }
        y=Category(x,y,w,"Плавающая миниатюра");
        y+=SettingToggle("ShowPreview","Миниатюра после захвата","ShowPreview",x,y,w,save?"Файл можно перетащить из миниатюры.":"Снимок можно сохранить вручную.");
        if(Value("ShowPreview")!=0){
            int pw=Math.Min(298,w/2-12);
            int start=x+pw+18;
            var monitor=R(x,y+6,pw,158);
            Box(monitor,10,c.field,c.line);
            for(int i=0;i<4;i++){
                int n=i;
                bool on=Value("PreviewCorner")==n;
                int cw=on?(int)Math.Round((pw-28)*.44*Adjusted("PreviewWidth")/480d):(pw-28)/4;
                int ch=on?Math.Max(42,Math.Min(62,cw*9/16)):36;
                int left=(n&1)==0?monitor.Right-14-cw:monitor.X+14,up=(n&2)==0?monitor.Bottom-14-ch:monitor.Y+14;
                var card=R(left,up,cw,ch);
                Button("corner-"+n,card,T(corners[n]),()=>Apply(("PreviewCorner",n)),
                    on?Blend(c.field,c.accent,.19):c.button,on?c.accent:c.line);
                if(on){
                    int px=left+cw/2,py=up+ch/2;
                    Box(R(px-11,py-8,22,16),3,Color.Transparent,c.accent);
                    Line(px-7,py-3,px+6,py-3,c.accent);
                    Line(px-7,py+1,px,py+1,c.accent);
                    Box(R(px+2,py+1,12,9),2,c.accent);
                }
            }
            int available=x+w-start;
            Label(T("Угол экрана"),R(start,y+11,available,26),15,c.ink,true);
            Label(T(corners[Math.Max(0,Math.Min(3,Value("PreviewCorner")))]),R(start,y+43,available,25),14,c.sub);
            Command("sample",R(start,y+84,Math.Min(available,220),38),null,"Показать пример",()=>Program.Send(Op.Sample));
            Label("F6  ·  "+T("Фокус на миниатюре"),R(start,y+130,available,24),13,c.sub);
            y+=180;
            int[] widths={280,360,460};
            y=SettingTabs("preview-size",new[]{"Малая","Средняя","Большая"},Array.IndexOf(widths,Value("PreviewWidth")),x,y,w,i=>Apply(("PreviewWidth",widths[i])));
            NumberField("Ширина миниатюры","PreviewWidth",x,y,w,280,480," "+T("пкс"));y+=62;
            NumberField("Скрывать через","PreviewSeconds",x,y,w,2,30," "+T("с"));y+=62;
            y+=ChoiceField("Двойной щелчок","PreviewDoubleClick",x,y,w,new[]{"Разметить","Копировать","Сохранить как…","Скопировать текст","Закрепить"});
            y+=SettingToggle("PreviewCompact","Действия при наведении","PreviewCompact",x,y,w,"При наведении отсчёт приостанавливается.");
        }
        y=Category(x,y,w,"Звуки");
        y+=SettingToggle("CaptureSound","Звук затвора","CaptureSound",x,y,w,height:53);
        y+=SettingToggle("ActionSound","Звук завершения","ActionSound",x,y,w,height:53);
        return y+23;
    }
 }
}
