#if PREVIEW_TEST
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task KeyChecks(){
        await Go("label");await KeyHelpers();
        await Act("scissors search","runFind('ножницы')");
        await Check3("S03-03 scissors","$('.results [data-act=area]')");
        await Act("file size","hide(false);runFind('вес файла')");
        await Check3("S03-03 file size","$('.results [data-act=format]')");
        await Act("field lookup","hide(false);runFind('боковая панель');$('.match-cfg').click()");
        await Check3("S03-02 scroll to setting","deskPages.current()==='settings'&&$('[data-nav=setup]').matches('.find-point')&&document.activeElement.dataset.nav==='setup'");
        await Act("delayed settings refresh","deskPages.draw();systemUI.enter('settings')");
        await Check3("S03-02 focus survives async details","$('[data-nav=setup]').matches('.find-point')&&document.activeElement.dataset.nav==='setup'");
        await Act("tips","$('[data-cfg-flag=captureTips]').click()");
        await Check3("S03-06 capture hint toggle","nativeApp.enabled('HideCaptureTips')&&deskPages.prefs.settings.tips");
        await Act("restore capture tips","$('[data-cfg-flag=captureTips]').click()");
        await Check3("capture tips saved","!nativeApp.enabled('HideCaptureTips')");
        await Act("lookup PrtScr","runFind('Print Screen')");
        await Check3("S03-04 key query","all('.results [data-rebind]').length>=5&&$('.results').innerText.split('выключены').length===2&&$('.results [data-rebind]').dataset.rebind==='1'");
        await Visual("key-search",0,0);
        await Act("edit from search","$('.results [data-rebind=\"1\"]').click()");
        await Check3("S03-04 goes to binding","$('.bind-dialog .key-title').innerText.includes('Монитор')");
        await Check3("S05-03 no second PrtScr","$('.bind-dialog').innerText.split('PrtScr').length===2");
        await Visual("key-edit");
        await Act("clear via Backspace","navPress('Backspace','Backspace',{},$('.key-entry'))");
        await Check3("S05-05 Backspace active only in editor","$('.key-entry').innerText.includes('Без сочетания')&&!$('[data-bind=ok]').disabled");
        await Act("save unset","$('[data-bind=ok]').click()");
        await Check3("S05-05 unset stored","nativeApp.number('KeyMonitor')===0");
        await Act("duplicate key",@"$('[data-key-index=""1""]').click();navPress('i','KeyI',{keyCode:73,ctrlKey:true},$('.key-entry'))");
        await Check3("S05-06 command-specific duplicate","$('.key-hint').innerText.includes('Пипетка')&&$('[data-bind=ok]').disabled");
        await Act("default for one","$('[data-bind=default]').click();$('[data-bind=ok]').click()");
        await Check3("S05-03 reset monitor","nativeApp.number('KeyMonitor')===44&&nativeApp.number('KeyRegion')===556");
        await Act("rare key",@"$('[data-key-index=""3""]').click();navPress('Multiply','NumpadMultiply',{keyCode:106,ctrlKey:true},$('.key-entry'))");
        await Check3("S05-08 system name","!$('.key-entry').textContent.includes('VK')&&!$('[data-bind=ok]').disabled");
        await Act("save key","$('[data-bind=ok]').click()");
        await Check3("S05-08 custom binding","nativeApp.number('KeyVideo')===618&&nativeApp.number('Keys')===0");
        await Act("review defaults","$('[data-host=defaults]').click()");
        await Check3("S05-04 only changed shown","all('.bind-reset .bind-standard').length===1");
        await Act("cancel defaults","hide()");
        await Check3("S05-04 cancel kept settings","nativeApp.number('KeyVideo')===618");
        await Act("accept defaults","$('[data-host=defaults]').click();$('[data-bind=confirm]').click()");
        await Check3("S05-04 reset global","nativeApp.bindings.every((key,i)=>nativeApp.number(key)===nativeApp.keyDefaults[i])");
        await Check3("S05-09 help not clickable","all('.reference-bindings button').length===0&&all('.editable-bindings button').length===8");
        await Visual("keys",1090,770);
        int old=conflicts;conflicts=2;LoadOptions(true);
        await Check3("S05-07 PrintScreen guidance","$('.key-busy')?.innerText.includes('Ножницы')");
        await Visual("keys-conflict",778,626);
        conflicts=old;LoadOptions(true);
        await Go("label");
        await Act("light","runFind('светлая тема');$('[data-quick-scheme=light]').click()");
        await Check3("S30-03 light scheme","nativeApp.number('Mode')===1&&desk.classList.contains('light')");
        await Visual("key-light");
        await Act("return dark","runFind('темная тема');$('[data-quick-scheme=dark]').click()");
        await Check3("S30-03 dark scheme","nativeApp.number('Mode')===2&&!desk.classList.contains('light')");
    }
 }
}
#endif
