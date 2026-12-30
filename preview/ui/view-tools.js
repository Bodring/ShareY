// Context actions for the current image. A late result cannot be attached to another file.
 function removePopup(focus=false){
  const panel=state?.sheet;if(!panel)return;
  state.sheet=null;panel.remove();
  if(state.codes)clearQR();
  for(const child of $('.viewer-dialog').children)child.inert=false;
  const b=$('[data-vx=actions]');b?.setAttribute('aria-expanded','false');
  if(focus)(b||$('.viewer-dialog')).focus({preventScroll:true});
 }
 function clearQR(){
  if(!state?.qr)return;
  nativeApp.send('art',{action:'clear',session:state.qr});
  state.codes=null;state.qr=null;
 }
 function viewMenu(){
  if(state.sheet){removePopup(true);return}
  const f=state.f,top=pinned.has(f.id),rows=[];
  const row=(key,ic,label,shortcut='')=>rows.push(`<button type="button" role="menuitem" data-vx="${key}">${icon(ic)}<span>${label}</span>${shortcut?'<small>'+shortcut+'</small>':''}</button>`);
  if(!f.type){
   row('float',top?'pin-filled':'pin',top?'Открепить снимок':'Закрепить поверх окон','P');
   if(!f.clipOnly)row('text','copy-text','Скопировать текст','Ctrl + T');
   row('qr','qr','Считать QR-код');
   row('measure','tool-line','Измерить расстояние');
  }
  if(!f.clipOnly){
   if(!f.type)rows.push(rule);
   row('reveal','open-folder','Показать в папке','Ctrl + Enter');
   if(f.type!=='gif')row('system','open','Открыть в Windows','Ctrl + O');
   if(!f.type)row('native','tool-freehand','Классический редактор');
  }
  const root=$('.viewer-dialog'),b=$('[data-vx=actions]');
  const menu=document.createElement('div');menu.className='va-fly vx-menu scroll';
  menu.setAttribute('role','menu');menu.setAttribute('aria-label','Действия с файлом');menu.innerHTML=rows.join('');
  root.append(menu);state.sheet=menu;b.setAttribute('aria-expanded','true');
  menu.querySelector('button').focus({preventScroll:true});
 }
 function scanQR(){
  if(state.f.type)return;
  clearQR();state.qr=crypto.randomUUID();
  message('Чтение QR-кода…');
  nativeApp.send('art',{action:'qr',id:state.f.id,session:state.qr});
 }
 function showQR(list){
  removePopup();state.codes=list;state.codeIndex=0;
  const root=$('.viewer-dialog'),wrap=document.createElement('div');
  wrap.className='va-guard qr-result';
  wrap.innerHTML=`<section class="scroll" role="dialog" aria-modal="true" aria-labelledby="qr-caption">
   <div><h3 id="qr-caption">Содержимое QR-кода</h3>${button('qr-end',glyph('close'),'Закрыть · Esc')}</div>
   ${list.length>1?'<nav aria-label="Найденные коды">'+list.map((_,i)=>button('qr-item','','Код '+(i+1),'Код '+(i+1),'','data-index="'+i+'"')).join('')+'</nav>':''}
   <pre class="scroll" tabindex="0" dir="auto"></pre>
   <p role="status" aria-live="polite"></p>
   <div class="qr-footer">${button('qr-open',icon('open'),'Открыть в браузере','В браузере','vx-labeled')}
   ${button('qr-copy',icon('copy'),'Копировать содержимое','Копировать','vx-main')}</div>
  </section>`;
  for(const child of root.children)child.inert=true;
  wrap.onclick=e=>{if(e.target===wrap)removePopup(true)};
  root.append(wrap);state.sheet=wrap;showItem(0);$('[data-vx=qr-copy]').focus({preventScroll:true});
 }
 function showItem(i){
  const {text,host}=state.codes[i];state.codeIndex=i;
  const pre=$('.qr-result pre');pre.textContent=text;pre.scrollTop=0;
  const open=$('[data-vx=qr-open]');open.hidden=!host;
  open.title=host?'Открыть '+host:'';
  $('.qr-result p').textContent=host?'Проверьте адрес перед открытием · '+host:'';
  for(const b of all('[data-vx=qr-item]'))b.setAttribute('aria-pressed',String(+b.dataset.index===i));
 }
 function receive(m){
  if(!state)return;
  if(m.session!==state.qr){state.editor?.deliver?.(m);return}
  if(m.codes){showQR(m.codes);return}
  if(state.codes){$('.qr-result p').textContent=m.text;return}
  if(m.text)message(m.text);
  clearQR();
 }
 function popupKey(e){
  if(!state.sheet)return;
  if(e.key==='Escape'){removePopup(true);return true}
  const qr=!!state.codes;
  if(e.key==='Tab'||!qr&&['ArrowUp','ArrowDown','Home','End'].includes(e.key)){
   const nodes=all('button:not([hidden]),pre',state.sheet);
   const n=nodes.indexOf(e.target),step=e.shiftKey||e.key==='ArrowUp'?-1:1;
   nodes[e.key==='Home'?0:e.key==='End'?nodes.length-1:(n+step+nodes.length)%nodes.length].focus();
   return true;
  }
  return !['Enter',' '].includes(e.key)&&!(qr&&(e.ctrlKey&&e.code==='KeyC'||e.target.tagName==='PRE'));
 }
 function extraCommand(key,d){
  if(key==='actions'){viewMenu();return true}
  if(state.codes){
   if(key==='qr-end')removePopup(true);
   if(key==='qr-item')showItem(+d.index);
   if(key==='qr-open'||key==='qr-copy')nativeApp.send('art',{action:key==='qr-open'?'visit':'copyQR',session:state.qr,index:state.codeIndex});
   return true;
  }
  if(state.sheet)removePopup(true);
  if(key==='qr'){scanQR();return true}
  if(key==='float'){nativeApp.file('float',state.f);return true}
  if(key==='measure'){edit('measure');return true}
  return false;
 }
