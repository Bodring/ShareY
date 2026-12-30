#if PREVIEW_TEST
using System;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task KeyHelpers(){
        await Act("key helpers",@"window.navPress=(key,code=key,options={},b=document.activeElement)=>b.dispatchEvent(new KeyboardEvent('keydown',{bubbles:true,cancelable:true,key,code,...options}));
          window.runFind=t=>{searchCommands();const f=$('.quickSearch');f.value=t;f.dispatchEvent(new Event('input',{bubbles:true}))};
          window.ctrl={ctrlKey:true};window.alt={altKey:true};
          window.choose=(sel,v)=>{const e=$(sel);e.value=v;e.dispatchEvent(new Event('change',{bubbles:true}))};");
    }
    private async Task NavChecks(){
        await Go("label");await KeyHelpers();
        await Act("regular menu","window.origNav=deskPages.nav.state();deskPages.nav.apply({});qbtn('gallery').focus();navPress('ArrowDown')");
        await Check3("S02-07 pass picker","document.activeElement.dataset.act==='pipette'&&deskPages.current()==='label'&&!selecting");
        await Act("next page","navPress('Tab','Tab',ctrl)");
        await Check3("S02-08 ctrl tab","deskPages.current()==='record'");
        await Act("previous page","navPress('Tab','Tab',{ctrlKey:true,shiftKey:true})");
        await Check3("S02-08 reverse","deskPages.current()==='label'");
        await Go("gallery");
        await Act("remember gallery","window.g3=deskPages.get('gallery');g3.filter('image','Пример');window.loc=g3.candidates().filter(f=>f.name.startsWith('Пример'))[170].id;g3.showFile(loc)");
        await Task.Delay(260);
        await Act("leave and back","window.firstVisible=g3.timeline.status().active;deskPages.go('record');navPress('ArrowLeft','ArrowLeft',alt)");
        await Check3("S02-09 restore gallery context","deskPages.current()==='gallery'&&g3.selection.has(loc)&&g3.query()==='Пример'&&g3.timeline.status().active===firstVisible");
        await Act("mouse forward","document.body.dispatchEvent(new MouseEvent('mousedown',{bubbles:true,cancelable:true,button:4}))");
        await Check3("S02-09 forward","deskPages.current()==='record'");
        await Go("storage");
        await Act("up to settings","navPress('ArrowUp','ArrowUp',alt,document.body)");
        await Check3("S02-10 level up","deskPages.current()==='settings'");
        await Act("edit","$('[data-nav=setup]').click()");
        await Visual("sidebar-editor");
        await Act("change order","navPress('ArrowUp','ArrowUp',alt,$('[data-grip=gallery]'));$('[data-nav-item=gallery] .nav-check').click();choose('select[data-nav=compact]',1)");
        await Check3("S02-02 moved row","all('.nav-rule')[1].dataset.navItem==='gallery'");
        await Act("apply changes","$('[data-nav=save]').click()");
        await Check3("S02-03 / 04 compact hidden","!$('.quicklinks [data-act=gallery]')&&app.dataset.density==='compact'&&nativeApp.disk('navigation').main[1]==='gallery'&&qbtn('folder')&&qbtn('custom')");
        await Visual("sidebar-compact",1090,770);
        await Act("find hidden","runFind('Галерея')");
        await Check3("S02-03 hidden searchable","$('.results [data-act=gallery]')");
        await Act("open hidden","$('.results [data-act=gallery]').click()");
        await Check3("hidden page opens","deskPages.current()==='gallery'");
        await Go("settings");
        await Act("prefs","$('[data-nav=setup]').click();$('[data-nav=prefs]').click()");
        await Visual("sidebar-prefs",778,626);
        await Check3("essential settings locked","$('[data-nav-item=settings] .nav-check').disabled");
        await Act("reset order","$('[data-nav=reset]').click();$('[data-nav=save]').click()");
        await Check3("S02-05 original menu","deskPages.nav.list('main').join()==='label,record,gallery,pipette'&&app.dataset.density==='regular'");
        await Act("restore navigation","deskPages.nav.apply(origNav);deskPages.go('gallery');g3.filter();deskPages.go('label')");
    }
 }
}
#endif
