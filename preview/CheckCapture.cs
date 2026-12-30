#if PREVIEW_TEST
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task CaptureChecks(){
        await Go("label");await KeyHelpers();
        await Act("native menu","qbtn('windowMenu').click()");
        await Check3("S07-05 two variants","$('.pop [data-act=windowRegion]').innerText.includes('1:1')&&$('.pop [data-act=windowDense]').innerText.includes('HiDPI')");
        await Visual("window-variants");
        await Act("extra","hide();qbtn('extra').click()");
        await Check3("S07-04 scroll and multi","['multi','scroll','browser'].every(id=>$('.pop [data-act='+id+']'))");
        await Visual("capture-extra");
        await Act("browser","$('.pop [data-act=browser]').click()");
        await Check3("S07-09 / S13-04 Firefox","$('.browser-link').dataset.status!=='pending'&&$('.browser-link').dataset.status!=='Error'&&$('.link-path small').textContent.includes('LiteCapture.exe')&&$('.browser-link').innerText.includes('about:debugging')&&!$('.browser-link').innerText.includes('edge://')");
        await Visual("browser-firefox");
        await Act("edge","all('[data-browser]')[2].click()");
        await Check3("S13-04 Edge","$('.browser-link').dataset.status!=='pending'&&$('.browser-link').innerText.includes('edge://')&&!$('.browser-link').innerText.includes('about:debugging')");
        await Visual("browser-edge",778,626);
        await Act("search Chromium","hide();runFind('chrome');$('.results [data-act=browser]').click();all('[data-browser]')[1].click()");
        await Check3("S13-04 Chrome","$('.browser-link').dataset.status!=='pending'&&$('.browser-link').innerText.includes('chrome://')&&!$('.browser-link').innerText.includes('edge://')");
        await Act("edit actions","hide();window.qBefore=quick().slice();qbtn('extra').click();$('.pop [data-act=editor]').click();$('.pop [data-tool=qr]').click();$('.pop [data-tool=scroll]').click();hide()");
        await Check3("S07-04 pinned","quick().includes('scroll')&&qbtn('scroll')");
        await Act("restore list","toolbars[layout]=qBefore;render();nativeApp.persist();runFind('несколько областей')");
        await Check3("S07-04 multi searchable","$('.results [data-act=multi]')");
        await Act("search for window detection","hide();runFind('автоопределение');$('.match-cfg').click()");
        await Check3("S09-05 target option","$('.find-point[data-cfg-flag=detect]')");
        await Act("options snapshot",@"
            window.rcOld=Object.fromEntries(['Detect','Shadow','Compact','AutoMoveToolbar','Toolbar','ToolbarLinked','FrameButtons'].map(k=>[k,nativeApp.number(k)]));
            $('[data-cfg-flag=detect]').click();$('[data-cfg-flag=shadow]')?.click();$('[data-cfg-flag=move]').click();");
        await Check3("S09-05/06/09 flags","nativeApp.number('Detect')!==rcOld.Detect&&(!nativeApp.canShadow()||nativeApp.number('Shadow')!==rcOld.Shadow)&&nativeApp.number('AutoMoveToolbar')!==rcOld.AutoMoveToolbar");
        await Act("bar lookup","runFind('кнопки подтверждения');$('.match-cfg').click()");
        await Check3("S03-02 advanced open","$('details[data-group=bar]').open&&$('.find-point [data-cfg-id=buttons]')");
        await Act("custom toolbar",@"
          choose('[data-cfg-id=buttons]','3');$('[data-cfg-flag=compact]').click();
          if(nativeApp.enabled('ToolbarLinked'))$('[data-cfg-flag=linked]').click();
          const el=$('[data-cfg-id=bar]');el.value=125;el.dispatchEvent(new Event('input',{bubbles:true}));el.dispatchEvent(new Event('change',{bubbles:true}));
          $('.page-scroll').scrollTop=99999;$('#notice').hidden=true");
        await Check3("S09-08/10/11 buttons compact and 125 percent","nativeApp.number('FrameButtons')===3&&nativeApp.number('Compact')!==rcOld.Compact&&nativeApp.number('Toolbar')===125&&$('[data-group=bar] summary small').innerText.includes('125%')&&!nativeApp.enabled('ToolbarLinked')&&$('details[data-group=bar]').open");
        await Visual("capture-panel");
        await Act("restore panel","nativeApp.send('apply',{seq:0,values:rcOld})");
        await Check3("restored panel","Object.keys(rcOld).every(k=>nativeApp.number(k)===rcOld[k])");
    }
 }
}
#endif
