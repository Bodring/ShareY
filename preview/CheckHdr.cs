#if PREVIEW_TEST
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task HdrChecks(){
        await Go("colors");await KeyHelpers();
        await Check3("S10-07 fixture monitors","all('[data-hdr-rule]').length===2&&$('#hdr-list').textContent.includes('Studio')");
        await Act("show exceptions","$('[data-group=displays]').open=true;if(deskPages.prefs.colors.hdr!=='auto')choose('[data-cfg-id=hdr]','auto');$('[data-hdr-demo]').click()");
        await Check3("S10-09 keyboard accessible demo","document.activeElement.id==='hdr-split'&&$('#hdr-split').offsetWidth>100");
        await Act("split","const chooseRange=$('#hdr-split');chooseRange.value=36;chooseRange.dispatchEvent(new Event('input'));choose('[data-hdr-rule]','2');$('[data-hdr-refresh]').click()");
        await Check3("S10-08 persisted override","$('#hdr-list .config-row small')?.textContent.includes('Без коррекции')&&$('#hdr-split').parentElement.style.getPropertyValue('--split')==='36%'");
        await Visual("hdr",1090,774);
        await Act("global off","choose('[data-cfg-id=hdr]','none')");
        await Check3("S10-08 global precedence","$('#hdr-list').innerText.includes('Отключено для всех')&&all('[data-hdr-rule]').every(s=>s.disabled)&&nativeApp.number('HDR')===0");
        await Visual("hdr-small",778,626);
        await Act("auto back","choose('[data-cfg-id=hdr]','auto')");
        await Check3("global auto","nativeApp.number('HDR')===1&&!$('[data-hdr-rule]').disabled&&$('[data-hdr-rule]').value==='2'");
        await Act("reset override","choose('[data-hdr-rule]','3');$('[data-hdr-refresh]').click()");
        await Check3("S10-08 restore inheritance","$('#hdr-list .config-row small')?.textContent.includes('Коррекция включена')&&$('[data-group=displays] small')?.textContent.includes('общие')");
        await Act("invalid monitor","nativeApp.send('hdr',{key:'0000000000000000',rule:1})");
        await Check3("unknown monitor rejected","notice.innerText.includes('Не удалось сохранить правило')");
        await Go("label");
    }
 }
}
#endif
