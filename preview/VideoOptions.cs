using System;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private static readonly string[] qualityLabels={"Экономный","Баланс","Высокое","Вручную"};
    private static readonly string[] movieGuides={
        "Небольшой файл, удобно отправить в чат.",
        "Для инструкций и работы в программах.",
        "Для мелкого текста и быстрого движения.",
        "Частоту кадров, ширину и сжатие выбираете вы."
    };
    private static readonly string[] gifGuides={
        "Для короткой анимации в переписке.",
        "Для показа нескольких действий на экране.",
        "Больше цветов и плавнее движение. Файл крупнее.",
        "Частоту кадров, ширину и палитру выбираете вы."
    };
    private string QualityGuide(bool gif,int preset)=>T((gif?gifGuides:movieGuides)[Math.Max(0,Math.Min(3,preset))]);
    private readonly bool?[] fineTuning=new bool?[2];
    private bool QualityExpanded{
        get=>fineTuning[movieGif?1:0]??(Value(VideoKey("Preset"))==3);
        set=>fineTuning[movieGif?1:0]=value;
    }
    private void ChooseQuality(string key,int index){
        if(index==3)fineTuning[key=="GIFPreset"?1:0]=true;
        if(Value(key)!=index)Apply((key,index));
        Invalidate();
    }
    private string VideoKey(string field)=>(movieGif?"GIF":"MP4")+field;
    private string VideoLabel(string key,int n){
        switch(key){
            case "RecordDelay":return n==0?T("Без задержки"):n+" "+T("с");
            case "GIFPreset":case "MP4Preset":return T(qualityLabels[Math.Max(0,Math.Min(n,3))]);
            case "GIFFps":case "MP4Fps":return n+" "+T("кадров/с");
            case "GIFWidth":case "MP4Width":return n==0?T("Без ограничения"):n+" "+T("пкс");
            case "GIFColors":return n+" "+T("цветов");
            case "RecordPointer":return T(n==0?"Как на снимках":n==1?"Показывать":"Скрывать");
            case "MP4Crf":return "CRF "+n;
            case "Bitrate":return n==0?T("По качеству (CRF)"):n+" "+T("Мбит/с");
            case "UseHEVC":return n==0?"H.264":"HEVC (H.265)";
            default:return n.ToString();
        }
    }
    private string VideoValue(string key)=>VideoLabel(key,Value(key));
    private static readonly string[] VideoFields={"RecordDelay","MP4Fps","GIFFps","MP4Width","GIFWidth","MP4Crf","Bitrate","GIFColors","UseHEVC","RecordPointer"};
    private static int[] VideoChoices(string key){
        int[] values;
        switch(key){
            case "RecordDelay":values=new[]{0,1,2,3,5,10};break;
            case "MP4Fps":values=new[]{15,24,25,30,50,60};break;
            case "GIFFps":values=new[]{5,8,10,12,15,20,25,30};break;
            case "MP4Width":values=new[]{0,640,854,960,1280,1600,1920,2560};break;
            case "GIFWidth":values=new[]{0,320,480,640,800,960,1280,1920};break;
            case "MP4Crf":values=new[]{16,18,20,23,25,27,30};break;
            case "Bitrate":values=new[]{0,2,5,10,20,40};break;
            case "GIFColors":values=new[]{64,128,256};break;
            case "UseHEVC":values=new[]{0,1};break;
            case "RecordPointer":values=new[]{0,1,2};break;
            default:throw new InvalidOperationException();
        }
        return values;
    }
    private void VideoMenu(string key){
        if(key=="GIFPreset"||key=="MP4Preset"){
            MenuRows(key,Enumerable.Range(0,4).Select(n=>new MenuRow(VideoLabel(key,n),()=>ChooseQuality(key,n),
                Value(key)==n,QualityGuide(key=="GIFPreset",n))).ToList());
            return;
        }
        int[] values=VideoChoices(key);
        MenuAt(key,values.Select(n=>(VideoLabel(key,n),(Action)(()=>Apply((key,n))),Value(key)==n)));
    }
    private string VideoDescription(bool simple=false){
        string quality=movieGif?VideoValue("GIFColors"):VideoValue("UseHEVC");
        if(!movieGif&&!simple)quality+=" · "+VideoValue(Value("Bitrate")==0?"MP4Crf":"Bitrate");
        string key=VideoKey("Width");
        string width=(Value(key)>0?T("до")+" ":"")+VideoValue(key);
        return VideoValue(VideoKey("Fps"))+" · "+width+" · "+quality;
    }
    private bool RecordPointerOn=>Value("RecordPointer")==1||Value("RecordPointer")==0&&Value("Cursor")!=0;
    private void ChooseRecordFormat(bool gif){
        if(movieGif==gif)return;
        movieGif=gif;
        Invalidate();
        if(IsHandleCreated)for(int i=0;i<spots.Count;i++){
            if(spots[i].id=="rec-MP4"||spots[i].id=="rec-GIF")
                AccessibilityNotifyClients(AccessibleEvents.StateChange,i);
        }
    }
    private void RecordFormat(Rectangle area){
        SegmentGroup(area,c.SegmentTrack);
        // A persistent choice uses a quieter accent than the Record action.
        // Keep the shared segment padding, focus ring and border preference.
        var chosen=c.LightPaper?c.SegmentChoice:Blend(c.active,c.accent,c.light?.09:.16);
        var edge=c.LightPaper?Blend(c.line,c.accentText,.68):Blend(c.line,c.accent,.55);
        for(int i=0;i<2;i++){
            bool gif=i==1,on=gif==movieGif;
            var r=SegmentRect(area,i,2);
            string name=gif?"GIF":"MP4";
            var fill=Button("rec-"+name,r,T("Формат записи")+" · "+name,()=>ChooseRecordFormat(gif),
                on?chosen:(Color?)null,on?edge:(Color?)null,track:area);
            if(!Painting(r))continue;
            var ink=c.LightPaper?ReadableInk(fill,on?c.accentText:c.sub):on?ReadableInk(chosen,c.ink):c.sub;
            Label(name,r,14,ink,on,1,"action",rowSize:14,rowCase:RowCase.Capitals);
        }
    }
    private void ResetVideo(){
        fineTuning[0]=fineTuning[1]=null;
        Apply(("RecordDelay",0),("RecordPointer",0),("RecordBorder",1),("RecordDim",1),
            ("MP4Preset",1),("GIFPreset",1),("UseHEVC",0),("RecordMicrophone",0),("RecordSound",0),("ClickRings",0));
    }
    private int VideoSettings(int x,int top,int w){
        bool small=w<610;
        var y=top+(wide?25:thin?12:17);
        int resetWidth=Math.Min(w/2,Math.Max(154,Measure(T("Сбросить раздел"),14)+44));
        BackLink(R(x,y,35,35),"Запись экрана",OpenParent,y+2,"Видео и GIF");
        Heading(x+43,y+2,w-resetWidth-47,"Видео и GIF");
        var reset=R(x+w-resetWidth,y,resetWidth,35);
        Button("video-reset",reset,T("Сбросить раздел"),ResetVideo);
        IconAt("refresh",reset.X+7,y+9);Label(T("Сбросить раздел"),R(reset.X+31,y,resetWidth-36,35),14,c.sub);
        y+=small?47:54;
        int pad=small?16:20;
        var panel=R(x,y,w,small?174:182);
        Box(panel,14,c.card,c.line);
        int left=x+pad,a=y+pad-2,right=x+w-pad,width=right-left;
        int fmt=Math.Max(small?104:112,2*(Measure("MP4",14,true,"action")+6+SegmentInset)+SegmentGap);
        Label(T("Качество записи"),R(left,a,width-fmt-6,36),small?17:18,c.ink,true);
        RecordFormat(R(right-fmt,a,fmt,36));
        string preset=VideoKey("Preset");
        int current=Value(preset);
        int line=a+48;
        var track=R(left,line,width,40);
        int size=qualityLabels.Sum(t=>Measure(T(t),14,true,"action")+18)>width?13:14;
        int total=qualityLabels.Sum(t=>Measure(T(t),size,true,"action"));
        bool equal=qualityLabels.All(t=>Measure(T(t),size,true,"action")+12<=(width-14)/4);
        int offset=left+SegmentInset;
        SegmentGroup(track,c.SegmentTrack);
        for(int j=0;j<4;j++){
            int index=j;
            string text=T(qualityLabels[j]);
            bool on=current==j;
            int cell=j==3?right-offset-SegmentInset:Measure(text,size,true,"action")+(width-14-total)/4;
            var r=equal?SegmentRect(track,j,4):R(offset,line+SegmentInset,cell,track.Height-2*SegmentInset);offset+=cell+SegmentGap;
            Button("quality-"+j,r,text+" · "+QualityGuide(movieGif,index),()=>ChooseQuality(preset,index),
                on?c.SegmentChoice:(Color?)null,on?c.line:(Color?)null,track:track);
            Label(text,Inside(r,2),Measure(text,size,on,"action")>r.Width-7?12:size,on?c.ink:c.sub,on,1,"action",rowSize:size);
        }
        string guidance=QualityGuide(movieGif,current);
        string summary=VideoDescription(!QualityExpanded);
        TextPair(R(left,track.Bottom,width,panel.Bottom-track.Bottom),guidance,summary,
            Measure(guidance,14)>width?13:14,Measure(summary,13)>width?12:13,false);
        y=panel.Bottom+15;
        void Title(string title){
            Label(T(title),R(x,y,w,32),16,c.ink,true);y+=42;
        }
        int choiceWidth=ChoiceWidth(w),lineHeight=RowHeight(59),leftMargin=Inset();
        int noteHeight=PairHeight(lineHeight+9,14,13,false);
        void Row(string key,string title,string note=null,bool toggle=false){
            bool enabled=Value(key)>0;
            int h=note==null?lineHeight:noteHeight;
            var row=R(x+2,y+2,w-4,h-4);string details=toggle?"":VideoValue(key);
            var action=toggle?(Action)(()=>Apply((key,enabled?0:1))):()=>VideoMenu(key);
            Button(key,row,T(title)+" · "+(toggle?T(enabled?"Включено":"Выключено"):details)+(note==null?"":" · "+T(note)),action);
            int rw=toggle?52:choiceWidth,rx=x+w-rw-leftMargin;
            int available=rx-x-leftMargin-16;
            var textBounds=R(x+leftMargin,y,available,h);
            if(note==null)Label(T(title),textBounds,14,c.ink);
            else TextPair(textBounds,T(title),T(note),14,13,false);
            if(toggle)Switch(x+w-52,y+h/2,enabled);
            else ChoiceField(key,x+w-leftMargin,y+h/2,rw,details);
            y+=h;
        }
        bool rate=Value("Bitrate")>0,open=QualityExpanded;
        int rows=3*lineHeight+(movieGif?0:rate?noteHeight:2*noteHeight);
        Box(R(x,y,w,54+(open?rows:0)),14,c.card,c.line);
        var disclosure=R(x+2,y+2,w-4,50);
        string advanced=T("Тонкая настройка");
        Button("quality-details",disclosure,advanced+" · "+T(open?"Свернуть":"Развернуть"),()=>{QualityExpanded=!open;Invalidate();});
        Label(advanced,R(x+18,y,w-64,54),15,c.ink,true);
        Arrow(x+w-26,y+27,open);
        y+=54;
        void Divider()=>Line(x+18,y,x+w-18,y,c.line);
        if(open){
            Divider();Row(VideoKey("Fps"),"Частота кадров");Divider();
            Row(VideoKey("Width"),"Максимальная ширина");Divider();
            if(movieGif)Row("GIFColors","Палитра GIF");
            else{
                string estimate=string.Format(Locale,T("≈ {0} МБ/мин без звука"),(Value("Bitrate")*7.5).ToString("0.#",Locale));
                Row("Bitrate","Битрейт",rate?estimate:"Ручной битрейт отключает CRF.");Divider();
                if(!rate){Row("MP4Crf","Сжатие видео","Ниже CRF — выше качество.");Divider();}
                Row("UseHEVC","Кодек");
            }
        }
        y+=16;Title("Во время записи");
        string pointerNote=Value("RecordPointer")==0?(RecordPointerOn?"Курсор будет виден в записи.":"Курсор будет скрыт в записи."):null;
        Box(R(x,y,w,4*lineHeight+(pointerNote==null?lineHeight:noteHeight)),14,c.card,c.line);
        Row("RecordDelay","Начало записи");Divider();Row("RecordPointer","Курсор в кадре",pointerNote);Divider();
        Row("ClickRings","Подсветка кликов",null,true);Divider();
        Row("RecordBorder","Показывать рамку",null,true);Divider();
        Row("RecordDim","Затемнять вне области",null,true);
        if(!movieGif){
            y+=16;Title("Звук");
            Box(R(x,y,w,2*lineHeight),14,c.card,c.line);
            Row("RecordMicrophone","Микрофон",null,true);Divider();Row("RecordSound","Системный звук",null,true);
            y+=18;RecoveryCommand(R(x,y,Math.Min(w,275),37));y+=45;
        }
        Command("record",R(x,y+15,Math.Min(w,227),37),"record","Запись экрана",OpenParent);
        return y+79;
    }
 }
}
