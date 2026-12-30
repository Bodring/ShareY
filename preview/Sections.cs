using System;
using System.Linq;
using System.Drawing;
using System.Drawing.Drawing2D;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private string SectionId=>page=="cloud"?"files":page=="profiles"?"label":page=="video"?"record":page;
    private bool CaptureChild=>page=="profiles"||page=="video";
    private void OpenParent(){
        if(page=="settings"&&browserExpanded){ToggleBrowsers(false);return;}
        if(page=="profiles"&&historyBack.LastOrDefault()=="settings"){RecallPage(false);return;}
        Navigate(SectionId!=page?SectionId:SettingsSection&&page!="settings"?"settings":"label");
    }
    private bool SettingsSection=>SectionId=="settings"||settingsPages.Any(p=>p.id==SectionId);
    private bool revealSection,sectionDragging,scrollMain;
    // One row grid spans the primary actions, preferences and pinned footer.
    // 15 normal rows and both separators fit at 703 logical pixels.
    private const int NavGap=4,GroupGap=16,DividerGap=(GroupGap+NavGap)/2;
    private int SectionStep=>Math.Max(29,(Tuned?ui.Int("step"):40)-(layout.Dense?6:0));
    private int NavHeight=>SectionStep-NavGap;
    private int sectionScroll,sectionMax,sectionWheel,sectionRows;
    private Rectangle sectionArea,sectionThumb;
    private void MoveSections(int target,bool smooth=false){
        if(!smooth&&(!scrollMain||sectionRows==0))target=(int)Math.Round(target/(double)SectionStep)*SectionStep;
        int next=Math.Max(0,Math.Min(sectionMax,target));
        if(next==sectionScroll)return;
        CancelHint();sectionScroll=next;
        hoverId=null;Invalidate(D(sectionArea));
    }
    // A section has the same hit area at every window height. With six
    // primary actions even two sections may not fit at minimum height.
    // In that case the primary actions join the same scrolling viewport.
    private void LayoutSections(int first,int top,int bottom,int width,bool compact){
        var previous=sectionArea;
        bool together=scrollMain;
        int previousRows=sectionRows;
        sectionRows=compact||!SettingsSection?0:visibleSettings.Length;
        scrollMain=false;
        sectionMax=0;sectionArea=sectionThumb=Rectangle.Empty;
        int step=SectionStep;
        // Six primary commands with large spacing can cover the pinned
        // footer even when the settings section is closed or icon-only.
        bool mainOnly=sectionRows==0;
        if(bottom<=first||mainOnly&&visibleMain.Length*step-NavGap<=bottom-first)return;
        scrollMain=mainOnly||bottom-top<step*2-NavGap;
        int start=scrollMain?first:top;
        int heightAvailable=bottom-start;
        // Do not leave the top or bottom of a neighbouring label visible
        // after resizing, keyboard navigation or a completed wheel step.
        if(!scrollMain||mainOnly)heightAvailable=(heightAvailable+NavGap)/step*step-NavGap;
        sectionArea=R(0,start,width,heightAvailable);
        int offset=mainOnly?0:top-start;
        var rows=mainOnly?visibleMain:visibleSettings;
        sectionMax=Math.Max(0,offset+rows.Length*step-NavGap-sectionArea.Height);
        if(revealSection||previous!=sectionArea||together!=scrollMain||previousRows!=sectionRows){
            sectionWheel=0;
            if(together!=scrollMain)sectionScroll=0;
            string id=SectionId;
            if(keyFocus&&focusId!=null&&focusId.StartsWith("nav-section-"))id=focusId.Substring(12);
            int row=offset+Math.Max(0,Array.IndexOf(rows,id))*step,height=NavHeight;
            if(scrollMain&&keyFocus&&focusId!=null&&focusId.StartsWith("nav-")){
                int at=Array.IndexOf(visibleMain,focusId.Substring(4));
                if(at>=0)row=at*step;
            }
            sectionScroll=Math.Max(row+height-sectionArea.Height,Math.Min(sectionScroll,row));
            revealSection=false;
        }
        sectionScroll=Math.Max(0,Math.Min(sectionMax,sectionScroll));
    }
    private void DrawSections(int top,int width,int inset){
        if(sectionArea.IsEmpty)return;
        if(!scrollMain)Line(inset,top-DividerGap,width-inset,top-DividerGap,Blend(c.frame,c.ink,.09));
        var save=canvas.Save();
        canvas.SetClip(D(sectionArea),CombineMode.Intersect);
        if(scrollMain&&sectionRows!=0)Line(inset,top-DividerGap-sectionScroll,width-inset,top-DividerGap-sectionScroll,Blend(c.frame,c.ink,.09));
        int step=SectionStep;
        for(int j=0;j<sectionRows;j++){
            var item=visibleSettings[j]=="settings"?(id:"settings",label:"Общие",icon:"settings"):settingsPages.First(p=>p.id==visibleSettings[j]);
            bool selected=item.id==SectionId;
            int y=top+j*step-sectionScroll,h=NavHeight;
            var r=R(inset,y,width-2*inset,h);
            Button("nav-section-"+item.id,r,T(item.label),()=>Navigate(item.id),selected?c.nav:(Color?)null);
            spots[spots.Count-1].section=true;
            if(!sectionArea.IntersectsWith(r))continue;
            if(selected)Box(R(r.Left,y+(h-16)/2,3,16),1,c.accentText);
            IconAt(item.icon,RailIcon,y+(h-16)/2);
            string text=T(item.label);
            int available=r.Right-RailText-5;
            Label(text,R(RailText,y,available,h),Measure(text,14,selected,"side")>available?13:14,
                selected?c.navInk:hoverId=="nav-section-"+item.id?c.ink:c.sub,selected,role:"side");
        }
        if(sectionMax>0){
            int h=Math.Max(22,sectionArea.Height*sectionArea.Height/(sectionArea.Height+sectionMax));
            sectionThumb=R(width-9,sectionArea.Top+sectionScroll*(sectionArea.Height-h)/sectionMax,4,h);
            Box(sectionThumb,2,Blend(c.frame,c.ink,sectionDragging?.52:.24));
        }
        canvas.Restore(save);
    }
 }
}
