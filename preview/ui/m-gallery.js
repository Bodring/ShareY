
(()=>{
 const {heading,group,go,draw,register,recent}=deskPages;
 const record=deskPages.get('record');
 const folders=[];
 /*APP_GROUPS*/
 const state={group:'day',tab:'all',type:'all',display:'grid',zoom:2,sort:'recent',folder:null,query:'',days:'all'};
 const selection=new Set();
 let anchor=null;
 const kinds=[['all','Все типы'],['image','Изображения'],['mp4','Видео MP4'],['gif','GIF'],['recordings','Все записи']];
 const sorts=[['recent','Сначала новые'],['old','Сначала старые'],['name','По имени внутри дня']];
 const periods=[['all','Любая дата'],['today','Сегодня'],['yesterday','Вчера'],['week','Последние 7 дней'],['month','Последние 30 дней']];
 const folder=()=>folders.find(f=>f.id===state.folder);
 const catalog=()=>[...files,...record.clips];
 const byId=id=>files.find(f=>f.id===id)||record.clips.find(f=>f.id===id);
 const picked=()=>selection.size?filtered().filter(f=>selection.has(f.id)):[];
 const kind=f=>f.type||'image';
 const starsAll=fs=>fs.length&&fs.every(f=>stars.has(f.id));
 const sortIndex=f=>f.created||Number(f.time.slice(0,2))*60+Number(f.time.slice(3,5));

 const isAlbums=()=>state.tab==='folders'&&!folder();
 function filtered(ignoreQuery=false){
  const album=folder(),matches=deskPages.finder.matcher(state.query),job=galleryTools.lookupJob();
  const result=catalog().filter(f=>{
   if(!ignoreQuery&&!matches(f)&&!job?.found.has(f.id))return false;
   if(state.tab==='stars'&&!stars.has(f.id)||album&&!album.items.has(f.id))return false;
   const day=f.day||0;
   if(state.days==='today'&&day!==0||state.days==='yesterday'&&day!==1||state.days==='week'&&day>6||state.days==='month'&&day>29)return false;
   if(state.type==='recordings')return !!f.type;
   return state.type==='all'||kind(f)===state.type;
  }).sort((a,b)=>{
   const order=state.sort==='old'?-1:1;
   if(state.sort==='name'&&state.group==='app')return appCollator.compare(a.name,b.name);
   return order*((a.day||0)-(b.day||0))||(state.sort==='name'?a.name.localeCompare(b.name,'ru',{numeric:true}):order*(sortIndex(b)-sortIndex(a)));
  });
  return state.group==='app'?appIndex(result):result;
 }
 const clear=()=>{selection.clear();anchor=null};
 const timeline=createGalleryTimeline({state,filtered,card,selection,empty:grid,appName});
 let beforeFilters=null;
 const filtering=()=>state.type!=='all'||state.days!=='all'||!!state.query;
 function rememberPosition(){
  if(!filtering()&&!isAlbums())beforeFilters=timeline.remember();
 }
 function restorePosition(){
  if(filtering()||!beforeFilters)return;
  const saved=beforeFilters;beforeFilters=null;
  timeline.restore(saved);
 }
 function filter(type='all',query=''){
  beforeFilters=null;
  galleryTools.reset();Object.assign(state,{type,days:'all',tab:'all',folder:null,query});clear();timeline.reset();draw();
 }
 const iconGrid=`<svg viewBox="0 0 16 16" aria-hidden="true" fill="currentColor"><rect x="1" y="1" width="6" height="6" rx="1.4"/><rect x="9" y="1" width="6" height="6" rx="1.4"/><rect x="1" y="9" width="6" height="6" rx="1.4"/><rect x="9" y="9" width="6" height="6" rx="1.4"/></svg>`;
 const iconList=`<svg viewBox="0 0 16 16" aria-hidden="true" stroke="currentColor" fill="none" stroke-width="1.6" stroke-linecap="round"><path d="M2 3h.5M2 8h.5m-.5 5h.5M6 3h8M6 8h8M6 13h8"/></svg>`;
 const iconSort=`<svg viewBox="0 0 16 16" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.45" stroke-linecap="round"><path d="M2 3h7M2 7h5M2 11h3M12 2v11m-3-3 3 3 3-3"/></svg>`;
 const play=`<svg viewBox="0 0 12 12" aria-hidden="true"><path fill="currentColor" d="M2.4 1.9a1 1 0 0 1 1.5-.8l6.6 4a1 1 0 0 1 0 1.8l-6.6 4a1 1 0 0 1-1.5-.8z"/></svg>`;
 const poster=f=>{
  const [w,h]=(f.res||'').split(' × ').map(Number);
  const showAll=w&&h&&(w/h>2.2||w/h<1.15);
  return `<img class="${showAll?'show-all':''}" loading="lazy" draggable="false" alt="" src="${f.thumb||f.src}">`;
 };
 const starButton=f=>`<button class="g-star" data-g-star="${f.id}" aria-pressed="${stars.has(f.id)}" aria-label="${stars.has(f.id)?'Убрать из избранного':'В избранное'} · ${name(f)}">${icon(stars.has(f.id)?'star-filled':'star')}</button>`;
 const filename=f=>{
  const dot=f.name.lastIndexOf('.');
  return dot>0?`<b class="g-name"><span class="trim">${esc(f.name.slice(0,dot))}</span><span class="g-ext">${esc(f.name.slice(dot))}</span></b>`:`<b class="trim">${name(f)}</b>`;
 };
 function card(f){
  return `<article class="g-card" data-g-item="${f.id}">
   <button class="g-pick" data-g-pick="${f.id}" aria-pressed="${selection.has(f.id)}" aria-label="${name(f)}, ${f.time}">
    <span class="g-image">${poster(f)}
     ${f.type?`<span class="g-type">${f.type==='gif'?'GIF':play} ${f.duration}</span>`:''}
    </span>
    <span class="g-tick" aria-hidden="true">${glyph('check')}</span>
    <span class="g-caption">${filename(f)}<small class="g-meta">${esc(f.res)}</small><small class="g-meta">${esc(f.size)}</small><small class="g-time">${state.group==='app'?appDay(f):f.time}</small></span>
   </button>${starButton(f)}
  </article>`;
 }
 function grid(){
  if(!nativeApp.enabled('ShowRecent'))return `<div class="blank-msg native-empty"><div class="empty-art">${icon('recent')}</div><h2>История выключена</h2><p>Галерея не сканирует папки. Файлы остаются на диске.</p><button data-pv="history" class="pcmd">Включить историю</button></div>`;
  if(!catalog().length&&libraryV3.offline().length)return `<div class="blank-msg native-empty"><h2>Папка недоступна</h2><p>${esc(libraryV3.offline()[0])}</p><button class="pcmd" data-lib="sources">Проверить расположение</button></div>`;
  if(isAlbums()&&!folders.length)return `<div class="blank-msg native-empty"><div class="empty-art">${icon('folder-add')}</div><h2>Подборок пока нет</h2><p>Объединяйте снимки и записи в подборки. Файлы останутся на своих местах.</p><button class="pcmd" data-g="create">Создать подборку</button></div>`;
  if(!catalog().length&&!isAlbums()&&state.tab==='all'&&!state.query)return `<div class="blank-msg native-empty"><div class="empty-art">${icon('recent')}</div><h2>Здесь будут снимки и записи</h2>
   <p>Preview использует отдельную папку. Можно сделать первый снимок или выбрать папку с готовыми файлами.</p>
   <div><button class="pcmd primary" data-act="area">${icon('region')}Выделить область</button>
   <button class="pcmd" data-lib="sources">${icon('folder-add')}Подключить папку…</button></div></div>`;
  if(isAlbums()){
   return `<div class="g-albums">${folders.map(f=>{
    const members=[...f.items].map(byId).filter(Boolean);
    return `<button data-album="${f.id}" class="g-album"><span class="g-collage">${members.length?members.slice(0,3).map(poster).join(''):'<span>'+icon('folder-add')+'</span>'}</span><span class="g-caption"><b class="trim">${esc(f.name)}</b><small>${members.length}</small></span></button>`;
   }).join('')}</div>`;
  }
  {
   const fav=state.tab==='stars'&&!state.query&&state.type==='all'&&state.days==='all',empty=folder()&&!state.query&&state.type==='all'&&state.days==='all';
   return `<div class="blank-msg"><h2>${fav?'В избранном пока пусто':empty?'Подборка пуста':'Файлы не найдены'}</h2><p>${fav?'Нажмите звёздочку на снимке или записи.':empty?'Выберите файлы в галерее и нажмите «В подборку».':'Измените название, тип файла или дату.'}</p><button class="pcmd" data-g="clear">${empty||fav?'Все файлы':'Сбросить фильтры'}</button></div>`;
  }
 }
 function html(){
  const current=folder();
  const title=`<div class="g-head-tools">${isAlbums()?'<button class="pcmd" data-g="create">'+icon('folder-add')+'Новая подборка</button>':`${state.display==='grid'?`<label class="g-zoom"><input type="range" min="1" max="4" value="${state.zoom}" aria-label="Размер миниатюр"></label>`:''}
    ${group('Вид галереи',[['grid',iconGrid+'<span class="sr-label">Сетка</span>'],['list',iconList+'<span class="sr-label">Список</span>']],state.display,'g-view')}`}</div>`;
  const tabs=[['all','Все файлы'],['stars','Избранное'],['folders','Подборки']].map(([id,n])=>`<button data-g-tab="${id}" aria-pressed="${id===state.tab}">${n}</button>`).join('');
  const active=k=>state[k]!==({sort:'recent',days:'all',type:'all'})[k];
  return `<div class="gallery-desk"><div class="page-width g-page" data-view-mode="${state.display}" data-zoom="${state.zoom}">
   <header class="page-title"><div class="g-heading"><h1 tabindex="-1">Галерея</h1><span class="g-total" ${isAlbums()?'hidden':''}></span></div>${title}</header>
   <div class="g-nav"><div class="g-tabs" role="group" aria-label="Разделы галереи">${tabs}</div>
   ${isAlbums()?'':`<div class="g-tools">
    <button class="pcmd plain g-date-btn" data-g="date" aria-haspopup="dialog" aria-expanded="false" title="Перейти к дате"><span>К дате</span>${down}</button>
    <button class="pcmd plain" data-g-menu="type"  aria-haspopup="menu" data-filtered="${active('type')}">${kinds.find(x=>x[0]===state.type)[1]}${down}</button>
    <button class="pcmd plain square" data-g-menu="sort" aria-haspopup="menu" data-filtered="${active('sort')||active('days')||state.group==='app'}" aria-label="Сортировка и группировка" title="Сортировка и группировка">${iconSort}</button>
    <button class="pcmd plain square" data-g-menu="more" aria-haspopup="menu" aria-label="Папки и обновление" title="Папки и обновление">${glyph('more')}</button>
   </div>`}</div>
   ${current?`<div class="g-path"><button data-g-tab="folders" class="plain-link">${glyph('left')}Подборки</button><h2 class="trim">${esc(current.name)}</h2><button data-g="rename" class="pcmd plain">Переименовать</button><button data-g="album-menu" class="pcmd square" aria-label="Действия с подборкой" aria-haspopup="menu">${icon('more')}</button></div>`:''}
   <div class="g-summary">${galleryTools.info()}</div>
   <div class="g-body"><div class="g-results page-scroll scroll" tabindex="-1">${isAlbums()?grid():''}</div>
   ${isAlbums()?'':'<div class="g-timeline" tabindex="0" role="slider" aria-label="Шкала дат" aria-orientation="vertical" aria-valuemin="1"></div>'}</div>
  </div></div>
  <footer class="page-footer g-footer" hidden></footer>`;
 }
 function updateSelection(){
  for(const el of all('[data-g-pick]'))el.setAttribute('aria-pressed',selection.has(+el.dataset.gPick));
  timeline.markSelection();
  const fs=picked(),bar=$('.g-footer');if(!bar)return;
  bar.hidden=!fs.length;if(!fs.length){bar.replaceChildren();return}
  const single=fs.length===1,compare=fs.length===2&&fs.every(f=>!f.type);
  const cmd=(id,title,ic,primary=false)=>`<button class="pcmd ${primary?'primary':''}" data-g="${id}" aria-label="${title}" title="${title}">${icon(ic)}<span>${title}</span></button>`;
  bar.innerHTML=`<div class="page-width"><div class="g-selection"><button class="pcmd plain square" data-g="none" aria-label="Снять выделение">${glyph('close')}</button><b>Выбрано ${fs.length}</b></div>${space}
   ${single&&!fs[0].type?cmd('edit','Разметить','tool-freehand'):''}
   ${cmd('star',starsAll(fs)?'Убрать из избранного':'В избранное',starsAll(fs)?'star-filled':'star')}
   ${folder()?cmd('unfile','Убрать из подборки','minus'):cmd('file','В подборку','folder-add')}
   <button class="pcmd square" data-g="actions" aria-label="Действия с выбранными файлами" aria-haspopup="menu" title="Ещё действия">${glyph('more')}</button>
   ${single?cmd('open','Открыть','open',true):compare?cmd('compare','Сравнить','fit',true):''}
  </div>`;
 }
 function zoom(step,hit,py){
  if(state.display!=='grid'||isAlbums())return;
  const level=Math.max(1,Math.min(4,state.zoom+step));
  if(level===state.zoom)return;
  state.zoom=level;$('.g-page').dataset.zoom=level;
  const s=$('.g-zoom input');if(s){s.value=level;s.style.setProperty('--pos',(level-1)/3*100+'%')}
  timeline.zoomAt(+(hit?.dataset?.gPick||0),py);nativeApp.persist();
 }
 function mount(){
  const slider=$('.g-zoom input');
  if(slider){
   const update=()=>slider.style.setProperty('--pos',(state.zoom-1)/3*100+'%');
   slider.oninput=()=>{state.zoom=+slider.value;$('.g-page').dataset.zoom=state.zoom;update();timeline.resize()};update();
  }
  timeline.mount();
  let ticks=0;
  $('.g-results').addEventListener('wheel',e=>{
   if(!e.ctrlKey||state.display!=='grid'||isAlbums())return;
   e.preventDefault();ticks+=e.deltaY*(e.deltaMode?40:1);
   if(Math.abs(ticks)<35)return;
   zoom(ticks<0?1:-1,e.target.closest('.g-pick'),e.clientY);ticks=0;
  },{passive:false});
  updateSelection();
 }
 function select(id,multi=false,range=false){
  const ids=filtered().map(f=>f.id),a=ids.indexOf(anchor),b=ids.indexOf(id),wasSingle=selection.size===1&&selection.has(id);
  if(range&&a!==-1&&b!==-1){
   if(!multi)selection.clear();
   for(const key of ids.slice(Math.min(a,b),Math.max(a,b)+1))selection.add(key);
  }else{
   if(!multi)selection.clear();
   if(multi&&selection.has(id))selection.delete(id);else if(!wasSingle||multi)selection.add(id);
   anchor=id;
  }
  updateSelection();
  // Only scroll when the new action bar would obscure the chosen item.
  const el=$('[data-g-pick="'+id+'"]'),stream=$('.g-results');
  if(selection.has(id)&&el&&stream){
   const row=el.getBoundingClientRect(),viewport=stream.getBoundingClientRect();
   if(row.top>=viewport.top&&row.bottom>viewport.bottom&&row.height+6<viewport.height)
    stream.scrollTop+=Math.ceil(row.bottom-viewport.bottom)+5;
  }
 }
 function showFile(id,open=false){
  const f=byId(id);if(!f)return false;
  if(!filtered().some(x=>x.id===id)||isAlbums())filter();
  clear();selection.add(id);anchor=id;updateSelection();
  timeline.focusFile(id);
  const el=$('[data-g-pick="'+id+'"]');el?.focus({preventScroll:true});el?.scrollIntoView({block:'nearest'});
  if(open)view(id);return true;
 }


 function menuFor(b){
  const field=b.dataset.gMenu;
  if(field==='more'){
   menu(b,`<button data-lib="sources">${icon('folder-add')}Папки галереи…</button><button data-g="refresh">${icon('refresh')}Обновить${space}<kbd>Ctrl + R</kbd></button>`,'Галерея');return;
  }
  function opts(k,list){return list.map(([key,title])=>`<button class="${state[k]===key?'tinted':''}" data-g-option="${k}" data-value="${key}" aria-checked="${state[k]===key}">${title}${space}${state[k]===key?glyph('check'):''}</button>`).join('')}
  const choices=field==='type'?opts('type',kinds):opts('sort',state.group==='app'?[...sorts.slice(0,2),['name','По имени']]:sorts)+rule+'<div class="menuTitle">Группировка</div>'+opts('group',[['day','По дням'],['app','По приложениям']])+rule+'<div class="menuTitle">Дата</div>'+opts('days',periods);
  menu(b,choices+(filtering()?rule+'<button data-g="clear">Сбросить фильтры</button>':''),field==='type'?'Тип файла':'Сортировка');
  for(const el of all('[data-g-option]'))el.setAttribute('role','menuitemradio');
 }
 function fileInto(b){
  const items=folders.map(f=>`<button data-g-save="${f.id}">${icon('folder-settings')}<span class="trim">${esc(f.name)}</span>${space}${picked().every(x=>f.items.has(x.id))?glyph('check'):''}</button>`).join('');
  menu(b,items+rule+`<button data-g="create">${icon('folder-add')}Новая подборка</button>`,'Добавить в подборку');
 }
 function nameAlbum(renaming){
  if(layer.firstChild)hide(false);
  if(!renaming&&folders.length>=30){notify('В профиле уже 30 подборок.');return}
  const value=renaming?folder().name:'';
  dialog(renaming?'Переименовать подборку':'Новая подборка',`<label class="album-name">Название<input id="new-album" type="text" maxlength="43" autocomplete="off" value="${esc(value)}" placeholder="Например, Интерфейс" aria-describedby="album-hint"></label>
   <small id="album-hint" role="status">${!renaming&&selection.size?'Файлов в подборке · '+selection.size:''}</small><div class="page-dialog-acts">${btn('exit','Отмена','pcmd',{ic:''})}<button class="pcmd primary" data-g="${renaming?'rename-save':'create-save'}">${renaming?'Сохранить':'Создать'}</button></div>`,'page-dialog album-dialog','#new-album');
  const field=$('#new-album'),button=$('.album-dialog .primary');
  function check(){
   const duplicate=folders.some(f=>f.name.toLocaleLowerCase('ru')===field.value.trim().toLocaleLowerCase('ru')&&(!renaming||f.id!==state.folder));
   button.disabled=!field.value.trim()||duplicate;
   $('#album-hint').textContent=duplicate?'Такое название уже есть.':!renaming&&selection.size?'Файлов в подборке · '+selection.size:'';
  }
  field.select();field.oninput=check;check();
 }
 function edit(f){
  if(!f||f.type)return;
  deskPages.viewer.open(f,filtered(),{edit:true});
 }
 function refreshLibrary(){
  const present=new Set(filtered().map(f=>f.id));
  for(const id of selection)if(!present.has(id))selection.delete(id);
  draw();
 }
 function star(fs){
  const remove=starsAll(fs);for(const f of fs)remove?stars.delete(f.id):stars.add(f.id);
  const allowed=new Set(filtered().map(f=>f.id));for(const id of selection)if(!allowed.has(id))selection.delete(id);
  const focused=document.activeElement?.dataset?.gStar;
  if(state.tab==='stars'||state.query)draw();
  else{
   for(const star of all('[data-g-star]')){
    const f=byId(+star.dataset.gStar);
    if(f&&star.getAttribute('aria-pressed')!==String(stars.has(f.id)))star.outerHTML=starButton(f);
   }
   updateSelection();
  }
  if(focused)$('[data-g-star="'+focused+'"]')?.focus({preventScroll:true});
  deskPages.captureDirty();
 }
 function compare(){
  const fs=picked();if(fs.length!==2||fs.some(f=>f.type))return;
  deskPages.viewer.open(fs[0],fs,{compare:true});
 }
 function view(id){
  const f=byId(id);if(f)deskPages.viewer.open(f,filtered());
 }
 // Use the same selection, handlers and labels in the command bar and context menu.
 function popup(target,point){
  const id=+target.dataset.gPick;
  if(!Number.isNaN(id)&&!selection.has(id)){clear();selection.add(id);anchor=id;updateSelection()}
  const fs=picked();if(!fs.length)return;
  const single=fs.length===1,f=fs[0],image=single&&!f.type;
  const compare=fs.length===2&&fs.every(f=>!f.type);
  const entry=(action,ic,label,key='')=>`<button data-g-cmd="${action}">${icon(ic)}<span>${label}</span>${key?'<kbd>'+key+'</kbd>':''}</button>`;
  const more=[
   image?entry('copy','capture','Копировать изображение'):'',
   entry('move','open-folder',single?'Переместить оригинал…':'Переместить оригиналы…'),
   entry('copyPaths','folder-settings',single?'Копировать путь':'Копировать пути','Ctrl + Shift + C'),
   single?entry('system','open','Открыть в Windows','Ctrl + O'):'',
   single?entry('rename-file','tool-text','Переименовать','F2'):'',
   image?entry('qr','qr','Считать QR-код'):'',
   image?entry('float',pinned.has(f.id)?'pin-filled':'pin',pinned.has(f.id)?'Открепить снимок':'Закрепить поверх окон','P'):'',
   image?entry('native','tool-freehand','Классический редактор'):'',
   rule,entry('recycle','delete','В корзину…','Del')
  ].join('');
  const main=[
   single?entry('open','open',image?'Открыть':'Воспроизвести','Enter'):'',
   compare?entry('compare','fit','Сравнить снимки','Enter'):'',
   image?entry('edit','tool-freehand','Разметить','E'):'',
   image?entry('ocr','copy-text','Распознать текст','Ctrl + T'):'',
   single&&(state.group==='app'||state.query||state.tab!=='all'||state.days!=='all'||state.type!=='all')?entry('locate','recent','Показать в хронологии'):'',
   single||compare?rule:'',
   entry('copyFiles','copy',single?'Копировать файл':'Копировать файлы','Ctrl + C'),
   entry('to-folder','open-folder','Копировать в папку…'),
   fs.every(f=>!f.type)?entry('convert','save','Экспортировать копии…'):'',
   single?entry('reveal','open-folder','Показать в папке','Ctrl + Enter'):''
  ].join('');
  const favorites=starsAll(fs);
  const actions=entry('star',favorites?'star-filled':'star',favorites?'Убрать из избранного':'В избранное','F')+
   entry('file','folder-add','Добавить в подборку')+
   (folder()?entry('unfile','minus','Убрать из подборки'):'');
  const title=single?f.name:'Выбрано файлов · '+fs.length;
  function buildMenu(extra){
   const toggle=`<button data-g-more="${extra?'back':'next'}">${extra?glyph('left')+'Назад':icon('more')+'Другие действия'+space+glyph('right')}</button>`;
   menu(target,extra?toggle+rule+more:main+rule+actions+toggle,title,point);
   const pop=$('.pop');pop.classList.add('file-menu');positionMenu(target,point);
   pop.querySelector('.menuTitle').title=title;
   const next=pop.querySelector('[data-g-more]');
   next.onclick=e=>{e.stopPropagation();buildMenu(!extra)};
   pop.onkeydown=e=>{
    if(e.key===(extra?'ArrowLeft':'ArrowRight')&&(extra||e.target===next)){
     e.preventDefault();e.stopPropagation();buildMenu(!extra);
     if(extra)$('[data-g-more]')?.focus();
    }
   };
  }
  buildMenu(false);
 }
 app.addEventListener('contextmenu',e=>{
  if(deskPages.current()!=='gallery'||deskPages.paused()||app.inert)return;
  const pick=e.target.closest('.g-card')?.querySelector('[data-g-pick]');
  if(!pick)return;
  e.preventDefault();
  if(layer.firstChild)hide(false);
  popup(pick,{x:e.clientX,y:e.clientY});
 });
 function copySelected(f){
  if(!f||f.type)return;
  nativeApp.file('copy',f);
 }
 function renameFile(f){
  const dot=f.name.lastIndexOf('.'),stem=dot>0?f.name.slice(0,dot):f.name,ext=dot>0?f.name.slice(dot):'';
  dialog('Переименовать файл',`<label class="album-name">Имя файла
   <span class="rename-control"><input id="file-label" type="text" maxlength="160" autocomplete="off" spellcheck="false" value="${esc(stem)}" aria-describedby="file-hint"><span>${esc(ext)}</span></span></label>
   <small id="file-hint" role="status"></small>
   <div class="page-dialog-acts">${btn('exit','Отмена','pcmd',{ic:''})}<button class="pcmd primary" data-g="file-name">Переименовать</button></div>`,'page-dialog album-dialog rename-dialog','#file-label');
  const input=$('#file-label'),save=$('.rename-dialog .primary'),hint=$('#file-hint');
  function check(){
   const text=input.value.trim(),title=text+ext;
   const invalid=/[\\/:*?"<>|\x00-\x1f]/.test(text)||/[.]$/.test(text)||/^(con|prn|aux|nul|com[1-9]|lpt[1-9])(\.|$)/i.test(text);
   const duplicate=deskPages.recent().some(x=>x.id!==f.id&&x.album===f.album&&x.name.toLocaleLowerCase('ru')===title.toLocaleLowerCase('ru'));
   const error=!text?'Введите имя файла.':invalid?'Выберите допустимое для Windows имя.':duplicate?'Файл с таким именем уже есть.':'';
   hint.textContent=error||'Файл будет переименован на диске.';
   input.setAttribute('aria-invalid',String(!!error));save.disabled=!!error||title===f.name;
   save.dataset.name=title;save.dataset.id=String(f.id);
  }
  input.oninput=check;check();input.select();
 }
 let recycleRequest=0;
 function confirmAlbum(){
  const a=folder();if(!a)return;
  hide(false);
  dialog('Удалить подборку?',`<p class="confirm-name" translate="no">${esc(a.name)}</p>
    <p>Файлы останутся на диске и в других подборках.</p>
    <div class="page-dialog-acts"><button class="pcmd" data-act="exit">Отмена</button>
     <button type="button" class="pcmd danger-action" id="remove-album">Удалить подборку</button></div>`,
     'page-dialog remove-dialog','.remove-dialog .page-dialog-acts [data-act=exit]');
  $('#remove-album').onclick=e=>{
   e.stopPropagation();hide(false);nativeApp.send('removeAlbum',{bucket:a.id,name:a.name});
  };
 }
 function confirmRecycle(fs){
  if(!fs.length)return;
  const request=++recycleRequest;
  nativeApp.send('planRecycle',{ids:fs.map(f=>f.id),request});
 }
 function removal(m){
  if(m.kind==='albumRemoved'){
   if(deskPages.current()==='gallery'&&!layer.firstChild){clear();draw()}
   notify('Подборка удалена. Файлы сохранены.');return;
  }
  if(m.kind==='recycled'){
   notify('В корзине · '+m.count+(m.skipped?' · Остались на месте · '+m.skipped:''));
   return;
  }
  if(m.request!==recycleRequest||deskPages.current()!=='gallery'||layer.firstChild)return;
  const title=m.count===1?'Переместить файл в корзину?':'Переместить файлы в корзину?';
  const path=s=>`<small class="trim" translate="no" title="${esc(s)}"><bdi dir="ltr">${esc(s)}</bdi></small>`;
  const preview=m.items.map(f=>`<div translate="no"><strong class="trim" title="${esc(f.name)}">${esc(f.name)}</strong>${m.folder?'':path(f.folder)}</div>`).join('');
  dialog(title,`<p>Файлов выбрано · <strong>${m.count}</strong>${m.starred?' · В избранном · '+m.starred:''}</p>
    <div class="remove-preview">${m.folder?`<header>${icon('open-folder')}${path(m.folder)}</header>`:''}${preview}</div>
    ${m.count>m.items.length?'<p>Ещё файлов · '+(m.count-m.items.length)+'</p>':''}
    <p>Это оригиналы на диске. Если корзина недоступна, файл останется на месте.</p>
    <div class="page-dialog-acts"><button class="pcmd" data-act="exit">Отмена</button>
    <button type="button" id="send-to-bin" class="pcmd danger-action">${icon('delete')}В корзину</button></div>`,'page-dialog remove-dialog','.remove-dialog .page-dialog-acts [data-act=exit]');
  $('#send-to-bin').onclick=e=>{
    e.stopPropagation();hide(false);nativeApp.send('recycle',{token:m.token});
  };
 }
 function runCommand(id,fs,b){
  if(b.closest('.pop'))hide();
  if(id==='open')view(fs[0].id);
  else if(id==='system')nativeApp.file('open',fs[0]);
  else if(id==='locate')galleryTools.goToFile(fs[0]);
  else if(id==='move')galleryTools.openExport(fs,false,true);
  else if(id==='to-folder'||id==='convert')galleryTools.openExport(fs,id==='convert');
  else if(id==='edit')edit(fs[0]);
  else if(id==='rename-file')renameFile(fs[0]);
  else if(id==='qr')deskPages.viewer.open(fs[0],filtered(),{scan:true});
  else if(id==='float')nativeApp.file('float',fs[0]);
  else if(id==='native')nativeApp.file('editor',fs[0]);
  else if(['ocr','reveal','path'].includes(id))nativeApp.file(id,fs[0]);
  else if(id==='copyFiles'||id==='copyPaths')nativeApp.send('copyFiles',{ids:fs.map(x=>x.id),paths:+(id==='copyPaths')});
  else if(id==='copy')copySelected(fs[0]);
  else if(id==='compare')compare();
  else if(id==='star')star(fs);
  else if(id==='file')fileInto($('[data-g=file]')||$('[data-g=unfile]')||$('[data-g-pick="'+fs[0].id+'"]'));
  else if(id==='recycle')confirmRecycle(fs);
  else if(id==='unfile'){for(const f of fs)folder()?.items.delete(f.id);clear();draw()}
 }


 function action(b,e){
  if(timeline.action(b))return true;
  const d=b.dataset,id=d.g,fs=picked();
  if(id==='album-menu'){menu(b,`<button data-g="remove-set">${icon('delete')}Удалить подборку…</button>`,'Подборка');return true}
  if(id==='remove-set'){confirmAlbum();return true}
  if(id==='actions'){popup(b);return true}
  if(id==='refresh'){hide();nativeApp.send('reloadGallery');return true}
  if(d.gCmd||['open','edit','star','compare','file','unfile'].includes(id)){
   if(fs.length)runCommand(d.gCmd||id,fs,b);return true;
  }
  if(id==='file-name'){
   const file=byId(+d.id);if(!file)return true;
   nativeApp.send('rename',{id:file.id,name:d.name});return true;
  }
  if(d.gPick){
   const target=+d.gPick;
   if(e.detail>1)showFile(target,true);
   else select(target,e.ctrlKey||e.metaKey||!!e.target.closest('.g-tick'),e.shiftKey);
  }else if(d.gStar){const f=byId(+d.gStar);if(f)star([f])}
  else if(d.gView){state.display=d.gView;draw('[data-g-view="'+d.gView+'"]')}
  else if(d.gTab||d.album){
   beforeFilters=null;galleryTools.reset();Object.assign(state,{tab:d.gTab||'folders',folder:+d.album||null,type:'all',days:'all',query:''});clear();
   timeline.reset();draw('[data-g-tab="'+state.tab+'"]');$('.page-scroll').scrollTop=0;
  }else if(d.gMenu)menuFor(b);
  else if(d.gOption){
   if(d.gOption==='type'||d.gOption==='days')rememberPosition();
   hide();galleryTools.reset();state[d.gOption]=d.value;clear();timeline.reset();
   draw('[data-g-menu="'+(d.gOption==='type'?'type':'sort')+'"]');restorePosition();
  }
  else if(d.gDay){
   const ids=timeline.filesOn(+d.gDay).map(f=>f.id);
   const remove=ids.every(key=>selection.has(key));
   for(const key of ids)remove?selection.delete(key):selection.add(key);updateSelection();
  }else if(d.gSave){
   hide();const target=folders.find(f=>f.id===+d.gSave);for(const f of fs)target.items.add(f.id);
   notify('Добавлено в подборку «'+target.name+'».');
  }else if(id==='create'||id==='rename')nameAlbum(id==='rename');
  else if(id==='create-save'||id==='rename-save'){
   const title=$('#new-album').value.trim();hide(false);
   if(id==='rename-save')folder().name=title;
   else{
    let id=1;while(folders.some(a=>a.id===id))id++;folders.push({id,name:title,items:new Set(selection)});
    if(isAlbums()){state.folder=id;clear()}else notify('Создана подборка «'+title+'».');
   }
   draw();
  }else if(id==='none'){const first=fs[0];clear();updateSelection();$('[data-g-pick="'+first?.id+'"]')?.focus({preventScroll:true})}
  else if(id==='clear'){
   if(layer.firstChild)hide(false);
   if(!filtering())filter();
   else{galleryTools.reset();Object.assign(state,{type:'all',days:'all',query:''});clear();timeline.reset();draw();restorePosition()}
  }
  else return false;
  return true;
 }
 function layerKeys(e){
  if(timeline.layerKeys(e))return true;
  if(e.key==='Enter'&&!e.isComposing&&['new-album','file-label'].includes(e.target.id)){$('.album-dialog .primary').click();return true}
  return false;
 }
 function keys(e){
  const k=e.key,search=$('.header-input');
  if(e.ctrlKey&&!e.altKey&&e.code==='KeyR'){if(!e.repeat)nativeApp.send('reloadGallery');return true}
  if(e.altKey&&k==='ArrowLeft'&&galleryTools.previous())return galleryTools.back();
  if(e.ctrlKey&&e.code==='KeyF'&&search){search.focus();search.select();return true}
  if(e.target===search){
   if(k==='Escape'){search.value='';searchText('');search.blur();return true}
   if(['Enter','ArrowDown'].includes(k)&&filtered().length){showFile(filtered()[0].id);return true}
   return false;
  }
  if(e.target.matches('input,select,textarea'))return false;
  const hit=e.target.closest('[data-g-pick]'),selected=picked(),one=selected.length===1?selected[0]:!selected.length&&hit?byId(+hit.dataset.gPick):null;
  if(e.ctrlKey&&!e.altKey&&['Equal','Minus','NumpadAdd','NumpadSubtract'].includes(e.code)){
   zoom(['Minus','NumpadSubtract'].includes(e.code)?-1:1,hit);return true
  }
  if(!e.ctrlKey&&!e.shiftKey&&!e.altKey&&e.code==='KeyF'&&(one||selected.length)){
   if(!e.repeat){star(selected.length?selected:[one]);nativeApp.persist()}return true
  }
  if(hit&&(k==='ContextMenu'||e.shiftKey&&k==='F10')){
   const r=hit.getBoundingClientRect();popup(hit,{x:r.left+Math.min(54,r.width/2),y:r.top+Math.min(54,r.height/2)});return true;
  }
  if(!e.altKey&&e.ctrlKey&&e.code==='KeyC'&&(one||selected.length)){
   nativeApp.send('copyFiles',{ids:(selected.length?selected:[one]).map(x=>x.id),paths:+e.shiftKey});return true
  }
  if(k==='Delete'&&!e.ctrlKey&&!e.altKey&&!e.shiftKey&&selected.length){
   if(!e.repeat)confirmRecycle(selected);return true;
  }
  if(one&&!e.altKey&&!e.shiftKey){
   if(e.ctrlKey&&k==='Enter'){if(!e.repeat)nativeApp.file('reveal',one);return true}
   if(!one.type&&!e.ctrlKey&&e.code==='KeyP'){if(!e.repeat)nativeApp.file('float',one);return true}
   if(e.ctrlKey&&e.code==='KeyO'){if(!e.repeat)nativeApp.file('open',one);return true}
   if(k==='F2'){renameFile(one);return true}
   if(e.ctrlKey&&e.code==='KeyT'&&!one.type){nativeApp.file('ocr',one);return true}
   if(!one.type&&!e.ctrlKey&&e.code==='KeyE'){edit(one);return true}
  }
  if(e.ctrlKey&&e.code==='KeyA'&&!isAlbums()){for(const f of filtered())selection.add(f.id);updateSelection();return true}
  if(k==='Escape'&&selection.size){clear();updateSelection();return true}
  const b=e.target.closest('[data-g-pick]');if(!b)return false;
  const id=+b.dataset.gPick;
  if(k===' '){select(id,true);return true}
  if(k==='Enter'){if(selection.size===2&&picked().every(f=>!f.type))compare();else showFile(id,true);return true}
  if(k.startsWith('Arrow')||k==='Home'||k==='End'||k==='PageUp'||k==='PageDown'){
   const allFiles=filtered(),idx=allFiles.findIndex(f=>f.id===id);
   const step={ArrowLeft:-1,ArrowRight:1,Home:-idx,End:allFiles.length-1-idx}[k];
   const next=k==='PageUp'||k==='PageDown'?timeline.pageFrom(id,k==='PageUp'?-1:1):k==='ArrowUp'||k==='ArrowDown'?timeline.nextRow(id,k==='ArrowUp'?-1:1):allFiles[Math.max(0,Math.min(allFiles.length-1,idx+step))];
   if(!next)return true;
   if(e.shiftKey){if(anchor===null)anchor=id;select(next.id,e.ctrlKey,true)}
   timeline.focusFile(next.id);
   const focus=$('[data-g-pick="'+next.id+'"]');focus?.focus({preventScroll:true});focus?.scrollIntoView({block:'nearest'});
   return true;
  }
  return false;
 }
 function searchText(value){
  const wasFolders=isAlbums();rememberPosition();
  if(wasFolders){state.tab='all';state.folder=null}
  galleryTools.reset();state.query=value;clear();
  if(wasFolders)draw();
  else{galleryTools.repaint();timeline.mount(true);updateSelection()}
  $('.page-scroll').scrollTop=0;restorePosition();
 }
 register('gallery',{state,folders,removal,candidates:()=>filtered(true),refreshStream(){timeline.mount();updateSelection()},selection,clear,catalog,html,mount,timeline,beforeDraw:timeline.leave,leave:timeline.leave,filter,showFile,refreshLibrary,action,keys,layerKeys,searchText,query:()=>state.query,enter(){const ids=new Set(filtered().map(f=>f.id));for(const key of selection)if(!ids.has(key))selection.delete(key)},help:()=>[
    'Наведите указатель на шкалу справа, чтобы увидеть дату и число снимков. Перетаскивайте ползунок для быстрой прокрутки. Колесо и стрелки переходят по дням. Нажмите на месяц, чтобы открыть календарь.',
    'Ctrl + F ищет по имени, формату, дате и размеру. В меню сортировки можно группировать снимки по приложению из имени файла. Ctrl + R обновляет список, Ctrl и колесо меняют размер миниатюр.',
    'Щелчок выделяет файл. Двойной щелчок или Enter открывает его. Пробел или Ctrl со щелчком добавляет к выбору, Shift выделяет диапазон. Чтобы сравнить два снимка, выделите их и нажмите Enter.',
    'Правый щелчок или Shift + F10 открывает меню. E — разметка, F2 — переименование, F — избранное, Ctrl + O — открыть в Windows.',
    'Ctrl + C копирует файлы, Ctrl + Shift + C — пути, Ctrl + T — текст со снимка. Подборки и избранное общие с классическим окном.'
  ]});
})();
