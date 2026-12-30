#if PREVIEW_TEST
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task AfterChecks(){
        await Go("after");await KeyHelpers();
        await Act("prepare after",@"
          window.afterOld=Object.fromEntries(['ShowPreview','PreviewCorner','PreviewSeconds','PreviewWidth','PreviewCompact','PreviewDoubleClick','ClipboardSeconds'].map(k=>[k,nativeApp.number(k)]));
          if(!deskPages.prefs.after.thumbnail)$('[data-cfg-flag=thumbnail]').click();
          window.setRange=(k,v)=>{const d=$('[data-cfg-id='+k+']');d.value=v;d.dispatchEvent(new Event('input',{bubbles:true}));d.dispatchEvent(new Event('change',{bubbles:true}))}");
        await Check3("S11-05 preview on","nativeApp.enabled('ShowPreview')&&$('.sample-panel')");
        await Act("choose TL","all('[data-cfg-corner]')[0].click();all('[data-cfg-width]')[1].click()");
        await Check3("S11-06 corner and width","nativeApp.number('PreviewCorner')===3&&nativeApp.number('PreviewWidth')===360");
        await Act("custom 353","setRange('width',353);setRange('seconds',9);choose('[data-cfg-id=double]',4);$('[data-cfg-flag=hover]').click();$('#notice').hidden=true;$('.sample-panel').scrollIntoView({block:'center'})");
        await Check3("S11-07/08/09/10 exact width and timing","nativeApp.number('PreviewSeconds')===9&&nativeApp.number('PreviewWidth')===353&&nativeApp.number('PreviewDoubleClick')===4&&nativeApp.number('PreviewCompact')!==afterOld.PreviewCompact&&nativeApp.number('ClipboardSeconds')===afterOld.ClipboardSeconds");
        await Visual("after-panel");
        await Visual("after-thin",748,595);
        await Act("preview","$('[data-host=sample]').click()");
        await Check3("S11-05 hidden native sample","$('[data-host=sample]')?.dataset.shown==='true'");
        await Act("restore","nativeApp.send('apply',{seq:0,values:afterOld})");
        await Check3("restored preview","Object.keys(afterOld).every(k=>nativeApp.number(k)===afterOld[k])");
    }
 }
}
#endif
