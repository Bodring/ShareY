using System;
using System.Collections.Generic;
using System.IO;
using System.Drawing;
using System.Drawing.Text;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
#if PREVIEW_ENGINE
using System.Windows.Forms;
#endif

namespace ShareYPreview {
 internal static partial class LocalAsset {
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode)]
    private static extern uint GetDriveType(string root);
    internal static string Check(string input,bool directory){
        if(string.IsNullOrWhiteSpace(input)||input.Length<4||input.Length>=260||input[1]!=':'||input[2]!='\\'||
           input.IndexOf(':',2)>=0||input.IndexOfAny(Path.GetInvalidPathChars())>=0)throw new InvalidDataException();
        string path=Path.GetFullPath(input);
        if(!path.Equals(input,StringComparison.OrdinalIgnoreCase))throw new InvalidDataException();
        uint kind=GetDriveType(path.Substring(0,3));
        if(kind!=3&&kind!=2&&kind!=6)throw new InvalidDataException(); // fixed, removable, RAM
        if(!directory){
            var f=new FileInfo(path);
            if(!f.Exists||(f.Attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline|FileAttributes.Directory))!=0)throw new InvalidDataException();
        }
        for(var d=directory?new DirectoryInfo(path):Directory.GetParent(path);d!=null;d=d.Parent)
            if(!d.Exists||(d.Attributes&(FileAttributes.ReparsePoint|FileAttributes.Offline))!=0)throw new InvalidDataException();
        return path;
    }
 }
 internal sealed partial class Shell {
#if PREVIEW_ENGINE
    private static readonly string FontHome=Path.GetFullPath(Path.Combine(AppContext.BaseDirectory,".."));
    private static readonly string FontProfile=Path.Combine(FontHome,"Data");
    // Browser setup, PDF page selection, scrolling capture and recovery are
    // hosted by the separate .NET worker. Load only what the dialog uses.
    internal sealed class DialogFonts : IDisposable {
        [DllImport("kernel32.dll",CharSet=CharSet.Unicode)]
        private static extern uint GetPrivateProfileString(string section,string key,string fallback,StringBuilder result,int length,string path);
        private readonly PrivateTypeface body,heading;
        internal readonly Font Text,Title,ActionFont;
        internal readonly Palette Colors;
        internal DialogFonts(bool titles=false){
            string path=Path.Combine(FontProfile,"settings.ini");
            string Read(string key){
                var value=new StringBuilder(68);
                GetPrivateProfileString("Lite",key,"",value,value.Capacity,path);
                return value.ToString();
            }
            PrivateTypeface ReadFace(string prefix,int fallback){
                if(!int.TryParse(Read(prefix+"FontIndex"),out int index)||index>=familyNames.Length||index<0)index=fallback;
                string hash=Read((prefix==""?"Body":prefix)+"FontSHA256");
                if(hash.Length!=64||!hash.All(Uri.IsHexDigit))hash=null;
                if(prefix!=""&&(hash!=null?hash==body.Digest:index<0||index==body.Index&&body.Digest==null))return null;
                return new PrivateTypeface(index,FontPath(hash),hash);
            }
            body=ReadFace("",11);
            if(titles)heading=ReadFace("Heading",-1);
            var metrics=InterfaceValues.FromProfile(FontProfile);
            Font Face(PrivateTypeface family,string role,int nominal,bool strong=false)=>
                family.Get((float)(metrics.TextSize(role,nominal)*.75),metrics.Weight(role,strong),GraphicsUnit.Point);
            Text=Face(body,"body",14);ActionFont=Face(body,"action",14);
            if(titles)Title=Face(heading??body,"section",16,true);
            int Setting(string key,int fallback)=>int.TryParse(Read(key),out int n)?n:fallback;
            int mode=Setting("Mode",0);
            bool day=mode==1||mode==0&&SystemDay;
            int savedSide=Setting("PaletteSide",0);
            bool other=(savedSide==1||savedSide==2)&&savedSide!=(day?1:2);
            string side=other?"Other":"";
            int theme=Setting(side+"Theme",-1),count=WorkerPalette.Colors.Length/6;
            int bg=Setting(side+"Background",-1),fg=Setting(side+"Foreground",-1),brand=Setting(side+"Accent",-1);
            // Match loadPaletteSide: a partial secondary palette is not saved.
            // Take the current family with automatic colours on its other side.
            if(other&&((uint)theme>=count||(uint)bg>16777216||(uint)fg>16777216||(uint)brand>16777216)){
                theme=Setting("Theme",14);bg=fg=brand=16777216;
            }
            if((uint)theme>=count)theme=14;
            bool standard=theme==14;
            Color Tone(int value,int index){
                if(value<0||value>=16777216)return ColorTranslator.FromWin32(WorkerPalette.Colors[theme*6+(day?3:0)+index]);
                standard=false;return ColorTranslator.FromWin32(value);
            }
            Colors=new Palette(Tone(bg,0),Tone(fg,1),Tone(brand,2),day,standard){
                ActionFace=ActionFont,Metrics=metrics};
            TunePalette(Colors);
        }
        // Owner-drawn dialogs measure and paint in device pixels, just like M1.
        internal Font PixelFace(string role,int nominal,bool strong=false){
            var metrics=Colors.Metrics;
            var family=role=="section"?(heading??body):body;
            return family.Get(metrics.PhysicalFont(role,nominal,Colors.Zoom),metrics.Weight(role,strong));
        }
        internal void Apply(Form form){
            form.BackColor=Colors.paper;form.ForeColor=Colors.ink;
            void Fit(){
                Colors.Zoom=form.DeviceDpi/96d;
                StyleWindow(form.Handle,Colors.light);
            }
            if(form.IsHandleCreated)Fit();
            form.HandleCreated+=(s,e)=>Fit();
            form.DpiChanged+=(s,e)=>Colors.Zoom=e.DeviceDpiNew/96d;
            void Format(Control container){
                foreach(Control item in container.Controls){
                    if(item is DesktopButton button){
                        bool primary=button==form.AcceptButton;
                        button.Font=ActionFont;button.BackColor=primary?Colors.accent:Colors.button;
                        button.ForeColor=primary?Colors.onAccent:Colors.ink;
                        if(button.AutoSize)button.MinimumSize=new Size(0,Colors.Metrics.Height(Colors.Metrics.Density));
                    }else if(item is TextBoxBase||item is NumericUpDown){
                        item.BackColor=Colors.field;item.ForeColor=Colors.ink;
                        if(item is NumericUpDown number)
                            foreach(Control child in number.Controls)if(!(child is TextBoxBase))child.Controls.Add(new SpinGlyphs(Colors));
                    }else if(item is Label label){
                        label.BackColor=Colors.paper;label.ForeColor=Colors.ink;
                    }else if(item is Panel)Format(item);
                }
            }
            Format(form);
        }
        public void Dispose(){ActionFont?.Dispose();Title?.Dispose();Text?.Dispose();heading?.Dispose();body.Dispose();}
    }
#else
    private static string FontHome=>Program.Home;
    private static string FontProfile=>Program.Profile;
#endif
    private static readonly string[] familyNames={"Segoe UI","Segoe UI Variable Text","Arial","Calibri","Candara","Tahoma","Verdana",
        "Trebuchet MS","Georgia","Consolas","Microsoft YaHei UI","Inter","Roboto","Open Sans","Noto Sans","PT Sans","IBM Plex Sans",
        "Aptos","Ubuntu Mono","JetBrains Mono","Pixelify Sans","Tiny5","Comic Sans MS","Segoe UI","GNF","IBM Plex Mono"};
    private static readonly int[] fontChoices={11,0,16,5,25,18,19,22,10};
    private sealed class PrivateTypeface : IDisposable {
        [DllImport("gdi32.dll",CharSet=CharSet.Unicode)]
        private static extern int AddFontResourceEx(string file,uint flags,IntPtr reserved);
        [DllImport("gdi32.dll",CharSet=CharSet.Unicode)]
        private static extern bool RemoveFontResourceEx(string file,uint flags,IntPtr reserved);
        private const uint PrivateOnly=0x10|0x20;
        private readonly List<string> added=new List<string>();
        private PrivateFontCollection families;
        private FontFamily normal,heavy;
        internal string Name;
        internal readonly int Index;
        internal readonly string Digest;
        internal PrivateTypeface(int index,string path,string hash){
            Index=index;Digest=hash;
            Name=index>=0&&index<familyNames.Length?familyNames[index]:"Segoe UI";
            if(index==24)Name="Segoe UI"; // GNF is a display-only editor face.
            try{
                if(path!=null){
                    using(var lease=OpenFont(path,hash))Add(path);
                }else if(hash!=null){
                    throw new FileNotFoundException();
                }else if(index==11||index==16||index==18||index==19||index==25){
                    string basis=Path.Combine(FontHome,"Fonts",Name.Replace(" ",""));
                    Add(basis+"-Regular.ttf");
                    if(index==11||index==16||index==19)Add(basis+"-SemiBold.ttf");
                }
                if(families==null)return;
                foreach(var family in families.Families){
                    if(heavy==null&&(family.Name.EndsWith(" SemiBold",StringComparison.OrdinalIgnoreCase)||
                        family.Name.Equals("IBM Plex Sans SmBld",StringComparison.OrdinalIgnoreCase)))heavy=family;
                    else if(normal==null)normal=family;
                    else family.Dispose();
                }
                if(normal==null){normal=heavy;heavy=null;}
                if(normal==null)throw new InvalidDataException();
                Name=normal.Name;
            }catch{Dispose();Name="Segoe UI";}
        }
        private void Add(string path){
            LocalAsset.Check(path,false);
            if(new FileInfo(path).Length>16*1024*1024||AddFontResourceEx(path,PrivateOnly,IntPtr.Zero)==0)throw new InvalidDataException();
            added.Add(path);
            if(families==null)families=new PrivateFontCollection();
            families.AddFontFile(path);
        }
        internal Font Get(float size,bool strong,GraphicsUnit unit=GraphicsUnit.Pixel){
            var family=strong&&heavy!=null?heavy:normal;
            if(family==null){
                if(Name=="Segoe UI")return new Font(strong?"Segoe UI Semibold":Name,size,FontStyle.Regular,unit);
                return new Font(Name,size,strong?FontStyle.Bold:FontStyle.Regular,unit);
            }
            // A one-file private family has no second cut. GDI+ reports Bold
            // as available even when it would just thicken the regular glyphs.
            FontStyle style=FontStyle.Regular;
            if(!family.IsStyleAvailable(style)){
                foreach(var test in new[]{FontStyle.Regular,FontStyle.Bold,FontStyle.Italic,FontStyle.Bold|FontStyle.Italic})
                    if(family.IsStyleAvailable(test)){style=test;break;}
            }
            return new Font(family,size,style,unit);
        }
        public void Dispose(){
            normal?.Dispose();heavy?.Dispose();normal=heavy=null;
            families?.Dispose();families=null;
            foreach(var file in added)RemoveFontResourceEx(file,PrivateOnly,IntPtr.Zero);
            added.Clear();
        }
    }
    private static FileStream OpenFont(string file,string hash){
        string ext=Path.GetExtension(file).ToLowerInvariant();
        if(ext!=".ttf"&&ext!=".otf")throw new InvalidDataException();
        var stream=new FileStream(LocalAsset.Check(file,false),FileMode.Open,FileAccess.Read,FileShare.Read);
        try{
            if(stream.Length<12||stream.Length>16*1024*1024)throw new InvalidDataException();
            if(hash!=null){
                using(var sha=SHA256.Create())
                    if(!BitConverter.ToString(sha.ComputeHash(stream)).Replace("-","").Equals(hash,StringComparison.OrdinalIgnoreCase))throw new InvalidDataException();
                stream.Position=0;
            }
            return stream;
        }catch{stream.Dispose();throw;}
    }
    private static string FontPath(string hash){
        if(hash==null||hash.Length!=64||!hash.All(Uri.IsHexDigit))return null;
        try{
            var root=LocalAsset.Check(Path.Combine(FontProfile,"Fonts"),true);
            return Directory.EnumerateFiles(root,hash+"_*").Take(8).FirstOrDefault(f=>f.Length>=root.Length+78);
        }catch{return null;}
    }
 }
}
