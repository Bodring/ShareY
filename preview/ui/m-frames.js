
// Frame and hover experiments belong to the prototype chrome. The capture UI
// is a single persistent instance, so a comparison preserves its current state.
const entry=document.documentElement.dataset.entry;
const frameReview=entry==='frames',captureEntry=entry==='capture';
const frames=[
 {id:'original',name:'Исходный',note:'Рабочая область примыкает к краям окна'},
 {id:'inset',name:'Рамка',note:'Общая шапка и меню обрамляют рабочую область'},
 {id:'column',name:'Колонка',note:'Навигация во всю высоту, поиск над рабочей областью'},
 {id:'panes',name:'Шапка',note:'Общая шапка с поиском, отдельная панель под ней'},
 {id:'island',name:'Меню',note:'Поиск в меню сразу после «Пипетки», панель во всю высоту'},
 {id:'bar',name:'В одну строку',note:'Заголовок и команды в шапке, поиск в боковом меню'}
];
const defaultFrame=entry==='base'?'original':'inset';
let frameStyle=defaultFrame,areaTone='quiet';
const framePicker=$('#frame-picker'),tonePicker=$('#area-tone');
const frameKey=i=>['M','M1','M2','M3a','M3b','M4'][i];
const frameDigits='012334';
const floatingRail=()=>layout==='M'&&(captureEntry||['panes','island'].includes(frameStyle));
if(!captureEntry)frames.forEach(({id,name,note},i)=>{
 framePicker.append(new Option(frameKey(i)+' · '+name,id));
 const tab=document.createElement('button');
 tab.type='button';tab.dataset.frame=id;tab.title=note+' · '+frameDigits[i]+(frameDigits[i]==='3'?' меняет M3a и M3b':'');
 tab.setAttribute('aria-label',frameKey(i)+' · '+name);
 tab.innerHTML='<i aria-hidden="true"></i><b>'+frameKey(i)+'</b><span>'+name+'</span>';
 $('#frame-tabs').append(tab);
});
function syncFrameUrl(){
 const bits=[layout,theme];
 if(layout==='M'&&(frameStyle!==defaultFrame||areaTone!=='quiet'||frameReview)){
  bits.push(frameStyle);if(areaTone!=='quiet')bits.push(areaTone);
 }
 history.replaceState(null,'','#'+bits.join('-'));
}
function syncFrameChrome(){
 const active=layout==='M';
 const style=active?frameStyle:'original';
 app.dataset.frame=style;
 app.dataset.tone=active?areaTone:'quiet';
 const top=$('.dock-heading'),body=$('.fit-heading .fold-clip'),heading=$('.j-head');
 const merged=style==='bar'&&desk.offsetWidth>=638&&body&&!selecting;
 const target=merged?top:body;
 if(heading&&target&&heading.parentElement!==target)target.append(heading);
 app.classList.toggle('merged',!!merged);
 const bar=$('.titlebar');
 const brand=$('.brand'),fold=$('[data-act=fold]'),navTop=$('.nav-top');
 if(bar&&navTop&&fold&&brand){
  // Leave the fold target in the same parent on both sides of Ctrl+B.
  const home=style==='island'?navTop:bar;
  if(fold.parentElement!==home||brand.parentElement!==home)home.prepend(fold,brand);
 }
 // Header and body share a guide, including when the content hits its maximum width.
 if((style==='column'||merged)&&$('.j-main')){
  const main=$('.j-main');
  const guide=(main.getBoundingClientRect().left-bar.getBoundingClientRect().left)/frameRatio+parseFloat(getComputedStyle(main).paddingLeft);
  app.style.setProperty('--work-start',guide.toFixed(2)+'px');
 }
 syncRailDetails();
}
function syncFinder(){
 const list=$('.quicklinks'),anchor=$('.dock-heading');
 if(!list||!anchor)return;
 const side=layout==='M'&&['island','bar'].includes(frameStyle);
 const type=side?'side':layout==='M'?'field':'button';
 const prev=app.querySelector('.finder,.rail-search');
 if(prev?.dataset.kind!==type){
  prev?.remove();
  if(side)list.insertAdjacentHTML('beforeend',`<button class="rail-search" data-kind="side" data-act="search" aria-label="Поиск команд и снимков" aria-keyshortcuts="Control+K" aria-haspopup="dialog">${icon('tool-magnify')}<span>Поиск</span><kbd>Ctrl+K</kbd></button>`);
  else if(type==='field')anchor.insertAdjacentHTML('afterend',`<label class="finder command-field" data-kind="field">${glyph('search')}<input data-act="search" class="header-input" type="search" autocomplete="off" spellcheck="false" role="combobox" aria-label="Поиск команд и снимков" aria-keyshortcuts="Control+K" aria-autocomplete="list" aria-expanded="false" placeholder="Поиск команд и снимков">${press('Ctrl K')}</label>`);
  else anchor.insertAdjacentHTML('afterend',`<button class="finder" data-kind="button" data-act="search" aria-keyshortcuts="Control+K" aria-label="Поиск команд и снимков">${glyph('search')}<span class="trim">Поиск команд и снимков</span>${press('Ctrl K')}</button>`);
 }
 const field=$('.header-input');
 if(field&&deskPages?.syncFinderHint)deskPages.syncFinderHint();
 else if(field)field.placeholder=desk.offsetWidth<710?'Поиск':'Поиск команд и снимков';
 (app.querySelector('.finder,.rail-search')).inert=!!selecting;
}
function syncRailDetails(){
 syncFinder();
 const rail=$('.rail');if(!rail)return;
 const special=floatingRail();
 rail.classList.toggle('unified-settings',special);
 const button=rail.querySelector('[data-act=custom]');
 if(!button)return;
 const caption=special?'Настройки':expandedSettings?'Свернуть настройки':'Настройки';
 const text=button.querySelector('span');
 if(text.textContent!==caption)text.textContent=caption;
 button.setAttribute('aria-label',special&&expandedSettings&&!isSlim()?'Свернуть настройки':caption);
 if(special&&isSlim())button.setAttribute('aria-haspopup','menu');else button.removeAttribute('aria-haspopup');
 const expanded=expandedSettings&&(!special||!isSlim());
 button.setAttribute('aria-expanded',String(expanded));
 rail.classList.toggle('section-open',!!(special&&expanded));
 rail.classList.toggle('settings-menu',special&&isSlim());
 const list=rail.querySelector('.navscroll');
 if(list){
  list.hidden=special?!expanded:foldGroup;
 }
 deskPages?.syncNav();
}
function railSettingsMenu(origin){
 const ids=deskPages.nav.list('prefs');
 const rows=ids.map((id,i)=>(id==='classic'&&i>0?rule:'')+btn(id,id==='settings'?'Общие':null)).join('');
 menu(origin,rows,'Настройки');
 const p=$('.pop');if(!p)return;
 const r=origin.getBoundingClientRect(),d=desk.getBoundingClientRect();
 const left=($('.railHost').getBoundingClientRect().right-d.left)/frameRatio+5;
 p.style.left=Math.min(left,desk.clientWidth-p.offsetWidth-8)+'px';
 p.style.top=Math.max(7,(r.bottom-d.top)/frameRatio-p.offsetHeight)+'px';
 p.classList.add('rail-menu');
}
function updateFrameTools(){
 const modern=layout==='M',idx=frames.findIndex(x=>x.id===frameStyle);
 framePicker.value=frameStyle;tonePicker.value=areaTone;
 framePicker.hidden=!modern||frameReview;
 tonePicker.hidden=!frameReview;
 all('#frame-tabs button').forEach(b=>b.setAttribute('aria-pressed',String(b.dataset.frame===frameStyle)));
 $('#hint').textContent=frameReview?frames[idx].note:hints[layouts.indexOf(layout)];
 if(frameReview)document.title='ShareY · '+frameKey(idx)+' · '+frames[idx].name;
}
function changeFrame(next){
 if(captureEntry)return;
 if(layout!=='M'||busy||!frames.some(f=>f.id===next))return;
 hideContext();hide(false);
 frameStyle=next;syncFrameChrome();updateFrameTools();syncFrameUrl();
 if(beforeFormat){
  for(const n of all('.meter input'))updateMeter(n);
  drawerScroll(true,false);
 }
}
function changeAreaTone(value){
 if(layout!=='M')return;
 areaTone=value==='accent'?'accent':'quiet';app.dataset.tone=areaTone;
 tonePicker.value=areaTone;syncFrameUrl();
}
$('#frame-tabs').addEventListener('click',e=>{
 const b=e.target.closest('[data-frame]');if(b)changeFrame(b.dataset.frame);
});
framePicker.onchange=()=>changeFrame(framePicker.value);
tonePicker.onchange=()=>changeAreaTone(tonePicker.value);
document.addEventListener('keydown',e=>{
 if(!frameReview||e.defaultPrevented||e.repeat||e.altKey||e.metaKey||e.ctrlKey||e.shiftKey||layer.firstChild||busy||selecting||e.target.closest('input,textarea,[contenteditable=true]'))return;
 if(e.code==='KeyH'){e.preventDefault();changeAreaTone(areaTone==='quiet'?'accent':'quiet');return}
 if(!/^[0-4]$/.test(e.key))return;
 const chosen=e.key==='3'&&frameStyle==='panes'?'island':frames[frameDigits.indexOf(e.key)].id;
 e.preventDefault();changeFrame(chosen);
});
if(frameReview){
 $('#choices').hidden=true;
 $('#disclosure').textContent='0–4  Окно　 ·　 3  M3a / M3b　 ·　 H  Подсветка　 ·　 F1  Справка';
 $('.lab-name small').textContent='Окно';
}
