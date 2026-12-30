// Compare alpha and premultiplied RGB. Same 0–64 threshold and centered
// transparent margins as ViewerPixels.h. Bound preview memory independently
// of the original file dimensions. All processing is local.
 const diffPlane=local('.pair-map'),map=diffPlane.querySelector('canvas'),bar=local('.pair-limits'),level=bar.querySelector('input');
 const report=bar.querySelector('output'),legend=bar.querySelector('.pair-count');
 const heat=[255,66,104],meter=map.getContext('2d');
 let pixels=null,working=false,tick=0,generation=0,destroyed=false,limit=8;
 function paintMap(){
  tick=0;if(destroyed||!diff||!pixels)return;
  const {data,delta,grey,scaleFactor}=pixels,result=data.data,n=delta.length;
  let changed=0;
  for(let i=0,p=0;i<n;i++,p+=4){
   if(delta[i]>limit){result[p]=heat[0];result[p+1]=heat[1];result[p+2]=heat[2];changed++}
   else{const v=grey[i];result[p]=v;result[p+1]=v+2;result[p+2]=v+9}
   result[p+3]=255;
  }
  meter.putImageData(data,0,0);
  const count=(changed*100/n).toLocaleString('ru-RU',{maximumFractionDigits:2});
  legend.textContent=changed?'Изменено '+(count==='0'?'< 0,01':count)+' %':'Нет отличий';
  legend.title=(scaleFactor<1?'По уменьшенным копиям · ':'')+changed.toLocaleString('ru-RU')+' из '+n.toLocaleString('ru-RU')+' пкс';
  local('.pair-meta').textContent=[scaleFactor<1?'Копии до 2560 пкс':'',!same?'По центру':''].filter(Boolean).join(' · ');
  legend.dataset.count=String(changed);
  diffPlane.setAttribute('aria-busy','false');
 }
 async function makeMap(){
  if(destroyed||working||!diff)return;
  if(pixels){paintMap();return}
  const task=generation;working=true;
  legend.textContent='Сравнение…';legend.removeAttribute('data-count');
  diffPlane.setAttribute('aria-busy','true');
  try{
   const images=panes.map(p=>p.firstElementChild);
   await Promise.all(images.map(img=>img.decode()));
   if(task!==generation||destroyed||!diff)return;
   const w=Math.max(...images.map(img=>img.naturalWidth)),h=Math.max(...images.map(img=>img.naturalHeight));
   const scaleFactor=Math.min(1,2560/Math.max(w,h));
   map.width=Math.max(1,Math.round(w*scaleFactor));map.height=Math.max(1,Math.round(h*scaleFactor));
   const read=img=>{
    const width=Math.max(1,Math.round(img.naturalWidth*scaleFactor)),height=Math.max(1,Math.round(img.naturalHeight*scaleFactor));
    meter.clearRect(0,0,map.width,map.height);
    meter.drawImage(img,(map.width-width)>>1,(map.height-height)>>1,width,height);
    return meter.getImageData(0,0,map.width,map.height);
   };
   const a=read(images[0]),b=read(images[1]),left=a.data,right=b.data,n=map.width*map.height;
   meter.clearRect(0,0,map.width,map.height);
   const delta=new Uint8Array(n),grey=new Uint8Array(n);
   for(let i=0,p=0;i<n;i++,p+=4){
    const alpha=left[p+3],beta=right[p+3];
    let change=Math.abs(alpha-beta),sum=0;
    for(let j=p;j<=p+2;j++){
     const u=((left[j]*alpha+127)/255)|0,v=((right[j]*beta+127)/255)|0;
     change=Math.max(change,Math.abs(u-v));sum+=u;
    }
    delta[i]=change;grey[i]=26+((sum/7)|0);
    if((i&524287)===524287){
     await new Promise(done=>setTimeout(done,0));if(task!==generation||destroyed||!diff)return;
    }
   }
   pixels={data:a,delta,grey,scaleFactor};fit();paintMap();
  }catch(err){
   if(!destroyed&&generation===task){legend.textContent='Не удалось сравнить';diffPlane.setAttribute('aria-busy','false')}
  }finally{working=false;if(!destroyed&&generation!==task&&diff)makeMap()}
 }
 function threshold(t){
  limit=clamp(t,0,64);level.value=limit;report.textContent=limit;
  level.setAttribute('aria-valuetext','Порог '+limit+' из 64');
  level.style.setProperty('--at',(limit*100/64)+'%');
  if(!tick)tick=requestAnimationFrame(paintMap);
 }
 function mode(key){
  if(!diff)lastMode=side?'row':'split';
  diff=key==='difference';side=key==='row';fit();if(diff)makeMap();
 }
 function disposeMap(){
  destroyed=true;generation++;cancelAnimationFrame(tick);pixels=null;
  map.width=map.height=1;
 }
 level.oninput=()=>threshold(+level.value);
 level.ondblclick=()=>threshold(8);
 threshold(8);
