#if PREVIEW_TEST
using System.IO;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task BoardChecks(){
        await Go("settings");await KeyHelpers();
        await Act("open board",@"window.toolsBefore=markBar.list();window.guidesBefore=markBar.guides();window.inkBefore=markBar.contrast();$('[data-board=open]').click();window.board=k=>$('[data-board='+k+']');window.boardSlot=(k,id)=>$('[data-board='+k+'][data-slot=""'+id+'""]');board('basic').click()");
        await Check3("S19-01/03 basic","markBar.ready()&&markBar.active().length===10&&boardSlot('show',1).disabled&&markBar.active().includes('arrow')&&$('[data-group=markbar]').open");
        await Act("select image","boardSlot('show',13).click();boardSlot('order',13).focus();navPress('ArrowUp','ArrowUp',ctrl);");
        await Check3("S19-04 reorder native","markBar.ready()&&markBar.list()[11]===13&&markBar.active().includes('image')&&$('[data-group=markbar] summary').innerText.includes('Своя')");
        await Act("show all","board('all').click()");
        await Check3("all","markBar.ready()&&markBar.active().length===22");
        await Act("undo","board('undo').click()");
        await Check3("S19-03 undo","markBar.ready()&&markBar.list()[11]===13&&markBar.active().length===11");
        await Act("toggle features","board('guides').click();board('strong').click();choose('[data-board-filter]','4');$('[data-group=markbar]').scrollIntoView({block:'start'})");
        await Check3("S19-02/05 & S30-04 native settings","markBar.ready()&&all('.bar-item').length===4&&markBar.guides()!==guidesBefore&&markBar.contrast()!==inkBefore");
        string path=Path.Combine(Program.Profile,"tools.ini");
        Verify("S19-07 shared capture toolbar",File.ReadAllText(path).Contains("Image,-Step")||File.ReadAllText(path).Contains("Image,Step"));
        await Visual("tools",1100,832);
        await Act("long scroll","choose('[data-board-filter]','0');$('.board-list').scrollTop=90");
        await Act("restore contrast","if(!markBar.contrast())board('strong').click()");
        await Check3("S19-05 dark ink","all('.board-list img.sy-tint').length>=6&&all('.board-list img.sy-tint').every(el=>getComputedStyle(el).filter.includes('invert'))");
        await Visual("tools-wide",1090,804);
        await Visual("tools-narrow",664,640);
        await Act("switch to light","runFind('светлая тема');$('[data-quick-scheme=light]').click();$('[data-group=markbar]').open=true;$('[data-group=markbar]').scrollIntoView({block:'start'})");
        await Visual("tools-light",960,740);
        await Check3("S19-05 light ink","desk.classList.contains('light')&&all('.board-list img.sy-tint').every(el=>!getComputedStyle(el).filter.includes('invert'))");
        await Act("dark again","runFind('темная тема');$('[data-quick-scheme=dark]').click()");
        await Act("restore","if(markBar.guides()!==guidesBefore)markBar.setGuides();markBar.post(toolsBefore,inkBefore);nativeApp.send('toolbar')");
        await Check3("restored board","markBar.ready()&&String(markBar.list())===String(toolsBefore)&&markBar.guides()===guidesBefore");
        await Act("find guides","runFind('умные направляющие');$('.results [data-lookup]').click()");
        await Check3("S30-04 find guides","document.activeElement.dataset.board==='guides'&&$('[data-group=markbar]').open");
    }
 }
}
#endif
