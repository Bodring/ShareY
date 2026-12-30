#if PREVIEW_TEST
using System;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task GalleryChecks(){
        string root=catalog.Root,baseDir=Path.Combine(Program.Profile,"QA-files-"+Guid.NewGuid().ToString("N").Substring(0,6));
        string archive=Path.Combine(baseDir,"Архив"),dest=Path.Combine(baseDir,"Копии");
        Directory.CreateDirectory(archive);Directory.CreateDirectory(dest);
        string sample=MakeTestImage(archive);
        var sampleName=Path.GetFileName(sample);
        await Go("gallery");
        await Act("reference gallery",@"window.g3=deskPages.get('gallery');g3.filter();
            window.cardAt=n=>all('[data-g-pick]')[n];window.press3=(code,key,opts={})=>document.activeElement.dispatchEvent(new KeyboardEvent('keydown',{key,code,bubbles:true,cancelable:true,...opts}));
            window.pickId=id=>$('[data-g-pick=""'+id+'""]');window.ctrl3={ctrlKey:true};");
        await Check3("S16-10 virtual rows","g3.timeline.status().count>=1250&&g3.timeline.status().live<30&&all('.g-card').length<100");
        await Visual("grid-wide",1090,770);
        await Act("choose 2",@"cardAt(0).click();cardAt(1).dispatchEvent(new MouseEvent('click',{ctrlKey:true,bubbles:true}));");
        await Check3("S16-11 two selected","g3.selection.size===2");
        await Visual("grid-pair");await Visual("grid-pair-small",590,532);
        await Act("menu from pair","cardAt(0).dispatchEvent(new MouseEvent('contextmenu',{clientX:280,clientY:290,bubbles:true,cancelable:true}))");
        await Check3("S16-11 menu on set","g3.selection.size===2&&$('.file-menu .menuTitle').textContent.includes('2')&&$('[data-g-cmd=convert]')");
        await Visual("grid-pair-menu");
        await Act("menu outside pair","hide();cardAt(2).dispatchEvent(new MouseEvent('contextmenu',{clientX:360,clientY:310,bubbles:true,cancelable:true}))");
        await Check3("S16-11 explicit single target","g3.selection.size===1&&g3.selection.has(+cardAt(2).dataset.gPick)&&$('.menuTitle').textContent===cardAt(2).querySelector('.g-name').textContent");
        await Check3("compact menu fits","$('.file-menu').scrollHeight<=$('.file-menu').clientHeight+2");
        await Visual("grid-file-menu");
        await Act("more actions","$('.file-menu [data-g-more]').click()");
        await Check3("S18-07 open via more menu","$('[data-g-cmd=system]')&&$('[data-g-cmd=copyPaths]')");
        await Act("back to commands","$('.file-menu [data-g-more]').click()");
        await Act("move by page","hide();g3.showFile(+cardAt(0).dataset.gPick);window.keyFirst=+document.activeElement.dataset.gPick;press3('PageDown','PageDown',{shiftKey:true})");
        await Check3("S17-04 page range","g3.selection.size>1&&+document.activeElement.dataset.gPick!==keyFirst");
        await Act("page up","press3('PageUp','PageUp');g3.showFile(keyFirst);window.hadStar=stars.has(keyFirst);press3('KeyF','f')");
        await Check3("S17-05 F toggled","stars.has(keyFirst)!==hadStar");
        await Act("restore F","press3('KeyF','f')");
        await Check3("S17-05 F restored","stars.has(keyFirst)===hadStar");
        await Act("zoom in","window.origZoom=g3.state.zoom;press3(g3.state.zoom===4?'Minus':'Equal','+',ctrl3)");
        await Check3("S17-03 focus after zoom","g3.state.zoom!==origZoom&&+document.activeElement.dataset.gPick===keyFirst");
        await Act("ctrl wheel","pickId(keyFirst).dispatchEvent(new WheelEvent('wheel',{ctrlKey:true,deltaY:g3.state.zoom>origZoom?120:-120,bubbles:true,cancelable:true,clientY:270}))");
        await Check3("S17-03 wheel and size","g3.state.zoom===origZoom&&!!pickId(keyFirst)");
        await Act("refresh","window.prevRefresh=g3.timeline.status().active;press3('KeyR','r',ctrl3)");
        await Task.Delay(1000);
        await Check3("S17-06 selection and day","g3.selection.has(keyFirst)&&g3.timeline.status().active===prevRefresh");
        await Act("view","g3.showFile(keyFirst,true)");
        await Check3("S17-04 viewer","deskPages.viewer.active()");
        await Act("external command","press3('KeyO','o',ctrl3)");
        Verify("S18-07 Shell open target intercepted",testOpened!=null&&Path.GetDirectoryName(testOpened)==root);
        await Act("return from viewer","press3('Escape','Escape')");
        await Check3("S17-04 returns focus","+document.activeElement.dataset.gPick===keyFirst");
        await Act("calendar","$('[data-g=date]').click();$('[data-cal-year]').click()");
        await Check3("S17-02 month grid","all('.calendar-year-grid button').length===12&&$('.calendar-year-grid button:enabled small').textContent.includes('файл')");
        await Visual("grid-months");
        await Act("jump","$('.calendar-year-grid button:enabled').click();$('.calendar-body button').click();");
        await Check3("calendar closes","!layer.firstChild");
        await Act("sources","$('[data-g-menu=more]').click();$('[data-lib=sources]').click()");
        testDirectory=archive;await Act("attach","$('[data-lib=attach]').click()");
        await Check("S16-01 additional folder","libraryV3.sources().some(s=>s.path.endsWith('Архив'))&&files.some(f=>f.name==="+json.Serialize(sampleName)+")",8000);
        Verify("source never replaces capture directory",catalog.Root==root&&catalog.Archives.Contains(archive));
        await Visual("grid-sources",990,740);
        await Act("search text in small subset","hide(false);g3.filter();g3.showFile(files.find(f=>f.name==="+json.Serialize(sampleName)+").id);window.ocrId=[...g3.selection][0];window.starOcr=stars.has(ocrId);if(!starOcr)press3('KeyF','f');$('[data-g-tab=stars]').click();g3.searchText('DOCUMENT');$('.header-input').value='DOCUMENT';$('[data-lib=lookup]').click()");
        await Check("S16-02 real text search","galleryTools.lookupJob()?.done&&galleryTools.lookupJob().found.has(ocrId)&&!!pickId(ocrId)",9500);
        await Visual("grid-ocr");
        await Act("date context","pickId(ocrId).click();$('[data-g=actions]').click();$('[data-g-cmd=locate]').click()");
        await Check3("S16-08 chronologically located","g3.selection.has(ocrId)&&g3.state.tab==='all'&&!g3.state.query&&galleryTools.previous()");
        await Act("back","$('[data-lib=back]').click()");
        await Check3("S16-08 restores query and file","g3.state.tab==='stars'&&g3.state.query==='DOCUMENT'&&g3.selection.has(ocrId)&&!!pickId(ocrId)");
        await Act("end search","$('[data-lib=clear-ocr]').click();g3.filter();g3.showFile(ocrId);if(!starOcr)press3('KeyF','f');");
        File.WriteAllText(Path.Combine(dest,sampleName),"Do not replace");
        foreach(string kind in new[]{"to-folder","convert","convert"}){
            bool convert=kind=="convert";
            bool jpeg=convert&&Directory.GetFiles(dest,"*-720*.png").Length>0;
            testDirectory=dest;
            await Act("prepare "+kind,"$('[data-g=actions]').click();$('[data-g-cmd="+kind+"]').click();$('[data-lib=folder]').click()");
            await Check3("S18-03 chosen folder","$('#export-value').textContent.endsWith('Копии')&&!$('[data-lib=start]').disabled");
            if(convert)await Act("select format","$('[data-export=kind]').value='"+(jpeg?-1:1)+"';$('[data-export=limit]').value='720'");
            if(convert&&!jpeg)await Visual("grid-export");
            await Act("save copies","$('[data-lib=start]').click()");
            await Check("S18-03 / 04 job finished","$('[data-lib=end]')&&$('.export-running').textContent.includes('Сохранено · 1')",8000);
            await Act("dismiss job","$('[data-lib=end]').click()");
            if(convert){
                var output=Directory.GetFiles(dest,"*-720*."+(jpeg?"jpg":"png")).SingleOrDefault();
                Verify("S18-04 "+(jpeg?"JPEG":"PNG")+" copy",output!=null);
                if(output!=null)using(var img=Image.FromFile(output))Verify("aspect ratio preserved",img.Width==720&&Math.Abs(img.Height-162)<2);
            }else Verify("S18-03 name conflict",File.ReadAllText(Path.Combine(dest,sampleName))=="Do not replace"&&File.Exists(Path.Combine(dest,Path.GetFileNameWithoutExtension(sampleName)+" (2).png")));
        }
        await Act("start large OCR","g3.filter();g3.searchText('DOCUMENT');$('[data-lib=lookup]').click();$('[data-lib=stop-ocr]').click()");
        await Check("S16-02 cancel","galleryTools.lookupJob()?.done&&galleryTools.lookupJob()?.canceled",8500);
        await Act("remove extra folder","g3.filter();galleryTools.click('sources');$('[data-lib^=disconnect-]').click()");
        await Check("S16-01 detach","libraryV3.sources().length===0&&!files.some(f=>f.id===ocrId)",5500);
        Verify("source is intact after detach",File.Exists(sample)&&catalog.Root==root);
        await Act("close sources","hide(false);g3.filter()");
        await Go("label");
    }
 }
}
#endif
