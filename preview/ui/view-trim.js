 const millis=ms=>clock(ms)+','+String(Math.round(ms)%1000).padStart(3,'0');
 function parseTime(s){
  if(!/^(?:\d+:){0,2}\d+(?:[.,]\d{1,3})?$/.test(s.trim()))return NaN;
  const parts=s.trim().replace(',','.').split(':').map(Number);
  if(parts.slice(1).some(v=>v>=60))return NaN;
  return Math.round(1000*parts.reduce((total,n)=>total*60+n,0));
 }
 function leaveTrim(){
  if(!state?.video?.trim)return;
  const v=state.video;
  v.toggle(false);cancelAnimationFrame(v.trim.frame);v.trim=null;
  const track=$('.cut-track');track.before(track.querySelector('.cut-scrub'));track.remove();
  $('.vx-trim').remove();$('.viewer-dialog').classList.remove('is-cutting');
  const b=$('[data-vx=trim]');b.setAttribute('aria-expanded','false');b.focus({preventScroll:true});
 }
 function startTrim(){
  const v=state.video;
  if(v?.trim){leaveTrim();return}
  if(!v?.length||v.length<100){message('Дождитесь загрузки MP4.');return}
  const root=$('.viewer-dialog'),video=$('.vx-asset video');
  const b=$('[data-vx=trim]');b.setAttribute('aria-expanded','true');v.toggle(false);
  const dur=Math.round(v.length),gap=Math.min(100,dur);
  const cut=v.trim={start:0,end:dur,frame:0,busy:false,preview:false};
  root.classList.add('is-cutting');
  const bar=document.createElement('section');bar.className='vx-trim';bar.setAttribute('aria-label','Обрезка MP4 в копию');
  const edge=(id,caption)=>`<label>${caption}<input type="text" inputmode="decimal" id="time-${id}" spellcheck="false" maxlength="16" aria-label="${caption} фрагмента" title="Время в секундах или минутах и секундах"></label>`;
  const grab=(id,name)=>`<input class="cut-point" data-edge="${id}" type="range" min="0" max="${dur}" step="1" aria-label="${name} обрезки">`;
  bar.innerHTML=`<div class="cut-track">${grab('start','Начало')}${grab('end','Конец')}</div>
   <div class="cut-tools">${edge('start','Начало')}${edge('end','Конец')}<small></small><div>
    ${button('undo-cut','','Закрыть обрезку · Esc','Отмена','','title="Закрыть обрезку · Esc"')}
    ${button('sample-cut',play,'Просмотреть отрывок','Посмотреть','vx-labeled')}
    ${button('save-cut',icon('save'),'Сохранить отрывок в копию','Сохранить копию','vx-main')}</div></div>`;
  const track=bar.querySelector('.cut-track'),scrub=$('.vx-transport input');
  scrub.classList.add('cut-scrub');scrub.before(track);track.prepend(scrub);
  $('.vx-transport').after(bar);
  const controls=['start','end'],status=bar.querySelector('small');
  function update(){
   for(const key of controls){
    const text=$('#time-'+key),range=track.querySelector('[data-edge='+key+']');
    text.value=millis(cut[key]);text.removeAttribute('aria-invalid');
    range.value=cut[key];range.setAttribute('aria-valuetext',text.value);
    track.style.setProperty('--'+key,100*cut[key]/dur+'%');
   }
   status.textContent='Длина '+millis(cut.end-cut.start);
   $('[data-vx=save-cut]').disabled=false;$('[data-vx=sample-cut]').disabled=false;
  }
  function position(key,value){
   cut.preview=false;v.toggle(false);
   cut[key]=key==='start'?clamp(value,0,cut.end-gap):clamp(value,cut.start+gap,dur);
   update();v.seek(key==='end'?Math.max(cut.start,cut.end-40):cut.start);
  }
  for(const key of controls){
   const field=$('#time-'+key),range=track.querySelector('[data-edge='+key+']');
   range.oninput=()=>position(key,+range.value);
   range.onkeydown=e=>{
    if(!['ArrowLeft','ArrowRight','ArrowDown','ArrowUp'].includes(e.key))return;
    e.preventDefault();e.stopPropagation();
    position(key,cut[key]+(e.shiftKey?1000:10)*(['ArrowUp','ArrowRight'].includes(e.key)?1:-1));
   };
   field.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();field.blur()}};
   field.onchange=()=>{
    const value=parseTime(field.value);
    if(!Number.isFinite(value)||value<0||value>dur||(key==='start'?cut.end-value<gap:value-cut.start<gap)){
     field.setAttribute('aria-invalid','true');status.textContent='Проверьте время';
     $('[data-vx=save-cut]').disabled=true;$('[data-vx=sample-cut]').disabled=true;return;
    }
    position(key,value);
   };
  }
  cut.sample=()=>{
   if(cut.preview){v.toggle(false);cut.preview=false;return}
   const btn=$('[data-vx=sample-cut]');
   v.seek(cut.start);cut.preview=true;v.toggle(true);
   btn.innerHTML=pause+'Стоп';
   const step=()=>{
    if(state?.video?.trim!==cut)return;
    if(cut.preview&&video.currentTime*1000>=cut.end){v.toggle(false);v.seek(cut.end)}
    if(video.paused||video.ended||!cut.preview){cut.preview=false;btn.innerHTML=play+'<span>Посмотреть</span>';return}
    cut.frame=requestAnimationFrame(step);
   };
   cancelAnimationFrame(cut.frame);cut.frame=requestAnimationFrame(step);
  };
  cut.save=()=>{
   if(cut.busy){movieTools.command('stop');return}
   cut.preview=false;v.toggle(false);
   const save=$('[data-vx=save-cut]');
   const sent=movieTools.trim(state.f.id,cut.start,cut.end,(ok,label)=>{
    if(state?.video?.trim!==cut)return false;
    cut.busy=false;
    if(ok){leaveTrim();state.changed=true}else{
     for(const el of root.querySelectorAll('.vx-trim input,.vx-trim button,.cut-point'))el.disabled=false;
     save.innerHTML=icon('save')+'<span>Сохранить копию</span>';update();
    }
    message(label);return true;
   });
   if(!sent){message('Дождитесь окончания экспорта.');return}
   cut.busy=true;
   for(const el of root.querySelectorAll('.vx-trim input,.vx-trim button,.cut-point'))el.disabled=el!==save;
   status.textContent='Сохранение…';save.innerHTML='Отменить экспорт';
  };
  update();$('#time-start').focus({preventScroll:true});$('#time-start').select();
 }
