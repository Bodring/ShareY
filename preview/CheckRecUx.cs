#if PREVIEW_TEST
using System;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task RecUxChecks(){
        await KeyHelpers();await Go("video");
        await Act("initial recording settings","nativeApp.send('apply',{seq:0,values:{MP4Preset:1,UseHEVC:0,RecordDelay:0,RecordDim:1,RecordBorder:1}})");
        await Check3("balanced profile ready","nativeApp.number('MP4Preset')===1&&nativeApp.number('UseHEVC')===0");
        await Act("defaults",@"window.rc=deskPages.get('record');window.rn=k=>nativeApp.number(k);
         window.rv=(k,v)=>choose('[data-cfg-id=""'+k+'""]',v);
         window.rf=k=>$('[data-cfg-flag='+k+']').click();
         window.was=Object.fromEntries(['MP4Preset','MP4Crf','Bitrate','UseHEVC','MP4Width','MP4Fps','RecordDelay','CaptureDelay','RecordBorder','RecordDim','RecordMicrophone','RecordSound'].filter(k=>nativeApp.config()[k]!=null).map(k=>[k,rn(k)]));
         $('[data-cfg-kind=mp4]').click();rv('delay',3);rf('shade');rf('outline');nativeApp.persist()");
        await Check3("S23-01 delay independent","rn('RecordDelay')===3&&rn('CaptureDelay')===was.CaptureDelay");
        await Check3("S23-03 shade and frame","rn('RecordDim')!==was.RecordDim&&rn('RecordBorder')!==was.RecordBorder");
        foreach(int n in new[]{0,1,2}){
            await Act("profile","all('[data-cfg-quality]')["+n+"].click();nativeApp.persist()");
            await Check3("S23-04 summary "+n,"rn('MP4Preset')==="+n+"&&$('.video-sample .intro-text p').innerText.includes('кадров/с')&&$('.video-sample .intro-text p').innerText.includes('H.26')&&rn('RecordMicrophone')===was.RecordMicrophone");
        }
        await Act("CRF",@"rv('mp4.rate',0);rv('mp4.codec','H.265');rv('mp4.quality',27);nativeApp.persist()");
        await Check3("S23-08 custom compression","rn('UseHEVC')===1&&rn('MP4Crf')===27&&rn('Bitrate')===0");
        await Act("rate","rv('mp4.rate',5);nativeApp.persist()");
        await Check3("S23-08 CRF hidden",@"rn('Bitrate')===5&&!$('[data-cfg-id=""mp4.quality""]')");
        await Go("record");
        await Check3("S23-11 mic and desktop toggles","!!$('[data-rec-flag=mic]')&&!!$('[data-rec-flag=audio]')&&$('.rec-monitor img').getAttribute('src')===photos.fjord");
        await Act("monitor","$('[data-rec-source=monitor]').click()");
        await Routed("S22-01 monitor MP4","$('[data-rec=run]').click()",112);
        Verify("full recording target",testMonitor!=IntPtr.Zero&&monitors.ContainsKey(testTarget));
        await Act("gif","$('[data-rec-kind=gif]').click();$('[data-rec-source=region]').click()");
        await Check3("S23-11 no GIF mic","!$('[data-rec-flag=mic]')&&!$('[data-rec-flag=audio]')&&!!$('.rec-silent-note')");
        await Routed("S22-01 GIF","$('[data-rec=run]').click()",113);
        await Act("states",@"$('[data-rec-kind=mp4]').click();
         window.playState=(state,paused=false,gif=false)=>rc.nativeState({state,paused,gif,seconds:9,delay:3,busy:false,width:1280,height:720});
         playState(1)");
        await Check3("S23-01 countdown","$('.rec-page').dataset.status==='waiting'&&$('[data-rec=run]').innerText.includes('Отменить')&&!$('[data-rec=pause]')");
        await Act("recording","playState(2)");
        await Check3("S22-03 live","$('[data-rec=pause]').innerText.includes('Пауза')&&$('[data-rec=run]').innerText.includes('Завершить')&&$('[data-rec=discard]')");
        await Act("paused","playState(2,true)");
        await Check3("S22-03 paused","$('.rec-page').dataset.status==='paused'&&$('[data-rec=pause]').innerText.includes('Продолжить')");
        await Act("gif running","playState(2,false,true)");
        await Check3("S22-03 GIF running","!$('[data-rec=pause]')&&$('[data-rec=run]')");
        await Act("save lock","playState(3)");
        await Check3("S22-03 saving","!$('[data-rec=pause]')&&!$('[data-rec=discard]')&&!$('[data-rec=run]')");
        await Act("restore","playState(-1);const {MP4Preset,Bitrate,...base}=was;nativeApp.send('apply',{seq:0,values:{...base,MP4Preset,Bitrate}})");
        await Check3("old video values","Object.keys(was).every(k=>rn(k)===was[k])");
        await Go("label");
    }
 }
}
#endif
