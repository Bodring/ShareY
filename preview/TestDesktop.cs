#if PREVIEW_TEST
using System;
using System.Drawing;
using System.Linq;
using System.IO;
using System.Windows.Forms;
using System.Text;
using System.Runtime.InteropServices;
using System.Threading.Tasks;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Font.Name is a GDI+ request. Check what Windows actually selected in
    // the GDI context used to paint labels, including the realised weight.
    [DllImport("gdi32.dll",CharSet=CharSet.Unicode)] private static extern int GetTextFaceW(IntPtr dc,int capacity,StringBuilder text);
    [DllImport("gdi32.dll")] private static extern bool GetTextMetricsW(IntPtr dc,[Out] int[] metrics);
    [DllImport("gdi32.dll")] private static extern IntPtr SelectObject(IntPtr dc,IntPtr obj);
    [DllImport("gdi32.dll")] private static extern bool DeleteObject(IntPtr obj);
    [DllImport("gdi32.dll")] private static extern IntPtr CreateRectRgn(int left,int top,int right,int bottom);
    [DllImport("user32.dll")] private static extern int GetWindowRgn(IntPtr hwnd,IntPtr region);
    private static Region WindowShape(Control popup){
        var hrgn=CreateRectRgn(0,0,0,0);
        try{return GetWindowRgn(popup.Handle,hrgn)>0?Region.FromHrgn(hrgn):null;}
        finally{DeleteObject(hrgn);}
    }
    private static Bitmap MenuFrame(ContextMenuStrip popup){
        var b=new Bitmap(popup.Width,popup.Height);
        popup.DrawToBitmap(b,new Rectangle(Point.Empty,b.Size));
        // DrawToBitmap renders the entire client even outside the window region.
        using(var shape=WindowShape(popup))
        using(var g=Graphics.FromImage(b)){
            if(shape!=null){
                g.ExcludeClip(shape);g.CompositingMode=System.Drawing.Drawing2D.CompositingMode.SourceCopy;
                g.FillRectangle(Brushes.Transparent,popup.ClientRectangle);
            }
        }
        return b;
    }
    [DllImport("gdi32.dll")] private static extern uint GetFontData(IntPtr dc,uint table,uint offset,byte[] data,uint length);
    private static string FontSignature(IntPtr dc){
        uint length=GetFontData(dc,0,0,null,0);
        if(length==0||length>16*1024*1024)return "";
        var data=new byte[length];
        if(GetFontData(dc,0,0,data,length)!=length)throw new IOException("GDI font data");
        return FontSignature(data);
    }
    private static string FontSignature(byte[] data){
        using(var hash=System.Security.Cryptography.SHA256.Create())return BitConverter.ToString(hash.ComputeHash(data)).Replace("-","");
    }
    private (string family,int weight,int height,string signature) Realized(Font font){
        using(var g=surface.Begin()){
            var handle=DesktopText.MakeHandle(font);var dc=g.GetHdc();
            var previous=SelectObject(dc,handle);
            try{
                var text=new StringBuilder(64);var metrics=new int[16];
                if(previous==IntPtr.Zero||GetTextFaceW(dc,text.Capacity,text)==0||!GetTextMetricsW(dc,metrics))
                    throw new InvalidOperationException();
                return (text.ToString(),metrics[7],metrics[0],FontSignature(dc));
            }finally{SelectObject(dc,previous);g.ReleaseHdc(dc);DeleteObject(handle);}
        }
    }
    private void CheckFaces(int index,string tag,Action<bool,string> check){
        var name=familyNames[index];
        var prefix=Path.Combine(Program.Home,"Fonts",name.Replace(" ",""));
        string regular=prefix+"-Regular.ttf",semi=prefix+"-SemiBold.ttf";
        bool packaged=new[]{11,16,18,19,25}.Contains(index);
        string normalHash=packaged?FontSignature(File.ReadAllBytes(regular)):null;
        string boldHash=packaged&&File.Exists(semi)?FontSignature(File.ReadAllBytes(semi)):normalHash;
        foreach(int size in new[]{12,14,16,26}){
            var text=Realized(Face(size,false,"body"));var heading=Realized(Face(size,true,"body"));
            bool same=text.family==name&&heading.family.StartsWith(name,StringComparison.OrdinalIgnoreCase);
            if(packaged)same&=text.signature==normalHash&&heading.signature==boldHash;
            if(index==11||index==16)same&=text.weight==400&&heading.weight==600&&text.height==heading.height;
            if(index==18||index==25)same&=text.weight==heading.weight;
            check(same,$"Font {tag} {name} {size}px GDI {text.family} {text.weight}/{text.height} {heading.family} {heading.weight}/{heading.height} packaged={packaged}");
        }
    }
    private void CheckFrame(Action<bool,string> check,string tag,string dir){
        // Non-client messages go only to this invisible fixture. The test
        // never sends system input or captures other applications.
        IntPtr Pack(Point p)=>(IntPtr)((p.X&65535)|((p.Y&65535)<<16));
        var max=spots.Single(s=>s.id=="max").r;
        var center=new Point(Px(max.Left+max.Width/2),Px(max.Top+max.Height/2));
        var screen=Pack(PointToScreen(center));
        check(SendMessage(Handle,0x84,IntPtr.Zero,screen)==(IntPtr)9&&FrameHit(new Point(1,1))==13&&
              FrameHit(new Point(ClientSize.Width-1,ClientSize.Height-1))==17,"HTMAXBUTTON and resize corners "+tag);
        SendMessage(Handle,0x86,IntPtr.Zero,IntPtr.Zero);
        SendMessage(Handle,0x85,(IntPtr)1,IntPtr.Zero);
        using(var image=new Bitmap(Width,Height,System.Drawing.Imaging.PixelFormat.Format24bppRgb)){
            bool painted;
            using(var g=Graphics.FromImage(image)){
                var dc=g.GetHdc();try{painted=PrintWindow(Handle,dc,0);}finally{g.ReleaseHdc(dc);}
            }
            bool fits=painted&&ClientSize==Size;
            int edge=c.frame.ToArgb();
            for(int k=1;k<=Px(4);k++){
                for(int xx=Px(12);xx<Width-Px(12);xx+=37)
                    fits&=image.GetPixel(xx,k).ToArgb()==edge&&image.GetPixel(xx,Height-k-1).ToArgb()==edge;
                for(int yy=Px(12);yy<Height-Px(12);yy+=37)
                    fits&=image.GetPixel(k,yy).ToArgb()==edge&&image.GetPixel(Width-k-1,yy).ToArgb()==edge;
            }
            image.Save(Path.Combine(dir,"inactive-"+tag+".png"),System.Drawing.Imaging.ImageFormat.Png);
            check(fits,"WM_NCACTIVATE and WM_NCPAINT keep four edges in palette "+tag);
        }
        SendMessage(Handle,0x86,(IntPtr)1,IntPtr.Zero);
        var normal=Bounds;
        SendMessage(Handle,0xA1,(IntPtr)9,screen);
        SendMessage(Handle,0x202,IntPtr.Zero,Pack(center));
        check(WindowState==FormWindowState.Maximized&&pressed==null,"maximize via nonclient down, client up "+tag);
        WindowState=FormWindowState.Normal;Bounds=normal;Refresh();
        SendMessage(Handle,0xA1,(IntPtr)9,screen);Capture=false;
        check(pressed==null&&WindowState==FormWindowState.Normal,"interrupted maximize click cancels "+tag);
    }
    private void CheckActionRow(double factor,Action<bool,string> check){
        int h=(int)Math.Round(36*factor);
        var regular=InterfaceFont(14,false,"action",factor);
        var selected=InterfaceFont(14,true,"action",factor);
        var smaller=InterfaceFont(13,false,"action",factor);
        using(var image=new Bitmap(640,h+6,System.Drawing.Imaging.PixelFormat.Format32bppRgb))
        using(var g=Graphics.FromImage(image)){
            var box=R(0,3,image.Width,h);
            foreach(bool han in new[]{false,true})
            foreach(var kind in new[]{RowCase.Normal,RowCase.Mixed,RowCase.Capitals,RowCase.Latin,RowCase.Acronyms}){
                int axis=desktopText.Baseline(g,regular,h,han,kind);
                bool OnRow(string text,Font font)=>desktopText.Print(g,text,font,box,Color.White,1,true,regular,han,kind)
                    &&desktopText.LastBaseline==box.Y+axis;
                bool ok=kind==RowCase.Capitals?OnRow("MP4",selected)&&OnRow("GIF",regular):
                    kind==RowCase.Mixed||kind==RowCase.Acronyms?OnRow(han?"自动":"Авто",selected)&&OnRow("PNG",regular)&&OnRow("JPEG",smaller):
                    han?OnRow("带标注",regular)&&OnRow("提取文字",smaller)&&OnRow("更多",selected):
                    OnRow("Считать QR",regular)&&OnRow("Copy",smaller)&&OnRow("Öffnen",selected)&&
                    OnRow("Más",regular)&&OnRow("Équilibré",selected);
                check(axis>0&&axis<h&&ok,"shared button baseline "+factor+" "+kind+" han="+han);
            }
        }
    }
    private void CheckRowText(int index,string tag,Action<bool,string> check,Action<string> say){
        // Measure visible text on a real GDI surface, not the nominal height
        // of the font. This is the pair of labels in the Startup details row.
        string[] lines={"Сведения об автозапуске","Выключен","Startup details","Dateiformat","Captura de región",
            "Réglages avancés","启动信息","25 кадров/с","MP4","100%"};
        foreach(double factor in index==11&&tag.StartsWith("96-")?new[]{.9,1,1.25,1.5,1.75,2}:new[]{baseScale}){
            if(index==11)CheckActionRow(factor,check);
            int w=(int)Math.Round(268*factor),h=(int)Math.Round(RowHeight(53)*factor*ui.Factor("density"));
            var box=R(0,0,w,h*lines.Length);
            using(var dest=surface.Begin())
            using(var dc=new BufferDC(dest,box.Size))
            using(var image=new Bitmap(w,box.Height,System.Drawing.Imaging.PixelFormat.Format32bppRgb)){
                using(var g=dc.Begin()){
                    g.Clear(Color.Black);
                    for(int k=0;k<lines.Length;k++){
                        var font=InterfaceFont(k==0?15:14,k==0,k==0?"label":"body",factor);
                        if(!desktopText.Print(g,lines[k],font,R(0,h*k,w,h),Color.White,0))throw new IOException("GDI row sample");
                    }
                }
                using(var g=Graphics.FromImage(image))dc.Draw(g,box);
                var bits=image.LockBits(box,System.Drawing.Imaging.ImageLockMode.ReadOnly,image.PixelFormat);
                var row=new byte[w*4];
                double[] offsets=new double[lines.Length];
                try{
                    for(int k=0;k<lines.Length;k++){
                        double weight=0,sum=0;
                        for(int y=0;y<h;y++){
                            Marshal.Copy(IntPtr.Add(bits.Scan0,bits.Stride*(k*h+y)),row,0,row.Length);
                            int value=0;
                            for(int x=0;x<row.Length;x+=4)value+=row[x]+row[x+1]+row[x+2];
                            sum+=(y+.5)*value;weight+=value;
                        }
                        offsets[k]=sum/weight-h*.5;
                    }
                }finally{image.UnlockBits(bits);}
                say("Ink offsets "+familyNames[index]+" "+factor.ToString("0.00",System.Globalization.CultureInfo.InvariantCulture)+" "+string.Join(" ",offsets.Select(a=>a.ToString("+0.00;-0.00;0.00",System.Globalization.CultureInfo.InvariantCulture))));
                check(offsets.All(v=>Math.Abs(v)<=Math.Max(1.3,1.15*factor)),"optical rows centered "+tag+" "+index+" "+factor);
                if(index==11)
                    check(offsets.Take(2).All(v=>Math.Abs(v)<=Math.Max(1.05,.8*factor)),"startup label and state centered "+tag+" "+factor);
            }
        }
    }
    private async Task TestDesktop(Action<bool,string> check,Action<string> say,Action<string> snap,Action<Keys> key,
                                  Func<Func<bool>,Task> until,string dir){
        if(!Program.Quiet||Value("Keys")!=0||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        var original=Bounds;
        try{
            foreach(var display in Screen.AllScreens.OrderBy(s=>s.Bounds.Width)){
                Location=new Point(display.WorkingArea.Left+10,display.WorkingArea.Top+10);
                await Task.Delay(180);SetMinimum();
                var dpi=GetDpiForWindow(Handle);
                string tag=dpi+"-"+display.Bounds.Width;
                int savedMode=Value("Mode");
                try{
                    if(savedMode!=1){Apply(("Mode",1));await until(()=>Value("Mode")==1&&c.light);}
                    foreach(bool gallery in new[]{false,true}){
                        Size=new Size(Px(gallery?798:1110),Px(gallery?646:790));
                        Navigate(gallery?"gallery":"label");LayoutSearch();Refresh();
                        await until(()=>!refreshActive&&pendingPictures.Count==0);
                        string name="search-"+(gallery?"gallery-":"commands-")+tag;
                        string title=T(gallery?"Поиск в галерее":"Поиск команд, настроек и файлов");
                        hoverId="search";Refresh();snap(name+"-hover");hoverId=null;
                        key(Keys.Control|(gallery?Keys.F:Keys.K));Refresh();
                        check(search.Visible&&search.AccessibleName==title&&c.LightPaper&&
                            search.BackColor.ToArgb()==Color.White.ToArgb()&&D(SearchTextArea).Contains(search.Bounds)&&
                            search.Left==D(SearchTextArea).Left&&Contrast(searchHint,search.BackColor)>=4.5,
                            "light search matches header "+name);
                        snap(name+"-empty");
                        search.Text=title;Refresh();snap(name+"-matching");
                        search.Text=gallery?"Пример":T("Захват");Refresh();
                        check(draft==search.Text&&search.BackColor.ToArgb()==c.SearchSurface.ToArgb()&&
                            (!gallery||GalleryQuery==draft),"typing in "+name);
                        snap(name+"-typed");
                        key(Keys.Escape);Refresh();
                        check(!search.Visible&&draft.Length==0,"restore placeholder "+name);
                    }
                }finally{
                    ClearSearch();Navigate("label");
                    if(savedMode!=1){Apply(("Mode",savedMode));await until(()=>Value("Mode")==savedMode);}
                }
                Size=new Size(Px(1176),Px(886));
                Navigate("colors");Refresh();snap("tall-"+tag);
                CheckFrame(check,tag,dir);
                foreach(int height in new[]{886,783,610,474}){
                    Height=Px(height);Refresh();
                    var selected=spots.Single(s=>s.id=="nav-section-colors");
                    check(selected.r.Height==NavHeight&&sectionArea.Contains(selected.r),"stable section at "+height+" "+tag);
                    var nav=spots.Where(s=>s.id.StartsWith("nav-")&&(!s.section||sectionArea.Contains(s.r))).ToArray();
                    check(nav.All(s=>s.r.Height==NavHeight)&&nav.Zip(nav.Skip(1),(a,b)=>b.r.Top-a.r.Top).All(d=>d==SectionStep||d>=SectionStep+GroupGap),
                        "shared baseline grid across main, settings and pinned actions "+height+" "+tag);
                    if(height>=783)check(sectionMax==0,"whole sidebar fits with equal spacing "+height+" "+tag);
                    say($"Sections {tag} {logicalH} row={selected.r.Height} current={sectionArea.Contains(selected.r)} scroll={sectionScroll}/{sectionMax}");
                    if(height==783)snap("short-"+tag);
                }
                MoveSections(0);Refresh();int bodyScroll=scroll;
                var mid=D(sectionArea);
                for(int j=0;j<12;j++)OnMouseWheel(new MouseEventArgs(MouseButtons.None,0,mid.X+10,mid.Top+10,-5));
                check(sectionScroll==SectionStep&&bodyScroll==scroll,"precision wheel scrolls one sidebar row "+tag);
                Size=new Size(Px(1110),Px(790));Navigate("settings");Refresh();
                await until(()=>!systemWaiting);Refresh();snap("row-labels-"+tag);
                int oldSidebar=Value("SidebarSlim");
                try{
                    Apply(("SidebarSlim",1));await until(()=>Value("SidebarSlim")==1);LayoutSearch();Refresh();
                    var toggle=spots.Single(s=>s.id=="collapse").r;
                    check(rail==56&&toggle.X+toggle.Width/2==28&&spots.Where(s=>s.id.StartsWith("nav-")).All(s=>
                        s.r.X==toggle.X&&s.r.Width==toggle.Width),"collapsed buttons match toggle centre and hit width "+tag);
                    snap("sidebar-slim-"+tag);
                }finally{
                    Apply(("SidebarSlim",oldSidebar));await until(()=>Value("SidebarSlim")==oldSidebar);LayoutSearch();Refresh();
                }
                Navigate("profiles");Refresh();snap("all-profiles-"+tag);
                Size=new Size(Px(1110),Px(790));Navigate("look");await until(()=>look!=null&&!lookPending);
                foreach(int i in fontChoices){
                    ChangeLook("FontIndex",i);Refresh();
                    CheckFaces(i,tag,check);
                    CheckRowText(i,tag,check,say);
                    snap("font-"+tag+"-"+i);
                }
                Navigate("label");Refresh();
                await TestTuning(tag,check,say,snap,key,dir);
                Navigate("label");Refresh();
                foreach(string id in new[]{"profile","window","monitor","search"}){
                    QueueHint(spots.Single(s=>s.id==id));
                    check(!hintTimer.Enabled&&hoverHelp=="","no duplicate hint "+id);
                }
                var initial=sheet;
                OnNative(Event.Color,0xD89862,0,"#6298D8");Refresh();snap("color-status-"+tag);
                check(!statusRect.IsEmpty&&initial==sheet&&sheet.Contains(statusRect)&&sheet.Bottom-statusRect.Bottom==14&&
                    notice.Contains("#6298D8")&&noticeTimer.Enabled,"status overlays inner sheet without changing height "+tag);
                key(Keys.Escape);Refresh();
                check(statusRect.IsEmpty&&sheet==initial,"no permanent footer "+tag);
                var priorSize=Size;
                try{
                    Size=new Size(Px(610),Px(540));Refresh();
                    var compactSheet=sheet;
                    const string longStatus="Настройки профиля «Рабочий стол с двумя мониторами» сохранены для новых снимков.";
                    Notice(longStatus,true);Refresh();
                    check(statusRect.Height>36&&sheet.Contains(statusRect)&&sheet.Bottom-statusRect.Bottom==14,
                        "two-line warning within compact sheet "+tag);
                    var sample=new PreferenceEdit();
                    changes.Add(sample);
                    try{
                        Notice(longStatus);undoPrompt=true;Refresh();
                        var action=spots.Single(s=>s.id=="undo-choice");
                        check(statusRect.Height>40&&sheet==compactSheet&&sheet.Contains(statusRect)&&statusRect.Contains(action.r)&&
                            Math.Abs(action.r.Top+action.r.Height/2-statusRect.Top-statusRect.Height/2)<=1,
                            "two lines reserve space for Ctrl+Z with no footer "+tag);
                        snap("status-two-lines-"+tag);
                        key(Keys.Escape);Refresh();
                        check(statusRect.IsEmpty&&!spots.Any(s=>s.id=="undo-choice"),"dismissal removes the full status and undo action "+tag);
                    }finally{changes.Remove(sample);undoPrompt=false;}
                }finally{Size=priorSize;Refresh();}
                focusId="profile";
                ProfileMenu();await Task.Delay(75);
                popup.Items[1].Select();popup.Refresh();
                Refresh();
                check(!popup.ShowItemToolTips&&popup.Items[1].Height>=Px(60)&&popup.Items[2].Height==popup.Items[1].Height&&
                      RectangleToScreen(ClientRectangle).Contains(popup.Bounds)&&hoverHelp=="","airy profile menu stays in client "+tag);
                using(var clip=WindowShape(popup)){
                    int r=popup.Width-1,bottom=popup.Height-1;
                    check(clip!=null&&popup.ClientSize==popup.Size&&!clip.IsVisible(0,0)&&!clip.IsVisible(r,0)&&
                        !clip.IsVisible(r,bottom)&&!clip.IsVisible(0,bottom)&&clip.IsVisible(r/2,bottom)&&clip.IsVisible(0,bottom/2),
                        "popup has a single clipped client border, no square window corners "+tag);
                }
                using(var b=MenuFrame(popup)){
                    InspectMenu(popup,b,true,tag,check);
                    b.Save(Path.Combine(dir,"profiles-"+tag+".png"),System.Drawing.Imaging.ImageFormat.Png);
                    using(var full=new Bitmap(ClientSize.Width,ClientSize.Height))
                    using(var graphics=Graphics.FromImage(full)){
                        surface.Draw(graphics,ClientRectangle);
                        graphics.DrawImageUnscaled(b,PointToClient(popup.Location));
                        full.Save(Path.Combine(dir,"profile-in-window-"+tag+".png"),System.Drawing.Imaging.ImageFormat.Png);
                    }
                }
                say($"Popup {tag} {popup.Bounds} client={RectangleToScreen(ClientRectangle)} row={popup.Items[1].Bounds} pad={popup.Padding}");
                popup.Close();await Task.Delay(50);
                VideoMenu("MP4Fps");
                popup.Items[0].Select();popup.Refresh();
                check(popup.Items.Count==6&&popup.Items.Cast<ToolStripItem>().All(item=>item.Height>=Px(40)),"frame rate menu spacing "+tag);
                using(var clip=WindowShape(popup)){
                    int r=popup.Width-1,bottom=popup.Height-1;
                    check(clip!=null&&popup.ClientSize==popup.Size&&!clip.IsVisible(0,0)&&!clip.IsVisible(r,0)&&
                        !clip.IsVisible(r,bottom)&&!clip.IsVisible(0,bottom)&&clip.IsVisible(r/2,bottom)&&clip.IsVisible(0,bottom/2),
                        "popup has a single clipped client border, no square window corners "+tag);
                }
                using(var b=MenuFrame(popup)){
                    InspectMenu(popup,b,false,tag,check);
                    b.Save(Path.Combine(dir,"fps-"+tag+".png"),System.Drawing.Imaging.ImageFormat.Png);
                }
                popup.Close();await Task.Delay(50);
                await CheckWindowDesign(check,until,dir,tag);
            }
        }finally{Navigate("label");Bounds=original;}
    }
    private void CheckMenuCorners(DesktopMenu menu,Bitmap image,Action<bool,string> check,string tag){
        int r=menu.OuterRadius,w=image.Width,h=image.Height;
        using(var region=WindowShape(menu)){
            bool same=region!=null||r==0;
            for(int y=0;y<=r&&same;y++)for(int x=0;x<=r&&same;x++){
                bool solid=region?.IsVisible(x,y)??true;
                foreach(int xx in new[]{x,w-1-x})foreach(int yy in new[]{y,h-1-y}){
                    if((region?.IsVisible(xx,yy)??true)!=solid||(image.GetPixel(xx,yy).A!=0)!=solid)same=false;
                }
            }
            check(same&&menu.ItemRadius==Math.Max(0,r-menu.Inset)&&r==Px(ui.Segments)&&
                (r==0||region!=null&&region.IsVisible(r,0)&&region.IsVisible(0,r)&&
                 (r<2||!region.IsVisible(0,0))),"mirrored pixel cutouts and shared radii "+tag);
        }
        if(menu.Items.Count>0&&menu.Items[0].Bounds.Y>0){
            var first=menu.Items[0].Bounds;var last=menu.Items[menu.Items.Count-1].Bounds;
            check(first.Top+menu.EdgeInset==menu.Inset&&h-last.Bottom+menu.EdgeInset==menu.Inset&&first.X==menu.Inset
                  &&w-first.Right==menu.Inset,"same highlight inset on all sides "+tag);
        }
    }
    private void InspectMenu(ContextMenuStrip menu,Bitmap bitmap,bool profiles,string tag,Action<bool,string> check){
        CheckMenuCorners((DesktopMenu)menu,bitmap,check,tag);
        var rows=menu.Items.Cast<MenuItemView>().ToArray();
        var current=rows.Single(i=>i.Checked);var over=rows.Single(i=>i.Selected);
        string kind=(profiles?"profiles ":"values ")+tag;
        var dividers=rows.Where(i=>i.LineY>=0).ToArray();
        check(dividers.Length==(profiles?1:0),"only semantic groups have rules "+kind);
        foreach(var item in dividers){
            int y=item.LineY,x=((DesktopMenu)menu).SeparatorInset,right=bitmap.Width-x-1;
            Func<int,int> pixel=i=>bitmap.GetPixel(i,y).ToArgb();
            check(pixel(x)==pixel(right)&&pixel(x)!=pixel(x-1)&&pixel(x-1)==pixel(right+1),"equal edge insets "+kind);
        }
        int middle(ToolStripItem row)=>row.Bounds.Top+row.Height/2;
        int dot=current.Bounds.Left+Px(12),far=over.Bounds.Right-Px(6);
        int at(ToolStripItem row,int x)=>bitmap.GetPixel(x,middle(row)).ToArgb();
        check(at(current,dot)==c.accent.ToArgb()&&at(current,far)==c.card.ToArgb()&&at(over,far)!=at(current,far)
              &&at(over,dot)==at(over,far),"persistent selected dot and independent hover "+kind);
    }
 }
}
#endif
