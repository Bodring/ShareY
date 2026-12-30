#if PREVIEW_TEST
using System;
using System.Drawing;
using System.Linq;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task PhotoChecks(){
        await KeyHelpers();await Go("label");
        await Act("menu",@"
            window.vx=k=>$('[data-vx='+k+']');
            window.vKey=(key,code=key,mods={})=>navPress(key,code,mods,$('.viewer-dialog'));
            window.vxOpen=()=>deskPages.viewer.open(files.find(f=>f.name==='Рассвет.jpg')||files[0],files);
            vxOpen();vx('actions').click()");
        await Check3("photo actions","!!vx('float')&&!!vx('text')&&!!vx('qr')&&!!vx('native')");
        await Visual("photo-menu",927,706);
        await Check3("menu items on one baseline","new Set(all('.vx-menu button>span').map(el=>Math.round(el.getBoundingClientRect().x))).size===1");
        await Act("close actions","vKey('Escape');vKey('Enter','Enter',ctrl);vKey('o','KeyO',ctrl)");
        Verify("S31-05 same file",testRevealed!=null&&testRevealed==testOpened);
        await Act("S31-04 pin","vKey('p','KeyP')");
        await Check3("S31-04 pinned","pinned.size===1");
        if(references.Count==1){
            var photo=references.First().Value;
            var size=photo.Width;photo.ResizeAt(new Point(22,22),.01);
            Verify("S31-04 fit + on top",photo.TopMost&&!photo.ShowInTaskbar&&photo.Width!=size);
        }
        await Act("unpin + edit","vKey('p','KeyP');vKey('e','KeyE')");
        await Check3("S31-05 edit","!pinned.size&&!!$('.va-canvas')");
        await Act("close editor and viewer","vx('cancel-edit').click();vx('close').click()");
        FromMemory(SampleArt(true),++fakeSequence);
        await Check3("code fixture","last?.clipOnly&&qbtn('view')");
        await Act("lookup ruler","runFind('линейка');$('.results [data-act=measure]').click()");
        await Check3("S32-01 ruler through search","$('[data-tool=measure]')?.getAttribute('aria-pressed')==='true'");
        await Act("QR in memory","vx('cancel-edit').click();qbtn('view').click();vx('actions').click();vx('qr').click()");
        await Check("S32-03 two QR","all('[data-vx=qr-item]').length===2",10000);
        await Act("inspect text first","if(!vx('qr-open').hidden)all('[data-vx=qr-item]')[1].click();vx('qr-copy').click()");
        await Check3("S32-03 no link","vx('qr-open').hidden&&$('.qr-result pre').textContent.includes('Привет')");
        Verify("S32-03 retained newlines",lastCopyTest?.Contains("\nLine 2")==true);
        await Act("show website", "all('[data-vx=qr-item]').find(b=>b.getAttribute('aria-pressed')==='false').click()");
        await Check3("S32-03 allow link","!vx('qr-open').hidden&&$('.qr-result pre').textContent.includes('example.org')");
        await Visual("qr",936,698);
        Verify("S32-03 no implicit visit",lastCopyTest?.Contains("\nLine 2")==true);
        await Act("explicit visit intercepted","vx('qr-open').click()");
        Verify("S32-03 exact host",lastCopyTest?.Contains("example.org")==true);
        Verify("S32-03 link filtering",new[]{"file:///D:/example","javascript:void(0)","http://site.org@other.org","ms-settings:","http://site.org\n"}.All(s=>Website(s)==null));
        await Act("cancel", "vKey('Escape');vx('close').click()");
        Verify("QR forgotten",qrPayload==null);
        await Act("late response", "deskPages.viewer.open(last,[last,files[0]],{scan:true});vx('next').click()");
        await Task.Delay(880);
        await Check3("late QR ignored","!$('.qr-result')&&!!vx('star')");
        await Act("close","vx('close').click()");
        fakeSequence++;CheckClipboard();await Go("gallery");
        testOpened=testRevealed=null;
        await Act("S31-05 grid", "window.firstPic=all('[data-g-pick]').find(el=>files.some(f=>!f.type&&f.id===+el.dataset.gPick));navPress('Enter','Enter',ctrl,firstPic);navPress('o','KeyO',ctrl,firstPic);navPress('p','KeyP',{},firstPic)");
        await Check3("S31-04 from gallery", "pinned.has(+firstPic.dataset.gPick)");
        Verify("S31-05 same grid file",testRevealed!=null&&testRevealed==testOpened);
        await Act("from grid edit", "navPress('p','KeyP',{},firstPic);navPress('e','KeyE',{},firstPic)");
        await Check3("S31-05 grid to edit","!pinned.size&&!!$('.va-canvas')");
        await Act("finish","vx('cancel-edit').click()");
    }
 }
}
#endif
