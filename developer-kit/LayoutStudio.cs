using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows.Forms;
using ShareYPreview;

internal sealed partial class LayoutStudio : Form {
    internal static readonly Color Paper=Hex(0x16171E),Surface=Hex(0x20212A),Raised=Hex(0x292B39),
        Ink=Hex(0xF5F5FC),Soft=Hex(0xB2B6CA),Rule=Hex(0x373946),Accent=Hex(0xB7B4FF),
        Active=Hex(0x32334C),Muted=Hex(0x888CA0),Deep=Hex(0x111218);
    internal static Color Hex(int v){return Color.FromArgb(255,(v>>16)&255,(v>>8)&255,v&255);}
    private readonly StudioDocument doc=new StudioDocument();
    private readonly RowList rows=new RowList();
    private readonly View preview=new View();
    private readonly StudioButton open,save,earlier,later,edit,remove,undo,redo,reset,dense;
    private readonly StudioButton[] tabs=new StudioButton[3],frames=new StudioButton[3];
    private readonly string[] names={"Команды","Меню","Настройки"};
    private readonly int[] positions=new int[3];
    private Font heading,small,regular,strong;
    [DllImport("user32.dll")] private static extern int GetDpiForWindow(IntPtr hwnd);
    private void ScaleFonts(int value){
        Font oldHeading=heading,oldSmall=small,oldRegular=regular,oldStrong=strong;
        dpi=Math.Max(96,value);
        heading=new Font("Segoe UI",P(20),FontStyle.Bold,GraphicsUnit.Pixel);
        small=new Font("Segoe UI",P(13),FontStyle.Regular,GraphicsUnit.Pixel);
        regular=new Font("Segoe UI",P(14),FontStyle.Regular,GraphicsUnit.Pixel);
        strong=new Font("Segoe UI",P(14),FontStyle.Bold,GraphicsUnit.Pixel);
        Font=regular;
        if(oldRegular!=null){
            foreach(Control c in Controls)c.Font=c==earlier||c==later?heading:c==save?strong:regular;
            oldHeading.Dispose();oldSmall.Dispose();oldRegular.Dispose();oldStrong.Dispose();
        }
    }
    private int group,split;
    private bool syncing,ready;
    private string message="";
    private ContextMenuStrip popup;
    private readonly ToolTip tips=new ToolTip();
    private int dpi=96;
    private int P(int v){return (int)Math.Round((double)v*dpi/96);}
    private int U(int v){return (int)Math.Round((double)v*96/dpi);}
    private int W {get{return U(ClientSize.Width);}}
    private int H {get{return U(ClientSize.Height);}}
    private Rectangle R(int x,int y,int w,int h){return new Rectangle(P(x),P(y),P(w),P(h));}
    private void Set(Control b,int x,int y,int w,int h){b.Bounds=R(x,y,w,h);}
    private string[] Items(LayoutSpec m){return group==0?m.Quick:group==1?m.Navigation:m.Sections;}
    private int Index {get{return Math.Max(0,rows.SelectedIndex);}}
    private string Selected {get{return Items(doc.Model)[Index];}}
    private sealed class RowList : ListBox {
        [DllImport("uxtheme.dll",CharSet=CharSet.Unicode)] private static extern int SetWindowTheme(IntPtr hwnd,string theme,string classes);
        internal RowList(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.ResizeRedraw|ControlStyles.OptimizedDoubleBuffer,true);}
        protected override void OnHandleCreated(EventArgs e){base.OnHandleCreated(e);SetWindowTheme(Handle,"DarkMode_Explorer",null);}
        protected override void OnPaint(PaintEventArgs e){
            e.Graphics.Clear(Paper);
            for(int i=Math.Max(0,TopIndex);i<Items.Count;i++){
                var box=GetItemRectangle(i);
                if(box.Top>=ClientSize.Height)break;
                box.Width=ClientSize.Width;
                var state=SelectedIndex==i?DrawItemState.Selected:DrawItemState.None;
                base.OnDrawItem(new DrawItemEventArgs(e.Graphics,Font,box,i,state));
            }
        }
        protected override void OnDrawItem(DrawItemEventArgs e){}
        protected override void OnSelectedIndexChanged(EventArgs e){base.OnSelectedIndexChanged(e);Invalidate();}
        protected override void OnGotFocus(EventArgs e){base.OnGotFocus(e);Invalidate();}
        protected override void OnLostFocus(EventArgs e){base.OnLostFocus(e);Invalidate();}
        protected override void WndProc(ref Message msg){
            base.WndProc(ref msg);
            if(msg.Msg==0x115||msg.Msg==0x20a)Invalidate();
        }
    }
    private sealed class StudioButton : Button {
        internal bool Selected,Primary,Quiet;
        private bool hot,pressed;
        internal StudioButton(){
            SetStyle(ControlStyles.UserPaint|ControlStyles.DoubleBuffer|ControlStyles.AllPaintingInWmPaint|ControlStyles.ResizeRedraw,true);
            FlatStyle=FlatStyle.Flat;Cursor=Cursors.Hand;UseMnemonic=false;
        }
        protected override void OnMouseEnter(EventArgs e){hot=true;Invalidate();base.OnMouseEnter(e);}
        protected override void OnMouseLeave(EventArgs e){hot=false;pressed=false;Invalidate();base.OnMouseLeave(e);}
        protected override void OnMouseDown(MouseEventArgs e){pressed=true;Invalidate();base.OnMouseDown(e);}
        protected override void OnMouseUp(MouseEventArgs e){pressed=false;Invalidate();base.OnMouseUp(e);}
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;g.Clear(Parent.BackColor);g.SmoothingMode=SmoothingMode.AntiAlias;
            Color fill=Primary?Accent:Selected?Active:Quiet?Paper:Surface;
            if(Enabled&&hot)fill=Primary?Hex(0xCDCBFF):Raised;
            if(Enabled&&pressed)fill=Primary?Hex(0x9A96F2):Active;
            var area=Rectangle.Inflate(ClientRectangle,-1,-1);
            Rect(g,area,Math.Max(4,Height/5),fill,Focused&&ShowFocusCues?Ink:Selected?Accent:Quiet||Primary?fill:Rule);
            TextRenderer.DrawText(g,Text,Font,area,!Enabled?Muted:Primary?Deep:Selected?Accent:Quiet?Soft:Ink,
                TextFormatFlags.NoPrefix|TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.EndEllipsis);
        }
    }
    private StudioButton ButtonAt(string text,Action go,string hint=""){
        var b=new StudioButton{Text=text,Font=regular,AccessibleName=text};
        if(hint!=""){tips.SetToolTip(b,hint);b.AccessibleDescription=hint;}
        b.Click+=delegate{HandleEdit(go);};Controls.Add(b);return b;
    }
    private LayoutStudio(){
        SuspendLayout();
        ScaleFonts(96);BackColor=Paper;ForeColor=Ink;
        AutoScaleMode=AutoScaleMode.None;StartPosition=FormStartPosition.CenterScreen;
        ShowIcon=false;DoubleBuffered=true;ResizeRedraw=true;
        open=ButtonAt("Открыть…",LoadFile,"Ctrl+O    Раскладка INI или Modules\\active.ini");
        save=ButtonAt("Сохранить как…",SaveFile,"Ctrl+S    Экспортировать только раскладку");
        save.Primary=true;save.Font=strong;
        for(int i=0;i<tabs.Length;i++){int which=i;tabs[i]=ButtonAt(names[i],()=>Switch(which));tabs[i].Quiet=true;}
        rows.AccessibleName="Порядок элементов";
        rows.BackColor=Paper;rows.ForeColor=Ink;rows.BorderStyle=BorderStyle.None;
        rows.IntegralHeight=false;rows.DrawMode=DrawMode.OwnerDrawFixed;rows.DrawItem+=DrawRow;
        rows.SelectedIndexChanged+=delegate{if(!syncing&&rows.SelectedIndex>=0){positions[group]=Index;UpdateButtons();}};
        rows.MouseDoubleClick+=delegate(object s,MouseEventArgs e){if(rows.IndexFromPoint(e.Location)>=0&&edit.Enabled)edit.PerformClick();};
        Controls.Add(rows);
        earlier=ButtonAt("↑",()=>MoveRow(-1),"Вверх    Alt+↑");earlier.AccessibleName="Переместить вверх";
        later=ButtonAt("↓",()=>MoveRow(1),"Вниз    Alt+↓");later.AccessibleName="Переместить вниз";
        earlier.Font=later.Font=heading;
        edit=ButtonAt("Заменить…",EditItem);remove=ButtonAt("Убрать",RemoveItem);
        for(int i=0;i<frames.Length;i++){int frame=i+1;frames[i]=ButtonAt(StudioDocument.Frames[i],()=>Mutate(m=>m.Frame=frame,Index));}
        dense=ButtonAt("Компактное меню",()=>Mutate(m=>m.Dense=!m.Dense,Index));
        undo=ButtonAt("Отменить",()=>Restore(false),"Ctrl+Z");redo=ButtonAt("Повторить",()=>Restore(true),"Ctrl+Y");
        reset=ButtonAt("Сбросить",ResetDraft,"Вернуть исходную раскладку ShareY");
        undo.Quiet=redo.Quiet=reset.Quiet=true;
        preview.Host=this;preview.AccessibleName="Схема интерфейса";Controls.Add(preview);
        ClientSize=new Size(1090,664);
        MinimumSize=SizeFromClientSize(new Size(P(864),P(552)));
        ready=true;Arrange();Populate(0);ResumeLayout(true);
    }
    protected override void OnShown(EventArgs e){
        base.OnShown(e);
        var screen=Screen.FromHandle(Handle).WorkingArea;
        int target=GetDpiForWindow(Handle);
        if(target!=dpi)ScaleFonts(target);
        MinimumSize=SizeFromClientSize(new Size(P(864),P(552)));
        Size desired=SizeFromClientSize(new Size(P(1090),P(664)));
        int width=Math.Min(desired.Width,screen.Width-16),height=Math.Min(desired.Height,screen.Height-16);
        Bounds=new Rectangle(screen.Left+(screen.Width-width)/2,screen.Top+(screen.Height-height)/2,width,height);
        Arrange();rows.Focus();
    }
    protected override void WndProc(ref Message msg){
        bool change=ready&&msg.Msg==0x02E0;
        int requested=change?(int)(msg.WParam.ToInt64()&65535):0;
        if(change&&requested!=dpi){
            var area=(Rectangle)Marshal.PtrToStructure(msg.LParam,typeof(Rectangle));
            ScaleFonts(requested);
            MinimumSize=SizeFromClientSize(new Size(P(864),P(552)));
            Bounds=Rectangle.FromLTRB(area.X,area.Y,area.Width,area.Height);
            Arrange();msg.Result=IntPtr.Zero;return;
        }
        base.WndProc(ref msg);
    }
    protected override void OnResize(EventArgs e){base.OnResize(e);if(ready)Arrange();}
    private void Arrange(){
        if(!ready||WindowState==FormWindowState.Minimized||W<400||H<300)return;
        SuspendLayout();int w=W,h=H;
        split=Math.Min(425,Math.Max(352,(int)(w*.38)));
        Set(save,w-178,18,152,39);Set(open,w-307,18,118,39);
        int span=(split-48)/3;
        for(int i=0;i<3;i++)Set(tabs[i],22+span*i,98,span-3,37);
        Set(rows,26,199,split-52,h-335);
        rows.ItemHeight=P(group==2?37:h<610?43:52);
        Set(earlier,24,h-120,40,38);Set(later,68,h-120,40,38);
        Set(edit,117,h-120,split-(group==1?230:141),38);
        Set(remove,split-110,h-120,86,38);
        Set(undo,20,h-51,97,34);Set(redo,118,h-51,105,34);Set(reset,split-129,h-51,110,34);
        int left=split+28,right=w-28,ww=right-left;
        for(int i=0;i<3;i++)Set(frames[i],left+60*i,h-122,56,38);
        Set(dense,right-194,h-122,194,38);
        Set(preview,left,140,ww,h-305);preview.Invalidate();
        ResumeLayout(false);Invalidate();
    }
    protected override void OnPaint(PaintEventArgs e){
        base.OnPaint(e);
        if(!ready)return;
        Graphics g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
        using(var line=new Pen(Rule)){
            g.DrawLine(line,0,P(75),ClientSize.Width,P(75));
            g.DrawLine(line,P(split),P(75),P(split),ClientSize.Height);
            g.DrawLine(line,0,P(H-61),ClientSize.Width,P(H-61));
        }
        for(int i=2;i>=0;i--){
            var area=R(26+4*i,23+5*i,25,18);
            Rect(g,area,P(4),i==0?Accent:Active,Accent);
        }
        Label(g,"Редактор раскладки",heading,Ink,R(74,12,334,48));
        if(W>930)Label(g,"ShareY",regular,Soft,R(310,16,99,42));
        string info=group==0?"Четыре кнопки на экране захвата":group==1?"Основные разделы и до двух модулей":"Скрытые пункты доступны через Ctrl+K";
        Label(g,info,small,Soft,R(26,148,split-47,32));
        Label(g,"Предпросмотр",strong,Ink,R(split+28,93,199,38));
        Label(g,doc.Name+(doc.Changed?"  •":""),small,Soft,R(split+207,93,W-split-236,38),true);
        Label(g,"Вариант окна",small,Soft,R(split+28,H-154,186,27));
        string state=message;
        if(state=="")state=doc.Missing.Length>0?"Проверьте наличие модулей   "+string.Join(", ",doc.Missing):"В файл INI попадёт только раскладка. Профиль ShareY сохранится.";
        Label(g,state,small,doc.Missing.Length>0?Hex(0xF2C78C):Soft,R(split+28,H-56,W-split-52,49));
    }
    private static void RowTitle(Graphics g,string text,Font face,Color color,Rectangle area,bool right=false){
        using(var format=new StringFormat{LineAlignment=StringAlignment.Center,Alignment=right?StringAlignment.Far:StringAlignment.Near,
            FormatFlags=StringFormatFlags.NoWrap,Trimming=StringTrimming.EllipsisCharacter})
        using(var b=new SolidBrush(color))g.DrawString(text,face,b,area,format);
    }
    private void DrawRow(object sender,DrawItemEventArgs e){
        if(e.Index<0||syncing||e.Index>=Items(doc.Model).Length)return;
        var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;
        var box=e.Bounds;
        using(var bg=new SolidBrush(Paper))g.FillRectangle(bg,box);
        box.Inflate(-1,-P(2));
        bool current=(e.State&DrawItemState.Selected)!=0;
        string id=Items(doc.Model)[e.Index],key=LayoutSpec.Key(id);
        bool hidden=id!=key;
        bool external=doc.Tools.ContainsKey(key);
        Rect(g,box,P(8),current?Active:Surface,current&&rows.Focused?Accent:current?Hex(0x64668C):Surface);
        int tail=hidden||external||key=="settings"?P(82):P(14);
        RowTitle(g,(e.Index+1).ToString("00"),small,current?Accent:Muted,new Rectangle(box.X+P(11),box.Y,P(30),box.Height));
        RowTitle(g,doc.Caption(key,group==0),current?strong:regular,hidden?Muted:Ink,
              new Rectangle(box.X+P(45),box.Y,box.Width-P(45)-tail,box.Height));
        if(tail>P(14))RowTitle(g,hidden?"скрыт":external?"модуль":"всегда",small,hidden?Muted:Soft,
              new Rectangle(box.Right-tail,box.Y,tail-P(11),box.Height),true);
    }
    private void Populate(int selected){
        syncing=true;rows.BeginUpdate();
        try{
            rows.Items.Clear();
            foreach(var id in Items(doc.Model)){
                rows.Items.Add(doc.Caption(id,group==0)+(LayoutSpec.Key(id)==id?"":" (скрыт)"));
            }
            positions[group]=rows.SelectedIndex=Math.Min(rows.Items.Count-1,Math.Max(0,selected));
        }finally{syncing=false;rows.EndUpdate();}
        UpdateButtons();rows.Invalidate();
    }
    private void UpdateButtons(){
        int i=Index;string current=Selected;var m=doc.Model;
        earlier.Enabled=i>0;later.Enabled=i<Items(m).Length-1;
        remove.Visible=group==1;remove.Enabled=doc.Tools.ContainsKey(current);
        edit.Enabled=group==0||group==1&&m.Navigation.Length<6&&doc.Tools.Keys.Except(m.Navigation).Any()||group==2&&current!="settings";
        edit.Text=group==0?"Заменить команду…":group==1?"Добавить…":LayoutSpec.Key(current)==current?"Скрыть пункт":"Показать пункт";
        edit.AccessibleName=edit.Text;
        tips.SetToolTip(edit,group==1?"Откройте Modules\\active.ini с подключёнными модулями. Можно добавить до двух.":"Enter");
        for(int k=0;k<3;k++){
            tabs[k].Selected=group==k;tabs[k].Invalidate();
            frames[k].Selected=m.Frame==k+1;frames[k].Invalidate();
        }
        dense.Selected=m.Dense;dense.Text=m.Dense?"✓  Компактное меню":"Компактное меню";dense.Invalidate();
        undo.Enabled=doc.CanUndo;redo.Enabled=doc.CanRedo;
        Text=(doc.Changed?"* ":"")+doc.Name+" — ShareY Layout Studio";
        preview.Invalidate();Invalidate();
    }
    private void Switch(int next){
        if(group==next)return;
        group=next;message="";Arrange();Populate(positions[next]);rows.Focus();
    }
    private void Mutate(Action<LayoutSpec> edit,int index){
        doc.Change(edit);message="";Populate(index);
    }
    private void Restore(bool forward){doc.Restore(forward);message="";Populate(Index);}
    private void MoveRow(int dir){
        int i=Index,j=i+dir;if(j<0||j>=rows.Items.Count)return;
        Mutate(m=>{var list=Items(m);string item=list[i];list[i]=list[j];list[j]=item;},j);
        rows.Focus();
    }
    private void RemoveItem(){
        if(group!=1||!doc.Tools.ContainsKey(Selected))return;
        string id=Selected;
        Mutate(m=>m.Navigation=m.Navigation.Where(k=>k!=id).ToArray(),Index);
    }
    private void Choose(string id){
        int i=Index;
        if(group==0)Mutate(m=>m.Quick[i]=id,i);
        else if(group==1)Mutate(m=>m.Navigation=m.Navigation.Concat(new[]{id}).ToArray(),rows.Items.Count);
    }
    private void EditItem(){
        if(!edit.Enabled)return;
        if(group==2){
            string id=Selected;
            int i=Index;
            Mutate(m=>m.Sections[i]=LayoutSpec.Key(id)==id?"-"+id:LayoutSpec.Key(id),i);
            return;
        }
        if(popup!=null)popup.Dispose();
        popup=new ContextMenuStrip{ShowImageMargin=false,Font=regular,AccessibleName="Доступные команды"};
        var available=group==0?StudioDocument.Actions.Keys.Concat(doc.Tools.Keys):doc.Tools.Keys.AsEnumerable();
        foreach(string name in available.Except(Items(doc.Model))){
            string id=name;
            string title=doc.Caption(id,group==0)+(doc.Tools.ContainsKey(id)?"   ·   "+id:"");
            popup.Items.Add(title.Replace("&","&&"),null,delegate{HandleEdit(()=>Choose(id));});
        }
        popup.Show(edit,new Point(0,edit.Height));
    }
    private void ResetDraft(){
        Mutate(m=>{
            m.Quick=LayoutSpec.DefaultQuick;m.Navigation=LayoutSpec.DefaultNav;m.Sections=LayoutSpec.DefaultSections;
            m.Frame=1;m.Dense=false;
        },0);
    }
    private bool CanDiscard(){
        return !doc.Changed||MessageBox.Show(this,"В раскладке есть несохранённые изменения. Отбросить их?",
            "Редактор раскладки",MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)==DialogResult.Yes;
    }
    private void LoadFile(){
        using(var dialog=new OpenFileDialog{Filter="Раскладки и active.ini (*.ini)|*.ini",Multiselect=false,CheckFileExists=true,
            RestoreDirectory=true,Title="Открыть раскладку или Modules\\active.ini"}){
            if(dialog.ShowDialog(this)!=DialogResult.OK||!CanDiscard())return;
            doc.Open(dialog.FileName);
            Array.Clear(positions,0,positions.Length);message="";Populate(0);
        }
    }
    private void SaveFile(){
        using(var dialog=new SaveFileDialog{Filter="Раскладка (*.ini)|*.ini",DefaultExt="ini",AddExtension=true,
            FileName=doc.Name.EndsWith(".ini")&&!doc.Name.Equals("active.ini",StringComparison.OrdinalIgnoreCase)?doc.Name:"layout.ini",
            OverwritePrompt=true,RestoreDirectory=true,Title="Экспортировать раскладку за пределы ShareY"}){
            if(dialog.ShowDialog(this)!=DialogResult.OK)return;
            doc.Save(dialog.FileName);
            message="Сохранено   "+doc.Name+"     ·     Команда установки   apply-layout";UpdateButtons();
        }
    }
    private void HandleEdit(Action editAction){
        try{editAction();}
        catch(Exception error){
            string reason=error is InvalidDataException||error is ArgumentException||error is FormatException?
                "Проверьте разделы, команды, формат и путь к файлу. Раскладка не изменена.":error.Message;
            if(error is InvalidDataException&&error.Message!="Invalid ShareY layout"&&error.Message.Any(ch=>ch>='А'&&ch<='я'))reason=error.Message;
            MessageBox.Show(this,reason,"Не удалось изменить раскладку",MessageBoxButtons.OK,MessageBoxIcon.Warning);
        }
    }
    protected override bool ProcessCmdKey(ref Message msg,Keys k){
        if(popup!=null&&popup.Visible)return base.ProcessCmdKey(ref msg,k);
        if(k==(Keys.Control|Keys.S))save.PerformClick();
        else if(k==(Keys.Control|Keys.O))open.PerformClick();
        else if(k==(Keys.Control|Keys.Z))undo.PerformClick();
        else if(k==(Keys.Control|Keys.Y))redo.PerformClick();
        else if(k==(Keys.Alt|Keys.Up))earlier.PerformClick();
        else if(k==(Keys.Alt|Keys.Down))later.PerformClick();
        else if(k==(Keys.Control|Keys.Tab))Switch((group+1)%3);
        else if(k==(Keys.Control|Keys.Shift|Keys.Tab))Switch((group+2)%3);
        else if(rows.Focused&&(k==Keys.Enter||k==Keys.Space))edit.PerformClick();
        else if(rows.Focused&&k==Keys.Delete&&group==1)remove.PerformClick();
        else return base.ProcessCmdKey(ref msg,k);
        return true;
    }
    protected override void OnFormClosing(FormClosingEventArgs e){
#if STUDIO_TEST
        if(lab!=null){base.OnFormClosing(e);return;}
#endif
        if(e.CloseReason==CloseReason.UserClosing&&!CanDiscard())e.Cancel=true;
        base.OnFormClosing(e);
    }
    protected override void Dispose(bool disposing){
        if(disposing&&ready){
            ready=false;
            if(popup!=null)popup.Dispose();
            tips.Dispose();heading.Dispose();regular.Dispose();strong.Dispose();small.Dispose();
        }
        base.Dispose(disposing);
    }
    [DllImport("kernel32.dll")] private static extern bool SetDefaultDllDirectories(uint flags);
    [STAThread] private static int Main(string[] args){
        SetDefaultDllDirectories(0x1000);
        Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        using(var window=new LayoutStudio()){
#if STUDIO_TEST
            if(args.Length!=2||args[0]!="--test")return 2;
            window.lab=Path.GetFullPath(args[1]);window.ShowInTaskbar=false;window.Opacity=0;
            window.Shown+=delegate{window.BeginInvoke(new Action(window.RunChecks));};
#endif
            Application.Run(window);
        }
        return Environment.ExitCode;
    }
