#if PREVIEW_TEST
using System;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task AlbumChecks(){
        await KeyHelpers();await Go("gallery");
        await Act("prepare gallery",@"window.gA=deskPages.get('gallery');gA.filter();
           window.cardAt=i=>all('[data-g-pick]')[i];
           window.cardClick=(i,opt={})=>cardAt(i).dispatchEvent(new MouseEvent('click',{bubbles:true,detail:1,...opt}));
           gA.showFile(gA.candidates()[510].id)");
        await Act("remember scroll",@"window.oldY=$('.g-results').scrollTop;
          window.menuG=id=>$('[data-g-menu='+id+']').click();
          menuG('type');$('[data-g-option=type][data-value=image]').click();
          menuG('sort');$('[data-g-option=days][data-value=week]').click()");
        await Check3("S16-07 filtered by date and type","oldY>500&&gA.state.days==='week'&&gA.state.type==='image'&&gA.candidates().every(f=>!f.type&&f.day<=6)");
        await Act("clear filters","menuG('sort');$('.pop [data-g=clear]').click()");
        LogStep("filter location "+await JS("return [oldY,$('.g-results').scrollTop]"));
        await Check3("S16-07 restore place","gA.state.days==='all'&&gA.state.type==='all'&&Math.abs(oldY-$('.g-results').scrollTop)<4");
        await Act("search and clear","gA.searchText('несуществующий запрос 2026');gA.searchText('')");
        await Check3("S16-07 search restore","Math.abs(oldY-$('.g-results').scrollTop)<4");
        string root=catalog.Root;
        string folder=Path.Combine(Program.Profile,"QA-album-"+Guid.NewGuid().ToString("N").Substring(0,6));
        Directory.CreateDirectory(folder);
        string source=Path.Combine(root,"Рассвет.jpg");
        string first=Path.Combine(folder,"Аврора.jpg");
        string second=Path.Combine(folder,"Город.jpg");
        File.Copy(source,first);File.Copy(source,second);
        var bytes=File.ReadAllBytes(first);
        string name="Обзор "+Guid.NewGuid().ToString("N").Substring(0,6);
        try{
            Program.Send(Op.Folder,text:folder);
            await Check("album catalog","files.length===2&&files.some(f=>f.name==='Аврора.jpg')&&all('[data-g-pick]').length===2",6200);
            await Act("single","cardClick(0);window.testId=+cardAt(0).dataset.gPick");
            await Check3("S16-12 selected","gA.selection.has(testId)&&!deskPages.viewer.active()");
            await Act("S18-08 reveal","navPress('Enter','Enter',ctrl,cardAt(0))");
            Verify("S18-08 selected target",testRevealed==catalog.Find(json.Deserialize<long>(await JS("return testId"))).Path);
            await Act("double","cardClick(0,{detail:2})");
            await Check3("S16-12 double","deskPages.viewer.active()&&!!$('.vx-asset img')");
            await Act("new album",@"deskPages.viewer.close();gA.showFile(testId);$('[data-g=file]').click();$('.pop [data-g=create]').click();
                window.albumName=v=>{const i=$('#new-album');i.value=v;i.dispatchEvent(new Event('input'));$('.album-dialog .primary').click()};
                window.collectionName='"+name+"';albumName(collectionName);nativeApp.persist()");
            await Check3("S16-06 create","gA.folders.some(a=>a.name===collectionName&&a.items.has(testId))");
            await Act("open album",@"$('[data-g-tab=folders]').click();all('[data-album]').find(b=>b.innerText.includes(collectionName)).click();
               window.setId=gA.state.folder;$('[data-g=rename]').click();albumName(collectionName+' (2)');nativeApp.persist()");
            await Check3("S16-06 renamed","$('.g-path').innerText.includes(collectionName+' (2)')&&gA.candidates().length===1");
            var p=GalleryProfile.Load();Verify("S16-06 persisted",p.Albums.Values.Contains(name+" (2)"));
            await Visual("gallery-album",664,574);
            await Act("remove from album","cardClick(0);$('[data-g=unfile]').click();nativeApp.persist()");
            await Check3("S18-10 remove member","gA.candidates().length===0&&files.length===2");
            Verify("S18-10 files retained",File.Exists(first)&&File.Exists(second));
            await Act("delete collection prompt","window.removeSet=()=>{$('[data-g=album-menu]').click();$('[data-g=remove-set]').click()};removeSet()");
            await Check3("S18-10 collection confirmation","$('#remove-album')&&!$('#send-to-bin')&&document.activeElement.dataset.act==='exit'");
            await Visual("album-remove");
            await Act("dismiss","navPress('Escape')");
            await Check3("collection stays","!!$('.g-path')&&!layer.firstChild&&gA.folders.some(a=>a.id===setId)");
            await Act("delete album only","removeSet();$('#remove-album').click()");
            await Check3("collection gone","!gA.folders.some(a=>a.id===setId)&&files.length===2");
            Verify("no album on disk",!GalleryProfile.Load().Albums.Values.Any(n=>n.StartsWith(name)));
            await Act("file menu",@"$('[data-g-tab=all]').click();cardClick(0);cardClick(1,ctrl);
                cardAt(0).dispatchEvent(new MouseEvent('contextmenu',{clientX:240,clientY:275,bubbles:true,cancelable:true}));
                $('.file-menu [data-g-more]').click();$('[data-g-cmd=recycle]').click()");
            await Check3("S18-10 distinct file confirmation","$('#send-to-bin')&&all('.remove-preview strong').length===2&&all('.remove-preview small').length===1&&$('.remove-preview header small').innerText.includes('QA-album')&&document.activeElement.dataset.act==='exit'");
            await Visual("recycle-two");
            await Act("cancel recycle","document.activeElement.click()");
            Verify("S18-10 cancel did nothing",qaRecycled==null&&File.Exists(first)&&File.Exists(second));
            await Act("press Del","navPress('Delete','Delete',{},cardAt(0))");
            await Check3("del confirms","!!$('#send-to-bin')");
            File.SetLastWriteTimeUtc(first,DateTime.UtcNow.AddMinutes(-8));
            await Act("simulate confirm","$('#send-to-bin').click()");
            for(int i=0;i<30&&qaRecycled==null;i++)await Task.Delay(70);
            Verify("S18-10 stale file rejected and valid file recognized",qaRecycled?.Length==1&&qaRecycled[0]==catalog.Find(second)?.Id);
            Verify("S18-10 dry run is non-destructive",File.ReadAllBytes(first).SequenceEqual(bytes)&&File.ReadAllBytes(second).SequenceEqual(bytes));
        }finally{
            var p=GalleryProfile.Load();
            foreach(int key in p.Albums.Where(a=>a.Value.StartsWith(name)).Select(a=>a.Key).ToList())p.Albums.Remove(key);
            p.Tags.Remove(first);p.Tags.Remove(second);p.Save();
            Program.Send(Op.Folder,text:root);
            await Act("back","hide(false);gA.filter()");
            await Check("restored QA root","files.length>1100",7000);
        }
    }
 }
}
#endif
