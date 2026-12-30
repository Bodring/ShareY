#if PREVIEW_TEST
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private string testRevealed;
    private static byte[] SampleArt(bool codes=false){
        using(var im=new Bitmap(codes?910:960,codes?510:360))
        using(var g=Graphics.FromImage(im))
        using(var ms=new MemoryStream()){
            g.Clear(Color.White);
            if(codes){
                var rows=File.ReadAllLines(Path.Combine(Program.Home,"src","tests","QRPatterns.h"));
                for(int i=0;i<2;i++){
                    int at=Array.FindIndex(rows,s=>s.Contains("qrTest"+i+"["));
                    for(int k=at+1;rows[k].Contains("\"");k++){
                        string row=rows[k].Split('"')[1];
                        for(int x=0;x<row.Length;x++)if(row[x]=='#')g.FillRectangle(Brushes.Black,35+i*450+x*10,61+(k-at-1)*10,10,10);
                    }
                }
            }else{
                using(var font=new Font("Segoe UI",36)){
                    g.DrawString("Example document",font,Brushes.DimGray,55,22);
                    g.DrawString("Password: Example42",font,Brushes.Black,55,116);
                    g.DrawString("Token = Sample",font,Brushes.Black,55,200);
                }
            }
            im.Save(ms,ImageFormat.Png);return ms.ToArray();
        }
    }
    private async Task ArtChecks(){
        string dir=Path.Combine(Program.Profile,"QA-Paint");Directory.CreateDirectory(dir);
        qaDocument=Path.Combine(dir,"Разметка.sharey");qaInsert=Path.Combine(dir,"Слой.png");
        qaPaste=SampleArt();File.WriteAllBytes(qaInsert,qaPaste);
        await DrawHelpers();
        await Check3("S20-02 quick tools","all('.vx-toolbar [data-tool]').length===10&&!!$('.vx-toolbar [data-tool=select]')");
        await Act("art tools",@"
          window.saveMenu=()=>va('save-options').click();
          window.previewArt=()=>{saveMenu();va('flat-preview').click()};
          window.fullView=()=>$('.va-output canvas');
          window.project=()=>{saveMenu();va('project').click()};
          window.everyArt=()=>vaKey('KeyA','a',ctrl);
          window.theNote=()=>$('.vx-note')?.textContent;
          window.deselect=()=>vaSelect('V');
          draw('line',.08,.16,.46,.40);deselect();tap(.27,.28)");
        await Act("toggle export twice","saveMenu();saveMenu()");
        await Check3("export clean close","!$('#export-size')&&va('save-options').getAttribute('aria-expanded')==='false'");
        await Act("open export again","saveMenu()");
        await Check3("export ready after reopen","$('#export-size')?.value==='100'");
        await Act("close export again","saveMenu()");
        await Check3("S20-04 line","va('variant')?.dataset.alt==='arrow'");
        await Act("arrow from line","va('variant').click()");
        await Check3("S20-04 arrow","va('variant')?.dataset.alt==='line'");
        await Act("space pan", "vaKey('Space',' ')");
        await Check3("S21-07 pan","$('.va-canvas').style.cursor==='grab'");
        await Act("release", "window.dispatchEvent(new KeyboardEvent('keyup',{code:'Space'}));vaTool('cursor');tap(.71,.44)");
        await Check3("S20-09 cursor","!!$('.va-focus')&&$('.va-canvas').style.cursor!=='grab'");
        await Act("clone source", "vaTool('clone');tap(.3,.36);draw(null,.54,.19,.68,.41)");
        await Check3("S20-07 source","!!$('.clone-source')&&pixels(.63,.3)[3]===255");
        await Act("S20-12 magnify","draw('magnify',.2,.5,.39,.85);draw('blur',.25,.1,.40,.22);draw('pixelate',.45,.68,.55,.8)");
        await Check3("S20-11 blur and pixelate","pixels(.3,.16)[3]>200&&pixels(.51,.75)[3]>200&&pixels(.30,.65)[3]>200");
        await Act("S20-13 focus","draw('spotlight',.18,.18,.73,.85)");
        await Check3("dim only outside","pixels(.02,.01)[3]>5&&pixels(.69,.68)[3]===0");
        await Act("insert file","vaTool('image')");
        await Check3("S20-06 image from file","!!$('.va-focus')&&!!$('[data-grabber=edge11]')");
        await Act("paste", "deselect();vaKey('KeyV','v',ctrl)");
        await Check3("S20-06 paste","!!$('.va-focus')");
        await Act("drop png",@"deselect();const dt=new DataTransfer(),img=document.createElement('canvas');img.width=95;img.height=60;img.getContext('2d').fillRect(0,0,50,50);
          img.toBlob(p=>{dt.items.add(new File([p],'Слой.png',{type:'image/png'}));$('.va-canvas').dispatchEvent(new DragEvent('drop',{bubbles:true,dataTransfer:dt,clientX:156,clientY:260}))})");
        await Check3("S20-06 drop","!!$('.va-focus')");
        await Act("check order", "everyArt();va('objects').click()");
        await Check3("ten objects, layer options","all('.va-focus').length===10&&!!va('front')");
        await Act("rear","va('back').click();draw('measure',.1,.8,.71,.8);va('ruler-copy').click()");
        await Check3("S32-01 ruler","!!va('ruler-copy')&&/пкс/.test($('.va-tip').textContent)");
        Verify("copy length",lastCopyTest?.EndsWith(" пкс")==true);
        await Act("text project","markAt('text',.5,.24,'Пример текста');vaKey('KeyL','l',ctrl);draw('region-rectangle',.09,.11,.85,.89);project()");
        await Check("S20-23 project roundtrip","theNote()?.includes('Проект сохранён')",8000);
        Verify("S20-23 binary project",File.Exists(qaDocument)&&File.ReadAllBytes(qaDocument)[0]==98);
        await Act("S32-04 change since save","draw('rectangle',.4,.6,.56,.8);va('cancel-edit').click()");
        await Check3("S21-08 ask before close","$('.va-guard')&&va('discard')&&document.activeElement===va('resume')");
        await Act("continue editing","va('resume').click();undoArt()");
        await Check3("S21-08 edits retained","!!$('.va-canvas')&&!$('.va-guard')&&!!va('redo')&&!va('redo').disabled");
        await Act("S20-03 ellipse crop","draw('region-ellipse',.2,.2,.8,.8);va('plus').click();saveMenu();const n=$('#export-size');n.value='50';n.dispatchEvent(new Event('input'))");
        await Visual("art-export",1080,724);
        await Act("preview export","window.resExport=$('#export-measure').textContent;va('flat-preview').click()");
        await Check3("S20-24 scale and ellipse","fullView()&&resExport.startsWith(fullView().width+' × '+fullView().height)&&pixels(.04,.04,fullView())[3]===0&&pixels(.51,.51,fullView())[3]===255");
        testSaveAs=Path.Combine(dir,"Копия.png");
        await Act("export flat","va('export-as').click()");
        await Check("PNG","theNote()?.includes('Копия сохранена')",7000);
        Verify("S20-24 real file",File.Exists(Path.Combine(dir,"Копия.png")));
        await Act("S20-03 lasso","vaTool('region-freehand');point('down',.1,.12);point('move',.9,.15);point('move',.86,.91);point('up',.1,.12);previewArt()");
        await Check3("triangle","fullView()&&pixels(.1,.8,fullView())[3]===0&&pixels(.76,.2,fullView())[3]===255");
        await Act("reset","va('resume').click();finishEdit();editNow()");
        await Check3("ready","$('.vx-asset img')?.naturalWidth>0&&va('save').disabled");
        await Act("snap", "draw('rectangle',.1,.1,.25,.25);deselect();window.initialGuides=markBar.guides();if(!initialGuides)markBar.setGuides()");
        await Act("to middle","point('down',.18,.19);point('move',.505,.51)");
        await Check3("S20-20 guides","!!$('.snap-0')");
        await Act("ctrl unsnap","point('move',.505,.51,ctrl)");
        await Check3("temporarily off","!$('.snap-0')");
        await Act("layer", "point('up',.505,.51,ctrl);if(!initialGuides)markBar.setGuides();draw('arrow',.36,.36,.68,.6);deselect();tap(.5,.465);vaKey('BracketLeft','[',ctrl);tap(.5,.465)");
        await Check3("S20-18 send backward","!!$('.va-focus')&&!va('variant')");
        await Act("undo test project","finishEdit();editNow()");
        await Check3("new project ready","$('.vx-asset img')?.naturalWidth>0&&va('save').disabled");
        await Act("save a version","draw('arrow',.2,.3,.6,.7);project()");
        await Check("S32-04 saved version","theNote()?.includes('Проект сохранён')",8000);
        await Act("undo since last save","draw('rectangle',.24,.26,.29,.6);undoArt();va('cancel-edit').click()");
        await Check3("S32-04 no repeat prompt","!$('.va-guard')&&!$('.va-canvas')");
        await Act("end","if(va('cancel-edit'))finishEdit()");
        FromMemory(qaPaste,++fakeSequence);
        await Check3("privacy fixture","last?.clipOnly&&!!qbtn('edit')");
        await Act("S32-02 OCR","qbtn('edit').click();va('tools-all').click();va('scan-private').click()");
        await Check("S32-02 OCR masks","all('.va-focus').length>=1",12000);
        LogStep("privacy "+await JS("return [theNote(),all('.va-focus').length]"));
        await Visual("privacy-scan",1010,722);
        await Act("check undo","undoArt()");
        await Check3("S32-02 removable","va('save').disabled");
        await Act("leave","finishEdit()");
        fakeSequence++;CheckClipboard();
    }
 }
}
#endif
