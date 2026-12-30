using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Windows.Forms;
using ShareYPreview;

internal sealed partial class LayoutStudio {
    private static void Rect(Graphics g,Rectangle r,int radius,Color fill,Color stroke){
        int d=Math.Min(2*radius,Math.Min(r.Width-1,r.Height-1));
        if(r.Width<2||r.Height<2)return;
        using(var b=new SolidBrush(fill))
        using(var p=new Pen(stroke))
        using(var path=new GraphicsPath()){
            if(d<2){g.FillRectangle(b,r);return;}
            path.AddArc(r.Left,r.Top,d,d,180,90);
            path.AddArc(r.Right-d-1,r.Top,d,d,270,90);
            path.AddArc(r.Right-d-1,r.Bottom-d-1,d,d,0,90);
            path.AddArc(r.Left,r.Bottom-d-1,d,d,90,90);
            path.CloseFigure();g.FillPath(b,path);if(fill!=stroke)g.DrawPath(p,path);
        }
    }
    private static void Label(Graphics g,string text,Font font,Color color,Rectangle area,bool right=false){
        if(area.Width<4||area.Height<4)return;
        TextRenderer.DrawText(g,text,font,area,color,TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|
            TextFormatFlags.NoPrefix|TextFormatFlags.EndEllipsis|(right?TextFormatFlags.Right:TextFormatFlags.Left));
    }
    private sealed class View : Control {
        internal LayoutStudio Host;
        internal View(){DoubleBuffered=ResizeRedraw=true;TabStop=false;AccessibleRole=AccessibleRole.Graphic;}
        private int P(int n){return Host.P(n);}
        private Rectangle R(int x,int y,int w,int h){return Host.R(x,y,w,h);}
        private void Box(Graphics g,int x,int y,int w,int h,int radius,Color bg,Color border){Rect(g,R(x,y,w,h),P(radius),bg,border);}
        private void Line(Graphics g,Color c,int x1,int y1,int x2,int y2){
            using(var p=new Pen(c,1))g.DrawLine(p,P(x1),P(y1),P(x2),P(y2));
        }
        private void Caption(Graphics g,string text,int x,int y,int w,int h,Color ink,Font face=null){
            Label(g,text,face??Host.small,ink,R(x,y,w,h));
        }
        private void Center(Graphics g,string text,int x,int y,int w,int h,Color ink){
            TextRenderer.DrawText(g,text,Host.small,R(x,y,w,h),ink,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|
                TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix|TextFormatFlags.EndEllipsis);
        }
        private void Glyph(Graphics g,string id,int x,int y,Color color){
            using(var p=new Pen(color,Math.Max(1,P(1)))){
                p.LineJoin=LineJoin.Round;
                if(id=="picker")g.DrawLine(p,P(x+1),P(y+10),P(x+10),P(y+1));
                else if(id=="record")g.DrawEllipse(p,R(x+1,y+1,9,9));
                else if(id=="gallery"){
                    g.DrawRectangle(p,R(x,y,11,10));
                    g.DrawLines(p,new[]{new Point(P(x),P(y+9)),new Point(P(x+4),P(y+5)),new Point(P(x+7),P(y+7)),new Point(P(x+10),P(y+3))});
                }else if(id=="label"){
                    g.DrawRectangle(p,R(x,y+2,12,8));g.DrawEllipse(p,R(x+4,y+4,4,4));
                }else{g.DrawRectangle(p,R(x,y,4,4));g.DrawRectangle(p,R(x+6,y+6,4,4));}
            }
        }
        private void Scenery(Graphics g,int x,int y,int w,int h){
            if(w<55||h<35)return;
            var r=R(x,y,w,h);
            var state=g.Save();g.SetClip(r);
            using(var gradient=new LinearGradientBrush(r,Hex(0x242744),Hex(0xCCA6CA),90))g.FillRectangle(gradient,r);
            using(var sun=new SolidBrush(Hex(0xFDE7C9))){
                int z=Math.Max(11,Math.Min(w,h)/4);
                g.FillEllipse(sun,R(x+w*6/10-z/2,y+h*4/9-z/2,z,z));
            }
            double[][] heights={
                new[]{.47,.51,.42,.51,.47,.55,.64,.54,.59,.48,.38,.42,.32},
                new[]{.49,.56,.52,.57,.58,.65,.68,.61,.66,.62,.53,.51,.45},
                new[]{.61,.63,.66,.71,.77,.78,.75,.72,.72,.7,.66,.59,.56},
                new[]{.66,.70,.78,.82,.88,.95,1.0,.93,.92,.83,.77,.69,.62}};
            var shades=new[]{0x80679F,0x594C85,0x302F58,0x181B34};
            for(int n=0;n<4;n++){
                var points=heights[n].Select((v,i)=>new Point(P(x+i*w/12),P(y+(int)(v*h)))).Concat(
                    new[]{new Point(P(x+w),P(y+h)),new Point(P(x),P(y+h))}).ToArray();
                using(var brush=new SolidBrush(Hex(shades[n])))g.FillPolygon(brush,points);
                if(n==2){
                    using(var water=new LinearGradientBrush(r,Hex(0xEAC5CA),Hex(0x433F73),90))
                        g.FillRectangle(water,R(x,y+3*h/4,w,h/4+2));
                }
            }
            using(var fade=new LinearGradientBrush(r,Surface,Color.FromArgb(0,Surface),0f)){
                fade.InterpolationColors=new ColorBlend{Positions=new[]{0f,.15f,.55f,1f},Colors=new[]{Surface,Color.FromArgb(185,Surface),Color.FromArgb(0,Surface),Color.FromArgb(0,Surface)}};
                g.FillRectangle(fade,r);
            }
            using(var pen=new Pen(Color.FromArgb(160,Ink),1)){
                var cut=R(x+w/3,y+h/5,w/2,h*3/5);g.DrawRectangle(pen,cut);
                using(var dot=new SolidBrush(Ink))foreach(int ax in new[]{cut.Left,cut.Right})foreach(int ay in new[]{cut.Top,cut.Bottom})
                    g.FillRectangle(dot,ax-P(2),ay-P(2),P(4),P(4));
            }
            g.Restore(state);
        }
        private string Short(string id,int width){
            if(id=="annotate")return width>96?"С разметкой":"Разметка";
            if(id=="ocr")return width>111?"Текст с экрана":"OCR";
            if(id=="qr")return width>95?"Считать QR":"QR";
            if(id=="repeat")return width>101?"Та же область":"Повтор";
            if(id=="project")return "Проект";
            if(id=="choose")return "Окно";
            if(id=="region")return "Область";
            if(id=="multi")return "Области";
            if(id=="scroll")return "Прокрутка";
            if(id=="part")return "Окно 1:1";
            if(id=="hidpi")return "HiDPI";
            return Host.doc.Caption(id,true);
        }
        private void Workspace(Graphics g,int x,int y,int width,int height){
            var m=Host.doc.Model;
            bool compact=width<375||height<236;
            int pad=compact?12:18,left=x+pad,space=width-2*pad;
            int top=y+(compact?45:57),bottom=y+height-pad;
            Caption(g,"Захват",left,y+6,space-84,compact?35:43,Ink,compact?Host.strong:Host.heading);
            Box(g,left+space-82,y+(compact?9:16),82,26,6,Surface,Rule);
            Center(g,"Профиль",left+space-82,y+(compact?9:16),82,26,Soft);
            int slotH=compact?31:37,join=compact?8:13,quickY=bottom-slotH,extra=height>=303?44:0;
            int boxH=quickY-join-top-extra;
            Box(g,left,top,space,boxH+extra,9,Surface,Rule);
            int right=left+space;
            int column=left+space*7/10;
            int picture=Math.Min(space*4/10,boxH*2);
            Scenery(g,column-picture,top+1,picture,boxH-2);
            int side=column-left-14;
            int cap=compact?102:129;
            if(!compact||side-picture>=60&&boxH>125)Caption(g,"Снимок области",left+10,top+boxH/2-37,side,28,Ink,Host.strong);
            int buttonTop=top+boxH/2-(compact?15:1);
            Box(g,left+11,buttonTop,cap,29,6,Accent,Accent);
            Center(g,compact?"Область":"Выделить область",left+11,buttonTop,cap,29,Deep);
            Line(g,Rule,column,top+1,column,top+boxH-1);
            Line(g,Rule,column,top+boxH/2,right-1,top+boxH/2);
            Center(g,"Окно",column,top,right-column,boxH/2,Ink);
            Center(g,"Монитор",column,top+boxH/2,right-column,boxH/2,Ink);
            if(extra>0){
                Line(g,Rule,left,top+boxH,right,top+boxH);
                Center(g,"Режим области",left,top+boxH,space/3,extra,Soft);
                Center(g,"Сохранение",left+space/3,top+boxH,space/3,extra,Soft);
                Center(g,"Формат",left+2*space/3,top+boxH,space/3,extra,Soft);
            }
            int step=(space-(compact?34:49))/4;
            for(int i=0;i<4;i++){
                int l=left+i*step;bool selected=Host.group==0&&Host.Index==i;
                Box(g,l,quickY,step-5,slotH,6,selected?Active:Surface,selected?Accent:Rule);
                Center(g,Short(m.Quick[i],step-5),l,quickY,step-5,slotH,selected?Accent:Ink);
            }
            Box(g,left+4*step,quickY,space-4*step,slotH,6,Surface,Rule);
            Center(g,"•••",left+4*step,quickY,space-4*step,slotH,Soft);
        }
        private void Settings(Graphics g,int x,int y,int w,int h){
            var model=Host.doc.Model;
            int pad=w>=370?17:10,inner=w-pad*2;
            Caption(g,"Настройки",x+pad,y+5,inner,41,Ink,w>=370?Host.heading:Host.strong);
            int step=Math.Max(19,Math.Min(model.Dense?30:38,(h-52)/7));
            int index=0;
            foreach(string id in model.Sections.Where(k=>!k.StartsWith("-",StringComparison.Ordinal))){
                int col=index/7,row=index%7;index++;
                int left=x+pad+inner*col/2,top=y+45+row*step;
                bool selected=Host.Selected==id;
                Box(g,left,top,inner/2-4,step-3,5,selected?Active:Surface,selected?Accent:Surface);
                Caption(g,Host.doc.Caption(id,false),left+5,top,inner/2-12,step-3,selected?Accent:Ink);
            }
        }
        protected override void OnPaint(PaintEventArgs e){
            var owner=Host;if(owner==null)return;
            int w=owner.U(Width),h=owner.U(Height);
            if(w<320||h<200)return;
            var m=owner.doc.Model;var g=e.Graphics;
            g.Clear(Paper);g.SmoothingMode=SmoothingMode.AntiAlias;
            Box(g,0,0,w,h,12,Deep,Rule);
            int nav=Math.Min(151,Math.Max(114,w/4)),bar=42,edge=m.Frame==1?8:1;
            if(m.Frame==2)Box(g,nav,1,w-nav-1,h-2,8,Paper,Paper);
            if(m.Frame==3)Box(g,1,1,w-2,bar-1,11,Surface,Surface);
            Caption(g,"ShareY",16,1,nav-23,bar,Ink,owner.strong);
            int sw=Math.Max(136,w/3),sx=m.Frame==2?nav+12:(w-sw)/2;
            Box(g,sx,9,sw,24,6,Surface,Rule);Caption(g,"Поиск",sx+8,9,sw-70,24,Soft);
            Caption(g,"Ctrl+K",sx+sw-51,9,50,24,Soft);
            Caption(g,"—   □   ×",w-78,0,74,bar,Soft);
            if(m.Frame==1)Box(g,nav,bar,w-nav-edge,h-bar-edge,11,Paper,Rule);
            else{
                Box(g,nav,bar,w-nav-2,h-bar-2,8,Paper,Paper);
                Line(g,Rule,nav,m.Frame==2?2:bar,nav,h-3);
                Line(g,Rule,m.Frame==2?nav:1,bar,w-2,bar);
            }
            bool settings=owner.group==2;
            int pitch=Math.Max(21,Math.Min(m.Dense?28:36,(h-bar-46)/m.Navigation.Length));
            for(int i=0;i<m.Navigation.Length;i++){
                string id=m.Navigation[i];
                bool active=!settings&&id=="label",chosen=owner.group==1&&i==owner.Index;
                int y=bar+7+i*pitch;
                if(active||chosen)Box(g,8,y,nav-16,pitch-3,6,active?Active:Surface,chosen?Accent:Active);
                Glyph(g,id,15,y+(pitch-14)/2,active||chosen?Accent:Soft);
                Caption(g,nav<126&&id=="record"?"Запись":owner.doc.Caption(id,false),32,y,nav-38,pitch-3,active?Ink:Soft);
            }
            if(settings)Box(g,8,h-38,nav-16,29,6,Active,Active);
            Caption(g,"Настройки",13,h-38,nav-19,29,settings?Accent:Soft);
            if(settings)Settings(g,nav,bar,w-nav-edge,h-bar-edge);
            else Workspace(g,nav,bar,w-nav-edge,h-bar-edge);
        }
    }
}
