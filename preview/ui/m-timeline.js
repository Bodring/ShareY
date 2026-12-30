
// Date-indexed virtual stream. A row's geometry is derived from the available
// content width. Keep the first visible file when zooming or resizing.
function createGalleryTimeline({state,filtered,card,selection,empty,appName}){
 const byApp=()=>state.group==='app';
 const months=['Январь','Февраль','Март','Апрель','Май','Июнь','Июль','Август','Сентябрь','Октябрь','Ноябрь','Декабрь'];
 const gen=['января','февраля','марта','апреля','мая','июня','июля','августа','сентября','октября','ноября','декабря'];
 const monthAt=n=>i18n.id()?new Date(2024,n,1).toLocaleDateString(i18n.fmt(),{month:'long'}):months[n];
 const today=new Date();today.setHours(12,0,0,0);
 const dayTime=i=>new Date(today.getFullYear(),today.getMonth(),today.getDate()-i,12);
 const dateName=d=>i18n.id()?d.toLocaleDateString(i18n.fmt(),{day:'numeric',month:'long',year:'numeric'}):d.getDate()+' '+gen[d.getMonth()]+' '+d.getFullYear();
 const human=(i,d)=>i===0?'Сегодня':i===1?'Вчера':i18n.id()?d.toLocaleDateString(i18n.fmt(),{day:'numeric',month:'long',...(d.getFullYear()!==today.getFullYear()?{year:'numeric'}:{})}):d.getDate()+' '+gen[d.getMonth()]+(d.getFullYear()!==today.getFullYear()?' '+d.getFullYear():'');
 const countLabel=(n,forms)=>{
  const form=i18n.id()?(n===1?0:2):(n%100>=11&&n%100<=14?2:n%10===1?0:[2,3,4].includes(n%10)?1:2);
  return n.toLocaleString(i18n.fmt())+(i18n.id()===5?'':' ')+i18n.t(forms[form]);
 };
 const andCount=n=>countLabel(n,['файл','файла','файлов']);
 const round=v=>v.toFixed(2)+'px',clamp=(n,l,h)=>Math.max(l,Math.min(n,h));
 let stream,rail,holder,calendar,marker,hoverTip,observer,pending=0,resizeFrame=0;
 let groups=[],periods=[],rows=[],individual=new Map(),days=new Map(),pool=new Map();
 let activeIndex=-1,activeMonth=-1,cols=0,height=0,w=0,h=0,drag=null,restorePoint=null,monthShown=0,fresh=false;
 const names=['Пн','Вт','Ср','Чт','Пт','Сб','Вс'];
 function index(){
  groups=[];days.clear();periods=[];activeIndex=activeMonth=-1;
  const records=filtered(),sum=$('.g-total');
  if(sum){sum.dataset.full=String(state.tab==='all'&&records.length===deskPages.total());sum.textContent=records.length.toLocaleString(i18n.fmt());sum.setAttribute('aria-label',andCount(records.length))}
  if(byApp()){
   const groupsByName=new Map();
   for(const f of records){
    const label=appName(f),key=label.toLowerCase();
    if(!groupsByName.has(key)){
     const id=groups.length,name=label||'Без приложения';
     const entry={id,name,label:name,day:id,files:[]};
     groupsByName.set(key,entry);days.set(id,entry);groups.push(entry);
    }
    groupsByName.get(key).files.push(f);
   }
  }else for(const file of records){
   const day=file.day||0;
   if(!days.has(day)){
    const date=dayTime(day),year=date.getFullYear(),month=date.getMonth(),key=year*12+month;
    let p=periods.at(-1);
    if(!p||p.key!==key){p={month,year,key,count:0,days:[],index:periods.length};periods.push(p)}
    const bucket={id:groups.length,day,date,year,month,key,name:human(day,date),label:dateName(date),files:[],period:p,order:p.days.length};
    p.days.push(bucket);groups.push(bucket);days.set(day,bucket);
   }
   const group=days.get(day);group.files.push(file);group.period.count++;
  }
  const maxDay=Math.max(1,...groups.map(d=>d.files.length));
  for(const d of groups){
   d.videos=d.files.filter(f=>f.type).length;d.images=d.files.length-d.videos;
   d.level=d.images?(.16+.84*Math.min(1,Math.log2(1+d.images)/Math.log2(1+Math.min(maxDay,24)))):.04;
  }
 }
 function positionAt(y){
  let lo=0,hi=rows.length-1;
  while(lo<hi){const mid=(lo+hi+1)>>1;if(rows[mid].y<=y)lo=mid;else hi=mid-1}
  return lo;
 }
 function visibleAt(y){
  const idx=positionAt(y);
  return idx+1<rows.length&&rows[idx].bottom<=y+3?idx+1:idx;
 }
 function atEnd(){
  return !!stream&&groups.length>1&&activeIndex===groups.length-1&&
   stream.scrollTop>=Math.min(height-h,maxScroll())-1;
 }
 function remember(){
  if(!stream||!rows.length)return null;
  const current=rows[visibleAt(stream.scrollTop)];
  return {id:current.files[0].id,end:atEnd(),delta:Math.max(0,stream.scrollTop-current.y)};
 }
 function layout(saved){
  if(!stream?.isConnected||!groups.length||!holder)return;
  const list=state.display==='list';
  w=stream.clientWidth;h=stream.clientHeight;
  const width=Math.max(1,w-12),gap=width>750?16:width>480?12:10;
  cols=list?1:state.zoom===2?width>=545?4:width>=415?3:width>220?2:1:
   clamp(Math.floor((width+gap)/([0,122,182,246,352][state.zoom]+gap)),1,8);
  const cell=(width-gap*(cols-1))/cols,small=cell<168;
  const cardHeight=list?58:Math.ceil(cell/1.66)+28;
  const step=cardHeight+(list?3:width>520?19:13),band=width>450?41:36;
  holder.style.setProperty('--g-cols',cols);
  holder.style.setProperty('--g-space',gap+'px');
  holder.style.setProperty('--g-band',band+'px');
  holder.dataset.small=small?'true':'false';
  rows=[];individual.clear();pool.clear();holder.replaceChildren();
  let y=0;
  for(const day of groups){
   day.y=y;day.row=rows.length;
   for(let i=0;i<day.files.length;i+=cols){
    const files=day.files.slice(i,i+cols);
    const row={index:rows.length,day,y,files,head:i===0,offset:i===0?band:0};
    row.bottom=y+row.offset+cardHeight;
    files.forEach(file=>individual.set(file.id,row));rows.push(row);
    y+=step+row.offset;
   }
   y+=list?14:7;day.end=y;
  }
  height=rows.at(-1).bottom+12;
  holder.style.height=round(height);
  if(saved?.end&&individual.has(saved.id))stream.scrollTop=maxScroll();
  else if(saved&&individual.has(saved.id)){
   const row=individual.get(saved.id);
   stream.scrollTop=row.y+Math.min(saved.delta,step-1);
  }else stream.scrollTop=0;
  paintScale();render(true);
 }
 function dayAction(allOn,day){
  const label=allOn?'Снять выделение':'Выбрать все',short=allOn?'Снять':'Все';
  return `<button class="plain-link" data-g-day="${day.day}" aria-label="${label} · ${esc(day.label)}"><span class="day-full">${label}</span><span class="day-short">${short}</span></button>`;
 }
 function rowNode(row){
  const el=document.createElement('div'),day=row.day;
  el.className='g-vrow'+(row.head?' first':'');el.dataset.day=day.day;el.dataset.row=row.index;
  el.style.top=round(row.y);
  const allOn=day.files.every(f=>selection.has(f.id));
  el.innerHTML=(row.head?`<div class="g-subheading"><h2 title="${esc(day.label)}">${esc(day.name)}</h2><small class="day-count" title="${summary(day)}" aria-label="${summary(day)}" data-long="${day.name.length>8}" ><span class="day-detail">${summary(day)}</span><span class="day-total">${andCount(day.files.length)}</span></small>${dayAction(allOn,day)}</div>`:'')+
   `<div class="g-tiles">${row.files.map(card).join('')}</div>`;
  return el;
 }
 function render(force=false){
  if(!rows.length||!holder?.isConnected)return;
  const y=stream.scrollTop,vh=stream.clientHeight;
  const first=positionAt(Math.max(0,y-220)),last=positionAt(y+vh+240);
  for(const [i,el] of pool)if(i<first||i>last){el.remove();pool.delete(i)}
  let next=null;
  for(let i=last;i>=first;i--){
   let el=pool.get(i);
   if(!el){el=rowNode(rows[i]);pool.set(i,el);holder.insertBefore(el,next)}
   next=el;
  }
  // The last date may already be fully in view before it reaches the top.
  if(y<maxScroll()-1)scrollEndDay=null;
  const day=y>0&&y>=maxScroll()-1?(scrollEndDay||groups.at(-1)):rows[visibleAt(y)].day;
  if(force||day.id!==activeIndex){
   activeIndex=day.id;
   if(byApp()){
    calendar.querySelector('span').textContent='Приложения';
    calendar.title='Выбрать приложение по имени файла';calendar.setAttribute('aria-label',calendar.title);
    calendar.setAttribute('aria-haspopup','menu');
   }else{
   calendar.querySelector('span').textContent=monthAt(day.month)+' '+day.year;
   calendar.setAttribute('aria-label','Перейти к дате. '+day.label);
   activeMonth=day.period.index;
   }
  }
  renderMarker(day,force);
 }
 function scroll(){
  if(pending)return;
  pending=requestAnimationFrame(()=>{pending=0;render()});
 }
 // Each date starts a new row, including after a partial row.
 function nextRow(id,direction){
  const row=individual.get(id),next=row&&rows[row.index+direction];
  if(!next)return null;
  return next.files[Math.min(row.files.findIndex(f=>f.id===id),next.files.length-1)];
 }
 function pageFrom(id,step){
  const row=individual.get(id);
  if(!row)return null;
  const delta=Math.max(1,stream.clientHeight-(row.bottom-row.y)/2);
  let n=positionAt(row.y+delta*step);
  if(n===row.index)n=clamp(n+step,0,rows.length-1);
  return rows[n].files[Math.min(row.files.findIndex(f=>f.id===id),rows[n].files.length-1)];
 }
 function zoomAt(id,py){
  const saved=remember(),before=$('[data-g-pick="'+id+'"]');
  const focus=before&&document.activeElement===before;
  if(!before){layout(saved);return}
  const r=before.getBoundingClientRect(),v=stream.getBoundingClientRect();
  const ratio=Number.isFinite(py)?clamp((py-r.top)/Math.max(1,r.height),0,1):.5;
  const y=(r.top+ratio*r.height-v.top)/frameRatio;
  layout({id,delta:0});
  const row=individual.get(id);
  if(row){stream.scrollTop=row.y+row.offset+ratio*(row.bottom-row.y-row.offset)-y;render(true)}
  if(focus)$('[data-g-pick="'+id+'"]')?.focus({preventScroll:true});
 }
 function focusFile(id,center=false){
  const row=individual.get(id);if(!row||!stream)return;
  const bottom=rows[row.index+1]?.y||height;
  if(center||row.y<stream.scrollTop||bottom>stream.scrollTop+stream.clientHeight){
   stream.scrollTop=center||row.y<stream.scrollTop?row.y:Math.min(row.y,bottom-stream.clientHeight);
   render(true);
  }
 }
 function jump(day){
  if(!day||!stream)return;
  scrollEndDay=day.y>=maxScroll()-1?day:null;
  stream.scrollTop=day.y;render(true);
 }

 /*DENSITY*/
 function resize(){
  if(!stream?.isConnected||!groups.length)return;
  if(stream.clientWidth!==w){layout(remember());return}
  if(stream.clientHeight!==h){
   const bottom=atEnd();h=stream.clientHeight;
   if(bottom)stream.scrollTop=maxScroll();
   paintScale();render(true);
  }
 }
 function stop(){
  resetCapture();observer?.disconnect();observer=null;
  if(stream)stream.onscroll=null;
  if(pending)cancelAnimationFrame(pending);
  if(resizeFrame)cancelAnimationFrame(resizeFrame);
  pending=resizeFrame=0;drag=null;pool.clear();
 }
 function mount(reset=false){
  const old=reset||fresh?null:restorePoint||remember();restorePoint=null;fresh=false;
  stop();stream=$('.g-results');rail=$('.g-timeline');calendar=$('[data-g=date]');
  holder=null;rows=[];groups=[];individual.clear();days.clear();
  if(!stream||!rail)return;
  index();rail.setAttribute('aria-label',byApp()?'Группы приложений':'Шкала дат');rail.hidden=groups.length===0;calendar.disabled=!groups.length;
  stream.parentNode.classList.toggle('no-dates',rail.hidden);
  if(!groups.length){railType='none';rail.replaceChildren();activeIndex=-1;stream.innerHTML=empty();calendar.querySelector('span').textContent=byApp()?'Приложения':'К дате';return}
  holder=document.createElement('div');holder.className='g-spacer';stream.replaceChildren(holder);
  setupScale();layout(old);
  stream.onscroll=scroll;
  observer=new ResizeObserver(()=>{if(!resizeFrame)resizeFrame=requestAnimationFrame(()=>{resizeFrame=0;resize()})});
  observer.observe(stream);
 }
 function markSelection(){
  for(const button of all('[data-g-day]')){
   const today=days.get(+button.dataset.gDay);
   if(!today)continue;
   const clear=today.files.every(f=>selection.has(f.id));
   const label=clear?'Снять выделение':'Выбрать все';
   button.querySelector('.day-full').textContent=label;button.querySelector('.day-short').textContent=clear?'Снять':'Все';
   button.setAttribute('aria-label',label+' · '+today.label);
  }
 }


 function showCalendar(key,focusDay){
  if(!groups.length)return;
  const chronological=periods.slice().sort((a,b)=>a.key-b.key);
  const p=chronological.find(m=>m.key===key)||groups[Math.max(0,activeIndex)].period;
  monthShown=p.key;
  const monthIndex=chronological.indexOf(p),yearSet=[...new Set(chronological.map(t=>t.year))];
  const monthChoices=chronological.filter(t=>t.year===p.year);
  const select=(label,k,values,current)=>`<label><select aria-label="${label}" data-cal-select="${k}">${values.map(([value,text])=>`<option value="${value}" ${current===value?'selected':''}>${text}</option>`).join('')}</select>${down}</label>`;
  const cells=Array.from({length:new Date(p.year,p.month+1,0).getDate()},(_,i)=>{
   const date=i+1,day=p.days.find(t=>t.date.getDate()===date);
   if(!day)return '<span class="cal-empty">'+date+'</span>';
   return `<button data-cal-day="${day.day}" aria-label="${esc(day.label)} · ${summary(day)}" title="${summary(day)}" style="--density:${Math.round(day.level*100)}%" aria-pressed="${day.id===activeIndex}">${date}</button>`;
  }).join('');
  const dirButton=(dir,text)=>`<button data-cal-month="${chronological[monthIndex+dir]?.key||''}" ${chronological[monthIndex+dir]?'':'disabled'} aria-label="${text}">${glyph(dir===1?'right':'left')}</button>`;
  const html=`<div class="calendar-head">
    ${dirButton(-1,'Предыдущий месяц')}${select('Месяц','month',monthChoices.map(t=>[t.key,monthAt(t.month)]),p.key)}
    ${periods.length>1?`<button data-cal-year="${p.year}" aria-label="${i18n.fill('Месяцы {year} года',{year:p.year})}">${p.year} ${down}</button>`:'<span>'+p.year+'</span>'}${dirButton(1,'Следующий месяц')}
   </div><div class="calendar-body">${names.map((x,i)=>'<span>'+(i18n.id()?new Date(2024,0,1+i).toLocaleDateString(i18n.fmt(),{weekday:'short'}):x)+'</span>').join('')}${'<span></span>'.repeat((new Date(p.year,p.month,1).getDay()+6)%7)}${cells}</div>
   <div class="calendar-end"><button data-cal-day="${chronological.at(-1).days.reduce((a,b)=>a.day<b.day?a:b).day}">${days.has(0)?'Сегодня':'К последней дате'}</button><small>${andCount(p.days.reduce((sum,d)=>sum+d.files.length,0))}</small></div>`;
  if(!$('.date-pop')){
   hideContext();notice.hidden=true;focusBefore=calendar;calendar.setAttribute('aria-expanded','true');
   layer.innerHTML='<section class="pop date-pop" role="dialog" aria-label="Перейти к дате"></section>';
  }
  const panel=$('.date-pop');panel.innerHTML=html;positionMenu(calendar);
  for(const sel of all('select',panel))sel.onchange=()=>{
   const value=+sel.value,year=sel.dataset.calSelect==='year';
   const target=year?chronological.filter(t=>t.year===value).sort((a,b)=>Math.abs(a.month-p.month)-Math.abs(b.month-p.month))[0].key:value;
   showCalendar(target);
   $('.date-pop [data-cal-select='+(year?'year':'month')+']')?.focus({preventScroll:true});
  };
  const day=focusDay??groups[activeIndex]?.day;
  (panel.querySelector('.calendar-body [data-cal-day="'+day+'"]')||panel.querySelector('.calendar-body button'))?.focus({preventScroll:true});
 }
 function showYear(year){
  const list=periods.filter(t=>t.year===year);
  if(!list.length)return;
  const years=[...new Set(periods.map(t=>t.year))].sort((a,b)=>a-b);
  const nav=(step,key)=>`<button data-cal-year="${years[years.indexOf(year)+step]||''}" ${years[years.indexOf(year)+step]?'':'disabled'} aria-label="${step<0?'Предыдущий год':'Следующий год'}">${glyph(key)}</button>`;
  const panel=$('.date-pop');
  panel.innerHTML=`<div class="calendar-head">${nav(-1,'left')}<b>${i18n.fill('{year} год',{year})}</b>${nav(1,'right')}</div>
   <div class="calendar-year-grid">${months.map((name,i)=>{
    const data=list.find(t=>t.month===i);
    return `<button data-cal-month="${data?.key||''}" ${data?'':'disabled'} aria-pressed="${data?.key===monthShown}">${monthAt(i)}<small>${data?andCount(data.count):'—'}</small></button>`;
   }).join('')}</div>`;
  positionMenu(calendar);(panel.querySelector('[aria-pressed=true]')||panel.querySelector('[data-cal-month]:enabled'))?.focus({preventScroll:true});
 }
 function action(b){
  if(b.dataset.calYear){showYear(+b.dataset.calYear);return true}
  if(b.dataset.appJump){
   const target=groups[+b.dataset.appJump];hide();jump(target);return true
  }
  if(b.dataset.g==='date'){
   if(!byApp()){showCalendar();return true}
   const list=groups.map(d=>`<button data-app-jump="${d.id}" class="${d.id===activeIndex?'tinted':''}"><span class="trim">${esc(d.name)}</span>${space}<small>${d.files.length.toLocaleString(i18n.fmt())}</small></button>`);
   menu(b,'<button data-g-option="group" data-value="day">'+icon('recent')+'Вернуть хронологию</button>'+rule+list.join(''),'Приложение из имени файла');
   return true;
  }
  if(b.dataset.calMonth){showCalendar(+b.dataset.calMonth);return true}
  if('calDay' in b.dataset){
   const d=days.get(+b.dataset.calDay);hide();jump(d);return true;
  }
  return false;
 }
 function layerKeys(e){
  if(!$('.date-pop'))return false;
  const k=e.key;
  if($('.calendar-year-grid')){
   if(k==='Escape'){showCalendar(monthShown);return true}
   if(k==='PageUp'||k==='PageDown'){const buttons=all('.calendar-head button');buttons[+(k==='PageDown')]?.click();return true}
   if(e.target.dataset.calMonth&&k.startsWith('Arrow')){
    const cells=all('.calendar-year-grid button');
    const step={ArrowRight:1,ArrowLeft:-1,ArrowDown:3,ArrowUp:-3}[k];
    for(let i=cells.indexOf(e.target)+step;i>=0&&i<cells.length;i+=step)if(!cells[i].disabled){cells[i].focus();break}
    return true;
   }
   return false;
  }
  if(e.target.matches('select')&&k!=='Escape'&&k!=='Tab')return true;
  const focus=e.target.closest('[data-cal-day]'),day=focus?days.get(+focus.dataset.calDay):null;
  if(['PageUp','PageDown'].includes(k)){
   const dir=k==='PageUp'?-1:1;
   const next=periods.filter(x=>dir*(x.key-monthShown)>0).sort((a,b)=>dir*(a.key-b.key))[0];
   if(next)showCalendar(next.key);
   return true;
  }
  if(day&&['ArrowDown','ArrowUp','ArrowRight','ArrowLeft','Home','End'].includes(k)){
   const ordered=groups.slice().sort((a,b)=>b.day-a.day),dir=k==='ArrowUp'||k==='ArrowLeft'?-1:1;
   const next=k==='Home'?ordered[0]:k==='End'?ordered.at(-1):ordered.filter(d=>(day.day-d.day)*dir>0).sort((a,b)=>Math.abs(a.day-day.day+dir*(k==='ArrowDown'||k==='ArrowUp'?7:1))-Math.abs(b.day-day.day+dir*(k==='ArrowDown'||k==='ArrowUp'?7:1)))[0];
   if(next)showCalendar(next.key,next.day);
   return true;
  }
  return false;
 }
 function leave(){restorePoint=remember();stop();stream=null;holder=null;rows=[]}
 return {mount,leave,action,layerKeys,markSelection,focusFile,nextRow,pageFrom,zoomAt,remember,restore:saved=>layout(saved),
  filesOn:day=>days.get(day)?.files||[],resize:()=>layout(remember()),reset:()=>{fresh=true;restorePoint=null;if(stream)stream.scrollTop=0},
  status:()=>({count:groups.reduce((n,d)=>n+d.files.length,0),days:groups.length,months:periods.length,columns:cols,rows:rows.length,active:groups[activeIndex]?.day,live:pool.size,style:railType})};
}
