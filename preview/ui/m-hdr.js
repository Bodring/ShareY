const hdrView=(()=>{
 const modes=[[3,'Как для всех'],[0,'Автоматически'],[1,'Проверять всегда'],[2,'Без коррекции']];
 const labels=['Статус неизвестен','SDR','HDR','Расширенный цвет'];
 let data=null,compare=false,split=50;
 const active=()=>deskPages.prefs.colors.hdr;
 function intro(mode){
  const info=mode==='manual'?'ShareY проверяет каждый снимок и корректирует только изображение с HDR.':
    mode==='none'?'На всех мониторах коррекция отключена. В светлых участках могут потеряться детали.':
     'ShareY сохраняет детали в ярких участках HDR. Обычные снимки с SDR остаются без изменений.';
  return `<section class="config-intro page-surface hdr-sample">
    <div class="config-sample compare-frame${compare?' comparing':''}">
     <img class="cfg-art" alt="" draggable="false" src="${photos.lake}">
     <img class="cfg-art processed" alt="" draggable="false" src="${photos.lake}"><i></i><span>Без коррекции</span><span>В SDR</span>
     <input type="range" id="hdr-split" aria-label="Граница сравнения HDR и SDR" min="0" max="100" value="${split}">
    </div><div class="intro-text"><h2>HDR на снимках</h2><p>${compare?'Условный пример преобразования HDR в SDR. Потяните границу для сравнения.':info}</p>
    <button type="button" class="pcmd" data-hdr-demo aria-pressed="${compare}">${compare?'Закрыть сравнение':'Сравнить на примере'}</button></div></section>`;
 }
 function summary(){
  if(!data)return 'Определяем дисплеи…';
  if(!data.rows.length)return 'Нет сведений об экранах';
  const count=data.rows.length;
  return 'Подключено '+count+(data.total?' · '+data.total+' '+['исключение','исключения','исключений'][data.total===1?0:data.total<5?1:2]:' · общие настройки');
 }
 function rows(mode){
  const info=(data?.rows||[]).map(r=>{
   const valid=!r.clone&&!/^0+$/.test(r.key);
   const effective=mode==='none'?2:(!valid||+r.rule===3)?+ (mode==='manual'):+r.rule;
   const result=effective===2?'Без коррекции':effective===1?'Проверять каждый снимок':+r.status===1?'Без коррекции':+r.status===2?'Коррекция включена':'Проверять при захвате';
   const reason=r.clone?'На дублируемых экранах действует общий режим.':!valid?'Монитор нельзя отличить от других.':mode==='none'?'Отключено для всех':result;
   return `<div class="config-row"><div><b class="trim">${esc(r.label)}</b><small>${labels[+r.status]} · ${reason}</small></div>
     ${valid?deskPages.pick(r.key,modes,r.rule,'Правило для '+r.label,'hdr-rule'):''}</div>`;
  }).join('');
  return `<div id="hdr-list">${info}<div class="config-row"><small>${!info?'Нажмите «Обновить», чтобы проверить подключение.':mode==='none'?'Общие настройки отключили коррекцию. Сохранённые исключения временно не действуют.':'Для снимка на нескольких экранах действует общий режим.'}</small><button type="button" class="pcmd" data-hdr-refresh>${icon('refresh')}Обновить</button></div></div>`;
 }
 function wire(){
  const pane=$('#hdr-list');
  if(!pane)return;
  $('[data-hdr-refresh]').onclick=()=>nativeApp.send('hdr');
  for(const s of all('[data-hdr-rule]')){
   s.disabled=active()==='none';
   s.onchange=()=>nativeApp.send('hdr',{key:s.dataset.hdrRule,rule:+s.value});
  }
 }
 function receive(m){
  data=m;
  if(!m.ok)notify(m.total>=12?'Достигнут предел в 12 правил. Верните «Как для всех» на одном из экранов.':'Не удалось сохранить правило. Проверьте подключение монитора.');
  if(!$('#hdr-list'))return;
  const group=$('[data-group=displays]'),focus=document.activeElement.dataset.hdrRule,refresh=document.activeElement.hasAttribute('data-hdr-refresh');
  group.querySelector('summary small').textContent=summary();
  $('#hdr-list').outerHTML=rows(active());wire();
  const next=refresh?$('[data-hdr-refresh]'):focus?all('[data-hdr-rule]').find(e=>e.dataset.hdrRule===focus)||group.querySelector('summary'):null;
  next?.focus({preventScroll:true});
 }
 function mount(){
  const range=$('#hdr-split'),demo=$('[data-hdr-demo]');
  if(!range)return;
  range.oninput=()=>{split=+range.value;range.parentElement.style.setProperty('--split',split+'%')};range.oninput();
  demo.onclick=()=>{compare=!compare;deskPages.draw('[data-hdr-demo]');if(compare)$('#hdr-split').focus({preventScroll:true})};
  wire();
 }
 return {intro,summary,rows,receive,mount};
})();
