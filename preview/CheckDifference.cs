#if PREVIEW_TEST
using System;
using System.Threading.Tasks;
namespace ShareYPreview {
 internal sealed partial class Shell {
    private async Task DifferenceChecks(){
        await Go("label");await KeyHelpers();
        await Act("before vs after",@"window.vx=k=>$('[data-vx='+k+']');window.abOpen=pair=>deskPages.viewer.open(pair[0],pair,{compare:true});
          window.outputCount=()=>+$('.pair-count')?.dataset.count;
          window.diffPair=(size=1200)=>{
           const canvas=document.createElement('canvas');canvas.width=size;canvas.height=800;
           const g=canvas.getContext('2d');
           g.fillStyle='#555';g.fillRect(0,0,size,800);g.clearRect(100,100,10,10);
           const file=(id,name)=>({id,name,res:size+' × 800',src:canvas.toDataURL()});
           const a=file(300,'До.png');
           g.fillStyle='#595959';g.fillRect(320,200,20,7);
           g.fillStyle='#eeeeee';g.fillRect(430,290,30,53);g.fillRect(100,100,10,10);
           return [a,file(301,'После.png')]};
          window.shiftPair=(val)=>{const s=$('.pair-stage input');s.value=val;s.dispatchEvent(new Event('input'))};
          window.setThreshold=n=>{const s=$('.pair-limits input');s.value=n;s.dispatchEvent(new Event('input'))};
          window.compKey=(key,code=key,mods={})=>navPress(key,code,mods,$('.viewer-dialog'));
          abOpen(diffPair());shiftPair(13);vx('plus').click();$('.pair-stage input').dispatchEvent(new MouseEvent('dblclick'))");
        await Check3("S31-07 boundary reset only","$('.pair-stage input').value==='50'&&vx('reset').textContent!=='1×'");
        await Act("0 fits","shiftPair(69);compKey('0','Digit0')");
        await Check3("S31-07 zoom only","$('.pair-stage input').value==='69'&&vx('reset').textContent==='1×'");
        await Act("diff","vx('difference').click()");
        await Check3("S31-06 alpha + strong","outputCount()===1690");
        await Act("exact","setThreshold(3)");
        await Check3("delta 4 now visible","outputCount()===1830");
        await Act("boundary case","compKey('ArrowRight')");
        await Check3("delta 4 filtered","outputCount()===1690&&$('.pair-limits output').textContent==='4'");
        await Act("swap","vx('swap').click()");
        await Check3("symmetric","outputCount()===1690");
        await Act("return to split","compKey('d','KeyD')");
        await Check3("D back","$('.pair-stage').dataset.mode==='split'&&$('.pair-stage input').value==='69'");
        await Act("dynamic pair",@"vx('row').click();vx('close').click();
          const f=files.find(f=>f.name==='Рассвет.jpg')||files[0];
          const im=new Image();im.src=f.src;im.onload=()=>{const c=document.createElement('canvas');c.width=im.naturalWidth;c.height=im.naturalHeight;
          const g=c.getContext('2d');g.drawImage(im,0,0);g.strokeStyle='#ff7e5e';g.lineWidth=7;g.beginPath();g.roundRect(161,218,214,201,12);g.stroke();
          g.fillStyle=g.strokeStyle;g.beginPath();g.arc(161,218,22,0,2*Math.PI);g.fill();g.fillStyle='#15181a';g.font='600 26px Segoe UI';g.fillText('1',153,227);
          abOpen([f,{...f,originalId:f.id,name:'С пометками.png',id:300,src:c.toDataURL()}]);vx('difference').click()}");
        await Check("sample map","outputCount()>100",5000);
        await Visual("diff",1060,764);
        await Visual("diff-slim",589,614);
        await Act("unequal sizes","vx('close').click();abOpen([diffPair(1024)[0],diffPair(990)[0]]);vx('difference').click()");
        await Check3("centered and alpha","outputCount()===34*800+200");
        await Act("exit","vx('close').click()");
    }
 }
}
#endif