#if STUDIO_TEST
    private string lab;
    protected override bool ShowWithoutActivation {get{return true;}}
    [DllImport("user32.dll")] private static extern bool PrintWindow(IntPtr w,IntPtr dc,uint flags);
    private void RunChecks(){
        string log=Path.Combine(lab,"steps.txt");var utf8=new System.Text.UTF8Encoding(false,true);
        Action<string> note=s=>File.AppendAllText(log,s+"\n",utf8);
        Action<bool,string> check=(ok,what)=>{if(!ok)throw new InvalidOperationException(what);note("OK "+what);};
        Action<string> snap=name=>{
            Refresh();rows.Refresh();preview.Refresh();
            foreach(Control c in Controls)if(c.Visible&&!ClientRectangle.Contains(c.Bounds))throw new Exception(c.Text+" "+c.Bounds);
            using(var image=new Bitmap(ClientSize.Width,ClientSize.Height))
            using(var g=Graphics.FromImage(image)){
                IntPtr dc=g.GetHdc();bool ok;
                try{ok=PrintWindow(Handle,dc,3);}finally{g.ReleaseHdc(dc);}
                check(ok&&GetDpiForWindow(Handle)==dpi,name+" "+image.Width+"x"+image.Height+" "+dpi+" dpi");
                image.Save(Path.Combine(lab,name+".png"),System.Drawing.Imaging.ImageFormat.Png);
                for(int i=rows.TopIndex;i<rows.Items.Count;i++){
                    var bound=rows.GetItemRectangle(i);
                    if(bound.Bottom>rows.ClientSize.Height)break;
                    int lit=0;
                    for(int y=rows.Top+bound.Top+P(4);y<rows.Top+bound.Bottom-P(4);y++)
                        for(int x=rows.Left+P(48);x<rows.Left+P(158);x++)
                            if(image.GetPixel(x,y).R>115)lit++;
                    check(lit>6,"row "+i+" has painted label");
                }
            }
        };
        Func<Action,bool> rejects=action=>{
            try{action();return false;}
            catch(InvalidDataException){return true;}
            catch(ArgumentException){return true;}
        };
        try{
            var original=StudioDocument.Encode(doc.Model);
            snap("studio-quick");
            later.PerformClick();
            check(doc.Model.Quick[1]=="annotate"&&doc.Changed,"order");
            undo.PerformClick();check(!doc.Changed,"undo");
            redo.PerformClick();Choose("pdf");frames[2].PerformClick();dense.PerformClick();
            check(doc.Model.Quick[1]=="pdf"&&doc.Model.Frame==3&&doc.Model.Dense,"replace, frame and density");
            Switch(2);rows.SelectedIndex=0;check(!edit.Enabled,"fixed Settings stays visible");
            rows.SelectedIndex=1;edit.PerformClick();later.PerformClick();
            check(doc.Model.Sections[2]=="-region","hide section, move");
            snap("studio-sections");
            string path=Path.Combine(lab,"saved.ini");doc.Save(path);
            check(!doc.Changed&&File.ReadAllText(path)==StudioDocument.Encode(doc.Model),"UTF-8 layout only");
            reset.PerformClick();check(StudioDocument.Encode(doc.Model)==original,"factory reset");
            doc.Open(path);Populate(2);doc.Save(path);
            check(doc.Model.Quick[1]=="pdf"&&doc.Model.Sections[2]=="-region","read and replace preset");
            var before=StudioDocument.Encode(doc.Model);
            string invalid=Path.Combine(lab,"other.ini");
            foreach(var bad in new[]{"[layout]\napi=2\npath=tool.exe","[layout]\napi=2\nsections=-settings",
                                      "[layout]\napi=2\nquick=tool.../other,repeat,qr,part","[layout]\napi=2\n[tool.fake]\nicon=window",
                                      "[layout]\napi=2\napi=2","[layout]\napi=2\n"+new string('x',65536)}){
                File.WriteAllText(invalid,bad,utf8);
                check(rejects(()=>doc.Open(invalid))&&rejects(()=>doc.Save(invalid))&&File.ReadAllText(invalid)==bad&&
                    before==StudioDocument.Encode(doc.Model),"malformed input and unrelated file protected");
            }
            string app=Path.Combine(lab,"App"),active=Path.Combine(lab,"active.ini");
            Directory.CreateDirectory(app);
            foreach(string marker in new[]{"ShareY.exe","ShareY Preview.exe"}){
                string host=Path.Combine(app,marker);
                File.WriteAllText(host,"test marker",utf8);
                check(rejects(()=>doc.Save(active))&&rejects(()=>doc.Save(Path.Combine(app,"unsafe.ini"))),"active.ini and "+marker+" excluded");
                File.Delete(host);
            }
            File.WriteAllText(active,"[layout]\napi=1\n[tool.text-stats]\nen=Text statistics\nru=Статистика текста\nversion=1.0.0\nsha256="+new string('0',64),utf8);
            doc.Open(active);Switch(1);Populate(0);
            check(doc.Model.Frame==1&&doc.Tools.Count==1&&edit.Enabled,"read legacy host metadata without a binary");
            Choose("tool.text-stats");earlier.PerformClick();frames[1].PerformClick();
            check(Selected=="tool.text-stats"&&doc.Model.Navigation.Length==5,"add optional command");
            snap("studio-menu");
            string local=Path.Combine(lab,"module.ini");doc.Save(local);
            var openPreset=new StudioDocument();openPreset.Open(local);
            check(openPreset.Missing.Length==1&&!File.ReadAllText(local).Contains("sha256"),"portable preset preserves references only");
            remove.PerformClick();check(doc.Model.Navigation.Length==4&&doc.Tools.Count==1,"remove from menu only");
            ClientSize=new Size(P(864),P(552));Switch(0);snap("studio-small");
            foreach(var screen in Screen.AllScreens){
                var bounds=screen.WorkingArea;
                Location=new Point(bounds.Left+20,bounds.Top+20);
                int actual=GetDpiForWindow(Handle);
                if(actual!=dpi)throw new Exception("unhandled dpi "+actual+" vs "+dpi);
                ClientSize=new Size(P(1090),P(664));snap("studio-monitor-"+dpi);
            }
            note("DONE");Environment.ExitCode=0;
        }catch(Exception ex){note("FAIL "+ex);Environment.ExitCode=1;}
        finally{Close();}
    }
#endif
}
