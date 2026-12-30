// Gallery actions are scoped to the current selection. Jobs receive stable media IDs,
// never paths chosen by the page. The only export destination is the native picker.
const galleryTools=(()=>{
 let seq=0,search=null,transfer=null,draft=null,previous=null;
 const gallery=()=>deskPages.get('gallery');
 const state=()=>gallery().state;
 const short=s=>s.split(/[\\/]/).filter(Boolean).at(-1)||s;
 const textNoFiles='Нет снимков для поиска';
 const visible=()=>deskPages.current()==='gallery'&&!deskPages.viewer.active()&&!deskPages.paused();
 const button=(id,t,primary=false)=>`<button class="pcmd${primary?' primary':''}" data-lib="${id}">${t}</button>`;
 const status=(text,action)=>`<div class="collection-status"><span>${esc(text)}</span>${action}</div>`;
 function sources(){
  if(layer.firstChild)hide(false);
  const rows=libraryV3.sources(),offline=libraryV3.offline();
  const item=({path,id})=>`<div class="source-info"><div class="pv-path"><b>${esc(short(path))}</b>${!id?' · Папка снимков':''}${offline.includes(path)?' · Недоступна':''}<small>${esc(path)}</small></div>${!id?'':button('disconnect-'+id,'Отключить')}</div>`;
  dialog('Папки галереи',`<p>Дополнительные папки не участвуют в автосохранении и очистке. Файлы в них можно перемещать вручную.</p>
   <div class="pv-sources">${[ {path:nativeApp.config().Folder,id:0},...rows].map(item).join('')}</div>
   <div class="page-dialog-acts pv-actions">${button('retry','Обновить')}${rows.length<11?button('attach','Подключить папку…',true):''}</div>`,'page-dialog pv-dialog source-dialog','[data-lib=attach]');
 }
 function message(){
  const offline=libraryV3.offline();
  return (offline.length&&deskPages.total()?status('Не все папки доступны',button('sources','Проверить')):'')+
   (libraryV3.limited()?status('Показаны последние 50 000 файлов. Поиск работает в пределах этого списка.',button('sources','Папки…')):'');
 }
 const lookupJob=()=>search?.query===state().query.trim()?search:null;
 function searchInfo(){
  const t=lookupJob();
  if(!state().query.trim()||!nativeApp.enabled('ShowRecent'))return '';
  if(!t)return `<button data-lib="lookup" class="plain-link ocr-link">${icon('copy-text')}Искать внутри снимков</button>`;
  const error=t.problem||(t.skipped===t.total&&t.total?'Не удалось прочитать снимки. Проверьте языки OCR в Windows.':'');
  const line=error||(t.done?(t.canceled?'Поиск остановлен':'Совпадений в тексте · '+t.found.size)+(t.skipped?' · Пропущено '+t.skipped:''):'Поиск по тексту · '+t.completed+' из '+t.total);
  return status(line,t.done?button('clear-ocr','Только по имени'):button('stop-ocr','Остановить'));
 }
 function exportInfo(){
  if(!transfer)return '';
  const n=transfer;
  return status(n.done?(n.move?'Перемещено · ':'Сохранено копий · ')+n.copied:(n.move?'Перемещение · ':'Копирование · ')+n.completed+' из '+n.total,button('transfer',n.done?'Итоги':'Показать'));
 }
 function info(){
  return message()+(previous?status('Расположение снимка в галерее',button('back','Вернуться к результатам')):'')+searchInfo()+exportInfo();
 }
 function repaint(rows=false){
  if(!visible())return;
  const box=$('.g-summary');
  if(box)box.innerHTML=info();
  if(rows)gallery().refreshStream();
 }
 function stop(){
  if(search&&!search.done)nativeApp.send('cancelJob',{job:'lookup'});
  search=null;
 }
 function reset(){stop();previous=null}
 function lookup(){
  const query=state().query.trim();
  if(!query||query.length>259){notify('Введите до 259 символов для поиска.');return}
  const ids=gallery().candidates().filter(f=>!f.type).map(f=>f.id);
  if(!ids.length){notify(textNoFiles);return}
  stop();search={token:++seq,query,completed:0,total:ids.length,found:new Set(),done:false};
  nativeApp.send('galleryJob',{job:'lookup',token:search.token,query,ids});repaint();
 }
 function goToFile(f){
  const g=gallery();
  previous={state:{...state()},search,selection:[...g.selection],point:g.timeline.remember(),id:f.id};
  search=null;Object.assign(state(),{tab:'all',folder:null,query:'',days:'all',type:'all',sort:'recent',group:'day'});
  g.clear();g.timeline.reset();deskPages.draw();g.showFile(f.id);
 }
 function back(){
  if(!previous)return false;
  const g=gallery(),old=previous;previous=null;search=old.search;
  Object.assign(state(),old.state);
  g.clear();for(const key of old.selection)g.selection.add(key);
  deskPages.draw();g.timeline.restore(old.point);
  $('[data-g-pick="'+old.id+'"]')?.focus({preventScroll:true});return true;
 }
 function openExport(files,convert,move=false){
  if(transfer&&!transfer.done){progress();return}
  draft={token:++seq,convert,move,ids:files.map(f=>f.id),folder:''};
  const controls=convert?`<div class="config-row">Формат копий ${deskPages.pick('kind',[[1,'PNG'],[-1,'JPEG']],1,'Формат копий','export')}</div>
   <div class="config-row">Длинная сторона ${deskPages.pick('limit',[720,1080,1920,2560,3840].map(n=>[n,'До '+n+' пкс']),1920,'Длинная сторона','export')}</div>`:'';
  dialog(move?(files.length===1?'Переместить оригинал':'Переместить оригиналы'):convert?'Экспортировать копии':'Копировать в папку',`<p>${move&&files.length===1?esc(files[0].name):"Выбрано файлов · "+files.length}${convert?' · Пропорции сохраняются':''}</p>${controls}
   <div class="config-row"><div class="pv-path" id="export-value">Папка не выбрана</div>${button('folder','Выбрать…')}</div>
   <p id="export-description">${move?'Файлы сменят папку и останутся в подборках и избранном. При совпадении имён оба файла останутся на месте.':'При совпадении имён к копии добавится номер. Оригиналы останутся на месте.'}</p><p id="export-extra" hidden></p>
   <div class="page-dialog-acts pv-actions"><button class="pcmd" data-act="exit">Отмена</button>${button('start',move?'Переместить':convert?'Экспортировать':'Копировать',true)}</div>`,
    'page-dialog pv-dialog export-dialog','[data-lib=folder]');
  $('[data-lib=start]').disabled=true;
 }
 function start(){
  if(!draft?.folder||!$('.export-dialog'))return;
  const limit=draft.convert?Number($('[data-export=limit]').value)*Number($('[data-export=kind]').value):0;
  transfer={token:draft.token,move:draft.move,done:false,total:draft.ids.length,completed:0,copied:0,skipped:0,missed:[],folder:draft.folder};
  if(draft.move)nativeApp.send('moveFiles',{token:draft.token});
  else nativeApp.send('galleryJob',{job:'export',ids:draft.ids,token:draft.token,limit});
  draft=null;
  progress();repaint();
 }
 function progress(){
  if(!transfer)return;
  const s=transfer;
  const done=s.done,heading=s.move?(done?(s.problem?'Не удалось переместить':s.skipped?'Перемещено не всё':'Перемещение завершено'):'Перемещение оригиналов'):done?(s.problem?'Ошибка копирования':s.canceled?'Копирование остановлено':s.skipped?'Скопировано не всё':'Копирование завершено'):'Копирование файлов';
  dialog(heading,`<p class="pv-path">${esc(s.folder)}</p>
   ${done?'':`<progress class="pv-progress" value="${s.completed}" max="${s.total}"></progress>
   <p role="status" class="export-detail">${s.completed} из ${s.total}</p>`}
   ${done?`<p>${s.problem?esc(s.problem):(s.move?'Перемещено '+s.copied+' из '+s.total:'Сохранено · '+s.copied)}${s.renamed?' · С новым именем '+s.renamed:''}${s.skipped?' · Пропущено '+s.skipped:''}</p>
    ${s.missed?.length?'<details><summary>Пропущенные файлы'+(s.skipped>s.missed.length?' · первые '+s.missed.length:'')+'</summary><div class="pv-warn scroll">'+esc(s.missed.join('\n'))+'</div></details>':''}`:''}
   <div class="page-dialog-acts pv-actions">${done?button('end','Готово',true):(s.move?'':button('stop-copy','Остановить'))+'<button class="pcmd primary" data-act="exit">В фоне</button>'}</div>`,
   'page-dialog pv-dialog export-running',done?'[data-lib=end]':'[data-act=exit]');
 }
 function accept(m){
  if(m.kind==='sourcesChanged'){
   if($('.source-dialog'))sources();
   if(deskPages.current()==='storage')deskPages.draw();
   return;
  }
  if(m.kind==='exportFolder'||m.kind==='moveFolder'){
   if(m.token!==draft?.token||!$('#export-value'))return;
   draft.folder=m.path;
   if(draft.move){
    const extra=$('#export-extra');extra.hidden=!m.attach;
    extra.textContent=m.attach?'Папка будет подключена к галерее вместе с остальными снимками и записями.':'';
    $('[data-lib=start]').textContent=m.attach?'Переместить и подключить':'Переместить';
   }
   const box=$('#export-value');
   box.title=m.path;box.setAttribute('aria-label',m.path);
   box.innerHTML=`<b>${esc(short(m.path))}</b><small>${esc(m.path)}</small>`;$('[data-lib=start]').disabled=false;return;
  }
  const current=[search,previous?.search].find(s=>s?.token===m.token);
  if(current){
   for(const id of m.matches||[])current.found.add(id);
   Object.assign(current,m);
   if(current===search&&visible()&&!layer.firstChild)repaint(!!m.matches?.length||m.done);
  }else if(m.token===transfer?.token){
   if(m.remap?.length){
    const keys=new Map(m.remap.map(o=>[o.old,o.id])),update=n=>keys.get(+n)??+n;
    const originals=Object.entries(nativeApp.disk('originals')||{}).map(([k,v])=>[update(k),update(v)]);
    nativeApp.disk('originals',Object.fromEntries(originals));
    for(const {old,id} of m.remap)if(gallery().selection.delete(old))gallery().selection.add(id);
   }
   Object.assign(transfer,m);
   if($('.export-running')){
    if(m.done)progress();
    else{$('.pv-progress').value=m.completed;$('.export-detail').textContent=m.completed+' из '+m.total}
   }else if(m.done)notify(m.problem||(transfer.move?'Перемещено · ':'Сохранено копий · ')+transfer.copied);
   repaint();
  }
 }
 function click(id,b){
  if(id==='sources')sources();
  else if(id==='retry'){hide();nativeApp.send('reloadGallery')}
  else if(id==='attach')nativeApp.send('source',{index:0});
  else if(id.startsWith('disconnect-')){
   const item=libraryV3.sources().find(n=>n.id===+id.split('-')[1]);
   if(item)nativeApp.send('source',{index:item.id,path:item.path});
  }else if(id==='lookup')lookup();
  else if(id==='clear-ocr'){stop();repaint(true)}
  else if(id==='stop-ocr')nativeApp.send('cancelJob',{job:'lookup'});
  else if(id==='back')back();
  else if(id==='folder'){
   if(draft.move){draft.folder='';$('[data-lib=start]').disabled=true;$('#export-value').textContent='Папка не выбрана';$('#export-extra').hidden=true}
   nativeApp.send(draft.move?'moveFolder':'exportFolder',{token:draft.token,ids:draft.ids});
  }
  else if(id==='start')start();
  else if(id==='stop-copy')nativeApp.send('cancelJob',{job:'export'});
  else if(id==='end'){transfer=null;hide();repaint()}
  else if(id==='transfer')progress();
 }
 function indexed(){
  if($('.source-dialog'))sources();
  if(visible()&&layer.firstChild&&!$('.date-pop')&&!$('.pop'))gallery().refreshLibrary();
 }
 return {info,click,accept,openExport,goToFile,back,reset,repaint,indexed,lookupJob,matches:id=>lookupJob()?.found.has(id),previous:()=>!!previous};
})();
