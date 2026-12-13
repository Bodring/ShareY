using System;
using System.IO;
using System.Drawing;
using System.Windows.Forms;
using System.Threading.Tasks;

namespace ShareYSetup {
    internal sealed class SetupForm : Form {
        static readonly Color Paper=Color.FromArgb(38,38,38), Ink=Color.FromArgb(238,239,241),
            Muted=Color.FromArgb(185,190,196), Field=Color.FromArgb(48,48,48), Accent=Color.FromArgb(166,212,255);
        readonly Profile profile;
        readonly TextBox program,shots;
        readonly Button submit,cancel;
        readonly CheckBox shortcut,compact;
        readonly Label status;
        readonly Panel line,fill,inputs;
        bool busy,complete;

        Label Caption(Control parent,string text,int x,int y,int width,int height,Color color) {
            var label=new Label {Text=text,UseMnemonic=false,ForeColor=color,BackColor=Color.Transparent,
                Bounds=new Rectangle(x,y,width,height),TextAlign=ContentAlignment.MiddleLeft};
            parent.Controls.Add(label);return label;
        }
        Button Command(Control parent,string text,int x,int y,int width,bool primary) {
            var button=new Button {FlatStyle=FlatStyle.Flat,Text=text,Bounds=new Rectangle(x,y,width,36),
                ForeColor=primary?Paper:Ink,BackColor=primary?Accent:Field,UseVisualStyleBackColor=false};
            button.FlatAppearance.BorderSize=primary?0:1;
            button.FlatAppearance.BorderColor=Color.FromArgb(75,75,75);
            button.FlatAppearance.MouseOverBackColor=primary?Color.FromArgb(191,224,255):Color.FromArgb(62,62,62);
            parent.Controls.Add(button);return button;
        }
        TextBox FolderField(string caption,string initial,int top) {
            Caption(inputs,caption,0,top,556,24,Ink);
            var border=new Panel {BackColor=Color.FromArgb(76,76,76),Bounds=new Rectangle(0,top+31,456,36)};
            var panel=new Panel {BackColor=Field,Bounds=new Rectangle(1,1,454,34)};
            var text=new TextBox {Text=initial,BackColor=Field,ForeColor=Ink,BorderStyle=BorderStyle.None,AccessibleName=caption,
                Bounds=new Rectangle(10,8,434,21),MaxLength=257};
            panel.Controls.Add(text);border.Controls.Add(panel);inputs.Controls.Add(border);
            var pick=Command(inputs,"Обзор…",466,top+31,90,false);
            pick.AccessibleName="Выбрать папку · "+caption;
            pick.Click+=delegate {
                using (var dialog=new FolderBrowserDialog {Description=caption,ShowNewFolderButton=true}) {
                    string path=text.Text.Trim();
                    if (!path.StartsWith(@"\\",StringComparison.Ordinal)) {
                        try {while (!String.IsNullOrEmpty(path)&&!Directory.Exists(path))path=Path.GetDirectoryName(path);}
                        catch(ArgumentException){path="";}
                        if (!String.IsNullOrEmpty(path))dialog.SelectedPath=path;
                    }
                    if (dialog.ShowDialog(this)==DialogResult.OK)text.Text=dialog.SelectedPath;
                }
            };
            return text;
        }
        internal SetupForm(string local,string pictures) {
            profile=new Profile(local,pictures);
            SuspendLayout();
            Text="Установка ShareY";StartPosition=FormStartPosition.CenterScreen;FormBorderStyle=FormBorderStyle.FixedSingle;
            AutoScaleDimensions=new SizeF(96,96);AutoScaleMode=AutoScaleMode.Dpi;
            BackColor=Paper;ForeColor=Ink;Font=new Font("Segoe UI",10,FontStyle.Regular,GraphicsUnit.Point);
            MaximizeBox=false;ClientSize=new Size(612,523);
            Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
            var mark=new PictureBox {Image=Icon.ToBitmap(),SizeMode=PictureBoxSizeMode.Zoom,Bounds=new Rectangle(28,24,36,36)};
            Controls.Add(mark);
            var title=Caption(this,"ShareY",77,19,108,42,Ink);
            title.Font=new Font("Segoe UI",19,FontStyle.Regular,GraphicsUnit.Point);
            Caption(this,Installer.Version+"   ·   Windows x64",187,27,365,27,Muted);
            inputs=new Panel {Bounds=new Rectangle(28,83,556,311),BackColor=Paper};Controls.Add(inputs);
            program=FolderField("Папка программы",Path.Combine(local,"Programs","ShareY",Installer.Version),0);
            Caption(inputs,"Выберите новую или пустую папку.",0,70,556,24,Muted);
            shots=FolderField("Папка снимков",profile.Folder,108);
            Caption(inputs,"Уже сохранённые снимки останутся на прежнем месте.",0,178,556,24,Muted);
            compact=new CheckBox {Text="Сжать файлы программы на диске (NTFS)",Bounds=new Rectangle(0,215,555,27),ForeColor=Ink,Checked=true};
            inputs.Controls.Add(compact);
            Caption(inputs,"Сжатие без потерь. На качество снимков и видео не влияет.",20,241,536,24,Muted);
            shortcut=new CheckBox {Text="Создать ярлык на рабочем столе",Bounds=new Rectangle(0,272,555,28),ForeColor=Ink,Checked=false};
            inputs.Controls.Add(shortcut);
            line=new Panel {Bounds=new Rectangle(28,402,556,2),BackColor=Color.FromArgb(65,65,65)};Controls.Add(line);
            fill=new Panel {BackColor=Accent,Width=0,Dock=DockStyle.Left};line.Controls.Add(fill);
            status=Caption(this,"Только для вашей учётной записи. Без автозапуска.",28,409,556,45,Muted);
            cancel=Command(this,"Отмена",314,463,116,false);
            submit=Command(this,"Установить",440,463,144,true);
            AcceptButton=submit;CancelButton=cancel;
            cancel.Click+=delegate{if(!busy)Close();};
            submit.Click+=Install;
            FormClosing+=delegate(object source,FormClosingEventArgs e){if(busy&&e.CloseReason==CloseReason.UserClosing)e.Cancel=true;};
            ResumeLayout(true);
        }
        async void Install(object sender,EventArgs args) {
            if(complete){Close();return;}
            if(busy)return;
            busy=true;inputs.Enabled=submit.Enabled=cancel.Enabled=false;
            status.ForeColor=Muted;status.Text="Проверяем пакет…";fill.Width=0;
            try {
                string destination=Installer.Normalize(program.Text,true),folder=Installer.Normalize(shots.Text,false);
                IProgress<int> progress=new Progress<int>(delegate(int percent){
                    if(!busy)return;
                    if(percent<0){status.Text="Сжимаем модуль записи видео…";return;}
                    fill.Width=line.ClientSize.Width*percent/100;
                    status.Text="Устанавливаем ShareY   ·   "+percent+" %";
                });
                var compression=compact.Checked?new Installer.CompactInstall():null;
                string backup=await Task.Run(()=>Installer.Run(profile,destination,folder,progress.Report,compression));
                complete=true;status.ForeColor=Accent;fill.Width=line.ClientSize.Width;
                status.Text="Готово. Запустите ShareY.exe из папки программы.";
                if(compression!=null) {
                    compact.Checked=compression.Compressed>0;
                    compact.Text=compression.Compressed==0?"Сжатие недоступно. Выполнена обычная установка.":
                        "Сжато файлов программы — "+compression.Compressed+
                        (compression.Skipped>0?"  ·  Пропущено — "+compression.Skipped:"");
                }
                if(shortcut.Checked){
                    try {Installer.CreateShortcut(destination);status.Text="Готово. Для запуска откройте ярлык ShareY на рабочем столе.";}
                    catch(Exception){status.Text="ShareY установлен. Ярлык создать не удалось. Откройте ShareY.exe из папки программы.";}
                }
                if(backup!=null)status.Text+="\nКопия настроек сохранена рядом с settings.ini.";
                cancel.Visible=false;submit.Text="Закрыть";CancelButton=submit;
            } catch(Exception error) {
                status.ForeColor=Color.FromArgb(255,170,150);status.Text=error.Message;
                inputs.Enabled=cancel.Enabled=true;
            } finally {busy=false;submit.Enabled=true;submit.Focus();}
        }
        [STAThread] static void Main() {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            try {
                string local=Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
                string pictures=Environment.GetFolderPath(Environment.SpecialFolder.MyPictures,Environment.SpecialFolderOption.DoNotVerify);
                if(String.IsNullOrEmpty(local)||String.IsNullOrEmpty(pictures))throw new IOException("Windows не вернула путь к папкам пользователя.");
                Application.Run(new SetupForm(local,pictures));
            }catch(Exception e){MessageBox.Show(e.Message,"Установка ShareY",MessageBoxButtons.OK,MessageBoxIcon.Warning);}
        }
    }
}
