const movieTools=(()=>{
 let sessions=[],job=null,seq=0;
 const noJobs=()=>!job;
 const list=()=>nativeApp.send('movie',{action:'list'});
 const action=(id,text,cls='')=>`<button class="pcmd ${cls}" data-movie="${id}">${text}</button>`;
 function entry(){
  const n=sessions.filter(x=>!x.recovered).length;
  return !n?'':`<div class="movie-recovery"><div>${icon('record')}<span>${n===1?'Есть незавершённая запись':'Незавершённые записи · '+n}</span></div>${action('recover','Восстановить…')}</div>`;
 }
 function preferences(){
  return `<button class="config-nav" data-movie="recover" data-pv="recover"><span>Восстановить запись<small>Найти незавершённые MP4 в папке записей</small></span>${glyph('right')}</button>`;
 }
 function recovery(problem){
  const options=sessions.map((s,i)=>`<label><input type="radio" name="source-clip" value="${i}" ${i===0?'checked':''}><span>${esc(s.title)}
    <small>${s.size.toLocaleString('ru-RU')} МБ · частей ${s.parts}${s.recovered?' · копия уже есть':''}</small></span></label>`).join('');
  dialog('Восстановить запись',`${problem?'<p>'+esc(problem)+'</p>':options?
     '<p>ShareY соединит доступные части MP4 в новую копию. Исходные части останутся в папке записи.</p><div class="movie-list scroll">'+options+'</div>':
     '<p>В папке записей нет незавершённых MP4.</p>'}
   <div class="page-dialog-acts pv-actions">${options?'<button class="pcmd" data-act="exit">Отмена</button>'+action('rebuild','Сохранить копию','primary'):'<button data-act="exit" class="pcmd primary">Готово</button>'}</div>`,
    'page-dialog pv-dialog movie-recover',options?'input:checked':'[data-act=exit]');
 }
 function running(){
  dialog('Восстановление MP4',`<p role="status">Сохранение копии…</p><progress class="pv-progress"></progress>
   <div class="page-dialog-acts pv-actions">${action('stop','Отменить')}<button class="pcmd primary" data-act="exit">В фоне</button></div>`,'page-dialog pv-dialog movie-writing','[data-act=exit]');
 }
 function command(id){
  if(id==='recover'){if(!job)list();else if(job.recovery)running();else notify('Дождитесь завершения обрезки.');return}
  if(id==='stop'){nativeApp.send('movie',{action:'stop'});return}
  if(id==='rebuild'&&noJobs()){
   const source=sessions[+$('.movie-list input:checked').value];if(!source)return;
   job={token:++seq,recovery:true};running();
   nativeApp.send('movie',{action:'recover',key:source.key,token:job.token});
  }
 }
 function updateBanner(){
  const label=$('.rec-page .movie-banner');
  if(label)label.innerHTML=entry();
 }
 function receive(m){
  if(m.kind==='movieList'){
   sessions=m.items;updateBanner();
   if(m.show&&!deskPages.viewer.active()&&!job)recovery(m.problem);
   return;
  }
  if(job?.token!==m.token)return;
  const previous=job;job=null;
  const label=m.ok?'Копия сохранена · '+m.text:m.text;
  if(previous.recovery&&$('.movie-writing')){
   dialog(m.ok?'Запись восстановлена':'Восстановление остановлено',`<p class="pv-path">${esc(label)}</p>
    <div class="page-dialog-acts pv-actions"><button class="pcmd primary" data-act="exit">Готово</button></div>`,'page-dialog pv-dialog movie-finished','[data-act=exit]');
  }else if(!previous.report?.(m.ok,label))notify(label);
 }
 function trim(id,start,end,report){
  if(job)return false;
  job={token:++seq,report,recovery:false};
  nativeApp.send('movie',{action:'trim',id,start,end,token:job.token});return true;
 }
 return {entry,preferences,receive,command,trim};
})();
