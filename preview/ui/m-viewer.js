// Viewer over the workspace. The film strip loads only visible thumbnails.
deskPages.viewer=(()=>{
 let state=null,observer=null,toastTimer=0,frame=0;
 const clamp=(n,l,h)=>Math.max(l,Math.min(h,n));
 const active=()=>!!state;
 const src=f=>f.src||photos[f.key];
 const dimensions=f=>f.res.split(/\s*[×x]\s*/).map(Number);
 const play=`<svg viewBox="0 0 18 18" fill="currentColor" aria-hidden="true"><path d="M4 3.5Q4 1.9 5.6 2.9L15 8.3Q16 9 15 9.7L5.6 15.1Q4 16 4 14.5Z"/></svg>`;
 const pause=`<svg viewBox="0 0 18 18" fill="currentColor" aria-hidden="true"><rect x="4" y="3" width="3.5" height="12" rx="1"/><rect x="10.5" y="3" width="3.5" height="12" rx="1"/></svg>`;
 const button=(id,art,label,txt='',cls='',extra='')=>`<button type="button" class="vx-btn ${cls}" data-vx="${id}" aria-label="${esc(label)}" ${txt?'':'title="'+esc(label)+'"'} ${extra}>${art}${txt?'<span>'+esc(txt)+'</span>':''}</button>`;
 const thumb=(f,i)=>`<button data-vx="jump" data-index="${i}" class="vx-thumb" aria-label="${name(f)}" title="${name(f)}" ${i===state.index?'aria-current="true"':''}><img alt="" draggable="false" src="${f.thumb||src(f)}">${f.type?play:''}</button>`;
 const clock=ms=>{
  const s=Math.floor(ms/1000),pad=x=>String(x).padStart(2,'0');
  return (s>=3600?Math.floor(s/3600)+':':'')+pad(Math.floor(s/60)%60)+':'+pad(s%60);
 };
 const date=f=>{
  const d=new Date();d.setDate(d.getDate()-(f.day||0));
  return (f.day===1?'Вчера':f.day?d.toLocaleDateString(i18n.fmt(),{day:'numeric',month:'long',year:'numeric'}):'Сегодня')+', '+f.time;
 };
 function message(text){
  const n=$('.vx-note');if(!n)return;
  clearTimeout(toastTimer);n.textContent=text;n.hidden=false;
  toastTimer=setTimeout(()=>n.hidden=true,2200);
 }
 /*VIEW_ACTIONS*/
 function open(f,list,options={}){
  if(!f||active()||busy||selecting)return;
  if(layer.firstChild)hide(false);
  hideContext();notice.hidden=true;
  const origin=document.activeElement;
  const index=list.findIndex(x=>x.id===f.id);
  state={f,list:index<0?[f]:list,index:Math.max(0,index),origin,options,
   changed:false,expand:false,mode:'view',editor:null,dirty:false,abort:new AbortController()};
  app.inert=true;if($('.gallery-lab'))$('.gallery-lab').inert=true;
  layer.innerHTML=`<div class="vx-scrim"><section class="viewer-dialog" role="dialog" aria-modal="true" aria-labelledby="vx-title" tabindex="-1"></section></div>`;
  const root=$('.viewer-dialog'),theme=getComputedStyle(app);
  for(const token of ['--m-page','--m-card','--m-frame','--m-hint','--m-label','--m-lift','--m-control','--m-stroke','--m-labelink','--m-strip'])
   root.style.setProperty(token,theme.getPropertyValue(token));
  $('.vx-scrim').onclick=e=>{if(e.target.matches('.vx-scrim'))close()};
  if(options.compare)compare(state.list,true);else if(options.edit&&!f.type)edit(options.tool);else present();
  if(options.scan)scanQR();
  root.focus({preventScroll:true});
 }
 function clean(){
  removePopup();clearQR();
  if(state?.video?.trim)leaveTrim();
  const video=$('.vx-asset video');if(video){video.pause();video.removeAttribute('src');video.load()}
  observer?.disconnect();observer=null;
  clearTimeout(toastTimer);cancelAnimationFrame(frame);frame=0;
  state?.editor?.dispose();
  if(state){state.dimensions=null;state.editor=null;state.video=null;state.pan=null;state.abort.abort();state.abort=new AbortController()}
 }
 function quit(){
  const {origin,changed,options,saved}=state;
  clean();state=null;layer.replaceChildren();app.inert=false;focusBefore=null;
  if($('.gallery-lab'))$('.gallery-lab').inert=false;
  const page=deskPages.current();
  if(changed){
   if(page==='label')render();
   else{
    deskPages.captureDirty();
    if(page==='gallery')deskPages.get('gallery').refreshLibrary();
    else if(page==='record')deskPages.draw();
   }
   deskPages.syncNav();
  }
  let target=origin?.isConnected?origin:null;
  if(!target&&origin)for(const attr of ['data-g-pick','data-g','data-act','data-rec']){
   const id=origin.getAttribute(attr);
   if(id){target=$('#app ['+attr+'="'+CSS.escape(id)+'"]');if(target)break}
  }
  if(target?.matches('.header-input'))target=null;
  (target||$('.work-page h1')||qbtn('view'))?.focus({preventScroll:true});
  if(saved)notify(saved);
 }
 function close(){
  if(!active()||state.saving)return;
  if(state.sheet){removePopup(true);return}
  if(state.video?.trim){leaveTrim();return}
  if(state.mode==='edit'){cancelEdit();return}
  if(state.expand){expand();return}
  if(state.mode==='compare'&&!state.options.compare){present();$('.viewer-dialog').focus();return}
  quit();
 }
 function copy(){
  const f=state.f;if(f.type)return;
  if(f.clipOnly){message('Снимок уже в буфере обмена');return}
  nativeApp.file('copy',f);state.changed=true;
 }

 function setStar(){
  if(state.f.clipOnly){message('Сначала сохраните снимок в файл.');return}
  const f=state.f,selected=!stars.has(f.id);
  if(selected)stars.add(f.id);else stars.delete(f.id);
  state.changed=true;updateStar();nativeApp.persist();
 }
 function updateStar(){
  const b=$('[data-vx=star]');if(!b)return;
  const chosen=stars.has(state.f.id),label=chosen?'Убрать из избранного':'В избранное';
  b.setAttribute('aria-pressed',chosen);b.setAttribute('aria-label',label);b.title=label;b.innerHTML=icon(chosen?'star-filled':'star');
 }
 function expand(){
  state.expand=!state.expand;
  $('.vx-scrim').classList.toggle('max-view',state.expand);
  const b=$('[data-vx=expand]');if(!b)return;
  b.setAttribute('aria-pressed',state.expand);
  b.title=state.expand?'Вернуть размер окна':'Развернуть просмотр';
  b.setAttribute('aria-label',b.title);
  b.innerHTML=glyph(state.expand?'fit':'expand');
 }
 function jump(i){
  if(i<0||i>=state.list.length||i===state.index)return;
  const old=document.activeElement?.dataset.vx;
  state.index=i;state.f=state.list[i];present();
  const focus=old==='jump'?$('.vx-thumb[aria-current=true]'):old?$('[data-vx="'+old+'"]:enabled'):null;
  (focus||$('.viewer-dialog')).focus({preventScroll:true});
 }
 function film(){
  const strip=$('.vx-film');if(!strip)return;
  const total=state.list.length,space=strip.clientWidth;
  if(total===1||!space){strip.replaceChildren();return}
  const n=Math.min(total,9,Math.max(1,Math.floor((space+8)/66))),i=state.index;
  const start=clamp(i-Math.floor(n/2),0,total-n);
  const key=[start,n,i].join('-');if(strip.dataset.window===key)return;
  strip.dataset.window=key;
  strip.innerHTML=state.list.slice(start,start+n).map((item,idx)=>thumb(item,start+idx)).join('');
 }
 const matchOriginal=f=>f.originalId==null?null:state.list.find(row=>row.id===f.originalId)||deskPages.recent().find(row=>row.id===f.originalId);
 const readableBytes=bytes=>bytes<1048576?Math.max(1,Math.round(bytes/1024)).toLocaleString('ru-RU')+' КБ':
  (bytes/1048576).toLocaleString('ru-RU',{minimumFractionDigits:1,maximumFractionDigits:1})+' МБ';
 function present(){
  clean();state.mode='view';state.zoom=null;state.x=state.y=0;
  const f=state.f,video=!!f.type,count=state.list.length;
  const root=$('.viewer-dialog');root.dataset.mode='view';root.dataset.media=video?'clip':'image';
  const original=matchOriginal(f);
  const info=[f.res,f.clipOnly?'Без файла':video?f.type.toUpperCase():f.size,date(f)].filter(Boolean).join('  ·  ');
  const nav=(id,side,text,off)=>count<2?'':button(id,glyph(side),text,'','vx-skip vx-'+id,off?'disabled':'');
  root.innerHTML=`<header class="vx-head">
    <div class="vx-title"><h2 class="trim" id="vx-title" translate="no" title="${name(f)}">${name(f)}</h2><small class="trim" title="${esc(info)}">${esc(info)}</small></div>
    <div class="vx-actions">
     ${f.clipOnly?'':button('star','','В избранное')}
     ${original?button('compare',glyph('fit'),'Сравнить с оригиналом','Сравнить','vx-labeled','title="Сравнить с оригиналом"'):''}
     ${f.clipOnly?button('text',icon('copy-text'),'Скопировать текст · Ctrl + T')+button('edit',icon('tool-freehand'),'Разметить снимок · E','Разметить','vx-labeled')+button('export',icon('save'),'Сохранить как… · Ctrl + S','Сохранить как…','vx-main'):!video?button('copy',icon('copy'),'Копировать снимок · Ctrl + C','Копировать','vx-labeled','title="Копировать снимок · Ctrl + C"')+button('edit',icon('tool-freehand'),'Разметить снимок · E','Разметить','vx-main','title="Разметить снимок · E"'):''}
     ${f.type==='mp4'?button('trim',icon('tool-region-rectangle'),'Обрезать в новую копию','Обрезать','vx-labeled','aria-expanded="false" title="Обрезать в новую копию"'):video?button('system',icon('open'),'Открыть в проигрывателе Windows · Ctrl + O'):''}
     ${button('actions',glyph('more'),'Ещё действия','','','aria-haspopup="menu" aria-expanded="false"')}
     <i class="vx-divider"></i>
     ${button('expand',glyph(state.expand?'fit':'expand'),state.expand?'Вернуть размер окна':'Развернуть просмотр','','','aria-pressed="'+state.expand+'"')}
     ${button('close',glyph('close'),'Закрыть просмотр · Esc')}</div>
   </header>
   <div class="vx-stage"><div class="vx-viewport" tabindex="0" role="group" aria-label="${video?'Воспроизведение записи':'Изображение. Колесо меняет масштаб, двойной щелчок переключает фактический размер.'}">
    <div class="vx-plane"><div class="vx-asset">${f.type==='mp4'?
      `<video playsinline preload="metadata" src="${f.url}" poster="${f.thumb}" aria-label="${name(f)}"></video>`:
      `<img draggable="false" src="${src(f)}" alt="${name(f)}">`}</div></div>
   </div>
    ${nav('prev','left','Предыдущий файл · ←',state.index===0)}
    ${nav('next','right','Следующий файл · →',state.index===count-1)}
    <div class="vx-note" role="status" hidden></div>
   </div>
   ${f.type==='mp4'?`<div class="vx-transport">
     ${button('play',pause,'Пауза · Пробел')}<output>00:00</output>
     <input type="range" min="0" max="1000" aria-label="Позиция воспроизведения" value="0"><time>${f.duration}</time>
     ${button('volume',glyph('audio'),'Отключить звук')}</div>`:''}
   <footer class="vx-bottom">
    <span class="vx-index">${state.index+1} из ${count.toLocaleString('ru-RU')}</span>
    <div class="vx-film" role="group" aria-label="Соседние файлы"></div>
    ${video?'<span class="vx-fps">'+(f.fps?f.fps+' кадров/с':f.type.toUpperCase())+'</span>':zoomBar()}
   </footer>`;
  updateStar();mountViewport();if(f.type==='mp4')mountPlayer();
  root.addEventListener('pointerdown',e=>{if(state?.sheet&&!state.codes&&!e.target.closest('.vx-menu,[data-vx=actions]'))removePopup()},{capture:true,signal:state.abort.signal});
 }
 function zoomBar(){
  return `<div class="vx-zoom">
   ${button('minus',glyph('minus'),'Уменьшить · −')}
   ${button('actual','','Исходный размер · 1','100%')}
   ${button('plus',glyph('add'),'Увеличить · +')}
   ${button('fit',glyph('fit'),'Вписать в окно · 0')}</div>`;
 }
 function setLayout(){
  if(!active())return;
  const plane=$('.vx-plane'),port=$('.vx-viewport');if(!port||!plane)return;
  const [w,h]=state.dimensions||dimensions(state.f),pw=port.clientWidth,ph=port.clientHeight;
  if(!(pw&&ph&&w&&h))return;
  const base=state.base=Math.min(pw/w,ph/h,1);
  const ratio=state.zoom||base,iw=w*ratio,ih=h*ratio;
  const bound=(v,max)=>clamp(v,-Math.max(0,max),Math.max(0,max));
  state.x=bound(state.x,(iw-pw)/2);state.y=bound(state.y,(ih-ph)/2);
  Object.assign(plane.style,{width:iw+'px',height:ih+'px',left:(pw-iw)/2+state.x+'px',top:(ph-ih)/2+state.y+'px'});
  port.classList.toggle('movable',iw>pw+1||ih>ph+1);
  const actual=$('[data-vx=actual]');
  if(actual){
   actual.textContent=Math.round(100*ratio)+'%';
   actual.title='Исходный размер · 1';actual.setAttribute('aria-label','Масштаб '+actual.textContent+'. Показать исходный размер');
   $('[data-vx=minus]').disabled=ratio<=Math.min(.12,base)+.0001;
   $('[data-vx=plus]').disabled=ratio>=6;
   $('[data-vx=fit]').setAttribute('aria-pressed',String(state.zoom==null));
  }
  film();
 }
 function scale(target,e){
  if(state.f.type)return;
  const s=state,port=$('.vx-viewport'),old=s.zoom||s.base;
  if(target===null){s.x=s.y=0;s.zoom=null}
  else{
   const ratio=clamp(target,Math.min(.12,s.base),6),r=port.getBoundingClientRect();
   const x=e?(e.clientX-r.left-r.width/2)*port.clientWidth/r.width:0,y=e?(e.clientY-r.top-r.height/2)*port.clientHeight/r.height:0;
   s.x=x-(x-s.x)*ratio/old;s.y=y-(y-s.y)*ratio/old;s.zoom=ratio;
  }
  setLayout();
 }
 function mountViewport(){
  const port=$('.vx-viewport');
  setLayout();observer=new ResizeObserver(setLayout);observer.observe(port);
  if($('.vx-film'))observer.observe($('.vx-film'));
  if(state.f.type)return;
  port.addEventListener('wheel',e=>{e.preventDefault();const current=state.zoom||state.base;
   scale(current*Math.exp(-clamp(e.deltaY*(e.deltaMode===1?16:1),-125,125)*.0023),e)},{passive:false});
  port.ondblclick=e=>{if(!state.editor)scale(Math.abs((state.zoom||state.base)-1)<.005?null:1,e)};
  port.addEventListener('pointerdown',e=>{
   if(e.button!==1&&(e.button!==0||state.editor&&!state.editor.canPan()))return;
   if(!port.classList.contains('movable'))return;
   e.preventDefault();e.stopPropagation();port.setPointerCapture(e.pointerId);
   state.pan={id:e.pointerId,x:e.clientX,y:e.clientY,left:state.x,top:state.y};port.classList.add('panning');
  },true);
  port.onpointermove=e=>{
   const p=state.pan;if(p?.id!==e.pointerId)return;
   state.x=p.left+(e.clientX-p.x)/frameRatio;state.y=p.top+(e.clientY-p.y)/frameRatio;setLayout();
  };
  port.onlostpointercapture=e=>{if(e.pointerId===state.pan?.id){state.pan=null;port.classList.remove('panning')}};
 }

 function mountPlayer(){
  const el=$('.vx-asset video'),range=$('.vx-transport input'),b=$('[data-vx=play]'),audio=$('[data-vx=volume]');
  const v=state.video={now:0,playing:false,length:0};
  const paint=()=>{
   if(state?.video!==v)return;
   v.now=el.currentTime*1000;v.length=Number.isFinite(el.duration)?el.duration*1000:0;
   v.playing=!el.paused&&!el.ended;
   b.innerHTML=v.playing?pause:play;b.title=v.playing?'Пауза · Пробел':'Воспроизвести · Пробел';b.setAttribute('aria-label',b.title);
   const ratio=v.length?v.now/v.length:0;
   range.value=Math.round(ratio*1000);range.style.setProperty('--vx-pos',100*ratio+'%');
   $('.vx-transport output').textContent=clock(v.now);
   $('.vx-transport time').textContent=clock(v.length);
   range.setAttribute('aria-valuetext',clock(v.now)+' из '+clock(v.length));
   audio.innerHTML=glyph(el.muted?'muted':'audio');
   audio.title=el.muted?'Включить звук':'Отключить звук';audio.setAttribute('aria-label',audio.title);
  };
  el.onloadedmetadata=()=>{if(state?.video!==v)return;state.dimensions=[el.videoWidth,el.videoHeight];setLayout();paint()};
  el.onplay=el.onpause=el.ontimeupdate=el.ondurationchange=el.onvolumechange=paint;
  el.onerror=()=>{if(state?.video!==v||!el.hasAttribute('src'))return;
   message('Этот кодек недоступен. Откройте запись в проигрывателе Windows.');b.disabled=true;range.disabled=true};
  v.toggle=on=>{if(on)el.play().catch(e=>{if(e.name!=='AbortError')paint()});else el.pause()};
  v.seek=ms=>{if(v.length)el.currentTime=clamp(ms/1000,0,el.duration)};
  v.volume=()=>{el.muted=!el.muted};
  range.oninput=()=>v.seek(Number(range.value)*v.length/1000);
  $('.vx-viewport').onclick=()=>v.toggle(!v.playing);
  paint();v.toggle(true);
 }

 function compare(pair,standalone){
  clean();state.mode='compare';
  const root=$('.viewer-dialog');root.dataset.mode='compare';root.dataset.media='image';
  state.editor=deskPages.compare(root,pair,{button,src,dimensions,expand,back(){
   if(standalone){quit();return}
   present();$('[data-vx=compare]')?.focus({preventScroll:true});
  }});
  if(state.expand){const b=$('[data-vx=expand]');b.innerHTML=glyph('fit');b.title='Вернуть размер окна';b.setAttribute('aria-label',b.title)}
  root.focus({preventScroll:true});
 }

 function edit(tool){
  const f=state.f;if(f.type||!deskPages.markup)return;
  clean();state.mode='edit';state.zoom=null;state.x=state.y=0;
  const root=$('.viewer-dialog');root.dataset.mode='edit';root.dataset.media='image';
  state.editor=deskPages.markup(root,f,{button,zoomBar,dimensions,src,message,capture:null,save:saveCopy,cancel:cancelEdit,expand,quit});
  if(tool==='measure')state.editor.action({dataset:{vx:'tool',tool}});
  mountViewport();root.focus({preventScroll:true});
 }
 function cancelEdit(force=false){
  if(state.saving)return;
  const e=state.editor;
  if(!force&&e?.changed()){e.ask();return}

  if(state.options.edit||state.clipExpired){quit();return}
  present();$('[data-vx=edit]')?.focus({preventScroll:true});
 }
 function saveCopy(data,w,h){
  if(state.saving)return;
  if(data.length>44*1024*1024||data.length<32){message('Слишком большой снимок. Используйте классический редактор.');return}
  state.saving=true;
  message('Сохранение копии…');
  nativeApp.send('save',{id:state.f.id,png:data});
 }
 function saved(name){
  if(!state?.saving)return;
  state.newName=name;filesChanged(files);
 }
 function saveFailed(){if(state){state.saving=false;message('Не удалось сохранить копию. Проверьте доступ к папке.')}}
 function filesChanged(list){
  if(!state)return;
  state.changed=true;
  if(!state.newName)return;
  const file=list.find(f=>f.name===state.newName&&f.album===state.f.album);
  if(!file)return;
  const originals=nativeApp.disk('originals')||{};
  file.originalId=originals[file.id]=state.f.id;nativeApp.disk('originals',originals);
  last=state.f=file;state.saving=false;state.newName=null;state.options.edit=false;
  state.list=[file,...state.list.filter(x=>x.id!==file.id)];state.index=0;
  present();$('.viewer-dialog').focus({preventScroll:true});message('Копия сохранена. Оригинал не изменён.');
 }

 function action(b,e){
  if(!active())return;
  const d=b.dataset,id=d.vx;
  if(state.editor&&state.editor.action(b,e))return;
  if(!state.editor&&extraCommand(id,d))return;
  switch(id){
   case 'prev':jump(state.index-1);break;
   case 'next':jump(state.index+1);break;
   case 'jump':jump(+d.index);break;
   case 'close':quit();break;
   case 'discard':cancelEdit(true);break;
   case 'star':setStar();break;
   case 'expand':expand();break;
   case 'compare':{
    const original=matchOriginal(state.f);
    if(original)compare([original,state.f],false);break;
   }
   case 'edit':edit();break;
   case 'text':nativeApp.file('ocr',state.f);break;
   case 'export':nativeApp.file('saveAs',state.f);break;
   case 'copy':copy();break;
   case 'reveal':nativeApp.file('reveal',state.f);break;
   case 'native':nativeApp.file('editor',state.f);break;
   case 'system':nativeApp.file('open',state.f);break;
   case 'trim':startTrim();break;
   case 'sample-cut':state.video?.trim?.sample();break;
   case 'undo-cut':leaveTrim();break;
   case 'save-cut':state.video?.trim?.save();break;
   case 'volume':state.video?.volume();break;
   case 'play':state.video.toggle(!state.video.playing);break;
   case 'minus':scale((state.zoom||state.base)/1.25);break;
   case 'plus':scale((state.zoom||state.base)*1.25);break;
   case 'actual':scale(1);break;
   case 'fit':scale(null);break;
  }
 }
 function keys(e){
  if(!active())return false;
  if(state.sheet)return popupKey(e);
  if(state.editor){
   const handled=state.editor.keys(e);
   if(handled!==undefined)return handled;
  }
  const k=e.key,field=e.target.matches('input,textarea,select');
  if(k==='Escape'){close();return true}
  if(field||k==='Tab'||e.metaKey||e.altKey)return false;
  if(!state.editor){
   if(e.ctrlKey&&k==='Enter'&&!state.f.clipOnly){if(!e.repeat)nativeApp.file('reveal',state.f);return true}
   if(!e.ctrlKey&&!e.shiftKey&&e.code==='KeyP'&&!state.f.type){if(!e.repeat)nativeApp.file('float',state.f);return true}
   if(e.ctrlKey&&e.code==='KeyO'&&!state.f.clipOnly){if(!e.repeat)nativeApp.file('open',state.f);return true}
   if(e.ctrlKey&&e.code==='KeyC'&&!state.f.type){copy();return true}
   if(e.ctrlKey&&e.code==='KeyS'&&state.f.clipOnly){if(!e.repeat)nativeApp.file('saveAs',state.f);return true}
   if(e.ctrlKey&&e.code==='KeyT'&&!state.f.type){if(!e.repeat)nativeApp.file('ocr',state.f);return true}
   if(e.ctrlKey)return false;
   if(state.video?.trim&&['ArrowRight','ArrowLeft','End','Home'].includes(k))return false;
   if(k==='ArrowRight'||k==='ArrowLeft'){
    if(state.video&&e.shiftKey)state.video.seek(state.video.now+(k==='ArrowRight'?5000:-5000));
    else jump(state.index+(k==='ArrowRight'?1:-1));return true;
   }
   if(k==='Home'||k==='End'){jump(k==='Home'?0:state.list.length-1);return true}
   if(k===' '&&state.video&&!e.target.matches('button')){state.video.toggle(!state.video.playing);return true}
   if(e.code==='KeyE'&&!state.f.type&&!e.repeat){edit();return true}
   if(e.code==='KeyF'&&!e.repeat){expand();return true}
  }
  if(!state.f.type&&!e.ctrlKey&&['+','=','-','0','1'].includes(k)){
   action({dataset:{vx:({'0':'fit','1':'actual','-':'minus'})[k]||'plus'}});return true;
  }
  return false;
 }
 function dropClip(id){
  if(!state)return;
  state.changed=true;
  if(state.f.id===id){
   if(state.mode==='edit'&&state.f.clipOnly){state.clipExpired=true;message('Буфер изменился. Черновик разметки остался открыт.');return}
   quit();return
  }
  if(!state.list.some(f=>f.id===id))return;
  state.list=state.list.filter(f=>f.id!==id);state.index=state.list.findIndex(f=>f.id===state.f.id);
  if(state.mode==='view'){film();$('.vx-index').textContent=(state.index+1)+' из '+state.list.length.toLocaleString('ru-RU')}
 }
 function exported(name){
  if(!state?.saving)return;
  state.saving=false;
  if(name){state.saved='Сохранено · '+name;quit()}else message('Сохранение отменено');
 }
 return {open,active,close,exported,deliver:receive,action,keys,filesChanged,saved,saveFailed,message,dropClip};
})();
