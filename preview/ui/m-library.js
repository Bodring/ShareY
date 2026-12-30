// One metadata file shared by the desktop gallery, classic tools and cleanup.
// Send only explicit changes. Missing drives and filtered-out rows are never deletions.
const libraryV3=(()=>{
 let snapshot=new Map(),loaded=false,legacy=null,importing=false,sources=[],offline=[],limited=false,lastImport='';
 const gallery=()=>deskPages.get('gallery');
 const model=()=>new Map([[0,{name:'',items:new Set(stars)}],...gallery().folders.map(a=>[a.id,{name:a.name,items:new Set(a.items)}])]);
 function migrate(local){
  if(local.stars?.length||local.albums?.length)legacy={stars:local.stars||[],albums:local.albums||[]};
 }
 function sync(){
  if(!loaded||!nativeApp.enabled('ShowRecent'))return;
  const now=model(),changes=[];
  for(const [bucket,{name,items}] of now){
   const prev=snapshot.get(bucket),old=prev?.items||new Set();
   const add=[...items].filter(id=>!old.has(id)),remove=[...old].filter(id=>!items.has(id));
   if(add.length||remove.length||prev?.name!==name)changes.push({bucket,name,add,remove});
  }
  if(changes.length){snapshot=now;nativeApp.send('library',{changes})}
 }
 function receive(m){
  sources=m.sources;
  const buckets=new Map(m.albums.map(a=>[a.id,{...a,items:new Set()}]));
  stars=new Set();
  for(const {id,mask} of m.marked){
   if(mask&1)stars.add(id);
   for(const [k,album] of buckets)if(mask&(1<<k))album.items.add(id);
  }
  const g=gallery();
  g.folders.splice(0,g.folders.length,...buckets.values());
  if(!buckets.has(g.state.folder))g.state.folder=null;
  loaded=true;snapshot=model();
  if(m.imported){
   importing=false;
   const ids=new Set(g.catalog().map(f=>f.id));
   legacy={stars:legacy.stars.filter(id=>!ids.has(id)),
      albums:legacy.albums.map(a=>({...a,items:a.items.filter(id=>!ids.has(id))})).filter(a=>a.items.length)};
   if(!legacy.stars.length&&!legacy.albums.length)legacy=null;
   nativeApp.persist();
  }else importing=false;
  if(m.damaged)notify('Не удалось прочитать подборки. Файл оставлен без изменений.');
  if(m.imported&&deskPages.current()==='gallery'&&!layer.firstChild)g.refreshLibrary();
 }
 function afterIndex(m){
  offline=m.offline||[];limited=!!m.limited;
  if(!legacy||m.preview||importing||!nativeApp.enabled('ShowRecent'))return;
  const ids=new Set(gallery().catalog().map(f=>f.id));
  const changes=[{bucket:0,add:legacy.stars.filter(id=>ids.has(id))},...legacy.albums.map(a=>({
    bucket:1,name:String(a.name).trim().slice(0,43),add:a.items.filter(id=>ids.has(id))
  }))].filter(x=>x.add.length||x.name&&legacy.albums.some(a=>a.name===x.name&&!a.items.length));
  const token=JSON.stringify(changes);
  if(!changes.length||token===lastImport)return;
  lastImport=token;importing=true;nativeApp.send('library',{changes,import:1});
 }
 function settings(){
  const on=nativeApp.enabled('ShowRecent'),days=nativeApp.number('ExpireDays');
  return deskPages.control('history','История и галерея',on,'При отключении поиск по файлам, сканирование и списки недавних приостанавливаются. Файлы сохраняются.','pv')+
   (on?`<button class="config-nav" data-lib="sources">${icon('folder-add')}<span>Папки галереи<small>${sources.length?'Дополнительных папок · '+sources.length:'Подключить папку для просмотра'}</small></span>${glyph('right')}</button><button class="config-nav" data-pv="expiry">${icon('recent')}<span>Хранение и очистка<small>${days?'В корзину через '+days+' дн. · избранное защищено':'Автоочистка выключена'}</small></span>${glyph('right')}</button>`:'');
 }
 function expiry(m){
  const d=m.days;
  dialog('Хранение и очистка',`<p>В корзину попадут только новые снимки ShareY без изменений. Избранное, видео и файлы из других папок останутся на месте.</p>
   <div class="config-row">Хранить снимки ${deskPages.pick('age',[[0,'Бессрочно'],[7,'7 дней'],[30,'30 дней'],[90,'90 дней']],d,'Срок хранения','pv')}</div>
   <div class="pv-warn" role="status"></div><div class="page-dialog-acts"><button class="pcmd" data-act="exit">Отмена</button><button class="pcmd primary" data-pv="apply-age">Применить</button></div>`,'page-dialog pv-dialog','.page-select select');
  const age=$('[data-pv=age]'),ok=$('[data-pv=apply-age]');
  const show=()=>{
   const days=+age.value;
   ok.disabled=days===nativeApp.number('ExpireDays')||days!==d;
   $('.pv-warn').textContent=!days?'Автоматическая очистка отключена.':m.total<0?'Не удалось прочитать журнал. Очистка недоступна.':m.total?'Сейчас подходят · '+m.total+'\n'+m.names.join('\n')+(m.total>m.names.length?'\n…':''):'Сейчас ни один снимок не подходит под это правило.';
   if(m.total<0&&days)ok.disabled=true;
  };
  show();
  age.onchange=()=>{ok.disabled=true;nativeApp.send('expiry',{days:+age.value})};
  ok.onclick=e=>{e.stopPropagation();if(+age.value===d){hide();nativeApp.apply({ExpireDays:d})}};
 }
 function click(id){
  if(id==='history')nativeApp.apply({ShowRecent:+!nativeApp.enabled('ShowRecent')});
  else if(id==='library'){deskPages.go('storage',{focus:false});requestAnimationFrame(()=>{$('[data-pv=history]')?.focus()})}
  else if(id==='expiry')nativeApp.send('expiry',{days:nativeApp.number('ExpireDays')});
 }
 return {receive,sync,afterIndex,migrate,settings,click,expiry,legacy:()=>legacy||{},sources:()=>sources,offline:()=>offline,limited:()=>limited};
})();
