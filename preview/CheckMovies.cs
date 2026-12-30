#if PREVIEW_TEST
using System;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task MovieChecks(){
        await KeyHelpers();await Go("record");
        string old=catalog.Root,folder=Path.Combine(Program.Profile,"QA-record-"+Guid.NewGuid().ToString("N").Substring(0,6));
        string source=Path.Combine(folder,"Рабочая запись.mp4");
        string stage=Path.Combine(folder,"2026-10",".ShareY-F74499106D3122EA");
        string active=Path.Combine(folder,"2026-10",".ShareY-F74499106D3122EB");
        var data=File.ReadAllBytes(Path.Combine(old,"Проверка.mp4"));
        Directory.CreateDirectory(stage);Directory.CreateDirectory(active);
        File.WriteAllBytes(source,data);
        foreach(string dir in new[]{stage,active}){
            File.WriteAllBytes(Path.Combine(dir,"take0000.mp4"),data);
            File.WriteAllBytes(Path.Combine(dir,"take0001.mp4"),data);
        }
        File.WriteAllText(Path.Combine(active,"active.lock"),"");
        try{
            Program.Send(Op.Folder,text:folder);
            await Act("movie fixture","window.rec3=deskPages.get('record');window.vx=k=>$('[data-vx='+k+']');window.video3=()=>$('.vx-asset video');");
            await Check("S22-06 one recovery","rec3.clips.length===1&&rec3.clips[0].name==='Рабочая запись.mp4'&&!!$('[data-movie=recover]')",7000);
            await Act("recovery","$('[data-movie=recover]').click()");
            await Check3("S22-06 only inactive","all('.movie-list input').length===1&&$('.movie-list').textContent.includes('частей 2')");
            await Visual("recover",1002,714);
            await Act("rebuild","$('[data-movie=rebuild]').click()");
            await Check("S22-06 saved","$('.movie-finished')?.textContent.includes('Копия сохранена')&&rec3.clips.length===2",14000);
            Verify("S22-06 original parts preserved",File.ReadAllBytes(Path.Combine(stage,"take0000.mp4")).SequenceEqual(data)&&File.ReadAllBytes(Path.Combine(stage,"take0001.mp4")).SequenceEqual(data)&&!Directory.EnumerateFiles(Path.GetDirectoryName(stage),"*22EB*.mp4").Any());
            await Act("dismiss and play","hide(false);deskPages.viewer.open(rec3.clips.find(f=>f.name.startsWith('Рабочая')),rec3.clips)");
            await Check("video loads","video3()?.duration>1.2&&!!vx('trim')",6500);
            await Act("cut boundaries",@"vx('trim').click();
              window.editTime=(edge,t)=>{const field=$('#time-'+edge);field.value=t;field.dispatchEvent(new Event('change'))};
              editTime('start','0,2');editTime('end','0,10')");
            await Check3("S18-06 invalid end","vx('save-cut').disabled&&$('#time-end').getAttribute('aria-invalid')==='true'");
            await Act("sample","editTime('end','00:01,150');vx('sample-cut').click()");
            await Check3("preview in range","!video3().paused&&video3().currentTime>=.19&&video3().currentTime<1.15");
            await Check3("stopped at end","video3().paused&&Math.abs(video3().currentTime-1.15)<.12");
            await Visual("trim",1098,751);
            await Visual("trim-small",581,566);
            await Act("save trimmed","vx('save-cut').click()");
            await Check("S18-06 saved copy","!$('.vx-trim')&&rec3.clips.some(f=>f.name.includes('-clip'))",15000);
            Verify("S18-06 original unchanged",File.ReadAllBytes(source).SequenceEqual(data));
            await Act("load copy","vx('close').click();deskPages.viewer.open(rec3.clips.find(f=>f.name.includes('-clip')),rec3.clips)");
            await Check("S18-06 trimmed duration","Math.abs(video3()?.duration-.95)<.14&&video3().videoWidth===640",5300);
            await Act("verify recovery", "vx('close').click();deskPages.viewer.open(rec3.clips.find(f=>f.name.startsWith('Recovered-')),rec3.clips)");
            await Check("S22-06 playable recovered parts","video3()?.duration>2.3&&video3().videoWidth===640",5300);
            await Act("manual command","vx('close').click();runFind('восстановить запись');$('.results [data-lookup]').click()");
            await Check3("manual recovery","!!$('.config-page [data-movie=recover]')");
            await Act("manual","$('[data-movie=recover]').click()");
            await Check3("recovery state","$('.movie-list')?.textContent.includes('копия уже есть')");
            await Act("finish","hide(false)");
        }finally{
            Program.Send(Op.Folder,text:old);
            await Check("restore files","files.length>=1200",6400);
        }
    }
 }
}
#endif
