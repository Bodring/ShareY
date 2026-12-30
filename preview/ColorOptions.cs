using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private string[] picked=Array.Empty<string>();
    private bool keepPicked;
    private string selectedHdr;
    private sealed class DisplayRule {
        internal string id,label,source;internal int state,rule;internal bool clone;
        internal string Identity=>id+"|"+source+(clone?"|"+label:"");
    }
    private DisplayRule[] hdrScreens;
    private static readonly string[] hdrRules={"Авто","Всегда","Отключено","Как в общих настройках"};
    private static string PickedFile=>Path.Combine(Program.Profile,"picked-v1.txt");
    private static bool ValidSwatch(string key)=>key.Length==7&&key[0]=='#'&&key.Skip(1).All(Uri.IsHexDigit);
    private void LoadPicked(){
        keepPicked=false;
        if(!File.Exists(PickedFile))return;
        try{
            var lines=GalleryProfile.ReadSafe(PickedFile,Encoding.ASCII,96);
            if(lines==null)return;
            var keys=lines.Split(new[]{','},StringSplitOptions.RemoveEmptyEntries);
            if(keys.Length>8||!keys.All(ValidSwatch))return;
            keepPicked=true;
            Program.Send(Op.Colors,1,text:string.Join(",",keys));
        }catch(Exception e){Program.Log(e);}
    }
    private void RetainPicked(bool retain){
        if(retain)GalleryProfile.Atomic(PickedFile,string.Join(",",picked),Encoding.ASCII);
        else if(File.Exists(PickedFile))File.Delete(PickedFile);
        keepPicked=retain;Invalidate();
    }
    private void ReceiveColors(int count,string source){
        var keys=source.Split(new[]{','},StringSplitOptions.RemoveEmptyEntries);
        if(keys.Length!=count||count>8||!keys.All(ValidSwatch))throw new InvalidDataException();
        picked=keys;
        if(keepPicked)RetainPicked(true);
        if(ready&&page=="colors")Invalidate();
    }
    private void ReceiveRules(bool ok,string source){
        if(!ready||page!="colors")return;
        var displays=new List<DisplayRule>();
        foreach(var line in source.Split(new[]{'\n'},StringSplitOptions.RemoveEmptyEntries)){
            var v=line.Split('\t');
            if((v.Length!=5&&v.Length!=6)||v[0].Length!=16||!v[0].All(Uri.IsHexDigit)||!int.TryParse(v[1],out int state)||state<0||state>3||
                !int.TryParse(v[3],out int rule)||rule<0||rule>3||displays.Count>=24)throw new InvalidDataException();
            displays.Add(new DisplayRule{id=v[0],state=state,clone=v[2]=="1"||v[0]=="0000000000000000",rule=rule,label=v[4],source=v.Length==6?v[5]:""});
        }
        hdrScreens=displays.OrderBy(d=>DisplayIndex(d)).ToArray();
        if(!hdrScreens.Any(d=>d.Identity==selectedHdr))selectedHdr=hdrScreens.FirstOrDefault()?.Identity;
        if(!ok)Warn(T("Не удалось обновить правило для монитора."));
        Invalidate();
    }
    private void QueryColorPage(){
        if(!ready||page!="colors")return;
        Program.Send(Op.Colors);Program.Send(Op.Hdr,-1);
    }
    // Shared/Color.h uses integer rounding to keep the picker and history in sync.
    private static string PickText(string key,int format){
        if(format==0)return key;
        var color=ColorTranslator.FromHtml(key);
        int r=color.R,g=color.G,b=color.B;
        if(format==1)return $"rgb({r}, {g}, {b})";
        int hi=Math.Max(r,Math.Max(g,b)),lo=Math.Min(r,Math.Min(g,b)),d=hi-lo,sum=hi+lo;
        int h=0,s=0,l=(sum*100+255)/510;
        if(d!=0){
            int degrees=hi==r?60*(g-b):hi==g?120*d+60*(b-r):240*d+60*(r-g);
            int den=sum<=255?sum:510-sum;
            h=((degrees+(degrees<0?-d:d)/2)/d+360)%360;
            s=(d*100+den/2)/den;
        }
        return $"hsl({h}, {s}%, {l}%)";
    }
    private void CopyPicked(string key){
        string value=PickText(key,Value("PickerFormat"));
        if(!Program.Quiet)Clipboard.SetText(value,TextDataFormat.UnicodeText);
        Notice(T("Цвет скопирован")+" · "+value,swatch:ColorTranslator.FromHtml(key));
    }
    private int DisplayIndex(DisplayRule screen){
        int index=Array.FindIndex(screensNow,s=>string.Equals(s.DeviceName,screen.source,StringComparison.OrdinalIgnoreCase));
        return index<0?int.MaxValue:index;
    }
    private string RuleText(DisplayRule screen,int active){
        if(active==2)return screen.clone||screen.rule==3?T("Коррекция отключена для всех мониторов."):
            string.Format(Locale,T("Коррекция отключена. Сохранено правило «{0}»."),T(hdrRules[screen.rule]));
        if(screen.clone)return T("Для этого экрана действует общий режим.");
        int actual=screen.rule==3?active:screen.rule;
        if(actual==2)return T("Без коррекции");
        if(actual==1)return T("Всегда корректировать");
        return T(screen.state==1?"Для экрана SDR коррекция не требуется.":screen.state==2?
            "ShareY скорректирует яркость снимков с этого экрана.":"Автоматическая коррекция");
    }
    private void ShowRules(string id,DisplayRule screen){
        MenuAt(id,hdrRules.Select((label,k)=>(T(label),Value("HDR")!=0||k==3?(Action)(()=>Program.Send(Op.Hdr,k,text:screen.id)):null,k==screen.rule)));
    }
    private int MonitorStatus(int x,int y,int w,int active){
        int update=Math.Min(w/2,Measure(T("Обновить"),14)+54);
        Label(T("Состояние монитора"),R(x,y,w-update-8,36),16,c.ink,true);
        Command("update-monitors",R(x+w-update,y,update,36),"refresh","Обновить",QueryColorPage);
        y+=47;
        if(hdrScreens==null||hdrScreens.Length==0){
            Label(hdrScreens==null?"…":T("Нет данных"),R(x,y,w,38),14,c.sub);
            return y+48;
        }
        int count=hdrScreens.Length,pick=Math.Max(0,Array.FindIndex(hdrScreens,d=>d.Identity==selectedHdr));
        var screen=hdrScreens[pick];
        int idx=DisplayIndex(screen);
        string status=screen.state==1?"SDR":screen.state==2?"HDR":screen.state==3?T("Расширенный цвет"):T("Нет данных");
        if(idx!=int.MaxValue)status+=" · "+Resolution(screensNow[idx]);
        string name=screen.label;
        int separator=name.IndexOf('·');
        if(separator>=0)name=name.Substring(separator+1).Trim();
        string Name(int index){
            int physical=DisplayIndex(hdrScreens[index]);
            return T("Монитор")+" "+(physical==int.MaxValue?index+1:physical+1);
        }
        void SelectMonitor(int index){selectedHdr=hdrScreens[index].Identity;Invalidate();}
        if(count>1&&count<=3&&!hdrScreens.Any(d=>d.clone)){
            y=SettingTabs("hdr-monitor",Enumerable.Range(0,count).Select(Name).ToArray(),pick,x,y,w,SelectMonitor);
        }else if(count>1){
            y+=SettingLine("hdr-select","Мониторы",screen.label,x,y,w,()=>MenuAt("hdr-select",hdrScreens.Select((d,k)=>
                (d.label,(Action)(()=>SelectMonitor(k)),k==pick))),"capture-monitor");

        }
        bool editable=!screen.clone&&(active!=2||screen.rule!=3);
        string rule=RuleText(screen,active);
        int h=98+ExplanationHeight(rule,w-36);
        var panel=R(x,y,w,h);
        string current=T(hdrRules[screen.clone?3:screen.rule]);
        Box(panel,12,c.card,c.line);
        int sw=Measure(status,14,true)+18;
        Label(name,R(x+18,y+11,w-sw-38,26),15,c.ink,true);
        Label(status,R(x+w-sw-18,y+11,sw,26),14,c.accentText,true,2);
        ExplanationText(rule,x+18,y+40,w-36);
        int row=panel.Bottom-50;
        Line(x+17,row,x+w-17,row,c.line);
        var rect=R(x+3,row+2,w-6,45);
        Button("screens",rect,name+" · "+status+" · "+T("Режим для монитора")+" · "+current+" · "+rule,()=>ShowRules("screens",screen),null,null,editable);
        int rw=Math.Min(w-175,Measure(current,14)+6);
        Label(T("Режим для монитора"),R(x+18,row,w-rw-65,49),14,c.ink);
        Label(current,R(x+w-rw-40,row,rw,49),14,c.sub,false,2);
        if(editable)Arrow(x+w-23,row+24);
        return panel.Bottom+10;
    }
    private int ColorPage(int x,int top,int w){
        SettingsHead(x,top,w,"Пипетка и HDR");int y=top+73;
        y+=SettingLine("pick","Пипетка",Value("Keys")!=0?KeyLabel("KeyPicker"):"",x,y,w,()=>Run(103),"eyedropper");
        y+=ChoiceField("Формат цвета","PickerFormat",x,y,w,new[]{"HEX","RGB","HSL"})+8;
        Label(T("Последние цвета"),R(x,y,w-161,36),16,c.ink,true);
        Command("colors-clear",R(x+w-149,y,149,34),null,"Очистить",()=>Program.Send(Op.Colors,1),picked.Length>0);
        y+=49;
        int step=Math.Min(72,w/8);
        if(picked.Length==0)Label(T("Здесь появятся цвета, выбранные пипеткой."),R(x,y,w,46),14,c.sub);
        for(int i=0;i<picked.Length;i++){
            string hex=picked[i],text=PickText(hex,Value("PickerFormat")),id="picked-"+i;
            var cell=R(x+step*i,y,step-6,48);
            Button(id,cell,text,()=>CopyPicked(hex),ColorTranslator.FromHtml(hex),c.line);
        }
        y+=61;
        var history=R(x,y,w,54);
        Button("keep-colors",history,T("Помнить цвета между запусками"),()=>RetainPicked(!keepPicked),c.card,c.line);
        Label(T("Помнить цвета между запусками"),R(x+16,y,w-90,54),15,c.ink,true);Switch(x+w-54,y+27,keepPicked);
        y=Category(x,y+59,w,"Коррекция HDR");
        int active=Value("HDR")==0?2:Value("HDRForce")!=0?1:0;
        y=SettingTabs("hdr-state",hdrRules.Take(3).ToArray(),active,x,y,w,k=>Apply(("HDR",k==2?0:1),("HDRForce",k==1?1:0)));
        y=MonitorStatus(x,y+7,w,active);
        return y+21;
    }
 }
}
