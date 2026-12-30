#if PREVIEW_TEST
using System;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task PathChecks(){
        string before=catalog.Root,trial=Path.Combine(before,"Снимки (QA) #1");
        Directory.CreateDirectory(trial);
        await Go("storage");await KeyHelpers();
        try{
            await Act("retain settings",@"
             window.namesOld=Object.fromEntries(['FileDir','FileNoApp','FileDate','FileTime','FileRandom','FileJoin'].map(k=>[k,nativeApp.number(k)]));
             window.folderOld=deskPages.prefs.storage.folder;
             window.tryDir=v=>{if($('#path-row').hidden)$('[data-path=edit]').click();const t=$('#destination');t.value=v;t.dispatchEvent(new Event('input'));$('[data-path=save]').click()};
             tryDir('..\\Photos')");
            await Check3("S14-01 invalid relative","$('#destination').getAttribute('aria-invalid')==='true'&&nativeApp.config().Folder===folderOld");
            await Act("missing","tryDir(folderOld+'\\\\Missing-IA-99')");
            await Check3("path not found","$('#path-note').innerText.includes('не найдена')&&nativeApp.config().Folder===folderOld");
            await Act("network syntax only",@"tryDir('\\\\'+'example.invalid\\test\\shots')");
            await Check3("S14-02 explicit network consent","$('#path-note').innerText.includes('сетевая')&&$('[data-path=save]').innerText.includes('Подключиться')&&nativeApp.config().Folder===folderOld");
            Verify("S14-02 reading network disallowed",!GalleryProfile.LocalDirectory(@"\\example.invalid\test\shots"));
            await Act("change in QA only","tryDir("+json.Serialize("\""+trial+"\"")+")");
            await Check3("S14-01 confirmed","$('#path-row').hidden&&nativeApp.config().Folder==="+json.Serialize(trial));
            Verify("no probe files",!Directory.EnumerateFiles(trial).Any()&&catalog.Root==trial);
            await Act("date and random",@"window.nameOption=(k,v)=>choose('[data-cfg-id='+k+']',v);
             for(const [key,val] of Object.entries({dir:5,time:1,date:2,random:4,join:1}))nameOption(key,val);nativeApp.persist()");
            await Check3("S14-05/06 formatted name",@"/\d\d\.\d\d\.\d{4}-\d\d-\d\d-\d\d-8C4D90FA\./.test($('.file-path h2 b').innerText)&&nativeApp.number('FileJoin')===1&&nativeApp.number('FileDate')===2&&nativeApp.number('FileRandom')===4");
            await Act("filename examples",@"choose('[data-cfg-id=dir]','3');choose('[data-cfg-id=time]','0');choose('[data-cfg-id=date]','0');choose('[data-cfg-id=random]','1');
             if(deskPages.prefs.storage.noApp)$('[data-cfg-flag=noApp]').click();
             $('[data-group=examples]').open=true;$('[data-group=examples]').scrollIntoView({block:'center'})");
            await Check3("S14-04/08 fallback and disambiguation","$('.naming-examples').innerText.includes('ShareY.')&&$('.naming-examples').innerText.includes('Блокнот (2).')");
            await Visual("names",1090,770);
            await Act("reset name","$('[data-restore-name]').click()");
            await Check3("S14-07 preserve folder","nativeApp.number('FileRandom')===0&&nativeApp.number('FileDir')===3&&nativeApp.config().Folder==="+json.Serialize(trial));
            await Act("undo reset","navPress('z','KeyZ',ctrl,document.body)");
            await Check3("name restored","nativeApp.number('FileRandom')===1&&nativeApp.number('FileDir')===3");
            await Act("narrow input","$('.page-scroll').scrollTop=0;$('[data-path=edit]').click()");
            await Visual("folder",778,626);
            await Visual("folder-narrow",590,558);
            await Act("cancel","navPress('Escape','Escape',{},$('#destination'))");
            await Check3("cancel path stays","$('#path-row')?.hidden&&deskPages.current()==='storage'");
        }finally{
            Program.Send(Op.Folder,text:before);
            await Act("restore scheme","nativeApp.send('apply',{seq:0,values:namesOld})");
            await Check("previous path restored","nativeApp.config().Folder===folderOld&&Object.keys(namesOld).every(k=>namesOld[k]===nativeApp.number(k))",6000);
        }
    }
 }
}
#endif
