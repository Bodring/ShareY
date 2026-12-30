
lookPanel=(()=>{
 const modes=[
  ['inset','Рамка','Рабочая область с отступами'],
  ['column','Колонка','Меню во всю высоту окна'],
  ['panes','Отдельное меню','Панель под общей шапкой']
 ];
 const accents=[
  ['auto','По теме'],['iris','Сиреневый','#b59bff','#7046bc'],['blue','Синий','#72b0ff','#1767b3'],
  ['cyan','Бирюзовый','#55d3c8','#07736f'],['mint','Зелёный','#85d89b','#267444'],
  ['gold','Янтарный','#ffc467','#965907'],['coral','Коралловый','#ff9486','#b53f31'],['pink','Розовый','#f995ca','#ab3076']
 ];
 const schemes=[['dark','Тёмная'],['light','Светлая'],['system','Как в системе']];
 /*STATE*/
 /*PALETTE*/
 /*OPTIONS*/
 function mini(id){
  const side=id==='panes',col=id==='column',inset=id==='inset',x=side?51:47;
  return `<svg aria-hidden="true" class="layout-mini" viewBox="0 0 192 96" fill="none">
   <rect width="192" height="96" fill="var(${inset?'--mini-frame':'--mini-page'})"/>
   ${inset?'<rect x="44" y="15" width="144" height="77" rx="5" fill="var(--mini-page)" stroke="var(--mini-line)" stroke-width=".6"/>':side?'<rect x="4" y="15" width="42" height="77" rx="5" fill="var(--mini-nav)" stroke="var(--mini-line)" stroke-width=".6"/>':'<rect width="44" height="96" fill="var(--mini-frame)"/><path d="M44 0v96M44 14h148" stroke="var(--mini-line)" stroke-width=".7"/>'}
   <path d="M7 5h5v5H7zM9 5v5" stroke="currentColor" stroke-width=".8" opacity=".8"/>
   <path d="M17 5l2 2 2-2m-2 2v3" stroke="var(--accent)" stroke-width="1.7" stroke-linecap="round"/>
   <rect x="24" y="6" width="13" height="3" rx="1" fill="currentColor" opacity=".7"/>
   <rect x="${col?96:74}" y="4.5" width="44" height="6" rx="2" fill="var(--mini-line)"/>
   <path d="M170 7h.1m7 0h.1m7 0h.1" stroke="currentColor" stroke-linecap="round" stroke-width="2" opacity=".55"/>
   <g transform="translate(${side?8:4} 19)" fill="currentColor">
    <rect width="34" height="8" rx="2" fill="var(--accent)" opacity=".34"/>
    <path d="M5 4h.2m0 9h.2m0 9h.2m0 9h.2m0 27h.2m0 9h.2" stroke="var(--accent)" stroke-width="2.6" stroke-linecap="round"/>
    <path d="M10 4h11M10 13h18M10 22h12M10 31h10M10 58h17M10 67h14" stroke="currentColor" stroke-width="2.3" stroke-linecap="round" opacity=".51"/>
   </g>
   <g transform="translate(${x+6} 23)">
    <rect width="23" height="4" rx="1" fill="currentColor" opacity=".84"/>
    <rect x="102" width="23" height="5" rx="1.5" fill="var(--accent)" opacity=".33"/>
    <rect y="10" width="125" height="41" rx="4" fill="var(--mini-control)"/>
    <rect x="6" y="18" width="20" height="3" rx="1" fill="currentColor" opacity=".76"/>
    <rect x="6" y="28" width="22" height="6" rx="1.8" fill="var(--accent)"/>
    <image href="${illustrationURL}" x="31" y="10" width="42" height="31" preserveAspectRatio="xMidYMid slice"/>
    <linearGradient id="fade-${id}" x1="0" x2="1"><stop stop-color="var(--mini-control)"/><stop offset="1" stop-color="var(--mini-control)" stop-opacity="0"/></linearGradient>
    <rect x="31" y="10" width="19" height="31" fill="url(#fade-${id})"/>
    <rect x="47" y="15" width="21" height="20" stroke="white" stroke-width=".7"/>
    <path d="M79 18h.1m0 15h.1" stroke="var(--accent)" stroke-width="3.5" stroke-linecap="round"/>
    <path d="M85 18h20m-20 15h17" stroke="currentColor" stroke-width="2.8" stroke-linecap="round" opacity=".53"/>
    <path d="M74 25h51M0 41h125" stroke="var(--mini-line)" stroke-width=".7"/>
    <path d="M6 46h18m14 0h15m13 0h18m15 0h17" stroke="currentColor" stroke-width="2" stroke-linecap="round" opacity=".32"/>
    <path d="M3 59h26m7 0h23m7 0h24m7 0h25" stroke="var(--mini-control)" stroke-width="6" stroke-linecap="round"/>
   </g>
  </svg>`;
 }
 function html(){
  const {group,heading}=deskPages;
  const layouts=modes.map(([id,label,description])=>`<button role="radio" class="layout-option" data-shell="${id}" aria-label="${label}. ${description}"><span class="layout-img">${mini(id)}</span><span class="layout-name">${label}${glyph('check')}</span><small>${description}</small></button>`).join('');
  const colors=accents.map(([id,label])=>`<button class="accent-option" data-accent="${id}" role="radio" aria-label="${label}" title="${label}"><span>${glyph('check')}</span>${id==='auto'?label:''}</button>`).join('');
  return `<div class="page-scroll look-content scroll"><div class="page-width look-panel">
   ${heading('Внешний вид','<button class="pcmd" data-look="preview">'+icon('capture-monitor')+'Предпросмотр</button>')}
   <h2 id="layout-heading">Компоновка окна</h2>
   <div class="look-layouts" role="radiogroup" aria-labelledby="layout-heading">${layouts}</div>
   <div class="bar-header section-gap"><h2 id="palette-heading">Цветовая тема</h2>${group('Режим интерфейса',schemes,state.scheme,'scheme')}</div>
   ${paletteControls()}
   <div class="look-row accent-row"><h2 id="accent-heading">Цвет акцента</h2><div role="radiogroup" aria-labelledby="accent-heading" class="look-accents">${colors}</div><button class="pcmd own-color" data-look="palette" title="Акцент, фон и текст"><span>${icon('appearance')}</span>Своя палитра…</button></div>
   <div class="look-row"><div><h2>Связать день и ночь</h2><small class="look-link-note"></small></div><button role="switch" aria-label="Связать день и ночь" data-look="linked" class="pref-toggle"><i aria-hidden="true"></i></button></div>
   <div class="look-row"><div><h2>Подсветка области</h2><small>При наведении на «Снимок области»</small></div>${group('Подсветка области',[['quiet','Только рамка'],['accent','Рамка и фон']],state.tone,'tone')}</div>
   ${optionsUI()}
   </div></div>
   <footer class="page-footer"><div class="page-width"><button class="pcmd plain look-reset" data-look="reset">${icon('refresh')}Сбросить оформление</button>${space}<button class="pcmd" data-look="cancel">Отмена</button><button class="pcmd primary" data-look="save">Готово</button></div></footer>`;
 }


 const map={shell:'frame',palette:'color',scheme:'scheme',accent:'accent',tone:'tone'};
 function paint(){
  if(!$('.look-panel'))return;
  paintColors();paintOptions();
  for(const b of all('.look-panel [role=radio]')){
   const prop=Object.keys(map).find(k=>k in b.dataset),value=b.dataset[prop],chosen=String(state[map[prop]])===value&&!(prop==='accent'&&state.custom);
   if(!prop)continue;
   b.tabIndex=chosen||prop==='accent'&&state.custom&&value==='auto'?0:-1;b.setAttribute('aria-checked',chosen);
   if(prop==='palette'){
    const sample=base(+value);
    ['text','accent','base'].forEach(n=>b.style.setProperty('--sample-'+n,sample[n]));
   }
   if(prop==='accent')b.style.setProperty('--swatch',value==='auto'?base(theme).accent:accents.find(a=>a[0]===value)[2+scheme()]);
  }
  $('[data-look=reset]').disabled=equal({...defaults,library:state.library},state);
 }
 function apply(){
  setVars();appearance();applyWindowOptions();syncFrameChrome();paint();
  if(beforeFormat)for(const n of all('.meter input'))updateMeter(n);
 }
 media.addEventListener('change',()=>{
  if(state.scheme==='system'){switchSide('system');apply()}
 });
 /*LIVE*/
 function routeAction(id){
  if(!ids[id])return false;
  const b=$('.look-panel [data-'+ids[id]+'][aria-checked=true]');
  b?.focus({preventScroll:true});b?.scrollIntoView({block:'center'});return true;
 }
 function beforeLeave(id){
  if(equal(state,prior)){prior=null;syncZoom('cancel');return false}
  dialog('Сохранить оформление?',`<p>Изменения будут видны во всех разделах ShareY.</p><div class="page-dialog-acts">${btn('exit','Остаться','pcmd',{ic:''})}<button class="pcmd" data-look="cancel" data-next="${esc(id)}">Не сохранять</button><button class="pcmd primary" data-look="save" data-next="${esc(id)}">Сохранить</button></div>`,'page-dialog');
  return true;
 }
 function keys(e){
  if(e.key==='Escape'){close(false);return true}
  if(e.ctrlKey&&e.key==='Enter'){close(true);return true}
  return false;
 }
 deskPages.register('look',{html,action,enter(){prior=structuredClone(state);showAll=state.color>9},mount:paint,layerKeys,routeAction,beforeLeave,keys,leave(){if(prior){state=prior;prior=null;apply();syncZoom('cancel')}},
  help:()=>[
    'Выберите компоновку, тему, акцент и подсветку при наведении. Нажмите «Предпросмотр», чтобы увидеть экран захвата. Esc вернёт вас к настройкам.',
    '«Готово» сохранит оформление в профиле Preview. «Отмена» вернёт прежние настройки.'
  ]});
 function quickScheme(value){
  if(!schemes.some(x=>x[0]===value))return;
  switchSide(value);apply();if(!prior)save();
 }
 return {previewKeys,zoomInfo,nativeOptions,receive,accessibility,quickScheme,restore,fromEngine,active,palette,config:()=>structuredClone(state),searchIds:Object.keys(ids),synonyms};
})();
