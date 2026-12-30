using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.IO;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private void Run(int action,string target=""){
        if(action==111||action==1004||action==1005)target=ActiveWindow?.key??"";
        if(action==110)target=selectedDisplay;
        Guard(()=>RunCommand(action,target));
    }
    private string ModeLabel=>T(Value("FinishOnRelease")==1?"Быстрый снимок":"С разметкой");
    private string SaveLabel=>T(Value("Save")==0?"Только буфер":Value("Copy")==0?"Только файл":"Файл и буфер");
    private string FormatLabel=>Value("Save")==0?T("Без файла"):Value("Format")==2?T("Авто")+" · PNG / JPEG":Value("Format")==1?"JPEG · "+Value("Quality")+"%":"PNG";
    private string DelayLabel=>Value("CaptureDelay")==0?T("Без задержки"):Value("CaptureDelay")+" "+T("с");
    // Use one device-pixel centre for the clock, label and chevron on both
    // capture pages. The clock stays put when the delay changes.
    private int DelayExtra=>Math.Max(0,(IconSize(16)-16)/2);
    private int DelayShift(bool recording)=>Math.Max(0,DelayExtra-(recording?2:4));
    private int DelayWidth(int size,bool recording){
        int inset=26+DelayExtra+DelayShift(recording);
        return Math.Max(recording?157:144,Measure(T("Без задержки"),size)+inset+(recording?21:19)+2);
    }
    // Wrap only the header controls. The capture grid below keeps its own
    // breakpoint and the timer does not move when a different delay is set.
    private int DelayHeader(int x,int y,int w,int available,string title){
        int size=wide?27:24;
        bool wrap=available<Measure(T(title),size,true)+2;
        int height=Math.Max(36,(int)Math.Ceiling(Face(size,true).Height/scale));
        Label(T(title),R(x,y-3,wrap?w:available,height),size,c.ink,true);
        return wrap?height+13:0;
    }
    private void DelayContent(Rectangle timer,string text,int size,bool recording){
        if(!Painting(timer))return;
        float axis=RowAxis(timer);
        int shift=DelayShift(recording),inset=26+DelayExtra+shift;
        IconAt("time",timer.Left+(recording?4:6)+shift,timer.Top,axis:axis);
        Label(text,R(timer.Left+inset,timer.Top,timer.Width-inset-(recording?21:19),timer.Height),
            size,c.ink,align:recording?0:1,optical:true);
        RowArrow(timer.Right-(recording?16:10),axis,popup?.Visible==true&&focusId==(recording?"RecordDelay":"delay"));
    }
    private string ProfileLabel{
        get{
            if(profileSlot>=0&&SlotMatches(profileSlot))return ProfileName(profileSlot);
            int index=CurrentBuiltin();
            return T(index<0?"Свой":builtins[index].title);
        }
    }
    private void ChooseMode()=>SelectValue("mode","FinishOnRelease",new[]{1,0},new[]{"Быстрый снимок","С разметкой"});
    private void ChooseSave(){
        var selected=SaveLabel;
        MenuRow Destination(string name,int save,int copy)=>new MenuRow(T(name),()=>SetSave(save,copy),selected==T(name));
        MenuRows("dest",new List<MenuRow>{
            Destination("Файл и буфер",1,1),Destination("Только файл",1,0),Destination("Только буфер",0,1),
            new MenuRow(T("Папка снимков"),()=>Navigate("files")){divider=true}
        });
    }
    private int formatScroll;
    private void ChooseFormat(){
        if(inlineFormat){FinishFormat(false);return;}
        captureMore=false;BeginFormat(true);Invalidate();
        BeginInvoke(new Action(()=>{
            if(ready&&inlineFormat){Refresh();ScrollTo(formatScroll);}
        }));
    }
    private void ChooseWindow(){
        SendTargets();
        MenuRows("windows",WindowChoices());
    }
    private List<MenuRow> WindowChoices(){
        var entries=new List<MenuRow>{new MenuRow(T("Активное окно"),()=>selectedWindow="",selectedWindow=="",icon:"capture-window")};
        // Keep the offered target even if focus changes while the menu is open.
        Window target=ActiveWindow;
        Action CapturePart(int id)=>target==null?null:(Action)(()=>Guard(()=>RunCommand(id,target.key)));
        entries.Add(new MenuRow(T("Область окна")+" 1:1",CapturePart(1004),detail:T("Выделить фрагмент в исходном размере"),icon:"region"){divider=true});
        entries.Add(new MenuRow(T("Область окна в HiDPI"),CapturePart(1005),detail:T("Больше деталей, если окно поддерживает"),icon:"tool-magnify"));
        foreach(var w in choicesNow){
            string text=w.title.Length>75?w.title.Substring(0,74)+"…":w.title;
            entries.Add(new MenuRow(text,()=>selectedWindow=w.key,selectedWindow==w.key,
                icon:"window",keys:w.width>0?w.width+" × "+w.height:null){divider=entries.Count==3});
        }
        return entries;
    }
    private void ChooseDisplay(){
        SendTargets();
        var entries=new List<MenuRow>{new MenuRow(T("Под курсором"),()=>selectedDisplay="pointer",selectedDisplay=="pointer",icon:"tool-cursor")};
        foreach(var s in screensNow)entries.Add(new MenuRow(MonitorName(s),()=>selectedDisplay=s.DeviceName,
            selectedDisplay==s.DeviceName,icon:"capture-monitor",keys:Resolution(s)){divider=entries.Count==1});
        MenuRows("displays",entries);
    }
    private string MonitorName(Screen m)=>T("Монитор")+" "+(Array.IndexOf(screensNow,m)+1);
    private static string Resolution(Screen m)=>m.Bounds.Width+" × "+m.Bounds.Height;
    private void ProfileMenu(){
        var rows=new List<MenuRow>();
        int current=CurrentBuiltin();
        for(int i=0;i<builtins.Length;i++){
            int index=i;var preset=builtins[i];
            rows.Add(new MenuRow(T(preset.title),()=>ActivatePreset(index),current==i,T(preset.detail),preset.icon));
        }
        for(int i=0;i<3;i++){
            int slot=i;
            if(Saved(i))rows.Add(new MenuRow(ProfileName(i),()=>ApplySlot(slot),profileSlot==i&&SlotMatches(i),
                ProfileSummary(i),"star","Ctrl+"+(i+1)){divider=rows.Count==builtins.Length});
        }
        rows.Add(new MenuRow(T("Сохранить текущие параметры")+"…",()=>EditSlot(),icon:"save"){divider=true});
        rows.Add(new MenuRow(T("Управление профилями")+"…",()=>Navigate("profiles"),icon:"settings"));
        MenuRows("profile",rows);
    }
    private void Heading(int x,int y,int w,string label){
        Label(T(label),R(x,y-3,w,36),wide?27:24,c.ink,true);
    }
    // The capture and recording strips put the value below its caption.
    private void CaptureValuePair(Rectangle bounds,string caption,string value,int captionSize,int valueSize){
        if(!Painting(bounds)||bounds.Width<=0)return;
#if PREVIEW_TEST
        ReviewText(caption,bounds.Width,captionSize,false);
        ReviewText(value,bounds.Width,valueSize,true);
#endif
        PrintPair(desktopText,canvas,D(bounds),caption,value,Face(captionSize),Face(valueSize,true),c.sub,c.ink,scale,LineGap);
    }
    private int CapturePage(int x,int top,int w){
        bool stacked=w<588,medium=!wide&&!stacked;
        int header=top+(wide?25:stacked?12:17),pw=wide?226:stacked?183:192;
        int delaySize=stacked?13:14,profileSize=wide?13:12;
        int dw=Math.Min(w,DelayWidth(delaySize,false));
        int offset=wide?Math.Max(36,32+DelayExtra):10;
        string profileName=ProfileLabel;
        // Move the separator first, widening the profile only if needed.
        int valueWidth=Measure(profileName,profileSize,true)+26;
        int captionWidth=Math.Max(Measure(T("Профиль"),profileSize)+3,Math.Min(wide?65:62,pw-offset-valueWidth));
        pw=Math.Max(pw,Math.Min(offset+captionWidth+valueWidth,w-dw-10));
        int move=DelayHeader(x,header,w,w-pw-dw-16,"Захват");
        header+=move;
        bool split=dw+pw+10>w;
        var timer=R(move>0?x:x+w-pw-dw-10,header,dw,35);
        Button("delay",timer,DelayLabel,()=>SelectValue("delay","CaptureDelay",Enumerable.Range(0,11).ToArray(),
          Enumerable.Range(0,11).Select(i=>i==0?"Без задержки":i+" "+T("с")).ToArray()));
        DelayContent(timer,DelayLabel,delaySize,false);
        if(split){header+=49;move+=49;pw=w;}
        var profile=R(x+w-pw,header,pw,35);
        Button("profile",profile,T("Профиль")+" · "+profileName,ProfileMenu,
            c.LightPaper?c.button:Blend(c.paper,c.accent,.08),c.LightPaper?c.line:Blend(c.line,c.accent,.08));
        if(wide){
            int current=CurrentBuiltin();
            IconAt(current>=0?builtins[current].icon:profileSlot>=0?"star":"settings",profile.X+12,header,axis:RowAxis(profile));
        }
        int section=profile.X+offset+captionWidth;
        Label(T("Профиль"),R(profile.X+offset,header,section-profile.X-offset-1,35),profileSize,c.ink,rowSize:profileSize);
        Line(section,header+10,section,header+24,c.LightPaper?c.line:Blend(c.card,c.accent,.24));
        Label(profileName,R(section+7,header,profile.Right-section-25,35),profileSize,c.light?c.ink:Blend(c.accent,c.ink,.34),true,rowSize:profileSize);
        if(Painting(profile))RowArrow(profile.Right-15,RowAxis(profile),popup?.Visible==true&&focusId=="profile");
        int y=top+move+(wide?79:stacked?59:66),rh=wide?184:164;
        int targetHeight=PairHeight(stacked?74:rh/2,wide?15:14,12);
        int targets=stacked?targetHeight:0;
        if(!stacked)rh=targetHeight*2;
        int hh=PairHeight(stacked?54:wide?77:70,stacked?13:14,stacked?12:13);
        int footer=stacked?hh*2+1:hh;
        y=RecipientBanner(x,y,w);
        int hero=stacked?w:(int)Math.Round(w*.54);
        int row=y+rh+targets;
        var panel=R(x,y,w,rh+targets+footer);
        Box(panel,12,c.card,c.line);
        var state=canvas.Save();
        using(var path=ContentPath(panel,12))canvas.SetClip(path,CombineMode.Intersect);
        var area=R(x,y,hero,rh);
        bool marked=Value("FinishOnRelease")==0;
        string instruction=T(marked?"Выделите область, чтобы открыть разметку.":Value("SpaceText")==1?
            "Выделите область. Для распознавания текста нажмите пробел.":"Выделите нужную часть экрана. Для разметки нажмите пробел.");
        Register("area",area,T("Выделить область")+" · "+instruction,()=>Run(109));
        bool hot=hoverId=="area"||keyFocus&&focusId=="area"||look?.preview==true;
        PaintStage("title");
        if(hot)Fill(area,c.AreaHighlight(TintArea));
        int inset=wide?24:17,left=x+inset,aw=hero-2*inset;
        int fs=medium?13:14,help=ExplanationHeight(instruction,aw,fs);
        int startY=y+(rh-28-7-help-18-41)/2;
        IconAt("region",left,startY+5,18);
        int ratio=RatioIndex;
        int ratioSpace=0;
        if(ratio!=0){
            string value=frameChoices[ratio];
            int chipWidth=Math.Max(66,Measure(value,13)+35);
            var chip=R(left+aw-chipWidth,startY,chipWidth,28);
            Button("clear-ratio",chip,value+" · "+T("Свободное выделение"),()=>Apply(("FrameRatio",0)),c.active);
            Label(value,R(chip.X+4,chip.Y,chip.Width-25,chip.Height),13,c.accentText,false,1);
            int cross=chip.Right-14,mid=chip.Y+14;
            Line(cross-3,mid-3,cross+3,mid+3,c.accent);
            Line(cross-3,mid+3,cross+3,mid-3,c.accent);
            ratioSpace=chip.Width+6;
        }
        string areaName=T("Снимок области");
        int titleWidth=aw-28-ratioSpace,titleSize=medium?17:18;
        while(titleSize>13&&Measure(areaName,titleSize,true)>titleWidth)titleSize--;
        Label(areaName,R(left+28,startY,titleWidth,28),titleSize,c.ink,true);
        ExplanationText(instruction,left,startY+35,aw,fs);
        var start=R(left,startY+53+help+(pressed=="area"?1:0),aw,41);
        Box(start,9,hot?c.HoverFill(c.accent,c.onAccent,.08):c.accent);
        Label(T("Выделить область"),Inside(start,4),fs,c.onAccent,true,1,"action");
        PaintStage("art");
        var window=ActiveWindow;var display=ActiveScreen;
        string caption=window?.title??T("Нет доступных окон");
        string monitor=display==null?"":(selectedDisplay=="pointer"&&screensNow.Length>1?T("Под курсором")+" · ":"")+Resolution(display);
        var wr=stacked?R(x,y+rh,w/2,targets):R(x+hero,y,w-hero,rh/2);
        var mr=stacked?R(wr.Right,y+rh,w-w/2,targets):R(x+hero,wr.Bottom,w-hero,rh-rh/2);
        Target(wr,true,selectedWindow==""?T("Активное окно"):T("Выбранное окно"),caption,window!=null);
        Target(mr,false,display==null?T("Монитор"):screensNow.Length==1?T("Весь монитор"):MonitorName(display),monitor,display!=null);
        Line(wr.Left,wr.Top,wr.Right,wr.Top,c.line);Line(mr.Left,mr.Top,mr.Right,mr.Top,c.line);
        Line(wr.Left,wr.Top,wr.Left,wr.Bottom,c.line);Line(mr.Left,mr.Top,mr.Left,mr.Bottom,c.line);
        Line(x,row,x+w,row,Blend(c.card,c.ink,.14));
        int cursorCell=Math.Max(wide?128:108,Measure(T("Курсор"),wide?14:13)+(wide?79:64));
        int col=stacked?w/2:(w-Math.Min(w/4,cursorCell))/3;
        for(int i=0;i<4;i++){
            int a=x+col*(stacked?i%2:i),b=row+(stacked?hh*(i/2):0);
            var r=R(a,b,i==3?x+w-a:col,hh);
            if(!stacked&&i!=0)Line(a,b+(hh-29)/2,a,b+(hh+29)/2,Blend(c.card,c.ink,.11));
            int dx=wide?(i==0?26:22):stacked?16:14;
            if(i==3){
                string title=T(stacked?"Курсор в кадре":"Курсор");
                Button("cursor",Inside(r,3),title,()=>Apply(("Cursor",1-Value("Cursor"))));
                Label(title,R(a+(wide?18:12),b,r.Width-(wide?75:61),hh),wide?14:13,c.ink);
                Switch(r.Right-(wide?53:48),b+hh/2,Value("Cursor")==1);continue;
            }
            string id=i==0?"mode":i==1?"dest":"format",title2=T(i==0?"Режим области":i==1?"Сохранение":"Формат файла");
            string value=i==0?ModeLabel:i==1?SaveLabel:FormatLabel;
            Action handler=i==0?ChooseMode:i==1?ChooseSave:ChooseFormat;
            Button(id,Inside(r,3),title2+" · "+value,handler,null,null,i!=2||Value("Save")==1);
            int mid=b+hh/2;
            CaptureValuePair(R(a+dx,b,col-dx-24,hh),title2,value,stacked?12:13,stacked||i==2&&medium?13:14);
            Arrow(r.Right-(wide?28:18),mid,inlineFormat&&i==2);
        }
        canvas.Restore(state);PaintStage("options");
        int quick=panel.Bottom+(wide?16:12),qh=wide?42:stacked?35:33,gap=wide?9:6;
        if(inlineFormat){
            int end=FormatPage(x,quick,w,true);
            int overflow=end-top-sheet.Height;
            // Either keep the full heading, or start at the capture card.
            // Never leave a few pixels of the heading behind the top edge.
            int cardTop=panel.Top-top-12,optionsTop=panel.Bottom-footer-top-12;
            formatScroll=overflow<=0?0:Math.Min(optionsTop,Math.Max(cardTop,overflow));
            return Math.Max(end,top+sheet.Height+formatScroll);
        }
        int remaining=w-(wide?88:70)-4*gap,position=x;
        var fractions=new[]{.244,.264,.233,.259};
        for(int i=0;i<5;i++){
            int count=i<3?3:2,idx=i<3?i:i-3;
            int size=stacked?(w-gap*(count-1))/count:i==4?x+w-position:(int)Math.Round(fractions[i]*remaining);
            var r=stacked?R(x+(size+gap)*idx,quick+(i>=3?qh+gap:0),size,qh):R(position,quick,size,qh);
            if(i<4){
                var command=features.All[features.Quick[i]];
                Command(command.Id,r,command.Icon,command.Caption,command.Invoke,command.Enabled,rowSize:wide?14:13);
                if(command.Id=="repeat"&&!command.Enabled)spots[spots.Count-1].name+=" · "+T("Нет предыдущей области");
            }else Command("extra",r,null,"Ещё",Extra,dropdown:true,rowSize:wide?14:13);
            position+=size+gap;
        }
        PaintStage("quick");
        int bottom=quick+qh+(stacked?qh+gap:0);
        if(captureMore)bottom=ExtraActions(x,bottom+14,w);
        return Recent(x,bottom+(wide?35:21),w);
    }
    private void Target(Rectangle r,bool window,string title,string detail,bool enabled){
        Fill(r,c.TargetSurface);
        int cy=r.Y+r.Height/2,dx=wide?22:16;
        string id=window?"window":"monitor",drop=window?"windows":"displays";
        Button(id,R(r.X,r.Y,r.Width-50,r.Height),title+" · "+detail,()=>Run(window?111:110),c.TargetSurface,null,enabled);
        IconAt(window?"capture-window":"capture-monitor",r.X+dx,cy-8);
        int tx=r.X+dx+ (wide?30:26);
        int space=r.Right-tx-49;
        if(!window&&Measure(detail,12)>space&&detail.Contains(" · "))detail=detail.Substring(detail.LastIndexOf(" · ",StringComparison.Ordinal)+3);
        var text=R(tx,r.Y,space,r.Height);
        if(string.IsNullOrEmpty(detail))Label(title,text,wide?15:14,enabled?c.ink:c.muted,true);
        else TextPair(text,title,detail,wide?15:14,12,titleInk:enabled?c.ink:c.muted);
        var a=R(r.Right-(wide?44:36),cy-(wide?15:14),wide?30:28,wide?30:28);
        Button(drop,a,T(window?"Выбрать другое окно":"Выбрать один монитор"),window?ChooseWindow:ChooseDisplay,
            c.LightPaper?c.field:Blend(c.button,c.ink,.04));
        Arrow(a.X+a.Width/2,cy);
    }
    private int Recent(int x,int y,int w){
        Line(x,y,x+w,y,Blend(c.paper,c.ink,.08));y+=wide?17:11;
        if(memoryImage!=null){
            long id=ClipId;
            var current=memoryImage;
            var label=R(x,y,w-52,32);
            Button("clip-open",label,T("Снимок в буфере"),()=>OpenClip(id));
            IconAt("tool-image",x+1,y+8);
            int text=Math.Min(w-175,Measure(T("Снимок в буфере"),16,true)+5);
            Label(T("Снимок в буфере"),R(x+26,y,text,32),16,c.ink,true);
            Label(current.Width+" × "+current.Height,R(x+text+38,y,w-text-95,32),13,c.sub);
            Command("clip-more",R(x+w-40,y,40,33),null,"•••",()=>MenuAt("clip-more",
                ("Открыть",()=>OpenClip(id)),("Сохранить",()=>Guard(()=>SaveClip(id))),
                ("Считать QR-код",()=>Codes(current)),("Линейка на снимке",()=>Edit(current,false,ImageTool.Measure)),
                ("Найти личные данные",()=>Edit(current,false,ImageTool.Redact))));
            int a=(w-20)/3;
            Command("clip-ocr",R(x,y+46,a,38),thin?null:"copy-text","Скопировать текст",()=>Guard(()=>ReadMemory(id)),!readingMemory,rowSize:thin?13:14);
            Command("clip-edit",R(x+a+10,y+46,a,38),thin?null:"tool-freehand","Разметить",()=>Guard(()=>EditMemory(id)),!editingMemory,rowSize:thin?13:14);
            Command("clip",R(x+2*a+20,y+46,w-2*a-20,38),thin?null:"save","Сохранить как…",()=>Guard(()=>ExportMemory(id,this)),!savingClip,rowSize:thin?13:14);
            return y+118;
        }
        var file=latest;
        bool hasMenu=recentOutputs.Length>(file==null?0:1);
        if(hasMenu){
            var r=R(x+w-114,y,114,30);
            Button("recent",r,T("Недавние"),()=>MenuAt("recent",recentOutputs.Select(f=>(Path.GetFileName(f.Path),(Action)(()=>{
                if(!historyEnabled||catalog.Find(f.Id)!=f)return;
                if(f.Type!=null)View(f);else{latest=f;Invalidate();}
            }),f==latest))));
            Label(T("Недавние"),R(r.X,r.Y,90,30),14,c.ink,false,2);Arrow(r.Right-10,y+15);
        }
        if(file==null){
            IconAt("recent",x+1,y+15);
            string empty=historyEnabled?(thin||hasMenu?"Здесь появится первый снимок.":"Здесь появится первый снимок. Его можно будет открыть, разметить или скопировать."):"История выключена. Сохранённые файлы остаются в папке.";
            Label(T(empty),R(x+27,y,w-(hasMenu?150:27),48),13,c.sub);
            return y+100;
        }
        Label(T("Последний снимок"),R(x,y,w-125,30),16,c.ink,true);
        y+=wide?45:40;
        var thumbRect=R(x,y,wide?101:90,wide?57:50);
        bool wrap=w<570;
        int tools=wide?300:278;
        var item=R(x,y,wrap?w:w-tools-10,PairHeight(thumbRect.Height));
        Button("recent-open",item,Path.GetFileName(file.Path),()=>View(file));
        spots[spots.Count-1].export=file;
        thumbRect.Offset(0,(item.Height-thumbRect.Height)/2);
        Picture(file,thumbRect);
        int tx=thumbRect.Right+17;
        string info=file.DisplayWidth+" × "+file.DisplayHeight+"  ·  "+Math.Max(1,(file.Length+1023)/1024)+" "+T("КБ")+"  ·  "+file.Modified.ToLocalTime().ToString("HH:mm");
        TextPair(R(tx,y,item.Right-tx,item.Height),Path.GetFileName(file.Path),info);
        int ty=wrap?item.Bottom+12:y+(item.Height-36)/2,bw=(tools-50)/2;
        int start=wrap?x:x+w-tools;
        Command("copy",R(start,ty,bw,36),"copy","Копировать",()=>Guard(()=>CopyFile(file)),rowSize:wide?14:13);
        Command("edit",R(start+bw+7,ty,bw,36),"tool-freehand","Разметить",()=>Edit(file),file.Type==null,rowSize:wide?14:13);
        Command("more",R(start+tools-36,ty,36,36),null,"•••",()=>FileMenu("more",file));
        return ty+90;
    }
 }
}
