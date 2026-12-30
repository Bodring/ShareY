using System;
using System.IO;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private Bitmap recordSnapshot;
    private string snapshotDisplay;
    private Rectangle snapshotBounds,monitorTile,recordBox;
    private RectangleF recordRegion,firstRegion;
    private Point recordAnchor;
    private int recordGrip,recordEpoch;
    private bool movieGif,wholeScreen,previewRequest,displayLost;
    private bool RecordingPage=>page=="record"&&draft.Length==0;
    private static readonly RectangleF defaultRegion=new RectangleF(.19f,.18f,.62f,.62f);
    private void DropRecordScreen(bool keepGeometry=false){
        recordEpoch++;recordGrip=0;recordAnchor=Point.Empty;
        recordSnapshot?.Dispose();recordSnapshot=null;
        monitorTile=recordBox=Rectangle.Empty;
        if(!keepGeometry){snapshotDisplay=null;snapshotBounds=Rectangle.Empty;recordRegion=defaultRegion;}
    }
    private void HideRecordScreen(){
        // Keep the area the user just adjusted. Only its coordinates
        // are needed for recording or for returning to the display map.
        DropRecordScreen(true);focusId="rec-preview";Invalidate();
    }
    private void CheckRecordDisplay(){
        if(snapshotDisplay!=null&&!screensNow.Any(m=>m.DeviceName==snapshotDisplay&&m.Bounds==snapshotBounds)){
            DropRecordScreen();displayLost=true;
            Notice(T("Расположение мониторов изменилось. Выберите экран ещё раз."));
        }
    }
    private void RecordingDisplay(){
        SendTargets();
        MenuAt("rec-displays",screensNow.Select(m=>(MonitorName(m)+"   "+Resolution(m),(Action)(()=>ChooseRecordDisplay(m)),m==ActiveScreen)));
    }
    [DllImport("user32.dll",EntryPoint="GetDC")] private static extern IntPtr DisplayDC(IntPtr hwnd);
    [DllImport("user32.dll",EntryPoint="ReleaseDC")] private static extern int ReleaseDisplay(IntPtr hwnd,IntPtr dc);
    [DllImport("gdi32.dll")] private static extern int SetStretchBltMode(IntPtr dc,int mode);
    [DllImport("gdi32.dll")] private static extern bool StretchBlt(IntPtr dest,int dx,int dy,int dw,int dh,IntPtr src,int sx,int sy,int sw,int sh,uint op);
    // Only a single scaled frame is held. It is local to this page, never
    // recorded by the gallery, persisted or supplied to an external module.
    private Bitmap Snapshot(Screen display){
        var bounds=display.Bounds;
        double ratio=Math.Min(1,Math.Min(960d/bounds.Width,680d/bounds.Height));
        int w=Math.Max(1,(int)Math.Round(bounds.Width*ratio)),h=Math.Max(1,(int)Math.Round(bounds.Height*ratio));
        var image=new Bitmap(w,h,PixelFormat.Format32bppRgb);
        try{
            using(var g=Graphics.FromImage(image)){
#if PREVIEW_TEST
                if(Program.Quiet){
                    g.Clear(Color.FromArgb(37,39,52));
                    g.FillRectangle(Brushes.SlateGray,w/5,h/5,3*w/5,3*h/5);
                    return image;
                }
#endif
                var src=DisplayDC(IntPtr.Zero);
                if(src==IntPtr.Zero)throw new IOException();
                try{
                    var dst=g.GetHdc();
                    try{
                        SetStretchBltMode(dst,4);
                        if(!StretchBlt(dst,0,0,w,h,src,bounds.X,bounds.Y,bounds.Width,bounds.Height,0x00CC0020))
                            throw new IOException();
                    }finally{g.ReleaseHdc(dst);}
                }finally{ReleaseDisplay(IntPtr.Zero,src);}
            }
            return image;
        }catch{image.Dispose();throw;}
    }
    private async Task ShowRecordScreen(){
        if(previewRequest||recording||displayLost||!RecordingPage)return;
        var display=ActiveScreen;
        if(display==null)throw new ApplicationException("Выбранный монитор недоступен.");
        string id=display.DeviceName;Rectangle bounds=display.Bounds;
        bool hide=!Program.Quiet;
        bool keep=id==snapshotDisplay&&bounds==snapshotBounds;
        previewRequest=true;DropRecordScreen(keep);int epoch=recordEpoch;
        try{
            if(hide){Hide();await Task.Delay(95);if(closing)return;DwmFlush();}
            if(epoch!=recordEpoch||!ready||!RecordingPage||closing)return;
            if(!Screen.AllScreens.Any(m=>m.DeviceName==id&&m.Bounds==bounds)){
                displayLost=true;throw new ApplicationException("Расположение мониторов изменилось. Выберите экран ещё раз.");
            }
            recordSnapshot=Snapshot(display);snapshotBounds=bounds;selectedDisplay=snapshotDisplay=id;
            if(!keep)recordRegion=defaultRegion;
        }finally{
            previewRequest=false;
            if(!closing&&ready){
                if(hide){Show();Activate();}
                Invalidate();
            }
        }
    }
    private static RectangleF ClampRegion(float left,float top,float width,float height){
        width=Math.Min(1,Math.Max(.02f,width));height=Math.Min(1,Math.Max(.02f,height));
        return new RectangleF(Math.Max(0,Math.Min(1-width,left)),Math.Max(0,Math.Min(1-height,top)),width,height);
    }
    private void BeginFrame(Point p){
        int left=Math.Abs(p.X-recordBox.Left),right=Math.Abs(p.X-recordBox.Right);
        int top=Math.Abs(p.Y-recordBox.Top),bottom=Math.Abs(p.Y-recordBox.Bottom);
        // On a small selection both edges may be within reach. Pick the nearer one.
        recordGrip=(Math.Min(left,right)>8?0:left<=right?1:2)|(Math.Min(top,bottom)>8?0:top<=bottom?4:8);
        if(!Rectangle.Inflate(recordBox,8,8).Contains(p)||recordGrip==0&&!recordBox.Contains(p))recordGrip=32;
        else if(recordGrip==0)recordGrip=16;
        if(recordGrip==32)p=new Point(Math.Max(monitorTile.Left,Math.Min(monitorTile.Right,p.X)),
                                      Math.Max(monitorTile.Top,Math.Min(monitorTile.Bottom,p.Y)));
        firstRegion=recordRegion;recordAnchor=p;Capture=true;focusId="rec-frame";pressed=null;
    }
    private void DragFrame(Point p){
        if(monitorTile.Width<1||monitorTile.Height<1||recordSnapshot==null)return;
        float dx=(p.X-recordAnchor.X)/(float)monitorTile.Width,dy=(p.Y-recordAnchor.Y)/(float)monitorTile.Height;
        var r=firstRegion;
        if(recordGrip==16)recordRegion=ClampRegion(r.X+dx,r.Y+dy,r.Width,r.Height);
        else if(recordGrip==32){
            float a=(recordAnchor.X-monitorTile.X)/(float)monitorTile.Width,b=(recordAnchor.Y-monitorTile.Y)/(float)monitorTile.Height;
            float u=Math.Max(0,Math.Min(1,a+dx)),v=Math.Max(0,Math.Min(1,b+dy));
            recordRegion=ClampRegion(Math.Min(a,u),Math.Min(b,v),Math.Abs(u-a),Math.Abs(v-b));
        }else{
            float left=(recordGrip&1)!=0?Math.Max(0,Math.Min(r.Right-.02f,r.X+dx)):r.X;
            float right=(recordGrip&2)!=0?Math.Min(1,Math.Max(left+.02f,r.Right+dx)):r.Right;
            float top=(recordGrip&4)!=0?Math.Max(0,Math.Min(r.Bottom-.02f,r.Y+dy)):r.Y;
            float bottom=(recordGrip&8)!=0?Math.Min(1,Math.Max(top+.02f,r.Bottom+dy)):r.Bottom;
            recordRegion=ClampRegion(left,top,right-left,bottom-top);
        }
        Invalidate();
    }
    private bool FrameKey(Keys key){
        if(!RecordingPage||focusId!="rec-frame"||recordSnapshot==null||wholeScreen)return false;
        var name=key&Keys.KeyCode;
        float x=name==Keys.Left?-.01f:name==Keys.Right?.01f:0,y=name==Keys.Up?-.01f:name==Keys.Down?.01f:0;
        if(x==0&&y==0)return false;
        var r=recordRegion;
        recordRegion=(key&Keys.Shift)!=0?ClampRegion(r.X,r.Y,r.Width+x,r.Height+y):ClampRegion(r.X+x,r.Y+y,r.Width,r.Height);
        Invalidate();return true;
    }
    private void StartRecording(){
        if(displayLost)throw new ApplicationException("Расположение мониторов изменилось. Выберите экран ещё раз.");
        string target="";
        RectangleF? geometry=null;
        if(snapshotDisplay!=null){
            if(!monitors.TryGetValue(snapshotDisplay,out var display)||display.Bounds!=snapshotBounds||
               !Screen.AllScreens.Any(s=>s.DeviceName==snapshotDisplay&&s.Bounds==snapshotBounds)){
                displayLost=true;DropRecordScreen();
                throw new ApplicationException("Расположение мониторов изменилось. Выберите экран ещё раз.");
            }
            target=snapshotDisplay;
            if(!wholeScreen)geometry=recordRegion;
        }else if(wholeScreen)target=ActiveScreen?.DeviceName??throw new ApplicationException("Выбранный монитор недоступен.");
        int action=movieGif?113:112;
        DropRecordScreen();Guard(()=>RunCommand(action,target,geometry));
    }
    private void DrawRecordScreen(Rectangle area){
        if(area.Width<2||area.Height<2)return;
        // Keep the toolbar stable while switching between the diagram and a still.
        // Even at the edges of the monitor a grip must remain visible and clickable.
        bool preview=recordSnapshot!=null;
        int inset=Math.Max(9,Inset(14)),gap=Math.Max(6,RowSpace()),h=FieldHeight;
        int top=area.Top+Math.Max(9,Inset(12)),right=area.Right-inset;
        int end=right-(preview?h+gap:0),available=end-area.X-inset-gap;
        string name=preview?(displayLost||ActiveScreen==null?T("Монитор"):MonitorName(ActiveScreen)):T("Выбор монитора");
        string update=preview?"Обновить":"Показать экран";
        int desired=Measure(T(update),13,false,"action")+(preview?46:24);
        int labelWidth=Measure(name,13,false,"action")+32;
        bool compact=preview&&desired+labelWidth>available;
        int pw=compact?h:Math.Min(Math.Max(104,desired),available-Math.Min(labelWidth,available/2));
        var select=R(area.X+inset,top,Math.Min(available-pw,Math.Max(96,labelWidth)),h);
        Button("rec-displays",select,name,RecordingDisplay,null,null,!previewRequest);
        Label(name,R(select.X+5,top,select.Width-28,h),13,c.ink,role:"action",rowSize:compact?0:13);
        Arrow(select.Right-13,top+h/2);
        var show=R(end-pw,top,pw,h);
        bool enabled=!previewRequest&&!displayLost&&ActiveScreen!=null;
        if(compact){
            Button("rec-preview",show,T(update),()=>Guard(ShowRecordScreen),c.button,c.line,enabled);
            IconAt("refresh",show.X+(h-16)/2,top+(h-16)/2);
        }else Command("rec-preview",show,preview?"refresh":null,update,()=>Guard(ShowRecordScreen),enabled,rowSize:13);
        if(!preview){
            DrawDisplayMap(R(area.X,show.Bottom+6,area.Width,area.Bottom-show.Bottom-11));
            return;
        }
        var hide=R(right-h,top,h,h);
        Button("rec-hide",hide,T("Скрыть экран"),HideRecordScreen,c.button,c.line,!previewRequest);
        int cx=hide.Left+h/2,cy=top+h/2;
        Line(cx-5,cy-5,cx+5,cy+5,c.ink);Line(cx-5,cy+5,cx+5,cy-5,c.ink);
        int y=show.Bottom+Math.Max(10,gap);
        DrawSnapshot(R(area.X+inset,y,area.Width-2*inset,area.Bottom-y-inset));
    }
    private void DrawSnapshot(Rectangle area){
        if(area.Width<1||area.Height<1)return;
        var source=recordSnapshot;
        double ratio=Math.Min(area.Width/(double)source.Width,area.Height/(double)source.Height);
        int w=Math.Max(1,(int)Math.Round(source.Width*ratio)),h=Math.Max(1,(int)Math.Round(source.Height*ratio));
        monitorTile=R(area.X+(area.Width-w)/2,area.Y+(area.Height-h)/2,w,h);
        var hit=Rectangle.Inflate(monitorTile,5,5);
        if(Painting(hit))canvas.DrawImage(source,D(monitorTile));
        if(wholeScreen)return;
        var r=recordRegion;
        recordBox=Rectangle.FromLTRB(monitorTile.X+(int)Math.Round(w*r.X),monitorTile.Y+(int)Math.Round(h*r.Y),
            monitorTile.X+(int)Math.Round(w*r.Right),monitorTile.Y+(int)Math.Round(h*r.Bottom));
        if(Painting(hit)){
            var state=canvas.Save();
            try{
                canvas.ExcludeClip(D(recordBox));
                Fill(monitorTile,Color.FromArgb(93,7,12,36));
            }finally{canvas.Restore(state);}
            using(var pen=new Pen(Color.White,Math.Max(1,Px(1))){DashStyle=DashStyle.Dot})canvas.DrawRectangle(pen,D(recordBox));
            foreach(int x in new[]{recordBox.Left,recordBox.Right})
                foreach(int y in new[]{recordBox.Top,recordBox.Bottom})Box(R(x-4,y-4,8,8),2,Color.White);
        }
        Register("rec-frame",hit,T("Рамка записи"),()=>FocusSpot(spots.FirstOrDefault(s=>s.id=="rec-start")));
    }
 }
}
