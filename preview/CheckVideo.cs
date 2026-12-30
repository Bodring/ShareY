#if PREVIEW_TEST
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task VideoChecks(){
        await Go("video");await KeyHelpers();
        await Act("custom resolution",@"window.cfgSet=(k,v)=>{choose('[data-cfg-id=""'+k+'""]',v);nativeApp.persist()};
         window.cfgPreset=n=>$('[data-cfg-quality=""'+n+'""]').click();
         window.recModel=deskPages.get('record');
         window.recOpt=(k,v)=>{$('[data-rec-menu='+k+']').click();$('[data-rec-choice='+k+'][data-value=""'+v+'""]').click()};
         window.n=key=>nativeApp.number(key);
         cfgSet('mp4.width',1280);cfgSet('mp4.fps',24);cfgSet('mp4.rate',10)");
        await Check3("S23-05 native MP4","n('MP4Preset')===3&&n('MP4Width')===1280&&n('CustomMP4Fps')===24&&n('Bitrate')===10");
        await Visual("video-options",920,734);
        await Act("standard","cfgPreset(2);$('[data-cfg-kind=gif]').click();cfgSet('gif.fps',15);cfgSet('gif.colors',256);cfgSet('gif.width',480)");
        await Check3("S23-05 isolated manual GIF","n('Bitrate')===0&&n('MP4Preset')===2&&n('GIFPreset')===3&&n('CustomMP4Fps')===24&&n('CustomGIFColors')===256&&n('CustomGIFWidth')===480");
        await Act("GIF standard","cfgPreset(0)");
        await Check3("ready GIF profile","n('GIFPreset')===0&&n('GIFFps')===8");
        await Go("record");
        await Act("rec manual", "recOpt('quality',3)");
        await Check3("S23-05 GIF manual restored","n('GIFPreset')===3&&n('GIFFps')===15&&n('GIFWidth')===480&&n('GIFColors')===256");
        await Act("MP4 manual","$('[data-rec-kind=mp4]').click();recOpt('quality',3)");
        await Check3("S23-05 MP4 manual restored","n('MP4Preset')===3&&n('MP4Fps')===24&&n('Bitrate')===10&&n('MP4Width')===1280");
        await Act("pointer and rings","if(!recModel.model.clicks)$('[data-rec-flag=clicks]').click();recOpt('quality',1)");
        await Go("video");
        await Act("S23-02 link","cfgSet('pointer',0);$('[data-cfg-id=pointer]').scrollIntoView({block:'center'})");
        await Check3("S23-02 linked","n('RecordPointer')===0&&$('[data-cfg-id=pointer]').closest('.config-row').textContent.includes('Зависит')");
        await Visual("video-cursor",909,699);
        await Go("regionSettings");
        await Act("toggle still cursor","window.oldCursor=includeCursor;$('[data-cfg-cursor]').click()");
        await Go("record");
        await Check3("S30-04 pointer follows and rings remain","n('RecordPointer')===0&&recModel.pointerOn()!==oldCursor&&n('ClickRings')===1&&!!$('.rec-cursor.has-click')");
        await Visual("video-wide",1138,769);
        await Visual("video-slim",660,623);
        await Act("S23-02 explicit records","$('[data-rec-flag=cursor]').click()");
        await Check3("S23-02 override","n('RecordPointer')===(oldCursor?1:2)&&recModel.pointerOn()===oldCursor");
        await Go("video");await Act("restore","cfgSet('pointer',0);$('[data-cfg-flag=clicks]').click();$('[data-cfg-kind=gif]').click();cfgPreset(1);$('[data-cfg-kind=mp4]').click()");
        await Go("regionSettings");await Act("restore cursor","$('[data-cfg-cursor]').click()");
        await Check3("separate settings","n('GIFPreset')===1&&n('MP4Preset')===1&&n('RecordPointer')===0&&n('ClickRings')===0&&includeCursor===oldCursor");
    }
 }
}
#endif
