#if PREVIEW_TEST
using System;
using System.Drawing;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task Routed(string title,string js,int command){
        testAction=0;
        await Act(title,js);
        for(int i=0;i<18&&testAction==0;i++)await Task.Delay(50);
        Verify(title+" "+testAction,testAction==command);
    }
    private async Task CoreUxChecks(){
        using(var gate=System.Threading.Mutex.OpenExisting(@"Local\ShareY_Preview_103_SideBySide_QA"))
        using(var probe=System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(
            System.Windows.Forms.Application.ExecutablePath,"--tray"){
            UseShellExecute=false,CreateNoWindow=true,WindowStyle=System.Diagnostics.ProcessWindowStyle.Hidden,
            WorkingDirectory=Program.Home})){
            bool done=await Task.Run(()=>probe.WaitForExit(6000));
            Verify("S01-05 duplicate exits without affecting original",done&&probe.ExitCode==0&&!IsDisposed);
        }
        var area=new Rectangle(-1024,378,1024,728);
        var normal=new Rectangle(-961,450,890,600);
        Verify("S01-07 disconnected fallback",FitToWorkArea(new Rectangle(1050,0,1160,807),area,normal)==normal);
        Verify("S01-07 negative screen",FitToWorkArea(normal,area,area)==normal);
        Verify("S01-07 full window visible",FitToWorkArea(new Rectangle(-930,305,1600,900),area,normal)==area);
        await Go("label");await KeyHelpers();
        await Act("system controls",@"window.buttonX=()=>qbtn('fold').getBoundingClientRect().left;window.xfold=buttonX();qbtn('fold').click()");
        await Task.Delay(300);
        await Check3("S02-01 left toggle","Math.abs(xfold-buttonX())<1&&isSlim()");
        await Act("restore sidebar","qbtn('fold').click()");
        await Check3("S26-01 window controls","$('.titlebar')&&all('[data-edge]').length===8&&['min','max','close'].every(k=>$('.titlebar [data-system='+k+']'))");
        await Act("open search","runFind('');navPress('ArrowDown')");
        await Check3("S03-05 next","searchIdx===1");
        await Act("previous","navPress('ArrowUp')");
        await Check3("S03-05 previous","searchIdx===0");
        await Act("close","navPress('Escape')");
        await Check3("S03-05 escape","!$('.quickSearch')");
        await Act("search for gallery","runFind('Галерея');navPress('Enter')");
        await Check3("S03-05 open","deskPages.current()==='gallery'");
        await Go("label");
        await Check3("S07-02 separate capture and dropdown","['area','window','display','windowMenu'].every(a=>qbtn(a)?.offsetWidth>0)&&(!qbtn('displayMenu')||qbtn('displayMenu')!==qbtn('display'))");
        await Check3("S07-03 repeat unavailable","$('[data-act=repeat]')?.disabled&&!repeatable&&qbtn('ocr')");
        await Routed("S07-02 area","qbtn('area').click()",109);
        await Routed("S07-02 monitor","qbtn('display').click()",110);
        Verify("S07-02 monitor target",testMonitor!=IntPtr.Zero&&monitors.ContainsKey(testTarget));
        await Routed("S07-03 screen OCR","qbtn('ocr').click()",1003);
        await Routed("S09-01 markup once","window.oldMode=opts.mode;qbtn('annotate').click()",1006);
        await Check3("S09-01 mode unchanged","opts.mode===oldMode&&oldMode===domains.mode[0]&&nativeApp.enabled('FinishOnRelease')");
        await Routed("S07-08 PDF","qbtn('extra').click();$('.pop [data-act=openPDF]').click()",115);
        await Routed("S07-08 project","qbtn('extra').click();$('.pop [data-act=openProject]').click()",1002);
        await Go("regionSettings");
        await Act("sliders",@"window.pref=(k,v)=>{const n=$('[data-cfg-id='+k+']');n.value=v;n.dispatchEvent(new Event('input',{bubbles:true}));n.dispatchEvent(new Event('change',{bubbles:true}))};
         window.flag=k=>$('[data-cfg-flag='+k+']').click();window.option=n=>nativeApp.number(n);
         window.oldConfig=Object.fromEntries(['FrameRatio','RegionDim','SpaceText','Magnifier','LoupeGrid','LoupeZoom','CaptureSound','ActionSound','HDR','HDRForce','Copy','Save'].map(k=>[k,option(k)]));
         pref('aspect',nativeApp.ratios[1]);pref('dim',48);pref('space',1);nativeApp.persist()");
        await Check3("S09-02 live example","option('FrameRatio')===1&&option('RegionDim')===48&&$('.region-sample .config-sample').style.getPropertyValue('--shape')==='1'&&$('.region-sample .config-sample').style.getPropertyValue('--dim')==='48%'");
        await Check3("S21-04 space OCR","option('SpaceText')===1&&$('.region-sample .intro-text').innerText.includes('Пробел распознаёт текст')");
        await Act("no loupe","pref('space',0);if(option('Magnifier'))flag('magnify');nativeApp.persist()");
        await Check3("S09-03 collapsed","!option('Magnifier')&&!$('[data-cfg-id=zoom]')&&!$('[data-cfg-flag=grid]')");
        await Check3("S21-04 space editor","option('SpaceText')===0&&$('.region-sample .intro-text').innerText.includes('Пробел открывает разметку')");
        await Act("grid","flag('magnify');flag('grid');pref('zoom','12');nativeApp.persist()");
        await Check3("S09-03 magnifier","option('Magnifier')===1&&option('LoupeGrid')!==oldConfig.LoupeGrid&&option('LoupeZoom')===12");
        await Go("after");
        await Act("independent sounds","flag('click');nativeApp.persist()");
        await Check3("S11-03 shutter only","option('CaptureSound')!==oldConfig.CaptureSound&&option('ActionSound')===oldConfig.ActionSound");
        await Act("completion","flag('end');nativeApp.persist()");
        await Check3("S11-03 completion","option('ActionSound')!==oldConfig.ActionSound");
        foreach(int id in new[]{1,2,0}){
            await Act("destination","all('[data-cfg-dest]')["+id+"].click();if("+id+"===0){if(!$('#apply-dest'))throw Error('confirmation missing');$('#apply-dest').click()}nativeApp.persist()");
            await Check3("S11-01 destination "+id,"option('Copy')==="+(id==1?0:1)+"&&option('Save')==="+(id==2?0:1)+"&&opts.dest===domains.dest["+id+"]");
        }
        await Go("colors");
        foreach(string id in new[]{"manual","none","auto"}){
            await Act("HDR","choose('[data-cfg-id=hdr]','"+id+"');nativeApp.persist()");
            await Check3("S10-06 "+id,"option('HDR')==="+(id=="none"?0:1)+"&&option('HDRForce')==="+(id=="manual"?1:0));
        }
        await Act("restore","nativeApp.send('apply',{seq:0,values:oldConfig})");
        await Check3("original settings","Object.keys(oldConfig).every(k=>option(k)===oldConfig[k])");
        ClientSize=new Size(ScalePx(960),ScalePx(648));await Task.Delay(350);
        await Act("advanced lookup","runFind('ttf');$('.match-cfg').click()");
        await Check3("S01-10 classic tools","$('[data-group=classicTools]')?.open&&all('[data-group=classicTools] [data-classic]').map(n=>n.dataset.classic).join()==='0,1,7,14,16,19'");
        await Task.Delay(350);
        await Act("scroll to advanced","$('.page-scroll').scrollTop=99999");
        await Visual("compatibility");
        await Check3("icons available","all('[data-group=classicTools] img').every(n=>n.naturalWidth>0)");
        await Act("old theme page",@"$('[data-classic=""7""]').click()");
        await Check("classic child opened","(nativeApp.flags()&2)===2",5000);
        Program.Send(Op.Classic,-1);
        await Check("classic child closed","(nativeApp.flags()&2)===0",5000);
        await Go("label");
    }
 }
}
#endif
