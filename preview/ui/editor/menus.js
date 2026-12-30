 const toolBtn=(key,mode='')=>{
  const shortcut=keysByTool[key],title=names[key]+(shortcut?' · '+shortcut:'');
  return button('tool',art(key),title,names[key],mode,`data-tool="${key}" title="${title}" aria-pressed="${key===tool}" ${shortcut?'aria-keyshortcuts="'+shortcut+'"':''}`);
 };
 function drawBar(){
  let tools=short();
  const tier=root.clientWidth<590?7:root.clientWidth<810?9:10;
  tools=tools.slice(0,tier);
  if(!tools.includes(tool)&&tool!=='select'){
   if(tools.length>=tier)tools.pop();
   tools.push(tool);
  }
  const signature=tools.join()+markBar.contrast();if(signature===displayBar)return;
  displayBar=signature;
  const bar=local('.vx-toolbar');bar.classList.toggle('high-ink',markBar.contrast());
  bar.innerHTML=tools.map(k=>toolBtn(k)).join('')+'<i class="vx-divider"></i>'+
    button('tools-all',glyph('down'),'Все инструменты','Ещё','va-all','title="Все инструменты" aria-expanded="false"');
 }
 const metatips={
  select:'Выделите объект · Shift добавляет к выбору',arrow:'Shift фиксирует угол',line:'Shift фиксирует угол',
  rectangle:'Shift для квадрата',ellipse:'Shift для круга',highlight:'Shift для прямой',text:'Щёлкните по снимку для ввода',
  'speech-balloon':'Щёлкните, чтобы добавить выноску',step:'Щелчок добавит номер',clone:'Выберите источник штампа',
  cursor:'Щелчок вставит указатель',pixelate:'Для личных данных выберите «Скрыть данные»',blur:'Для личных данных выберите «Скрыть данные»',
  cover:'Непрозрачная заливка на готовой копии',measure:'Проведите отрезок для измерения',spotlight:'Обведите деталь на снимке',
  magnify:'Обведите участок для увеличения'
 };
 function controls(){
  drawBar();
  const a=one(),value=a||style,kind=a?.tool||tool,disabled=chosen.size>0&&!writable().length;
  for(const b of all('[data-tool]',root))b.setAttribute('aria-pressed',String(b.dataset.tool===tool));
  const ink=chosen.size>1?writable().some(t=>needsColor(t.tool)):needsColor(kind);
  const size=chosen.size>1?writable().some(t=>weighted(t.tool)):weighted(kind);
  local('.va-colors').hidden=!ink||disabled;
  local('.va-sizes').hidden=!size||disabled;
  local('.vx-foot>.vx-divider').hidden=!ink||!size||disabled;
  for(const b of all('[data-color]',root))b.setAttribute('aria-pressed',String(colors[+b.dataset.color][0]===value.ink));
  for(const b of all('[data-weight]',root)){
   const i=+b.dataset.weight;
   b.setAttribute('aria-pressed',String(i===value.size));
   b.title=kind==='magnify'?['1,5×','2×','3×'][i]:effect({tool:kind})?['Слабый','Средний','Сильный'][i]+' эффект':
      isText({tool:kind})||kind==='step'?['Мелкий','Средний','Крупный'][i]+' размер':['Тонкая','Средняя','Толстая'][i]+' линия';
   b.setAttribute('aria-label',b.title);
  }
  btn('undo').disabled=!past.length;btn('redo').disabled=!future.length;
  btn('save').disabled=!(capture||items.length||entry?.input.value.trim());btn('remove').disabled=!writable().length;
  const opts=local('.va-options'),sig=[kind,chosen.size,disabled,ink,!!styleClip,...selected().map(t=>!!t.locked)].join();
  if(currentStyle!==sig){
   currentStyle=sig;
   let html='';
   if(!disabled&&(isLine({tool:kind})&&kind!=='measure'||isText({tool:kind}))){
    const alt={arrow:'line',line:'arrow',text:'speech-balloon','speech-balloon':'text'}[kind];
    html+=button('variant',art(alt),'Сменить на «'+names[alt]+'»',names[alt],'va-alternative','data-alt="'+alt+'" title="Сменить на «'+names[alt]+'»"');
   }
   if(kind==='measure'&&a)html+=button('ruler-copy',icon('copy'),'Копировать длину в пикселях','Длина');
   if(!disabled&&(ink||canFade(kind)||chosen.size>1))html+=button('style',glyph('sliders'),'Свойства','','','aria-expanded="false"');
   if(chosen.size)html+=button('objects',glyph('list'),disabled?'Снять блокировку или изменить выделение':'Действия с объектами',disabled?'Заблокирован':chosen.size>1?'Выбрано '+chosen.size:'Объект','va-objects','aria-expanded="false"');
   opts.innerHTML=html;
  }
  help=entry?'Shift + Enter — новая строка · Enter — готово':spaceHeld?'Перетащите холст':a?.tool==='measure'?rulerText(a):
    a?.locked?'Ctrl + L для разблокировки':chosen.size>1?'Стрелки для сдвига всей группы':a?'Стрелки для сдвига · Ctrl + D для копии':
    tool==='clone'&&clonePoint?'Протяните штамп в нужном месте':metatips[tool]||'Пробел для перемещения холста';
  local('.va-tip').textContent=help;
  canvas.style.cursor=spaceHeld?'grab':tool==='select'?'default':isText({tool})?'text':'crosshair';
  schedule();
 }
 let menuOrigin=null,reposition=null;
 const row=(cmd,label,detail='',disabled=false,extra='')=>`<button type="button" data-vx="${cmd}" ${disabled?'disabled':''} ${extra}><span>${esc(label)}</span>${detail?'<small>'+esc(detail)+'</small>':''}</button>`;
 function closeMenu(focus=false){
  menuOrigin?.setAttribute('aria-expanded','false');
  fly='';menuBox.replaceChildren();menuBox.hidden=true;
  if(focus)(menuOrigin?.isConnected?menuOrigin:root).focus({preventScroll:true});
  menuOrigin=null;reposition=null;
 }
 function openMenu(kind,html,b,e){
  if(fly===kind){closeMenu(true);return false}
  closeMenu();fly=kind;
  menuOrigin=b;menuOrigin?.setAttribute('aria-expanded','true');
  menuBox.dataset.fly=kind;
  menuBox.innerHTML=html;menuBox.hidden=false;menuBox.scrollTop=0;
  reposition=()=>{
  const r=root.getBoundingClientRect(),d=b?.getBoundingClientRect(),factor=root.clientWidth/r.width;
  const anchor=d?(d.right-r.left)*factor:e?(e.clientX-r.left)*factor:root.clientWidth-12;
  const x=d?anchor-menuBox.offsetWidth:anchor;
  const y=d?(d.bottom-r.top)*factor+6:e?(e.clientY-r.top)*factor:18;
  const flipped=y+menuBox.offsetHeight>root.clientHeight-12&&d?(d.top-r.top)*factor-menuBox.offsetHeight-6:y;
  menuBox.style.left=clamp(x,10,root.clientWidth-menuBox.offsetWidth-10)+'px';
  menuBox.style.top=clamp(flipped,10,root.clientHeight-menuBox.offsetHeight-10)+'px';
  };reposition();
  // The visible strings are localized during the mutation microtask.
  if(i18n.id())queueMicrotask(()=>{if(!disposed&&!menuBox.hidden)reposition?.()});
  (menuBox.querySelector('[aria-pressed=true]')||menuBox.querySelector('button:enabled,input'))?.focus({preventScroll:true});
  return true;
 }
 function toolsMenu(b){
  const groups=[['Рисование',['select','arrow','line','rectangle','ellipse','freehand','highlight']],['Подписи',['text','speech-balloon','step','measure']],
   ['Вставка',['image','cursor','clone']],['Эффекты',['pixelate','blur','cover','magnify','spotlight']],['Обрезка',['region-rectangle','region-ellipse','region-freehand']]];
  const disabled=items.length>0||!!entry;
  openMenu('tools',`<div class="va-toolgroups">${groups.map(([label,group])=>`<div><h3>${label}</h3>${group.map(k=>toolBtn(k)).join('')}</div>`).join('')}</div>
    <div class="va-toolfoot">${row('scan-private','Найти личные данные…','OCR')}
    ${!f.clipOnly?row('classic-edit','Классический редактор',disabled?'До начала правок':'Открыть оригинал',disabled):''}</div>`,b);
 }
 function objectsMenu(b,e){
  const n=writable().length,a=one(),any=chosen.size>0,disabled=!n,locked=items.some(t=>t.locked);
  const positions=[['left','Слева'],['hcenter','По центру'],['right','Справа'],['top','Сверху'],['vcenter','Посередине'],['bottom','Снизу']];
  const layout=n<2?'':`<h3>Выровнять</h3><div class="va-align">${positions.map(([k,t])=>row('align',t,'',false,'data-dir="'+k+'"')).join('')}</div>
   ${n<3?'':row('align','Равные интервалы по горизонтали','',false,'data-dir="space-x"')+row('align','Равные интервалы по вертикали','',false,'data-dir="space-y"')}`;
  const levels=!disabled&&writable().some(t=>t.tool!=='cover'&&!isCrop(t));
  openMenu('objects',layout+row('guides','Умные направляющие',markBar.guides()?'Вкл':'Выкл')+rule+
   (any?row('duplicate','Дублировать','Ctrl + D',disabled||isCrop(a))+row('lock',disabled?'Разблокировать':'Заблокировать','Ctrl + L',!!isCrop(a)):'')+
   (locked?row('unlock','Снять все блокировки'):'')+
   (levels?rule+row('up','Выше','Ctrl + ]')+row('down','Ниже','Ctrl + [')+row('front','На передний план','Ctrl + Shift + ]')+row('back','На задний план','Ctrl + Shift + ['):'')+
   (a&&!a.locked&&!isCrop(a)?rule+row('copy-style','Копировать стиль','Ctrl + Shift + C')+row('paste-style','Вставить стиль','Ctrl + Shift + V',!styleClip):'')+
   (n?rule+row('remove','Удалить','Delete'):'')+row('select-all','Выделить всё','Ctrl + A',!items.length),b,e);
 }
 function styleMenu(b){
  const a=one()||writable()[0]||{...style,tool};
  const showInk=needsColor(a.tool),alpha=canFade(a.tool);
  if(!openMenu('style',`<h3>Свойства · ${names[a.tool]}</h3>
    ${showInk?`<label>Цвет HEX<input id="va-hex" type="text" maxlength="7" autocomplete="off" value="${a.ink}" aria-label="Цвет HEX"></label>`:''}
    ${alpha?`<label>Непрозрачность <output>${a.opacity}%</output></label><input type="range" id="va-alpha" min="5" max="100" value="${a.opacity}" aria-label="Непрозрачность">`:''}
    ${a.tool==='cover'?'<p>На копии заливка всегда непрозрачна.</p>':''}
    ${one()&&!isCrop(a)&&a.tool!=='cover'?`<label>Поворот<input id="va-angle" type="number" min="-360" max="360" value="${Math.round((a.angle||0)*180/Math.PI)}" aria-label="Поворот в градусах"></label>`:''}
    ${rule}${row('copy-style','Копировать стиль','Ctrl + Shift + C')}${row('paste-style','Вставить стиль','Ctrl + Shift + V',!styleClip)}`,b))return;
  const alphaSlider=local('#va-alpha'),ink=local('#va-hex'),angle=local('#va-angle');
  if(ink){
   ink.oninput=()=>ink.setAttribute('aria-invalid',String(!/^#?[0-9a-f]{6}$/i.test(ink.value)));
   ink.onchange=()=>{
    if(!/^#?[0-9a-f]{6}$/i.test(ink.value)){ink.value=a.ink;ink.oninput();return}
    setStyle({ink:'#'+ink.value.slice(-6).toLowerCase()});
   };
  }
  if(angle)angle.onchange=()=>{
   if(angle.value===''||!angle.validity.valid){angle.value=Math.round((a.angle||0)*180/Math.PI);return}
   record();a.angle=+angle.value*Math.PI/180;contain([a]);controls();
  };
  if(alphaSlider){
   let started=false;
   alphaSlider.oninput=()=>{local('.va-fly output').textContent=alphaSlider.value+'%';setStyle({opacity:+alphaSlider.value},!started);started=true};
   alphaSlider.onchange=()=>started=false;
  }
 }
 function saveMenu(b){
  const [,,p,q]=cropBox();
  if(!openMenu('export',`<h3>Готовая копия · PNG</h3><label>Масштаб <input type="number" min="10" max="800" step="1" value="${exportScale}" id="export-size" aria-label="Масштаб экспорта, проценты">%</label>
   <p id="export-measure"></p>${row('export-as','Экспортировать копию…','Ctrl + Shift + S')}
   ${row('flat-preview','Проверить копию')+row('copy-art','Копировать','Ctrl + C')+rule}
   <h3>Проект ShareY</h3><p>Содержит исходник и все слои, в том числе скрытые участки. Для отправки используйте PNG.</p>
   ${row('project','Сохранить проект…','.sharey')}`,b))return;
  const input=local('#export-size');
  input.oninput=()=>{
   const valid=input.validity.valid&&input.value!=='';
   if(valid)exportScale=+input.value;
   const [x,y,ok]=exportInfo(p,q);
   local('#export-measure').textContent=valid?x+' × '+y+' пкс'+(ok?'':' · уменьшите масштаб'):'Допустимо от 10 до 800%';
   for(const el of all('[data-vx=export-as],[data-vx=flat-preview],[data-vx=copy-art]',menuBox))el.disabled=!valid||!ok;
  };input.oninput();
 }
