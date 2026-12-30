#if PREVIEW_TEST
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task OutputChecks(){
        await Go("label");await KeyHelpers();
        await Act("original quality",@"
           window.outputKeys=['Format','ExportScale','ExportFilter','ScaleAll','Quality','Compression','Threshold'];
           window.outputOld=Object.fromEntries(outputKeys.map(k=>[k,nativeApp.number(k)]));
           window.level=(id,v)=>{const s=$('#'+id);s.value=v;s.dispatchEvent(new Event('input',{bubbles:true}))};
           qbtn('format').click()");
        await Check3("S12-03 exact autoselect","$('#sample-bytes')?.dataset.exact>0");
        await Check3("S12-05 initial fold","!$('#scale-settings').open");
        await Visual("format-auto",1090,770);
        await Check3("S12-01 auto threshold","$('#limit-val').offsetWidth>0&&all('[data-fmt=choose]').length===3");
        await Act("compare only","window.priorLevels=[tuning.jpeg,tuning.png].join();const d=$('#pair input');d.value=17;d.dispatchEvent(new Event('input',{bubbles:true}))");
        await Check3("S12-02 split does not change quality","[tuning.jpeg,tuning.png].join()===priorLevels&&$('#pair input').value==='17'");
        await Act("restore divider","const d=$('#pair input');d.value=50;d.dispatchEvent(new Event('input',{bubbles:true}))");
        await Act("auto trial","level('jpeg-range',64)");
        await Check3("S12-03 explicit JPEG trial","$('#sample-bytes').dataset.exact>0&&$('.encode-comment').innerText.includes('Проба JPEG')&&opts.format==='Авто'");
        await Act("auto threshold","level('limit-val',1)");
        await Check3("S12-03 automatic JPEG","$('#sample-bytes').dataset.exact>0&&$('#sample-bytes').innerText.includes('JPEG')&&!$('.encode-comment').innerText.includes('Проба')");
        await Act("JPEG compression","all('[data-fmt=choose]')[2].click();for(const v of [75,79,52,39,42])level('jpeg-range',v)");
        await Check3("S12-03 JPEG delivered","$('#sample-bytes').dataset.exact>0&&$('#sample-bytes').textContent.includes('JPEG')&&tuning.jpeg===42");
        await Visual("format-jpeg");
        await Check3("S12-01 JPEG hides threshold","!$('#limit-val').offsetWidth&&$('#jpeg-range').offsetWidth>0");
        await Act("increase","formatPreview.expand();all('[data-scale]')[2].click();choose('[data-resample=filter]','3');$('[data-format-prop=all]').click()");
        await Check3("S12-06/07 window dimensions","$('#projected').innerText.includes('2400 × 1440')&&$('#preview-caption').innerText.includes('672 × 288')&&$('#sample-bytes').dataset.exact>0");
        await Visual("format-zoom");
        await Act("odd scale","level('scale-val',157);$('#scale-val').blur()");
        await Check3("S12-08 exact scaled size","$('#preview-caption').innerText.includes('528 × 226')&&$('.scale-info').innerText.includes('PDF')&&nativeApp.number('ExportScale')===100");
        await Visual("format-small",778,626);
        await Act("S12-04 reset","$('[data-fmt=reset]').click()");
        await Check3("S12-04 JPEG 92 defaults","tuning.jpeg===92&&opts.format==='Авто'&&nativeApp.number('Quality')===outputOld.Quality");
        await Act("cancel","$('[data-fmt=cancel]').click()");
        await Check3("cancel did not save","!beforeFormat&&outputKeys.every(k=>nativeApp.number(k)===outputOld[k])");
        await Act("search percent","runFind('масштаб результата');$('.results [data-act=outputScale]').click()");
        await Check3("scale search","$('#scale-settings')?.open&&document.activeElement.id==='scale-val'");
        await Act("PNG 180","all('[data-fmt=choose]')[1].click();level('scale-val',180);level('png-range',8);choose('[data-resample=filter]','1');$('[data-format-prop=all]').click()");
        await Check3("S12-03 exact PNG","$('#preview-caption').innerText.includes('605 × 259')&&$('#sample-bytes').dataset.exact>0&&$('#sample-bytes').textContent.includes('PNG')");
        await Act("apply","$('[data-fmt=apply]').click()");
        await Check3("S12-05..07 engine persisted","nativeApp.number('ExportScale')===180&&nativeApp.number('ExportFilter')===1&&nativeApp.enabled('ScaleAll')&&nativeApp.number('Compression')===8");
        await Act("restore 100","nativeApp.send('apply',{seq:0,values:outputOld})");
        await Check3("restored format","!beforeFormat&&outputKeys.every(k=>nativeApp.number(k)===outputOld[k])");
    }
 }
}
#endif
