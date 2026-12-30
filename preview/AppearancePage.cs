using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private static readonly int[] accents={0xb69aff,0x73b1ff,0x53d1cb,0x80d89d,0xffc767,0xff9382,0xf590c8};
    private void Dot(int x,int y,int n,Color ink){
        if(!Painting(R(x,y,n,n)))return;
        using(var brush=new SolidBrush(ink))canvas.FillEllipse(brush,D(R(x,y,n,n)));
    }
    private void Tick(int x,int y,Color color){
        Line(x,y,x+4,y+4,color,1.6f);Line(x+4,y+4,x+12,y-5,color,1.6f);
    }
    // An existing palette from an older document takes the last slot.
    // The grid never changes height when the user changes the selection.
    private static readonly int[] themeChoices={14,16,9,11,7,10};
    private int ThemeChooser(int x,int y,int w){
        int selected=Value("Theme",14),gap=Math.Max(6,RowSpace()),edge=Inset(),bh=FieldHeight;
        int left=x+edge,right=x+w-edge,inside=w-edge*2;
        int count=themeChoices.Length;
        bool extra=!themeChoices.Contains(selected);
        int min=Math.Max(96,themeChoices.Max(i=>Measure(themes[i][0],13,true,"action"))+20);
        int cols=inside>=6*min+5*gap?6:inside>=3*min+2*gap?3:2;
        int height=Math.Max(RowHeight(64),Unit(Face(13,true,"action").Height)+42);
        string[] titles={"Тёмная","Светлая","Как в системе"};
        int[] modes={2,1,0};
        var widths=titles.Select(t=>Math.Max(74,Measure(T(t),14,true,"action")+22)).ToArray();
        int total=widths.Sum()+2*SegmentInset+2*SegmentGap;
        bool stack=total+Measure(T("Цветовая тема"),15,true)+16>inside;
        if(stack){
            int room=inside-2*SegmentInset-2*SegmentGap;
            int sum=widths.Sum();
            widths[0]=widths[0]*room/sum;widths[1]=widths[1]*room/sum;
            widths[2]=room-widths[0]-widths[1];total=inside;
        }
        int head=y+Math.Max(12,edge-4);
        int row=head+(stack?32:0);
        int grid=row+bh+gap+4;
        int savedTop=grid+(count+cols-1)/cols*(height+gap);
        int savedGrid=savedTop+gap+38;
        int end=savedGrid+(look.saved.Length+cols)/cols*(height+gap)-gap+edge;
        int cellW=(inside+gap)/cols-gap;
        // Use the same width for every tile, including the creation tile.
        // A fractional gap is preferable to a differently sized last tile.
        int Column(int index)=>left+(index%cols)*(inside-cellW)/(cols-1);
        Box(R(x,y,w,end-y),10,c.card,c.line);
        Label(T("Цветовая тема"),R(left,head,stack?inside:inside-total-8,stack?24:bh),15,c.ink,true);
        int start=right-total;
        var track=R(start,row,total,bh);
        SegmentGroup(track,c.SegmentTrack);start+=SegmentInset;
        for(int j=0;j<3;j++){
            int mode=modes[j];bool active=Value("Mode")==mode;
            var cell=R(start,row+SegmentInset,widths[j],bh-2*SegmentInset);
            Button("day-"+mode,cell,T(titles[j]),()=>ChangeLook("Mode",mode),active?c.SegmentChoice:(Color?)null,active?c.line:(Color?)null,track:track);
            Label(T(titles[j]),cell,14,active?c.ink:c.sub,active,1,"action",rowSize:14);
            start+=cell.Width+SegmentGap;
        }
        for(int i=0;i<count;i++){
            int id=extra&&i==count-1?selected:themeChoices[i];
            var family=themes[id];bool pick=selected==id&&look.activeFile==null&&
                Value("Background",ThemeDocument.Automatic)==ThemeDocument.Automatic&&
                Value("Foreground",ThemeDocument.Automatic)==ThemeDocument.Automatic;
            int top=grid+i/cols*(height+gap);
            int a=Column(i);
            var cell=R(a,top,cellW,height);
            int k=c.light?4:1;
            var background=ColorTranslator.FromHtml(family[k]);
            var ink=ColorTranslator.FromHtml(family[k+1]);
            var accent=ColorTranslator.FromHtml(family[k+2]);
            Button("theme-"+id,cell,family[0],()=>ChangeLook("Theme",id),background,pick?c.accent:c.line);
            if(!Painting(cell))continue;
            if(pick)OutlineInside(D(cell),ui.ButtonRadius(D(cell).Width,D(cell).Height,ui.ControlRadius(scale)),1,c.accent);
            int middle=(cell.Left+cell.Right)/2,cy=top+height/2-11;
            Dot(middle-10,cy-10,20,accent);
            if(pick)Tick(middle-6,cy,Contrast(accent,Color.White)>Contrast(accent,Color.Black)?Color.White:RGB(0x101122));
            Label(family[0],R(a+4,cy+10,cell.Width-8,cell.Bottom-cy-14),13,ink,pick,1,"action",rowSize:13);
        }
        Line(left,savedTop+gap/2,right,savedTop+gap/2,c.line);
        Label(T("Мои темы"),R(left,savedTop+gap,inside,30),15,c.ink,true);
        for(int i=0;i<=look.saved.Length;i++){
            int top=savedGrid+i/cols*(height+gap);
            int a=Column(i),b=a+cellW;
            var cell=R(a,top,cellW,height);
            int mx=(a+b)/2,cy=top+height/2-11;
            if(i==look.saved.Length){
                Button("new-theme",cell,T("Создать тему"),SaveTheme,c.button,c.line);
                Line(mx-6,cy,mx+6,cy,c.accent,1.5f);Line(mx,cy-6,mx,cy+6,c.accent,1.5f);
                string label=Measure(T("Создать тему"),13,false,"action")>cell.Width-10?T("Создать"):T("Создать тему");
                Label(label,R(a+4,cy+10,cell.Width-8,cell.Bottom-cy-14),13,c.ink,false,1,"action",rowSize:i%cols==0?0:13);
                break;
            }
            var item=look.saved[i];string id="saved-theme-"+i;
            int theme=item.Value("Theme",c.light,14);
            var family=themes[theme>=0&&theme<themes.Length?theme:14];
            Color Tone(string key,int channel){
                int value=item.Value(key,c.light,ThemeDocument.Automatic);
                return value>=0&&value<ThemeDocument.Automatic?ColorTranslator.FromWin32(value):
                    ColorTranslator.FromHtml(family[channel+(c.light?3:0)]);
            }
            Color bg=Tone("Background",1),ink=ReadableInk(bg,Tone("Foreground",2)),accent=Tone("Accent",3);
            bool selectedFile=look.activeFile==item.path;
            Button(id,cell,item.title,()=>ImportTheme(item.path,true),bg,selectedFile?c.accent:c.line);
            Dot(mx-10,cy-10,20,accent);
            if(selectedFile)Tick(mx-6,cy,Contrast(accent,Color.White)>Contrast(accent,Color.Black)?Color.White:RGB(0x101122));
            var text=R(a+5,cy+10,cell.Width-10,cell.Bottom-cy-14);
            if(Painting(text))desktopText.Print(canvas,item.title,Face(13,selectedFile,"action"),D(text),ink,1,true,Face(13,false,"action"),language==5,MainRowCase);
            var options=R(b-28,top+2,26,26);
            string menu=id+"-options";
            Register(menu,options,T("Ещё")+" · "+item.title,()=>SavedPaletteMenu(menu,item));
            for(int k=-1;k<=1;k++)Dot(options.X+12+k*5,options.Y+12,3,hoverId==menu?accent:ink);
        }
        return end+RowSpace();
    }
    private int AccentChooser(int x,int y,int w){
        int edge=Inset(),left=x+edge,right=x+w-edge,inner=w-2*edge;
        int paletteW=Math.Max(142,Measure(T("Своя палитра")+"…",14,false,"action")+44);
        int autoW=Measure(T("По теме"),14,false,"action")+42;
        int step=wide?38:32,items=paletteW+step*7+16+autoW;
        bool stacked=items+Measure(T("Цвет акцента"),15,true)+14>inner;
        bool lower=inner<paletteW+autoW+7*28+16;
        int h=FieldHeight,baseHeight=Math.Max(RowHeight(58),h+16);
        int full=stacked?baseHeight+32+(lower?h+8:0):baseHeight;
        int middle=y+(stacked?32:0)+baseHeight/2;
        Box(R(x,y,w,full),10,c.card,c.line);
        Label(T("Цвет акцента"),R(left,y+(stacked?9:0),stacked?inner:inner-items-8,stacked?28:full),15,c.ink,true);
        int start=stacked?left:right-items;
        int value=Value("Accent",ThemeDocument.Automatic);
        bool auto=value==ThemeDocument.Automatic;
        var r=R(start,middle-h/2,autoW,h);
        Button("auto-accent",r,T("По теме"),()=>ChangeLook("Accent",ThemeDocument.Automatic),auto?c.active:c.button,auto?c.accent:c.line);
        Dot(start+9,middle-7,15,ColorTranslator.FromHtml(themes[Value("Theme")][c.light?6:3]));
        Label(T("По теме"),R(start+31,r.Y,r.Width-36,r.Height),14,c.ink,false,0,"action",rowSize:lower?0:14);
        int strip=r.Right+8;
        if(stacked)step=(right-strip-(lower?0:paletteW+8))/7;
        for(int j=0;j<accents.Length;j++){
            var col=RGB(accents[j]);int win=ColorTranslator.ToWin32(col),center=strip+j*step+step/2;
            string id="color-"+j;
            Register(id,R(center-step/2,middle-16,step,32),HexColor(col),()=>ChangeLook("Accent",win));
            if(hoverId==id){Dot(center-14,middle-14,28,col);Dot(center-13,middle-13,26,c.card);}
            Dot(center-11,middle-11,22,col);
            if(value==win)Tick(center-6,middle,c.onAccent);
        }
        Command("custom-colors",R(lower?left:right-paletteW,middle-h/2+(lower?h+8:0),lower?inner:paletteW,h),
            "appearance",T("Своя палитра")+"…",ColorDialog,rowSize:!lower?14:0);
        return y+full+RowSpace();
    }

    private int LookSettings(int x,int top,int w){
        int y=top+21,edge=Inset(),gap=RowSpace();
        int pw=Math.Max(146,Math.Min(w/2,Measure(T("Предпросмотр"),14,false,"action")+48));
        Heading(x,y,w-pw-8,"Внешний вид");
        Command("demo",R(x+w-pw,y,pw,FieldHeight),"capture-monitor","Предпросмотр",ToggleDemo);
        y=ThemeChooser(x,top+73,w);
        y=AccentChooser(x,y,w);
        string displayedFont=look.fontName??typeface.Name;
        int choiceWidth=ChoiceWidth(w,displayedFont);
        void Row(string id,string label,string detail,string value,Action action,bool? on=null){
            int bw=on.HasValue?46:choiceWidth;
            int room=w-2*edge-bw-14;
            bool stack=!on.HasValue&&(Measure(T(label),15,true)>room||detail!=null&&Measure(detail,13)>room);
            int caption=detail==null?RowHeight(53):PairHeight(RowHeight(64));
            int h=caption+(stack?InputHeight+12:0);
            var r=R(x,y,w,h);
            Button(id,r,T(label)+(value==null?" · "+T(on==true?"Включено":"Выключено"):" · "+value),action,c.card,c.line);
            var text=R(x+edge,y,stack?w-2*edge:room,caption);
            if(detail==null)Label(T(label),text,15,c.ink,true);
            else TextPair(text,T(label),detail);
            if(on.HasValue)Switch(x+w-edge-34,y+h/2,on.Value);
            else ChoiceField(id,x+w-edge,stack?y+caption+InputHeight/2:y+h/2,bw,value);
            y+=h+gap;
        }
        Row("linked","Общие цвета",T("Менять цвета сразу в светлом и тёмном режимах."),null,LinkPalettes,look.linked);
        Row("area-tone","Подсветка области",T("Акцент при наведении на «Снимок области»"),null,()=>{look.tone=!look.tone;ShowLook();},look.tone);
        y+=SettingLine("edit-sidebar","Боковая панель",T(layout.Dense?"Компактная":"Обычная"),x,y,w,SidebarSetup);
        y+=SettingLine("interface-size","Размеры и линии","Ctrl + Alt + U",x,y,w,OpenInterfacePanel);
        Row("font","Шрифт",T("Текст меню и заголовков"),displayedFont,FontMenu);
        var sample=R(x,y,w,PairHeight(RowHeight(64),16,13));
        Box(sample,10,c.field,c.line);
        TextPair(R(x+edge,sample.Y,w-2*edge,sample.Height),T("Галерея"),
            T("Снимок экрана")+" 2026-12-29 09-35-47.png  ·  1920 × 1080  ·  100%",16,13);
        y=sample.Bottom+gap;
        string caption=pack>=0&&pack<packFiles.Length?packFiles[pack]??T("Свой набор"):"Classic";
        string missing=pack==8?T("Символы Windows, замены из Mono"):look.missing?.Length>0&&pack==2?T("Замены из Classic")+" · "+look.missing.Length:T("Набор значков");
        Row("packs","Значки",missing,caption,PackMenu);
        int j=0;
        foreach(string icon in new[]{"capture","region","capture-window","capture-monitor","record","recent","eyedropper","settings","tool-freehand","save","copy","open-folder"})
            IconAt(icon,x+edge+j++*Math.Min(31,(w-2*edge-16)/11),y+4);
        y+=32+gap;
        Row("title","Заголовок окна",null,T(windowTitles[look.title]),TitleMenu);
        y=ZoomOptions(x+edge,y,w-2*edge)+gap;
        Row("themes-files","Перенос оформления",T("Импорт и экспорт оформления"),"INI",TransferThemeMenu);
        Command("colors-reset",R(x,y,Math.Min(w,Math.Max(208,Measure(T("Вернуть цвета темы"),14)+48)),FieldHeight),"refresh","Вернуть цвета темы",()=>{
            look.activeFile=null;look.work.ResetColors();if(look.linked)look.work.Pair(true);ShowLook();
        });
        y+=FieldHeight+RowSpace();
        Command("look-metrics",R(x,y,Math.Min(w,Math.Max(208,Measure(T("Размеры и линии"),14)+48)),FieldHeight),
            null,"Размеры и линии",OpenInterfacePanel);
        return y+FieldHeight+edge;
    }

    private int AppearancePage(int x,int top,int w){
        if(look==null){
            Heading(x,top+23,w,"Внешний вид");
            if(!lookPending)Command("reload-look",R(x,top+85,196,36),"refresh","Повторить",BeginLook);
            return top+180;
        }
        bool live=look.preview;
        int y=sheet.Bottom-LookFooter;
        int start=spots.Count;
        var state=canvas.Save();
        content.Height=y-content.Top;
        canvas.SetClip(D(content),CombineMode.Intersect);
        int bottom=live?CapturePage(x,top,w):LookSettings(x,top,w);
        canvas.Restore(state);
        if(live)spots.RemoveRange(start,spots.Count-start);
        if(lookPending)for(int i=start;i<spots.Count;i++)spots[i].enabled=false;
        body=false;
        Line(sheet.X+1,y,sheet.Right-1,y,c.line);
        int h=FieldHeight,gap=RowSpace(),line=y+(LookFooter-h)/2;
        int actionWidth=PageActionWidth(w,live?194:134);
        var save=R(x+w-actionWidth,line,actionWidth,h);
        var cancel=R(save.X-gap-actionWidth,line,actionWidth,h);
        bool busy=lookPending||lookSaving;
        if(live){
            Command("demo-back",R(x,line,Math.Min(174,cancel.X-x-76-2*gap),h),"back","К настройкам",ToggleDemo,!busy,rowSize:14);
            Command("demo-before",R(cancel.X-gap-76,line,76,h),null,"До",()=>SetBefore(!look.before),!busy,look.before,rowSize:14);
        }else{
            string text=T("Сбросить оформление");
            int available=cancel.X-x-gap;
            var label=Measure(text,14,false,"action")+38<=available?text:T("Сбросить");
            var reset=R(x-6,line,Math.Min(available+6,Measure(label,14,false,"action")+44),h);
            Button("reset-look",reset,text,DefaultLook,enabled:!busy);
            IconAt("refresh",x+2,line+(h-16)/2);Label(label,R(x+26,line,reset.Width-37,h),14,c.sub,role:"action",rowSize:14);
        }
        Command("cancel-look",cancel,null,"Отмена",()=>Navigate("settings"),!lookSaving,rowSize:14);
        Command("save-look",save,null,"Готово",()=>LookAction(SaveLook),!busy&&!look.before,true,rowSize:14);
        body=true;
        return bottom+LookFooter;
    }
 }
}
