 function exportInfo(p,q){
  const x=Math.max(1,Math.round(p*exportScale/100)),y=Math.max(1,Math.round(q*exportScale/100));
  return [x,y,Math.max(x,y)<=16384&&x*y<=80000000];
 }
 async function flatten(){
  await image.decode();if(disposed)throw Error();
  const [l,t,p,q]=cropBox(),[x,y,ok]=exportInfo(p,q);
  if(!ok)throw Error('size');
  const output=document.createElement('canvas');output.width=x;output.height=y;
  const g=output.getContext('2d');
  g.scale(x/p,y/q);g.translate(-l,-t);
  const crop=items.find(isCrop);
  if(crop){g.beginPath();outline(g,crop);g.clip()}
  g.drawImage(image,0,0,w,h);compose(g,items);
  return output;
 }
 async function store(kind='copy-file'){
  end(true);commit(true);closeMenu();
  if(disposed||kind==='copy-file'&&!items.length)return;
  try{
   const output=await flatten();if(disposed)return;
   const data=output.toDataURL('image/png');
   if(data.length>44*1024*1024||data.length<32)throw Error('size');
   if(kind==='copy-art')nativeApp.send('copyVisible',{png:data});
   else if(kind==='export-as')nativeApp.send('art',{action:'export',png:data,session:id});
   else if(kind==='flat-preview')review(output);
   else save(data,output.width,output.height);
  }catch(err){if(!disposed){resume();message(err.message==='size'?'Уменьшите масштаб экспорта.':'Не удалось создать копию. Разметка осталась в редакторе.')}}
 }
 function projectLayers(){
  const out=[];
  for(const a of [...items.filter(l=>l.tool!=='cover'),...items.filter(l=>l.tool==='cover')]){
   const [l,t,p,q]=box(a);
   const tool=a.tool==='cover'?'rectangle':a.tool==='measure'?'line':a.tool==='highlight'?'freehand':a.tool;
   const layer={tool:markBar.defs.find(t=>t.key===tool).id,angle:a.angle||0,locked:!!a.locked,
    x:isLine(a)?a.x:l,y:isLine(a)?a.y:t,u:isLine(a)?a.u:l+p,v:isLine(a)?a.v:t+q,
    size:fontSize(a),width:a.tool==='cover'?0:width(a)*(a.tool==='highlight'?6:1),strength:amount(a),
    ink:a.ink,text:a.text||'',opacity:a.tool==='highlight'?a.opacity*.48:a.opacity,num:a.num||0,
    cover:a.tool==='cover',source:a.source||a.tail||null,points:a.points||null,
    picture:a.asset?bank.get(a.asset).src:null};
   out.push(layer);
   if(a.tool==='measure'){
    const [x,y]=mid(box(a)),rw=106*scale,rh=28*scale;
    out.push({...layer,tool:10,x:x-rw/2,y:y-rh/2,u:x+rw/2,v:y+rh/2,text:rulerText(a),size:16*scale,angle:0});
   }
  }
  return out;
 }
 let pendingProject=null,privacyStamp=null;
 async function project(){
  if(pendingProject!==null)return;
  resume();closeMenu();commit(true);
  try{
   await image.decode();if(disposed)return;
   const orig=document.createElement('canvas');orig.width=w;orig.height=h;orig.getContext('2d').drawImage(image,0,0,w,h);
   const png=orig.toDataURL('image/png'),layers=projectLayers();
   if(layers.length>256||png.length<32||png.length+JSON.stringify(layers).length>42*1024*1024)throw Error();
   pendingProject=JSON.stringify(items);
   nativeApp.send('art',{action:'project',session:id,png,layers});
  }catch{message('Проект слишком большой. Сохраните готовую копию или сократите число слоёв.')}
 }
 function insertFile(){nativeApp.send('art',{action:'insert',session:id})}
 async function insert(data,pt=null){
  try{
   if(!/^data:image\/(png|jpeg|webp);base64,/i.test(data)||data.length>32*1024*1024)throw Error();
   let img=new Image();img.src=data;await img.decode();if(disposed)return;
   if(img.naturalWidth*img.naturalHeight>24000000||bank.size>=32)throw Error();
   // GDI+ cannot read WebP and ignores the EXIF rotation of JPEG layers.
   // Bake the displayed pixels into the portable project once.
   if(!/^data:image\/png;/i.test(data)){
    const raster=document.createElement('canvas');raster.width=img.naturalWidth;raster.height=img.naturalHeight;
    raster.getContext('2d').drawImage(img,0,0);
    const png=raster.toDataURL('image/png');raster.width=raster.height=0;
    if(png.length>32*1024*1024)throw Error();
    img=new Image();img.src=png;await img.decode();if(disposed)return;
   }
   const factor=Math.min(.55*w/img.naturalWidth,.55*h/img.naturalHeight,1);
   const p=img.naturalWidth*factor,q=img.naturalHeight*factor;
   const x=clamp((pt?.[0]??w/2)-p/2,0,w-p),y=clamp((pt?.[1]??h/2)-q/2,0,h-q);
   const asset=assetNext++;bank.set(asset,img);
   add({tool:'image',asset,x,y,u:x+p,v:y+q,...defaultsFor('image')},true);
  }catch{message('Подойдёт PNG, JPEG или WebP до 24 Мп и 24 МБ.')}
 }
 function deliver(m){
  if(m.session!==id||disposed)return;
  if(m.image){insert(m.image);return}
  if(m.action==='project'){
   if(m.ok)savedState=pendingProject;
   pendingProject=null;
  }
  if(m.action==='privacy'&&m.areas){if(privacyStamp!==stamp||entry||drag||asking){message('Снимок изменился. Запустите поиск заново.');return}privacy(m.areas);return}
  if(m.text)message(m.text);
 }
 function guard(title,body,actions,focus='resume',reviewMode=false){
  if(asking)return;
  closeMenu();const back=document.activeElement;
  const box=document.createElement('div');box.className='va-guard'+(reviewMode?' va-review':'');
  box.innerHTML=`<section class="scroll" role="alertdialog" aria-modal="true" aria-labelledby="va-question">
    <h3 id="va-question">${esc(title)}</h3>${body}<div>${actions}</div></section>`;
  for(const el of root.children)el.inert=true;
  root.append(box);asking={box,back};box.querySelector('[data-vx="'+focus+'"]')?.focus({preventScroll:true});
 }
 function ask(){
  if(asking){resume();return}
  commit(true);end(false);release();if(!dirty()){cancel(true);return}
  guard('Сохранить разметку?',`<p>${f.clipOnly?'Если закрыть без сохранения, правки исчезнут.':'Готовая копия сохранится рядом с оригиналом. В проекте останутся все слои.'}</p>`,
    button('discard','','Не сохранять','Не сохранять','va-danger')+
    button('resume','','Продолжить','Продолжить','vx-labeled')+
    button('save',icon('save'),saveText,saveText,'vx-main'));
 }
 function resume(){
  if(!asking)return;
  const {box,back}=asking;asking=null;box.remove();
  for(const el of root.children)el.inert=false;
  (back?.isConnected&&root.contains(back)?back:root).focus({preventScroll:true});
 }
 function review(output){
  guard('Проверка копии',`<p>PNG · ${output.width} × ${output.height} пкс. Проверьте, что всё личное скрыто. Щелчок меняет масштаб.</p><figure class="va-output scroll"></figure>`,
   button('resume','','К правкам','К правкам')+button('copy-art',icon('copy'),'Копировать готовое изображение','Копировать')+button('export-as',icon('save'),'Экспортировать копию','Экспортировать…','vx-main'),'resume',true);
  local('.va-output').append(output);output.onclick=()=>output.classList.toggle('native-size');
 }
 function privacy(matches){
  if(!matches.length){message('Подозрительных фрагментов не найдено. Проверьте снимок вручную.');return}
  if(items.length+matches.length>256){message('Недостаточно свободных слоёв. Закройте области вручную.');return}
  record();chosen.clear();tool='select';
  for(const r of matches){
   chosen.add(items.length);
   items.push({...defaultsFor('cover'),tool:'cover',ink:'#171921',opacity:100,x:clamp(r.x-4,0,w),y:clamp(r.y-3,0,h),u:clamp(r.x+r.w+4,0,w),v:clamp(r.y+r.h+3,0,h)});
  }
  controls();message('Областей закрыто · '+matches.length+'. Проверьте и поправьте рамки перед экспортом.');
 }
 listen(root,'dragover',e=>{e.preventDefault();if(e.dataTransfer)e.dataTransfer.dropEffect='copy'});
 listen(root,'drop',e=>{
  e.preventDefault();e.stopPropagation();
  if(asking||entry)return;
  const file=e.dataTransfer?.files[0];if(!file||!/^image\/(png|jpeg|webp)$/i.test(file.type)||file.size>24*1024*1024){message('Перетащите PNG, JPEG или WebP до 24 МБ.');return}
  const pt=at(e),reader=new FileReader();reader.onload=()=>{if(!disposed)insert(reader.result,pt)};reader.readAsDataURL(file);
 });
