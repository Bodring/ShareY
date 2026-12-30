 const paletteFields=[['custom','Акцент','accent'],['paper','Фон','base'],['ink','Текст','text']];
 const hex=value=>{
  const s=value.trim().replace(/^#/,'');
  if(!/^(?:[\da-f]{3}|[\da-f]{6})$/i.test(s))return '';
  return '#'+(s.length===3?s.replace(/./g,'$&$&'):s).toLowerCase();
 };
 function colorButtons(){
  const list=[5,0,1,2,3,4,6,7,8,9];
  if(showAll)list.push(...themes.map((_,i)=>i).slice(10));
  else if(state.color>9)list[9]=state.color;
  return list.map(i=>`<button class="theme-option" role="radio" data-palette="${i}"><span class="theme-sample"><i></i><i></i><i></i></span>${esc(family(i))}${glyph('check')}</button>`).join('');
 }
 function savedColors(){
  if(!state.library.length)return '';
  return `<h3>Мои темы</h3><div class="own-list">${state.library.map((entry,i)=>{
   const p=entry.pair[scheme()],t=palette(p.color,scheme(),p);
   return `<div class="own-theme"><button data-library="${i}" title="${esc(entry.name)}" aria-pressed="${equal(entry.pair,asPair())}"><span class="theme-sample" style="--sample-text:${t.text};--sample-accent:${t.accent};--sample-base:${t.base}"><i></i><i></i><i></i></span><span class="trim">${esc(entry.name)}</span></button><button data-remove-theme="${i}" title="Удалить из моих тем" aria-label="Удалить из моих тем">${glyph('close')}</button></div>`;
  }).join('')}</div>`;
 }
 function paletteControls(){
  return `<div class="look-colors" role="radiogroup" aria-labelledby="palette-heading">${colorButtons()}</div>
   <div class="family-controls"><button class="pcmd plain" data-look="all" aria-expanded="${showAll}">${showAll?'Свернуть':'Все темы'}${down}</button>${space}<button class="pcmd plain" data-look="name">${icon('save')}Сохранить тему</button></div>
   <div class="my-palettes">${savedColors()}</div>`;
 }
 function paintColors(force=false){
  const cards=$('.look-colors');
  if(!cards)return;
  if(force||!cards.querySelector('[data-palette="'+theme+'"]'))cards.innerHTML=colorButtons();
  const expand=$('[data-look=all]');
  expand.setAttribute('aria-expanded',showAll);expand.firstChild.textContent=showAll?'Свернуть':'Все темы';
  $('.my-palettes').innerHTML=savedColors();
  const other=$('.look-link-note');
  other.textContent=state.linked?'Общая тема и акцент для обеих схем':(scheme()?'Тёмная':'Светлая')+' · '+family(state.other.color);
  const toggle=$('[data-look=linked]');toggle.setAttribute('aria-checked',state.linked);
  const swatch=$('[data-look=palette].own-color');
  swatch.setAttribute('aria-pressed',!!state.custom);
  swatch.querySelector('span').style.background=state.custom||'';
 }
 function themeDialog(){
  const known=state.library.find(item=>equal(item.pair,asPair()));
  dialog('Сохранить тему',`<p>Обе схемы появятся в списке «Мои темы» после нажатия «Готово».</p>
   <label class="own-name">Название<input type="text" class="own-title" maxlength="48" placeholder="Моя тема" value="${esc(known?.name||'')}"></label>
   <small class="own-status" role="status"></small><div class="page-dialog-acts"><button class="pcmd" data-act="exit">Отмена</button>
    <button class="pcmd" data-look="clone" hidden>Сохранить копию</button><button class="pcmd primary" data-look="store">Сохранить</button>
   </div>`,'page-dialog palette-name','.own-title');
  const name=$('.own-title');name.select();
  name.oninput=()=>{
   const taken=exists(name.value.trim())>=0;
   $('[data-look=store]').disabled=!name.value.trim();
   $('[data-look=store]').textContent=taken?'Обновить':'Сохранить';
   $('[data-look=clone]').hidden=!taken;
   $('.own-status').textContent=taken?'Такое название уже есть. Можно заменить цвета или создать отдельную копию.':'';
  };
  name.oninput();
 }
 const exists=name=>state.library.findIndex(t=>t.name.toLowerCase()===name.toLowerCase());
 function remember(copy){
  let name=$('.own-title').value.trim();
  if(!name)return;
  const pos=exists(name);
  if(copy){
   const label=name.slice(0,38).trim();
   for(let i=2;exists(name)>=0;i++)name=label+' ('+i+')';
  }
  const item={name,pair:asPair(),linked:state.linked};
  if(!copy&&pos>=0)state.library[pos]=item;else state.library.push(item);
  hide();paint();
 }
 function removeSaved(i){
  const item=state.library[i];if(!item)return;
  dialog('Удалить тему?',`<p>«${esc(item.name)}» исчезнет из списка. Цвета окна сохранятся.</p><div class="page-dialog-acts"><button class="pcmd" data-act="exit">Отмена</button><button class="pcmd" data-remove-saved="${i}">Удалить</button></div>`,'page-dialog');
 }
 function libraryAction(d){
  if('library' in d){
   const item=state.library[+d.library];if(!item)return false;
   Object.assign(state,current(item.pair[scheme()]),{other:current(item.pair[1-scheme()]),linked:!!item.linked});
   apply();$('[data-library="'+d.library+'"]')?.focus({preventScroll:true});return true;
  }
  if('removeTheme' in d){removeSaved(+d.removeTheme);return true}
  if('removeSaved' in d){state.library.splice(+d.removeSaved,1);hide(false);paint();$('[data-look=name]')?.focus({preventScroll:true});return true}
  return false;
 }
 let draft=null,sampling='';
 function editColors(focus='custom'){
  const t=palette(theme);
  sampling='';draft=current(state);
  const rows=paletteFields.map(([id,label,k])=>`<div class="paint-row">
   <label for="code-${id}">${label}</label>
   <div class="hex-edit"><span class="color-open"><input type="color" aria-label="${label}" value="${t[k]}" data-native-color="${id}"></span><input type="text" id="code-${id}" data-hex="${id}" spellcheck="false" maxlength="12" autocomplete="off" value="${t[k].toUpperCase()}">
   <button data-copy-hex="${id}" aria-label="Скопировать HEX" title="Скопировать HEX">${icon('copy')}</button></div>
   <button class="pcmd" data-sample-hex="${id}" aria-label="Выбрать цвет с экрана" title="Выбрать цвет с экрана">${icon('eyedropper')}</button></div>`).join('');
  dialog('Своя палитра',`<div class="swatch-demo">
    <div class="sample-side"><span>${icon('capture')}Захват</span><span>${icon('recent')}Галерея</span></div>
    <div class="sample-card"><span><b>Снимок области</b><small>Файл и буфер</small></span><b>Выделить</b></div>
   </div>
   <div class="paint-fields">${rows}</div>
   <div class="paint-scores" aria-live="polite"><span></span><span></span></div>
   <div class="paint-warning" role="status" hidden><span></span><button class="pcmd" data-look="legible">Подобрать цвета</button></div>
   <div class="page-dialog-acts"><button data-look="resetColors" class="pcmd plain">Вернуть цвета темы</button>${space}<button class="pcmd" data-act="exit">Отмена</button><button class="pcmd primary" data-look="setColors">Применить</button></div>`,'page-dialog palette-edit','#code-'+focus);
  for(const el of all('[data-hex]')){
   const id=el.dataset.hex;
   el.onfocus=()=>el.select();
   el.oninput=()=>recheck(id);
   el.onblur=()=>{if(hex(el.value))el.value=hex(el.value).toUpperCase()};
   $('[data-native-color="'+id+'"]').oninput=e=>replaceColor(id,e.target.value);
  }
  recheck();$('#code-'+focus).select();
 }
 function receive(n){
  const color=fromBgr(+n);
  if(sampling&&$('.palette-edit')&&color)replaceColor(sampling,color);
  sampling='';
 }
 function replaceColor(id,value){
  const field=$('#code-'+id);
  field.value=value.toUpperCase();recheck(id);
 }
 function recheck(changed){
  let valid=true;
  for(const [k] of paletteFields){
   const box=$('#code-'+k),v=hex(box.value);
   box.setAttribute('aria-invalid',!v);
   $('[data-copy-hex="'+k+'"]').disabled=!v;
   if(!v){valid=false;continue}
   $('[data-native-color="'+k+'"]').value=v;
   if(changed===k){
    const prop=paletteFields.find(f=>f[0]===k)[2];
    if(k==='custom')draft.accent='auto';
    draft[k]=base(draft.color)[prop].toLowerCase()===v?'':v;
   }
  }
  const t=palette(draft.color,scheme(),draft),s=surfaces(t);
  const on=contrast(t.accent,'#ffffff')>=4.5?'#ffffff':'#000000';
  const host=$('.swatch-demo');
  for(const [k,v] of Object.entries({base:t.base,card:s.card,sel:s.chosen,accent:t.accent,on,ink:t.text,hint:s.subtle,mark:s.mark}))host.style.setProperty('--demo-'+k,v);
  const labels=all('.paint-scores span');
  labels[0].textContent='Текст  '+s.primary.toFixed(1)+' ∶ 1';
  labels[1].textContent='Подписи  '+s.secondary.toFixed(1)+' ∶ 1';
  const unreadable=s.primary<4.5||s.secondary<4.5;
  const warning=$('.paint-warning');
  warning.hidden=valid&&!unreadable;
  warning.querySelector('span').textContent=valid?'Текст плохо различим. Нужен контраст 4,5 ∶ 1 или выше.':'Введите три или шесть цифр HEX, например #A8F или #AA88FF.';
  $('[data-look=legible]').hidden=!valid;
  $('[data-look=setColors]').disabled=!valid||unreadable;
 }
 function suggest(){
  const t=palette(draft.color,scheme(),draft),final=scheme()?'#14141d':'#ffffff';
  let result;
  for(let i=0;i<=100;i++){
   const candidate=mix(t.text,final,i/100);
   const s=surfaces({...t,text:candidate});
   if(Math.min(s.primary,s.secondary)>=4.65){result=candidate;break}
  }
  if(!result){replaceColor('paper',base(theme).base);result=final}
  replaceColor('ink',result);
 }
 function colorAction(d){
  if(libraryAction(d))return true;
  if(d.copyHex){
   const c=hex($('#code-'+d.copyHex).value);
   if(c){nativeApp.send('text',{text:c.toUpperCase()});notify(c.toUpperCase())}
   return true;
  }
  if(d.sampleHex){sampling=d.sampleHex;nativeApp.send('run',{action:2002});return true}
  switch(d.look){
  case 'all':showAll=!showAll;paintColors(true);paint();return true;
  case 'palette':editColors();return true;
  case 'legible':suggest();return true;
  case 'setColors':
   if($('[data-look=setColors]').disabled)return true;
   Object.assign(state,draft);
   if(state.linked){state.other.accent=state.accent;state.other.custom=state.custom}
   hide();apply();return true;
  case 'resetColors':
   draft={...empty(),color:state.color};
   for(const [k,,prop] of paletteFields)$('#code-'+k).value=base(theme)[prop].toUpperCase();
   recheck();return true;
  case 'linked':
   state.linked=!state.linked;if(state.linked)link();apply();return true;
  case 'name':themeDialog();return true;
  case 'store':case 'clone':remember(d.look==='clone');return true;
  }
  return false;
 }
