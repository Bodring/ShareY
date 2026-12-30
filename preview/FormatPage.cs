using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private static readonly string[] resizeFilters={"Авто","Lanczos 3","Бикубический","Ближайший пиксель"};
    private static bool OutputSize(int width,int height,int zoom,bool stream,out Size result){
        result=Size.Empty;
        if(width<1||height<1||zoom<100||zoom>800)return false;
        long w=(width*(long)zoom+50)/100,h=(height*(long)zoom+50)/100;
        if(w>65535||h>65535||w*h>536870912||!stream&&zoom>100&&w*h>33554432)return false;
        result=new Size((int)w,(int)h);return true;
    }
    private string Scaled(string name,int width,int height,int percent){
        string original=width+" × "+height;
        if(!OutputSize(width,height,percent,true,out var size))return name+" · "+T("Слишком большой размер");
        string suffix=Value("Copy")!=0&&!OutputSize(width,height,percent,false,out _)?" · "+T("Превышен предел буфера"):"";
        return name+"    "+original+(percent==100?"":"  →  "+size.Width+" × "+size.Height)+suffix;
    }
    private int CodecCompare(int x,int y,int w,int height){
        var s=specimen;
        bool changing=activeRange!=null&&outputDraft.ContainsKey(activeRange.Key);
        bool pending=encodePreview!=null||changing;
        string caption=sampleFailed?T("Образец недоступен"):pending||s==null?T("Расчёт…"):
            (s.Jpeg?"JPEG":"PNG")+" · "+(s.Bytes/1000d).ToString("0.0")+" "+T("КБ");
        string result=T("Результат")+" · "+caption;
        string original=T("Оригинал"),dims=" · "+SampleWidth+" × "+SampleHeight;
        if(Measure(original,13)+Measure(result,13,true)+22>w||pending||sampleFailed)result=caption;
        if(Measure(original+dims,13)+Measure(result,13,true)+22<=w)original+=dims;
        int right=Math.Min(w*2/3,Measure(result,13,true)+5);
        Label(original,R(x,y,w-right-8,FieldHeight),13,c.sub);
        Label(result,R(x+w-right,y,right,FieldHeight),13,c.ink,true,2);
        var rect=R(x,y+FieldHeight+12,w,height);
        int split=x+(int)Math.Round(w*comparePercent/100d);
        Register("compare-output",rect,T("Сравнить с оригиналом")+" · "+comparePercent+"%",()=>{comparePercent=50;Invalidate();},s!=null);
        spots[spots.Count-1].range=new RangeValue{Track=rect,Current=comparePercent,Key="compare-output",Low=0,High=100,Ratio=true,Commit=n=>comparePercent=n};
        if(Painting(rect)){
            if(s==null){
                Box(rect,10,c.field,c.line);
                if(sampleFailed)Label(T("Не удалось подготовить пример сжатия."),Inside(rect,10),13,c.sub,false,1);
            }else{
                // One crop and one split for both sides. Never stretch the
                // picture to follow the number of controls or the window DPI.
                var dest=D(rect);
                double k=Math.Max(dest.Width/(double)SampleWidth,dest.Height/(double)SampleHeight);
                float sw=(float)(dest.Width/k),sh=(float)(dest.Height/k);
                var src=new RectangleF((SampleWidth-sw)/2,(SampleHeight-sh)/2,sw,sh);
                var state=canvas.Save();
                using(var path=ContentPath(rect,10,0))canvas.SetClip(path,CombineMode.Intersect);
                canvas.DrawImage(s.Source,dest,src,GraphicsUnit.Pixel);
                var rightHalf=canvas.Save();
                canvas.SetClip(D(R(split,rect.Y,rect.Right-split,height)),CombineMode.Intersect);
                canvas.DrawImage(s.Output,dest,src,GraphicsUnit.Pixel);
                canvas.Restore(rightHalf);
                if(pending)Fill(rect,Color.FromArgb(65,c.frame));
                Line(split,rect.Top,split,rect.Bottom,Color.White);
                var handle=R(Math.Max(x,Math.Min(rect.Right-26,split-13)),rect.Top+height/2-13,26,26);
                Box(handle,13,Color.White);
                Chevron(handle.X+9,handle.Y+13,Color.Black,true,3);
                Chevron(handle.X+17,handle.Y+13,Color.Black,false,3);
                canvas.Restore(state);
            }
        }
        return rect.Bottom+6;
    }
    private int SizePanel(int x,int y,int w){
        y+=SettingLine("expand-scale","Масштаб результата",Adjusted("ExportScale")+"%",x,y,w,()=>scaleExpanded=!scaleExpanded,expanded:scaleExpanded);
        if(!scaleExpanded)return y;
        NumberField("Увеличение","ExportScale",x,y,w,100,800,"%");y+=63;
        int percent=Adjusted("ExportScale");
        if(percent>100){
            int mode=Output("ExportFilter");
            y+=SettingLine("filter","Фильтр увеличения",T(resizeFilters[Math.Max(0,Math.Min(3,mode))]),x,y,w,
                ()=>MenuAt("filter",resizeFilters.Select((name,i)=>(T(name),(Action)(()=>EditFormat("ExportFilter",i)),i==mode))));
            int all=Output("ScaleAll");
            var line=R(x,y,w,54);
            Button("scale-all",line,T("Увеличивать окна и мониторы"),()=>EditFormat("ScaleAll",1-all),c.card,c.line);
            Label(T("Увеличивать окна и мониторы"),R(x+17,y,w-90,54),15,c.ink,true);
            Switch(line.Right-54,y+27,all==1);y+=63;
        }
        Label(Scaled(T("Пример"),SampleWidth,SampleHeight,percent),R(x+3,y,w-6,26),14,c.ink,true);y+=26;
        int target=Output("ScaleAll")==1?percent:100;
        if(ActiveScreen!=null){
            var b=ActiveScreen.Bounds;
            Label(Scaled(T("Монитор"),b.Width,b.Height,target),R(x+3,y,w-6,26),13,c.sub);y+=26;
        }
        var a=ActiveWindow;
        if(a!=null&&a.width>0&&a.height>0){
            Label(Scaled(T("Активное окно"),a.width,a.height,target),R(x+3,y,w-6,26),13,c.sub);y+=26;
        }
        Label(T("Увеличение снимка растягивает готовые пиксели."),R(x+3,y+5,w-6,22),13,c.sub);
        Label(T("Для PDF доступен повторный рендеринг страницы."),R(x+3,y+28,w-6,22),13,c.sub);
        return y+65;
    }
    private int FormatPage(int x,int top,int w,bool inline=false){
        if(outputDraft==null)return top+74;
        if(inline)Label(T("Формат и качество"),R(x,top,w,30),16,c.ink,true);
        else SettingsHead(x,top,w,"Формат и качество",()=>FinishFormat(false));
        int y=top+(inline?37:77);
        bool split=w>=740;
        int left=split?(w-26)/2:w,right=x+w-left;
        int mode=Output("Format");
        var formats=new[]{2,0,1};
        int end=SettingTabs("codec",new[]{"Авто","PNG","JPEG"},Array.IndexOf(formats,mode),x,y,left,i=>EditFormat("Format",formats[i]));
        if(mode!=2){
            string title=T(mode==0?"Для текста и интерфейсов":"Для фотографий");
            string note=T(mode==0?"Сжатие уменьшает размер файла без потери деталей. Чем оно сильнее, тем дольше сохраняется снимок.":
                "Чем ниже качество, тем меньше файл. На мелких деталях и границах цветов могут появиться искажения.");
            int lines=ExplanationHeight(note,left-24,14);
            int height=Math.Max(split?124:0,lines+54);
            int by=end+(height-lines-33)/2;
            Label(title,R(x+10,by,left-20,25),16,c.ink,true);
            ExplanationText(note,x+10,by+33,left-24,14);
            end+=height;
        }
        if(mode==2){NumberField("JPEG, если PNG больше","Threshold",x,end,left,1,100000," "+T("КБ"),false);end+=62;}
        if(mode!=1){NumberField("Сжатие PNG","Compression",x,end,left,0,9);end+=62;}
        if(mode!=0){NumberField("Качество JPEG","Quality",x,end,left,1,100,"%");end+=62;}
        // The selector and photo metadata share the top baseline. The image
        // starts with the first row and ends at the last 56px field's edge.
        int photoHeight=split?end-6-y-FieldHeight-12:(int)Math.Round(left*(double)SampleHeight/SampleWidth);
        int bottom=CodecCompare(right,split?y:end+5,left,photoHeight);
        y=SizePanel(x,Math.Max(bottom,end)+13,w);
        int actionWidth=PageActionWidth(w,138),step=actionWidth+RowSpace();
        Command("format-reset",R(x,y+8,Math.Min(192,w-step*2),FieldHeight),"refresh","По умолчанию",DefaultsFormat,rowSize:14);
        Command("format-cancel",R(x+w-actionWidth-step,y+8,actionWidth,FieldHeight),null,"Отмена",()=>FinishFormat(false),rowSize:14);
        Command("format-save",R(x+w-actionWidth,y+8,actionWidth,FieldHeight),null,"Готово",()=>FinishFormat(true),primary:true,rowSize:14);
        return y+FieldHeight+33;
    }
 }
}
