#if PREVIEW_TEST
using System;
using System.IO;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task ScaleChecks(){
        await Go("gallery");
        var p=GalleryProfile.Load();
        var missing=Path.Combine(Program.Profile,"QA-offline-"+Guid.NewGuid().ToString("N").Substring(0,6));
        if(p.Sources.Count!=0)throw new InvalidOperationException("Check sources before stress fixture");
        try{
            p.Sources.Add(10,missing);p.Save();
            LoadOptions(true);
            await Check("S16-09 shows offline folder","libraryV3.offline().length===1&&$('.collection-status')?.textContent.includes('доступны')&&files.length>1200",7000);
            Directory.CreateDirectory(missing);
            await Act("retry after reconnect","$('.collection-status [data-lib=sources]').click();$('[data-lib=retry]').click()");
            await Check("S16-09 connected again","libraryV3.offline().length===0&&!$('.collection-status')",5300);
            catalog.TestLimit=1000;RefreshFiles(true);
            await Check("S16-10 native scan limit signal","libraryV3.limited()&&deskPages.total()===1000&&$('.collection-status')?.textContent.includes('50 000')",7000);
            await Act("large virtual stream",@"window.g3=deskPages.get('gallery');window.vt=performance.now();window.oldfiles=files;
               const count=50000-deskPages.get('record').clips.length;
               files=Array.from({length:count},(_,i)=>({...oldfiles[i%12],id:i+1,name:'QA '+i+'.png',day:Math.floor(i/21),created:Date.now()-i*4000}));
               g3.filter();");
            await Check3("S16-10 virtualized 50000","g3.timeline.status().count===50000&&g3.timeline.status().live<50&&all('.g-card').length<100");
            LogStep("50000 rows time incl. 120ms delay "+await JS("return [performance.now()-vt,g3.timeline.status()]"));
            await Act("end of stream","const el=$('.g-results');el.scrollTop=el.scrollHeight");
            await Check3("S16-10 last file","g3.timeline.status().active>2340&&all('.g-card').length<100");
            await Visual("grid-limit");
            await Act("search last","g3.searchText('QA 49991');$('.header-input').value='QA 49991'");
            await Check3("S16-10 targeted search limited","g3.timeline.status().count===1&&$('.collection-status').textContent.includes('50 000')");
            await Act("restore data","files=oldfiles;delete window.oldfiles;g3.filter()");
        }finally{
            catalog.TestLimit=Catalog.MaxFiles;
            p=GalleryProfile.Load();
            if(p.Sources.TryGetValue(10,out string path)&&path==missing){p.Sources.Remove(10);p.Save();}
            LoadOptions(true);RefreshFiles(true);
            await Check("S16-10 native list restored","!libraryV3.limited()&&deskPages.total()>=1250",7000);
        }
    }
 }
}
#endif
