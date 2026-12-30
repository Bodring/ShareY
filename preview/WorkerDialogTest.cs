using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Windows.Forms;
using System.Linq;
using System.Runtime.InteropServices;
using System.Reflection;
using System.IO;
using System.Threading;
using System.Collections.Generic;

internal static class HelperProbe {
    [DllImport("user32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern IntPtr CreateDesktopW(string name,IntPtr device,IntPtr mode,uint flags,uint access,IntPtr security);
    delegate int Callback();
    [DllImport("HelperDesktop.dll")] static extern int PrivateDesktop(IntPtr desk,Callback run);
    [DllImport("user32.dll")] static extern bool CloseDesktop(IntPtr desk);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern IntPtr FindWindowW(string cls,string name);
    static int Main(){
        var desktop=CreateDesktopW("SY_Helper_"+Guid.NewGuid().ToString("N"),IntPtr.Zero,IntPtr.Zero,0,1|2|128,IntPtr.Zero);
        if(desktop==IntPtr.Zero){Console.Error.WriteLine("Desktop error "+Marshal.GetLastWin32Error());return 2;}
        int status=PrivateDesktop(desktop,()=>{
            try{
                if(FindWindowW("Shell_TrayWnd",null)!=IntPtr.Zero)throw new InvalidOperationException("Isolation failed");
                Application.EnableVisualStyles();
                Application.SetUnhandledExceptionMode(UnhandledExceptionMode.ThrowException);
                ShareYPreview.Shell.Audit.Run();return 0;
            }catch(Exception ex){Console.Error.WriteLine(ex);return 1;}
        });
        CloseDesktop(desktop);return status;
    }
}
namespace ShareYPreview {
 internal sealed partial class Shell {
    internal static class Audit {
        static string scope;
        static string screens;
        static int layouts,count;
        static void Check(bool ok,string msg){
            count++;
            if(!ok)throw new InvalidOperationException(scope+" "+msg);
        }
        static IEnumerable<Control> All(Control c){
            foreach(Control x in c.Controls){yield return x;foreach(var child in All(x))yield return child;}
        }
        static void Render(Form dialog,string name){
            Check(dialog.Visible,"hidden form cannot be rendered");
            using var b=new Bitmap(dialog.ClientSize.Width,dialog.ClientSize.Height);
            dialog.DrawToBitmap(b,new Rectangle(Point.Empty,b.Size));
            int core=0;
            for(int y=10;y<b.Height-10;y+=3)for(int x=10;x<b.Width-10;x+=3)
                if(b.GetPixel(x,y).ToArgb()!=dialog.BackColor.ToArgb())core++;
            Check(core>100,"missing painted controls");
            b.Save(Path.Combine(screens,name+".png"),ImageFormat.Png);
        }
        static bool Key(Form d,Keys keys,bool cmd=false){
            var method=typeof(WorkerDialog).GetMethod(cmd?"ProcessCmdKey":"ProcessDialogKey",BindingFlags.Instance|BindingFlags.NonPublic);
            return (bool)method.Invoke(d,cmd?new object[]{Message.Create(d.Handle,0x100,(IntPtr)keys,IntPtr.Zero),keys}:new object[]{keys});
        }
        static void Validate(WorkerDialog d,string kind,Rectangle work,int dpi,bool store){
            layouts++;
            Check(work.Contains(d.Bounds),"window outside work area "+d.Bounds);
            Check(d.FormBorderStyle==FormBorderStyle.None&&d.Region!=null,"wrong chrome");
            Panel Part(string name)=>(Panel)typeof(WorkerDialog).GetField(name,BindingFlags.Instance|BindingFlags.NonPublic).GetValue(d);
            var content=Part("content");var footer=Part("footer");var viewport=Part("viewport");
            var buttons=footer.Controls.OfType<DesktopButton>().ToArray();
            Check(buttons.Length==(kind=="retry"||kind=="areas"?3:2),"button count");
            Check(buttons.Select(x=>x.Height).Distinct().Count()==1,"button heights");
            if(work.Width>=1200)Check(buttons.Select(x=>x.Width).Distinct().Count()==1,"button widths");
            Check(((Button)d.CancelButton).DialogResult==DialogResult.Cancel,"cancel action");
            Check(((Button)d.AcceptButton).DialogResult==(Browser(kind)?DialogResult.Cancel:buttons.Length==3?DialogResult.Yes:DialogResult.OK),"accept action");
            if(Browser(kind)){
                Check(buttons[1].DialogResult==DialogResult.OK&&buttons[0].DialogResult==DialogResult.Cancel,"explicit confirm only");
                Check(content.Controls.OfType<DesktopLabel>().All(x=>!x.Text.Any(char.IsSurrogate)
                    ||System.Text.Encoding.Unicode.GetString(System.Text.Encoding.Unicode.GetBytes(x.Text))==x.Text),"split surrogate pair");
            }
            Check(!content.HorizontalScroll.Visible,"horizontal overflow");
            using var image=new Bitmap(1,1);using var g=Graphics.FromImage(image);using var labels=new DesktopText();
            foreach(Control container in new[]{content,footer}){
            var children=container.Controls.Cast<Control>().ToArray();
            foreach(var child in children){
                Check(child.Height>0&&child.Width>0,"empty child "+child.Text);
                Check(child.Right<=container.ClientSize.Width&&child.Left>=0,"out of bounds "+child.Text+" "+child.Bounds+" / "+container.ClientSize);
                if(child is DesktopLabel||child is DesktopButton){
                    int size=labels.Width(g,child.Text,child.Font);
                    Check(size<=child.Width,"text cutoff "+child.Text+" "+size+"/"+child.Width);
                }
                foreach(var other in children)if(child!=other)Check(!child.Bounds.IntersectsWith(other.Bounds),"overlap "+child.Text+" vs "+other.Text);
            }}
            if(kind=="pdf"){
                var page=All(d).OfType<NumericUpDown>().Single();
                Check(page.Parent is DesktopField&&page.Parent.Height==buttons[0].Height,"page field height");
                Check(Math.Abs(2*page.Top+page.Height-page.Parent.Height)<=1,"page editor not centred");
                page.Value=1;page.UpButton();Check(d.PageNumber==2,"up");
                page.DownButton();page.DownButton();Check(d.PageNumber==1,"down lower bound");
                page.Value=page.Maximum;page.UpButton();Check(d.PageNumber==page.Maximum,"upper bound");
                page.Value=17;
            }
            if(content.Height>viewport.Height){
                Check(Key(d,Keys.PageDown,true)&&content.Top<0,"PageDown");
                Check(Key(d,Keys.PageUp,true)&&content.Top==0,"PageUp");
            }
            if(store)Render(d,scope.Replace(" ","-"));
        }
        static bool Browser(string kind)=>kind=="connect"||kind=="disconnect"||kind=="switch";
        static WorkerDialog Build(string kind,string lang,Rectangle area){
            if(Browser(kind)){
                const string target=@"C:\Programs\ShareY Preview 4\engine\LiteCapture.exe";
                string from=kind=="switch"?@"D:\Рабочая папка\ShareY 📸\Предыдущая версия\ShareY Preview 4\engine\LiteCapture.exe":null;
                return WorkerDialog.Connection(lang,kind=="connect"?"Firefox":kind=="switch"?"Chrome":"Edge",
                    from,target,kind=="disconnect",area);
            }
            if(kind=="pdf")return WorkerDialog.Pdf(lang,128,area);
            var words=Words.Series(lang,kind!="areas",kind=="retry");
            return WorkerDialog.Series(lang,kind!="areas",words.next,words.hint,kind=="limit"?24:3,1920,3618,100,area);
        }
        internal static void Run(){
            var root=Path.GetFullPath(Path.Combine(AppContext.BaseDirectory,".."));
            Check(new DirectoryInfo(root).Parent.Name.StartsWith("dialogs-",StringComparison.Ordinal),"unexpected test root");
            var settings=Directory.CreateDirectory(Path.Combine(root,"Data")).FullName;
            screens=Directory.CreateDirectory(Path.Combine(root,"..","screens")).FullName;
            var area=new Rectangle(0,0,1440,960);
            bool quick=Environment.GetCommandLineArgs().Contains("render");
            if(Environment.GetCommandLineArgs().Contains("stress")){
                var ui=InterfaceValues.Default.Copy();
                ui.Set("text",125);ui.Set("action",20);ui.Set("body",20);ui.Set("caption",19);
                ui.Set("section",23);ui.Set("tracking",.8);ui.Set("input",27);ui.Set("density",80);
                ui.Set("lineSpace",1);ui.Set("space",1);
                string path=Path.Combine(settings,"interface-m1.txt");
                File.WriteAllText(path,ui.Export());
                File.WriteAllText(Path.Combine(settings,"settings.ini"),"[Lite]\r\nMode=2\r\nFontIndex=11\r\n");
                try{
                    foreach(string lang in new[]{"ru","de","zh-CN"}){
                        foreach(string kind in new[]{"pdf","retry","areas","limit","connect","switch","disconnect"}){
                            using var d=Build(kind,lang,area);d.Show();Application.DoEvents();
                            foreach(var v in new[]{(96,1440,960),(144,840,520),(192,860,630),(144,570,360)}){
                                scope=$"{lang} stress {kind} {v.Item1} {v.Item2}";
                                var size=new Rectangle(0,0,v.Item2,v.Item3);
                                d.Arrange(size,v.Item1);Application.DoEvents();
                                Validate(d,kind,size,v.Item1,lang=="ru");
                            }
                            d.Hide();
                        }
                    }
                }finally{File.WriteAllText(path,InterfaceValues.Default.Export());}
                Console.WriteLine($"Stress {layouts} layouts, {count} checks OK at max type and min field/density.");
                return;
            }
            // The compact worker reads the same profile as the main window.
            // Exercise both halves of the generated palette, including old IDs.
            for(int id=0;id<WorkerPalette.Colors.Length/6;id++)foreach(int mode in new[]{1,2}){
                string ini=$"[Lite]\r\nMode={mode}\r\nTheme={id}\r\nFontIndex=11\r\n";
                File.WriteAllText(Path.Combine(settings,"settings.ini"),ini);
                using var faces=new DialogFonts();
                int start=id*6+(mode==1?3:0);
                Color Tone(int channel)=>ColorTranslator.FromWin32(WorkerPalette.Colors[start+channel]);
                var expected=new Palette(Tone(0),Tone(1),Tone(2),mode==1,id==14);
                TunePalette(expected);
                var p=faces.Colors;
                Check(p.paper==expected.paper&&p.card==expected.card&&p.ink==expected.ink&&p.accent==expected.accent,
                    $"worker theme {id} mode {mode}");
            }
            const string alternate="[Lite]\r\nMode=1\r\nPaletteSide=2\r\nTheme=14\r\nOtherTheme=16\r\nOtherAccent=197121\r\n";
            foreach(string extra in new[]{"","OtherBackground=16777216\r\nOtherForeground=16777217\r\n"}){
                File.WriteAllText(Path.Combine(settings,"settings.ini"),alternate+extra);
                using var defaults=new DialogFonts();
                Check(defaults.Colors.ink==ColorTranslator.FromWin32(WorkerPalette.Colors[14*6+4])&&
                    defaults.Colors.accent==ColorTranslator.FromWin32(WorkerPalette.Colors[14*6+5]),"invalid secondary palette ignored");
            }
            File.WriteAllText(Path.Combine(settings,"settings.ini"),alternate+"OtherBackground=16777216\r\nOtherForeground=16777216\r\n");
            using(var faces=new DialogFonts())
                Check(faces.Colors.ink==ColorTranslator.FromWin32(WorkerPalette.Colors[16*6+4])&&
                    faces.Colors.accent.ToArgb()==Color.FromArgb(1,2,3).ToArgb(),"independent light palette and accent");
            foreach(string lang in new[]{"ru","de","en","fr","es","zh-CN"}){
                foreach(string theme in new[]{"dark","light"}){
                    bool show=lang=="ru"||(lang=="zh-CN"||lang=="de")&&theme=="dark";
                    if(quick&&!show)continue;
                    Console.WriteLine("Checking "+lang+" "+theme);
                    File.WriteAllText(Path.Combine(settings,"settings.ini"),"[Lite]\r\nMode="+(theme=="dark"?2:1)+"\r\nFontIndex=11\r\n");
                    foreach(string kind in new[]{"pdf","retry","areas","limit","connect","switch","disconnect"}){
                        using var dialog=Build(kind,lang,area);
                        if(show){dialog.Show();Application.DoEvents();}else _=dialog.Handle;
                        foreach(int dpi in new[]{96,144,192}){
                            scope=$"{lang} {kind} {theme} {dpi}";
                            dialog.Arrange(area,dpi);
                            dialog.PerformLayout();if(show)Application.DoEvents();
                            Validate(dialog,kind,area,dpi,lang=="ru"||(lang=="zh-CN"||lang=="de")&&dpi==144&&theme=="dark");
                        }
                        var narrow=new Rectangle(-570,0,570,360);
                        scope=$"{lang} {kind} {theme} small";dialog.Arrange(narrow,144);dialog.PerformLayout();if(show)Application.DoEvents();
                        Validate(dialog,kind,narrow,144,lang=="ru"&&theme=="dark");
                        if(lang=="ru"&&theme=="dark"){
                            Check(Key(dialog,Keys.Escape),"Escape unhandled");
                            Check(dialog.DialogResult==DialogResult.Cancel,"Escape cancellation");
                            dialog.Hide();
                        }
                    }
                }
            }
            foreach(string kind in new[]{"pdf","retry","areas","limit","connect","switch","disconnect"}){
                scope=kind+" enter";
                using var d=Build(kind,"ru",area);
                d.Show();Application.DoEvents();
                Check(Key(d,Keys.Enter),"Enter unhandled");
                Check(d.DialogResult==(Browser(kind)?DialogResult.Cancel:kind=="retry"||kind=="areas"?DialogResult.Yes:DialogResult.OK),"Enter default action "+d.DialogResult);
                d.Hide();
            }
            foreach(string kind in new[]{"connect","disconnect","switch"}){
                scope=kind+" confirm";
                using var d=Build(kind,"ru",area);
                d.Show();Application.DoEvents();
                var confirm=All(d).OfType<DesktopButton>().Single(b=>b.DialogResult==DialogResult.OK);
                confirm.PerformClick();
                Check(d.DialogResult==DialogResult.OK,"explicit approval");
                d.Hide();
            }
            bool blocked=false;
            try{using var d=WorkerDialog.Connection("en","Chrome","a\nb","path",false,area);}
            catch(ArgumentException){blocked=true;}
            Check(blocked,"misleading path");
            Console.WriteLine($"{layouts} layouts / {count} checks OK. Isolated desktop, two palettes, 96/144/192 DPI, 570x360, Escape/Enter/PageDown/PageUp.");
        }
    }
 }
}
