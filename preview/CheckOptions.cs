#if PREVIEW_TEST
using System;
using System.Drawing;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task OptionChecks(){
        await KeyHelpers();await Go("look");
        await Act("setup",@"
         window.os=()=>lookPanel.config();window.ob=id=>document.querySelector('[data-look='+id+']');
         window.pickStyle=(key,value)=>{const b=document.querySelector('[data-appearance='+key+']');b.value=value;b.dispatchEvent(new Event('change',{bubbles:true}))};
         window.pack=id=>{ob('packs').click();all('[data-use-pack]').find(n=>+n.dataset.usePack===id).click()};
         window.bottomLook=()=>$('.look-content').scrollTop=$('.look-content').scrollHeight;
         window.zoomTo=n=>{const p=$('.interface-size');p.value=n;p.dispatchEvent(new Event('change',{bubbles:true}))};
         window.readyArt=()=>all('#desk [data-art]:not([data-fixed-style])').filter(i=>!['logo','tray'].includes(i.dataset.art)).every(i=>+i.dataset.style===os().pack)&&all('#desk img[data-art]').every(i=>i.complete&&i.naturalWidth>0);
         ob('reset').click();bottomLook()");
        await Visual("look-options",1110,765);
        await Check3("icon samples on a single row","new Set(all('.row-packs .ic').map(b=>b.offsetTop)).size===1&&$('.row-packs .pack-strip').clientHeight<=24");
        await Act("sets","ob('packs').click()");
        await Visual("icon-packs");
        await Check3("seven styles, 63 previews","all('[data-use-pack]').length===7&&all('[data-use-pack] .ic').length===63&&readyArt()");
        await Act("outline","navPress('ArrowDown');document.activeElement.click()");
        await Check3("outline replaces visible icons","os().pack===1&&readyArt()&&all('.rail .sy-mask').length>=5");
        await Act("alternate",@"
         window.reviewSets=[];
         for(const [id] of styleNames){
           pack(id);
           if(os().pack!==id||all('.rail [data-art]').some(i=>i.getBoundingClientRect().width>16.6))reviewSets.push(id);
         }");
        await Check3("no enlarged icons","!reviewSets.length&&readyArt()");
        await Act("preview windows","pack(8);ob('preview').click()");
        await Visual("windows-symbols",1070,732);
        await Act("old style","navPress('Escape');pack(0);bottomLook()");
        await Check3("classic restored","os().pack===0&&readyArt()&&!$('.rail .sy-mask')");
        await Act("font check","window.fontReport=[];for(const [id] of [[11],[0],[16],[5],[18],[19],[25]]){pickStyle('face',id);const b=$('.type-specimen');fontReport.push([id,getComputedStyle(b).fontFamily,b.scrollWidth-b.clientWidth])}");
        LogStep("typefaces "+await JS("return fontReport"));
        await Check3("different faces","new Set(fontReport.map(a=>a[1])).size===7&&fontReport.every(a=>a[2]<=1)");
        await Act("title","pickStyle('title','hide');pickStyle('face',16);pack(7)");
        await Check3("hide title keeps toggle","!$('.brand').offsetWidth&&qbtn('fold').offsetWidth>0");
        await Act("confirm options","ob('save').click()");
        await Check3("native typography and pack","+nativeApp.config().FontIndex===16&&+nativeApp.config().HeadingFontIndex===16&&+nativeApp.config().IconPack===7");
        await Act("rebuild","lookPanel.restore()");
        await Check3("reload","os().face===16&&os().pack===7&&os().title==='hide'");
        await Go("look");
        await Act("standard","ob('reset').click();ob('save').click()");
        await Check3("icons restored in profile","+nativeApp.config().IconPack===0&&+nativeApp.config().FontIndex===11");
        await Go("look");
        ClientSize=new Size(ScalePx(630),ScalePx(525));await Task.Delay(320);
        Rectangle old=Bounds;
        await Act("title bar","pickStyle('title','mark');bottomLook()");
        await Visual("look-narrow");
        await Check3("compact with fixed fold","$('.brand img').offsetWidth>0&&!$('.brand .product').offsetWidth&&$('.header-input').offsetWidth>72");
        await Act("75 percent","zoomTo(69)");
        await Check3("min applied","os().scale===75&&innerWidth>780");
        await Act("keyboard","navPress('ArrowUp','ArrowUp',{},$('.interface-size'))");
        await Check3("step 5","os().scale===80");
        await Act("precise","navPress('ArrowDown','ArrowDown',{shiftKey:true},$('.interface-size'))");
        await Check3("step 1","os().scale===79");
        await Act("reset","navPress('0','Digit0',alt)");
        await Check3("Alt+0 restores","os().scale===100&&innerWidth<680");
        await Act("200 percent","zoomTo(230)");
        await Check3("200 accessible","os().scale===200&&innerWidth>=573&&innerHeight>=425&&$('.page-footer').getBoundingClientRect().bottom<=innerHeight+1");
        LogStep("viewport at 200 "+web.ZoomFactor+" "+await JS("return [innerWidth,innerHeight]"));
        await Act("show bottom","bottomLook()");
        await Visual("window200");
        await Check3("single row 200","$('.row-packs .pack-strip').clientHeight<=24");
        await Act("cancel scale","ob('cancel').click()");
        await Task.Delay(450);
        if(Math.Abs(web.ZoomFactor-1)>.01||old.Size!=Bounds.Size)throw new Exception("Cancel resize "+old+" => "+Bounds);
        await Go("look");
        await Act("save percent","zoomTo(115);ob('save').click()");
        await Check3("native 115","+nativeApp.config().Scale===115");
        await Act("reset remotely","navPress('0','Digit0',alt)");
        await Check3("global reset","+nativeApp.config().Scale===100");
    }
 }
}
#endif
