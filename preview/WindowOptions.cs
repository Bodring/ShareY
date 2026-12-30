using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Ignore retired frame choices. Existing files still supply title and tint.
    private int savedTitle;
    private bool savedTone;
    private int WindowTitle=>look==null||look.before?savedTitle:look.title;
    private bool TintArea=>look==null||look.before?savedTone:look.tone;
    private static string FrameStyle(int title,bool tone)=>
        title==0&&!tone?"1":"1|"+title+"|"+(tone?"1":"0");
    private void ReadFrameStyle(){
        savedTitle=0;savedTone=false;
        if(!File.Exists(FramePath))return;
        try{
            var text=GalleryProfile.ReadSafe(FramePath,Encoding.UTF8,16).Trim();
            if(text.Length!=1&&text.Length!=5||text[0]<'0'||text[0]>'3')return;
            if(text.Length==5){
                if(text[1]!='|'||text[3]!='|'||text[2]<'0'||text[2]>'3'||text[4]!='0'&&text[4]!='1')return;
                savedTitle=text[2]-'0';savedTone=text[4]=='1';
            }
        }catch(IOException){}catch(UnauthorizedAccessException){}catch(InvalidDataException){}
    }
    private void WriteFrameStyle(int title,bool tone){
        GalleryProfile.Atomic(FramePath,FrameStyle(title,tone),Encoding.UTF8);
    }
    private static readonly string[] windowTitles={Program.Caption+" · "+Program.DisplayVersion,Program.Caption,"Только логотип","Скрыть"};
    private void TitleMenu(){
        MenuAt("title",windowTitles.Select((label,i)=>(T(label),(Action)(()=>{look.title=i;ShowLook();}),i==look.title)));
    }
    private void SetLookScale(int value){
        if(!Editing||look.before||lookPending||lookSaving)return;
        value=Math.Max(75,Math.Min(200,value));
        if(value==requestedZoom)return;
        ChangeLook("Scale",value);
        if(!ready||closing||!Editing||search.Focused)return;
        // Reflow changes the scroll position and the position of the footer.
        // Keep the edited field in view after switching between window widths.
        Refresh();
        var target=spots.Find(s=>s.id=="scale");
        if(target==null)return;
        if(!content.Contains(target.r)){
            int dy=target.r.Top<content.Top?target.r.Top-content.Top-10:target.r.Bottom-content.Bottom+10;
            ScrollTo(scroll+dy);
        }
    }
    private bool WindowZoomKey(Keys key){
        if(key==(Keys.Alt|Keys.D0)||key==(Keys.Alt|Keys.NumPad0)){
            if(lookPending||lookSaving)return true;
            if(look!=null){
                if(!look.before){
                    if(look.preview)ChangeLook("Scale",100);
                    else SetLookScale(100);
                }
            }else if(Value("Scale",100)!=100){
                try{Apply(("Scale",100));}catch(Exception e){Problem(e);}
            }
            return true;
        }
        if(!Editing||search.Focused||focusId!="scale"||look.before)return false;
        if((key&Keys.Modifiers)!=Keys.None&&(key&Keys.Modifiers)!=Keys.Shift)return false;
        int step=(key&Keys.Shift)!=0?1:5;
        switch(key&Keys.KeyCode){
            case Keys.Up:case Keys.Right:SetLookScale(requestedZoom+step);break;
            case Keys.Down:case Keys.Left:SetLookScale(requestedZoom-step);break;
            case Keys.Home:SetLookScale(75);break;
            case Keys.End:SetLookScale(200);break;
            default:return false;
        }
        return true;
    }
    private void ZoomPresets(){
        int[] sizes={75,85,90,100,110,125,150,175,200};
        MenuAt("scale-presets",sizes.Select(n=>(n+"%",(Action)(()=>SetLookScale(n)),n==requestedZoom)));
    }
    private int ZoomOptions(int x,int y,int w){
        int n=Value("Scale",100);
        int fitted=(int)Math.Round(baseScale*9600/GetDpiForWindow(Handle));
        string title=T("Масштаб интерфейса"),reset=T("Вернуть 100%");
        string help=(fitted<n?T("На этом экране")+" "+fitted+"%":"75–200%")+"  ·  Alt + 0";
        int fw=Math.Max(72,Measure("200%",15,true)+22);
        int rw=Math.Min(w-fw-132,Math.Max(116,Measure(reset,14,true)+22));
        int buttons=rw+fw+132;
        bool lower=w<buttons+Math.Max(Measure(title,15,true),Measure(help,13))+24;
        int fieldH=InputHeight,textH=PairHeight(RowHeight(64));
        int h=lower?textH+fieldH+12:textH;
        int col=lower?w:w-buttons-12;
        Box(R(x-Inset(),y,w+2*Inset(),h),10,c.card,c.line);
        TextPair(R(x,y,col,textH),title,help);
        int z=x+w-buttons,row=y+(lower?textH:(h-fieldH)/2);
        Command("scale-reset",R(z,row,rw,fieldH),null,reset,()=>SetLookScale(100));
        void Step(int left,bool up){
            var r=R(left,row,34,fieldH);
            Button(up?"scale-plus":"scale-minus",r,T(up?"Увеличить масштаб":"Уменьшить масштаб"),
                ()=>SetLookScale(Value("Scale",100)+(up?5:-5)),c.button,c.line,up?n<200:n>75);
            Label(up?"+":"−",r,18,(up?n<200:n>75)?c.ink:c.sub,false,1);
        }
        z+=rw+10;
        Step(z,false);
        var field=R(z+40,row,fw,fieldH);
        Button("scale",field,title+" · "+n+"%",()=>EditNumber("scale",new RangeValue{Key="Scale",Name="Масштаб интерфейса",
            Low=75,High=200,Current=Value("Scale",100),Commit=SetLookScale},"%",15),c.field,c.line);
        Label(n+"%",field,15,c.ink,true,1);
        Step(field.Right+6,true);
        var menu=R(field.Right+46,row,36,fieldH);
        Button("scale-presets",menu,T("Варианты масштаба"),ZoomPresets,c.button,c.line);
        Arrow(menu.X+menu.Width/2,menu.Y+menu.Height/2);
        return y+h;
    }
 }
}
