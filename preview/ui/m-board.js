// The signed tool IDs are the order/visibility pairs in the Windows editor.
const markBar=(()=>{
 const groups=['Все группы','Выделение','Рисование','Подписи','Вставка','Эффекты'];
 const defs=[
  ['region-rectangle','Прямоугольная область'],['region-ellipse','Овальная область'],['region-freehand','Произвольная область'],['select','Выбор объекта'],
  ['rectangle','Рамка'],['ellipse','Эллипс'],['line','Линия'],['arrow','Стрелка'],['freehand','Перо'],
  ['text','Текст'],['speech-balloon','Выноска'],['step','Номер'],
  ['image','Изображение'],['clone','Штамп'],['emoji','Эмодзи'],['cursor','Указатель мыши'],
  ['highlight','Маркер'],['smart-eraser','Умный ластик'],['blur','Размытие'],['pixelate','Мозаика'],['magnify','Лупа'],['spotlight','Подсветка']
 ].map(([key,title],i)=>({key,title,id:i+1,group:i<4?1:i<9?2:i<12?3:i<16?4:5}));
 const base=defs.map(x=>x.id),basic=base.map(k=>k===1||k>=4&&k<=10||k===18||k===20?k:-k);
 const label=()=>String(order)===String(base)?'Все':String(order)===String(basic)?'Основные':'Своя';
 const desc=()=>label()+' · '+order.filter(k=>k>0).length+' из '+base.length;
 const tool=k=>defs[Math.abs(k)-1];
 const active=()=>order.filter(k=>k>0).map(k=>tool(k).key);
 const contrast=()=>strong||high||matchMedia('(forced-colors: active)').matches;
 let order=[...base],strong=true,high=false,guides=false,old=null,filter=0,pending=0;
 function receive(m){
  if(m.saved!==0&&pending>0)pending--;
  if(pending)return;
  if(m.saved<0){old=null;notify('Не удалось сохранить панель. Закройте классическое окно и повторите.')}
  const changed=String(order)!==String(m.order)||strong!==!!(m.flags&1)||guides!==!!(m.flags&2)||high!==!!(m.flags&4);
  order=m.order;strong=!!(m.flags&1);guides=!!(m.flags&2);high=!!(m.flags&4);
  if(changed)refresh();
 }
 function post(list,newStrong=strong,remember=true){
  if(!list.some(k=>[1,2,3].includes(k))){notify('Оставьте хотя бы одну форму выделения.');return false}
  if(remember)old={order:[...order],strong};
  order=list;strong=newStrong;
  pending++;
  nativeApp.send('toolbar',{action:1,value:+strong,order:order.join(',')});
  return true;
 }
 function setGuides(){
  guides=!guides;pending++;
  nativeApp.send('toolbar',{action:2,value:+guides});
  refresh('[data-board=guides]');
 }
 const setting=(name,label,on,desc='')=>deskPages.control(name,label,on,desc,'board');
 function content(){
  const selected=label()==='Основные'?'basic':label()==='Все'?'all':'';
  const values=order.filter(k=>!filter||tool(k).group===filter);
  return `<div id="board-inner">
    <div class="config-row board-sets"><div>Набор инструментов</div><span>
    <button class="pcmd plain" data-board="undo" title="Отменить изменение" aria-label="Отменить изменение" ${!old?'disabled':''}>${icon('undo')}</button>
    ${deskPages.group('Набор инструментов',[['basic','Основные'],['all','Все']],selected,'board')}</span></div>
    <div class="board-sample${contrast()?' high-ink':''}" role="img" aria-label="Предпросмотр панели">${order.filter(k=>k>0).map(k=>`<span title="${esc(tool(k).title)}">${icon('tool-'+tool(k).key)}</span>`).join('')}${order.some(k=>k<0)?'<span title="Ещё">•••</span>':''}</div>
    <div class="config-row board-filter"><div>Порядок и видимость<small>Перетащите строку или нажмите Ctrl + ↑ / ↓</small></div>
     ${deskPages.pick('group',groups.map((g,i)=>[i,g]),filter,'Группа инструментов','board-filter')}</div>
    <div class="board-list scroll${contrast()?' high-ink':''}" role="list" aria-label="Состав панели">
     ${values.map(k=>{
      const id=Math.abs(k),t=tool(id),shown=k>0;
      const only=shown&&id<=3&&order.filter(a=>a>0&&a<=3).length===1;
      return `<div class="bar-item" role="listitem" data-slot-id="${id}">
       <button class="reorder" data-board="order" data-slot="${id}" aria-label="Переместить, ${esc(t.title)}" aria-keyshortcuts="Control+ArrowUp Control+ArrowDown" title="Перетаскивание или Ctrl + ↑ / ↓"><i></i></button>
       <button type="button" data-board="show" data-slot="${id}" aria-pressed="${shown}" aria-label="${esc(t.title)}, на панели" ${only?'disabled title="Нужна хотя бы одна форма выделения"':''}>
        ${icon('tool-'+t.key)}<span>${esc(t.title)}${!filter?'<small>'+groups[t.group]+'</small>':''}</span><i>${shown?glyph('check'):''}</i>
       </button></div>`;
     }).join('')}</div>
    <p class="sys-copy">Скрытые инструменты доступны в меню «Ещё». Формы области используются при захвате.</p>
    ${setting('strong','Повышенный контраст значков',strong,high?'Контрастная тема Windows включена.':'')}
    ${setting('guides','Умные направляющие',guides,'При выравнивании объектов. Удерживайте Ctrl, чтобы временно отключить привязку.')}
    <button class="config-nav" data-classic="18">${icon('settings')}<span>Оформление панели<small>Скругление и дополнительные параметры классического редактора</small></span>${glyph('arrow')}</button>
   </div>`;
 }
 function settings(more){return more('markbar','Панель редактора',desc(),content())}
 function refresh(focus=''){
  const host=$('#board-inner');if(!host)return;
  const top=$('.board-list').scrollTop;
  $('[data-group=markbar] summary small').textContent=desc();
  host.outerHTML=content();mount();$('.board-list').scrollTop=top;
  if(focus){const target=$(focus);target?.focus({preventScroll:true});target?.closest('.bar-item')?.scrollIntoView({block:'nearest'})}
 }
 const seek=id=>'[data-board=order][data-slot="'+id+'"]';
 function move(id,target){
  const pos=order.findIndex(k=>Math.abs(k)===id),dest=order.findIndex(k=>Math.abs(k)===target);
  if(pos<0||dest<0||pos===dest)return;
  const list=[...order];list.splice(dest,0,...list.splice(pos,1));
  post(list);refresh(seek(id));
 }
 function mount(){
  const list=$('.board-list');if(!list)return;
  $('[data-board-filter]').onchange=e=>{filter=+e.target.value;refresh('[data-board-filter]');$('.board-list').scrollTop=0};
  list.onkeydown=e=>{
   if(!e.ctrlKey||!['ArrowUp','ArrowDown'].includes(e.key))return;
   const id=+e.target.closest('button')?.dataset.slot;if(!id)return;
   e.preventDefault();e.stopPropagation();
   const rows=all('.bar-item',list).map(el=>+el.dataset.slotId),index=rows.indexOf(id);
   move(id,rows[index+(e.key==='ArrowUp'?-1:1)]);
  };
  list.onpointerdown=e=>{
   const handle=e.target.closest('[data-board=order]');if(!handle||e.button!==0)return;
   const from=+handle.dataset.slot;let target=from;
   handle.setPointerCapture(e.pointerId);
   const row=handle.closest('.bar-item');row.classList.add('picked');
   handle.onpointermove=ev=>{
    const box=list.getBoundingClientRect();
    if(ev.clientY<box.top+20)list.scrollTop-=12;
    if(ev.clientY>box.bottom-20)list.scrollTop+=12;
    const to=document.elementFromPoint(Math.min(box.right-26,Math.max(box.left+5,ev.clientX)),Math.max(box.top+3,Math.min(box.bottom-3,ev.clientY)))?.closest('.bar-item');
    if(to&&list.contains(to)){
     target=+to.dataset.slotId;
     for(const el of all('.bar-item',list))el.classList.toggle('target',el===to&&el!==row);
    }
   };
   handle.onlostpointercapture=handle.onpointercancel=handle.onpointerup=ev=>{
    handle.onpointermove=handle.onlostpointercapture=handle.onpointercancel=handle.onpointerup=null;
    for(const el of all('.bar-item',list))el.classList.remove('target','picked');
    if(ev.type==='pointerup')move(from,target);
   };
  };
 }
 function click(b){
  const k=b.dataset.board,id=+b.dataset.slot;
  if(k==='open'){
   deskPages.go('regionSettings');
   const panel=$('[data-group=markbar]');if(panel){panel.open=true;panel.querySelector('summary').focus({preventScroll:true});panel.scrollIntoView({block:'start'})}
   return;
  }
  if(k==='guides'){setGuides();return}
  if(k==='order')return;
  if(k==='all'||k==='basic'){
   const next=k==='all'?base:basic;if(String(order)===String(next))return;
   post([...next]);filter=0;
  }else if(k==='undo'&&old){post([...old.order],old.strong,false);old=null}
  else if(k==='strong')post([...order],!strong);
  else if(k==='show')post(order.map(n=>Math.abs(n)===id?-n:n));
  else return;
  refresh(k==='show'?'[data-board=show][data-slot="'+id+'"]':k==='undo'?'[data-group=markbar] summary':'[data-board='+k+']');
 }
 return {settings,mount,receive,click,active,defs,groups,contrast,guides:()=>guides,setGuides,list:()=>[...order],post,ready:()=>pending===0};
})();
