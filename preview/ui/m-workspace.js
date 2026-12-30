
// Shared application shell. The capture stage stays mounted, including any
// in-progress format adjustments and selections, when switching sections.
/*CODE_SAMPLES*/
deskPages=(()=>{
 const pages=new Map(),locations=new Map();
 const settings=['settings','regionSettings','after','binds','quality','look','storage','colors','video','about'];
 const idFor=(id)=>id==='settings'?'Общие':meta[id]?.[1]||'';
 const group=(label,options,selected,prop,extra='')=>`<div role="radiogroup" class="switch-group ${extra}" aria-label="${esc(label)}">${options.map(([id,text])=>`<button role="radio" aria-checked="${id===selected}" tabindex="${id===selected||id===options[0][0]&&!options.some(([key])=>key===selected)?0:-1}" data-${prop}="${esc(id)}">${text}</button>`).join('')}</div>`;
 const control=(id,label,checked,desc='',prop='control')=>`<button class="pref-toggle" role="switch" aria-checked="${!!checked}" data-${prop}="${id}"><span>${esc(label)}${desc?' <small>'+esc(desc)+'</small>':''}</span><i aria-hidden="true"></i></button>`;
 const heading=(label,end='')=>`<header class="page-title"><h1 tabindex="-1">${esc(label)}</h1>${end}</header>`;
 const pick=(id,values,value,label,prop='pick')=>`<label class="page-select"><select data-${prop}="${id}" aria-label="${esc(label)}">${values.map(([val,name])=>`<option value="${esc(val)}" ${String(val)===String(value)?'selected':''}>${esc(name)}</option>`).join('')}</select>${down}</label>`;
 const register=(id,config)=>pages.set(id,config);
 const here=()=>pages.get(current);
 const away=()=>current!=='label';
 const total=()=>files.length+(pages.get('record')?.clips.length||0);
 const recent=()=>[...allRecent(),...(pages.get('record')?.clips||[])].sort((a,b)=>(b.created||0)-(a.created||0)||(a.day||0)-(b.day||0)||b.time.localeCompare(a.time));
 let current='label',previous='label',paused=false,stale=false;
 const synonyms={record:'записать видео mp4 gif область экран',gallery:'история недавние избранное подборки сравнение',pipette:'взять выбрать цвет пикселя пипетка eyedropper color picker ctrl i',label:'снимок захват экрана',video:'качество видео частота кадров кодек микрофон звук',settings:'общие настройки',colors:'пипетка история последние цвета цвет формат копирования hex rgb hsl hdr'};
 const commands=()=>[...(away()?['label']:[]),'record','gallery','pipette','look',...settings.filter(id=>pages.has(id)&&!['look','quality'].includes(id))];
 const suggestions=()=>['label','record','gallery','pipette','look','format'].filter(id=>id!==current);
 const measure=document.createElement('canvas').getContext('2d');
 function finderText(field,which=paused?'label':current){
  const phrases=which==='look'?['Поиск по оформлению']:which==='gallery'?['Поиск в галерее']:['Поиск команд, настроек и файлов','Поиск команд и файлов','Поиск команд'];
  measure.font=getComputedStyle(field).font;
  const room=field.clientWidth-14;
  field.placeholder=phrases.find(t=>measure.measureText(i18n.t(t)).width<=room)||'Поиск';
  field.setAttribute('aria-label',phrases[0]);
 }
 const observeField=new ResizeObserver(([{target}])=>{
  if(target.isConnected)finderText(target,target.classList.contains('quickSearch')&&current==='gallery'?'label':undefined);
 });
 let watchedField;
 function syncFinderHint(which=paused?'label':current){
  const field=$('.header-input');if(!field||field.classList.contains('quickSearch'))return;
  const gallery=which==='gallery';
  if(field!==watchedField){observeField.disconnect();observeField.observe(field);watchedField=field}
  finderText(field,which);
  field.value=gallery?pages.get('gallery').query():'';
  field.setAttribute('aria-keyshortcuts',gallery?'Control+F':'Control+K');
  field.setAttribute('role',gallery?'searchbox':'combobox');
  if(gallery){field.removeAttribute('aria-autocomplete');field.removeAttribute('aria-expanded')}
  else{field.setAttribute('aria-autocomplete','list');field.setAttribute('aria-expanded','false')}
  const shortcut=field.parentNode.querySelector('.keys kbd:last-child');
  if(shortcut)shortcut.textContent=gallery?'F':'K';
 }
 function syncNav(){
  const rail=$('.rail');if(!rail)return;
  const which=paused?'label':current;
  const setting=settings.includes(which);
  const selected=setting&&(isSlim()||!expandedSettings||deskPages.nav.hidden(which))?'custom':which;
  for(const item of all('button[data-act]',rail)){
   const active=item.dataset.act===selected;
   item.classList.toggle('active',active);
   if(active)item.setAttribute('aria-current','page');else item.removeAttribute('aria-current');
  }
  syncFinderHint(which);
  const count=total(),badge=$('.rail .badge');
  if(badge){badge.textContent=count?count.toLocaleString('ru-RU'):'';badge.parentElement.title=count?'Галерея · '+count:'Галерея'}
  const on=$('.rail .navscroll .active');
  if(on&&on.offsetWidth&&!isSlim()){
   const box=on.parentNode,rect=on.getBoundingClientRect(),bounds=box.getBoundingClientRect();
   if(rect.top<bounds.top||rect.bottom>bounds.bottom)box.scrollTop=on.offsetTop-box.offsetTop-(box.clientHeight-on.offsetHeight)/2;
  }
 }
 function rail(open){
  expandedOver=false;expandedSettings=open;foldGroup=false;
  $('.rail').innerHTML=navItems();syncChrome();setRail();
 }
 function draw(refocus='',start=false){
  const mod=here(),panel=$('.work-page');if(!mod||!panel)return;
  const top=start?locations.get(current)||0:$('.page-scroll')?.scrollTop||0;
  const restoreMatch=!start&&deskPages.finder?.pendingFocus(panel);
  if(!start)mod.beforeDraw?.();
  panel.innerHTML=mod.html();
  mod.mount?.();
  if(current!=='gallery'&&$('.page-scroll'))$('.page-scroll').scrollTop=top;
  syncNav();
  if(restoreMatch)restoreMatch();else if(refocus)$(refocus)?.focus({preventScroll:true});
 }
 function go(id,{force=false,focus=true,remember=true}={}){
  if(selecting||busy||paused||(!pages.has(id)&&id!=='label'))return false;
  if(id===current){
   if(expandedOver){expandedOver=false;setRail()}
   if(away()&&focus)$('.page-title h1')?.focus({preventScroll:true});
   return true;
  }
  if(!force&&here()?.beforeLeave?.(id))return true;
  hide(false);hideContext();notice.hidden=true;
  const old=current;
  if(old==='label'&&beforeFormat)delete beforeFormat.returnPage;
  if(away()){
   locations.set(old,$('.page-scroll')?.scrollTop||0);
   here()?.leave?.();$('.work-page')?.remove();
  }
  if(remember){previous=old;deskPages.nav.visit(old,id)}
  current=id;app.dataset.screen=id;
  const capture=$('.h-scroll');capture.inert=away();
  document.title='ShareY · '+i18n.t(idFor(id));
  rail(settings.includes(id));
  if(away()){
   $('.stage').insertAdjacentHTML('beforeend','<section class="work-page" aria-label="'+esc(idFor(id))+'"></section>');
   here().enter?.(old);draw(focus?'.page-title h1':'',true);
  }else{
   if(stale){
    if(beforeFormat&&opts.dest!=='Только буфер')setView();
    else render();
    stale=false;syncNav();
   }
   if(beforeFormat)for(const n of all('.meter input'))updateMeter(n);
   if(focus)qbtn('label')?.focus({preventScroll:true});
  }
  return true;
 }
 function preview(on){
  paused=on;
  const panel=$('.work-page');
  if(on){
   if(!panel)return;
   hideContext();
   panel.hidden=true;app.dataset.screen='label';$('.h-scroll').inert=false;rail(false);
   app.inert=true;
   desk.insertAdjacentHTML('beforeend',`<div class="look-live" role="dialog" aria-modal="true" aria-label="Предпросмотр захвата"><div class="page-dialog live-tools">
    <button class="pcmd plain" data-look="back">${glyph('backNav')}Настройки <kbd>Esc</kbd></button>
    <button data-look="before" class="pcmd" aria-pressed="false" title="Удерживайте кнопку или пробел, чтобы увидеть исходное оформление">До <kbd>Пробел</kbd></button>
    <span></span><button class="pcmd plain" data-look="cancel">Отмена</button>
    <button class="pcmd primary" data-look="save">Готово</button>
   </div></div>`);
   $('.look-live [data-look=before]').focus({preventScroll:true});
  }else{
   $('.look-live')?.remove();app.inert=false;
   panel.hidden=false;app.dataset.screen=current;$('.h-scroll').inert=true;rail(true);
   $('[data-look=preview]')?.focus({preventScroll:true});
  }
 }
 function route(id,b){
  if(paused)return true;
  if(id==='pipette'){
   if(expandedOver){expandedOver=false;setRail()}
   deskPages.picker.start();return true;
  }
  if(here()?.routeAction?.(id,b))return true;
  if(pages.has(id)||id==='label'&&away())return go(id);
  if(id==='folder'){nativeApp.send('run',{action:104});return true}
  if(id==='quality'){
   if(opts.dest==='Только буфер'){notify('В режиме «Только буфер» формат файла недоступен.');return true}
   const returnPage=b?.matches('.config-nav[data-page=quality]')?current:null;
   if(away()){go('label');if(away())return true}
   if(expandedOver){expandedOver=false;setRail()}
   if(!beforeFormat)formatSheet(qbtn('format'));
   else drawerScroll(true,false);
   if(beforeFormat&&returnPage)beforeFormat.returnPage=returnPage;
   return true;
  }
  if(id==='custom'||id==='fold'||id==='railGroup')return false;
  if(id==='search'){searchCommands();return true}
  if(away()){
   if(settings.includes(id)){nativeApp.classic(7);return true}
   go('label');
   if(away())return true;
   dispatch(id,qbtn(id)||qbtn('custom'));return true;
  }
  return false;
 }
 function openFile(id){
  if(clip?.id===id){deskPages.viewer.open(clip,allRecent());return true}
  if(!files.some(f=>f.id===id)&&recent().some(f=>f.id===id&&!f.clipOnly)){
   go('gallery');if(current==='gallery')here().showFile(id);return true;
  }
  if(current==='gallery'){here().showFile(id);return true}
  if(away())go('label');
  return away();
 }
 function action(b,e){
  if(deskPages.viewer?.active()){deskPages.viewer.action(b,e);return true}
  if(deskPages.finder?.action(b))return true;
  if(b.dataset.page){if(layer.contains(b))hide(false);route(b.dataset.page,b);return true}
  return here()?.action?.(b,e)||false;
 }
 function keys(e){
  const k=e.key;
  if(paused)return lookPanel.previewKeys(e);
  if(expandedOver&&k==='Escape'){expandedOver=false;setRail();refocusRail('fold');e.preventDefault();return true}
  if(deskPages.nav.keys(e)){e.preventDefault();return true}
  if(here()?.keys?.(e)){e.preventDefault();return true}
  const radio=e.target.closest('[role=radio]');
  if(away()&&radio&&['ArrowLeft','ArrowRight','ArrowUp','ArrowDown','Home','End'].includes(k)){
   const group=radio.closest('[role=radiogroup]'),items=all('[role=radio]:enabled',group);
   const selected=items.indexOf(radio);
   const cols=getComputedStyle(group).display==='grid'?getComputedStyle(group).gridTemplateColumns.split(' ').length:1;
   const len=items.length,steps={ArrowUp:-cols,ArrowDown:cols,ArrowLeft:-1,ArrowRight:1};
   const idx=k==='Home'?0:k==='End'?len-1:(selected+steps[k]+len)%len;
   const item=items[idx];
   if(item){item.focus({preventScroll:true});item.click();if(item.isConnected)item.scrollIntoView({block:'nearest'})}
   e.preventDefault();return true;
  }
  return false;
 }
 function help(){
  if(paused)return;
  const text=here()?.help?.()||'Дополнительные инструменты доступны в классическом окне Preview.';
  const lines=Array.isArray(text)?text:[text];
  dialog(idFor(current),lines.map(line=>'<p>'+esc(line)+'</p>').join(''),'page-dialog section-help');
 }
 function init(){
  app.dataset.screen='label';
  // A direct link opens the requested section. It does not change preferences.
  const target=location.hash.slice(1);
  if(pages.has(target))go(target,{focus:false});
  syncNav();
 }
 return {register,group,control,pick,heading,draw,go,preview,route,action,keys,help,init,syncNav,syncFinderHint,finderText,away,recent,openFile,total,commands,suggestions,synonyms,
  captureDirty:()=>{stale=true},layerKeys:e=>deskPages.viewer?.active()?deskPages.viewer.keys(e):deskPages.nav.keys(e)||here()?.layerKeys?.(e)||false,current:()=>current,previous:()=>previous,paused:()=>paused,get:id=>pages.get(id)};
})();
