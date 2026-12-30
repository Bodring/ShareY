using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // The engine has no main shell handle. Its prompts are self-contained,
    // but use exactly the same chrome, typefaces, controls and M1 metrics.
    [DllImport("user32.dll")] private static extern bool ReleaseCapture();
    [DllImport("user32.dll",EntryPoint="SendMessageW")]
    private static extern IntPtr SendMessage(IntPtr window,int message,IntPtr w,IntPtr l);

    internal sealed class WorkerDialog : Form {
        private readonly DialogFonts faces=new DialogFonts(true);
        private Palette Colors=>faces.Colors;
        private readonly Panel viewport=new Panel{TabStop=false,TabIndex=0};
        private readonly Panel content=new Panel{TabStop=false};
        private readonly Panel footer=new Panel{TabStop=false,TabIndex=1};
        private readonly DialogScroll scroll;
        private readonly List<DesktopLabel> labels=new List<DesktopLabel>();
        private readonly List<DesktopButton> actions=new List<DesktopButton>();
        private readonly string language;
        private readonly bool series;
        private Rectangle work;
        private DialogHeader header;
        private NumericUpDown page;
        private DesktopField field;
        private string left,right,help;
        private Font title,body,detail,action;
        private int dpi,wheel;
        private bool arranging;
        internal int PageNumber=>decimal.ToInt32(page.Value);

        private static string Local(string lang,string ru,string en,string de,string es,string fr,string zh)=>
            lang switch {"ru"=>ru,"de"=>de,"es"=>es,"fr"=>fr,"zh-CN"=>zh,_=>en};
        private string L(string ru,string en,string de,string es,string fr,string zh)=>Local(language,ru,en,de,es,fr,zh);
        internal static string DocumentTitle(string lang)=>Local(lang,"Выберите документ PDF","Select a PDF document",
            "PDF-Dokument auswählen","Seleccionar un documento PDF","Sélectionner un document PDF","选择 PDF 文档");
        private string Of(long n,long total)=>L($"{n} из {total}",$"{n} of {total}",$"{n} von {total}",
            $"{n} de {total}",$"{n} sur {total}",$"{n} / {total}");
        private int Px(int value)=>(int)Math.Round(value*Colors.Zoom*Colors.Metrics.Density);
        private WorkerDialog(string lang,Rectangle area,bool series){
            language=lang;work=area;this.series=series;
            FormBorderStyle=FormBorderStyle.None;StartPosition=FormStartPosition.Manual;
            ShowInTaskbar=ShowIcon=MaximizeBox=MinimizeBox=false;
            TopMost=series;AutoScaleMode=AutoScaleMode.None;
            SetStyle(ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);
            BackColor=viewport.BackColor=content.BackColor=footer.BackColor=Colors.paper;ForeColor=Colors.ink;
            scroll=new DialogScroll(Colors,ShowOffset){BackColor=Colors.paper};
            viewport.Controls.Add(content);
            Controls.Add(viewport);Controls.Add(scroll);
            CancelButton=Button(L("Отмена","Cancel","Abbrechen","Cancelar","Annuler","取消"),DialogResult.Cancel);
        }
        private DesktopButton Button(string label,DialogResult result){
            var b=new DesktopButton(Colors){Text=label,AccessibleName=label,DialogResult=result,UseMnemonic=false,
                TabIndex=actions.Count+1,CausesValidation=result!=DialogResult.Cancel};
            b.Enter+=(s,e)=>{if(footer.Parent==content)Reveal(footer.Top+b.Top,b.Height);};
            footer.Controls.Add(b);actions.Add(b);return b;
        }
        internal static WorkerDialog Pdf(string lang,uint pages,Rectangle work){
            var d=new WorkerDialog(lang,work,false);
            d.Text=d.L("Открыть PDF","Open PDF","PDF öffnen","Abrir PDF","Ouvrir le PDF","打开 PDF");
            d.left=d.L("Страница","Page","Seite","Página","Page","页码");
            d.right=d.L($"из {pages}",$"of {pages}",$"von {pages}",$"de {pages}",$"sur {pages}",$"/ {pages}");
            d.page=new NumericUpDown{Minimum=1,Maximum=pages,Value=1,TabIndex=0,
                AccessibleName=d.left,AccessibleDescription=d.right};
            d.field=new DesktopField(d.Colors,d.page){TabIndex=0};
            d.field.Enter+=(s,e)=>d.Reveal(d.field.Top,d.field.Height);
            d.content.Controls.Add(d.field);
            d.AcceptButton=d.Button(d.L("Открыть","Open","Öffnen","Abrir","Ouvrir","打开"),DialogResult.OK);
            d.Arrange(work,d.DeviceDpi);return d;
        }
        internal static WorkerDialog Series(string lang,bool scrolling,string next,string hint,int count,int width,int height,int percent,Rectangle work){
            var d=new WorkerDialog(lang,work,true);
            d.Text=scrolling?d.L("Захват с прокруткой","Scrolling capture","Scrollaufnahme","Captura con desplazamiento",
                "Capture avec défilement","滚动截图"):d.L("Несколько областей","Multiple regions","Mehrere Bereiche","Varias regiones",
                "Plusieurs zones","多个区域");
            d.left=d.Of(count,24);
            d.right=$"{width} × {height}   ·   {percent}%";
            d.help=count<24?hint:d.L("Все 24 фрагмента готовы к объединению.","All 24 captures are ready to combine.",
                "Alle 24 Aufnahmen können jetzt zusammengefügt werden.","Ya puedes combinar las 24 capturas.",
                "Les 24 captures sont prêtes à être assemblées.","24 张截图已准备好拼接。");
            d.AccessibleDescription=d.help;
            var finish=d.Button(d.L("Готово","Finish","Fertig","Finalizar","Terminer","完成"),DialogResult.OK);
            d.AcceptButton=count<24?d.Button(next,DialogResult.Yes):finish;
            d.Arrange(work,d.DeviceDpi);return d;
        }
        // Keep the permission check in the process which modifies the host
        // registration. A pipe, redirected input or Enter alone cannot opt in.
        private DesktopButton connectionAction;
        private string previousHost,selectedHost;
        internal static WorkerDialog Connection(string lang,string browser,string previous,string host,bool remove,Rectangle area){
            bool replace=!remove&&previous!=null;
            bool invalid(string path)=>string.IsNullOrEmpty(path)||path.Length>512||
                path.Any(c=>char.IsControl(c)||c>='\u202a'&&c<='\u202e'||c>='\u2066'&&c<='\u2069');
            if(invalid(host)||replace&&invalid(previous))throw new ArgumentException(nameof(host));
            var d=new WorkerDialog(lang,area,false);
            try{
                d.Text="ShareY Render · "+browser;
                d.ShowInTaskbar=true;
                d.previousHost=replace?previous:null;d.selectedHost=host;
                d.left=remove?d.L(
                    "Отключить связь с ShareY? Удаление самого расширения подтвердите в браузере.",
                    "Disconnect ShareY? Confirm removal of the extension in the browser.",
                    "Verbindung zu ShareY trennen? Bestätigen Sie das Entfernen der Erweiterung im Browser.",
                    "¿Desconectar ShareY? Confirma la eliminación de la extensión en el navegador.",
                    "Déconnecter ShareY ? Confirmez la suppression de l’extension dans le navigateur.",
                    "要断开与 ShareY 的连接吗？请在浏览器中确认移除扩展。"):d.L(
                    "Разрешить расширению запускать эту копию ShareY для вашей учётной записи Windows?",
                    "Allow the extension to start this copy of ShareY for your Windows account?",
                    "Darf die Erweiterung diese ShareY-Kopie für Ihr Windows-Konto starten?",
                    "¿Permitir que la extensión inicie esta copia de ShareY en tu cuenta de Windows?",
                    "Autoriser l’extension à lancer cette copie de ShareY pour votre compte Windows ?",
                    "允许扩展以你的 Windows 帐户启动此 ShareY 副本吗？");
                d.right=replace?d.L("Новая копия","New copy","Neue Kopie","Otra copia","Nouvelle copie","新副本"):
                    d.L("Путь к программе","Program path","Programmpfad","Ruta del programa","Chemin du programme","程序路径");
                d.help=browser=="Firefox"?null:d.L(
                    "Если у Edge нет своего подключения, он может использовать подключение Chrome.",
                    "Edge can use the Chrome connection if it has none of its own.",
                    "Ohne eigene Verbindung kann Edge die Verbindung von Chrome nutzen.",
                    "Edge puede usar la conexión de Chrome si no tiene una propia.",
                    "Sans connexion propre, Edge peut utiliser celle de Chrome.",
                    "如果没有单独的连接，Edge 可以使用 Chrome 的连接。");
                string label=remove?d.L("Отключить","Disconnect","Trennen","Desconectar","Déconnecter","断开连接"):
                    replace?d.L("Сменить копию","Switch copy","Kopie wechseln","Cambiar copia","Changer de copie","切换副本"):
                    d.L("Подключить","Connect","Verbinden","Conectar","Connecter","连接");
                d.connectionAction=d.Button(label,DialogResult.OK);
                d.AcceptButton=d.CancelButton;
                d.AccessibleDescription=d.left;
                d.Arrange(area,d.DeviceDpi);
                return d;
            }catch{d.Dispose();throw;}
        }
        private void Caption(string text,Font font,Color ink,Rectangle bounds,bool alignRight=false){
            var label=new DesktopLabel{Text=text,Font=font,Bounds=bounds,ForeColor=ink,BackColor=Colors.paper,
                Tracking=Colors.Metrics["tracking"]*Colors.Zoom,TabStop=false,
                TextAlign=alignRight?ContentAlignment.MiddleRight:ContentAlignment.MiddleLeft};
            content.Controls.Add(label);labels.Add(label);
        }
        // Use the same measured glyphs and tracking for wrapping and drawing.
        // Break at a word where possible, at a character for unspaced CJK text.
        private static IEnumerable<string> Wrap(string text,int width,Func<string,int> measure,bool path=false){
            while(text.Length>0){
                int n=text.Length;
                if(n>1&&measure(text)>width){
                    int lo=1,hi=n;
                    while(hi-lo>1){
                        int mid=(hi+lo)/2;
                        if(measure(text.Substring(0,mid))<=width)lo=mid;else hi=mid;
                    }
                    // Preserve spaces in paths. Prefer a directory boundary over
                    // cutting an application name or leaving one digit on a line.
                    int space=path?text.LastIndexOf('\\',lo-1)+1:text.LastIndexOf(' ',lo);
                    if(path&&space<lo/3)space=0;
                    n=space>0?space:lo;
                    if(n<text.Length&&char.IsSurrogatePair(text,n-1))n=n>1?n-1:2;
                }
                yield return text.Substring(0,n);
                text=text.Substring(n);
                if(!path)text=text.TrimStart();
            }
        }
        private void FreeFonts(){
            title?.Dispose();body?.Dispose();detail?.Dispose();action?.Dispose();
        }
        internal void Arrange(Rectangle area,int displayDpi,bool position=true){
            if(arranging||IsDisposed)return;
            arranging=true;SuspendLayout();content.SuspendLayout();
            try{
                work=area;dpi=displayDpi;Colors.Zoom=dpi/96d;
                var metrics=Colors.Metrics;
                header?.Dispose();
                var previous=new[]{title,body,detail,action};
                title=faces.PixelFace("section",16,true);
                body=faces.PixelFace("body",14);detail=faces.PixelFace("caption",13);action=faces.PixelFace("action",14);
                Font=body;Colors.ActionFace=action;
                if(page!=null)page.Font=body;
                foreach(var b in actions){
                    b.Font=action;
                    bool primary=connectionAction!=null?b==connectionAction:b==AcceptButton;
                    b.BackColor=primary?Colors.accent:Colors.button;
                    b.ForeColor=primary?Colors.onAccent:Colors.ink;
                }
                using var surface=new Bitmap(1,1);
                using var g=Graphics.FromImage(surface);
                using var text=new DesktopText{Tracking=metrics["tracking"]*Colors.Zoom};
                int Measure(string s,Font font)=>text.Width(g,s,font)+2;
                int inset=metrics.Padding-17;
                int gap=Px(metrics.Gap),pad=Px(20+inset),spacing=Px(16+inset),margin=Px(12);
                int line=detail.Height+Px(metrics.Int("lineSpace"));
                int head=Math.Max(Px(48),title.Height+Px(18));
                int h=Math.Max(metrics.Height(Colors.Zoom*metrics.Density),Math.Max(action.Height,body.Height)+Px(10));
                if(page!=null)h=Math.Max(h,page.PreferredHeight+Px(10));
                var needs=actions.Select(b=>Math.Max(Px(124),Measure(b.Text,action)+Px(24))).ToArray();
                int preferred=needs.Max();
                int desired=Math.Max(Measure(Text,title)+head+pad*2,Px(connectionAction!=null?496:series?472:372));
                desired=Math.Max(desired,preferred*actions.Count+gap*(actions.Count-1)+2*pad);
                int width=Math.Min(desired,Math.Max(1,area.Width-2*margin));
                int maxBody=Math.Max(1,area.Height-2*margin-head-spacing-pad);
                int LayoutBody(int available){
                    foreach(var label in labels)label.Dispose();
                    labels.Clear();
                    int y=0,first=Measure(left,body),last=Measure(right,detail);
                    if(connectionAction!=null){
                        void Paragraph(string value,Font font,Color color,bool path=false){
                            int height=font.Height+Px(metrics.Int("lineSpace"));
                            foreach(string s in Wrap(value,available,t=>Measure(t,font),path)){
                                Caption(s,font,color,R(0,y,available,height));
                                y+=height;
                            }
                        }
                        void PathRow(string name,string value){
                            y+=spacing;
                            Paragraph(name,detail,Colors.sub);
                            y+=Math.Max(1,Px(2));
                            Paragraph(value,body,Colors.ink,true);
                        }
                        Paragraph(left,body,Colors.ink);
                        if(previousHost!=null)PathRow(L("Текущая копия","Current copy","Aktuelle Kopie","Copia actual",
                            "Copie actuelle","当前副本"),previousHost);
                        PathRow(right,selectedHost);
                        if(help!=null){y+=spacing;Paragraph(help,detail,Colors.sub);}
                        return y;
                    }
                    if(page!=null){
                        int box=Math.Max(Px(108),Measure(page.Maximum.ToString(),body)+Px(52));
                        bool stack=first+last+box+2*gap>available;
                        Caption(left,body,Colors.ink,R(0,0,stack?available:first,stack?body.Height+Px(4):h));
                        if(stack)y+=body.Height+gap;
                        box=Math.Min(box,available-last-gap);
                        int x=stack?0:available-last-gap-box;
                        field.Bounds=R(x,y,box,h);
                        Caption(right,detail,Colors.sub,R(x+box+gap,y,last,h));
                        y+=h;
                    }else{
                        int row=Math.Max(body.Height,detail.Height)+Px(4);
                        Caption(left,body,Colors.accent,R(0,0,first,row));
                        if(first+last+gap>available)y+=row;
                        Caption(right,detail,Colors.sub,R(y==0?available-last:0,y,Math.Min(last,available),row),y==0);
                        y+=row+gap;
                        string[] paragraphs=help.Split('\n');
                        // A retry has a warning followed by the scrolling guide.
                        // Keep the result of the last capture on the first page.
                        if(paragraphs.Length>1&&Measure(paragraphs[0],detail)>available){
                            string outcome=L("Кадр пропущен.","Frame skipped.","Bild übersprungen.",
                                "Captura omitida.","Capture ignorée.","已跳过该帧。");
                            string why=L("Нет точного совпадения.","No unique match.","Kein eindeutiger Treffer.",
                                "Coincidencia ambigua.","Correspondance incertaine.","未找到唯一匹配。");
                            string firstLine=outcome+(language=="zh-CN"?"":" ")+why;
                            if(Measure(firstLine,detail)<=available)paragraphs[0]=firstLine;
                            else{paragraphs[0]=outcome;paragraphs[1]=why+" "+paragraphs[1];}
                        }
                        for(int i=0;i<paragraphs.Length;i++){
                            if(i>0)y+=gap/2;
                            foreach(string s in Wrap(paragraphs[i],available,x=>Measure(x,detail))){
                                Caption(s,detail,i==0&&paragraphs.Length>1?Colors.ink:Colors.sub,R(0,y,available,line));
                                y+=line;
                            }
                        }
                    }
                    return y;
                }
                int inside=Math.Max(1,width-2*pad),height=LayoutBody(inside);
                int count=actions.Count,space=inside-gap*(count-1);
                int buttonW=count==2?Math.Min(space/count,preferred):space/count;
                int xButton=inside-(buttonW*count+gap*(count-1)),yButton=0;
                bool compact=space/count<needs.Max();
                bool stacked=space<needs.Sum();
                if(compact)xButton=0;
                for(int i=0;i<count;i++){
                    int w=buttonW;
                    if(stacked){
                        int columns=count==3&&2*Math.Max(needs[0],needs[1])+gap<=inside?2:1;
                        w=i<columns?(inside-gap*(columns-1))/columns:inside;
                        if(i>=columns){xButton=0;yButton+=h+gap;}
                    }else if(compact)w=i==count-1?inside-xButton:needs[i]+(space-needs.Sum())/count;
                    actions[i].Bounds=R(xButton,yButton,Math.Max(1,w),h);
                    actions[i].ActionRow=!stacked||w<inside;
                    xButton+=w+gap;
                }
                // Keep actions fixed whenever at least one full line fits.
                // On the smallest screens Tab follows each action into view.
                int actionH=yButton+h;
                // A permission prompt has multiple groups. Its footer has a
                // divider when there is room, including at fractional scaling.
                if(connectionAction!=null&&maxBody>=actionH+2*spacing+Math.Max(line,body.Height)*3)
                    spacing+=Px(12);
                bool pin=maxBody>=actionH+spacing+line;
                int visible=Math.Min(maxBody,height+spacing+actionH);
                if((series||connectionAction!=null)&&pin&&height+spacing+actionH>visible){
                    // On short displays leave the first page on a complete text
                    // line. A little outer margin can make the next line fit.
                    int limit=visible-spacing-actionH+2*(margin-Px(5));
                    int end=labels.Where(item=>item.Bottom<=limit).Select(item=>item.Bottom).DefaultIfEmpty(0).Max();
                    if(end>0)visible=end+spacing+actionH;
                }
                ClientSize=new Size(width,head+spacing+pad+visible);
                viewport.Bounds=R(pad,head+spacing,inside,pin?visible-spacing-actionH:visible);
                content.Bounds=R(0,0,inside,pin?height:height+spacing+actionH);
                footer.Parent=pin?(Control)this:content;
                footer.Bounds=R(pin?pad:0,pin?viewport.Bottom+spacing:height+spacing,inside,actionH);
                int bar=Px(12);
                scroll.AccessibleName=Text;
                scroll.Bounds=R(viewport.Right+(pad-bar)/2,viewport.Top,bar,viewport.Height);
                ShowOffset(0);
                header=new DialogHeader(this,Colors,title,L("Закрыть","Close","Schließen","Cerrar","Fermer","关闭"),
                    pad,head,()=>DialogResult=DialogResult.Cancel,true);
                Controls.Add(header);
                ClipDialog(this,Colors,Colors.Zoom*metrics.Density);
                int x=position?series?area.Right-margin-Width:area.Left+(area.Width-Width)/2:Left;
                int y=position?series?area.Bottom-Math.Min(margin,(area.Height-Height)/2)-Height:area.Top+(area.Height-Height)/2:Top;
                Location=new Point(Math.Clamp(x,area.Left,Math.Max(area.Left,area.Right-Width)),
                    Math.Clamp(y,area.Top,Math.Max(area.Top,area.Bottom-Height)));
                foreach(var font in previous)font?.Dispose();
            }finally{content.ResumeLayout(true);ResumeLayout(true);arranging=false;}
        }
        protected override void OnHandleCreated(EventArgs e){
            base.OnHandleCreated(e);
            StyleWindow(Handle,Colors.light);
            int custom=1;DwmSetWindowAttribute(Handle,33,ref custom,sizeof(int));
            if(dpi!=DeviceDpi)Arrange(work,DeviceDpi);
        }
        protected override void OnDpiChanged(DpiChangedEventArgs e){
            base.OnDpiChanged(e);
            Arrange(Screen.FromRectangle(e.SuggestedRectangle).WorkingArea,e.DeviceDpiNew,false);
        }
        protected override void OnShown(EventArgs e){
            base.OnShown(e);
            if(page!=null){page.Focus();page.Select(0,page.Text.Length);}
            else ((Control)AcceptButton).Focus();
        }
        private void ShowOffset(int value){
            int next=Math.Clamp(value,0,Math.Max(0,content.Height-viewport.Height));
            content.Top=-next;
            scroll.Sync(next,content.Height,viewport.Height);
        }
        private void Reveal(int top,int height){
            if(arranging)return;
            if(content.Top+top<0)ShowOffset(top);
            else if(content.Top+top+height>viewport.Height)ShowOffset(top+height-viewport.Height);
        }
        protected override void OnMouseWheel(MouseEventArgs e){
            if(content.Height<=viewport.Height){base.OnMouseWheel(e);return;}
            wheel+=e.Delta;ShowOffset(-content.Top-wheel/120*Px(48));wheel%=120;
            if(e is HandledMouseEventArgs handled)handled.Handled=true;
        }
        protected override bool ProcessCmdKey(ref Message msg,Keys key){
            if(content.Height>viewport.Height&&(key==Keys.PageDown||key==Keys.PageUp)){
                int direction=key==Keys.PageDown?1:-1;
                ShowOffset(-content.Top+direction*viewport.Height);
                return true;
            }
            return base.ProcessCmdKey(ref msg,key);
        }
        protected override void OnPaint(PaintEventArgs e){
            base.OnPaint(e);DrawDialogEdge(e.Graphics,ClientRectangle,Colors,Colors.Zoom*Colors.Metrics.Density);
            if(connectionAction!=null&&footer.Parent==this&&footer.Top-viewport.Bottom>=Px(24)){
                int y=(footer.Top+viewport.Bottom)/2;
                using(var pen=Colors.OutlinePen(Colors.line,Colors.Zoom,true))
                    if(pen!=null)e.Graphics.DrawLine(pen,footer.Left,y,footer.Right-1,y);
            }
        }
        protected override void Dispose(bool disposing){
            base.Dispose(disposing);
            if(disposing){FreeFonts();faces.Dispose();}
        }
    }
 }
}
