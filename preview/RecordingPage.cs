using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private bool pausePending;
    private int recordSeconds,recordWidth,recordHeight;
    private MediaFile lastMovie;
    private void RecordStatus(int state,int time,string text){
        recording=state>=0;recordState=recording?state&7:-1;
        paused=recording&&(state&8)!=0;pausePending=recording&&(state&16)!=0;recordTime=Math.Max(0,time);
        string[] details=(text??"").Split(',');
        recordGif=details[0]=="1";
        recordSeconds=recordWidth=recordHeight=0;
        if(details.Length==4){
            int.TryParse(details[1],out recordWidth);int.TryParse(details[2],out recordHeight);int.TryParse(details[3],out recordSeconds);
        }
        if(ready&&page=="record"){
            if(!recording)FindSessions();
            else if(snapshotDisplay!=null)DropRecordScreen();
            Invalidate();
        }
    }
    private static string RecordingClock(int seconds)=>$"{seconds/3600:00}:{seconds/60%60:00}:{seconds%60:00}";
    private int LiveRecording(int x,int top,int w){
        bool saving=recordState==3,live=recordState==2;
        string title=T(saving?"Сохранение":!live?recordState==1?"До начала записи":"Выберите область":pausePending?"Пауза":paused?"На паузе":"Идёт запись");
        string time=live||saving?RecordingClock(recordTime):recordState==1?recordSeconds+" "+T("с"):"";
        int y=top+24;
        Heading(x,y,w,"Запись экрана");y+=56;
        var panel=R(x,y,w,243);Box(panel,14,c.card,c.line);
        int tw=Measure(title,16,true);
        Dot(x+w/2-tw/2-12,y+34,10,paused||saving?c.muted:RGB(0xf06062));
        Label(title,R(x+18,y+22,w-18,34),16,c.ink,true,1);
        Label(time,R(x,y+57,w,72),44,c.ink,true,1);
        Label((recordGif?"GIF":"MP4")+(recordWidth>0?"   ·   "+recordWidth+" × "+recordHeight:""),R(x,y+124,w,30),15,c.sub,false,1);
        if(!saving){
            int count=live?recordGif?2:3:1,width=Math.Min(177,(w-32-10*(count-1))/count),a=x+(w-width*count-10*(count-1))/2;
            if(live&&!recordGif){
                Command("pause",R(a,y+175,width,40),null,paused?"Продолжить":"Пауза",()=>Program.Send(Op.Pause),!pausePending,rowSize:14);
                a+=width+10;
            }
            if(live){
                Command("stop",R(a,y+175,width,40),"record-stop","Завершить",()=>Program.Send(Op.Stop),!pausePending,true,rowSize:14);
                a+=width+10;
            }
            Command("discard",R(a,y+175,width,40),null,live?"Удалить запись":"Отмена",()=>Program.Send(Op.Discard),!pausePending,rowSize:live?14:0);
        }
        return panel.Bottom+32;
    }
    private int RecordingHome(int x,int top,int w){
        if(recording)return LiveRecording(x,top,w);
        bool stack=w<588;
        int y=top+(wide?25:thin?12:17),right=x+w;
        int dw=Math.Min(w,DelayWidth(14,true));
        int move=DelayHeader(x,y,w,stack?0:w-dw-186,"Запись экрана");
        y+=move;
        string delay=VideoValue("RecordDelay");
        var timer=R(move>0?x:right-180-dw,y,dw,35);
        Button("RecordDelay",timer,delay,()=>VideoMenu("RecordDelay"));
        DelayContent(timer,delay,14,true);
        if(dw+180>w)y+=49;
        RecordFormat(R(right-164,y,164,36));
        y+=stack?49:54;
        int baseHeight=stack?58:wide?76:66;
        int optionHeight=PairHeight(baseHeight,stack?13:15,stack?12:13),grow=optionHeight-baseHeight;
        int artWidth=stack?w:(int)Math.Round(w*.565),artHeight=stack?219:(wide?248:224)+2*grow;
        int h=PairHeight(stack?61:76,14,12);
        int boxHeight=artHeight+(stack?140+grow:0),options=stack?2*h:h;
        var main=R(x,y,w,boxHeight+options);Box(main,14,c.card,c.line);
        var save=canvas.Save();
        using(var outline=ContentPath(main,14))canvas.SetClip(outline,CombineMode.Intersect);
        DrawRecordScreen(R(x,y,artWidth,artHeight));
        int left=stack?x:x+artWidth,by=stack?y+artHeight:y,bw=right-left;
        Fill(R(left,by,bw,y+boxHeight-by),c.TargetSurface);
        var screen=ActiveScreen;bool manual=snapshotDisplay!=null&&!wholeScreen;
        string size=screen==null||displayLost?"":Resolution(screen);
        string areaText=manual?RegionSize(snapshotBounds.Size,recordRegion):T("Выделить на экране");
        int gap=stack?8:10,itemW=stack?(bw-32-gap)/2:bw-32;
        for(int i=0;i<2;i++){
            bool all=i==1,on=wholeScreen==all;
            var r=R(left+16+(stack?i*(itemW+gap):0),by+(stack?14:16+i*(optionHeight+gap)),itemW,optionHeight);
            string title=T(all?"Весь монитор":"Область"),info=all?size:areaText;
            Button("rec-"+(all?"monitor":"area"),r,title+" · "+info,()=>wholeScreen=all,
                on?c.active:(Color?)null,on?Blend(c.accent,c.button,.5):(Color?)null);
            int mid=r.Y+r.Height/2,dx=stack?10:16;
            IconAt(all?"capture-monitor":"region",r.X+dx,mid-8);
            int tx=r.X+dx+25;
            var text=R(tx,r.Y,r.Right-tx-33,r.Height);
            if(string.IsNullOrEmpty(info))Label(title,text,stack?13:15,c.ink,true);
            else TextPair(text,title,info,stack?13:15,stack?12:13);
            int cx=r.Right-(stack?18:25);
            Dot(cx-8,mid-8,16,on?c.accent:c.muted);Dot(cx-(on?3:7),mid-(on?3:7),on?6:14,on?c.onAccent:c.TargetSurface);
        }
        var action=R(left+16,y+boxHeight-57,bw-32,42);
        string start=T(wholeScreen||manual?"Начать запись":"Выделить область");
        bool canStart=!displayLost&&screen!=null&&!previewRequest;
        Button("rec-start",action,start,StartRecording,c.accent,null,canStart);
        int textw=Math.Min(action.Width-36,Measure(start,14,true)+2);
        Dot(action.X+(action.Width-textw)/2-14,action.Y+16,10,c.onAccent);
        Label(start,R(action.X+15,action.Y,action.Width-15,42),14,canStart?c.onAccent:c.muted,true,1);
        int line=y+boxHeight;
        Line(x,line,right,line,c.line);
        int cells=stack?2:4;
        for(int j=0;j<4;j++){
            string name=j==0?"Качество":j==1?"Максимальная ширина":j==2?"Частота кадров":"Видео и GIF";
            int col=j%cells;
            int[] stops=stack?new[]{0,50,100}:new[]{0,24,54,78,100};
            int a=x+w*stops[col]/100,b=x+w*stops[col+1]/100,cy=line+j/cells*h+h/2;
            var rect=R(a+3,cy-h/2+3,b-a-6,h-6);
            if(col>0)Line(a,cy-14,a,cy+14,c.line);
            if(j!=3){
                string key=VideoKey(j==0?"Preset":j==1?"Width":"Fps");
                string value=VideoValue(key);
                Button(key,rect,T(name)+" "+value,()=>VideoMenu(key));
                int dx=wide?20:12;
                CaptureValuePair(R(a+dx,rect.Y,b-a-dx-22,rect.Height),T(name),value,12,14);
                Arrow(b-18,cy);
            }else{
                Button("video",rect,T(name),()=>Navigate("video"));
                IconAt("settings",a+15,cy-8);
                Label(T(name),R(a+36,cy-17,b-a-54,34),Measure(T(name),14)>b-a-54?13:14,c.ink);Chevron(b-14,cy,c.sub);
            }
        }
        canvas.Restore(save);
        y=main.Bottom+16;
        void Toggle(int column,string key,string label){
            int a=x+(w+10)/2*column;bool pointer=key=="RecordPointer";
            bool on=pointer?RecordPointerOn:Value(key)==1;
            var r=R(a,y,(w-10)/2,43);
            Button(key,r,T(label),()=>Apply((key,pointer?on?2:1:on?0:1)),c.card,c.line);
            Label(T(label),R(a+12,y,r.Width-62,r.Height),14,c.ink);
            Switch(r.Right-45,y+22,on);
        }
        if(!movieGif){
            Toggle(0,"RecordMicrophone","Микрофон");Toggle(1,"RecordSound","Системный звук");y+=53;
        }
        Toggle(0,"RecordPointer","Курсор в кадре");Toggle(1,"ClickRings","Подсветка кликов");y+=78;
        if(sessionDirs.Length!=0||restoringMovie){
            RecoveryCommand(R(x,y,Math.Min(w,300),37));y+=58;
        }
        if(lastMovie!=null&&historyEnabled){
            Line(x,y,right,y,c.line);y+=15;
            int allWidth=Math.Min(w/2,Math.Max(158,Measure(T("Все записи")+"  ›",14)+18));
            Label(T("Последняя запись"),R(x,y,w-allWidth-19,34),15,c.ink,true);
            var all=R(right-allWidth,y,allWidth,34);
            Button("movies",all,T("Все записи"),()=>{
                Navigate("gallery");SetFilter(f=>new GalleryFilter{Bucket=-1,Type=6});
            });
            Label(T("Все записи"),R(all.X,all.Y,all.Width-22,all.Height),14,c.ink,false,2);
            Chevron(all.Right-9,all.Y+17,c.sub);
            y+=43;
            var item=lastMovie;
            int menu=stack?Math.Min(w/2-20,Math.Max(140,Measure(T("В галерее"),14)+84)):192;
            int itemHeight=PairHeight(64,14),toolsTop=y+(itemHeight-36)/2;
            string length=Duration(item),bytes=SizeLabel(item.Length);
            string resolution=item.Width>0&&item.Height>0?"  ·  "+item.DisplayWidth+" × "+item.DisplayHeight:"";
            string details=length+resolution+"  ·  "+bytes;
            Button("movie",R(x,y,w-menu,itemHeight),Path.GetFileName(item.Path)+"  ·  "+details,()=>View(item));
            spots[spots.Count-1].export=item;
            var r=R(x,y+(itemHeight-64)/2,stack?95:121,64);Picture(item,r);
            int tx=r.Right+16,available=right-menu-tx-7;
            string info=details;
            if(Measure(info,13)>available)info=length+"  ·  "+bytes;
            if(Measure(info,13)>available)info=length;
            TextPair(R(tx,y,available,itemHeight),Path.GetFileName(item.Path),info,14);
            Command("movie-actions",R(right-menu,toolsTop,menu-45,36),"recent","В галерее",()=>ShowInGallery(item),dropdown:false);
            var star=R(right-36,toolsTop,36,36);
            bool marked=(library.Mask(item.Path)&1)!=0;
            Button("movie-star",star,T(marked?"Убрать из избранного":"В избранное"),()=>ToggleStars(new[]{item}),c.button,c.line);
            IconAt(marked?"star-filled":"star",star.X+10,star.Y+10);
            y+=itemHeight;
        }
        return y+32;
    }
    private void ShowInGallery(MediaFile file){
        Validate(file);Navigate("gallery");SetFilter(f=>GalleryFilter.All);Refresh();
        SelectFile(file,Keys.None);RevealGalleryIndex(gallery.Index(file.Id));Invalidate();
    }
    private static string RegionSize(Size screen,RectangleF area){
        var crop=RecordingBounds(screen,area);
        return crop.Width+" × "+crop.Height;
    }
 }
}
