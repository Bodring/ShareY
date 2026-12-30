using System;
using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private sealed class Spot {
        internal string id,name;
        internal Rectangle r;
        internal Action action;
        internal bool body,enabled,section,accentFill;
        internal int? curvePixels;
        internal Rectangle segmentPixels;
        internal MediaFile media,export;
        internal RangeValue range;
    }
    private readonly List<Spot> spots=new List<Spot>();
    private bool body,keyFocus,drag,doublePress;
    private string focusId,hoverId,pressed;
    private int scroll,maxScroll,dragAt,dragOrigin,chosen;
    private Rectangle thumb,track;
    private ContextMenuStrip popup;
    private Timer noticeTimer,hintTimer;
    private string notice="",hoverHelp="";
    private bool statusWarning;
    private Color? statusSwatch;
    private Rectangle statusRect;
    private int StatusBottom=>GalleryScope&&selectedFiles.Count>0?galleryArea.Bottom:LookPage?content.Bottom:sheet.Bottom;
    private void RedrawStatus(){
        if(!ready)return;
        if(!statusRect.IsEmpty)Invalidate(Rectangle.Inflate(D(statusRect),Px(4),Px(4)));
        if(notice!=""||hoverHelp!="")Invalidate(D(R(sheet.X,StatusBottom-198,sheet.Width,198)));
    }
    private void CancelHint(){
        hintTimer?.Stop();
        if(hoverHelp=="")return;
        hoverHelp="";
        RedrawStatus();
    }
    private void QueueHint(Spot item){
        CancelHint();
        if(!ready||!mouseHints||hintTimer==null||item==null||pressed!=null||popup!=null||drawer)return;
        // Keep names for F1 and accessibility on every control. Automatic
        // hints are useful for icons and unavailable actions, not duplicates
        // of visible labels or the active window's title.
        if(item.id=="timeline"||item.id=="search"||item.id=="profile"||item.id=="window"||item.id=="monitor")return;
        if(item.enabled&&item.r.Width>60&&!(slim&&item.id.StartsWith("nav-")))return;
        hintTimer.Start();
    }
    private void ShowHint(){
        hintTimer.Stop();
        if(!ready||!mouseHints||!Visible||hoverId==null||pressed!=null||popup!=null||drawer||!ContainsFocus&&!Program.Quiet)return;
        var hit=spots.Find(s=>s.id==hoverId);
        if(hit==null||(!Program.Quiet&&At(Logical(PointToClient(Cursor.Position)))!=hit))return;
        hoverHelp=hit.name;RedrawStatus();
    }
    private void Notice(string text,bool warning=false,Color? swatch=null){
        if(!ready||noticeTimer==null)return;
        CancelHint();undoPrompt=false;statusWarning=warning;statusSwatch=swatch;
        notice=text??"";noticeTimer.Stop();noticeTimer.Interval=warning?8000:3200;
        noticeTimer.Start();RedrawStatus();
    }
    // Leave room for the action on both lines. F1 and error messages can
    // contain long filenames, including a surrogate pair or a combining mark.
    private int StatusBreak(string text,int room){
        var starts=System.Globalization.StringInfo.ParseCombiningCharacters(text);
        if(starts.Length<2)return 0;
        int lo=1,hi=starts.Length-1;
        while(lo<hi){
            int at=(lo+hi+1)/2;
            if(Measure(text.Substring(0,starts[at]),13)<=room)lo=at;else hi=at-1;
        }
        int cut=starts[lo];
        // Prefer a whole word unless the second line would then be clipped.
        int space=text.LastIndexOf(' ',cut);
        if(space>0&&Measure(text.Substring(space+1),13)<=room)return space;
        return cut;
    }
    private void DrawStatus(){
        statusRect=Rectangle.Empty;
        string text=notice!=""?notice:hoverHelp;
        if(text==""||drawer||activeRange!=null&&!statusWarning)return;
        bool warning=notice!=""&&statusWarning;
        bool canUndo=notice!=""&&undoPrompt&&pendingEdit==null&&changes.Count!=0;
        string undo=canUndo?T("Отменить")+"   Ctrl+Z":"";
        int extra=canUndo?Math.Min(sheet.Width/2,Measure(undo,13)+25):0;
        int icon=notice!=""&&statusSwatch.HasValue?21:warning?19:0;
        int need=Measure(text,13),frame=32+icon+extra;
        int w=Math.Min(sheet.Width-48,need+frame),room=w-frame;
        int cut=need>room?StatusBreak(text,room):0;
        int normal=canUndo?40:36;
        int h=cut>0?PairHeight(normal,13,13,false):Math.Max(normal,Unit(Face(13).Height)+10);
        var area=R(sheet.Left+(sheet.Width-w)/2,StatusBottom-14-h,w,h);
        if(canUndo){
            // A slider near the lower edge must remain readable and immediately
            // draggable after a change. Anchor to its row, never to the pointer.
            var fields=changes[changes.Count-1].after;
            var edited=spots.FirstOrDefault(s=>s.body&&s.range!=null&&fields.ContainsKey(s.range.Key)&&
                s.r.IntersectsWith(area)&&s.r.Height<=64);
            if(edited!=null)area.Y=edited.r.Top-h-14;
        }
        if(!sheet.Contains(area))return;
        statusRect=area;
        int left=area.Left+16,mid=area.Top+area.Height/2;
        Box(R(area.X-1,area.Y+2,w+2,h+1),11,Color.FromArgb(c.light?18:42,0,0,0));
        Box(area,10,c.light?c.card:Blend(c.card,c.ink,.055),warning?c.accent:Blend(c.card,c.ink,.17));
        if(notice!=""&&statusSwatch.HasValue){
            Box(R(left,mid-6,13,13),4,statusSwatch.Value,Blend(c.frame,c.ink,.35));left+=21;
        }else if(warning){
            Label("!",R(left,area.Top,12,area.Height),15,c.accentText,true,1);left+=19;
        }
        var caption=R(left,area.Top,room,area.Height);
        if(cut==0)Label(text,caption,13,c.ink);
        else TextPair(caption,text.Substring(0,cut).TrimEnd(),text.Substring(cut).TrimStart(),13,13,false,c.ink,c.ink);
        if(canUndo){
            var link=R(area.Right-extra-5,mid-16,extra,32);
            Button("undo-choice",link,undo,UndoPreference,c.active);
            Label(undo,link,13,c.accentText,false,1);
        }
    }
    private void Register(string id,Rectangle r,string name,Action action,bool enabled=true){
        spots.Add(new Spot{id=id,r=r,name=name=="•••"?T("Ещё"):name,action=action,body=body,enabled=enabled});
    }
    // Return the painted background so text can follow pressed and hover
    // states without duplicating the tint calculation.
    private Color Button(string id,Rectangle r,string name,Action action,Color? fill=null,Color? line=null,bool enabled=true,Rectangle? track=null,bool tintHover=true){
        Register(id,r,name,action,enabled);
        int radius=track.HasValue?ui.ItemRadius(scale):CurvePixels(r,fill==c.card&&Tuned?10:9);
        var spot=spots[spots.Count-1];
        spot.accentFill=fill==c.accent;
        if(track.HasValue)spot.segmentPixels=SegmentPixels(track.Value,r,scale);
        var box=track.HasValue?spot.segmentPixels:D(r);
        radius=ui.ButtonRadius(box.Width,box.Height,radius);
        spot.curvePixels=radius;
        bool over=hoverId==id&&enabled;
        Color color=fill??(track.HasValue?c.SegmentTrack:c.frame);
        if((fill.HasValue||over)&&Painting(r)){
            if(over&&tintHover)color=c.HoverFill(color,c.ink,pressed==id?.14:.07);
            if(!enabled)color=Blend(color,c.paper,.55);
            PaintBox(box,radius,color,line);
        }
        return color;
    }
    private void Command(string id,Rectangle r,string icon,string text,Action action,bool enabled=true,bool primary=false,bool dropdown=false,int size=0,int rowSize=0){
        // A narrow label may shrink, but the shared row font stays fixed.
        if(size==0)size=rowSize>0?rowSize:14;
        string title=T(text);
        bool opened=id=="extra"&&captureMore;
        Button(id,r,title+(id=="extra"?" · "+T(opened?"Свернуть":"Развернуть"):""),action,
            primary?c.accent:opened?c.active:c.button,primary?c.accent:c.LightPaper?c.line:Blend(c.button,c.ink,.08),enabled);
        int gap=icon!=null?Math.Max(18,14+IconDistance+(IconSize(16)-16)/2):0,extra=dropdown?18:0;
        if(Measure(title,size,false,"action")>r.Width-gap-extra-8)size=Math.Max(12,size-1);
        int len=Math.Min(r.Width-8,Measure(title,size,false,"action")+gap+extra+3);
        int x=r.X+(r.Width-len)/2;
        if(icon!=null)IconAt(icon,x,r.Y+(r.Height-16)/2,disabled:!enabled);
        Label(title,R(x+gap,r.Y,len-gap-extra+2,r.Height),size,enabled?(primary?c.onAccent:c.ink):c.muted,role:"action",rowSize:rowSize);
        if(dropdown)Arrow(x+len-6,r.Y+r.Height/2,opened);
    }
    private void Switch(int x,int y,bool on,bool locked=false)=>PaintSwitch(canvas,c,scale,Px(x+16),Px(y),on,locked:locked);
    private Spot At(Point p){
        // Most input events hit a control near the end of the paint list.
        // No selector allocation or full forward scan on every mouse move.
        bool status=statusRect.Contains(p);
        for(int i=spots.Count-1;i>=0;i--){
            var s=spots[i];
            if((!status||s.id=="undo-choice")&&s.r.Contains(p)&&
                (!s.body||content.Contains(p))&&(!s.section||sectionArea.Contains(p)))return s;
        }
        return null;
    }
    private Point Logical(Point p)=>new Point(Unit(p.X),Unit(p.Y));
    private int FrameHit(Point device){
        Point p=Logical(device);
        if(WindowState==FormWindowState.Normal){
            bool l=p.X<5,r=p.X>=logicalW-5,t=p.Y<5,b=p.Y>=logicalH-5;
            if(t||b)return t?(l?13:r?14:12):(l?16:r?17:15);
            if(l||r)return l?10:11;
        }
        if(p.Y<bar){
            var item=At(p);
            if(item==null)return 2;
            if(item.id=="max")return 9; // HTMAXBUTTON for Windows Snap layouts
        }
        return 1;
    }
    private void InvokeSpot(Spot s){
        if(s==null||!s.enabled||!ready||lookSaving)return;
        if(numberInput!=null){
            if(NumberSave(s)){if(!AcceptNumber())return;}
            else CancelNumberEdit();
        }
        try{s.action();}catch(Exception e){Problem(e);}
        if(!closing)Invalidate();
    }
    private void DrawScroll(){
        if(GalleryScope){DrawTimeline();return;}
        if(maxScroll==0){thumb=track=Rectangle.Empty;return;}
        int inset=6,height=LookPage?content.Height:sheet.Height;
        track=R(sheet.Right-inset-6,sheet.Y+15,6,height-30);
        int h=Math.Max(28,track.Height*height/(height+maxScroll));
        thumb=R(track.X,track.Y+(track.Height-h)*scroll/maxScroll,track.Width,h);
        Box(thumb,3,Blend(c.paper,c.ink,drag?.52:.26));
    }
    private void ScrollTo(int y){
        CancelNumberEdit();
        CancelHint();
        scroll=Math.Max(0,Math.Min(maxScroll,y));hoverId=null;Invalidate();
    }
    protected override void OnMouseWheel(MouseEventArgs e){
        if(ready&&!sectionArea.IsEmpty&&sectionArea.Contains(Logical(e.Location))){
            if(sectionMax>0){
                if(Math.Sign(sectionWheel)!=Math.Sign(e.Delta))sectionWheel=0;
                sectionWheel+=e.Delta;
                // Precision wheels and touchpads may send many tiny deltas.
                int lines=sectionWheel/60;sectionWheel%=60;
                if(lines!=0)MoveSections(sectionScroll-lines*SectionStep);
            }
            return;
        }
        if(ready&&GalleryScope&&ModifierKeys.HasFlag(Keys.Control)){
            ZoomGallery(e.Delta,Logical(e.Location));return;
        }
        galleryWheel=0;
        if(ready&&maxScroll>0)ScrollTo(scroll-e.Delta*(GalleryScope?92:66)/120);
        base.OnMouseWheel(e);
    }
    private void DirtySpot(Spot s){
        if(s==null)return;
        Invalidate(Rectangle.Inflate(D(s.r),Px(4),Px(4)));
    }
    private void ChangeHover(Spot hit){
        if(hoverId==hit?.id)return;
        if(hoverId!=null)DirtySpot(spots.Find(s=>s.id==hoverId));
        hoverId=hit?.id;
        Cursor=hit!=null&&hit.enabled&&hit.id!="max"?Cursors.Hand:Cursors.Default;
        QueueHint(hit);
        DirtySpot(hit);
    }
    protected override void OnMouseMove(MouseEventArgs e){
        if(!ready)return;
        if(fileGesture!=null&&TryFileDrag(e))return;
        Point p=Logical(e.Location);
        if(activeRange!=null){SetRange(p);return;}
        if(recordGrip!=0){DragFrame(p);return;}
        if(sectionDragging){
            MoveSections(dragOrigin+(p.Y-dragAt)*sectionMax/Math.Max(1,sectionArea.Height-sectionThumb.Height),true);return;
        }
        if(zoomDragging){GalleryZoomAt(p.X);return;}
        SetTimelineHover(p);
        if(drag){
            ScrollTo((int)Math.Max(0,Math.Min(maxScroll,dragOrigin+(long)(p.Y-dragAt)*maxScroll/Math.Max(1,track.Height-thumb.Height))));return;
        }
        ChangeHover(At(p));
        if((page=="label"||page=="record")&&selectedDisplay=="pointer"&&screensNow.Length>1){
            string here=Screen.FromPoint(PointToScreen(e.Location)).DeviceName;
            if(pointer!=here){pointer=here;Invalidate();}
        }
        base.OnMouseMove(e);
    }
    protected override void OnMouseLeave(EventArgs e){
        if(ready&&hoverId!="max")ChangeHover(null);
        if(timelineY>=0&&!drag){timelineY=-1;Invalidate();}
        Cursor=Cursors.Default;base.OnMouseLeave(e);
    }
    protected override void OnMouseDown(MouseEventArgs e){
        base.OnMouseDown(e);
        if(numberInput!=null&&NumberMouseDown(e))return;
        CancelHint();
        if(!ready||e.Button!=MouseButtons.Left)return;
        keyFocus=false;
        var p=Logical(e.Location);
        if(statusRect.Contains(p)&&At(p)==null){
            notice="";undoPrompt=false;noticeTimer.Stop();RedrawStatus();return;
        }
        if(drawer&&p.X>=RailFull&&p.Y>=bar){drawer=false;Invalidate();return;}
        if(sectionMax>0&&sectionArea.Contains(p)&&p.X>=sectionThumb.Left-4){
            if(!sectionThumb.Contains(p)){MoveSections(sectionScroll+(p.Y<sectionThumb.Top?-1:1)*(sectionArea.Height-32));return;}
            sectionDragging=true;dragOrigin=sectionScroll;dragAt=p.Y;Capture=true;return;
        }
        if(GalleryScope&&!drawer&&zoomRect.Contains(p)){
            zoomDragging=true;Capture=true;focusId="gallery-zoom";GalleryZoomAt(p.X);return;
        }
        if(!drawer&&maxScroll>0&&Rectangle.Inflate(track,5,0).Contains(p)){
            if(GalleryScope){
                if(!thumb.Contains(p))ScrollTo(TimelineOffset(p.Y));
                drag=true;dragAt=p.Y;dragOrigin=scroll;Capture=true;focusId="timeline";timelineY=p.Y;
                Invalidate();return;
            }
            if(!thumb.Contains(p))ScrollTo(scroll+(p.Y<thumb.Y?-1:1)*(sheet.Height-40));
            else{drag=true;dragAt=p.Y;dragOrigin=scroll;Capture=true;}
            return;
        }
        var s=At(p);pressed=s?.id;focusId=pressed;doublePress=e.Clicks>1;
        ArmFileDrag(s,e);
        if(s?.range!=null&&s.enabled){
            ActiveControl=null;Focus();activeRange=s.range;Capture=true;SetRange(p);return;
        }
        if(pressed=="rec-frame"){BeginFrame(p);return;}
        if(pressed=="demo-before"){Capture=true;SetBefore(true);}
        if(s==null&&GalleryScope&&galleryArea.Contains(p))Deselect();
        if(pressed!="search"){ActiveControl=null;Focus();}
        Invalidate();
    }
    protected override void OnMouseUp(MouseEventArgs e){
        base.OnMouseUp(e);
        if(!ready)return;
        if(e.Button==MouseButtons.XButton1||e.Button==MouseButtons.XButton2){RecallPage(e.Button==MouseButtons.XButton2);return;}
        if(e.Button==MouseButtons.Right){
            var selected=At(Logical(e.Location));
            if(RowMenu(selected))return;
            if(selected!=null&&selected.id.StartsWith("nav-")){MenuAt(selected.id,("Боковая панель",SidebarSetup));return;}
        }
        if(e.Button==MouseButtons.Right&&GalleryScope&&!drawer){
            var at=At(Logical(e.Location));
            if(at?.media!=null){
                try{ShowFileMenu(at.media);}catch(Exception ex){Problem(ex);}
            }
            return;
        }
        if(e.Button!=MouseButtons.Left)return;
        if(fileGesture!=null){fileGesture=null;Capture=false;}
        if(activeRange!=null){SetRange(Logical(e.Location),true);return;}
        if(recordGrip!=0){recordGrip=0;Capture=false;Invalidate();return;}
        if(sectionDragging){sectionDragging=false;MoveSections(sectionScroll);Capture=false;Invalidate(D(sectionArea));return;}
        if(zoomDragging){zoomDragging=false;Capture=false;return;}
        var id=pressed;pressed=null;
        if(id=="demo-before"){SetBefore(false);Capture=false;return;}
        if(drag){drag=false;Capture=false;Invalidate();return;}
        var hit=At(Logical(e.Location));
        if(id!=null&&hit?.id==id){
            if(hit.media!=null&&!doublePress){SelectFile(hit.media,ModifierKeys);return;}
            InvokeSpot(hit);
        }else if(id!=null)Invalidate();
    }
    protected override void OnMouseCaptureChanged(EventArgs e){
        base.OnMouseCaptureChanged(e);
        if(!Capture&&fileGesture!=null){fileGesture=null;pressed=null;Invalidate();}
        if(!Capture&&pressed=="max"){pressed=null;DirtySpot(spots.Find(s=>s.id=="max"));}
        if(!Capture&&sectionDragging){sectionDragging=false;MoveSections(sectionScroll);Invalidate(D(sectionArea));}
        if(!Capture){recordGrip=0;if(activeRange!=null){activeRange=null;pressed=null;Invalidate();}}
        if(!Capture&&pressed=="demo-before")SetBefore(false);
        if(!Capture&&(drag||zoomDragging)){zoomDragging=drag=false;Invalidate();}
    }
    protected override void OnKeyUp(KeyEventArgs e){
        if(e.KeyCode==Keys.Space&&look!=null&&look.before)SetBefore(false);
        base.OnKeyUp(e);
    }
    protected override void OnDeactivate(EventArgs e){
        CancelNumberEdit();
        fileGesture=null;
        ChangeHover(null);
        if(look!=null&&look.before)SetBefore(false);
        base.OnDeactivate(e);
    }
    private void WriteQuery(string value){
        draft=value??"";
        if(search==null)return;
        settingSearch=true;
        try{if(search.Text!=draft)search.Text=draft;search.Visible=draft!=""||search.Focused;}
        finally{settingSearch=false;}
    }
    private void StartSearch(){
        drawer=false;search.Visible=true;search.Focus();search.SelectAll();focusId="search";Invalidate();
    }
    private void StartGlobalSearch(){
        if(GalleryScope){storedScroll=scroll;globalSearch=true;WriteQuery("");}
        StartSearch();
    }
    private void ClearSearch(){
        if(search==null)return;
        ActiveControl=null;Focus();
        if(globalSearch&&page=="gallery"){
            globalSearch=false;WriteQuery(GalleryQuery);scroll=storedScroll;
        }else{
            if(GalleryScope&&GalleryQuery.Length!=0)SetFilter(f=>{f.Query=null;return f;});
            WriteQuery("");
        }
        focusId=null;Invalidate();
    }
    private void ToggleRail(){
        if(wide)Apply(("SidebarSlim",1-Value("SidebarSlim")));else drawer=!drawer;
    }
    private void Navigate(string next,bool remember=true){
        if(lookSaving)return;
        CancelNumberEdit();
        if(next=="browser"){
            if(page!="settings")Navigate("settings",remember);
            ToggleBrowsers(true);
            return;
        }
        // Return to the row that opened a nested page, including the rows
        // below the fold in the compact General settings list.
        string parentRow=next=="files"&&page=="cloud"?"cloud":
            next=="settings"&&page!="settings"&&(page=="look"||page=="profiles"||(!wide||slim)&&SettingsSection)?page:null;
        if(next!="settings")browserExpanded=false;
        if(next!="region")regionAdvanced=false;
        if(next!="label")captureMore=false;
        CancelHint();
        pendingSetting=null;
        if(page!=next)ForgetEdits();
        if(remember&&page!=next){AppendPage(historyBack,page);historyNext.Clear();}
        if(activeRange!=null){activeRange=null;pressed=null;Capture=false;}
        ForgetResults();if(page!=next)requestedAge=0;
        if(ready&&next=="settings")QuerySystem();
        if(next!="settings"){iniReady=false;iniValues=null;}
        if(next=="files")sampleDate=DateTime.Now;
        if(outputDraft!=null&&next!=page)ClearFormat();
        if(page=="record"||page=="video"){
            DropRecordScreen(next=="record"||next=="video");movieScan++;sessionDirs=Array.Empty<string>();
        }
        if(page=="look"&&next!="look")EndLook(false);
        StoreGalleryPosition();
        if(search!=null){ActiveControl=null;Focus();}
        if(page!=next&&notice.Length>0){notice="";noticeTimer?.Stop();}
        revealSection=true;
        page=next;drawer=false;globalSearch=false;timelineY=-1;preserveId=0;
        scroll=next=="gallery"?storedScroll:0;maxScroll=0;
        focusId=hoverId=pressed=null;chosen=0;
        WriteQuery(next=="gallery"?GalleryQuery:"");
        if(ready&&next=="colors")QueryColorPage();else hdrScreens=null;
        if(ready&&next=="region")RequestTools();
        if(ready&&(next=="files"||next=="gallery"))QueryExpiry();
        if(ready&&next=="format"&&outputDraft==null)BeginFormat(false);
        if(ready){if(next=="gallery")EnsureFresh();if(next=="look")BeginLook();if(next=="record"||next=="video")FindSessions();RefreshDelivery();Invalidate();}
        if(ready&&parentRow!=null){
            bool keyboard=keyFocus;
            FocusSetting(next,parentRow);
            keyFocus=keyboard;
        }
    }
    private void FocusSpot(Spot next){
        if(next==null||!next.enabled)return;
        keyFocus=true;
        if(next.id=="search"){StartSearch();return;}
        if(search.Focused){ActiveControl=null;Focus();if(draft.Length==0)search.Visible=false;}
        focusId=next.id;
        if(next.section){
            if(next.r.Top<sectionArea.Top)MoveSections(sectionScroll+next.r.Top-sectionArea.Top);
            else if(next.r.Bottom>sectionArea.Bottom)MoveSections(sectionScroll+next.r.Bottom-sectionArea.Bottom);
        }
        if(next.body){
            if(next.r.Top<content.Top+5)ScrollTo(scroll+next.r.Top-content.Top-8);
            else if(next.r.Bottom>content.Bottom-5)ScrollTo(scroll+next.r.Bottom-content.Bottom+8);
        }
        AccessibilityNotifyClients(AccessibleEvents.Focus,spots.IndexOf(next));
        Invalidate();
    }
    protected override bool ProcessCmdKey(ref Message msg,Keys key){
        if(!ready)return base.ProcessCmdKey(ref msg,key);
        if(key==Keys.Escape&&popup?.Visible==true){
            // ToolStrip normally handles Esc first. If it bubbles up, close
            // the innermost visible menu only, without leaving its editor.
            ToolStripDropDown current=popup;
            while(current.Items.OfType<ToolStripDropDownItem>().FirstOrDefault(i=>i.HasDropDownItems&&i.DropDown.Visible) is ToolStripDropDownItem branch)
                current=branch.DropDown;
            current.Close(ToolStripDropDownCloseReason.Keyboard);
            return true;
        }
        if(numberInput!=null){
            if(EditNumberKey(key))return true;
            if(numberInput!=null)return base.ProcessCmdKey(ref msg,key);
        }
        if(fileGesture!=null&&key==Keys.Escape){fileGesture=null;pressed=null;Capture=false;Invalidate();return true;}
        if(WindowZoomKey(key)||RangeKey(key)||NavigationKeys(key)||PreferenceKeys(key))return true;
        if(!search.Focused&&FrameKey(key))return true;
        if(key==(Keys.Control|Keys.B)){ToggleRail();Invalidate();return true;}
        if(key==(Keys.Control|Keys.K)){StartGlobalSearch();return true;}
        if(key==(Keys.Control|Keys.F)&&page=="gallery"){
            if(globalSearch)ClearSearch();StartSearch();return true;
        }
        try{if(GalleryKeys(key))return true;}catch(Exception e){Problem(e);return true;}
        if(key==(Keys.Control|Keys.Q)){Program.Send(Op.Exit);return true;}
        if(key==Keys.F6&&page=="after"&&Value("ShowPreview")!=0){Program.Send(Op.Sample,1);return true;}
        if(key==(Keys.Control|Keys.Alt|Keys.U)&&ready){OpenInterfacePanel();return true;}
        if(key==Keys.F1){NeedHint();return true;}
        if(key==Keys.Escape){
            if(drawer)drawer=false;
            else if(globalSearch||search.Focused||draft.Length>0)ClearSearch();
            else if(outputDraft!=null)FinishFormat(false);
            else if(page=="label"&&captureMore)Extra();
            else if(RecordingPage&&recordSnapshot!=null)HideRecordScreen();
            else if(look!=null&&look.preview)ToggleDemo();
            else if(notice!=""){notice="";noticeTimer.Stop();}
            else if(page=="settings"&&browserExpanded)ToggleBrowsers(false);
            else if(page=="region"&&regionAdvanced){regionAdvanced=false;focusId="region-advanced";}
            else if(CaptureChild||page=="cloud"||page=="look"||(!wide||slim)&&SettingsSection&&page!="settings")OpenParent();
            else if(page!="label")Navigate("label");
            else ToTray();
            Invalidate();return true;
        }
        if(key==Keys.Tab||key==(Keys.Shift|Keys.Tab)){
            var order=spots.Where(x=>x.enabled).ToList();
            if(order.Count>0){
                int i=order.FindIndex(x=>x.id==focusId);
                if(i<0&&key!=Keys.Tab)i=0;
                FocusSpot(order[(i+(key==Keys.Tab?1:-1)+order.Count)%order.Count]);
            }
            return true;
        }
        if(search.Focused&&(key==Keys.Enter||key==Keys.Up||key==Keys.Down)){
            var results=spots.Where(x=>x.id.StartsWith("result-")).ToList();
            if(results.Count==0)return true;
            if(key==Keys.Enter)InvokeSpot(results[Math.Min(results.Count-1,chosen)]);
            else{
                chosen=(chosen+(key==Keys.Up?-1:1)+results.Count)%results.Count;
                var r=results[chosen].r;
                if(!content.Contains(r))ScrollTo(scroll+r.Top-content.Top-55);
            }
            Invalidate();return true;
        }
        if(!search.Focused){
            if(key==Keys.Space&&focusId=="demo-before"){SetBefore(true);return true;}
            if(key==Keys.Up||key==Keys.Down){
                var nav=spots.Where(s=>s.id.StartsWith("nav-")&&s.enabled).ToList();
                int i=nav.FindIndex(s=>s.id==focusId);
                if(i>=0){FocusSpot(nav[(i+nav.Count+(key==Keys.Down?1:-1))%nav.Count]);return true;}
            }
            if(key==Keys.Enter||key==Keys.Space){
                // A held key accepting the region must not start recording on auto-repeat.
                if(focusId=="rec-start"&&(msg.LParam.ToInt64()&(1L<<30))!=0)return true;
                var target=spots.FirstOrDefault(x=>x.id==focusId);
                if(target!=null){InvokeSpot(target);return true;}
            }
            if(key==Keys.PageUp||key==Keys.PageDown||key==Keys.Home||key==Keys.End){
                ScrollTo(key==Keys.Home?0:key==Keys.End?maxScroll:scroll+(key==Keys.PageUp?-1:1)*(sheet.Height-40));return true;
            }
            if(key==Keys.F5){SendTargets();catalog.Touch();RefreshFiles(true);return true;}
            int slot=ProfileKey(key);
            if(slot>=0&&(page=="label"||page=="profiles")&&draft.Length==0&&!globalSearch&&!drawer){
                try{
                    if(Saved(slot)){ApplySlot(slot);return true;}
                    if(page=="profiles"){EditSlot(slot);return true;}
                }catch(Exception e){Problem(e);return true;}
            }
        }
        return base.ProcessCmdKey(ref msg,key);
    }
    private sealed class MenuColors : ProfessionalColorTable {
        private readonly Palette p;
        internal MenuColors(Palette colors){p=colors;}
        public override Color ToolStripDropDownBackground=>p.card;
        public override Color MenuItemSelected=>p.active;
        public override Color MenuItemBorder=>p.active;
        public override Color MenuBorder=>p.line;
        public override Color ImageMarginGradientBegin=>p.card;
        public override Color ImageMarginGradientMiddle=>p.card;
        public override Color ImageMarginGradientEnd=>p.card;
        public override Color CheckBackground=>p.active;
        public override Color CheckSelectedBackground=>p.active;
    }
    private void MenuAt(string id,IEnumerable<(string name,Action action,bool selected)> entries)=>
        MenuRows(id,entries.Select(item=>new MenuRow(item.name,item.action,item.selected)).ToList());
    private void MenuAt(string id,params (string name,Action action)[] rows)=>
        MenuAt(id,rows.Select(x=>(T(x.name),x.action,false)));
    private void SelectValue(string id,string key,int[] values,string[] names)=>
        MenuAt(id,values.Select((v,i)=>(T(names[i]),(Action)(()=>Apply((key,v))),v==Value(key))));
    private SurfaceAccessible accessibleRoot;
    protected override AccessibleObject CreateAccessibilityInstance()=>accessibleRoot=new SurfaceAccessible(this);
    private sealed class SurfaceAccessible : Control.ControlAccessibleObject {
        private readonly Shell host;
        private AccessiblePeer peer;
        internal AccessiblePeer Export=>peer??(peer=new AccessiblePeer(host,this));
        internal SurfaceAccessible(Shell form):base(form){host=form;}
        // MSAA exports a COM identity per object. Reuse it while a control is on the
        // same surface, without retaining a Spot, its callback or the associated file.
        private Dictionary<string,ActionAccessible> nodes;
        internal void Reset(){
            if(nodes==null)return;
            foreach(var item in nodes.Values)item.Index=-1;
            nodes=null;
        }
        internal void Rebind(){
            if(nodes==null)return;
            foreach(var item in nodes.Values)item.Index=-1;
            int found=0;
            for(int i=0;i<host.spots.Count;i++){
                var s=host.spots[i];
                if(s.id!=null&&nodes.TryGetValue(s.id,out var node)&&node.Index<0){
                    node.Index=i;found++;
                }
            }
            if(found==nodes.Count)return;
            if(found==0){nodes=null;return;}
            var stale=new string[nodes.Count-found];
            int j=0;
            foreach(var item in nodes)if(item.Value.Index<0)stale[j++]=item.Key;
            foreach(var key in stale)nodes.Remove(key);
        }
        public override AccessibleRole Role=>AccessibleRole.Window;
        public override int GetChildCount()=>host.spots.Count;
        public override AccessibleObject GetChild(int index){
            if(index<0||index>=GetChildCount())return null;
            var s=host.spots[index];
            if(s.id=="search"&&host.search!=null&&host.search.Visible)return host.search.AccessibilityObject;
            if(string.IsNullOrEmpty(s.id))return null;
            if(nodes==null)nodes=new Dictionary<string,ActionAccessible>(StringComparer.Ordinal);
            if(!nodes.TryGetValue(s.id,out var node)){
                node=new ActionAccessible(host,s);
                nodes.Add(s.id,node);
            }
            node.Index=index;return node;
        }
        public override AccessibleObject HitTest(int x,int y){
            var s=host.At(host.Logical(host.PointToClient(new Point(x,y))));
            return s==null?this:GetChild(host.spots.IndexOf(s));
        }
        public override AccessibleObject GetFocused()=>GetChild(host.spots.FindIndex(x=>x.id==host.focusId));
        public override AccessibleObject GetSelected(){
            if(!host.GalleryScope||host.selectedFiles.Count!=1)return null;
            for(int i=0;i<host.spots.Count;i++){
                var file=host.spots[i].media;
                if(file!=null&&host.selectedFiles.Contains(file.Id))return GetChild(i);
            }
            return null;
        }
        public override AccessibleObject Navigate(AccessibleNavigation direction){
            if(direction==AccessibleNavigation.FirstChild)return GetChild(0);
            if(direction==AccessibleNavigation.LastChild)return GetChild(GetChildCount()-1);
            return base.Navigate(direction);
        }
    }
    private sealed class ActionAccessible : AccessibleObject {
        private readonly Shell host;private readonly string id;
#if PREVIEW_TEST
        internal static int Instances;
#endif
        private AccessiblePeer peer;
        internal AccessiblePeer Export=>peer??(peer=new AccessiblePeer(host,this));
        internal ActionAccessible(Shell form,Spot spot){
            host=form;id=spot.id;
#if PREVIEW_TEST
            Instances++;
#endif
        }
        internal int Index;
        private Spot Current{
            get{
                int i=Index;
                if(i<0||i>=host.spots.Count)return null;
                var s=host.spots[i];
                return s.id==id?s:null;
            }
        }
        public override string Name{get=>Current?.name??"";set{}}
        private bool IsRecordingFormat=>id=="rec-MP4"||id=="rec-GIF";
        public override string DefaultAction=>host.T(IsRecordingFormat?"Выбрать":"Открыть");
        public override AccessibleRole Role=>IsRecordingFormat?AccessibleRole.RadioButton:Current?.media!=null?AccessibleRole.ListItem:id=="timeline"||id=="gallery-zoom"?AccessibleRole.Slider:AccessibleRole.PushButton;
        public override AccessibleObject Parent=>host.AccessibilityObject;
        public override Rectangle Bounds=>Current==null?Rectangle.Empty:host.RectangleToScreen(host.D(Current.r));
        public override AccessibleStates State{
            get{
                var s=Current;if(s==null)return AccessibleStates.Invisible;
                var st=s.enabled?AccessibleStates.Focusable:AccessibleStates.Unavailable;
                var visible=s.section?host.sectionArea:host.content;if((s.body||s.section)&&!visible.IntersectsWith(s.r))st|=AccessibleStates.Offscreen;
                if(host.focusId==id)st|=AccessibleStates.Focused;
                if(IsRecordingFormat&&(id=="rec-GIF")==host.movieGif)st|=AccessibleStates.Checked;
                if(s.media!=null){
                    st|=AccessibleStates.Selectable|AccessibleStates.MultiSelectable;
                    if(host.selectedFiles.Contains(s.media.Id))st|=AccessibleStates.Selected;
                }
                return st;
            }
        }
        public override void DoDefaultAction(){if(host.IsHandleCreated)host.BeginInvoke(new Action(()=>host.InvokeSpot(Current)));}
        public override AccessibleObject Navigate(AccessibleNavigation direction){
            if(Current==null)return null;
            if(direction==AccessibleNavigation.Next)return Parent.GetChild(Index+1);
            if(direction==AccessibleNavigation.Previous)return Parent.GetChild(Index-1);
            return null;
        }
        public override void Select(AccessibleSelection flags){
            if(!host.IsHandleCreated)return;
            host.BeginInvoke(new Action(()=>{
                var item=Current;
                if(item==null||!item.enabled||!host.ready||host.closing)return;
                var file=item.media;
                if(file!=null&&host.GalleryScope){
                    if((flags&AccessibleSelection.TakeSelection)!=0)host.SelectFile(file,Keys.None);
                    else if((flags&AccessibleSelection.ExtendSelection)!=0)host.SelectFile(file,Keys.Shift);
                    else{
                        bool add=(flags&AccessibleSelection.AddSelection)!=0;
                        bool remove=(flags&AccessibleSelection.RemoveSelection)!=0;
                        if(add!=remove&&add!=host.selectedFiles.Contains(file.Id))host.SelectFile(file,Keys.Control);
                    }
                    host.AccessibilityNotifyClients(AccessibleEvents.SelectionWithin,-1);
                }
                if((flags&AccessibleSelection.TakeFocus)!=0)host.FocusSpot(item);
            }));
        }
    }
 }
}
