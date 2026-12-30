#if PREVIEW_TEST
using System;
using System.Drawing;
using System.IO;
using System.Threading.Tasks;
using System.Linq;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task MemoryChecks(){
        await Go("label");await KeyHelpers();
        string dir=Path.Combine(Program.Profile,"QA-Memory-"+Guid.NewGuid().ToString("N").Substring(0,6));
        Directory.CreateDirectory(dir);
        string previous=catalog.Root;
        var image=MakeTestImage(dir);var png=File.ReadAllBytes(image);File.Delete(image);
        try{
            Program.Send(Op.Folder,text:dir);
            await Check3("isolated","!files.length&&!last");
            Program.Send(Op.Apply,text:"Save=0\nCopy=1\n");
            await Check3("clip settings","opts.dest==='Только буфер'");
            FromMemory(png,++fakeSequence);
            await Check3("owned clip","last?.clipOnly&&qbtn('saveAs')&&qbtn('edit')");
            await Act("open clipboard","qbtn('view').click()");
            await Check3("no favorite until save","$('[data-vx=text]')&&$('[data-vx=edit]')&&!$('[data-vx=star]')");
            await Visual("memory-view",912,660);
            await Act("recognize pixels","$('[data-vx=text]').click()");
            for(int i=0;i<160&&textSignals==0;i++)await Task.Delay(80);
            Verify("S11-13 real memory-only recognition",fakeText!=null&&fakeText.Contains("DOCUMENT")&&!Directory.EnumerateFiles(dir).Any());
            var old=ClipId;
            await Act("edit from clip","$('[data-vx=edit]').click()");
            await Check3("memory canvas","$('.va-canvas')&&$('.vx-asset img').naturalWidth===924");
            await Act("markup",@"$('[data-tool=step]').click();const c=$('.va-canvas'),r=c.getBoundingClientRect();c.dispatchEvent(new PointerEvent('pointerdown',{button:0,isPrimary:true,bubbles:true,clientX:r.x+r.width*.85,clientY:r.y+r.height*.32}))");
            await Check3("dirty","!$('[data-vx=save]').disabled");
            fakeSequence++;CheckClipboard();
            await Check3("S11-13 keep unsaved annotations","!clip&&deskPages.viewer.active()&&$('.va-canvas')&&!$('[data-vx=save]').disabled");
            Verify("OCR rejected after clipboard change",!await CopyReadText(old,new byte[]{65,0}));
            await Act("cancel save","$('[data-vx=save]').click()");
            await Check3("cancel still editing","$('.vx-note').textContent.includes('отменено')&&deskPages.viewer.active()");
            Verify("no temporary screenshot",!Directory.EnumerateFiles(dir).Any());
            string target=Path.Combine(dir,"Первая копия.png");testSaveAs=target;
            await Act("save PNG","$('[data-vx=save]').click()");
            await Check3("after save","!deskPages.viewer.active()");
            using(var bmp=new Bitmap(target))Verify("edited saved",bmp.Width==924&&bmp.Height==208&&!png.SequenceEqual(File.ReadAllBytes(target)));
            FromMemory(png,++fakeSequence);
            string original=Path.Combine(dir,"Оригинал.png");testSaveAs=original;
            await Check3("original export","!!qbtn('saveAs')");
            await Act("save original","qbtn('saveAs').click()");
            for(int i=0;i<40&&!File.Exists(original);i++)await Task.Delay(50);
            Verify("Save as byte-identical",File.Exists(original)&&png.SequenceEqual(File.ReadAllBytes(original)));
        }finally{
            testSaveAs=null;fakeSequence++;CheckClipboard();
            Program.Send(Op.Apply,text:"Save=1\nCopy=1\n");
            Program.Send(Op.Folder,text:previous);
        }
    }
 }
}
#endif
