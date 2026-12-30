const formatPreview=(()=>{
 let timer=0,serial=0,stamp='',outstanding=0;
 const cache=new Map(),filters=['Авто','Lanczos 3','Бикубический','Ближайший пиксель'];
 const edge=(n,p)=>Math.floor((n*p+50)/100);
 const dims=(target,p)=>target?.width&&target?.height?[edge(target.width,p),edge(target.height,p)]:null;
 function output(){
  return `<details id="scale-settings"${tuning.scale!==100?' open':''}>
   <summary>${glyph('right')}<span>Масштаб результата</span><b id="scale-title"></b></summary>
   <div class="scale-sheet">
    <div class="scale-core">
     <div class="scale-line"><label for="scale-val">Увеличение</label>
     <div class="scale-stops">${[100,150,200,300].map(p=>`<button type="button" data-scale="${p}">${p/100===1.5?'1,5':p/100}×</button>`).join('')}</div>
     <div class="encode-value"><input type="number" class="n-value" id="scale-val" data-key="scale" aria-label="Масштаб результата, проценты" step="1" min="100" max="800"><span>%</span></div>
     </div>
     <div class="scale-line" data-upscale><span>Фильтр</span>${deskPages.pick('filter',filters.map((t,i)=>[i,t]),tuning.filter,'Фильтр увеличения','resample')}</div>
     <div data-upscale>${deskPages.control('all','Увеличивать окна и мониторы',tuning.all,'','format-prop')}</div>
    </div>
    <div class="scale-info"><b>Размер в пикселях</b><div id="projected"></div>
     <p id="scale-note"></p><p>Для снимка увеличиваются готовые пиксели. Для PDF доступен повторный рендеринг страницы.</p>
    </div>
   </div></details>`;
 }
 function mount(){
  $('#scale-settings').ontoggle=()=>{if(beforeFormat)drawerScroll(true)};
  $('[data-resample=filter]').onchange=e=>{tuning.filter=+e.target.value;syncFormat()};
 }
 function expand(){
  const el=$('#scale-settings');if(!el)return;el.open=true;
  requestAnimationFrame(()=>{$('#scale-val')?.focus({preventScroll:true});drawerScroll(true)});
 }
 function adjust(b){
  if(!beforeFormat)return false;
  if(b.dataset.scale){tuning.scale=+b.dataset.scale}
  else if(b.dataset.formatProp==='all')tuning.all=!tuning.all;
  else return false;
  syncFormat();return true;
 }
 function syncScale(){
  const p=tuning.scale;
  $('#scale-title').textContent=p+'%'+(p===100?'':' · '+filters[tuning.filter]);
  for(const b of all('[data-upscale]'))b.hidden=p===100;
  for(const b of all('#scale-settings [data-scale]'))b.setAttribute('aria-pressed',String(+b.dataset.scale===p));
  $('[data-format-prop=all]').setAttribute('aria-checked',String(tuning.all));
  $('[data-resample=filter]').value=tuning.filter;
  const whole=tuning.all?p:100;
  const targets=[['Пример',dims({width:336,height:144},p)],
   ['Окно ≈',dims(nativeWindows[windowIndex],whole)],
   [nativeScreens[monitor]?.name||'Монитор',dims(nativeScreens[monitor],whole)]].filter(([,d])=>d);
  $('#projected').innerHTML=targets.map(([n,d])=>`<div><span>${esc(n)}</span><b>${d.join(' × ')}</b></div>`).join('');
  const note=$('#scale-note'),over=targets.some(([,v])=>Math.max(...v)>65535||v[0]*v[1]>536870912),
   heavy=whole>100&&targets.some(([,v])=>v[0]*v[1]>33554432);
  note.classList.toggle('oversize',over||heavy);
  note.textContent=over?'Размер превышает предел кодировщика. Уменьшите масштаб.':heavy?'Больше 32 Мп. Для буфера выберите меньший масштаб.':p===100?'Сохраняется исходное разрешение.':tuning.filter===3?'Для пиксельной графики без сглаживания.':'Для обычных снимков подойдёт «Авто».';
 }
 function note(jpeg){
  const trial=opts.format==='Авто'&&beforeFormat.preview;
  $('.encode-comment').textContent=trial?'Проба '+(jpeg?'JPEG':'PNG')+'. Автовыбор зависит от размера PNG.':
   jpeg?'Потяните разделитель, чтобы сравнить детали.':'PNG сохраняет все детали при любом сжатии.';
 }
 function render(m){
  if(!beforeFormat||!$('#sample-bytes'))return;
  if(!m.bytes){$('#sample-bytes').title='Точный расчёт недоступен. Показана оценка.';return}
  note(m.jpeg);
  $('#sample-bytes').textContent=(m.jpeg?'JPEG':'PNG')+' · '+ruNum(m.bytes/1000,1)+' КБ';
  $('#sample-bytes').title=ruNum(m.bytes)+' байт · Точный размер примера';
  $('#sample-bytes').dataset.exact=String(m.bytes);
  $('#preview-caption').textContent='Пример · '+m.width+' × '+m.height;
  const before=$('.compare-frame img:not(.processed)'),after=$('.compare-frame .processed');
  if(before.getAttribute('src')!==m.source)before.src=m.source;
  if(after.getAttribute('src')!==m.output)after.src=m.output;
 }
 function receive(m){
  if(!beforeFormat||m.serial!==serial)return;
  outstanding=0;
  if(m.bytes){
   if(cache.size>=10)cache.delete(cache.keys().next().value);
   cache.set(stamp,m);
  }
  render(m);
 }
 function sync(){
  syncScale();
  const format=opts.format==='Авто'&&['PNG','JPEG'].includes(beforeFormat.preview)?beforeFormat.preview:opts.format;
  const params={format:['PNG','JPEG','Авто'].indexOf(format),jpeg:tuning.jpeg,png:tuning.png,limit:tuning.limit,scale:tuning.scale,filter:tuning.filter};
  const key=JSON.stringify(params);
  $('#sample-bytes').dataset.exact='';$('#sample-bytes').title='Быстрая оценка размера примера';
  if(cache.has(key)){clearTimeout(timer);stamp=key;++serial;render(cache.get(key));return}
  if(stamp===key&&outstanding===serial)return;
  stamp=key;clearTimeout(timer);const value=++serial;
  timer=setTimeout(()=>{
   if(beforeFormat&&value===serial&&$('.compare-frame img')?.naturalWidth){
    outstanding=value;nativeApp.send('estimate',{...params,serial:value});
   }
  },230);
 }
 function stop(){
  ++serial;stamp='';clearTimeout(timer);
  if(outstanding){nativeApp.send('estimate',{serial:0});outstanding=0}
 }
 return {output,adjust,expand,mount,sync,stop,receive,note};
})();
