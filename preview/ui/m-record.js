
(()=>{
 const {register,group,control,pick,heading,draw,go}=deskPages;
 const defaults=()=>({kind:'mp4',source:'region',monitor:0,delay:0,pointer:0,clicks:false,mic:false,audio:false,shade:true,outline:true,
  mp4:{preset:1,fps:30,width:1600,quality:23,rate:0,codec:'H.264'},gif:{preset:1,fps:12,width:800,colors:128}});
 const model=defaults(),clips=[];
 photos.mountains=illustrationURL;
 let box=[.19,.18,.625,.625],phase='idle',dragging=null,liveResize=null;
 let chosenBox=false,shot=null,activeRec=null;
 const refreshPreview=()=>{chosenBox=false;shot=null;box=[.19,.18,.625,.625]};
 const clamp=(v,min,max)=>Math.max(min,Math.min(v,max));
 const gif=()=>model.kind==='gif',region=()=>model.source==='region',running=()=>phase!=='idle';
 const screen=()=>{const d=nativeScreens[model.monitor];return d?[d.width,d.height]:[1920,1080]};
 const photo=()=>shot?.key===nativeScreens[model.monitor]?.key?shot.url:photos.fjord;
 const fmt=()=>model.kind.toUpperCase(),spec=()=>model[model.kind];
 const cropSize=()=>screen().map((n,i)=>Math.round(n*box[i+2]/2)*2),size=()=>region()?cropSize():screen();
 function duration(seconds){
  const t=Math.floor(seconds),h=Math.floor(t/3600);
  return (h?String(h).padStart(2,'0')+':':'')+String(Math.floor(t/60)%60).padStart(2,'0')+':'+String(t%60).padStart(2,'0');
 }

 const resolution=()=>{
  const [w,h]=size(),scale=spec().width?Math.min(1,spec().width/w):1;
  return Math.round(w*scale/2)*2+' × '+Math.round(h*scale/2)*2;
 };
 const hot=()=>region()?nativeApp.shortcut(gif()?4:3):'';

 const presets={
  mp4:[['Экономный',15,960,27],['Баланс',30,1600,23],['Высокое',60,0,16]],
  gif:[['Экономный',8,480,64],['Баланс',12,800,128],['Высокое',20,1280,256]]
 };
 const rateLabel=()=>model.mp4.rate?model.mp4.rate+' Мбит/с':'CRF '+model.mp4.quality;
 const manual={mp4:{},gif:{}};
 const quality=()=>!gif()&&model.mp4.rate?3:spec().preset;
 const pointerOn=()=>model.pointer===0?includeCursor:model.pointer===1;
 function loadCustom(num,disk){
  const bits=Number(disk('mp4-rate'));
  manual.mp4={fps:num('CustomMP4Fps',30),width:num('CustomMP4Width'),quality:num('CustomMP4Crf',20),rate:[2,5,10,20,40].includes(bits)?bits:0};
  manual.gif={fps:num('CustomGIFFps',12),width:num('CustomGIFWidth'),colors:num('CustomGIFColors',256)};
  for(const kind of ['mp4','gif'])if(model[kind].preset===3||model[kind].rate)rememberCustom(kind);
 }
 function rememberCustom(kind){
  const s=model[kind];s.preset=3;
  manual[kind]={fps:s.fps,width:s.width,...(kind==='gif'?{colors:s.colors}:{quality:s.quality,rate:s.rate})};
  if(kind==='mp4')nativeApp.disk('mp4-rate',s.rate);
 }
 function setQuality(index){
  if(quality()===3)rememberCustom(model.kind);
  if(index===3)Object.assign(spec(),manual[model.kind]);
  else{
   const [,fps,width,q]=presets[model.kind][index];
   if(!gif())model.mp4.rate=0;
   Object.assign(spec(),{fps,width,[gif()?'colors':'quality']:q});
  }
  spec().preset=index;
 }
 const profileRows=()=>{
  const m=manual[model.kind];
  return [...presets[model.kind],['Свой',m.fps,m.width,gif()?m.colors:m.quality]];
 };
 const choices=()=>({
  delay:['Задержка',[[0,'Без задержки'],[1,'Через 1 с'],[2,'Через 2 с'],[3,'Через 3 с'],[5,'Через 5 с'],[10,'Через 10 с']],model.delay],
  monitor:['Экран для записи',displays.map(([n,r],i)=>[i,n,r]),model.monitor],
  quality:['Качество',profileRows().map(([title,fps,width,q],i)=>[i,title,fps+' кадров/с · '+(width?'до '+width+' пкс':'исходная ширина')+' · '+(gif()?q+' цветов':i===3&&manual.mp4.rate?manual.mp4.rate+' Мбит/с':'CRF '+q)]),quality()],
  fps:['Частота кадров',(gif()?[5,8,10,12,15,20,25,30]:[15,24,25,30,50,60]).map(n=>[n,n+' кадров/с']),spec().fps],
  width:['Максимальная ширина',(gif()?[0,320,480,640,800,960,1280,1920]:[0,640,854,960,1280,1600,1920,2560]).map(n=>[n,n?'До '+n+' пкс':'Исходная']),spec().width]
 });
 function showMenu(b){
  const k=b.dataset.recMenu,[title,opts,value]=choices()[k];
  const rows=opts.map(([id,text,sub])=>`<button data-rec-choice="${k}" data-value="${id}" class="rec-choice ${id===value?'tinted':''}" aria-checked="${id===value}"><span>${esc(text)}${sub?'<small>'+esc(sub)+'</small>':''}</span>${id===value?glyph('check'):''}</button>`).join('');
  menu(b,rows,title);
  for(const option of all('.rec-choice'))option.setAttribute('role','menuitemradio');
 }
 function choose(b){
  const k=b.dataset.recChoice,value=+b.dataset.value;
  if(k==='quality')setQuality(value);
  else if(k==='delay'||k==='monitor')model[k]=value;
  else{spec()[k]=value;rememberCustom(model.kind)}
  if(k==='monitor')refreshPreview();
  hide(false);draw('[data-rec-menu="'+k+'"]');
 }
 function field(key){
  const [title,values,cur]=choices()[key];const label=key==='quality'&&!gif()&&model.mp4.rate?rateLabel():values.find(v=>v[0]===cur)?.[1]||(key==='quality'&&!gif()?rateLabel():'Вручную');
  return `<button data-rec-menu="${key}" aria-haspopup="menu" aria-expanded="false"><span><small>${title}</small><b>${label}</b></span>${down}</button>`;
 }
 // During a recording the selectable source and codec become an output summary.
 // All controls left on screen are actionable in this phase.
 const pauseSymbol='<svg viewBox="0 0 16 16" fill="currentColor" aria-hidden="true"><rect x="3" y="2.5" width="3.4" height="11" rx="1"/><rect x="9.6" y="2.5" width="3.4" height="11" rx="1"/></svg>';
 const playSymbol='<svg viewBox="0 0 16 16" fill="currentColor" aria-hidden="true"><path d="M3.5 2.4Q3.5 1.5 4.6 2L14 7.5Q14.7 8 14 8.5L4.6 14Q3.5 14.6 3.5 13.6Z"/></svg>';
 const pauseLabel=()=>phase==='paused'?playSymbol+'Продолжить':pauseSymbol+'Пауза';
 function live(){
  const r=activeRec,wait=phase==='waiting'||phase==='pick',saving=phase==='saving';
  const status={pick:'Выберите область на экране',waiting:'До начала записи',running:'Идёт запись',paused:'На паузе',saving:'Сохранение записи…'}[phase];
  return `<div class="page-scroll scroll"><div class="page-width rec-page" data-status="${phase}">
   ${heading('Запись экрана')}
   <section class="page-surface rec-live native-live">
    <div class="live-console">
      <div class="live-time">
       <span class="live-status" role="status"><i></i><b>${status}</b></span>
       <output class="elapsed" role="timer" aria-live="off">${duration(wait?+r.delay:r.seconds)}</output>
       <span class="live-spec">${r.gif?'GIF':'MP4'} ${+r.width>0?' · '+r.width+' × '+r.height:''}</span>
      </div>
      ${saving?'':`<div class="live-controls">
       ${wait||r.gif?'':`<button class="pcmd" data-rec="pause" ${r.busy?'disabled':''} title="Пауза и продолжение · Ctrl + Shift + F9">${pauseLabel()}</button>`}
       <button class="pcmd primary rec-main" data-rec="run"><i></i>${wait?'Отменить':'Завершить'}</button>
      </div>`}
    </div>
    <div class="live-tools">
     <button class="pcmd" data-system="min">${glyph('min')}Свернуть окно</button>
     ${wait||saving?'':`<button class="pcmd plain" data-rec="discard">${icon('delete')}Отменить запись</button>`}
    </div>
   </section></div></div>`;
 }
 const pause=()=>{if(!activeRec?.gif)nativeApp.send('pause')};
 const discard=()=>nativeApp.send('discard');
 function nativeState(data){
  const prev=phase,old=activeRec;activeRec=data;
  phase=data.state<0?'idle':data.state===0?'pick':data.state===1?'waiting':data.state===3?'saving':data.paused?'paused':'running';
  if(deskPages.current()!=='record')return;
  if(phase!==prev||old?.busy!==data.busy||old?.width!==data.width||old?.height!==data.height||old?.gif!==data.gif)draw();
  else if($('.elapsed'))$('.elapsed').textContent=duration(phase==='waiting'?+data.delay:data.seconds);
 }
 function preview(data){
  if(data.target!==nativeScreens[model.monitor]?.key||deskPages.current()!=='record')return;
  shot={key:data.target,url:data.url};draw('[data-rec=preview]');
 }

 function html(){
  if(running())return live();
  const header=`<div class="rec-top"><button class="pcmd plain" data-rec-menu="delay" aria-haspopup="menu" aria-expanded="false">${icon('clock')}${model.delay?'Через '+model.delay+' с':'Без задержки'}${down}</button>
   ${group('Формат записи',[['mp4',icon('record')+'MP4'],['gif',icon('record-gif')+'GIF']],model.kind,'rec-kind')}</div>`;
  const clip=clips.find(f=>f.type===model.kind);
  const screenName='Монитор '+(model.monitor+1);
  return `<div class="page-scroll scroll"><div class="page-width rec-page" data-status="${phase}">
   ${heading('Запись экрана',header)}<div class="movie-banner">${movieTools.entry()}</div>
   <section class="page-surface rec-studio">
    <div class="rec-top-grid">
     <div class="rec-art ${screen()[1]>screen()[0]?'vertical':''}">
      <div class="rec-monitor" data-area="${region()}" aria-label="Схема экрана. ${region()?'Проведите мышью для выделения. Стрелки перемещают рамку, Shift со стрелками меняет размер.':''}" ${region()?'tabindex="0" role="group"':''}>
       <img alt="" draggable="false" src="${photo()}">
       ${region()?`<div class="rec-box ${model.shade?'':'no-shade'}"><i data-corner="nw"></i><i data-corner="ne"></i><i data-corner="sw"></i><i data-corner="se"></i><span class="rec-dim"></span></div>`:''}
       ${pointerOn()||model.clicks?`<div class="rec-cursor ${pointerOn()?'':'ring-only'} ${model.clicks?'has-click':''}"><svg viewBox="0 0 24 27"><path fill="white" stroke="#121629" stroke-width="1.4" stroke-linejoin="round" d="M2 2L22 16L13 17L8 25Z"/></svg></div>`:''}
      </div>
      <button class="rec-display rec-refresh" data-rec="preview" title="Скрыть Preview и показать разовый снимок выбранного экрана">${icon('refresh')}${shot?'Обновить':'Показать экран'}</button>
      ${chosenBox&&region()?'<button class="rec-display rec-reset" data-rec="reset-box">Сбросить рамку</button>':''}
      <span class="rec-output" aria-label="Размер записи после уменьшения" hidden></span>
      <button class="rec-display" data-rec-menu="monitor" aria-haspopup="menu" aria-label="Экран для записи. ${screenName}" aria-expanded="false">${screenName}${down}</button>
     </div>
     <div class="rec-side">
      <div class="rec-sources" role="radiogroup" aria-label="Что записать">
       ${[['region','Область','region','<span class="rec-size">'+(chosenBox?cropSize().join(' × '):'Выделить на экране')+'</span>'],['monitor','Весь монитор','capture-monitor',screen().join(' × ')]].map(([id,label,ic,sub])=>`<button data-rec-source="${id}" role="radio" tabindex="${id===model.source?0:-1}" aria-checked="${id===model.source}">${icon(ic)}<span><b>${label}</b><small>${sub}</small></span><i></i></button>`).join('')}
      </div>
      <div class="rec-launch">
       <button class="pcmd primary rec-main" data-rec="run"><i></i>${region()&&!chosenBox?'Выделить область':gif()?'Записать GIF':'Начать запись'}</button>
       ${region()?hot():''}
      </div>
     </div>
    </div>
    <div class="rec-strip">${field('quality')+field('width')+field('fps')}<button data-page="video">${icon('settings')}Видео и GIF ${glyph('right')}</button></div>
   </section>
   <section class="rec-toggles ${gif()?'silent':''}" aria-label="Звук и указатель">
    ${gif()?'':control('mic','Микрофон',model.mic,'','rec-flag')+control('audio','Системный звук',model.audio,'','rec-flag')}
    ${control('cursor','Курсор в кадре',pointerOn(),model.pointer===0?'Как на снимках':'','rec-flag')}
    ${control('clicks','Подсветка кликов',model.clicks,'','rec-flag')}
    ${gif()?'<span class="rec-silent-note">GIF записывается без звука</span>':''}
   </section>
   ${clip?`<div class="rec-history">
    <div class="bar-header"><h2>${gif()?'Последний GIF':'Последняя запись'}</h2><button class="plain-link" data-rec="all">Все записи ${glyph('right')}</button></div>
    <div class="rec-clip"><button class="rec-open" data-rec="play" aria-label="Открыть ${name(clip)}"><span class="rec-poster"><img src="${clip.thumb||clip.src}" alt=""><span>${clip.duration}</span></span><span class="rec-name"><b class="trim">${name(clip)}</b><small>${clip.res} · ${clip.size} · ${clip.time}</small></span></button>${space}<button class="pcmd" data-rec="clip">${icon('recent')}В галерее</button><button class="pcmd square" data-rec="favorite" aria-label="${stars.has(clip.id)?'Убрать из избранного':'В избранное'}" aria-pressed="${stars.has(clip.id)}">${icon(stars.has(clip.id)?'star-filled':'star')}</button></div>
   </div>`:''}
   </div></div>`;
 }

 function position(){
  const el=$('.rec-box'),dim=$('.rec-dim');
  if(el){['left','top','width','height'].forEach((n,i)=>el.style[n]=box[i]*100+'%')}
  if(dim)dim.textContent=size().join(' × ');
  const output=$('.rec-output');
  if(output){
   const res=resolution();
   output.textContent=fmt()+' · '+res;
   output.hidden=region()&&!chosenBox||res===size().join(' × ');
  }
  if($('.rec-size'))$('.rec-size').textContent=chosenBox?cropSize().join(' × '):'Выделить на экране';
  if(region()&&$('.rec-main'))$('.rec-main').innerHTML='<i></i>'+(chosenBox?(gif()?'Записать GIF':'Начать запись'):'Выделить область');
  if($('.rec-monitor'))$('.rec-monitor').dataset.chosen=chosenBox;
  const cur=$('.rec-cursor');
  if(cur){cur.style.left=(region()?box[0]+box[2]-.005:.69)*100+'%';cur.style.top=(region()?box[1]+box[3]-.005:.62)*100+'%'}
 }
 function mount(){
  liveResize?.disconnect();liveResize=null;
  if(running())return;
  const view=$('.rec-monitor');
  const resize=()=>{
   const parent=view.parentNode,[w,h]=screen(),s=Math.min(parent.clientWidth/w,parent.clientHeight/h);
   view.style.width=Math.floor(w*s)+'px';view.style.height=Math.floor(h*s)+'px';position();
  };
  liveResize=new ResizeObserver(resize);liveResize.observe(view.parentNode);resize();
  if(!region())return;
  const xy=e=>{const r=view.getBoundingClientRect();return [clamp((e.clientX-r.left)/r.width,0,1),clamp((e.clientY-r.top)/r.height,0,1)]};
  view.onpointerdown=e=>{
   if(e.button!==0||!e.isPrimary)return;
   const corner=e.target.dataset.corner,inside=e.target.closest('.rec-box'),[x,y]=xy(e);
   const [l,t,w,h]=box;
   dragging={id:e.pointerId,move:inside&&!corner,orig:[...box],x:corner?l+(corner.endsWith('w')?w:0):x,y:corner?t+(corner.startsWith('n')?h:0):y};
   view.setPointerCapture(e.pointerId);view.focus({preventScroll:true});
  };
  view.onpointermove=e=>{
   if(!dragging||dragging.id!==e.pointerId)return;
   const [x,y]=xy(e),{x:s,y:t,orig:[l,u,w,h],move}=dragging;
   if(move)box=[clamp(l+x-s,0,1-w),clamp(u+y-t,0,1-h),w,h];
   else if(Math.abs(x-s)>.09&&Math.abs(y-t)>.12)box=[Math.min(x,s),Math.min(y,t),Math.abs(x-s),Math.abs(y-t)];
   if(box.some((v,i)=>v!==dragging.orig[i]))chosenBox=true;
   position();
  };
  view.onlostpointercapture=()=>{dragging=null;if(chosenBox&&!$('[data-rec=reset-box]'))draw('.rec-monitor')};
  view.ondblclick=()=>{refreshPreview();draw('.rec-monitor')};
 }
 function start(){
  nativeApp.persist();
  const target=region()&&!chosenBox?'':nativeScreens[model.monitor]?.key;
  if(target===undefined){notify('Выберите доступный монитор.');return}
  shot=null;
  nativeApp.send('run',{action:gif()?113:112,target,box:region()&&chosenBox?box.join(','):''});
 }
 function stop(keep){nativeApp.send(keep&&phase!=='waiting'&&phase!=='pick'?'stop':'discard')}

 function action(b){
  const d=b.dataset;
  if(d.rec==='preview'){nativeApp.send('snapshot',{target:nativeScreens[model.monitor]?.key});return true}
  if(d.rec==='reset-box'){chosenBox=false;box=[.19,.18,.625,.625];draw('.rec-monitor');return true}
  if(d.recMenu){showMenu(b)}
  else if(d.recChoice){choose(b)}
  else if(d.recKind){model.kind=d.recKind;draw('[data-rec-kind="'+model.kind+'"]')}
  else if(d.recSource){model.source=d.recSource;draw('[data-rec-source="'+model.source+'"]')}
  else if(d.rec==='pause')pause();
  else if(d.rec==='discard')discard();

  else if(d.recFlag==='cursor'){model.pointer=pointerOn()?2:1;draw('[data-rec-flag=cursor]')}
  else if(d.recFlag&&running()){
   model[d.recFlag]=!model[d.recFlag];
   b.setAttribute('aria-checked',String(model[d.recFlag]));
  }
  else if(d.recFlag){model[d.recFlag]=!model[d.recFlag];draw('[data-rec-flag="'+d.recFlag+'"]')}
  else if(d.rec==='run')running()?stop(true):start();
  else if(['clip','play','all'].includes(d.rec)){
   const clip=clips.find(f=>f.type===model.kind);
   if(d.rec==='play'){deskPages.viewer.open(clip,clips);return true}
   go('gallery');
   if(d.rec==='all')deskPages.get('gallery').filter('recordings');
   else deskPages.get('gallery').showFile(clip.id);
  }
  else if(d.rec==='favorite'){
   const f=clips.find(f=>f.type===model.kind);stars.has(f.id)?stars.delete(f.id):stars.add(f.id);draw('[data-rec=favorite]');
  }
  else if(d.rec==='leave'){const id=d.next;hide(false);stop(true);go(id)}
  else return false;
  return true;
 }
 function beforeLeave(){return false}
 function keys(e){
  if(running()&&!e.ctrlKey&&!e.metaKey&&!e.altKey){
   if(e.key==='Escape'){if(!e.repeat)discard();return true}
   if(e.target.matches('input,select,textarea'))return false;
   const focused=e.target.closest('button');
   if(focused&&!focused.matches('[data-rec=run],[data-rec=pause]'))return false;
   if(e.key===' '&&phase!=='waiting'){if(!e.repeat)pause();return true}
   if(e.key==='Enter'&&!focused?.matches('[data-rec=pause]')){if(!e.repeat)stop(true);return true}
  }
  if(e.target.closest('.rec-monitor')){
   if(e.key==='Escape'&&dragging){box=dragging.orig;dragging=null;position();return true}
   if(!e.key.startsWith('Arrow'))return false;
   const [w,h]=screen(),step=e.ctrlKey?20:2;
   const dx=step*(Number(e.key==='ArrowRight')-Number(e.key==='ArrowLeft'))/w,dy=step*(Number(e.key==='ArrowDown')-Number(e.key==='ArrowUp'))/h;
   if(e.shiftKey){box[2]=clamp(box[2]+dx,.09,1-box[0]);box[3]=clamp(box[3]+dy,.12,1-box[1])}
   else{box[0]=clamp(box[0]+dx,0,1-box[2]);box[1]=clamp(box[1]+dy,0,1-box[3])}
   chosenBox=true;position();if(!$('[data-rec=reset-box]'))draw('.rec-monitor');return true;
  }
  return false;
 }
 register('record',{html,mount,action,keys,clips,model,defaults,presets,quality,rateLabel,loadCustom,rememberCustom,setQuality,profileRows,pointerOn,beforeLeave,running,nativeState,preview,refreshPreview,
 leave(){shot=null;dragging=null;liveResize?.disconnect();liveResize=null},
 help:()=>[
    'Выберите MP4 или GIF. Выделите область на рабочем столе или заранее настройте рамку через «Показать экран». При переходе на другую страницу предпросмотр исчезает.',
    'Enter завершает запись. Ctrl + Shift + F9 приостанавливает и продолжает MP4. Esc отменяет отсчёт сразу, а после старта запрашивает подтверждение.'
  ]});
})();
