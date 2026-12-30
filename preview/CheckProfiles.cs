#if PREVIEW_TEST
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task ProfileChecks(){
        await Go("label");await KeyHelpers();
        await Act("isolate profile test",@"
         window.wasProfile={Cursor:+includeCursor,Save:+nativeApp.enabled('Save'),Copy:+nativeApp.enabled('Copy'),Format:nativeApp.number('Format'),FinishOnRelease:+nativeApp.enabled('FinishOnRelease')};
         for(let i=0;i<3;i++)if(nativeApp.config()['Preset'+(i+1)])nativeApp.send('profile',{slot:i,mask:0,title:''});
         nativeApp.send('apply',{seq:0,values:{Save:1,Copy:1,Format:0,Cursor:0,FinishOnRelease:0}});
         window.nameSlot=t=>{const el=$('#profile-name');el.value=t;el.oninput()};");
        await Check3("initial PNG","opts.format==='PNG'&&!includeCursor&&opts.mode==='С разметкой'&&!nativeApp.config().Preset1");
        await Act("new slot","qbtn('profile').click();$('[data-profiles=new]').click();nameSlot('Для инструкций')");
        await Check3("S08-03 scope","all('.slot-fields input:checked').map(x=>x.value).join()=='1,2,4'");
        await Visual("profile-set",1090,740);
        await Act("store slot","$('#slot-submit').click()");
        await Check3("S08-01 wrote native data","!!nativeApp.config().Preset1&&nativeApp.config().ProfileName1==='Для инструкций'&&nativeApp.number('PresetMask1')===7");
        await Act("review profile menu","qbtn('profile').click()");
        await Check3("S08-02 profile summary","$('[data-slot]').innerText.includes('PNG')&&$('[data-slot] kbd')");
        await Visual("profile-menu");
        await Act("safe rename","$('[data-profiles=manage]').click();$('[data-profile-edit]').click();nameSlot('Сборка <b> тест');navPress('1','Digit1',ctrl,$('#profile-name'))");
        await Check3("S08-04 input unaffected","$('#profile-name').value.includes('тест')");
        await Act("save new name","$('#slot-submit').click()");
        await Check3("S08-02 no injected markup","nativeApp.config().ProfileName1==='Сборка <b> тест'&&$('.profile-value').textContent==='Сборка <b> тест'&&!$('.profile-value b')");
        await Act("switch to clipboard","$('[data-act=profile]').click();all('[data-opt=profile]')[2].click();includeCursor=true;opts.format='JPEG';nativeApp.persist()");
        await Check3("clipboard only","!nativeApp.enabled('Save')&&nativeApp.enabled('Cursor')&&nativeApp.number('Format')===1");
        await Act("Ctrl+1","navPress('1','Digit1',ctrl)");
        await Check3("S01-08 confirm before saving","!!$('#apply-dest')&&!nativeApp.enabled('Save')");
        await Act("cancel profile","hide();navPress('1','Digit1',ctrl);$('#apply-dest').click()");
        await Check3("S08-04 after accept skipped cursor","nativeApp.enabled('Save')&&includeCursor&&opts.format==='PNG'&&opts.mode==='С разметкой'");
        await Act("replace with review","qbtn('profile').click();$('[data-profiles=manage]').click();$('[data-profile-update]').click();nameSlot('Рабочие скриншоты');all('.slot-fields input')[3].click();$('#slot-submit').click()");
        await Check3("S01-08 confirmation before replacing","$('#slot-back')&&nativeApp.number('PresetMask1')===7");
        await Act("back with edits","$('#slot-back').click()");
        await Check3("S08-02 editor kept draft","$('#profile-name').value==='Рабочие скриншоты'&&all('.slot-fields input')[3].checked");
        await Act("save update","$('#slot-submit').click();$('#slot-replace').click()");
        await Check3("S08-02 atomic replacement","nativeApp.number('PresetMask1')===15&&nativeApp.config().ProfileName1==='Рабочие скриншоты'");
        await Visual("profile-small",618,602);
        await Act("create third","qbtn('profile').click();$('[data-profiles=new]').click();all('.slot-tabs button')[2].click();nameSlot('Презентации');$('#slot-submit').click()");
        await Check3("third","!!nativeApp.config().Preset3");
        await Act("slot 1 again","navPress('1','Digit1',ctrl);qbtn('profile').click();$('[data-profiles=manage]').click()");
        await Visual("profile-list");
        await Act("delete","$('[data-profile-remove]').click();$('#slot-remove').click();nativeApp.send('profile',{slot:2,mask:0,title:''})");
        await Check3("no profiles","!nativeApp.config().Preset1&&!nativeApp.config().Preset3");
        await Go("after");
        await Act("clipboard only","all('[data-cfg-dest]')[2].click()");
        await Check3("switch to clipboard","!nativeApp.enabled('Save')");
        await Act("switch back","all('[data-cfg-dest]')[0].click()");
        await Check3("S01-08 direct settings","$('#apply-dest')&&!nativeApp.enabled('Save')");
        await Act("reset after cancel","hide();$('[data-cfg-reset]').click()");
        await Check3("S01-08 reset confirms","$('#apply-dest')&&!nativeApp.enabled('Save')");
        await Act("restore","hide();nativeApp.send('apply',{seq:0,values:wasProfile})");
    }
 }
}
#endif
