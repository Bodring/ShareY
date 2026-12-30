#if PREVIEW_TEST
using System;
using System.IO;
using System.Linq;
using System.Drawing;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private static void TestRecordingBounds(Action<bool,string> check){
        var full=new RectangleF(0,0,1,1);
        foreach(var screen in new[]{new Size(1367,767),new Size(1365,765),new Size(1366,768),new Size(767,1366)}){
            var expected=new Rectangle(0,0,screen.Width&~1,screen.Height&~1);
            check(RecordingBounds(screen,full)==expected&&RegionSize(screen,full)==expected.Width+" × "+expected.Height,
                "recording size matches a full manual frame on "+screen);
            var edge=RecordingBounds(screen,new RectangleF(.75f,.75f,.25f,.25f));
            check(new Rectangle(Point.Empty,screen).Contains(edge)&&edge.Width>0&&edge.Height>0&&
                edge.Width%2==0&&edge.Height%2==0&&screen.Width-edge.Right<=1&&screen.Height-edge.Bottom<=1,
                "even manual crop remains inside the bottom-right corner on "+screen);
        }
    }
    private async Task TestRecording(Action<bool,string> check,Action<string> say,Action<string> snap,Action<string> click,
        Action<Keys> key,Func<Func<bool>,Task> wait,string dir){
        if(!Program.Quiet||catalog.Root!=Path.Combine(Program.Profile,"QA"))throw new InvalidOperationException();
        TestRecordingBounds(check);
        var old=Bounds;
        check(RecordingClock(0)=="00:00:00"&&RecordingClock(183845)=="51:04:05","recording clock retains elapsed days");
        var tile=R(20,20,170,120);var area=R(74,30,36,98);var sliver=R(100,30,9,98);
        check(area.Contains(MonitorNumber(tile,area))&&!MonitorNumber(tile,sliver).IntersectsWith(sliver),
            "monitor number clears both ordinary and very narrow selection edges");
        check(SizeLabel(1610612736).EndsWith(" "+T("ГБ"))&&SizeLabel(3145728).EndsWith(" "+T("МБ")),
            "consistent size units for large videos");
        Size=new Size(Px(1110),Px(790));Navigate("record");Refresh();
        void CheckFormat(bool gif){
            var mp4=AccessibilityObject.GetChild(spots.FindIndex(s=>s.id=="rec-MP4"));
            var other=AccessibilityObject.GetChild(spots.FindIndex(s=>s.id=="rec-GIF"));
            check(mp4.Role==AccessibleRole.RadioButton&&other.Role==mp4.Role&&
                mp4.State.HasFlag(AccessibleStates.Checked)==!gif&&other.State.HasFlag(AccessibleStates.Checked)==gif&&
                mp4.Name==T("Формат записи")+" · MP4"&&other.Name==T("Формат записи")+" · GIF"&&
                mp4.Bounds.Top==other.Bounds.Top&&mp4.Bounds.Height==other.Bounds.Height&&mp4.Bounds.Right<=other.Bounds.Left,
                "recording format is labelled, aligned and checked "+(gif?"GIF":"MP4"));
        }
        CheckFormat(movieGif);
        check(RecordingPage&&recordSnapshot==null&&snapshotDisplay==null&&spots.Any(s=>s.id=="RecordMicrophone")&&
            spots.Count(s=>s.id.StartsWith("rec-screen-"))==screensNow.Length,"S22-01 monitor diagram, no implicit screen capture");
        var pointerRow=spots.Single(s=>s.id=="RecordPointer");
        var clicksRow=spots.Single(s=>s.id=="ClickRings");
        check(pointerRow.name==T("Курсор в кадре")&&pointerRow.r.Top==clicksRow.r.Top&&pointerRow.r.Size==clicksRow.r.Size,
            "S22-01 cursor and clicks use a single aligned caption");
        var mapArea=R(15,21,380,147);
        var diagram=DisplayTiles(new[]{R(0,0,3840,2160),R(-1080,-380,1080,2560),R(3840,-120,1920,1080)},mapArea);
        check(diagram.All(mapArea.Contains)&&diagram[0].Width>diagram[0].Height&&diagram[1].Height>diagram[1].Width&&
            diagram[1].Right<diagram[0].Left&&diagram[0].Right<diagram[2].Left&&diagram[1].Top<diagram[0].Top,
            "S22-01 orientation, negative coordinates and relative positions for three screens");
        click("rec-screen-0");Refresh();
        check(selectedDisplay==screensNow[0].DeviceName&&recordSnapshot==null,"select a monitor from the diagram without sampling pixels");
        snap("record");
        if(Environment.GetEnvironmentVariable("SHAREY_QA_REC")=="1"){
            int previousMode=Value("Mode");
            bool wasGif=movieGif;
            foreach(int style in new[]{1,2}){
                await Set("Mode",style);await wait(()=>c.light==(style==1));
                foreach(bool gif in new[]{false,true}){
                    click(gif?"rec-GIF":"rec-MP4");Refresh();CheckFormat(gif);
                    snap("format-"+(gif?"gif":"mp4")+(style==1?"-light":"-dark"));
                }
            }
            await Set("Mode",previousMode);click(wasGif?"rec-GIF":"rec-MP4");Refresh();
        }
        if(screensNow.Length>1){
            click("rec-screen-1");Refresh();snap("record-second");
            check(selectedDisplay==screensNow[1].DeviceName&&recordSnapshot==null,"choose a second display by its shape");
            click("rec-screen-0");Refresh();
        }
        click("rec-start");check(testAction==112&&testTarget=="","record area opens picker");
        click("rec-GIF");Refresh();CheckFormat(true);snap("record-gif");
        check(movieGif&&!spots.Any(s=>s.id=="RecordSound"||s.id=="RecordMicrophone")&&spots.Any(s=>s.id=="GIFFps"),"S23 GIF controls without audio");
        click("rec-monitor");click("rec-start");
        check(testAction==113&&testTarget==ActiveScreen.DeviceName&&testMonitor!=IntPtr.Zero,"one monitor selected, GIF command");
        click("rec-area");click("rec-MP4");click("rec-preview");Refresh();CheckFormat(false);
        check(recordSnapshot!=null&&recordSnapshot.Width<=960&&recordSnapshot.Height<=680&&snapshotDisplay==ActiveScreen.DeviceName,
            "S22-02 one small synthetic display in memory");
        var start=recordRegion;
        foreach(int frameWidth in new[]{1110,798,610}){
            Size=new Size(Px(frameWidth),Px(790));recordRegion=ClampRegion(0,0,1,1);Refresh();
            var hit=spots.Single(s=>s.id=="rec-frame");
            check(spots.Where(s=>s.id=="rec-preview"||s.id=="rec-displays"||s.id=="rec-hide").All(s=>s.r.Bottom<hit.r.Top)&&
                new[]{recordBox.Left-3,recordBox.Right+3}.All(x=>new[]{recordBox.Top-3,recordBox.Bottom+3}.All(y=>At(new Point(x,y))==hit)),
                "all four outer grips remain clickable away from the preview commands "+frameWidth);
        }
        Size=new Size(Px(1110),Px(790));recordRegion=ClampRegion(.1f,.1f,.02f,.02f);Refresh();
        BeginFrame(new Point(recordBox.Right,recordBox.Bottom));
        check(recordGrip==(2|8),"smallest area can still be resized by the lower-right grip");
        recordGrip=0;Capture=false;recordRegion=start;Refresh();
        var center=new Point(recordBox.Left+recordBox.Width/2,recordBox.Top+recordBox.Height/2);
        BeginFrame(center);DragFrame(new Point(center.X+15,center.Y-20));recordGrip=0;Capture=false;Refresh();
        check(recordRegion.X>start.X&&recordRegion.Y<start.Y&&recordRegion.Size==start.Size,"manual crop translation");
        focusId="rec-frame";float width=recordRegion.Width;
        key(Keys.Shift|Keys.Left);check(recordRegion.Width<width,"keyboard frame resizing");
        var edited=recordRegion;
        foreach(var accept in new[]{Keys.Enter,Keys.Space}){
            focusId="rec-frame";key(accept);Refresh();
            var held=Message.Create(Handle,0x100,(IntPtr)(int)accept,(IntPtr)(1<<30));
            check(focusId=="rec-start"&&ProcessCmdKey(ref held,accept)&&recordRegion==edited&&recordSnapshot!=null,
                "accepting frame does not reset it or start recording on auto-repeat "+accept);
        }
        click("rec-start");
        var values=testTarget.Split('\n')[1].Split(',').Select(int.Parse).ToArray();
        check(testAction==112&&testTarget.StartsWith(selectedDisplay+"\n")&&testMonitor!=IntPtr.Zero&&values[2]%2==0&&values[3]%2==0&&
            values[0]+values[2]<=ActiveScreen.Bounds.Width&&recordSnapshot==null,"S22-02 even-sized crop bound to selected monitor");
        click("rec-preview");Refresh();
        snapshotBounds.Width+=1;
        bool blocked=false;try{StartRecording();}catch(ApplicationException){blocked=true;}
        check(blocked&&displayLost&&recordSnapshot==null,"reject stale image even if monitor name is reused");
        displayLost=false;Refresh();click("rec-preview");Refresh();
        recordRegion=ClampRegion(.3f,.1f,.2f,.5f);
        var remembered=recordRegion;
        click("video");Refresh();
        CheckFormat(false);
        fineTuning[0]=fineTuning[1]=null;Refresh();
        check(recordSnapshot==null&&spots.Any(s=>s.id=="quality-details"),"drop display preview on navigation");
        check(SectionId=="record"&&!SettingsSection&&spots.Any(s=>s.id=="back")&&
            snapshotDisplay==selectedDisplay&&recordRegion==remembered,"quality belongs to recording and retains crop geometry only");
        click("back");Refresh();
        check(page=="record"&&recordSnapshot==null&&recordRegion==remembered&&spots.Single(s=>s.id=="rec-start").name==T("Начать запись"),
            "return to the selected recording region without recapturing pixels");
        click("rec-preview");Refresh();
        check(recordSnapshot!=null&&recordRegion==remembered,"refresh retains the crop on an unchanged screen");
        await wait(()=>pendingPictures.Count==0);Refresh();snap("record-preview");
        click("rec-hide");Refresh();
        check(recordSnapshot==null&&recordRegion==remembered&&snapshotDisplay==selectedDisplay&&
            !spots.Any(s=>s.id=="rec-hide")&&focusId=="rec-preview","hide the preview while keeping the chosen crop");
        click("rec-preview");Refresh();
        key(Keys.Escape);Refresh();
        check(recordSnapshot==null&&recordRegion==remembered&&focusId=="rec-preview"&&spots.Any(s=>s.id=="rec-reset"),
            "Escape releases screen pixels and keeps the same area as the close button");
        await wait(()=>pendingPictures.Count==0);Refresh();snap("record-hidden");
        click("rec-reset");Refresh();
        check(snapshotDisplay==null&&!spots.Any(s=>s.id=="rec-reset")&&spots.Single(s=>s.id=="rec-start").name==T("Выделить область"),
            "explicit frame reset restores interactive area selection");
        click("video");Refresh();
        if(QualityExpanded)click("quality-details");
        check(!spots.Any(s=>s.id=="MP4Crf"||s.id=="Bitrate")&&spots.Count(s=>s.id.StartsWith("quality-"))==5,
            "four guided presets, no advanced fields until requested");
        snap("video-simple");
        click("quality-details");
        check(spots.Any(s=>s.id=="Bitrate")&&spots.Any(s=>s.id=="UseHEVC"),"full MP4 settings on disclosure");
        snap("video-options");
        async Task Set(string keyName,int value){
            Apply((keyName,value));await wait(()=>Value(keyName)==value);Refresh();
        }
        int captureDelay=Value("CaptureDelay");
        await Set("RecordDelay",3);
        check(Value("CaptureDelay")==captureDelay,"S23-01 independent recorder delay");
        await Set("RecordPointer",1);check(RecordPointerOn,"pointer on");
        await Set("RecordPointer",2);check(!RecordPointerOn,"pointer off");
        await Set("RecordPointer",0);check(RecordPointerOn==(Value("Cursor")==1),"S23-02 pointer inherits screenshot preference");
        int oldCursor=Value("Cursor");
        foreach(int bit in new[]{1-oldCursor,oldCursor}){
            await Set("Cursor",bit);
            string expected=T(bit!=0?"Курсор будет виден в записи.":"Курсор будет скрыт в записи.");
            check(VideoValue("RecordPointer")==T("Как на снимках")&&RecordPointerOn==(bit==1)&&
                spots.Single(s=>s.id=="RecordPointer").name.Contains(expected),"recording cursor separates mode from effective state "+bit);
        }
        check(VideoLabel("GIFFps",25)=="25 кадров/с"&&VideoLabel("MP4Fps",25)=="25 кадров/с","Russian frame rate wording");
        await Set("RecordDim",0);await Set("RecordBorder",0);
        check(Value("RecordDim")==0&&Value("RecordBorder")==0,"S23-03 frame and shading");
        await Set("MP4Fps",25);await Set("MP4Width",1280);await Set("MP4Crf",18);await Set("Bitrate",10);
        check(Value("MP4Preset")==3&&Value("CustomBitrate")==10&&VideoDescription().Contains("10 ")&&
            !spots.Any(s=>s.id=="MP4Crf"),"S23-09 manual bitrate supersedes CRF");
        snap("video-rate");
        await Set("MP4Preset",0);check(Value("MP4Fps")==15&&Value("MP4Width")==960&&Value("MP4Crf")==27&&Value("Bitrate")==0,"S23-04 compact MP4");
        await Set("MP4Preset",1);check(Value("MP4Fps")==30&&Value("MP4Width")==1600&&Value("MP4Crf")==23,"balanced MP4");
        await Set("MP4Preset",2);check(Value("MP4Fps")==60&&Value("MP4Width")==0&&Value("MP4Crf")==16&&Value("RecordMicrophone")==0,"high MP4 without enabling microphone");
        await Set("MP4Preset",3);
        check(Value("MP4Fps")==25&&Value("MP4Width")==1280&&Value("MP4Crf")==18&&Value("Bitrate")==10,"S23-05 restore manual MP4 including bitrate");
        await Set("MP4Crf",20);check(Value("Bitrate")==0&&Value("CustomBitrate")==0&&ReadOptions()["Bitrate"]=="0"&&spots.Any(s=>s.id=="MP4Crf"),
            "S23-10 CRF clears bitrate in native profile");
        await Set("UseHEVC",1);check(VideoDescription().Contains("HEVC"),"S23-08 HEVC summary");
        click("rec-GIF");Refresh();await Set("GIFFps",15);await Set("GIFWidth",640);await Set("GIFColors",64);await Set("GIFPreset",2);
        CheckFormat(true);
        check(Value("GIFFps")==20&&Value("GIFWidth")==1280&&Value("GIFColors")==256,"GIF high");
        await Set("GIFPreset",3);
        check(Value("GIFFps")==15&&Value("GIFWidth")==640&&Value("GIFColors")==64&&Value("MP4Fps")==25&&
            !spots.Any(s=>s.id=="RecordSound"||s.id=="Bitrate"||s.id=="MP4Crf"),"S23-07 independent GIF manual settings");
        snap("video-gif");
        ResetVideo();await wait(()=>Value("MP4Preset")==1&&Value("GIFPreset")==1&&Value("RecordDelay")==0&&Value("UseHEVC")==0);
        movieGif=false;wholeScreen=false;Navigate("record");Refresh();
        void Simulate(int n,string details="0,1600,900,0"){
            OnNative(Event.Record,n,74,details);Refresh();
        }
        Simulate(1,"0,1600,900,3");
        check(recordSeconds==3&&spots.Any(s=>s.id=="discard")&&spots.All(s=>s.id!="pause"&&s.id!="stop"),"S22-04 only cancel during countdown");
        Simulate(2);check(spots.Any(s=>s.id=="pause"&&s.name==T("Пауза")),"S22-03 live MP4 controls");snap("record-live");
        Simulate(2|8);check(spots.Any(s=>s.id=="pause"&&s.name==T("Продолжить")),"resume");
        Simulate(2|8|16);check(!spots.Any(s=>s.id=="pause"&&s.enabled),"transition locked");
        Simulate(2,"1,640,360,0");check(!spots.Any(s=>s.id=="pause"),"no pause for GIF");
        Simulate(3);check(!spots.Any(s=>s.id=="stop"||s.id=="discard"),"saving cannot be discarded");
        Simulate(-1,"");Navigate("label");Refresh();Bounds=old;
        check(recordSnapshot==null&&snapshotDisplay==null&&!recording,"screen image and target geometry released");
        var file=files.FirstOrDefault(f=>f.Type=="mp4");
        if(file==null)return;
        string root=Path.Combine(dir,"recover-"+Guid.NewGuid().ToString("N").Substring(0,6));
        string folder=Path.Combine(root,"2026-12",".ShareY-ABCDEF0123456789");
        Directory.CreateDirectory(folder);
        string first=Path.Combine(folder,"take0000.mp4"),second=Path.Combine(folder,"take0001.mp4"),active=Path.Combine(folder,"active.lock");
        File.Copy(file.Path,first);File.Copy(file.Path,second);File.WriteAllText(active,"");
        check(Interrupted(root,true).Length==0,"ignore active recording");
        File.Delete(active);
        check(Interrupted(root,false).Single()==folder,"discover interrupted MP4");
        var a=await Task.Run(()=>JoinMovie(root,folder,CancellationToken.None));
        var b=await Task.Run(()=>JoinMovie(root,folder,CancellationToken.None));
        using(var local=new Catalog(Path.Combine(root,"test.index"))){
            local.ChangeFolder(root);
            var result=local.Scan(root,local.Revision,out _,null).Where(f=>f.Path==a||f.Path==b).ToArray();
            check(a!=b&&result.Length==2&&result.All(f=>Math.Abs(f.Duration.TotalSeconds-2*file.Duration.TotalSeconds)<.25)&&
                File.ReadAllBytes(first).SequenceEqual(File.ReadAllBytes(file.Path))&&File.Exists(second)&&Interrupted(root,false).Length==0,
                "S22-06 two-part interrupted MP4 recovered twice without modifying originals or overwriting previous copy");
            say("Recovered duration "+result.First().Duration.TotalSeconds);
        }
        var partialDir=Path.Combine(root,"2026-12",".ShareY-ABCDEF012345678A");
        var pendingDir=Path.Combine(root,"2026-12",".ShareY-ABCDEF012345678B");
        Directory.CreateDirectory(partialDir);Directory.CreateDirectory(pendingDir);
        var fragment=Path.Combine(partialDir,"take0001.mp4");
        File.Copy(file.Path,fragment);
        var partialPath=await Task.Run(()=>JoinMovie(root,partialDir,CancellationToken.None));
        check(partialPath.EndsWith("-partial.mp4",StringComparison.Ordinal)&&File.Exists(fragment)&&
            Interrupted(root,false).Length==0,"partial copy keeps the original and does not repeatedly prompt for recovery");
        var pendingPath=Path.Combine(pendingDir,"take0000.mp4");
        File.Copy(file.Path,pendingPath);
        File.SetLastWriteTime(pendingPath,new DateTime(2026,12,29,17,12,31));
        File.SetLastWriteTime(fragment,new DateTime(2026,12,29,16,32,15));
        File.SetLastWriteTime(first,new DateTime(2026,12,28,13,6,14));
        File.SetLastWriteTime(second,new DateTime(2026,12,28,13,8,41));
        var details=await Task.Run(()=>SessionDetails(Interrupted(root,true)));
        var rows=RecoveryRows(details);
        check(Interrupted(root,false).Single()==pendingDir&&rows.Count==3&&details[0].path==pendingDir&&
            details[1].path==partialDir&&details[2].parts==2&&details[2].bytes==file.Length*2&&
            rows.All(r=>!r.title.Contains("ABCDEF"))&&rows[1].detail.Contains(T("Частичная копия"))&&
            rows[2].detail.Contains(T("Есть копия")),"manual recovery distinguishes pending, partial and complete copies by recording date and size");
        using(var menu=CreateMenu(this,rows,scale)){
            menu.Show(this,new Point(20,20));menu.Refresh();
            using(var frame=MenuFrame(menu))frame.Save(Path.Combine(dir,"recovery-menu.png"),System.Drawing.Imaging.ImageFormat.Png);
            menu.Close();
        }
        details[0].time=details[1].time;
        check(RecoveryRows(details).Select(row=>row.title).Distinct().Count()==3,"recovery rows disambiguate matching timestamps");
        await wait(()=>!refreshActive);
    }
 }
}
#endif
