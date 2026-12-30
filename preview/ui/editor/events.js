 function textAt(a,index=-1){
  if(a.locked)return;
  const input=document.createElement('textarea');
  input.className='va-text';input.placeholder='Введите текст';input.autocomplete='off';input.maxLength=4096;
  input.setAttribute('aria-label','Подпись на снимке');input.value=a.text||'';
  local('.vx-stage').append(input);entry={input,a,index};
  input.onblur=()=>commit(true);input.onpointerdown=e=>e.stopPropagation();
  const area=local('.vx-stage'),pos=()=>{
   const r=area.getBoundingClientRect(),b=canvas.getBoundingClientRect(),ratio=area.clientWidth/r.width;
   const width=Math.min(area.clientWidth-20,Math.max(190,Math.min(390,b.width*.5)));
   const x=(b.left-r.left+a.x/w*b.width)*ratio,y=(b.top-r.top+a.y/h*b.height)*ratio;
   input.style.width=width+'px';input.style.height='1px';
   const height=Math.min(area.clientHeight-20,Math.max(60,Math.min(200,input.scrollHeight+6)));
   Object.assign(input.style,{left:clamp(x,10,area.clientWidth-width-10)+'px',top:clamp(y,10,area.clientHeight-height-10)+'px',height:height+'px',borderColor:a.ink});
  };
  input.oninput=()=>{pos();controls()};
  entry.ro=new ResizeObserver(pos);entry.ro.observe(area);entry.ro.observe(canvas);pos();
  input.focus({preventScroll:true});input.select();controls();
 }
 function commit(ok){
  if(!entry)return;
  const {input,a,index,ro}=entry;entry=null;ro.disconnect();
  const text=input.value.trimEnd();input.onblur=null;input.remove();
  if(ok&&text.trim()&&text!==a.text){
   const next={...a,text};delete next.tw;delete next.th;
   contain([next]);
   if(next.tool==='speech-balloon'&&!next.tail){const [l,t,p,q]=box(next);next.tail=[l+p*.25,t+q+Math.max(20,26*scale)]}
   if(index<0)add(next,true);else{record();items[index]=next}
  }
  controls();
 }
 function at(e){
  const p=canvas.getBoundingClientRect();return [clamp((e.clientX-p.left)*w/p.width,0,w),clamp((e.clientY-p.top)*h/p.height,0,h)];
 }
 function update(e){
  if(!drag||drag.id!==e.pointerId)return;
  let [u,v]=at(e);
  if(drag.marquee){
   drag.marquee=pointsBox([[drag.x,drag.y],[u,v]]);
   const [l,t,p,q]=drag.marquee;chosen=new Set(drag.keep);
   if(p>3/zoom()&&q>3/zoom())items.forEach((a,i)=>{
    if(a.locked||isCrop(a))return;
    const [x,y,width,height]=outer(a);
    if(l<=x&&t<=y&&l+p>=x+width&&t+q>=y+height)chosen.add(i);
   });
  }else if(drag.before){
   items=structuredClone(drag.before);
   if(drag.handle)adjustHandle(drag.handle,u,v,e.shiftKey);
   else shiftSelection(u-drag.x,v-drag.y,!e.ctrlKey);
  }else{
   const a=drag.draft,{x,y}=a;
   if(e.shiftKey){
    const dx=u-x,dy=v-y;
    if(['rectangle','ellipse','region-rectangle','region-ellipse','magnify'].includes(a.tool)){
     const n=Math.min(Math.max(Math.abs(dx),Math.abs(dy)),dx<0?x:w-x,dy<0?y:h-y);
     u=x+(dx<0?-n:n);v=y+(dy<0?-n:n);
    }else if(isLine(a)||a.tool==='highlight'){
     const length=Math.hypot(dx,dy),angle=Math.round(4*Math.atan2(dy,dx)/Math.PI)*Math.PI/4;
     u=clamp(x+Math.cos(angle)*length,0,w);v=clamp(y+Math.sin(angle)*length,0,h);
     if(a.tool==='highlight')a.points=[[x,y]];
    }
   }
   if(a.points&&a.points.length<32768&&Math.hypot(u-a.u,v-a.v)>.15*scale)a.points.push([u,v]);
   a.u=u;a.v=v;
   if(a.tool==='measure')local('.va-tip').textContent=rulerText(a);
  }
  schedule();
 }
 function end(ok){
  if(!drag)return;
  const {id,draft:a,before,original,marquee,keep}=drag;drag=null;guides=[];
  if(canvas.hasPointerCapture(id))canvas.releasePointerCapture(id);
  if(marquee){if(!ok)chosen=keep}
  else if(before){
   if(!ok){items=original||before;if(keep)chosen=keep}
   else if(original||JSON.stringify(before)!==JSON.stringify(items))record(original||before);
  }else if(ok&&a){
   const [, ,p,q]=box(a),okPath=a.tool==='region-freehand'?a.points.length>=3:!!a.points;
   if(okPath||(!a.points&&(isLine(a)?Math.hypot(a.x-a.u,a.y-a.v)>1:Math.min(p,q)>1))){
    if(a.tool==='clone')clonePoint=null;
    add(a,isCrop(a)||['measure','clone'].includes(a.tool));
   }
  }
  controls();
 }
 function capturePointer(e){
  if(e.isTrusted)canvas.setPointerCapture(e.pointerId);schedule();
 }
 function begin(e){
  if(drag||spaceHeld||e.button!==0||asking)return;
  e.preventDefault();closeMenu();commit(true);root.focus({preventScroll:true});
  const [x,y]=at(e),id=e.pointerId,handle=e.target.dataset.grabber;
  if(handle){
   drag={id,x,y,handle,before:structuredClone(items),stretch:e.altKey};
  }else if(tool==='select'||e.ctrlKey||e.altKey){
   const i=hit(x,y),keep=new Set(chosen);
   if(i<0){
    if(!e.shiftKey)chosen.clear();
    drag={id,x,y,marquee:[x,y,0,0],keep:e.shiftKey?keep:new Set()};
   }else{
    if(e.shiftKey){select(i,true);return}
    if(!chosen.has(i))select(i);
    if(items[i].locked){controls();return}
    if(e.detail>=2&&isText(items[i])){textAt(items[i],i);return}
    const original=e.altKey?structuredClone(items):null;
    if(e.altKey&&!duplicate(0,0,false))return;
    drag={id,x,y,before:structuredClone(items),original,keep};
   }
  }else{
   const a={tool,...style,x,y,u:x,v:y};
   if(tool==='step'){a.num=items.filter(a=>a.tool==='step').length+1;contain([a]);add(a);return}
   if(isText(a)){textAt(a);return}
   if(tool==='cursor'){a.u=x+32*scale;a.v=y+41*scale;contain([a]);add(a,true);return}
   if(tool==='clone'){
    if(!clonePoint){clonePoint=[x,y];controls();message('Источник выбран. Протяните прямоугольник назначения.');return}
    a.source=[...clonePoint];
   }
   if(['freehand','highlight','region-freehand'].includes(tool))a.points=[[x,y]];
   drag={id,draft:a};chosen.clear();
  }
  capturePointer(e);
 }
 canvas.onpointerdown=begin;bounds.onpointerdown=e=>{if(e.target.dataset.grabber)begin(e)};
 canvas.ondblclick=e=>{
  if(tool!=='select'||entry)return;
  const i=hit(...at(e));if(isText(items[i]))textAt(items[i],i);
 };
 canvas.oncontextmenu=e=>{
  e.preventDefault();if(entry||asking||drag)return;
  const i=hit(...at(e));if(i>=0&&!chosen.has(i))select(i);
  objectsMenu(null,e);
 };
 canvas.onpointermove=e=>{
  if(drag)update(e);
  else if(!spaceHeld&&(tool==='select'||e.ctrlKey))canvas.style.cursor=hit(...at(e))>=0?'move':'default';
 };
 canvas.onpointerup=e=>{if(drag?.id===e.pointerId){update(e);end(true)}};
 canvas.onlostpointercapture=canvas.onpointercancel=e=>{if(drag?.id===e.pointerId)end(false)};
 function release(){if(spaceHeld){spaceHeld=false;controls()}}
 listen(window,'keyup',e=>{if(e.code==='Space'||e.code.startsWith('Control')){release();controls()}});
 listen(window,'blur',()=>{end(false);release()});
 listen(root,'pointerdown',e=>{if(fly&&!menuBox.contains(e.target)&&!menuOrigin?.contains(e.target))closeMenu()},{capture:true});
 const observer=new ResizeObserver(()=>{drawBar();reposition?.();schedule()});observer.observe(root);observer.observe(plane);
 function variant(k){
  const a=one();if(!a){choose(k);return}
  if(a.locked)return;
  record();a.tool=k;
  if(k==='speech-balloon'){const [l,t,p,q]=box(a);a.tail=a.tail||[l+p*.25,t+q+26*scale]}
  else delete a.tail;
  controls();
 }
 function action(b,e){
  const d=b.dataset,key=d.vx;
  if(asking&&!asking.box.contains(b))return true;
  if(key==='tools-all'){toolsMenu(b);return true}
  if(key==='objects'){objectsMenu(b);return true}
  if(key==='style'){styleMenu(b);return true}
  if(key==='save-options'){saveMenu(b);return true}
  const fromMenu=!!fly;closeMenu(fromMenu);
  switch(key){
   case 'resume':resume();break;
   case 'tool':choose(d.tool);break;
   case 'variant':variant(d.alt);break;
   case 'undo':undo(false);break;
   case 'redo':undo(true);break;
   case 'remove':remove();break;
   case 'cancel-edit':cancel();break;
   case 'save':resume();store();break;
   case 'ink':setStyle({ink:colors[+d.color][0]});break;
   case 'weight':setStyle({size:+d.weight});break;
   case 'duplicate':duplicate();break;
   case 'lock':lock();break;
   case 'unlock':lock(true);break;
   case 'copy-style':copyStyle();break;
   case 'paste-style':if(styleClip)setStyle(styleClip);break;
   case 'align':align(d.dir);break;
   case 'up':case 'down':case 'front':case 'back':reorder(key);break;
   case 'guides':markBar.setGuides();message(markBar.guides()?'Направляющие включены':'Направляющие выключены');break;
   case 'classic-edit':if(!dirty()&&!f.clipOnly){nativeApp.file('editor',f);quit()}break;
   case 'select-all':choose('select');chosen=new Set(items.map((_,i)=>i).filter(i=>!items[i].locked&&!isCrop(items[i])));controls();break;
   case 'project':project();break;
   case 'ruler-copy':if(one()?.tool==='measure')nativeApp.send('art',{action:'length',session:id,text:rulerText(one())});break;
   case 'copy-art':case 'export-as':case 'flat-preview':resume();store(key);break;
   case 'scan-private':privacyStamp=stamp;message('Поиск личных данных…');nativeApp.send('art',{action:'privacy',session:id,id:f.id});break;
   default:return false;
  }
  return true;
 }
 function keys(e){
  const k=e.key,code=e.code,ctrl=e.ctrlKey||e.metaKey;
  if(asking){
   if(k==='Escape'){resume();return true}
   if(k==='Tab'){
    const buttons=all('button:enabled',asking.box);
    buttons[(buttons.indexOf(e.target)+(e.shiftKey?-1:1)+buttons.length)%buttons.length].focus();return true;
   }
   return !['Enter',' '].includes(k);
  }
  if(entry){
   if(e.isComposing||k==='Enter'&&e.shiftKey)return false;
   if(k==='Escape'||k==='Enter'){commit(k==='Enter');root.focus();return true}
   if(ctrl&&code==='KeyS'){store();return true}
   return false;
  }
  if(fly){
   if(k==='Escape'){closeMenu(true);return true}
   if(k==='Tab'||(!e.target.matches('input')&&['ArrowDown','ArrowUp'].includes(k))){
    const steps=all('button:enabled,input',menuBox),n=steps.indexOf(e.target);
    if(steps.length)steps[(n+(e.shiftKey||k==='ArrowUp'?-1:1)+steps.length)%steps.length].focus();
    return true;
   }
   if(e.target.matches('input')){
    if(k==='Enter'){e.target.blur();closeMenu(true);return true}
    return false;
   }
   if(['Enter',' '].includes(k))return false;
   closeMenu();
  }
  if(drag){if(k==='Escape')end(false);return true}
  if(ctrl&&!e.altKey){
   if(code==='KeyC'){if(e.shiftKey)copyStyle();else if(!e.repeat)store('copy-art');return true}
   if(code==='KeyV'){if(e.shiftKey){if(styleClip)setStyle(styleClip)}else if(!e.repeat)nativeApp.send('art',{action:'paste',session:id});return true}
   if(code==='KeyS'){if(!e.repeat)store(e.shiftKey?'export-as':'copy-file');return true}
   if(['KeyZ','KeyY'].includes(code)){undo(code==='KeyY'||e.shiftKey);return true}
   if(code==='KeyA'){action({dataset:{vx:'select-all'}});return true}
   if(code==='KeyD'){duplicate();return true}
   if(code==='KeyL'){lock();return true}
   if(['BracketLeft','BracketRight'].includes(code)){reorder(code==='BracketLeft'?e.shiftKey?'back':'down':e.shiftKey?'front':'up');return true}
   return;
  }
  if(e.altKey)return;
  if(k==='Escape'&&clonePoint){clonePoint=null;controls();return true}
  if(k==='Escape'&&chosen.size){select(-1);return true}
  if(k==='ContextMenu'||k==='F10'&&e.shiftKey){objectsMenu(btn('objects')||btn('tools-all'));return true}
  if(['Backspace','Delete'].includes(k)){remove();return true}
  if(k===' '&&!e.target.matches('button')){spaceHeld=true;controls();return true}
  if(keyTool[code]){if(!e.repeat)choose(keyTool[code]);return true}
  if(chosen.size&&k.startsWith('Arrow')){
   if(writable().length){const t=e.shiftKey?10:1;
    if(!e.repeat)record();shiftSelection(k==='ArrowRight'?t:k==='ArrowLeft'?-t:0,k==='ArrowDown'?t:k==='ArrowUp'?-t:0);controls()}
   return true;
  }
  if(k==='Enter'&&isText(one())&&!e.target.matches('button')){textAt(one(),chosen.values().next().value);return true}
 }
