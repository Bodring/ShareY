// Optional per-user connection to browser native messaging. This window never
// installs an extension, changes browser preferences or starts a service.
using System;
using System.IO;
using System.Text;
using System.Text.Json;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using System.Runtime.InteropServices;
using Microsoft.Win32;

internal static class BrowserSetup {
    const string HostName = "org.sharey.render";
    const string FirefoxId = "render@sharey.local";
    const string ChromiumId = "chrome-extension://hbcfmjnpkalbhmkajkclhcehjihongek/";
    static readonly string[] Browsers = {"Firefox","Chrome","Edge"};
    static readonly string[] Vendors = {"Mozilla",@"Google\Chrome",@"Microsoft\Edge"};
    static readonly string Root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"ShareY");
    static readonly string Host = Path.Combine(AppContext.BaseDirectory,"LiteCapture.exe");
    static string Folder(int i) => Path.GetFullPath(Path.Combine(AppContext.BaseDirectory,"..","Browser",i==0?"Firefox":"Chromium"));
    static string Key(int i) => @"Software\" + Vendors[i] + @"\NativeMessagingHosts\" + HostName;
    static string FileName(int i) => Path.Combine(Root,"BrowserHosts",Browsers[i]+".json");
    static readonly UTF8Encoding Utf8 = new UTF8Encoding(false);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode)]
    static extern int GetPrivateProfileInt(string section,string key,int fallback,string file);
    [DllImport("dwmapi.dll")]
    static extern int DwmSetWindowAttribute(IntPtr hwnd,int key,ref int value,int size);

    internal static string ManifestFor(string path, bool firefox) {
        var manifest = new System.Collections.Generic.Dictionary<string,object> {
            {"name",HostName}, {"description","ShareY Render"}, {"path",path}, {"type","stdio"},
            {firefox?"allowed_extensions":"allowed_origins",new[]{firefox?FirefoxId:ChromiumId}}
        };
        return JsonSerializer.Serialize(manifest,new JsonSerializerOptions{WriteIndented=true});
    }
    // Ownership is based on an exact local file name and the entire generated
    // manifest, not a registry name alone. Never follow registry-provided paths.
    internal static string OwnedHost(string text,bool firefox) {
        try {
            using var parsed=JsonDocument.Parse(text);
            if(!parsed.RootElement.TryGetProperty("path",out var property))return null;
            var path=property.GetString();
            if(string.IsNullOrWhiteSpace(path)||!Path.IsPathFullyQualified(path)||
               !path.EndsWith(@"\engine\LiteCapture.exe",StringComparison.OrdinalIgnoreCase))return null;
            return text==ManifestFor(path,firefox)?path:null;
        } catch(JsonException){return null;}catch(InvalidOperationException){return null;}
    }
    enum Status { Empty, Current, Moved, Conflict }
    static Status Inspect(int i,out string owner) {
        owner=null;
        var file=FileName(i);
        using var k=Registry.CurrentUser.OpenSubKey(Key(i),false);
        object value=k?.GetValue(null,null,RegistryValueOptions.DoNotExpandEnvironmentNames);
        if(value!=null&&(!(value is string path)||k.GetValueKind("")!=RegistryValueKind.String||
                          !StringComparer.OrdinalIgnoreCase.Equals(path,file)))return Status.Conflict;
        if(File.Exists(file)){
            var f=new FileInfo(file);
            if(f.Length>65536||(f.Attributes&FileAttributes.ReparsePoint)!=0)return Status.Conflict;
            owner=OwnedHost(File.ReadAllText(file,Utf8),i==0);
            if(owner==null)return Status.Conflict;
        }
        if(value==null)return Status.Empty;
        if(owner==null)return Status.Conflict;
        return StringComparer.OrdinalIgnoreCase.Equals(owner,Host)?Status.Current:Status.Moved;
    }
    // Keep the descriptor stable across the final ownership check and the registry operation.
    static FileStream HoldManifest(string file) {
        if((File.GetAttributes(file)&(FileAttributes.ReparsePoint|FileAttributes.Offline|FileAttributes.Directory))!=0)
            throw new IOException();
        return File.OpenRead(file);
    }
    static void Apply(int i,Status status,string expectedOwner) {
        var file=FileName(i);
        if(status==Status.Conflict||Inspect(i,out var owner)!=status||owner!=expectedOwner)
            throw new IOException();
        if(status==Status.Current){
            using var k=Registry.CurrentUser.OpenSubKey(Key(i),true);
            using(HoldManifest(file)){
                if(k==null||Inspect(i,out var current)!=Status.Current||current!=owner||
                   !(k.GetValue(null,null,RegistryValueOptions.DoNotExpandEnvironmentNames) is string path)||
                   k.GetValueKind("")!=RegistryValueKind.String||!StringComparer.OrdinalIgnoreCase.Equals(path,file))
                    throw new IOException();
                k.DeleteValue(""); // Only our default value. Leave unrelated values and all subkeys alone.
            }
            if(Inspect(i,out var remaining)==Status.Empty&&remaining==owner)File.Delete(file);
            return;
        }
        if(!File.Exists(Host)||!File.Exists(Path.Combine(Folder(i),"manifest.json")))throw new FileNotFoundException();
        Directory.CreateDirectory(Path.GetDirectoryName(file));
        var tmp=file+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{
            using(var f=new FileStream(tmp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                f.Write(Utf8.GetBytes(ManifestFor(Host,i==0)));
            }
            if(Inspect(i,out var now)!=status||now!=owner)throw new IOException();
            File.Move(tmp,file,owner!=null);
        } finally {if(File.Exists(tmp))File.Delete(tmp);}
        if(status==Status.Moved){
            // The registration already points here. Only the descriptor needed updating.
            if(Inspect(i,out var changed)!=Status.Current||changed!=Host)throw new IOException();
            return;
        }
        using var key=Registry.CurrentUser.CreateSubKey(Key(i),true);
        using(HoldManifest(file)){
            if(Inspect(i,out var published)!=Status.Empty||published!=Host||
               key.GetValue(null,null,RegistryValueOptions.DoNotExpandEnvironmentNames)!=null)throw new IOException();
            key.SetValue("",file,RegistryValueKind.String);
        }
    }

    public static int Run(bool ru) {
        string T(string r,string e)=>ru?r:e;
        int mode=GetPrivateProfileInt("Lite","Mode",2,Path.Combine(Root,"settings.ini"));
        bool dark=mode!=1;
        if(mode==0)dark=Registry.GetValue(@"HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize",
            "AppsUseLightTheme",1) is int n && n==0;
        Application.EnableVisualStyles();
        Color bg=dark?Color.FromArgb(39,39,39):Color.FromArgb(249,249,249);
        Color fg=dark?Color.FromArgb(232,234,237):Color.FromArgb(36,36,36);
        Color field=dark?Color.FromArgb(52,52,52):Color.White;
        Color edge=dark?Color.FromArgb(78,78,78):Color.FromArgb(210,210,210);
        Color accent=dark?Color.FromArgb(166,212,255):Color.FromArgb(0,88,171);
        using var font=new Font("Segoe UI",10);
        using var heading=new Font("Segoe UI Semibold",11);
        using var win=new Form {
            Text=T("ShareY · Рендеринг в браузере","ShareY · Browser rendering"),
            AutoScaleMode=AutoScaleMode.Dpi,AutoScaleDimensions=new SizeF(96,96),
            StartPosition=FormStartPosition.CenterScreen,FormBorderStyle=FormBorderStyle.FixedDialog,
            ClientSize=new Size(608,483),MaximizeBox=false,MinimizeBox=false,ShowInTaskbar=true,
            BackColor=bg,ForeColor=fg,Font=font,ShowIcon=false,AutoScroll=true
        };
        win.SuspendLayout();
        win.HandleCreated+=(o,e)=>{int on=dark?1:0;DwmSetWindowAttribute(win.Handle,20,ref on,4);};
        Label Caption(string text,int y,int h,bool bold=false){
            var label=new Label {Text=text,Bounds=new Rectangle(24,y,560,h),UseMnemonic=false,
                AutoSize=false,Font=bold?heading:font,ForeColor=fg};
            win.Controls.Add(label);return label;
        }
        Button ActionButton(string text,int x,int y,int w){
            var b=new Button{Text=text,Bounds=new Rectangle(x,y,w,34),FlatStyle=FlatStyle.Flat,
                BackColor=field,ForeColor=fg,UseVisualStyleBackColor=false};
            b.FlatAppearance.BorderColor=edge;b.FlatAppearance.MouseOverBackColor=dark?Color.FromArgb(66,66,66):Color.FromArgb(233,241,252);
            win.Controls.Add(b);return b;
        }
        var tabs=new Button[3];
        int selected=0;
        for(int i=0;i<3;i++)tabs[i]=ActionButton(Browsers[i],24+i*189,20,182);
        Caption(T("1. Связь с ShareY","1. Connect to ShareY"),74,28,true);
        var state=Caption("",105,48);state.Width=345;
        var toggle=ActionButton("",376,103,208);
        Caption(T("2. Расширение ShareY Render","2. ShareY Render extension"),163,28,true);
        var instruction=Caption("",193,68);
        var folder=new TextBox{ReadOnly=true,BorderStyle=BorderStyle.FixedSingle,
            BackColor=field,ForeColor=fg,Bounds=new Rectangle(24,272,350,30),
            AccessibleName=T("Папка расширения","Extension folder")};
        win.Controls.Add(folder);
        var open=ActionButton(T("Открыть папку","Open folder"),386,267,198);
        Caption(T("3. Снимок страницы","3. Capture a page"),322,28,true);
        Caption(T("Откройте страницу, нажмите Alt + Shift + Y или значок расширения. Выберите масштаб в ShareY и выделите область. Обработка выполняется на этом компьютере.",
                  "Open a web page and press Alt + Shift + Y or click the extension icon. Choose a scale in ShareY and select an area. Rendering stays on this computer."),352,66);
        var close=ActionButton(T("Закрыть","Close"),464,429,120);
        close.DialogResult=DialogResult.Cancel;win.CancelButton=close;
        void Fail(){
            MessageBox.Show(win,T("Не удалось изменить подключение. Проверьте доступ к файлам ShareY и реестру текущего пользователя.",
                "Connection setup failed. Check access to the ShareY files and the current user's registry."),win.Text,MessageBoxButtons.OK,MessageBoxIcon.Warning);
        }
        void Display(int i){
            selected=i;
            for(int j=0;j<3;j++){
                tabs[j].ForeColor=j==i?accent:fg;
                tabs[j].FlatAppearance.BorderColor=j==i?accent:edge;
            }
            string address=i==1?"chrome://extensions":"edge://extensions";
            instruction.Text=i==0?
               T("Откройте about:debugging#/runtime/this-firefox и нажмите «Загрузить временное дополнение». Выберите manifest.json из этой папки. После перезапуска Firefox повторите этот шаг.",
                 "Open about:debugging#/runtime/this-firefox and select Load Temporary Add-on. Choose manifest.json from this folder. Repeat after restarting Firefox."):
               T($"Откройте {address}, включите режим разработчика и загрузите распакованное расширение из этой папки. Во время снимка браузер покажет панель отладки.",
                 $"Open {address}, enable Developer mode and choose Load unpacked. Select this folder. During capture the browser displays a debugging notice.");
            folder.Text=Folder(i);folder.SelectionStart=folder.Text.Length;folder.ScrollToCaret();
            open.Enabled=Directory.Exists(folder.Text);
            Status status;
            try{status=Inspect(i,out _);}catch{status=Status.Conflict;}
            state.Text=status switch{
                Status.Current=>T("Подключено для текущего пользователя.","Connected for the current user."),
                Status.Moved=>T("Подключена другая копия ShareY.","A different copy of ShareY is connected."),
                Status.Conflict=>T("Регистрация занята или недоступна. Изменений нет.","Registration occupied or inaccessible. No changes made."),
                _=>T("Подключите этот браузер для текущего пользователя.","Connect this browser for the current user.")};
            toggle.Enabled=status!=Status.Conflict;
            toggle.Text=status==Status.Current?T("Отключить","Disconnect"):
                status==Status.Moved?T("Сменить копию","Switch copy"):T("Подключить","Connect");
        }
        for(int i=0;i<3;i++){int index=i;tabs[i].Click+=(o,e)=>Display(index);}
        open.Click+=(o,e)=>{
            try{Process.Start(new ProcessStartInfo{FileName=Folder(selected),UseShellExecute=true})?.Dispose();}
            catch{Fail();}
        };
        toggle.Click+=(o,e)=>{
            int i=selected;
            try{
                var status=Inspect(i,out var previous);
                if(status==Status.Conflict)return;
                bool remove=status==Status.Current;
                string question=remove?
                    T("Отключить связь с ShareY? Будут удалены значение по умолчанию и файл регистрации. Расширение останется в браузере.",
                      "Disconnect from ShareY? This removes the default registry value and host manifest. The extension stays in your browser."):
                    T("Разрешить расширению ShareY Render запускать эту копию ShareY? Будут записаны файл регистрации и значение по умолчанию в реестре текущего пользователя.",
                      "Allow ShareY Render to launch this copy of ShareY? This writes a host manifest and the default registry value for the current user.");
                question+="\n\nHKCU\\"+Key(i)+"\n"+FileName(i)+"\n\n"+Host;
                if(status==Status.Moved)question+=T("\n\nПредыдущая копия\n","\n\nPrevious copy\n")+previous;
                if(i!=0)question+=T("\n\nEdge может использовать регистрацию Chrome, если отдельной записи Edge нет.",
                    "\n\nEdge may use Chrome's registration when no separate Edge entry is present.");
                if(MessageBox.Show(win,question,Browsers[i]+" · ShareY",MessageBoxButtons.YesNo,
                    MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)==DialogResult.Yes)
                    Apply(i,status,previous);
            }catch{Fail();}
            finally{Display(i);}
        };
        win.ResumeLayout(true);Display(0);win.ShowDialog();return 0;
    }
}
