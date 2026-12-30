using System;
using System.IO;
using System.Drawing;
using System.Globalization;
using System.Linq;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Windows.Forms;
using System.Threading.Tasks;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private static string ThemeRoot=>Path.Combine(Program.Profile,"Themes");
    private static void ThemeLocation(string file){
        string parent=LocalAsset.Check(Path.GetDirectoryName(file),true);
        if(Path.GetFileName(file).Any(c=>c=='/'||c==':'||c=='\\')||file.Length>=260||
           !Path.GetExtension(file).Equals(".ini",StringComparison.OrdinalIgnoreCase))throw new InvalidDataException();
        string dir=LocalAsset.FullName(parent),profile=LocalAsset.FullName(Program.Profile);
        if(dir.StartsWith(profile+"\\",StringComparison.OrdinalIgnoreCase)&&
           !dir.Equals(Path.Combine(profile,"Themes"),StringComparison.OrdinalIgnoreCase)||dir.Equals(profile,StringComparison.OrdinalIgnoreCase))
            throw new ApplicationException("Сохраните тему вне папки настроек ShareY.");
        if(File.Exists(file)){
            LocalAsset.Check(file,false);
            if(LocalAsset.FullName(file).Equals(LocalAsset.FullName(Program.Ini),StringComparison.OrdinalIgnoreCase))throw new InvalidDataException();
        }
    }
    private static string[] SavedThemes(){
        if(!Directory.Exists(ThemeRoot))return new string[0];
        LocalAsset.Check(ThemeRoot,true);
        return Directory.EnumerateFiles(ThemeRoot,"*.ini").Where(f=>Path.GetExtension(f).Equals(".ini",StringComparison.OrdinalIgnoreCase)).OrderBy(f=>f,StringComparer.CurrentCultureIgnoreCase).ToArray();
    }
    private async Task<ThemeDocument> ReadTheme(string path,List<string> skipped){
        ThemeLocation(path);
        string raw=ThemeDocument.ReadFile(path);
        var keys=new HashSet<string>((await LookRequest(3)).Split('\n'),StringComparer.Ordinal);
        var input=ThemeDocument.Parse(raw,keys,skipped);
        var result=ThemeDocument.Parse(await LookRequest(1,input.Encode()));
        foreach(string field in new[]{"BodyFontSHA256","HeadingFontSHA256"})
            if(input[field]!=null&&input[field]!=result[field])skipped.Add(field);
        return result;
    }
    private void ImportTheme(string path,bool named=false){
        LookAction(async edit=>{
            var skipped=new List<string>();
            ThemeDocument result;
            try{result=await ReadTheme(path,skipped);}
            catch(InvalidDataException){throw new ApplicationException("Файл оформления повреждён или имеет другой формат. Настройки не изменены.");}
            if(edit!=look||!ready)return;
            if(!named)using(var dialog=LookDialog("Импорт оформления",490,380)){
                void List(int y,string label,IEnumerable<string> keys,int h){
                    var names=keys.ToArray();
                    dialog.Controls.Add(new DesktopLabel{Text=T(label)+"  ·  "+names.Length,Font=Face(15,true),Bounds=dialog.BodyAt(20,y,450,24)});
                    dialog.Controls.Add(new ReadField(c,new TextBox{AccessibleName=T(label),Text=names.Length==0?"—":string.Join(", ",names),
                        BackColor=c.field,ForeColor=c.sub,Font=Face(13)}){
                        Bounds=dialog.BodyAt(20,y+28,450,h)});
                }
                List(18,"Будут применены",result.Keys,134);
                List(195,"Пропущены",skipped,70);
                AcceptLookDialog(dialog,490,380,"Предпросмотр");
                if(dialog.ShowDialog(this)!=DialogResult.OK||edit!=look)return;
            }
            if(named){
                edit.work.UseColors(result);
                edit.activeFile=path;edit.linked=edit.work.Linked;
            }else{
                edit.Set(result);scroll=0;
            }
            ShowLook();
        });
    }
    private void BrowseTheme(){
        using(var d=new OpenFileDialog{Title=T("Импорт оформления"),Filter="ShareY (*.ini)|*.ini",
            DereferenceLinks=false,RestoreDirectory=true,CheckFileExists=true}){
            if(d.ShowDialog(this)==DialogResult.OK)ImportTheme(d.FileName);
        }
    }
    private async Task WriteTheme(Appearance edit,string file,bool replace,ThemeDocument source=null){
        ThemeLocation(file);
        replace=LocalAsset.CheckIniExport(file,true)&&replace;
        // The native codec knows no paths, accounts, language or hotkey fields.
        var doc=ThemeDocument.Parse(await LookRequest(1,(source??edit.work).Encode()));
        if(edit!=look)return;
        if(edit.fontHash!=null){
            doc["BodyFontSHA256"]=doc["HeadingFontSHA256"]=edit.fontHash;
        }
        LocalAsset.WriteText(file,doc.Encode(),replace,true);
    }
    private void ExportTheme(){
        using(var d=new SaveFileDialog{Title=T("Экспорт оформления"),Filter="ShareY (*.ini)|*.ini",
            RestoreDirectory=true,AddExtension=true,DefaultExt="ini",OverwritePrompt=true,DereferenceLinks=false,
            FileName="ShareY-"+themes[Value("Theme")][0]+".ini"}){
            if(d.ShowDialog(this)==DialogResult.OK){
                string file=d.FileName;
                LookAction(async edit=>{await WriteTheme(edit,file,true);Notice(T("Тема сохранена"));});
            }
        }
    }
    private static bool ThemeNameValid(string title){
        if(string.IsNullOrWhiteSpace(title)||title.Length>40||title.EndsWith(".",StringComparison.Ordinal)||
           title.IndexOfAny(Path.GetInvalidFileNameChars())>=0||ReservedDeviceName(title))return false;
        for(int i=0;i<title.Length;i++){
            if(char.IsControl(title[i]))return false;
            if(!char.IsSurrogate(title[i]))continue;
            if(!char.IsSurrogatePair(title,i))return false;
            i++;
        }
        return true;
    }
    private static string ThemeFile(string title,bool copy=false){
        title=title.Trim();
        if(!ThemeNameValid(title))throw new ApplicationException("Выберите другое название темы.");
        Directory.CreateDirectory(ThemeRoot);LocalAsset.Check(ThemeRoot,true);
        string name=Path.Combine(ThemeRoot,title+".ini");
        for(int i=2;copy&&File.Exists(name);i++){
            if(i>9999)throw new IOException();
            var suffix=" ("+i+")";
            int n=Math.Min(40-suffix.Length,title.Length);
            if(char.IsHighSurrogate(title[n-1]))n--;
            name=Path.Combine(ThemeRoot,title.Substring(0,n).TrimEnd()+suffix+".ini");
        }
        ThemeLocation(name);return name;
    }
    private sealed class ThemeConflict : OptionsDialog {
        internal ThemeConflict(Shell owner,string title):base(owner,"Сохранить тему",EditorWidth(owner,
            Math.Max(490,3*(owner.Measure(owner.T("Сохранить копию"),14,false,"action")+24)+2*(owner.Inset(20)+owner.ui.Gap))),160){
            Name="theme-conflict";
            int y=Pad;
            var heading=host.Face(15,true);
            int h=Math.Max(23,host.Unit(heading.Height)+4);
            Controls.Add(new DesktopLabel{Text=title,UseMnemonic=false,AccessibleName=title,Font=heading,
                Tracking=host.desktopText.Tracking,Bounds=BodyAt(Pad,y,Span,h)});
            y+=h+4;
            Block("Такое название уже есть. Можно заменить цвета или создать отдельную копию.",ref y);
            y+=FooterGap;
            int size=(Span-2*Gap)/3;
            var cancel=ButtonAt("Отмена",Pad,y,size);
            var replace=ButtonAt("Заменить",Pad+size+Gap,y,size);
            var copy=ButtonAt("Сохранить копию",width-Pad-size,y,size,primary:true);
            PlaceActions(replace,copy,host.Px(width-Pad),BodyTop+host.Px(y),host.Px(size),host.Px(FieldH),host.Px(Gap));
            cancel.Bounds=R(host.Px(Pad),copy.Top,copy.Width,copy.Height);
            cancel.DialogResult=DialogResult.Cancel;replace.DialogResult=DialogResult.Yes;copy.DialogResult=DialogResult.OK;
            CancelButton=cancel;AcceptButton=copy;FooterRule(cancel);
            FitBody(host.Px(width),host.Px(y+FieldH+Pad));
            Shown+=(s,e)=>copy.Focus();
        }
    }
    private void SaveTheme()=>EditPalette(true);
    private static void DeleteNamedTheme(string file){
        string path=LocalAsset.Check(file,false);
        if(!string.Equals(Path.GetDirectoryName(path),ThemeRoot,StringComparison.OrdinalIgnoreCase))throw new InvalidDataException();
        ThemeLocation(path);File.Delete(path);
    }
    private void RemoveSavedTheme(string file){
        var title=Path.GetFileNameWithoutExtension(file);
        if(!Confirm(this,T("Удалить тему?"),title,T("Удалить")))return;
        DeleteNamedTheme(file);
        if(look.activeFile==file)look.activeFile=null;
        RefreshSavedPalettes();Notice(T("Тема удалена")+" · "+title);
    }
    private void TransferThemeMenu()=>MenuAt("themes-files",
        (T("Импорт INI")+"…",BrowseTheme),(T("Экспорт INI")+"…",ExportTheme));
    // The grid is a preview. Read each file once per visit, outside
    // Paint, and revalidate via the native codec on every actual import.
    private sealed class SavedPalette {
        internal readonly string path,title;
        // A preview needs four colors per side. The complete document is
        // re-read and validated by the native codec on explicit import.
        private static readonly string[] keys={"Theme","Accent","Background","Foreground"};
        private readonly int?[] colors;
        internal SavedPalette(string file){
            path=file;title=Path.GetFileNameWithoutExtension(file);
            try{
                var doc=ThemeDocument.Parse(ThemeDocument.ReadFile(file));
                colors=new int?[keys.Length*2];
                for(int side=1;side<=2;side++){
                    bool other=doc.Get("PaletteSide",side)!=side&&doc.Get("HasOtherPalette")!=0;
                    for(int k=0;k<keys.Length;k++){
                        if(doc.Number(other?"Other"+keys[k]:keys[k],out int value))
                            colors[(side-1)*keys.Length+k]=value;
                    }
                }
            }catch(Exception ex)when(ex is IOException||ex is InvalidDataException||ex is UnauthorizedAccessException||
                ex is ArgumentException||ex is System.Security.SecurityException){colors=null;}
        }
        internal int Value(string key,bool day,int fallback){
            int k=Array.IndexOf(keys,key);
            return colors==null||k<0?fallback:colors[(day?0:keys.Length)+k]??fallback;
        }
        internal bool Matches(ThemeDocument active){
            if(colors==null)return false;
            bool day=active.Get("PaletteSide")==1;
            foreach(string key in keys){
                int primary=active.Get(key,-1),other=active.Get("Other"+key,primary);
                if(primary<0||Value(key,day,-1)!=primary||Value(key,!day,-1)!=other)return false;
            }
            return true;
        }
    }
    private void RefreshSavedPalettes(bool restore=false){
        var current=look;if(current==null)return;
        int request=++current.paletteRequest;
        Guard(async ()=>{
            var saved=await Task.Run(()=>SavedThemes().Select(file=>new SavedPalette(file)).ToArray());
            if(look!=current||current.paletteRequest!=request||closing)return;
            current.saved=saved;
            if(restore&&current.activeFile==null){
                // A factory palette saved without any edits is ambiguous.
                // Match a named palette only when its colors identify it.
                var active=current.work;
                bool custom=new[]{"Accent","Foreground","Background"}.Any(k=>
                    active.Get(k,ThemeDocument.Automatic)!=ThemeDocument.Automatic||
                    active.Get("Other"+k,ThemeDocument.Automatic)!=ThemeDocument.Automatic);
                if(custom){
                    var matches=saved.Where(s=>s.Matches(active)).Take(2).ToArray();
                    if(matches.Length==1)current.activeFile=matches[0].path;
                }
            }
            Invalidate();
        });
    }
    private void SavedPaletteMenu(string anchor,SavedPalette item){
        MenuAt(anchor,("Применить",()=>ImportTheme(item.path,true)),("Удалить из моих тем",()=>RemoveSavedTheme(item.path)));
    }
    private OptionsDialog LookDialog(string title,int w,int h)=>new OptionsDialog(this,title,w,h);
    private DesktopButton AcceptLookDialog(OptionsDialog dialog,int w,int h,string accept){
        int height=FieldHeight,left=Inset(20),gap=RowSpace();
        int bw=dialog.FooterWidth("Отмена",accept);
        var cancel=new DesktopButton(c){DialogResult=DialogResult.Cancel,Text=T("Отмена")};
        var ok=new DesktopButton(c){DialogResult=DialogResult.OK,Text=T(accept),
            BackColor=c.accent,ForeColor=c.onAccent};
        var area=dialog.BodyAt(0,h-left-height,w,height);
        dialog.PlaceActions(cancel,ok,area.Right-Px(left),area.Top,Px(bw),Px(height),Px(gap));
        dialog.FooterRule(cancel);
        dialog.Controls.AddRange(new Control[]{cancel,ok});dialog.CancelButton=cancel;dialog.AcceptButton=ok;
        return ok;
    }
    private static string HexColor(Color col)=>"#"+(col.ToArgb()&0xffffff).ToString("X6",CultureInfo.InvariantCulture);
    private static bool ParseColor(string value,out Color color){
        color=Color.Black;
        string s=value.Trim();
        if(s.StartsWith("#",StringComparison.Ordinal))s=s.Substring(1);
        if(s.Length==3)s=string.Concat(s.Select(ch=>new string(ch,2)));
        if(s.Length!=6||!s.All(Uri.IsHexDigit)||!int.TryParse(s,NumberStyles.AllowHexSpecifier,CultureInfo.InvariantCulture,out int n))return false;
        color=RGB(n);return true;
    }
    private static double Contrast(Color a,Color b){
        double Luminance(Color col){
            double Channel(double n)=>n<=.04045?n/12.92:Math.Pow((n+.055)/1.055,2.4);
            return .2126*Channel(col.R/255d)+.7152*Channel(col.G/255d)+.0722*Channel(col.B/255d);
        }
        double x=Luminance(a),y=Luminance(b);
        return (Math.Max(x,y)+.05)/(Math.Min(x,y)+.05);
    }
    private static Color ReadableInk(Color paper,Color ink){
        if(Contrast(paper,ink)>=4.5)return ink;
        // Pick the closest mix on a straight line towards the more legible endpoint.
        var end=Contrast(paper,Color.White)>Contrast(paper,Color.Black)?Color.White:Color.Black;
        int lo=0,hi=255;
        while(lo+1<hi){
            int mid=(lo+hi)/2;
            if(Contrast(paper,Blend(ink,end,mid/255d))>=4.5)hi=mid;
            else lo=mid;
        }
        return Blend(ink,end,hi/255d);
    }
    // Only the active palette dialog can consume a sampler result. Native
    // action 2002 skips the clipboard and the recent color history.
    private Action<int?> paletteSample;
    private void EndPaletteSample(int? value=null){
        var sink=paletteSample;
        paletteSample=null;
        sink?.Invoke(value);
    }
    private void ColorDialog()=>EditPalette(false);
    private void EditPalette(bool create){
        if(look==null||lookPending||lookSaving||look.before)return;
        var edit=look;
        var trial=edit.work.Copy();trial.Pair(false);
        var baseline=trial.Copy();
        int initialMode=trial.Get("Mode");
        bool initialLight=c.light,day=initialLight;
        string[] titles={"Фон","Текст","Акцент"};
        string[] keys={"Background","Foreground","Accent"};
        int edge=Inset(20),gap=Math.Max(RowSpace(),8),field=FieldHeight;
        int width=496,inside=width-2*edge;
        int group=Math.Max(14,gap+4);
        int top=group+(create?field*2+gap+2*group:0);
        int valueY=top+field+gap;
        int sliders=valueY+field+gap;
        int channelHeight=Math.Max(29,Unit(Face(13).Height)+10);
        int preview=sliders+channelHeight*3+group;
        int sampleHeight=PairHeight(RowHeight(66),16,13);
        int infoY=preview+sampleHeight+gap;
        int footer=infoY+field+2*group;
        int height=footer+field+edge;
        int MeasureButton(string text)=>Unit(TextRenderer.MeasureText(T(text),c.ActionFace??Face(14)).Width);
        using(var sampleArt=Glyph("eyedropper",Px(16)))
        using(var copyArt=(pack==0?SystemSymbol("copy",Px(16)):null)??Glyph("copy",Px(16)))
        using(var dialog=LookDialog(create?"Создать тему":"Своя палитра",width,height)){
            dialog.Name=create?"theme-creator":"palette-editor";
            Rectangle Area(int x,int y,int w,int h)=>dialog.BodyAt(x,y,w,h);
            var cols=new Color[3];var initial=new Color[3];
            var channels=new ColorBar[3];var choices=new DesktopButton[3];
            int active=2;bool changing=false,validSide=false,validCode=true;
            TextBox title=null;
            DialogChoice link=null;
            DesktopButton dark=null,light=null;
            var input=new TextBox{Font=Face(14),MaxLength=7,Name="hex"};
            var hexLabel=new DesktopLabel{Text="HEX",Font=Face(14,true),Bounds=Area(edge,valueY,45,field)};
            var fieldBox=new DesktopField(c,input);
            var copy=new DesktopButton(c){Name="copy-hex",Text=copyArt==null?"HEX":"",Image=copyArt};
            var sample=new DesktopButton(c){Image=sampleArt,Text=T("Пипетка"),Name="sample-color"};
            var demo=new Panel{Bounds=Area(edge,preview,inside,sampleHeight),BackColor=c.paper,AccessibleName=T("Предпросмотр")};
            var info=new DesktopLabel{Name="contrast",Bounds=Area(edge,infoY,inside,field),Font=Face(13),ForeColor=c.sub,Tracking=desktopText.Tracking};
            int fixWidth=Math.Min(inside/2,Math.Max(142,MeasureButton("Подобрать цвет текста")+20));
            var fix=new DesktopButton(c){Text=T("Подобрать цвет текста"),Name="readable"};
            var revert=new DesktopButton(c){Text=T("Вернуть исходные"),Name="original",BackColor=c.paper,ForeColor=c.sub};
            var ok=new DesktopButton(c){Text=T(create?"Создать":"Применить"),DialogResult=DialogResult.OK,
                Name="accept",BackColor=c.accent,ForeColor=c.onAccent};
            var cancel=new DesktopButton(c){Text=T("Отмена"),DialogResult=DialogResult.Cancel,Name="cancel"};
            if(create){
                int nameW=Math.Max(148,Unit(TextRenderer.MeasureText(T("Название темы"),Face(15,true)).Width)+14);
                dialog.Controls.Add(new DesktopLabel{Text=T("Название темы"),Bounds=Area(edge,group,nameW,field),Font=Face(15,true)});
                title=new TextBox{Name="theme-name",AccessibleName=T("Название темы"),Font=Face(14),MaxLength=40};
                dialog.Controls.Add(new DesktopField(c,title){Bounds=Area(edge+nameW,group,inside-nameW,field)});
                int y=group+field+gap;
                int checkWidth=Math.Max(150,Measure(T("Общие цвета"),14)+ui.Int("toggle")+20);
                int tabs=Math.Min(Math.Max(236,2*Math.Max(MeasureButton("Тёмная"),MeasureButton("Светлая"))+48),inside-checkWidth-gap);
                DesktopButton Mode(bool isDay){
                    var button=new DesktopButton(c){Text=T(isDay?"Светлая":"Тёмная"),Name=isDay?"palette-light":"palette-dark",
                        AccessibleRole=AccessibleRole.PageTab};
                    button.Click+=(s,e)=>{
                        if(isDay==day||!ReadSide())return;
                        day=isDay;trial.SwitchMode(initialMode,day);LoadSide();
                    };
                    return button;
                }
                dark=Mode(false);light=Mode(true);
                dialog.Controls.Add(new DialogTabs(c,scale,Area(edge,y,tabs,field),T("Цветовая тема"),dark,light));
                link=new DialogChoice(c){Text=T("Общие цвета"),Checked=edit.linked,Font=Face(14),Name="shared-colors",SwitchAtEnd=true,
                    Bounds=Area(edge+tabs+gap,y,inside-tabs-gap,field)};
                dialog.Controls.Add(link);
                dialog.BodyRule(top-group);
            }
            // Exactly one HEX editor, one eyedropper and one set of channels
            // for the active colour. The name, swatch and keyboard selection
            // identify it even when two colours are identical.
            for(int i=0;i<choices.Length;i++){
                int slot=i,x=edge+i*(inside+gap)/3,end=edge+(i+1)*(inside+gap)/3-gap;
                var cell=new DesktopButton(c){Text=T(titles[i]),AccessibleName=T(titles[i]),Name="swatch-"+keys[i],
                    Bounds=Area(x,top,end-x,field),AccessibleRole=AccessibleRole.PageTab};
                cell.Click+=(s,e)=>SelectColor(slot);
                cell.KeyDown+=(s,e)=>{
                    if(e.KeyCode!=Keys.Left&&e.KeyCode!=Keys.Right)return;
                    SelectColor((slot+(e.KeyCode==Keys.Left?2:1))%3);
                    choices[active].Focus();e.Handled=true;e.SuppressKeyPress=true;
                };
                choices[i]=cell;dialog.Controls.Add(cell);
            }
            int pickWidth=Math.Max(127,MeasureButton("Пипетка")+46);
            int pickLeft=width-edge-pickWidth,copyLeft=pickLeft-gap-field;
            fieldBox.Bounds=Area(edge+50,valueY,copyLeft-gap-edge-50,field);
            hexLabel.Click+=(s,e)=>{input.Focus();input.SelectAll();};
            copy.Bounds=Area(copyLeft,valueY,field,field);sample.Bounds=Area(pickLeft,valueY,pickWidth,field);
            dialog.Controls.AddRange(new Control[]{hexLabel,fieldBox,copy,sample});
            for(int i=0;i<channels.Length;i++){
                int slot=i;
                channels[i]=new ColorBar(c,Face(13),i,n=>input.Text=HexColor(channels[slot].With(n))){
                    Bounds=Area(edge,sliders+i*channelHeight,inside,channelHeight)};
                dialog.Controls.Add(channels[i]);
            }
            fix.Bounds=Area(width-edge-fixWidth,infoY,fixWidth,field);
            int bwAction=dialog.FooterWidth("Отмена",create?"Создать":"Применить");
            bwAction=Math.Min((inside-126-gap*2)/2,bwAction);
            dialog.PlaceActions(cancel,ok,dialog.ClientSize.Width-Px(edge),Area(0,footer,0,0).Y,Px(bwAction),Px(field),Px(gap));
            int available=inside-2*(gap+bwAction);
            if(MeasureButton("Вернуть исходные")+16>available)revert.Text=T("Сбросить");
            revert.Bounds=Area(edge-6,footer,Math.Min(available,MeasureButton(revert.Text)+16),field);
            revert.AccessibleName=T("Вернуть исходные");
            dialog.Controls.AddRange(new Control[]{demo,info,fix,revert,cancel,ok});
            dialog.CancelButton=cancel;dialog.AcceptButton=ok;dialog.FooterRule(cancel);
            void SelectColor(int index){
                if(!validCode&&!changing){input.Focus();input.SelectAll();return;}
                active=index;changing=true;
                input.AccessibleName=T(titles[active])+" · HEX";
                sample.AccessibleName=T("Выбрать цвет с экрана")+" · "+T(titles[active]);
                copy.AccessibleName=T("Скопировать HEX")+" · "+T(titles[active]);
                input.Text=HexColor(cols[active]);changing=false;UpdateDemo();
            }
            void UpdateDemo(){
                if(changing)return;
                validCode=ParseColor(input.Text,out var col);
                if(validCode)cols[active]=col;
                input.ForeColor=validCode?c.ink:RGB(0xe36f73);
                copy.Enabled=validCode;
                for(int i=0;i<3;i++){
                    var button=choices[i];
                    button.Selected=i==active;button.ColorDot=cols[i];
                    button.BackColor=i==active?c.active:c.button;button.ForeColor=i==active?c.ink:c.sub;
                    button.AccessibleDescription=HexColor(cols[i]);button.Invalidate();
                }
                foreach(var channel in channels)channel.ShowColor(T(titles[active]),cols[active],validCode);
                demo.Invalidate();
                double ratio=Contrast(cols[0],cols[1]);validSide=validCode&&ratio>=2;
                bool named=!create||ThemeNameValid(title.Text.Trim());
                bool problem=create&&!named&&title.TextLength>0;
                fix.Enabled=fix.Visible=validCode&&!problem&&ratio<4.5;
                info.Width=Area(edge,infoY,inside-(fix.Enabled?fixWidth+gap:0),field).Width;
                info.Text=!validCode?T("Введите HEX в виде #ABC или #AABBCC."):
                    problem?T("Выберите другое название темы."):
                    (ratio<4.5?T("Слабый контраст"):T("Контраст текста"))+"  "+ratio.ToString("0.00")+" ∶ 1";
                info.ForeColor=(!validCode||problem||ratio<4.5)?c.accent:c.sub;
                info.AccessibleDescription=ratio<4.5?T("Слабый контраст"):"";
                revert.Enabled=!validCode||!initial.SequenceEqual(cols)||create&&
                    (link.Checked!=edit.linked||keys.Any(k=>trial.Get(k)!=baseline.Get(k)||trial.Get("Other"+k)!=baseline.Get("Other"+k)));
                ok.Enabled=named&&validSide;
                if(create){
                    dark.Enabled=light.Enabled=validSide;
                    dark.BackColor=day?c.frame:c.active;light.BackColor=day?c.active:c.frame;
                    dark.ForeColor=day?c.sub:c.ink;light.ForeColor=day?c.ink:c.sub;
                }
            }
            void LoadSide(){
                changing=true;
                baseline.SwitchMode(initialMode,day);
                for(int i=0;i<3;i++){
                    int value=trial.Get(keys[i],ThemeDocument.Automatic);
                    initial[i]=cols[i]=value==ThemeDocument.Automatic?
                        ColorTranslator.FromHtml(themes[trial.Get("Theme",14)][1+i+(day?3:0)]):ColorTranslator.FromWin32(value);
                }
                SelectColor(active);
            }
            bool ReadSide(){
                if(!validSide)return false;
                // Preserve automatic channels when only the accent changes.
                for(int i=0;i<3;i++)if(initial[i].ToArgb()!=cols[i].ToArgb())
                    trial.Set(keys[i],ColorTranslator.ToWin32(cols[i]));
                trial.Pair(create?link.Checked:edit.linked);return true;
            }
            sample.Click+=async (sender,e)=>{
                if(paletteSample!=null)return;
                sample.Enabled=false;int slot=active;
                paletteSample=value=>{
                    if(dialog.IsDisposed||!dialog.Visible)return;
                    sample.Enabled=true;
                    if(value.HasValue&&active==slot)input.Text=HexColor(ColorTranslator.FromWin32(value.Value));
                    input.Focus();input.SelectAll();
                };
                try{await RunCommand(2002,"");}
                catch(Exception ex){EndPaletteSample();info.Text=T(ex.Message);}
            };
            copy.Click+=(sender,e)=>{
                if(!ParseColor(input.Text,out var color))return;
                var text=HexColor(color);
                try{
#if PREVIEW_TEST
                    if(Program.Quiet)lastCopyTest=text;
                    else
#endif
                    Clipboard.SetDataObject(text,true,4,35);
                    if(validSide&&Contrast(cols[0],cols[1])>=4.5&&(!create||ThemeNameValid(title.Text.Trim())))info.Text=T("Скопировано")+"   "+text;
                }catch(ExternalException){info.Text=T("Буфер обмена занят");}
            };
            demo.Paint+=(s,e)=>{
                var g=e.Graphics;g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
                using(var shape=Rounded(demo.ClientRectangle,ui.ControlRadius(scale)))
                using(var fill=new SolidBrush(cols[0]))
                using(var stroke=c.OutlinePen(c.line,baseScale)){
                    g.FillPath(fill,shape);if(stroke!=null)g.DrawPath(stroke,shape);
                }
                int side=Px(10),mid=(demo.Height-side)/2;
                using(var swatch=new SolidBrush(cols[2]))g.FillEllipse(swatch,Px(14),mid,side,side);
                PrintPair(desktopText,g,R(Px(34),0,demo.Width-Px(46),demo.Height),T("Галерея"),
                    T("Снимок экрана")+"  ·  1920 × 1080  ·  PNG",Face(16,true),Face(13),cols[1],Blend(cols[1],cols[0],.28),scale,LineGap);
            };
            input.TextChanged+=(s,e)=>UpdateDemo();
            if(create){
                title.TextChanged+=(s,e)=>UpdateDemo();
                link.CheckedChanged+=(s,e)=>UpdateDemo();
            }
            fix.Click+=(s,e)=>{
                cols[1]=ReadableInk(cols[0],cols[1]);SelectColor(1);
            };
            revert.Click+=(s,e)=>{
                changing=true;
                trial=baseline.Copy();
                if(create)link.Checked=edit.linked;
                LoadSide();
            };
            LoadSide();
            dialog.Shown+=(s,e)=>{if(create)title.Focus();else choices[active].Focus();};
            string file=null;bool replace=false;
            if(create){
                ok.DialogResult=DialogResult.None;
                ok.Click+=(s,e)=>{
                    if(!ok.Enabled)return;
                    try{
                        string requested=title.Text.Trim();
                        file=ThemeFile(requested);replace=false;
                        if(File.Exists(file))using(var choice=new ThemeConflict(this,requested)){
                            switch(choice.ShowDialog(dialog)){
                                case DialogResult.Yes:replace=true;break;
                                case DialogResult.OK:file=ThemeFile(requested,true);break;
                                default:return;
                            }
                        }
                        dialog.DialogResult=DialogResult.OK;
                    }catch(Exception){info.Text=T("Выберите другое название темы.");}
                };
            }
            try{
                if(dialog.ShowDialog(this)!=DialogResult.OK||!ok.Enabled||look!=edit||closing||!ReadSide())return;
            }finally{paletteSample=null;}
            trial.SwitchMode(initialMode,initialMode==0?SystemDay:initialLight);
            bool shared=create?link.Checked:edit.linked;
            void Preview(){
                edit.work=trial;
                edit.activeFile=file;
                edit.linked=shared;
                ShowLook();
            }
            if(!create){Preview();return;}
            LookAction(async current=>{
                await WriteTheme(current,file,replace,trial);
                if(current!=look||closing)return;
                Preview();
                RefreshSavedPalettes();
                Notice(T("Тема сохранена")+" · "+Path.GetFileNameWithoutExtension(file));
            });
        }
    }
 }
}
