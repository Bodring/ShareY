// Three ways to compare the same pair. Panning is shared across equal relative positions.
deskPages.compare=(root,pair,{button,src,dimensions,back,expand})=>{
 const local=q=>root.querySelector(q);
 const [first,second]=pair,same=first.res===second.res;
 let diff=false,lastMode=same?"split":"row",swapped=false,side=!same,ratio=1,x=0,y=0,drag=null,split=50;
 const arrow=`<svg aria-hidden="true" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round"><path d="M3 6h14l-4-4m4 12H3l4 4"/></svg>`;
 const art=mode=>`<svg viewBox="0 0 18 18" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linejoin="round" aria-hidden="true">${mode?'<rect x="1.7" y="3.2" width="5.6" height="11.6" rx="1.2"/><rect x="10.7" y="3.2" width="5.6" height="11.6" rx="1.2"/>':'<rect x="1.5" y="3.4" width="15" height="11.2" rx="1.8"/><path d="M9 1v16"/><path fill="currentColor" opacity=".55" d="M3 4h6v10H3z"/>'} </svg>`;
 const pane=idx=>'<div class="pair-pane" data-pane="'+idx+'"><img draggable="false" alt=""></div>';
 const ab=first.originalId===second.id||second.originalId===first.id;
 if(first.originalId===second.id)swapped=true;
 root.innerHTML=`<header class="vx-head">
    <div class="vx-title"><h2 class="trim" id="vx-title">Сравнение${ab?' с оригиналом':''}</h2></div>
    <div class="pair-kind" role="group" aria-label="Способ сравнения">
     ${button('row',art(true),'Снимки рядом','Рядом','','title="Снимки рядом"')}
     ${button('split',art(false),'Наложение снимков','Наложение','','title="Наложение снимков"')}
     ${button('difference',glyph('sliders'),'Карта отличий · D','Отличия','','title="Карта отличий · D"')}
    </div>
    <div class="vx-actions">
     ${button('swap',arrow,'Поменять местами · S','','','data-g="swap"')}
     <i class="vx-divider"></i>
     ${button('expand',glyph('expand'),'Развернуть сравнение')}
     ${button('close',glyph('close'),'Закрыть сравнение · Esc')}
    </div>
   </header>
   <div class="vx-stage pair-stage">
    ${pane(0)}${pane(1)}
    <div class="pair-pane pair-map" hidden><canvas aria-label="Изменённые пиксели выделены розовым"></canvas></div>
    <div class="pair-grip"><i>${glyph('left')}${glyph('right')}</i></div>
    <input type="range" min="0" max="100" value="50" aria-label="Положение границы сравнения" title="Двойной щелчок вернёт границу в центр">
   </div>
   <div class="pair-limits" hidden>
     <strong class="pair-count" role="status"></strong><small class="pair-meta"></small>
     <label>Порог<input type="range" min="0" max="64" value="8" title="Скрывает мелкие различия. Двойной щелчок вернёт 8." aria-label="Порог различий"><output>8</output></label>
     <button type="button" class="vx-btn" data-vx="threshold" title="Вернуть порог 8" aria-label="Вернуть порог 8">${icon('undo')}</button>
   </div>
   <footer class="pair-foot">
    <div class="pair-id"><b class="trim"></b><small class="trim"></small></div>
    <div class="vx-zoom pair-zoom">
     ${button('minus',glyph('minus'),'Уменьшить · −')}
     ${button('reset','','Сбросить увеличение · 0','1×')}
     ${button('plus',glyph('add'),'Увеличить · +')}
    </div>
    <div class="pair-id"><b class="trim"></b><small class="trim"></small></div>
   </footer>`;
 const stage=local('.pair-stage'),range=stage.querySelector('input'),panes=all('[data-pane]',root),labels=all('.pair-id',root);
 const current=i=>pair[swapped?1-i:i];
 const clamp=(v,min,max)=>Math.max(min,Math.min(max,v));
 /*DIFFERENCE*/
 function content(){
  for(const [i,pane] of panes.entries()){
   const f=current(i),img=pane.firstElementChild,caption=labels[i];
   img.src=src(f);img.alt=f.name;
   const title=caption.querySelector('b');
   title.textContent=ab?(f.originalId?'С разметкой':'Оригинал'):f.name;
   title.title=f.name;
   caption.querySelector('small').textContent=[f.res,f.size].filter(Boolean).join(' · ');
  }
 }
 function position(value){
  split=clamp(Math.round(value),0,100);range.value=split;
  stage.style.setProperty('--pair-pct',split+'%');
  range.setAttribute('aria-valuetext','Слева '+split+' %, справа '+(100-split)+' %');
 }
 function fit(){
  const bw=stage.clientWidth,bh=stage.clientHeight,stack=side&&bw<610;
  const paneW=side&&!stack?(bw-1)/2:bw,paneH=stack?(bh-1)/2:bh;
  for(const [i,pane] of panes.entries()){
   const f=current(i),[w,h]=dimensions(f),s=Math.min(paneW/w,paneH/h,1)*ratio;
   const width=w*s,height=h*s;
   Object.assign(pane.style,{width:paneW+'px',height:paneH+'px',left:(i&&side&&!stack?paneW+1:0)+'px',top:(i&&stack?paneH+1:0)+'px'});
   Object.assign(pane.firstElementChild.style,{width:width+'px',height:height+'px',left:(paneW-width)/2+x*Math.max(0,width-paneW)/2+'px',top:(paneH-height)/2+y*Math.max(0,height-paneH)/2+'px'});
  }
  stage.dataset.mode=diff?'difference':side?'row':'split';
  diffPlane.hidden=bar.hidden=!diff;
  if(diff){
   const size=Math.min(bw/map.width,bh/map.height,1)*ratio,w=map.width*size,h=map.height*size;
   Object.assign(map.style,{width:w+'px',height:h+'px',left:(bw-w)/2+x*Math.max(0,w-bw)/2+'px',top:(bh-h)/2+y*Math.max(0,h-bh)/2+'px'});
  }stage.classList.toggle('enlarged',ratio>1);
  range.hidden=side||diff;
  local('[data-vx=difference]').setAttribute('aria-pressed',String(diff));
  local('[data-vx=row]').setAttribute('aria-pressed',String(side));local('[data-vx=split]').setAttribute('aria-pressed',String(!side&&!diff));
  local('[data-vx=minus]').disabled=ratio===1;local('[data-vx=plus]').disabled=ratio===6;
  local('[data-vx=reset]').textContent=ratio.toLocaleString('ru-RU',{maximumFractionDigits:1})+'×';
  position(split);
 }
 function zoom(steps){
  ratio=steps===0?1:clamp(ratio+steps*.5,1,6);if(ratio===1)x=y=0;fit();
 }
 const ro=new ResizeObserver(fit);ro.observe(stage);content();fit();
 range.oninput=()=>position(+range.value);
 range.ondblclick=()=>position(50);
 stage.onwheel=e=>{e.preventDefault();zoom(e.deltaY<0?1:-1)};
 stage.onpointerdown=e=>{
  if(!side&&e.target===range&&e.button===0&&!e.shiftKey)return;
  if(ratio<=1||![0,1].includes(e.button))return;
  e.preventDefault();stage.setPointerCapture(e.pointerId);
  const pane=e.target.closest('.pair-pane')||panes[0],r=pane.getBoundingClientRect(),image=pane.firstElementChild.getBoundingClientRect();
  drag={id:e.pointerId,x,y,px:e.clientX,py:e.clientY,w:Math.max(1,image.width-r.width),h:Math.max(1,image.height-r.height)};
  stage.classList.add('dragging');
 };
 stage.onpointermove=e=>{
  if(drag?.id!==e.pointerId)return;
  x=clamp(drag.x+(e.clientX-drag.px)*2/drag.w,-1,1);y=clamp(drag.y+(e.clientY-drag.py)*2/drag.h,-1,1);fit();
 };
 stage.onlostpointercapture=()=>{drag=null;stage.classList.remove('dragging')};
 function swap(){swapped=!swapped;generation++;pixels=null;content();fit();if(diff)makeMap()}
 function action(b){
  const id=b.dataset.vx;
  switch(id){
   case 'close':back();break;
   case 'swap':swap();break;
   case 'threshold':threshold(8);break;
   case 'split':case 'row':case 'difference':mode(id);break;
   case 'expand':expand();break;
   case 'minus':case 'plus':case 'reset':zoom(id==='minus'?-1:id==='plus'?1:0);break;
  }
  return true;
 }
 function keys(e){
  if(e.key==='Tab'||e.altKey||e.ctrlKey||e.metaKey)return false;
  if(e.key==='Escape'){if(root.closest('.max-view'))expand();else back();return true}
  if(e.code==='KeyF'&&!e.repeat){expand();return true}
  if(e.code==='KeyS'&&!e.repeat){swap();return true}
  if(e.code==='KeyD'&&!e.repeat){mode(diff?lastMode:'difference');return true}
  if(e.key===' '&&!e.target.matches('button')){mode(side?'split':'row');return true}
  if(diff&&['ArrowLeft','ArrowRight','ArrowUp','ArrowDown'].includes(e.key)){
   threshold(limit+(['ArrowLeft','ArrowDown'].includes(e.key)?-1:1)*(e.shiftKey?4:1));return true
  }
  if(['-','=','+','0'].includes(e.key)){zoom(e.key==='0'?0:e.key==='-'?-1:1);return true}
  if(!side&&!diff){
   if(['ArrowLeft','ArrowRight'].includes(e.key)){position(split+(e.key==='ArrowLeft'?-1:1)*(e.shiftKey?10:1));return true}
   if(e.key==='Home'||e.key==='End'){position(e.key==='Home'?0:100);return true}
  }
  return false;
 }
 return {action,keys,dispose(){disposeMap();ro.disconnect()}};
};
