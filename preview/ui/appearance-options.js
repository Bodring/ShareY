 const titles=[['full','ShareY · Preview'],['name','ShareY'],['mark','Только логотип'],['hide','Скрыть']];
 const typefaces=[[11,'Inter','Inter'],[0,'Системный','"Segoe UI"'],[16,'IBM Plex Sans','IBMPlexSans'],[5,'Tahoma','Tahoma'],[10,'Microsoft YaHei UI','"Microsoft YaHei UI"'],[25,'IBM Plex Mono','IBMPlexMono'],[18,'Ubuntu Mono','UbuntuMono'],[19,'JetBrains Mono','JetBrainsMono']];
 const languages=[[0,'Русский'],[1,'English'],[2,'Deutsch'],[3,'Español'],[4,'Français'],[5,'简体中文']];
 const facesFor=lang=>typefaces.filter(([id])=>lang===5?id===0||id===10:id!==10);
 const fontName=face=>(typefaces.find(([id])=>id===face)?.[2]||'Inter')+',"Segoe UI","Microsoft YaHei UI",sans-serif';
 const packDemo=['capture','region','capture-window','capture-monitor','recent','eyedropper','tool-arrow','tool-freehand','tool-text'];
 let lastZoom=0,visibleZoom=null,unavailablePack=false,startingPack=0;
 function readWindowOptions(c){
  state.language=languages.some(([n])=>n===+c.LanguageId)?+c.LanguageId:0;
  state.face=facesFor(state.language).some(([n])=>n===+c.FontIndex)?+c.FontIndex:state.language===5?0:11;
  state.scale=+c.Scale>=75&&+c.Scale<=200?+c.Scale:100;
  unavailablePack=+c.IconPack===2;
  startingPack=state.pack=styleNames.some(([n])=>n===+c.IconPack)?+c.IconPack:0;
 }
 function nativeOptions(){
  const data={Scale:state.scale,LanguageId:state.language,FontIndex:state.face};
  if(+nativeApp.config().FontIndex!==state.face)data.HeadingFontIndex=state.face;
  if(state.pack!==startingPack){
   data.IconPack=state.pack;startingPack=state.pack;unavailablePack=false;
  }
  return data;
 }
 function syncZoom(mode){
  if(lastZoom===state.scale&&mode==='trial')return;
  lastZoom=state.scale;nativeApp.send('zoom',{percent:state.scale,mode});
 }
 function zoomInfo(actual){
  visibleZoom=actual;
  const msg=$('.actual-scale');
  if(msg)msg.textContent=actual!==state.scale?'На этом экране помещается '+actual+'%':'75–200% · Alt + 0';
 }
 function applyWindowOptions(){
  desk.dataset.title=state.title;
  desk.style.fontFamily=fontName(state.face);
  desk.dataset.face=state.face;
  setIconPack(state.pack);
  if(lastZoom!==state.scale)syncZoom(prior?'trial':'load');
  applyLanguage(state.language);
 }
 const iconsFor=mode=>packDemo.map(key=>art(key,mode,true)).join('');
 const availableFonts=()=>deskPages.pick('face',facesFor(state.language),state.face,'Шрифт интерфейса','appearance');
 function optionsUI(){
  const select=(id,items,label)=>deskPages.pick(id,items,state[id],label,'appearance');
  return `<div class="look-row"><h2>Заголовок окна</h2>${select('title',titles,'Заголовок окна')}</div>
   <div class="look-row"><div><h2>Масштаб интерфейса</h2><small class="actual-scale">Alt + 0 · Вернуть 100%</small></div>
    <div class="scale-tools"><button class="pcmd plain" data-window-scale="100" title="Вернуть 100% · Alt + 0">Вернуть 100%</button>
    <div class="scale-value">
    <button data-window-scale="-1" aria-label="Уменьшить масштаб">${glyph('minus')}</button>
    <label><input class="interface-size" aria-label="Масштаб интерфейса" type="number" min="75" max="200" step="1" inputmode="numeric" value="${state.scale}">%</label>
    <button data-window-scale="1" aria-label="Увеличить масштаб">${glyph('add')}</button></div></div></div>
   <div class="look-row row-packs"><div><h2>Значки</h2><small class="pack-strip"></small></div>
   <button class="pcmd" data-look="packs"><span></span>${down}</button></div>
   <div class="look-row"><h2>Язык интерфейса</h2>${select('language',languages,'Язык интерфейса')}</div>
   <div class="look-row font-row"><h2>Шрифт интерфейса</h2><span class="look-font">${availableFonts()}</span>
    <div class="type-specimen"><div><b>Галерея</b><small>Снимки и записи экрана</small></div>${space}<div class="trim">Северное сияние · декабрь 2026.png</div><small>1 280 × 720</small></div>
   </div>`;
 }
 function paintOptions(){
  const field=$('.interface-size');if(!field)return;
  const now=String(state.scale);
  if(field.value!==now)field.value=now;
  field.onfocus=()=>field.select();
  field.onchange=()=>resize(+field.value||state.scale);
  field.onkeydown=e=>{
   if(e.key==='Enter'){e.preventDefault();resize(+field.value||state.scale);field.select()}
   if(e.key==='ArrowUp'||e.key==='ArrowDown'){
    e.preventDefault();resize((+field.value||state.scale)+(e.key==='ArrowDown'?-1:1)*(e.shiftKey?1:5));
   }
  };
  for(const button of all('[data-window-scale]')){
   const n=+button.dataset.windowScale;
   button.disabled=n===100?state.scale===100:n<0?state.scale<=75:state.scale>=200;
  }
  zoomInfo(visibleZoom||state.scale);
  const family=$('[data-appearance=face]');
  if(!family||!Array.from(family.options).some(o=>+o.value===state.face)||family.options.length!==facesFor(state.language).length)
   $('.look-font').innerHTML=availableFonts();
  for(const sel of all('[data-appearance]')){
   const k=sel.dataset.appearance;sel.value=state[k];
   sel.onchange=()=>{
    state[k]=k==='title'?sel.value:+sel.value;
    if(k==='language'&&!facesFor(state.language).some(([id])=>id===state.face))state.face=state.language===5?10:11;
    apply();
   };
  }
  const pack=styleNames.find(([id])=>id===state.pack);
  $('[data-look=packs] span').textContent=pack[1];
  $('.pack-strip').innerHTML=iconsFor(state.pack);
  $('.pack-strip').title=pack[1];
 }
 function resize(value){
  if(!Number.isFinite(value))return;
  state.scale=Math.max(75,Math.min(200,Math.round(value)));
  if(prior)apply();else{syncZoom('save');nativeApp.apply({Scale:state.scale})}
 }
 function packDialog(){
  const rows=styleNames.map(([k,name])=>`<button role="radio" aria-checked="${state.pack===k}" tabindex="${state.pack===k?0:-1}" data-use-pack="${k}"><b>${name}</b><span class="pack-strip">${iconsFor(k)}</span>${glyph('check')}</button>`).join('');
  const external=unavailablePack?'<p>Пользовательский набор доступен в классическом окне. В Preview показан классический набор.</p>':'';
  dialog('Значки',`<div role="radiogroup" class="pack-grid" aria-label="Значки">${rows}</div>
   <small class="pack-info">Windows · Segoe использует линейные замены для фигур, части инструментов разметки и команд без системного символа.</small>${external}`,'page-dialog packs-dialog','[data-use-pack][aria-checked=true]');
 }
 function optionLayerKeys(e){
  const b=e.target.closest('[data-use-pack]');
  if(!b||!['ArrowDown','ArrowUp','ArrowLeft','ArrowRight','Home','End'].includes(e.key))return false;
  const list=all('[data-use-pack]'),i=list.indexOf(b),n=list.length;
  const next=e.key==='Home'?0:e.key==='End'?n-1:(i+(['ArrowDown','ArrowRight'].includes(e.key)?1:-1)+n)%n;
  list[next].focus();return true;
 }
 function optionAction(d){
  if(d.look==='packs'){packDialog();return true}
  if('usePack' in d){state.pack=+d.usePack;hide();apply();return true}
  if('windowScale' in d){
   const n=+d.windowScale;
   resize(n===100?100:state.scale+5*n);return true;
  }
  return false;
 }
 document.addEventListener('keydown',e=>{
  if(e.altKey&&!e.ctrlKey&&!e.metaKey&&!e.shiftKey&&(e.code==='Digit0'||e.code==='Numpad0')&&!deskPages.paused()&&!$('.bind-dialog')){
   e.preventDefault();e.stopImmediatePropagation();resize(100);
  }
 },true);
 function applyLanguage(value){i18n.choose(value)}
