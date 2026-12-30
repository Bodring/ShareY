#if PREVIEW_TEST
using System;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    string testText;
    private async Task LookChecks(){
        await KeyHelpers();await Go("look");
        await Act("baseline",@"
          window.lb=id=>document.querySelector('[data-look='+id+']');
          window.ls=()=>lookPanel.config();window.le=(id,val)=>{const el=$('#code-'+id);el.value=val;el.dispatchEvent(new Event('input',{bubbles:true}))};
          window.ln=s=>{const a=$('.own-title');a.value=s;a.oninput()};
          window.lsides=()=>{const c=ls();return [c.color,c.accent,c.light,c.other.color,c.other.accent,c.linked]};
          lb('reset').click()");
        await Check3("ten suggested","all('[data-palette]').length===10&&+theme===5&&ls().linked");
        await Act("all families","lb('all').click()");
        await Check3("eighteen families","all('[data-palette]').length===18");
        await Visual("look-all",1140,880);
        await Act("exercise families",@"
          window.contrastReport=[];
          const l=hex=>hex.match(/[\da-f]{2}/gi).map(x=>parseInt(x,16)/255).map(v=>v<=.04045?v/12.92:((v+.055)/1.055)**2.4).reduce((s,v,i)=>s+v*[.2126,.7152,.0722][i],0);
          const c=(a,b)=>(Math.max(l(a),l(b))+.05)/(Math.min(l(a),l(b))+.05);
          for(const mode of ['light','dark']){
            document.querySelector('[data-scheme='+mode+']').click();
            for(const b of all('[data-palette]')){
              b.click();const t=lookPanel.palette(theme);
              if(+b.dataset.palette!==theme||t.light!==+(mode==='light')||ls().other.color!==theme)throw Error('linked switch');
              const normal=c(t.text,t.base),button=c(desk.style.getPropertyValue('--on'),t.accent);
              if(Math.min(normal,button)<4.5)contrastReport.push([mode,t.name,normal,button]);
            }
          }");
        LogStep("contrast "+await JS("return contrastReport"));
        await Check3("36 contrasts","contrastReport.length===0");
        await Act("independent sides",@"lb('reset').click();lb('all').click();lb('linked').click();$('[data-scheme=light]').click();$('[data-palette=""12""]').click();$('[data-accent=blue]').click();$('[data-scheme=dark]').click()");
        await Check3("independent sides","lsides().join()==='5,auto,0,12,blue,false'");
        await Act("sample","lb('palette').click()");
        await Visual("palette",1060,750);
        await Act("invalid","le('ink','ABC12!')");
        await Check3("invalid HEX","lb('setColors').disabled&&$('#code-ink').getAttribute('aria-invalid')==='true'&&ls().ink===''");
        await Act("contrast","le('custom','#abc');le('paper','1C202A');le('ink','222733')");
        await Check3("warning","lb('setColors').disabled&&!lb('legible').hidden");
        await Visual("palette-warning",590,520);
        await Act("suggest","lb('legible').click()");
        await Check3("readable","!lb('setColors').disabled&&$('#code-ink').value!=='#222733'");
        testAction=0;
        await Act("choose accent","$('[data-sample-hex=custom]').click()");
        if(testAction!=2002)throw new Exception("Theme eyedropper would target clipboard");
        await Act("color callback","lookPanel.receive(0xFFAB70)");
        await Check3("BGR returned","$('#code-custom').value==='#70ABFF'&&!lb('setColors').disabled");
        await Act("copy expanded hex","le('ink','fff');$('[data-copy-hex=ink]').click()");
        if(testText!="#FFFFFF")throw new Exception("HEX expansion failed");
        await Act("save draft","lb('setColors').click();lb('name').click();ln('Ночная');lb('store').click()");
        await Check3("saved private pair","ls().library.some(s=>s.name==='Ночная'&&s.pair[0].custom==='#70abff'&&s.pair[1].accent==='blue')&&ls().paper==='#1c202a'");
        await Act("existing name","lb('name').click();ln('ночная')");
        await Check3("update or copy","!lb('clone').hidden&&lb('store').textContent==='Обновить'");
        await Act("copy","lb('clone').click();$('[data-accent=mint]').click();lb('name').click();ln('Ночная');lb('store').click()");
        await Check3("independent names","ls().library.filter(t=>t.name.toLowerCase().startsWith('ночная')).length===2");
        await Act("delete","$('[data-remove-theme]').click();$('[data-remove-saved]').click()");
        await Check3("still current","ls().accent==='mint'&&ls().paper==='#1c202a'");
        await Act("reset colors","lb('palette').click();lb('resetColors').click();lb('setColors').click()");
        await Check3("keep layout and other side","ls().paper===''&&ls().ink===''&&ls().accent==='auto'&&!ls().linked&&ls().other.color===12");
        await Act("apply saved","$('[data-library]').click();$('[data-shell=panes]').click();lb('preview').click()");
        await Visual("appearance-live",1120,732);
        await Check3("preview doesn't commit","deskPages.paused()&&ls().paper==='#1c202a'&&app.inert&&document.activeElement.dataset.look==='before'");
        await Act("hold space","navPress(' ','Space')");
        await Check3("before","ls().paper===''&&$('[data-look=before]').getAttribute('aria-pressed')==='true'");
        await Act("release","document.dispatchEvent(new KeyboardEvent('keyup',{key:' '}))");
        await Check3("after","ls().paper==='#1c202a'&&app.dataset.frame==='panes'");
        await Act("stay","navPress('Escape')");
        await Check3("focus restored","!app.inert&&!deskPages.paused()&&document.activeElement===lb('preview')");
        await Act("leave preview","lb('preview').click();$('.look-live [data-look=cancel]').click()");
        await Check3("cancel changes","!deskPages.paused()&&ls().paper===''&&ls().frame==='inset'&&!ls().library.length");
        await Go("look");
        await Act("persist two sides",@"lb('linked').click();$('[data-scheme=light]').click();lb('all').click();$('[data-palette=""16""]').click();$('[data-accent=blue]').click();$('[data-scheme=dark]').click();lb('save').click()");
        await Check3("two native sides","+nativeApp.config().Theme===14&&+nativeApp.config().OtherTheme===21&&+nativeApp.config().OtherAccent===0xb36717");
        await Act("recreate","lookPanel.restore()");
        await Check3("reload sides","lsides().join()==='5,auto,0,16,blue,false'");
        await Go("look");
        await Act("restore","lb('reset').click();lb('save').click()");
        await Check3("restore sides","+nativeApp.config().OtherTheme===14&&ls().linked&&ls().scheme==='dark'");
    }
 }
}
#endif
