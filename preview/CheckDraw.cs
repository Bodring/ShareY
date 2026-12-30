#if PREVIEW_TEST
using System;
using System.Linq;
using System.IO;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task DrawHelpers(){
        await KeyHelpers();await Go("label");
        await Act("start editor",@"
          window.editNow=()=>deskPages.viewer.open(files.find(f=>f.name==='Рассвет.jpg')||files[0],files,{edit:true});
          window.va=k=>$('[data-vx='+k+']');
          window.vaKey=(code,key,mods={},target=$('.viewer-dialog'))=>navPress(key,code,mods,target);
          window.vaSelect=code=>vaKey('Key'+code,code.toLowerCase());
          window.vaTool=k=>{if(!$('[data-tool='+k+']'))va('tools-all').click();$('[data-tool='+k+']').click()};
          window.point=(type,x,y,extra={},target=$('.va-canvas'))=>{
           const b=$('.va-canvas').getBoundingClientRect();
           target.dispatchEvent(new PointerEvent('pointer'+type,{button:0,bubbles:true,isPrimary:true,clientX:b.x+b.width*x,clientY:b.y+b.height*y,pointerId:1,...extra}))};
          window.draw=(k,x,y,u,v,extra={})=>{if(k)vaTool(k);point('down',x,y,extra);point('move',u,v,extra);point('up',u,v,extra)};
          window.tap=(x,y,opts={})=>{point('down',x,y,opts);point('up',x,y,opts)};
          window.typed=s=>{const t=$('.va-text');t.value=s;t.dispatchEvent(new Event('input'));vaKey('Enter','Enter',{},t)};
          window.markAt=(k,x,y,s)=>{vaTool(k);tap(x,y);typed(s)};
          window.undoArt=()=>va('undo').click();
          window.redoArt=()=>va('redo').click();
          window.focusBox=()=>$('.va-focus')?.getBoundingClientRect();
          window.pixels=(x,y,c=$('.va-canvas'))=>[...c.getContext('2d').getImageData(Math.round(x*c.width),Math.round(y*c.height),1,1).data];
          window.finishEdit=()=>{va('cancel-edit').click();va('discard')?.click()};
          editNow()");
        await Check3("art image","$('.va-canvas')&&$('.vx-asset img')?.naturalWidth>0");
    }
    private async Task DrawChecks(){
        await DrawHelpers();
        await Check3("S20-01 start on image","va('tools-all')&&va('save').disabled");
        await Act("choose drawing","va('tools-all').click()");
        await Check3("S19-07 short and long","all('.va-toolgroups [data-tool]').length>=19&&!va('classic-edit').disabled");
        await Visual("art-tools",1090,790);
        await Act("draw shapes",@"
          va('tools-all').click();draw('rectangle',.12,.35,.38,.71);
          draw('arrow',.6,.28,.365,.5);
          vaTool('step');tap(.14,.35);
          markAt('speech-balloon',.6,.18,'Граница кадра\nСлева от хребта')");
        await Check3("S20-05 balloon","!!$('[data-grabber=tail]')&&all('[data-grabber]').length===6");
        await Visual("art",1110,806);
        await Act("multi-line", "vaKey('Enter','Enter')");
        await Check3("S21-06 multi-line","$('.va-text')?.value.includes('\\n')&&$('.va-text').tagName==='TEXTAREA'");
        await Act("shift and cancel","const t=$('.va-text');t.value='Не сохранять';vaKey('Enter','Enter',{shiftKey:true},t);window.inText=!!$('.va-text');vaKey('Escape','Escape',{},t);vaKey('Enter','Enter')");
        await Check3("S21-06 rollback","inText&&$('.va-text')?.value.startsWith('Граница')");
        await Act("edit","typed('Второй план\\nВершины');vaKey('ArrowRight','ArrowRight',{shiftKey:true})");
        await Check3("S20-05 changed","!$('.va-text')&&!!$('[data-grabber=tail]')");
        await Act("duplicate","vaKey('KeyD','d',ctrl);vaKey('KeyL','l',ctrl)");
        await Check3("S20-17/19 lock","!!$('.va-focus.locked')&&va('remove').disabled");
        await Act("move unlocked group","window.nativeX=()=>parseFloat($('.va-focus').style.left)/100*$('.va-canvas').width;window.lockedPos=nativeX();vaKey('KeyA','a',ctrl);vaKey('ArrowRight','ArrowRight',ctrl);va('objects').click()");
        await Check3("S20-15 multi and alignment","all('.va-focus').length===4&&all('[data-vx=align]').length===8&&!!va('unlock')");
        await Visual("art-objects",1090,762);
        await Act("align","$('[data-dir=space-x]').click();undoArt();redoArt();undoArt();vaKey('KeyA','a',ctrl);va('remove').click()");
        await Check3("S20-19 retained locked","va('save').disabled===false&&!$('.va-focus')");
        await Act("verify locked position","vaSelect('V');tap(.65,.24)");
        await Check3("position","$('.va-focus.locked')&&Math.abs(nativeX()-lockedPos)<.01");
        await Act("clear", "va('objects').click();va('unlock').click();vaKey('KeyA','a',ctrl);va('remove').click()");
        await Check3("cleared","va('save').disabled");
        await Act("transform","draw('rectangle',.1,.2,.3,.4);vaSelect('V');tap(.2,.3)");
        await Check3("selection","!!$('[data-grabber=edge11]')");
        await Act("resize","window.widthBefore=focusBox().width;point('down',.3,.4,{},$('[data-grabber=edge11]'));point('move',.47,.6);point('up',.47,.6)");
        await Check3("S20-16 resized","focusBox().width>widthBefore*1.5");
        await Act("turn","point('down',.28,.15,{},$('[data-grabber=turn]'));point('up',.6,.29,{shiftKey:true});va('style').click()");
        await Check3("S20-16 angle","Math.abs(+$('#va-angle').value)>20");
        await Act("HEX","const e=$('#va-hex');e.value='82adff';e.dispatchEvent(new Event('change'));const n=$('#va-alpha');n.value=52;n.dispatchEvent(new Event('input'));");
        await Visual("art-style",778,626);
        await Check3("popover inside resized window","$('.va-fly').getBoundingClientRect().bottom<$('.viewer-dialog').getBoundingClientRect().bottom");
        await Act("S20-21 copy style","va('copy-style').click();draw('ellipse',.62,.2,.85,.65);vaSelect('V');tap(.7,.4);vaKey('KeyV','v',{ctrlKey:true,shiftKey:true});va('style').click()");
        await Check3("S20-14 style transfer","$('#va-hex').value==='#82adff'&&$('#va-alpha').value==='52'&&$('#va-angle').value==='0'");
        await Act("shift select","vaKey('Escape','Escape');tap(.25,.33,{shiftKey:true})");
        await Check3("S20-15 shift","all('.va-focus').length===2");
        await Act("S20-17 alt duplicate","draw(null,.7,.4,.7,.61,{altKey:true});vaKey('KeyA','a',ctrl)");
        await Check3("alt-duplicate","all('.va-focus').length===4");
        await Act("marquee","draw('select',.01,.01,.99,.99)");
        await Check3("marquee","all('.va-focus').length===4");
        await Act("S20-11 cover","draw('cover',.21,.33,.54,.64);draw('rectangle',.4,.4,.75,.6);va('save-options').click();va('flat-preview').click()");
        await Check3("S20-11 opaque cover","$('.va-output canvas')&&String(pixels(.40,.47,$('.va-output canvas')))==='23,25,33,255'");
        await Visual("art-proof",980,711);
        await Act("done","va('resume').click();finishEdit()");
    }
 }
}
#endif
