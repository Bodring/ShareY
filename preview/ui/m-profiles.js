// The native tray owns all three slots, including their classic INI representation.
const captureProfiles=(()=>{
 const groups=['Режим области','Сохранение','Формат и качество','Курсор','Тень окна','Коррекция HDR','Рамка и лупа','Масштаб снимка','Звук и прогрев'];
 const map=[['HDR',32],['Cursor',8],['Shadow',16],['FinishOnRelease',1],['Detect',64],['Magnifier',64],['Save',2],['Copy',2],['Format',4],['Quality',4],['Compression',4],['Threshold',4],['CaptureSound',256],['KeepWarm',256],['WarmSeconds',256],['ExportScale',128],['ExportFilter',128],['ScaleAll',128],['',0],['FrameRatio',64]];
 const validName=s=>s.replace(/[\u0000-\u001f]/g,' ').replace(/^[\s'"]+|[\s'"]+$/g,'').slice(0,24).replace(/[\ud800-\udbff]$/,'');
 function load(i){
  const n=i+1,config=nativeApp.config(),raw=config['Preset'+n];
  if(!raw)return null;
  const values=raw.split(',').slice(0,-1).map(Number);
  if(values.length!==map.length||!values.every(Number.isInteger))return null;
  const fields=nativeApp.number('PresetMask'+n,511)||511,settings={};
  map.forEach(([key,mask],j)=>{if(mask&fields)settings[key]=values[j]});
  return {i,title:config['ProfileName'+n]||'Профиль '+n,fields,settings};
 }
 const saved=()=>[0,1,2].map(load).filter(Boolean);
 function asPrefs({settings:s}){
  return {...opts,...('FinishOnRelease' in s?{mode:domains.mode[s.FinishOnRelease?0:1]}:{}),
   ...('Save' in s?{dest:domains.dest[s.Save?(s.Copy?0:1):2]}:{}),
   ...('Format' in s?{format:['PNG','JPEG','Авто'][s.Format]}:{})};
 }
 let chosen=null;
 function active(){
  if(chosen===null)return null;
  const row=load(chosen);if(!row)return null;
  const live={...nativeApp.config(),...nativeApp.snapshot()};
  return Object.entries(row.settings).every(([k,v])=>+live[k]===v)?row:null;
 }
 function summary(row){
  const s=asPrefs(row),mask=row.fields;
  let terms=[mask&4?s.format:'',mask&2?cloudUI.policy(s.dest):'',mask&1?s.mode:'',mask&8?(row.settings.Cursor?'С курсором':'Без курсора'):''].filter(Boolean);
  if(!terms.length)terms=groups.filter((_,i)=>mask&(1<<i));
  return terms.map((s,i)=>i&&s!=='PNG'&&s!=='JPEG'&&s!=='HDR'?s.slice(0,1).toLocaleLowerCase('ru')+s.slice(1):s).join(' · ');
 }
 function rows(){
  const slots=saved(),current=active()?.i;
  const items=slots.map(row=>`<button data-slot="${row.i}" class="subitem profile-slot ${row.i===current?'tinted':''}">
    ${icon('capture')}<span class="name-sub"><span translate="no">${esc(row.title)}</span><small>${esc(summary(row))}</small></span>${press('Ctrl '+(row.i+1))}</button>`).join('');
  return (items?rule+items:'')+rule+
   `<button data-profiles="new">${icon('save')}Сохранить текущие параметры…</button>`+
   (items?`<button data-profiles="manage">${icon('settings')}Управление профилями…</button>`:'');
 }
 function send(slot,mask,title=''){
  hide(false);nativeApp.persist();nativeApp.send('profile',{slot,mask,title});
 }
 function sent({slot,mask}){
  if(mask===-2||mask>0)chosen=slot;
  if(!mask&&chosen===slot)chosen=null;
  nativeApp.disk('profile',chosen);nativeApp.updateCapture();
  if(deskPages.current()==='settings'&&!layer.firstChild)deskPages.draw();
  const title=load(slot)?.title;
  if(layer.firstChild)return;
  notify(!mask?'Профиль удалён':(mask===-2?'Применён профиль «':mask===-1?'Профиль переименован в «':'Сохранён профиль «')+title+'»');
 }
 function activate(i){
  const row=load(i);if(!row)return;
  hide(false);const p=asPrefs(row),commit=()=>send(i,-2);
  if(!cloudUI.caution(p.dest,commit))commit();
 }
 function manage(){
  const list=saved();if(!list.length){editor();return}
  const items=list.map(row=>`<div class="slot-summary"><div><b>${esc(row.title)}</b><small>${esc(summary(row))}</small></div>${press('Ctrl '+(row.i+1))}</div>
   <div class="slot-options"><button data-profile-edit="${row.i}">Переименовать</button><button data-profile-update="${row.i}">Обновить</button><button data-profile-remove="${row.i}">Удалить</button></div>`).join('');
  dialog('Мои профили',items+`<div class="page-dialog-acts"><button data-profiles="new" class="pcmd">${icon('save')}Сохранить текущие параметры…</button>${space}<button data-act="exit" class="pcmd">Готово</button></div>`,'page-dialog pv-dialog subprefs slot-dialog');
 }
 const slotTitle=i=>load(i)?.title||'Свободно';
 function editor(i=null,rename=false){
  const fixed=i!==null;
  if(i===null)i=[0,1,2].find(j=>!load(j))??0;
  const row=load(i);
  const title=rename?'Переименовать профиль':fixed?'Обновить профиль':'Сохранить профиль';
  const slot=rename||fixed?'':`<div class="slot-tabs" role="group" aria-label="Номер профиля">${[0,1,2].map(j=>`<button type="button" data-num="${j}" aria-pressed="${i===j}">${press('Ctrl '+(j+1))}<span class="trim">${esc(slotTitle(j))}</span></button>`).join('')}</div>`;
  const fields=groups.map((label,j)=>`<label><input type="checkbox" value="${1<<j}">${label}</label>`);
  const disposition=`<div class="slot-fields">${fields.slice(0,6).join('')}</div><details class="slot-more"><summary>Дополнительно</summary><div class="slot-fields">${fields.slice(6).join('')}</div></details>`;
  dialog(title,slot+`<label class="pv-entry">Название<input id="profile-name" maxlength="24" placeholder="Например, Для инструкций" autocomplete="off"></label>${rename?'':`<h3>Какие параметры применять</h3>${disposition}`}
   <p class="slot-note" role="status"></p><div class="page-dialog-acts"><button class="pcmd" data-act="exit">Отмена</button><button class="pcmd primary" id="slot-submit">Сохранить</button></div>`,'page-dialog pv-dialog subprefs slot-dialog','#profile-name');
  const input=$('#profile-name'),submit=$('#slot-submit'),note=$('.slot-note');
  const checks=all('.slot-fields input'),mask=()=>checks.reduce((v,x)=>x.checked?v|+x.value:v,0);
  function check(){
   const name=validName(input.value),was=load(i),used=name&&saved().some(item=>item.i!==i&&item.title.toLocaleLowerCase('ru')===name.toLocaleLowerCase('ru'));
   const error=used?'Такое название уже есть.':!rename&&!mask()?'Выберите хотя бы один параметр.':'';
   note.textContent=error||(rename?'Настройки профиля сохранятся.':was?'Текущие параметры заменят «'+was.title+'» для Ctrl + '+(i+1)+'.':'Папка снимков, адрес облака и клавиши в профиль не входят.');
   submit.disabled=!!error||!name||rename&&name===was.title;
   submit.textContent=rename?'Переименовать':was?'Заменить профиль':'Сохранить';
  }
  function choose(j){
   i=j;const old=load(i);
   for(const button of all('.slot-tabs button'))button.setAttribute('aria-pressed',String(+button.dataset.num===i));
   input.value=old?.title||'';checks.forEach(box=>box.checked=!!(+box.value&(old?.fields||7)));
   if($('.slot-more'))$('.slot-more').open=!!(old?.fields&448);
   check();
  }
  for(const button of all('.slot-tabs button'))button.onclick=()=>choose(+button.dataset.num);
  for(const c of checks)c.onchange=check;
  input.oninput=check;input.onkeydown=e=>{if(e.key==='Enter'&&!e.isComposing){e.preventDefault();e.stopPropagation();submit.click()}};
  submit.onclick=()=>{
   const name=validName(input.value),was=load(i),bits=mask();
   if(!was||rename){send(i,rename?-1:bits,name);return}
   const detail=groups.filter((_,j)=>bits&(1<<j)).join(', ');
   dialog('Заменить профиль?',`<p>Вместо «${esc(was.title)}» в Ctrl + ${i+1} будет сохранён профиль «${esc(name)}».</p><p>${esc(detail)}. Предыдущий набор будет заменён.</p><div class="page-dialog-acts"><button class="pcmd" id="slot-back">Назад</button><button class="pcmd primary" id="slot-replace">Заменить</button></div>`,'page-dialog pv-dialog slot-dialog','#slot-back');
   $('#slot-back').onclick=()=>{editor(fixed?i:null);$('.slot-tabs [data-num="'+i+'"]')?.click();$('#profile-name').value=name;for(const c of all('.slot-fields input'))c.checked=!!(bits&+c.value);$('#profile-name').oninput()};
   $('#slot-replace').onclick=()=>send(i,bits,name);
  };
  choose(i);if(row)input.select();
 }
 function click(d){
  if(d.slot!==undefined){activate(+d.slot);return true}
  if(d.profiles){hide(false);if(d.profiles==='manage')manage();else editor();return true}
  if(d.profileEdit!==undefined){editor(+d.profileEdit,true);return true}
  if(d.profileUpdate!==undefined){editor(+d.profileUpdate);return true}
  if(d.profileRemove!==undefined){
   const slot=+d.profileRemove;
   dialog('Удалить профиль?',`<p>«${esc(slotTitle(slot))}» больше не будет доступен по Ctrl + ${slot+1}. Параметры захвата останутся прежними.</p><div class="page-dialog-acts"><button class="pcmd" data-act="exit">Отмена</button><button class="pcmd" id="slot-remove">Удалить</button></div>`,'page-dialog pv-dialog slot-dialog','.pcmd[data-act=exit]');
   $('#slot-remove').onclick=()=>send(slot,0);
   return true;
  }
  return false;
 }
 function key(e){
  if(e.repeat||!e.ctrlKey||e.shiftKey||e.altKey||e.metaKey||!/^Digit[1-3]$/.test(e.code)||deskPages.away()||busy||beforeFormat||layer.firstChild||e.target.closest('input,select,textarea,[contenteditable=true]'))return false;
  const index=+e.code.slice(-1)-1;
  if(!load(index))return false;
  activate(index);return true;
 }
 function init(){const slot=nativeApp.disk('profile');chosen=Number.isInteger(slot)&&slot>=0&&slot<3?slot:null}
 return {active,rows,click,key,sent,init,clear(){if(chosen!==null){chosen=null;nativeApp.disk('profile',null)}},preview:i=>load(i)?asPrefs(load(i)):null};
})();
