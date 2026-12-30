using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    // One transform for the virtual desktop, including negative origins,
    // vertical arrangements and displays above or to the left of the primary.
    private static Rectangle[] DisplayTiles(Rectangle[] bounds,Rectangle area){
        if(bounds.Length==0||area.Width<1||area.Height<1)return Array.Empty<Rectangle>();
        var desktop=bounds.Aggregate(Rectangle.Union);
        if(desktop.Width<1||desktop.Height<1)return Array.Empty<Rectangle>();
        double ratio=Math.Min(area.Width/(double)desktop.Width,area.Height/(double)desktop.Height);
        double dx=area.X+(area.Width-desktop.Width*ratio)/2,dy=area.Y+(area.Height-desktop.Height*ratio)/2;
        int X(int x)=>(int)Math.Round(dx+(x-desktop.X)*ratio);
        int Y(int y)=>(int)Math.Round(dy+(y-desktop.Y)*ratio);
        return bounds.Select(b=>{
            int x=X(b.Left),y=Y(b.Top),w=X(b.Right)-x,h=Y(b.Bottom)-y;
            int edge=Math.Max(0,Math.Min(3,Math.Min(w,h)/10));
            return R(x+edge,y+edge,Math.Max(1,w-2*edge),Math.Max(1,h-2*edge));
        }).ToArray();
    }
    private void ChooseRecordDisplay(Screen display){
        if(!monitors.TryGetValue(display.DeviceName,out var current)||current.Bounds!=display.Bounds){
            DropRecordScreen();displayLost=true;
            throw new ApplicationException("Расположение мониторов изменилось. Выберите экран ещё раз.");
        }
        if(snapshotDisplay!=current.DeviceName)DropRecordScreen();
        displayLost=false;selectedDisplay=current.DeviceName;Invalidate();
    }
    // Keep the display number away from the dashed crop border, even when
    // a narrow selection crosses the centre of the monitor.
    private static Rectangle MonitorNumber(Rectangle tile,Rectangle region){
        var inner=Inside(tile,2);
        if(region.Width>=32&&region.Height>=30)return Inside(region,2);
        var left=region.Left-tile.Left;var right=tile.Right-region.Right;
        var above=region.Top-tile.Top;var below=tile.Bottom-region.Bottom;
        if(Math.Max(left,right)>=30){
            if(left>right)inner.Width=left-4;
            else{inner.X=region.Right+2;inner.Width=right-4;}
        }else if(Math.Max(above,below)>=30){
            if(above>below)inner.Height=above-4;
            else{inner.Y=region.Bottom+2;inner.Height=below-4;}
        }
        return inner;
    }
    private void DrawDisplayMap(Rectangle area){
        var current=ActiveScreen;
        bool cropped=current!=null&&!displayLost&&!wholeScreen&&snapshotDisplay==current.DeviceName;
        var tiles=DisplayTiles(screensNow.Select(s=>s.Bounds).ToArray(),R(area.X+18,area.Y+2,area.Width-36,area.Height-(cropped?48:35)));
        for(int i=0;i<tiles.Length;i++){
            var tile=tiles[i];
            var screen=screensNow[i];
            bool selected=!displayLost&&current==screen;
            string id="rec-screen-"+i;
            Color tone=selected?c.accentText:c.sub;
            string name=MonitorName(screen)+" · "+Resolution(screen);
            Button(id,tile,name,()=>ChooseRecordDisplay(screen),selected?c.LightPaper?c.active:Blend(c.card,c.accent,.16):c.button,
                selected?c.accent:Blend(c.button,c.sub,.45),!previewRequest);
            var number=Inside(tile,2);
            if(selected&&!wholeScreen&&tile.Width>=42&&tile.Height>=38){
                var box=snapshotDisplay==screen.DeviceName?recordRegion:defaultRegion;
                var region=R(tile.X+(int)Math.Round(box.X*tile.Width),tile.Y+(int)Math.Round(box.Y*tile.Height),
                    (int)Math.Round(box.Width*tile.Width),(int)Math.Round(box.Height*tile.Height));
                region.Intersect(Inside(tile,1));
                if(region.Width>=8&&region.Height>=8&&Painting(tile)){
                    number=MonitorNumber(tile,region);
                    using(var p=new Pen(tone,Math.Max(1,Px(1))){DashStyle=DashStyle.Dash})canvas.DrawRectangle(p,D(region));
                }
            }
            if(tile.Width>18&&tile.Height>19)
                Label((i+1).ToString(),number,Math.Min(20,Math.Min(number.Width,number.Height)/2),tone,true,1);
        }
        string caption=displayLost||current==null?T("Выбранный монитор недоступен."):MonitorName(current)+" · "+Resolution(current);
        if(cropped){
            string reset=T("Сбросить рамку");
            int width=Math.Min(area.Width-28,Measure(reset,13)+26);
            var clear=R(area.Right-width-14,area.Bottom-39,width,33);
            int space=clear.Left-area.Left-24;
            if(Measure(caption,13)>space)caption=MonitorName(current);
            if(Measure(caption,13)>space)clear.X=area.X+(area.Width-width)/2;
            else Label(caption,R(area.X+16,clear.Y,space,clear.Height),13,c.sub);
            Button("rec-reset",clear,reset,()=>{DropRecordScreen();focusId="rec-preview";},c.button,c.line,!previewRequest);
            Label(reset,Inside(clear,3),13,c.ink,false,1);
            return;
        }
        Label(caption,R(area.X+10,area.Bottom-30,area.Width-20,22),13,displayLost?c.ink:c.sub,false,1);
    }
 }
}
