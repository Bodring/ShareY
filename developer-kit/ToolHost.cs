using System;
using System.Drawing;
using System.Windows.Forms;
using System.Globalization;
using System.Runtime.InteropServices;

internal static class ToolHost {
    [DllImport("kernel32.dll")] private static extern bool SetDefaultDllDirectories(uint flags);
    internal static string Language {get; private set;}
    internal static Color Paper, Ink, Accent, Surface, Secondary;
    internal static float Zoom;
    internal static string Pick(string ru, string en, string de, string es, string fr, string zh) {
        switch(Language) {
            case "ru":return ru;
            case "de":return de;
            case "es":return es;
            case "fr":return fr;
            case "zh-CN":return zh;
            default:return en;
        }
    }
    [STAThread] private static void Main() {
        SetDefaultDllDirectories(0x1000);
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        Language = Environment.GetEnvironmentVariable("SHAREY_LANG") ?? CultureInfo.CurrentUICulture.TwoLetterISOLanguageName;
        bool light = Environment.GetEnvironmentVariable("SHAREY_THEME")=="light";
        Paper = light ? Color.FromArgb(246,247,250) : Color.FromArgb(23,25,29);
        Ink = light ? Color.FromArgb(30,34,43) : Color.FromArgb(244,246,248);
        Surface = light ? Color.White : Color.FromArgb(38,41,48);
        Secondary = light ? Color.FromArgb(72,78,90) : Color.FromArgb(196,201,210);
        int n;
        string hex = Environment.GetEnvironmentVariable("SHAREY_ACCENT");
        Accent = hex!=null && hex.Length==6 && int.TryParse(hex,NumberStyles.HexNumber,CultureInfo.InvariantCulture,out n)
            ? Color.FromArgb(255,Color.FromArgb(n)) : Color.FromArgb(113,187,255);
        Zoom = int.TryParse(Environment.GetEnvironmentVariable("SHAREY_SCALE"),out n) && n>=75 && n<=200 ? n/100f : 1f;
        using(Form window = new Form()) {
            window.Text=ToolTitle.Localized();
            window.StartPosition=FormStartPosition.CenterScreen;
            window.SuspendLayout();
            window.BackColor=Paper;
            window.ForeColor=Ink;
            window.Font=new Font("Segoe UI",10.5f*Zoom);
            window.ClientSize=new Size((int)(560*Zoom),(int)(390*Zoom));
            window.MinimumSize=new Size((int)(440*Zoom),(int)(290*Zoom));
            window.Padding=new Padding((int)(20*Zoom));
            Tool.Build(window);
            window.AutoScaleDimensions=new SizeF(96f,96f);
            window.AutoScaleMode=AutoScaleMode.Dpi;
            window.ResumeLayout(true);
            Application.Run(window);
        }
    }
}
