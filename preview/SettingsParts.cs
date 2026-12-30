using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private sealed class DialogParagraph:Label {
        protected override void OnPaint(PaintEventArgs e){
            if(string.IsNullOrEmpty(Text))return;
            var h=TextRenderer.MeasureText(e.Graphics,Text,Font,new Size(Width,32767),paragraphStyle).Height;
            TextRenderer.DrawText(e.Graphics,Text,Font,R(0,Math.Max(0,(Height-h)/2),Width,h),ForeColor,
                paragraphStyle|TextFormatFlags.PreserveGraphicsClipping);
        }
    }
    // Dialog-local controls. No window, fonts, bitmaps or input sinks are
    // allocated until the corresponding setting is opened.
    private partial class OptionsDialog : Form {
        protected readonly Shell host;
        protected readonly Palette palette;
        protected readonly int width;
        protected string L(string value)=>host.T(value);
        protected Rectangle At(int x,int y,int w,int h)=>host.D(R(x,y,w,h));
        internal Rectangle BodyAt(int x,int y,int w,int h){
            var r=At(x,y,w,h);r.Offset(0,BodyTop);return r;
        }
        protected int Pad=>host.Inset(20);
        protected int Gap=>host.ui.Gap;
        protected int FieldH=>host.FieldHeight;
        protected const int FooterGap=30;
        protected int Span=>width-2*Pad;
        protected int CheckH=>Math.Max(FieldH-6,host.Unit(Font.Height)+8);
        protected static int EditorWidth(Shell owner,int preferred){
            int limit=Math.Max(320,owner.Unit(owner.ClientSize.Width)-24);
            double fontScale=Math.Max(owner.Face(14).Size,owner.Face(14,false,"action").Size)/(14*owner.scale);
            return Math.Min(limit,Math.Max(preferred,(int)Math.Ceiling(preferred*Math.Min(1.4,fontScale))));
        }
        protected int LabelPixels(string text,Font font){
            int extra=host.canvas==null?(int)Math.Ceiling(Math.Max(0,host.desktopText.Tracking)*text.Length):0;
            return host.desktopText.Width(host.canvas,text,font)+extra;
        }
        protected Font EditorFace(string role,int height,int available=0,params string[] names){
            var font=host.Face(14,false,role);
            while(font.Size>8&&(font.Height>height-2||available>0&&names.Any(n=>LabelPixels(L(n),font)>available)))
                font=host.FacePx((int)font.Size-1,host.ui.Weight(role,false));
            return font;
        }
        protected int ActionWidth(string title)=>host.Unit(LabelPixels(L(title),EditorFace("action",host.Px(FieldH))))+24;
        protected int CheckMark=>(int)Math.Ceiling(26*palette.Zoom)+4;
        protected int CheckWidth(string title)=>host.Unit(LabelPixels(L(title),Font)+CheckMark)+4;
        // Reserve the tallest localized status once so validation cannot
        // move the action buttons while a user is typing.
        protected Label Block(string title,ref int y,bool heading=false,params string[] alternatives)=>
            BlockAt(title,ref y,Span,heading,alternatives);
        protected Label BlockAt(string title,ref int y,int span,bool heading,params string[] alternatives){
            var font=host.Face(heading?15:13,heading);
            int available=Math.Max(1,host.Px(span)-4),lines=font.Height;
            foreach(var name in new[]{title}.Concat(alternatives)){
                string text=L(name);
                if(string.IsNullOrEmpty(text)||LabelPixels(text,font)<=available)continue;
                int wrapped=TextRenderer.MeasureText(text,font,new Size(available,32767),paragraphStyle).Height;
                lines=Math.Max(lines,Math.Max(font.Height*2,wrapped));
            }
            int h=Math.Max(heading?22:19,(int)Math.Ceiling(lines/host.scale)+4);
            Label label=lines>font.Height?(Label)new DialogParagraph():new DesktopLabel{Tracking=host.desktopText.Tracking};
            label.UseMnemonic=false;label.Text=L(title);label.Font=font;label.ForeColor=heading?palette.ink:palette.sub;
            label.TextAlign=ContentAlignment.MiddleLeft;label.Bounds=BodyAt(Pad,y,span,h);
            Controls.Add(label);y+=h;return label;
        }
        protected TextBox Input(string name,int y,string text="",int maximum=160,int span=0){
            var bounds=BodyAt(Pad,y,span>0?span:Span,FieldH);
            var edit=new TextBox{Text=text,MaxLength=maximum,BackColor=palette.field,ForeColor=palette.ink,
                AccessibleName=L(name),BorderStyle=BorderStyle.None,Font=EditorFace("body",bounds.Height-2)};
            Controls.Add(new DesktopField(palette,edit){Bounds=bounds});return edit;
        }
        protected CheckBox Check(string name,int x,int y,int w,bool selected,int height=0){
            var check=new DialogChoice(palette){Text=L(name),AccessibleName=L(name),Checked=selected,UseMnemonic=false,
                Bounds=BodyAt(x,y,w,height==0?CheckH:height),BackColor=palette.paper,ForeColor=palette.ink};
            Controls.Add(check);return check;
        }
        protected DesktopButton ButtonAt(string name,int x,int y,int w,Action action=null,bool primary=false){
            var b=new DesktopButton(palette){Text=L(name),AccessibleName=L(name),Bounds=BodyAt(x,y,w,FieldH),UseMnemonic=false,
                Font=EditorFace("action",host.Px(FieldH),host.Px(w)-8,name),DisplayScale=host.scale};
            if(primary){b.BackColor=palette.accent;b.ForeColor=palette.onAccent;}
            if(action!=null)b.Click+=(s,e)=>action();
            Controls.Add(b);return b;
        }
        // Existing prompts pass the top of a nominal 36-unit button row.
        protected DesktopButton ActionButton(string name,int x,int y,int w,Action action=null,bool primary=false)=>
            ButtonAt(name,x,y+(36-FieldH)/2,w,action,primary);
        internal const int MinimumActionWidth=124;
        internal int FooterWidth(params string[] names){
            int needed=MinimumActionWidth;
            foreach(string name in names)needed=Math.Max(needed,ActionWidth(name));
            return Math.Min((Span-Gap)/2,needed);
        }
        protected DesktopButton Footer(int y,string ok="Сохранить",int minWidth=0,bool rule=true){
            int size=Math.Min((Span-Gap)/2,Math.Max(minWidth,FooterWidth("Отмена",ok)));
            var cancel=ButtonAt("Отмена",width-Pad-2*size-Gap,y,size);
            var accept=ButtonAt(ok,width-Pad-size,y,size,primary:true);
            PlaceActions(cancel,accept,host.Px(width-Pad),BodyTop+host.Px(y),host.Px(size),host.Px(FieldH),host.Px(Gap));
            if(rule)FooterRule(cancel);
            cancel.DialogResult=DialogResult.Cancel;accept.DialogResult=DialogResult.OK;
            CancelButton=cancel;AcceptButton=accept;
            FitBody(host.Px(width),host.Px(y+FieldH+Pad));
            return accept;
        }
    }
    private const TextFormatFlags paragraphStyle=TextFormatFlags.WordBreak|TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding;
    private int PageActionWidth(int width,int leading){
        int text=Math.Max(Measure(T("Отмена"),14,false,"action"),Measure(T("Готово"),14,false,"action"));
        return Math.Min(Math.Max(OptionsDialog.MinimumActionWidth,text+24),
            Math.Max(1,(width-leading-2*RowSpace())/2));
    }
    private readonly Dictionary<(string,int,int),int> paragraphSizes=new Dictionary<(string,int,int),int>();
    private int ExplanationHeight(string text,int w,int size=13){
        var key=(text,w,size);
        if(paragraphSizes.TryGetValue(key,out int height))return height;
        height=(int)Math.Ceiling(TextRenderer.MeasureText(canvas,text,Face(size),new Size(Px(w),Px(1000)),paragraphStyle).Height/scale)+3;
        if(paragraphSizes.Count>=256)paragraphSizes.Clear();
        return paragraphSizes[key]=height;
    }
    private int ExplanationText(string text,int x,int y,int w,int size=13){
        int h=ExplanationHeight(text,w,size);
        var r=R(x,y,w,h);
        if(Painting(r))TextRenderer.DrawText(canvas,text,Face(size),D(r),c.sub,paragraphStyle|TextFormatFlags.PreserveGraphicsClipping);
        return h;
    }
    private void SettingsHead(int x,int top,int w,string title,Action back=null){
        int left=wide&&back==null?0:45;
        if(left>0)BackLink(R(x,top+20,35,35),"Назад",back??(()=>Navigate("settings")),top+21,title);
        int reset=ResetButton(x+w,top+20,w-left);
        Heading(x+left,top+21,w-left-reset,title);
    }
    // Use the glyph size, not the Windows line box with its font-specific
    // internal leading. The space slider controls only the gap between lines.
    private static int PairStep(Font title,Font detail,double scale,int lineGap)=>
        (int)Math.Round((title.Size+detail.Size)*.5+(6+lineGap)*scale);
    private static int PairHeight(Font title,Font detail,double scale,int lineGap)=>
        (int)Math.Ceiling(PairStep(title,detail,scale,lineGap)+Math.Max(title.Size,detail.Size)+12*scale);
    private int PairHeight(int minimum,int titleSize=15,int detailSize=13,bool strong=true)=>
        Math.Max(minimum,(int)Math.Ceiling(PairHeight(Face(titleSize,strong),Face(detailSize),scale,LineGap)/scale));
    private static void PrintPair(DesktopText labels,Graphics g,Rectangle bounds,string title,string detail,
        Font titleFont,Font detailFont,Color titleInk,Color detailInk,double scale,int lineGap,int align=0){
        if(bounds.Width<=0||bounds.Height<=0)return;
        int step=PairStep(titleFont,detailFont,scale,lineGap);
        int centre=bounds.Top+bounds.Bottom;
        void Line(string text,Font font,Color ink,int twiceAxis){
            if(string.IsNullOrEmpty(text))return;
            // Keep half-pixel centres even when the two font heights have
            // different parity. Leave room for GDI's optical ink correction.
            int height=font.Height+(int)Math.Ceiling(font.Size*.5)+2;
            height+=(height^twiceAxis)&1;
            var box=R(bounds.Left,(twiceAxis-height)/2,bounds.Width,height);
            if(!labels.Print(g,text,font,box,ink,align,true))
                TextRenderer.DrawText(g,text,font,box,ink,StyleText|(align==1?TextFormatFlags.HorizontalCenter:align==2?TextFormatFlags.Right:TextFormatFlags.Left));
        }
        Line(title,titleFont,titleInk,centre-step);
        Line(detail,detailFont,detailInk,centre+step);
    }
    private void TextPair(Rectangle bounds,string title,string detail,int titleSize=15,int detailSize=13,
        bool strong=true,Color? titleInk=null,Color? detailInk=null,int align=0){
        if(!Painting(bounds)||bounds.Width<=0)return;
#if PREVIEW_TEST
        ReviewText(title,bounds.Width,titleSize,strong);
        ReviewText(detail,bounds.Width,detailSize,false);
#endif
        PrintPair(desktopText,canvas,D(bounds),title,detail,Face(titleSize,strong),Face(detailSize),
            titleInk??c.ink,detailInk??c.sub,scale,LineGap,align);
    }
    private int SettingToggle(string id,string name,string key,int x,int y,int w,string detail=null,int height=62,Action action=null,bool grouped=false){
        bool on=Value(key)!=0;
        if(!grouped)height=RowHeight(height);
        if(detail!=null&&!grouped)height=PairHeight(height);
        var r=R(x,y,w,height);
        Button(id,grouped?Inside(r,2):r,T(name)+" · "+T(on?"Включено":"Выключено"),action??(()=>Apply((key,on?0:1))),
            grouped?(Color?)null:c.card,grouped?(Color?)null:c.line);
        int mid=y+height/2;
        int left=Inset();
        if(detail==null)Label(T(name),R(x+left,mid-15,w-left-75,30),15,c.ink,true);
        else TextPair(R(x+left,y,w-left-71,height),T(name),T(detail));
        Switch(r.Right-54,mid,on);
        return height+(grouped?0:RowSpace());
    }
    // Size the column from the full set of choices. The current value,
    // scrolling and opening advanced options must not move the left edge.
    private int fieldWidth,fieldLanguage;
    private int ChoiceWidth(int width,string extra=null){
        if(fieldWidth==0||fieldLanguage!=language){
            fieldLanguage=language;
            fieldWidth=208;
            void Include(string s){fieldWidth=Math.Max(fieldWidth,Measure(s,14)+42);}
            foreach(string key in VideoFields)
                foreach(int v in VideoChoices(key))Include(VideoLabel(key,v));
            foreach(string name in windowTitles)Include(T(name));
            foreach(string name in new[]{"Быстрый снимок","С разметкой","Открыть разметку","Распознать текст","Свободные"})Include(T(name));
            foreach(string name in packFiles)Include(name??T("Свой набор"));
            foreach(int index in fontChoices)Include(familyNames[index]);
            fieldWidth=(fieldWidth+3)&~3;
        }
        return Math.Min(width/2,extra==null?fieldWidth:Math.Max(fieldWidth,Measure(extra,14)+42));
    }
    private void ChoiceField(string key,int right,int center,int width,string value){
        int h=InputHeight;
        var field=R(right-width,center-h/2,width,h);
#if PREVIEW_TEST
        ReviewChoice(key,field,value);
#endif
        Box(field,8,c.paper,c.line);
        Label(value,R(field.X+11,field.Y,width-37,h),14,c.ink);
        Arrow(right-16,center);
    }
    private int SettingLine(string id,string name,string value,int x,int y,int w,Action action,string icon=null,bool? expanded=null){
        int h=RowHeight(53),left=Inset();
        string title=T(name);
        int tx=x+left+(icon==null?0:20+IconDistance),right=value==""?40:Measure(value,14)+53;
        bool stack=value!=""&&Measure(title,15,true)>x+w-right-tx;
        if(stack)h=PairHeight(RowHeight(64));
        var r=R(x,y,w,h);
        Button(id,r,title+(value==""?"":" · "+value)+(expanded.HasValue?" · "+T(expanded.Value?"Свернуть":"Развернуть"):""),action,c.card,c.line);
        if(icon!=null)IconAt(icon,x+left-1,y+(h-16)/2);
        if(stack)TextPair(R(tx,y,r.Right-tx-40,h),title,value);
        else{
            Label(title,R(tx,y,x+w-right-tx,h),15,c.ink,true);
            if(value!="")Label(value,R(x+w-right,y,right-41,h),14,c.sub,false,2);
        }
        if(expanded.HasValue)Arrow(r.Right-24,r.Y+r.Height/2,expanded.Value);
        else Chevron(r.Right-24,r.Y+r.Height/2,c.sub);
        return h+RowSpace();
    }
    private int SettingTabs(string id,string[] names,int current,int x,int y,int w,Action<int> onClick){
        var track=R(x,y,w,FieldHeight);
        SegmentGroup(track,c.frame);
        for(int i=0;i<names.Length;i++){
            var cell=SegmentRect(track,i,names.Length);int index=i;
            Button(id+"-"+index,cell,T(names[i]),()=>onClick(index),current==i?c.active:(Color?)null,current==i?c.line:(Color?)null,track:track);
            Label(T(names[i]),Inside(cell,2),13,current==i?c.ink:c.sub,current==i,1,"action");
        }
        return track.Bottom+12;
    }
 }
}
