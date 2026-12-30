using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // Keep WinForms menu navigation, focus return, dismissal, scrolling and
    // accessible commands. Only measure and draw the rows ourselves.
    private sealed class MenuRow {
        internal readonly string title,detail,icon,shortcut;
        internal readonly Action run;
        internal bool current,divider;
        internal List<MenuRow> children;
        internal MenuRow(string name,Action action,bool selected=false,string detail=null,string icon=null,string keys=null){
            title=name;run=action;current=selected;this.detail=detail;this.icon=icon;shortcut=keys;
        }
    }
    private sealed class MenuItemView : ToolStripMenuItem {
        private readonly Shell host;
        private readonly MenuRow row;
        private readonly bool mark,iconColumn;
        private readonly Size preferred;
        private readonly Bitmap picture;
        private readonly double factor,fontZoom;
        private readonly DesktopText labels;
        private int S(double n)=>(int)Math.Round(n*factor);
        private int Icon=>host.MenuIcon(fontZoom);
        private int ItemCorner=>((DesktopMenu)Owner).ItemRadius;
        internal int LineY=>row.divider?Bounds.Top+S(6):-1;
        private Font MenuFont(int size,bool strong=false)=>host.FaceAtMenu(size,strong,fontZoom);
        internal MenuItemView(Shell shell,MenuRow value,int width,int height,DesktopMenu menu,bool marks,bool icons){
            host=shell;row=value;mark=marks;factor=menu.ScaleFactor;iconColumn=icons;
            labels=menu.Labels;fontZoom=menu.FontZoom;
            Text=value.title.Replace("&","&&");Enabled=value.run!=null||row.children!=null;
            AccessibleName=value.title;AccessibleDescription=value.detail??value.shortcut;
            Checked=value.current;

            if(row.icon!=null&&row.icon!="qr")picture=host.pack==0&&Icon==16&&host.icons.TryGetValue((row.icon,0),out var icon)&&icon.Size==new Size(16,16)?
                (Bitmap)icon.Clone():host.Glyph(row.icon,Icon);
            Padding=Padding.Empty;Margin=new Padding(S(9),0,S(9),0);
            AutoSize=false;Size=preferred=new Size(width,height);
        }
        public override Size GetPreferredSize(Size proposed)=>preferred;
        protected override void OnDropDownOpened(EventArgs e){base.OnDropDownOpened(e);Invalidate();}
        protected override void OnDropDownClosed(EventArgs e){base.OnDropDownClosed(e);Invalidate();}
        private void DrawQR(Graphics g,int x,int y,Color ink){
            int u=Math.Max(1,(int)Math.Round(Icon/9d));
            int left=x+(Icon-u*7)/2,top=y-u*7/2;
            using(var brush=new SolidBrush(ink)){
                int[] map={119,85,119,0,87,53,103};
                for(int i=0;i<7;i++)for(int j=0;j<7;j++)
                    if((map[i]&(64>>j))!=0)g.FillRectangle(brush,left+j*u,top+i*u,u,u);
            }
        }
        protected override void Dispose(bool disposing){
            if(disposing){picture?.Dispose();if(row.children!=null&&HasDropDownItems)DropDown.Dispose();}
            base.Dispose(disposing);
        }
        protected override void OnPaint(PaintEventArgs e){
            var g=e.Graphics;var colors=host.c;
            int w=Width,h=Height,top=row.divider?S(12):0;
            int mid=(top+h)/2,x=S(mark?29:12),right=w-S(13);
            g.SmoothingMode=SmoothingMode.AntiAlias;
            // The active choice stays visible even when another item has focus.
            // A row owns its entire hit area, including the air around the highlight.
            if(Selected&&Enabled){
                var menu=(DesktopMenu)Owner;
                int inset=Math.Max(1,S(2));
                int above=Owner.Items[0]==this?menu.EdgeInset:inset;
                int below=Owner.Items[Owner.Items.Count-1]==this?menu.EdgeInset:inset;
                using(var path=Rounded(R(0,top+above,w,h-top-above-below),ItemCorner))
                using(var fill=new SolidBrush(colors.LightPaper?colors.HoverFill(colors.card,colors.ink,.07):
                    Blend(colors.card,colors.ink,colors.light?.065:.07)))
                    g.FillPath(fill,path);
            }
            if(row.current){
                float d=Math.Max(4,(float)factor*5);
                using(var brush=new SolidBrush(colors.accentText))
                    g.FillEllipse(brush,(float)(12.5*factor)-d/2,mid-d/2,d,d);
            }
            if(iconColumn){
                if(picture!=null)g.DrawImageUnscaled(picture,x,mid-picture.Height/2);
                else if(row.icon=="qr")DrawQR(g,x,mid,colors.sub);
                x+=Icon+S(host.IconDistance);
            }
            if(row.children!=null){
                bool left=DropDown.Visible&&Owner!=null&&DropDown.Left<Owner.Left;
                int x0=right-S(left?2:6),leg=S(4);
                using(var pen=new Pen(colors.ink,Math.Max(1,(float)(colors.Metrics["arrow"]*factor)))){
                    pen.StartCap=pen.EndCap=LineCap.Round;pen.LineJoin=LineJoin.Round;
                    g.DrawLines(pen,new[]{new Point(x0,mid-leg),new Point(x0+(left?-leg:leg),mid),new Point(x0,mid+leg)});
                }
                right-=S(21);
            }else if(row.shortcut!=null){
                var font=MenuFont(13);int size=labels.Width(g,row.shortcut,font)+S(2);
                labels.Print(g,row.shortcut,font,R(right-size,top,size,h-top),colors.sub,2,true);
                right-=size+S(16);
            }
            if(right<=x)return;
            var foreground=Enabled?colors.ink:colors.muted;
            var regular=MenuFont(14);
            if(row.detail==null){
                labels.Print(g,row.title,regular,R(x,top,right-x,h-top),foreground,0,true);
            }else{
                var title=MenuFont(14,true);
                PrintPair(labels,g,R(x,top,right-x,h-top),row.title,row.detail,title,regular,
                    foreground,colors.sub,factor,host.LineGap);
            }
        }
    }
    private sealed class MenuRenderer : ToolStripProfessionalRenderer {
        internal MenuRenderer(Palette palette):base(new MenuColors(palette)){RoundedEdges=false;}
        protected override void OnRenderToolStripBorder(ToolStripRenderEventArgs e){}
        protected override void OnRenderToolStripBackground(ToolStripRenderEventArgs e){
            using(var brush=new SolidBrush(e.ToolStrip.BackColor))
                e.Graphics.FillRectangle(brush,e.ToolStrip.ClientRectangle);
        }
    }
    private sealed class DesktopMenu : ContextMenuStrip {
        private readonly Palette colors;
        private readonly int radius;
        private readonly Shell host;
        private readonly double factor;
        internal double ScaleFactor=>factor;
        internal readonly double FontZoom;
        internal readonly DesktopText Labels;
        internal int SeparatorInset=>(int)Math.Round(4*factor);
        internal int OuterRadius=>radius;
        internal readonly int Inset,EdgeInset,ItemRadius;
        internal DesktopMenu(Shell owner,Palette palette,int inset,int radius,double scale,double fontZoom){
            factor=scale;
            FontZoom=fontZoom;
            Labels=fontZoom==owner.baseScale?owner.desktopText:new DesktopText{Tracking=palette.Metrics["tracking"]*fontZoom};
            Inset=inset;
            EdgeInset=Math.Max(0,Math.Min(inset-2,(int)Math.Round(2*scale)));
            ItemRadius=InterfaceValues.InsetRadius(radius,inset);
            host=owner;
            colors=palette;this.radius=radius;
            ShowImageMargin=ShowCheckMargin=ShowItemToolTips=DropShadowEnabled=false;
            ForeColor=palette.ink;BackColor=palette.card;Padding=new Padding(inset);
            Renderer=new MenuRenderer(palette);
        }
        protected override void Dispose(bool disposing){
            if(disposing&&Labels!=host.desktopText)Labels.Dispose();
            base.Dispose(disposing);
        }
        protected override CreateParams CreateParams {
            get{
                var cp=base.CreateParams;
                // Only the single client stroke should outline this popup.
                cp.Style&=~0x00c00000;   // WS_BORDER | WS_DLGFRAME
                cp.ExStyle&=~0x00020301; // static, client and window edges, dialog frame
                return cp;
            }
        }
        private void Shape()=>ClipCorners(this,radius);
        protected override void OnHandleCreated(EventArgs e){
            base.OnHandleCreated(e);
            int rounded=1,dark=colors.light?0:1,noBorder=-2;
            DwmSetWindowAttribute(Handle,20,ref dark,4);
            DwmSetWindowAttribute(Handle,33,ref rounded,4);
            DwmSetWindowAttribute(Handle,34,ref noBorder,4);
            Shape();
        }
        protected override void OnOpened(EventArgs e){
            base.OnOpened(e);
            // A drop-down can restore its own region during initial layout.
            Shape();
        }
        protected override void OnSizeChanged(EventArgs e){base.OnSizeChanged(e);Shape();}
        protected override void OnPaint(PaintEventArgs e){
            base.OnPaint(e);
            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            using(var pen=colors.OutlinePen(colors.line,factor,divider:true)){
                if(pen!=null)foreach(ToolStripItem item in Items){
                    if(!(item is MenuItemView entry)||!entry.Visible)continue;
                    int y=entry.LineY;
                    if(y<=0||y>=ClientSize.Height)continue;
                    e.Graphics.DrawLine(pen,SeparatorInset,y,ClientSize.Width-1-SeparatorInset,y);
                }
            }
            using(var path=Rounded(ClientRectangle,radius))
            using(var p=host.Stroke(colors.line,1,false,true))if(p!=null)e.Graphics.DrawPath(p,path);
        }
    }
    private int MenuIcon(double factor)=>(int)Math.Round(factor*(Tuned?ui.Int("icon"):16));
    private Font FaceAtMenu(int size,bool strong,double fontZoom)=>InterfaceFont(size,strong,"popup",fontZoom);
    private DesktopMenu CreateMenu(Form owner,List<MenuRow> rows,double factor,int fitWidth=0,double? textScale=null){
        // Row geometry includes density. Text, tracking and icons follow the
        // owning window's font zoom, even for flyouts on a different monitor.
        double fontZoom=textScale??(owner==this?baseScale:factor);
        int S(int n)=>(int)Math.Round(factor*n);
        bool check=rows.Any(row=>row.current||row.detail!=null);
        bool icons=rows.Any(row=>row.icon!=null);
        int gap=Math.Max(2,(int)Math.Round(InterfaceValues.GroupInset*ui.Factor("menuPad")*factor));
        int width=S(rows.Any(r=>r.detail!=null)?402:176);
        var menu=new DesktopMenu(this,c,gap,ui.GroupRadius(factor),factor,fontZoom){Font=FaceAtMenu(14,false,fontZoom)};
        using(var g=owner.CreateGraphics()){
            foreach(var row in rows){
                int title=menu.Labels.Width(g,row.title,FaceAtMenu(14,row.detail!=null,fontZoom));
                int detail=menu.Labels.Width(g,row.detail,menu.Font);
                int key=row.children!=null?S(21):row.shortcut==null?0:menu.Labels.Width(g,row.shortcut,FaceAtMenu(13,false,fontZoom))+S(24);
                int columns=S(check?29:12)+S(15)+(icons?MenuIcon(fontZoom)+S(IconDistance):0);
                width=Math.Max(width,Math.Max(title,detail)+key+columns);
            }
        }
        int cap=Math.Min(owner.ClientSize.Width,Screen.FromControl(owner).WorkingArea.Width)-S(32);
        width=fitWidth>0?Math.Max(1,fitWidth-2*gap):Math.Max(S(100),Math.Min(Math.Min(width,S(510)),cap));
        menu.MinimumSize=new Size(width+gap*2,0);
        menu.MaximumSize=new Size(width+gap*2,0);
        menu.SuspendLayout();
        foreach(var row in rows){
            int height=row.detail!=null?66:43;
            if(Tuned)height=row.detail!=null?ui.Int("menuTwo"):ui.Int("menuRow");
            int min=Math.Max(menu.Font.Height,icons?MenuIcon(fontZoom):0)+S(10);
            if(row.detail!=null)min=Math.Max(min,PairHeight(FaceAtMenu(14,true,fontZoom),menu.Font,factor,LineGap));
            int h=Math.Max(S(height),min)+(row.divider?S(12):0);

            var item=new MenuItemView(this,row,width,h,menu,check,icons);
            if(row.children!=null)item.DropDown=CreateMenu(owner,row.children,factor,textScale:fontZoom);
            int edge=gap-menu.EdgeInset-2;
            item.Margin=new Padding(gap,row==rows[0]?edge:0,gap,row==rows[rows.Count-1]?edge:0);
            if(row.run!=null)item.Click+=(s,e)=>{try{row.run();owner.Invalidate();}catch(Exception ex){Problem(ex);}};
            menu.Items.Add(item);
        }
        menu.ResumeLayout();
#if PREVIEW_TEST
        if(Program.Quiet)menu.Opacity=0;
#endif
        return menu;
    }
    private static void OpenMenu(Form owner,ContextMenuStrip menu,Rectangle anchor,bool right,int gap){
        var screen=owner.RectangleToScreen(anchor);
        var work=Screen.FromRectangle(screen).WorkingArea;
        var available=Rectangle.Intersect(owner.RectangleToScreen(owner.ClientRectangle),work);
        var size=menu.GetPreferredSize(Size.Empty);size.Width=menu.MinimumSize.Width;
        if(available.Width<size.Width+2*gap)available=work;
        int x=right||screen.Left+size.Width>available.Right-gap?screen.Right-size.Width:screen.Left;
        x=Math.Max(available.Left+gap,Math.Min(x,available.Right-gap-size.Width));
        int y=screen.Bottom+gap;
        if(y+size.Height>work.Bottom&&screen.Top-gap-size.Height>=work.Top)y=screen.Top-gap-size.Height;
        menu.Show(owner,owner.PointToClient(new Point(x,y)));
    }
    private void MenuRows(string id,List<MenuRow> rows){
        CancelHint();
        var anchor=spots.LastOrDefault(x=>x.id==id);
        var bounds=anchor==null?new Rectangle(PointToClient(Cursor.Position),Size.Empty):D(anchor.r);
        popup?.Dispose();popup=null;
        if(rows.Count==0)return;
        var menu=popup=CreateMenu(this,rows,scale);
        menu.Closed+=(s,e)=>{
            if(!closing&&IsHandleCreated)BeginInvoke(new Action(()=>{
                if(popup==menu&&!menu.Visible){popup=null;menu.Dispose();if(anchor!=null)DirtySpot(anchor);}
            }));
        };
        OpenMenu(this,menu,bounds,id=="profile"||anchor!=null&&anchor.r.Width>300&&anchor.body,Px(4));
    }
 }
}
