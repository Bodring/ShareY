#if PREVIEW_TEST
using System;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task MoveChecks(){
        await Go("gallery");await KeyHelpers();
        var old=catalog.Root;
        var home=Path.Combine(Program.Profile,"QA-move-"+Guid.NewGuid().ToString("N").Substring(0,6));
        string source=Path.Combine(home,"Мои снимки"),dest=Path.Combine(home,"Архив"),local=Path.Combine(source,"Подпапка");
        Directory.CreateDirectory(source);Directory.CreateDirectory(dest);Directory.CreateDirectory(local);
        var samples=Directory.EnumerateFiles(old,"*.jpg",SearchOption.AllDirectories).Take(4).ToArray();
        var names=new[]{"Code_7mD1l2aA5m.jpg","Code_0U6pl2aA5m.jpg","Code_2026-12-09_10-02-15_l8Bw.jpg",
           "firefox_2026-12-22_11-13-00.jpg","firefox.nr096Gh2Af.jpg","ShareY 2026-12-02.jpg","Без метаданных.jpg",
           "Фото.t7dyjA7Qkz.jpg","Фото.20122026.114315.jpg","mspaint-f8HN34h1GM.jpg"};
        for(int i=0;i<names.Length;i++)File.Copy(samples[i%samples.Length],Path.Combine(source,names[i]));
        string first=Path.Combine(source,names[0]),target=Path.Combine(dest,names[0]),conflict=Path.Combine(dest,names[1]),third=Path.Combine(source,names[2]);
        var original=File.ReadAllBytes(first);
        File.WriteAllText(conflict,"keep both");
        var oldProfile=GalleryProfile.Load();var p=GalleryProfile.Load();
        int slot=Enumerable.Range(1,30).First(i=>!p.Albums.ContainsKey(i));p.Albums[slot]="Сравнение QA";p.Tags[first]=1|(1<<slot);p.Save();
        try{
            Program.Send(Op.Folder,text:source);
            await Check("move catalog","files.length===10&&files.some(f=>f.name.startsWith('Code_'))",7500);
            await Act("by app",@"window.g3=deskPages.get('gallery');g3.filter();$('[data-g-menu=sort]').click();$('[data-g-option=group][data-value=app]').click();
             window.codeFile=files.find(f=>f.name.startsWith('Code_7')).id;window.byApp=t=>all('.g-subheading h2').find(el=>el.textContent===t);
             window.selectedApp=()=>byApp('Code')?.closest('.g-subheading').querySelector('button')");
            await Check3("S31-02 app grouping","g3.state.group==='app'&&byApp('Code')&&!!selectedApp()&&g3.timeline.status().days===5");
            await Visual("groups",1075,751);
            await Act("app selection","selectedApp().click();$('[data-g=date]').click()");
            await Check3("S31-02 three files in group","g3.selection.size===3&&all('[data-app-jump]').length===5");
            await Act("select via app list","all('[data-app-jump]').at(-1).click();navPress('PageDown','PageDown',{},$('.g-timeline'));");
            await Check3("unknown bucket","!!byApp('Без приложения')");
            await Act("choose app and move",@"$('[data-g=date]').click();$('[data-app-jump=""0""]').click();$('[data-g=actions]').click();$('[data-g-more]').click();$('[data-g-cmd=move]').click()");
            await Check3("S31-01 awaiting folder","$('[data-lib=start]')?.disabled&&$('.export-dialog').textContent.includes('Переместить')");
            testDirectory=dest;await Act("choose destination","$('[data-lib=folder]').click()");
            await Check3("S31-01 attach explained","!$('[data-lib=start]').disabled&&$('#export-extra').textContent.includes('подключена')");
            await Visual("move",896,681);
            File.SetLastWriteTimeUtc(third,DateTime.UtcNow.AddHours(-5));
            await Act("move confirmed","$('[data-lib=start]').click()");
            await Check("S31-01 retained collisions","$('[data-lib=end]')&&$('.export-running').textContent.includes('Перемещено 1 из 3')&&$('.export-running').textContent.includes('Пропущено 2')&&$('.pv-warn').textContent.includes('Имя уже занято')&&$('.pv-warn').textContent.includes('изменён')",9000);
            await Act("list errors","$('.export-running details').open=true");
            await Visual("move-skipped",906,682);
            await Act("done","$('[data-lib=end]').click()");
            await Check("S31-01 membership after move","files.length===10&&stars.has(codeFile)&&g3.folders.some(x=>x.name==='Сравнение QA'&&x.items.has(codeFile))",8000);
            Verify("S31-01 intact data + conflict",File.Exists(target)&&!File.Exists(first)&&File.ReadAllBytes(target).SequenceEqual(original)&&File.ReadAllText(conflict)=="keep both"&&File.Exists(Path.Combine(source,names[1]))&&File.Exists(third));
            Verify("S31-01 real album moved",GalleryProfile.Load().Mask(target)==(1|(1<<slot))&&GalleryProfile.Load().Mask(first)==0);
            testDirectory=local;
            await Act("back to dates and return via local path","$('[data-g=date]').click();$('[data-g-option=group][data-value=day]').click();g3.showFile(codeFile);$('[data-g=actions]').click();$('[data-g-more]').click();$('[data-g-cmd=move]').click();$('[data-lib=folder]').click()");
            await Check3("S31-02 dates restored","g3.state.group==='day'&&g3.timeline.status().months>0&&!$('[data-lib=start]').disabled&&$('#export-extra').hidden");
            await Act("submit","$('[data-lib=start]').click()");
            await Check("S31-01 in library","!!$('[data-lib=end]')&&files.find(f=>f.id===codeFile)?.album==='Подпапка'",6000);
            await Act("return","$('[data-lib=end]').click();g3.clear();g3.filter()");
        }finally{
            var restore=GalleryProfile.Load();
            restore.Albums.Remove(slot);restore.Sources.Clear();foreach(var s in oldProfile.Sources)restore.Sources.Add(s.Key,s.Value);
            foreach(var k in restore.Tags.Keys.Where(k=>k.StartsWith(home+"\\",StringComparison.OrdinalIgnoreCase)).ToArray())restore.Tags.Remove(k);
            restore.Save();
            Program.Send(Op.Folder,text:old);LoadOptions(true);
            await Check("restore catalog","files.length>1100",7500);
        }
    }
 }
}
#endif
