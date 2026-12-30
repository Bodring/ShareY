#if PREVIEW_TEST
using System;
using System.Collections.Generic;
using System.Threading.Tasks;
using System.IO;
using System.Linq;
using System.Threading;
using System.Drawing;
using System.Diagnostics;

namespace ShareYPreview {
 internal sealed partial class Shell {
    private void Verify(string name,bool value)=>LogStep((value?"ok ":"FAIL ")+name);
    private async Task Check3(string label,string js)=>await Check(label,js,3400);
    private bool ocrTest;
    private static async Task<int> TestEngine(string exe,string args){
        var info=new ProcessStartInfo(Path.Combine(Program.Home,"engine",exe),args){UseShellExecute=false,CreateNoWindow=true};
        return await Task.Run(()=>{using(var proc=Process.Start(info)){
            if(!proc.WaitForExit(17000)) {proc.Kill();return -1;}
            return proc.ExitCode;
        }});
    }
    private async Task CheckReadText(string source){
        if(!Program.Quiet||Path.GetDirectoryName(source)!=catalog.Root||!Path.GetFileName(source).StartsWith("QA-OCR-"))return;
        int result=await TestEngine("GalleryWorker.exe","--ocr-test \""+source+"\" en-US DOCUMENT");
        Verify("S18-05 OCR reader code "+result,result==0);
        ocrTest=true;
    }
    private static string MakeTestImage(string dir){
        string ocr=Path.Combine(dir,"QA-OCR-"+Guid.NewGuid().ToString("N")+".png");
        using(var bmp=new Bitmap(924,208))
        using(var canvas=Graphics.FromImage(bmp))
        using(var font=new Font("Segoe UI",75,GraphicsUnit.Pixel)){
            canvas.Clear(Color.White);canvas.DrawString("SHAREY DOCUMENT",font,Brushes.Black,39,44);
            bmp.Save(ocr,System.Drawing.Imaging.ImageFormat.Png);
        }
        return ocr;
    }
    private async Task FirstChecks(){
        string dir=catalog.Root;
        await Go("label");
        await Check3("S06-02 resource version","nativeApp.build()==='1.0.0 Preview 3'");
        await Check3("S07-10 latest capture from journal","last?.name==='Рассвет.jpg'&&captureLog.length===9");
        string incoming=Path.Combine(dir,"Извне "+Guid.NewGuid().ToString("N")+".jpg");
        File.Copy(Path.Combine(dir,"Рассвет.jpg"),incoming);
        File.SetLastWriteTime(incoming,DateTime.Now.AddMinutes(1));
        await Check3("S07-10 other file does not replace capture","files[0].name.startsWith('Извне ')&&last.name==='Рассвет.jpg'");
        await Go("gallery");
        await Act("mark",@"window.pt=files[0];window.pg=deskPages.get('gallery');stars.add(pt.id);pg.folders.push({id:23,name:'QA-выбор',items:new Set([pt.id])});nativeApp.persist()");
        await Check3("S16-04 / 05 selected","stars.has(pt.id)&&pg.folders.some(a=>a.name==='QA-выбор')");
        var lib=GalleryProfile.Load();
        Verify("S16-04 / 05 saved flags in classic store",lib.Mask(incoming)==((1<<23)|1));
        var after="переименовано-"+Guid.NewGuid().ToString("N")+".jpg";
        await Act("rename selected","nativeApp.send('rename',{id:pt.id,name:'"+after+"'})");
        await Check3("S16-04 / 05 membership survives rename","files.some(f=>f.name==='"+after+"'&&f.id===pt.id)&&stars.has(pt.id)&&pg.folders.find(a=>a.id===23)?.items.has(pt.id)");
        Verify("S16-04 matching path",GalleryProfile.Load().Mask(Path.Combine(dir,after))==((1<<23)|1));
        await Act("unmark","stars.delete(pt.id);pg.folders.find(a=>a.id===23).items.clear();nativeApp.persist()");
        Verify("S16-04 unmark removes protection",GalleryProfile.Load().Mask(Path.Combine(dir,after))==0);
        File.Delete(Path.Combine(dir,after));
        lib=GalleryProfile.Load();lib.Albums.Remove(23);lib.Save();
        await Go("storage");
        await Act("history off","$('[data-pv=history]').click()");
        await Check3("S14-09 no query or recent items","!nativeApp.enabled('ShowRecent')&&deskPages.total()===0&&!last&&!captureLog.length");
        Verify("S07-11 / S14-09 idle and files intact",!historyEnabled&&watchers.Count==0&&!refreshTimer.Enabled&&!File.Exists(Path.Combine(Program.Profile,"Gallery.index"))&&File.Exists(Path.Combine(dir,"Рассвет.jpg")));
        await Go("gallery");await Check3("history notice","document.body.innerText.includes('История выключена')");
        await Act("turn on history","$('[data-pv=history]').click()");
        await Check("history restored","files.length>=1248&&last?.name==='Рассвет.jpg'",7400);
        await Act("group","window.Qids=files.slice(0,3);for(const x of Qids.toReversed())pg.selection.add(x.id);window.key3=(code,shift=false)=>pg.keys({code,key:'c',ctrlKey:true,shiftKey:shift,target:document.body});key3('KeyC')");
        string copies=lastCopyTest;
        Verify("S18-01 CF_HDROP 3 items",copies!=null&&copies.Split('\n').Length==3);
        lastCopyTest=null;
        await Act("copy paths","key3('KeyC',true)");
        Verify("S18-02 paths in identical order",lastCopyTest!=null&&lastCopyTest==copies);
        await Act("clear selection","pg.clear()");
        string source=MakeTestImage(dir);
        try{
            string match="files.find(f=>f.name==="+json.Serialize(Path.GetFileName(source))+")";
            await Check3("S18-05 watching OCR image","!!"+match);
            await Act("read text","pg.selection.add(("+match+").id);key3('KeyT')");
            for(int i=0;i<160&&!ocrTest;i++)await Task.Delay(115);
            Verify("S18-05 Ctrl+T reached OCR worker",ocrTest);
            await Act("clear OCR selection","pg.clear()");
        }finally{File.Delete(source);}
        await Go("storage");
        await Act("retention settings","$('[data-pv=expiry]').click()");
        await Check3("S16-03 expiry disabled by default","$('[data-pv=age]')?.value==='0'");
        await Act("dry run","const n=$('[data-pv=age]');n.value='7';n.dispatchEvent(new Event('change'))");
        await Check3("S16-03 dry run excludes all untracked files","$('.pv-warn')?.innerText.includes('ни один')&&nativeApp.number('ExpireDays')===0");
        await Visual("retention",1010,728);await Check3("retention survives resize","$('[data-pv=age]')?.value==='7'");await Act("close","hide(false)");
        if(File.Exists(StoreFile)){
            string prefix=json.Serialize(Program.Profile+@"\QA-out-");
            await Check3("only temporary connection present","cloudUI.state().provider===0&&cloudUI.state().address.startsWith("+prefix+")");
            await Act("clean previous interrupted QA connection","if(cloudUI.state().provider===0&&cloudUI.state().address.startsWith("+prefix+")){cloudUI.click({dataset:{cloud:'manage'}});$('[data-cloud=remove]').click();$('[data-cloud=confirm]').click()}");
            await Check("QA cleanup complete","!cloudUI.state().exists",6000);
            if(File.Exists(StoreFile))throw new InvalidOperationException("Isolated profile has an unknown destination");
            await Act("dismiss","hide(false)");
        }
        await Act("storage","$('[data-cloud=manage]').click()");
        await Check3("S15-12 correct section","$('#dlg-title')?.innerText==='Облако и отправка'");
        await Act("setup","$('[data-cloud=edit]')?.click()");
        string recipient=Path.Combine(Program.Profile,"QA-out-"+Guid.NewGuid().ToString("N").Substring(0,5),"Проекты");
        Directory.CreateDirectory(recipient);
        await Act("explicit local destination","$('[data-cloud-input=address]').value="+json.Serialize(recipient)+ ";$('[data-cloud-input=address]').oninput();$('[data-cloud=save]').click()");
        await Check("S15-10 save without upload","cloudUI.state().exists&&cloudUI.state().mode===0&&!cloudUI.state().unreadable",6400);
        Verify("S15-09 no test without explicit request",!Directory.EnumerateFiles(recipient).Any());
        await Act("test png","$('[data-cloud=edit]')?.click();$('[data-cloud=test]').click();$('[data-cloud=confirm]').click()");
        await Check("S15-09 destination test","$('.cloud-status')?.innerText.includes('PNG отправлен')",6200);
        Verify("only demo file",Directory.EnumerateFiles(recipient).Count()==1&&File.Exists(Path.Combine(recipient,"ShareY-test.png")));
        Verify("test did not change recipient",File.Exists(Path.Combine(recipient,"ShareY-test.png")));
        await Check3("test retains typed address","$('[data-cloud-input=address]')?.value==="+json.Serialize(recipient));
        recipient=Path.Combine(recipient,"Мои проекты");
        await Act("offline recipient","const input=$('[data-cloud-input=address]');input.value="+json.Serialize(recipient)+";input.oninput();$('[data-cloud=save]').click();$('[data-cloud=confirm]').click()");
        await Check("S15-10 offline target","cloudUI.state().address==="+json.Serialize(recipient)+"&&!!$('[data-cloud-select]')",5000);
        await Act("request remote only",@"const n=$('[data-cloud-select]');n.value='1';n.dispatchEvent(new Event('change'))");
        await Check3("S15-02 temporary file notice","$('.delivery-dialog')?.innerText.includes('временн')&&cloudUI.state().mode===0");
        await Act("confirm local folder as second target","$('[data-cloud=confirm]').click()");
        await Check("S15-01 active destination","cloudUI.state().mode===1",5600);
        await Act("return capture","hide(false);deskPages.go('label',{force:true,focus:false})");
        await Check3("S15-01 destination shown","qbtn('dest')?.textContent.includes('Мои проекты')&&qbtn('dest').textContent.includes('Облако')");
        await Visual("destination",1090,770,true);await Visual("destination-small",714,572);await Visual("destination-compact",590,504);
        ClientSize=new Size(ScalePx(890),ScalePx(650));await Task.Delay(300);await Act("open dest","qbtn('dest').click()");await Visual("destination-menu");await Act("clear","hide(false)");
        await Act("test profile caution","cloudUI.caution('Только файл',()=>window.unexpected=true)");
        await Check3("S08-05 no implicit upload","!window.unexpected&&$('.delivery-dialog')?.innerText.includes('QA-out')");
        await Act("cancel change","hide(false)");
        int sent=await TestEngine("LiteCapture.exe","--preview-queue-fixture");
        Verify("S15-11 queue fixture "+sent,sent==0);
        if(sent==0){
            await Check("S15-11 received failure","cloudUI.state().failed===1&&cloudUI.state().active===0",12500);
            string pending=Path.Combine(Program.Profile,"uploads","pending");
            Verify("S15-02 failed temporary file kept",Directory.GetFiles(pending,"*.png").Length==1);
            await Act("show retry","cloudUI.click({dataset:{cloud:'manage'}})");
            await Visual("delivery-error");
            await Act("repeat","$('[data-cloud=retry]').click()");
            await Check3("S15-11 caution before retry","$('.delivery-dialog').innerText.includes('копия')");
            Directory.CreateDirectory(recipient);
            await Act("retry","$('[data-cloud=confirm]').click()");
            await Check("S15-11 queue drained","cloudUI.state().failed===0&&cloudUI.state().active===0&&cloudUI.state().last===1",12500);
            LogStep("post retry state "+await JS("const {active,failed,last,other}=cloudUI.state();return {active,failed,last,other}"));
            Verify("S15-02 pending removed on receipt",Directory.GetFiles(pending,"*.png").Length==0&&File.Exists(Path.Combine(recipient,"Queue-Test.png"))&&Directory.GetFiles(recipient,"*.png").Length==1);
        }
        await Act("cancel then remove test connection","hide(false);cloudUI.click({dataset:{cloud:'manage'}});$('[data-cloud=remove]').click();$('[data-cloud=confirm]').click()");
        await Check("S15-10 removed destination","!cloudUI.state().exists&&cloudUI.state().mode===0",6200);
        await Act("close","hide(false)");
        await Go("video");
        await Act("manual","window.v3set=(name,v)=>{let n=$('[data-cfg-id=\"'+name+'\"]');n.value=v;n.dispatchEvent(new Event('change',{bubbles:true}));nativeApp.persist()};v3set('mp4.rate','10')");
        await Check3("S23-09/10 manual overrides CRF","nativeApp.number('Bitrate')===10&&!$('[data-cfg-id=\"mp4.quality\"]')");
        await Go("record");
        await Check3("S23-10 bitrate shown before recording","$('[data-rec-menu=quality]').textContent.includes('10 Мбит')");
        await Act("restore profile","$('[data-rec-menu=quality]').click();$('[data-rec-choice=quality][data-value=\"1\"]').click()");
        await Check3("S23-10 switching preset clears bitrate","nativeApp.number('Bitrate')===0&&nativeApp.number('MP4Crf')===23");
        await Go("regionSettings");
        await Act("space mapping","v3set('space','1')");
        await Go("label");
        await Check3("S09-07 OCR key hint","$('.j-hero-text')?.textContent.includes('Пробел для текста')&&nativeApp.enabled('SpaceText')");
        await Go("regionSettings");await Act("space reset","v3set('space','0')");
        await Go("colors");
        await Act("palette seed","nativeApp.send('colors',{write:1,colors:'#0840FD,#BD287C'})");
        await Check3("S10-05 native colour order","deskPages.picker.state.history.join(',')==='#0840FD,#BD287C'");
        await Act("clear colours","$('[data-pip=clear]').click();nativeApp.send('colors')");
        await Check3("S10-05 both lists cleared","deskPages.picker.state.history.length===0");
        await Go("label");
        Program.Send(Op.Apply,0,text:"Theme=1\nMode=2\nAccent=16777216\n");
        await Check3("S24-08 external theme","palette(theme).name==='Graphite'");
        Program.Send(Op.Apply,0,text:"Mode=2\nTheme=14\nAccent=16777216\n");
        await Check3("S24-08 restore theme","palette(theme).name==='Linear'");
    }
 }
}
#endif
