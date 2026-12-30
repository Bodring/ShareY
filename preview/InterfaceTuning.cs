using System;
using System.Drawing;
using System.Drawing.Drawing2D;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private InterfaceValues ui;
    private InterfacePanel interfacePanel;
    private bool Tuned=>ui!=null&&!ui.Original;
    private double baseScale=1;
    private void OpenInterfacePanel(){
        if(interfacePanel!=null){interfacePanel.FitToScreen();interfacePanel.Activate();return;}
        interfacePanel=new InterfacePanel(this);
        interfacePanel.FormClosed+=(s,e)=>interfacePanel=null;
        interfacePanel.Show(this);
    }
    private void PreviewMetrics(InterfaceValues next){
        if(ui.Same(next))return;
        popup?.Dispose();popup=null;CancelHint();
        ui=next;
        if(!ready||closing)return;
        // Font handles, paragraph measurements and menu widths belong to
        // the old settings. Keep the current page, draft and scroll offset.
        fieldWidth=0;textWidths.Clear();paragraphSizes.Clear();
        Configure();
        revealSection=true;
    }
    private static string Role(int size,bool strong)=>size>=22&&strong?"heading":
        size>=16&&strong?"section":size<=13?"caption":strong?"label":"body";
    private Font InterfaceFont(int size,bool strong,string role,double zoom){
        if(Tuned){
            role=role??Role(size,strong);
            return FacePx(ui.PhysicalFont(role,size,zoom),ui.Weight(role,strong));
        }
        return FacePx(Math.Max(8,(int)Math.Round(size*zoom)),strong);
    }
    private int CurvePixels(Rectangle r,int radius){
        // Sliders, circular indicators and pictures keep their geometry.
        if(!Tuned||radius<5||radius*2>=Math.Min(r.Height,r.Width))return Px(radius);
        return Px(ui.Corner(radius));
    }
    private const int SegmentInset=InterfaceValues.GroupInset,SegmentGap=2;
    private void SegmentGroup(Rectangle outer,Color fill){
        var bounds=D(outer);
        if(Painting(outer))PaintBox(bounds,ui.ButtonRadius(bounds.Width,bounds.Height,ui.GroupRadius(scale)),fill,c.line);
    }
    // The layout and hit areas stay logical. Anchor the four outside
    // edges to the painted track so fractional DPI cannot bias one side.
    private static Rectangle SegmentPixels(Rectangle track,Rectangle cell,double scale){
        int P(int n)=>(int)Math.Round(n*scale);
        int pad=P(SegmentInset);
        return Rectangle.FromLTRB(
            cell.Left==track.Left+SegmentInset?P(track.Left)+pad:P(cell.Left),
            P(track.Top)+pad,
            cell.Right==track.Right-SegmentInset?P(track.Right)-pad:P(cell.Right),
            P(track.Bottom)-pad);
    }
    private static Rectangle SegmentRect(Rectangle outer,int index,int count){
        var core=Inside(outer,SegmentInset);
        int span=core.Width+SegmentGap;
        int left=index*span/count;
        return R(core.X+left,core.Y,(index+1)*span/count-left-SegmentGap,core.Height);
    }
    private GraphicsPath ContentPath(Rectangle outer,int radius,int inset=1){
        int pad=Px(inset);
        return Rounded(Inside(D(outer),pad),InterfaceValues.InsetRadius(CurvePixels(outer,radius),pad));
    }
    private void OutlineInside(Rectangle pixels,int radius,int inset,Color stroke){
        int pad=Px(inset);
        PaintBox(Inside(pixels,pad),InterfaceValues.InsetRadius(radius,pad),Color.Transparent,stroke);
    }
    private Pen Stroke(Color ink,double zoom,bool divider=false,bool popupLine=false)=>
        c.OutlinePen(ink,zoom,divider,popupLine);
    private int RowHeight(int h){
        if(!Tuned)return h;
        return Math.Max(40,h+ui.Int("row")-53);
    }
    private int RowSpace(int n=6)=>Tuned?Math.Max(1,n+ui.Int("space")-6):n;
    private int Inset(int n=18)=>Tuned?n+ui.Int("inset")-17:n;
    private int LineGap=>Tuned?ui.Int("lineSpace")-5:0;
    private int FieldHeight=>ui?.ControlHeight??35;
    private int InputHeight=>Math.Min(FieldHeight,RowHeight(53)-6);
    private int NumberWidth{
        get{
            // A KB threshold can have six digits. All other values here fit
            // a short numeric cell, independent of the current slider value.
            int needed=Measure("800%",14,true);
            if(outputDraft!=null)needed=Math.Max(needed,Measure("100000 "+T("КБ"),14,true));
            return Math.Max(92,(needed+31)&~3);
        }
    }
    private int IconSize(int n)=>Tuned?Math.Max(8,(int)Math.Round(n*ui.Factor("icon")*baseScale/scale)):n;
    private int IconDistance=>ui?.IconGap??10;
 }
}
