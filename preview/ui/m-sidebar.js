// The workspace owns navigation. Invoking an action never adds a page.
deskPages.nav=(()=>{
 const base={main:['label','record','gallery','pipette'],prefs:['settings','regionSettings','after','binds','quality','look','storage','colors','video','about','classic']};
 const label=id=>({settings:'Общие',label:'Захват',record:'Запись экрана',gallery:'Галерея',pipette:'Пипетка',classic:'Классическое окно'})[id]||meta[id]?.[1]||id;
 const moveOnly=new Set(['pipette','quality','classic']);
 const sanitize=raw=>{
  const one={dense:raw?.dense===true,hidden:[]};
  for(const k of Object.keys(base)){
   const ids=Array.isArray(raw?.[k])?raw[k]:[];
   one[k]=[...new Set([...ids.filter(id=>base[k].includes(id)),...base[k]])];
   if(Array.isArray(raw?.hidden))one.hidden.push(...base[k].filter(id=>id!=='settings'&&raw.hidden.includes(id)));
  }
  return one;
 };
 let saved=sanitize(),draft,group='main',from=[],to=[],jump=null;
 const list=k=>saved[k].filter(id=>!saved.hidden.includes(id));
 function load(){saved=sanitize(nativeApp.disk('navigation'));app.dataset.density=saved.dense?'compact':'regular'}
 function apply(nav){
  saved=sanitize(nav);nativeApp.disk('navigation',saved);
  app.dataset.density=saved.dense?'compact':'regular';
  $('.rail').innerHTML=navItems();syncChrome();setRail();deskPages.syncNav();
  if(deskPages.current()==='settings')deskPages.draw('[data-nav=setup]');
 }
 function note(){
  return `<button class="config-nav" data-nav="setup">${icon('window')}<span>Боковая панель<small>${saved.dense?'Компактная':'Обычная'} · Порядок и видимость разделов</small></span>${glyph('right')}</button>`;
 }
 function row(id,n){
  const title=label(id),visible=!draft.hidden.includes(id);
  return `<div class="nav-rule" data-nav-item="${id}">
   <button data-grip="${id}" class="reorder" aria-label="Порядок, ${esc(title)}" aria-keyshortcuts="Alt+ArrowUp Alt+ArrowDown" title="Перетащите или нажмите Alt + ↑ / ↓"><i></i></button>
   ${icon(meta[id]?.[0]||'window')}<span class="trim">${esc(title)}</span>
   <button data-shift="-1" aria-label="${esc(title)} выше" ${n===0?'disabled':''}>${glyph('left')}</button>
   <button data-shift="1" aria-label="${esc(title)} ниже" ${n===draft[group].length-1?'disabled':''}>${glyph('right')}</button>
   <button class="nav-check" role="checkbox" type="button" aria-label="Показывать ${esc(title)}" aria-checked="${visible}" data-nav="visibility" ${id==='settings'?'disabled title="Общие настройки всегда доступны"':''}>${glyph('check')}</button>
  </div>`;
 }
 function display(at='',initial=false){
  if(initial)dialog('Боковая панель',`<div class="config-row">Плотность интерфейса ${deskPages.pick('compact',[[0,'Обычная'],[1,'Компактная']],+draft.dense,'Плотность','nav')}</div>
   <div class="nav-groups" role="group" aria-label="Разделы">${[['main','Основные'],['prefs','Настройки']].map(([key,title])=>`<button data-nav="${key}">${title}</button>`).join('')}</div>
   <div class="nav-rules scroll"></div><p>Меняйте порядок мышью или клавишами Alt + ↑ / ↓. Скрытые пункты можно найти через Ctrl + K.</p>
   <div class="page-dialog-acts pv-actions"><button class="pcmd" data-nav="reset">По умолчанию</button><button class="pcmd" data-act="exit">Отмена</button><button class="pcmd primary" data-nav="save">Применить</button></div>`,'page-dialog pv-dialog nav-editor','[data-nav=main]');
  const area=$('.nav-rules');if(!area)return;
  const focus=at||document.activeElement?.closest('[data-nav-item]')?.dataset.navItem;
  const old=area.scrollTop;
  area.innerHTML=draft[group].map(row).join('');
  for(const n of all('.nav-groups button'))n.setAttribute('aria-pressed',n.dataset.nav===group);
  area.scrollTop=old;
  if(focus)$('[data-grip="'+focus+'"]')?.focus({preventScroll:false});
  $('[data-nav=save]').disabled=JSON.stringify(sanitize(draft))===JSON.stringify(saved);
  $('[data-nav=reset]').disabled=JSON.stringify(sanitize(draft))===JSON.stringify(sanitize());
  const compact=$('select[data-nav=compact]');
  compact.value=+draft.dense;
  compact.onchange=()=>{draft.dense=!!+compact.value;display()};
 }
 function move(id,delta){
  const ids=draft[group],i=ids.indexOf(id),n=i+delta;
  if(i<0||n<0||n>=ids.length)return;
  ids.splice(n,0,ids.splice(i,1)[0]);display(id);
 }
 function click(b){
  const k=b.dataset.nav,id=b.closest('[data-nav-item]')?.dataset.navItem;
  if(k==='setup'){draft=structuredClone(saved);group='main';display('',true);return}
  if(!$('.nav-editor'))return;
  if(b.dataset.shift){move(id,+b.dataset.shift);return}
  if(k==='visibility'&&id!=='settings'){
   if(draft.hidden.includes(id))draft.hidden=draft.hidden.filter(key=>key!==id);
   else draft.hidden.push(id);
   display();
   $('[data-nav-item="'+id+'"] .nav-check')?.focus({preventScroll:true});
  }else if(k==='main'||k==='prefs'){group=k;$('.nav-rules').scrollTop=0;display()}
  else if(k==='save'){hide(false);apply(draft)}
  else if(k==='reset'){draft=sanitize();display()}
 }
 document.addEventListener('pointerdown',e=>{
  const grip=e.target.closest('[data-grip]');if(e.button!==0||!grip)return;
  const area=grip.parentNode.parentNode,item=grip.parentNode,id=grip.dataset.grip;
  grip.setPointerCapture(e.pointerId);
  const clear=()=>{for(const el of all('.at-insert',area))el.classList.remove('at-insert')};
  let target=null;
  grip.onpointermove=ev=>{
   if(!grip.hasPointerCapture(ev.pointerId))return;
   const box=area.getBoundingClientRect();
   if(ev.clientY<box.top+16)area.scrollTop-=9;
   if(ev.clientY>box.bottom-16)area.scrollTop+=9;
   const el=document.elementFromPoint(ev.clientX,ev.clientY)?.closest('[data-nav-item]');
   if(!el||el===target)return;
   clear();target=el;item.classList.add('moving');
   if(el!==item)el.classList.add('at-insert');
  };
  const end=(commit)=>{
   item.classList.remove('moving');clear();
   grip.onpointermove=grip.onpointerup=grip.onpointercancel=null;
   if(commit&&target&&target!==item)move(id,draft[group].indexOf(target.dataset.navItem)-draft[group].indexOf(id));
  };
  grip.onpointerup=()=>end(true);grip.onpointercancel=()=>end(false);
 });
 function visit(old,id){
  if(jump&&jump.id===id){jump.stack.pop();jump.other.push(old);jump=null;return}
  from.push(old);if(from.length>64)from.shift();to=[];
 }
 function travel(delta){
  if(!delta&&deskPages.current()!=='label')return deskPages.go(base.prefs.includes(deskPages.current())&&deskPages.current()!=='settings'?'settings':'label');
  if(delta<0&&deskPages.current()==='gallery'&&galleryTools.previous())return galleryTools.back();
  const stack=delta<0?from:to,id=stack.at(-1);
  if(!id)return false;
  jump={id,stack,other:delta<0?to:from};const ok=deskPages.go(id);jump=null;return ok;
 }
 function keys(e){
  const key=e.key;
  const row=e.target.closest('[data-nav-item]');
  if(row&&e.altKey&&['ArrowUp','ArrowDown'].includes(key)){move(row.dataset.navItem,key==='ArrowDown'?1:-1);return true}
  if(e.altKey&&key==='ArrowUp'&&$('.dlg-parent')&&!row){hide();return true}
  if(layer.firstChild||deskPages.paused()||busy||selecting||beforeFormat)return false;
  if(e.ctrlKey&&key==='Tab'){
   const pages=list('main').concat(expandedSettings?list('prefs'):[]).filter(id=>!moveOnly.has(id));
   if(!pages.length)pages.push('settings');
   const pos=pages.indexOf(deskPages.current());
   deskPages.go(pages[pos<0?0:(pos+(e.shiftKey?-1:1)+pages.length)%pages.length]);return true;
  }
  if(e.altKey&&!e.ctrlKey&&!e.target.matches('input,textarea,select')&&['ArrowLeft','ArrowRight','ArrowUp'].includes(key)){
   return travel(key==='ArrowUp'?0:key==='ArrowLeft'?-1:1);
  }
  const rail=e.target.closest('.rail');
  if(!rail||!['ArrowUp','ArrowDown','Home','End'].includes(key))return false;
  const rows=all('button:enabled',rail).filter(b=>b.offsetWidth&&b.getClientRects().length);
  const end=rows.length-1,i=rows.indexOf(e.target);
  const target=rows[key==='Home'?0:key==='End'?end:Math.max(0,Math.min(end,i+(key==='ArrowDown'?1:-1)))];
  target?.focus({preventScroll:true});target?.scrollIntoView({block:'nearest'});return true;
 }
 document.addEventListener('mousedown',e=>{
  if(![3,4].includes(e.button)||layer.firstChild||deskPages.paused()||busy||selecting||beforeFormat)return;
  e.preventDefault();travel(e.button===3?-1:1);
 },true);
 return {load,list,apply,click,note,keys,travel,visit,hidden:id=>saved.hidden.includes(id),state:()=>structuredClone(saved)};
})();
