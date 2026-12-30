// Use actual positions in the photo grid for both pointer hit testing and
// navigation landmarks. No second chart and no per-day controls to aim for.
 const short=['янв','фев','мар','апр','мая','июн','июл','авг','сен','окт','ноя','дек'];
 const pics=n=>countLabel(n,['снимок','снимка','снимков']);
 const movies=n=>countLabel(n,['запись','записи','записей']);
 const summary=d=>[d.images?pics(d.images):'',d.videos?movies(d.videos):''].filter(Boolean).join(' · ');
 const maxScroll=()=>Math.max(0,stream.scrollHeight-stream.clientHeight);
 let track,railType='none',hot=null,stepping=false,thumbSize=0,trackHeight=0;
 let pointQueued=0,lastWheel=0,keyboardIndex=-1,scrollEndDay=null;
 function resetCapture(){
  if(pointQueued)cancelAnimationFrame(pointQueued);
  pointQueued=0;hot=null;drag=null;stepping=false;keyboardIndex=-1;lastWheel=0;scrollEndDay=null;
 }
 function dayAt(pos){
  return rows[positionAt(clamp(pos,0,height-1))]?.day;
 }
 const trackY=d=>clamp(trackHeight*d.y/height,0,trackHeight);
 function markerTop(){return clamp(stream.scrollTop/Math.max(1,maxScroll()),0,1)*(trackHeight-thumbSize)}
 function renderMarker(day){
  if(!marker||!day||railType==='none')return;
  marker.style.transform='translateY('+round(markerTop())+')';
  rail.setAttribute('aria-valuenow',day.id+1);
  rail.setAttribute('aria-valuetext',day.label+', '+summary(day));
 }
 function clearHint(){
  hot=null;stepping=false;keyboardIndex=-1;
  if(hoverTip){hoverTip.hidden=true;hoverTip.replaceChildren()}
  rail?.classList.remove('pointing');
 }
 function displayHint(d,y){
  if(!hoverTip||!d||railType==='none')return;
  if(hot!==d){
   const showYear=d.year!==today.getFullYear()||d.day>1&&periods[0].year!==periods.at(-1).year;
   const date=byApp()?esc(d.name):(d.day<2?i18n.t(d.day?'Вчера':'Сегодня')+(i18n.id()===5?'，':', '):'')+
    (i18n.id()?d.date.toLocaleDateString(i18n.fmt(),{day:'numeric',month:'long',...(showYear?{year:'numeric'}:{})}):d.date.getDate()+' '+gen[d.month]+(showYear?' '+d.year:''));
   hoverTip.innerHTML=`<b>${date}</b><span>${summary(d)}</span>`;
   hoverTip.setAttribute('aria-label',d.label+', '+summary(d));hoverTip.dataset.day=d.day;
   hot=d;
  }
  hoverTip.hidden=false;
  const cursor=clamp(y,1,trackHeight-1);
  const half=hoverTip.offsetHeight/2;
  hoverTip.style.top=round(clamp(cursor,half,Math.max(half,trackHeight-half)));
  rail.classList.add('pointing');
 }
 function landmarks(){
  // The first and last captions have priority. A few months of history
  // need month names. Long spans only need years, with quiet month dots.
  const labels=[],dots=[],years=new Set(periods.map(p=>p.year));
  const add=(d,caption)=>labels.push({d,y:clamp(trackY(d),9,trackHeight-9),caption});
  if(years.size>1){
   let last=null;
   for(const p of periods){
    const d=p.days[0];
    if(p.year!==last){add(d,String(p.year));last=p.year}
    else dots.push(trackY(d));
   }
  }else if(periods.length>=2){
   for(const p of periods)add(p.days[0],i18n.id()?p.days[0].date.toLocaleDateString(i18n.fmt(),{month:'short'}):short[p.month]);
  }else{
   for(const d of groups)add(d,i18n.id()?d.date.toLocaleDateString(i18n.fmt(),{day:'numeric',month:'short'}):d.date.getDate()+' '+short[d.month]);
  }
  const occupied=[],result=[];
  const space=years.size>1?40:48;
  for(const a of [labels[0],labels.at(-1),...labels.slice(1,-1)]){
   if(!a||occupied.some(y=>Math.abs(y-a.y)<space))continue;
   occupied.push(a.y);
   result.push(`<span class="g-landmark" style="top:${round(a.y)}" data-anchor="${a.d.day}">${a.caption}</span>`);
  }
  for(const y of dots){
   if(y<5||y>trackHeight-5||occupied.some(t=>Math.abs(y-t)<15))continue;
   occupied.push(y);result.push(`<i class="g-month-dot" style="top:${round(y)}"></i>`);
  }
  return result.join('');
 }
 function paintScale(){
  if(!rail)return;
  resetCapture();clearHint();rail.replaceChildren();marker=track=hoverTip=null;
  const none=!groups.length||maxScroll()<=1;
  const long=!byApp()&&!none&&groups.length>9&&height>=h*3&&h>=240&&rail.clientWidth>=43;
  railType=none?'none':long?'indexed':'simple';
  rail.dataset.kind=railType;rail.classList.toggle('inactive',none);rail.classList.remove('dragging');
  rail.tabIndex=none||groups.length===1?-1:0;
  rail.setAttribute('aria-hidden',String(none||groups.length===1));
  rail.setAttribute('aria-valuemax',Math.max(1,groups.length));
  if(none)return;
  track=document.createElement('div');track.className='g-track';track.setAttribute('aria-hidden','true');rail.append(track);
  trackHeight=track.clientHeight;
  thumbSize=clamp(trackHeight*h/Math.max(h,height),Math.min(34,trackHeight*.34),trackHeight-1);
  track.innerHTML=`<div class="g-landmarks">${long?landmarks():''}</div><span class="g-indicator" style="height:${round(thumbSize)}"></span><div class="g-inspect" hidden></div>`;
  marker=track.querySelector('.g-indicator');hoverTip=track.querySelector('.g-inspect');
  renderMarker(rows[visibleAt(stream.scrollTop)]?.day);
 }
 function position(e){
  const r=track.getBoundingClientRect();
  return clamp((e.clientY-r.top)*trackHeight/Math.max(r.height,1),0,trackHeight);
 }
 function sample(y,e){
  // Only an actual hit on a printed year/month snaps to its first day.
  // The adjacent uninterrupted lane remains available for exact scrubbing.
  const landmark=e?.target.closest('.g-landmark');
  if(landmark&&!drag)return days.get(+landmark.dataset.anchor);
  return dayAt(y/Math.max(trackHeight,1)*height);
 }
 function point(e){
  if(!track||railType==='none'||drag&&e.pointerId!==drag.id)return;
  const y=position(e);stepping=false;keyboardIndex=-1;
  if(!drag){displayHint(sample(y,e),y);return}
  if(Math.abs(y-drag.start)>2)drag.moved=true;
  if(!drag.moved)return;
  const fraction=clamp((y-drag.offset)/Math.max(1,trackHeight-thumbSize),0,1);
  scrollEndDay=null;stream.scrollTop=fraction*maxScroll();render();
  const d=dayAt((stream.scrollTop+drag.offset/Math.max(1,thumbSize)*h));
  displayHint(d,y);
 }
 function goToIndex(d){
  if(!d)return;
  jump(d);
  keyboardIndex=d.id;
  displayHint(d,trackY(d));
 }
 function setupScale(){
  rail.onpointermove=e=>{
   if(!track||e.pointerType==='touch'&&!drag)return;
   if(pointQueued)cancelAnimationFrame(pointQueued);
   pointQueued=requestAnimationFrame(()=>{pointQueued=0;point(e)});
  };
  rail.onpointerleave=()=>{
   if(drag)return;
   if(pointQueued)cancelAnimationFrame(pointQueued);pointQueued=0;clearHint();
  };
  rail.onpointerdown=e=>{
   if(drag||!track||e.button!==0||!e.isPrimary||railType==='none')return;
   e.preventDefault();
   if(pointQueued)cancelAnimationFrame(pointQueued);pointQueued=0;
   const y=position(e),d=stepping&&hot?hot:sample(y,e),t=markerTop();
   const onThumb=e.target===marker||y>=t&&y<=t+thumbSize&&!e.target.closest('.g-landmark');
   if(rail.tabIndex===0)rail.focus({preventScroll:true});
   drag={id:e.pointerId,start:y,offset:onThumb?y-t:y/trackHeight*thumbSize,moved:false,d,onThumb};
   rail.setPointerCapture(e.pointerId);rail.classList.add('dragging');
   displayHint(d,y);
  };
  rail.onpointerup=e=>{
   if(!drag||drag.id!==e.pointerId)return;
   if(pointQueued)cancelAnimationFrame(pointQueued);pointQueued=0;
   point(e);
   if(!drag.moved&&groups.length>1){jump(drag.d);displayHint(drag.d,position(e))}
   else if(!drag.moved&&!drag.onThumb){stream.scrollTop=position(e)/trackHeight*maxScroll();render()}
   drag=null;
   rail.classList.remove('dragging');
   if(e.pointerType==='touch'||!rail.matches(':hover'))clearHint();
  };
  rail.onlostpointercapture=()=>{
   if(!drag)return;
   drag=null;rail.classList.remove('dragging');clearHint();
  };
  rail.onblur=clearHint;
  rail.onfocus=()=>{if(track&&rail.matches(':focus-visible'))displayHint(groups[activeIndex],markerTop()+thumbSize/2)};
  rail.onwheel=e=>{
   if(!track||!groups.length||!e.deltaY)return;
   e.preventDefault();if(drag)return;
   if(groups.length===1){
    stream.scrollTop+=e.deltaY*(e.deltaMode===1?22:e.deltaMode===2?h:1);return;
   }
   if(pointQueued)cancelAnimationFrame(pointQueued);pointQueued=0;
   const now=performance.now();if(lastWheel&&now-lastWheel<45)return;lastWheel=now;
   const d=groups[clamp((hot?.id??activeIndex)+Math.sign(e.deltaY),0,groups.length-1)];
   stepping=true;goToIndex(d);
  };
  rail.onkeydown=e=>{
   const k=e.key;
   if(k==='Enter'||k===' '){e.preventDefault();calendar.click();return}
   if(k==='Escape'){clearHint();rail.blur();e.preventDefault();e.stopPropagation();return}
   if(!['ArrowDown','ArrowUp','ArrowLeft','ArrowRight','Home','End','PageUp','PageDown'].includes(k))return;
   const i=keyboardIndex<0?activeIndex:keyboardIndex;
   const step=['ArrowDown','ArrowRight','PageDown'].includes(k)?1:-1;
   const day=k==='Home'?groups[0]:k==='End'?groups.at(-1):k.startsWith('Page')&&!byApp()?periods[clamp(groups[i].period.index+step,0,periods.length-1)].days[0]:groups[clamp(i+step,0,groups.length-1)];
   e.preventDefault();e.stopPropagation();goToIndex(day);
  };
 }
