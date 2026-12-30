
// Colour artwork for actions that have no matching 16 px Classic glyph in the release.
const adjunct=(()=>{
 const tones={sheet:['#fff','#fafbf9','#c6d3df'],blue:['#def7ff','#63bbf0','#1766a7'],green:['#d6ffad','#90d151','#3c8c36'],gold:['#fff9ad','#ffd44e','#ec8616'],steel:['#ffffff','#c7d0dc','#8992a0']};
 const defs=Object.entries(tones).map(([k,c])=>`<linearGradient id="${k}" x1="0" x2="0" y1="0" y2="1"><stop stop-color="${c[0]}"/><stop offset=".48" stop-color="${c[1]}"/><stop offset="1" stop-color="${c[2]}"/></linearGradient>`).join('');
 const sheet='<path d="M2.5 1.5h8l2 2v11h-10Z" stroke="#677889" fill="url(#sheet)"/><path d="M10 2v2h2" fill="#a8bace"/>';
 const clock='<circle cx="8" cy="8" r="7" fill="url(#blue)" stroke="#38668f" stroke-width=".8"/><circle cx="8" cy="8" r="5.4" fill="url(#sheet)" stroke="#5482a0" stroke-width=".65"/><path d="M8 4v4l3 1.5" stroke="#334052" stroke-width="1.2" stroke-linecap="round" fill="none"/><circle cx="8" cy="8" r="1" fill="#b4392d"/>';
 const arrow='<path d="M1.5 8A6.6 6.6 0 0 1 12 2.9L14.4 1v6H8.5l2.1-2.2A4.5 4.5 0 0 0 3.8 8Z" fill="url(#green)" stroke="#3c7632" stroke-width=".8" stroke-linejoin="round"/><path d="M2.4 6.1A6 6 0 0 1 12 3.7" fill="none" stroke="#f7ffdb" stroke-width=".8"/>';
 const shapes={
  qr:'<rect x="1.5" y="1.5" width="13" height="13" rx="1.2" fill="url(#sheet)" stroke="#7d91a4"/><g fill="#20364b" shape-rendering="crispEdges"><path d="M3 3h4v4H3zM9 3h4v4H9zM3 9h4v4H3zM8 8h2v2H8zM11 8h2v1h-2zM11 10h2v3h-1v-1h-2v1H8v-2h3z"/><path d="M4 4h2v2H4zM10 4h2v2h-2zM4 10h2v2H4z" fill="#f4f9fd"/></g>',
  refresh:arrow+'<g transform="rotate(180 8 8)">'+arrow+'</g>',
  bolt:'<path d="M8.1 1.2h5.5L9 6.4h4.2L4.7 15l2.5-6H3Z" fill="url(#gold)" stroke="#98620f" stroke-width=".9" stroke-linejoin="round"/><path d="M5.2 7.8l3.5-5.5h3" stroke="#fff7b9" fill="none"/>',
  clock,history:'<g transform="translate(2 -0.2) scale(.9)">'+clock+'</g><path d="M3 7v3a5 5 0 0 1 7 4C8 12 6 11 4 12v3l-4-4Z" fill="url(#green)" stroke="#466e2e" stroke-width=".75"/>',
  scrollAct:sheet+'<path d="M4 5.5h6M4 7.5h5M4 9.5h4M4 11.5h4" stroke="#8497a7"/><path d="M10.5 6h3v5h2l-3.5 4-3.5-4h2z" fill="url(#blue)" stroke="#245784" stroke-width=".8"/>',
  scanAct:'<path d="M1.5 6V1.5H6M10 1.5h4.5V6m0 4v4.5H10M6 14.5H1.5V10" fill="none" stroke="#5dabe7" stroke-width="1.6"/><path d="M4 4h8v2.6h-1V5.5H9v5h1V12H6v-1.5h1v-5H5v1.1H4z" fill="url(#sheet)" stroke="#446481" stroke-width=".55"/>',
  textAct:sheet+'<path d="M4 5h6v1.7H9V6H8v4h1v1H5v-1h1V6H5v.7H4z" fill="#286999"/><path d="M8 11h3V9l4 3-4 3v-2H8z" fill="url(#blue)" stroke="#376298" stroke-width=".6"/>',
  sliders:'<path d="M1.5 3.5h13m-13 4.5h13m-13 4.5h13" stroke="#858e9b" stroke-width="2"/><path d="M1.5 3h13M1.5 7.5h13M1.5 12h13" stroke="#e8ebf2" stroke-width=".9"/><rect x="4" y="1.5" width="3.7" height="4" rx="1" fill="url(#blue)" stroke="#426d90" stroke-width=".7"/><rect x="9" y="6" width="3.7" height="4" rx="1" fill="url(#blue)" stroke="#426d90" stroke-width=".7"/><rect x="3" y="10.5" width="3.7" height="4" rx="1" fill="url(#blue)" stroke="#426d90" stroke-width=".7"/>'
 };
 return Object.fromEntries(Object.entries(shapes).map(([k,v])=>[k,fileData('<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" viewBox="0 0 16 16"><defs>'+defs+'</defs>'+v+'</svg>')]));
})();
Object.assign(meta,{
 ocr:['scanAct','Распознать текст с экрана'],text:['textAct','Скопировать текст со снимка'],
 scroll:['scrollAct','Снимок с прокруткой'],qr:['qr','Считать QR-код с экрана'],
 repeat:['refresh','Повторить захват области'],format:['format','Формат файла'],
 editor:['sliders','Настроить панель режимов']
});


const tipBox=document.createElement('aside');
tipBox.id='context-tip';tipBox.hidden=true;tipBox.setAttribute('role','tooltip');desk.append(tipBox);
const why={
 fold:['Боковая панель','Сверните меню до значков или снова покажите названия разделов.','Ctrl B'],
 theme:['Цветовая тема','Выберите оформление окна. Цвета самого снимка сохранятся.'],
 search:['','Поиск по командам и именам снимков.','Ctrl K'],
 label:['Захват','Снимите область, окно или один монитор.'],
 record:['Запись экрана','Здесь настраиваются запись видео и создание GIF.'],
 gallery:['Галерея','Открывает список сохранённых снимков и записей экрана.'],
 pipette:['Пипетка','Берёт цвет пикселя на экране и копирует его код.','Ctrl I'],
 folder:['Папка снимков','Открывает папку, куда ShareY сохраняет новые снимки.'],
 custom:['Настройки','Показывает разделы настроек в боковом меню.'],
 railGroup:['Разделы настроек','Открывает список разделов в боковой панели.'],
 area:['','Зажмите кнопку мыши и выделите фрагмент экрана.','Ctrl PrtScr'],
 windowMenu:['','Выбрать другое окно для снимка'],
 displayMenu:['','Выбрать другой монитор'],
 timer:['Задержка захвата','Выберите время, чтобы успеть открыть меню или подсказку перед захватом. Esc отменяет отсчёт.'],
 profile:['Профиль снимка','Одним выбором задаёт режим выделения, сохранение и формат. Наведите курсор на профиль, чтобы увидеть изменения.'],
 mode:['Режим выделения','Быстрый снимок готов при отпускании мыши. В режиме разметки сначала откроются инструменты рисования.'],
 dest:['Куда попадёт снимок','Выберите сохранение в папку, копирование в буфер или оба действия.'],
 format:['Формат и качество','Настройте сжатие PNG, качество JPEG и порог переключения в «Авто». Сравните результат на примере.'],
 quality:['Формат и качество','Открывает настройки файла в блоке захвата. У него и меню настроек общие значения.'],
 annotate:['Область с разметкой','Снимите область и добавьте стрелку или подпись. Эта команда действует один раз и сохраняет ваш обычный режим.'],
 ocr:['Текст с экрана','Выделите фрагмент с текстом. ShareY распознает надписи и скопирует текст в буфер.'],
 qr:['Считать QR-код','Выделите код на экране, чтобы прочитать ссылку или текст внутри него.'],
 scroll:['Снимок с прокруткой','Соединяет несколько частей длинной страницы в одно изображение.'],
 repeat:['','Заново снимает экран в границах прошлого выделения.'],
 multi:['Несколько областей','Позволяет выделить на экране несколько фрагментов для одного снимка.'],
 windowRegion:['Часть окна','Ограничивает область выделения выбранным окном.'],
 pickWindow:['Выбрать окно','Сначала укажите нужное окно, затем нажмите его название для захвата.'],
 editor:['Настроить панель режимов','Выберите команды для этой строки. Остальные будут доступны в меню «Ещё».'],
 extra:['Другие способы захвата','Здесь можно выбрать другой способ захвата или настроить быстрые действия.'],
 previous:['Недавние снимки','Выберите другой снимок, чтобы посмотреть его, скопировать или разметить.'],
 more:['Действия со снимком','Открывает все команды для выбранного снимка, включая скрытые при узком окне.'],
 copy:['Скопировать изображение','Помещает изображение в буфер обмена. Вставьте его в чат или документ сочетанием Ctrl + V.'],
 edit:['Разметить снимок','Открывает выбранный снимок для рисования.'],
 text:['Скопировать текст со снимка','Распознаёт надписи на выбранном изображении и копирует текст в буфер обмена.'],
 reveal:['Показать в папке','Открывает Проводник и выделяет файл этого снимка.'],
 export:['Сохранить снимок','Создаёт файл из изображения, которое сейчас находится в буфере.'],
 star:['Избранное','Добавляет или убирает выбранный снимок из избранного.'],
 regionSettings:['Захват области','Параметры выделения, лупы и разметки.'],
 after:['После захвата','Настройте сохранение, буфер обмена и действия с готовым изображением.'],
 binds:['Горячие клавиши','Настройте сочетания клавиш для захвата и других команд.'],
 look:['Внешний вид','Тема, шрифты, значки и оформление окна.'],
 settings:['Общие','Основные параметры приложения.'],
 storage:['Файлы и папки','Настройте место сохранения и имена новых снимков.'],
 colors:['Цвет и HDR','Настройте отображение цвета на снимках экрана.'],
 video:['Видео и GIF','Выберите параметры записи экрана.'],
 about:['О программе','Сведения о текущей версии ShareY.']
};
function describe(button){
 if(button.dataset.act==='dest'&&cloudUI.hint())return cloudUI.hint();
 const k=button.dataset.act;
 if(deskPages&&button.closest('.work-page')){
  const d=button.dataset,label=button.getAttribute('aria-label');
  if(d.gPick||d.album||d.rec==='play'){
   const text=button.querySelector('.trim');
   if(text&&text.scrollWidth>text.clientWidth+1)return ['',d.gPick?button.querySelector('.g-caption b').textContent:text.textContent];
  }
  if(d.gDay&&button.querySelector('.day-short')?.offsetWidth)return ['',label];
  if(d.gStar)return ['',button.getAttribute('aria-pressed')==='true'?'Убрать из избранного':'Добавить в избранное'];
  if(d.gView)return ['',d.gView==='grid'?'Сетка':'Список'];
  if(d.g==='date')return ['','Перейти к дате'];
  if(d.gMenu==='sort')return ['','Сортировка и период'];
  if(d.g==='none')return ['','Снять выделение','Esc'];
  if(d.g&&label&&button.closest('.g-footer')&&!button.innerText.trim())return ['',label];
  if(d.rec==='favorite')return ['',label];
  if(d.recMenu==='width')return ['','Запись шире указанного размера будет уменьшена с сохранением пропорций.'];
  if(d.recMenu==='quality')return ['','Меняет частоту кадров, ширину и степень сжатия вместе.'];
  if(d.recMenu==='monitor')return ['','Выбрать монитор для записи.'];
  if(d.recSource==='region')return ['','Тяните за углы рамки, чтобы изменить размер области. Двойной щелчок вернёт исходный размер.'];
  if(d.accent&&label&&!button.innerText.trim())return ['',label];
  if(d.tint)return ['',label];
  if(d.cfgReset)return ['',d.undo==='true'?'Восстановить значения до сброса.':button.disabled?'В этом разделе уже выбраны исходные параметры.':'Вернуть исходные значения этого раздела.'];
 }

 if(k==='search'&&deskPages?.current()==='gallery')return ['Поиск в галерее','Введите часть имени файла. Ctrl + K откроет все команды.'];
 if(k==='search'&&lookPanel?.active())return ['Поиск по оформлению','Перейдите к нужному параметру оформления.'];
 if(k==='pipette'&&deskPages)return [isSlim()?'Пипетка':'','Щелчок выбирает цвет. Esc отменяет выбор.',isSlim()?meta.pipette[2].replace(' + ',' '):''];
 if(button.disabled){
  if(k==='format')return ['Файл не создаётся','Сейчас выбран режим «Только буфер». В меню «После захвата» выберите вариант с файлом, чтобы настроить формат.'];
  if(k==='window'||k==='windowMenu'||k==='pickWindow'||k==='windowRegion')return ['Нет доступного окна','Перейдите в нужное приложение и вернитесь в ShareY.'];
  if(k==='repeat')return ['Нет предыдущей области',examples()==='changed'?'Экран с прошлым выделением отключён. Выделите область на другом мониторе.':'Сначала сделайте снимок области. Затем здесь можно будет снять тот же фрагмент ещё раз.'];
 }
 if(k==='window'){
  const label=button.querySelector('.source-name small');
  const cut=label&&label.scrollWidth-label.clientWidth>1;
  return ['',cut?label.textContent:windowIndex?'Снимет выбранное окно.':'Снимет только это окно.',windowIndex?'':'Alt PrtScr'];
 }
 if(k==='display'){
  if(fixedMonitor)return ['', 'Снимет только выбранный монитор.'];
  if(examples()==='unbound')return ['', 'Клавиша занята. Снимок доступен по щелчку.'];
  return ['',examples()==='single'?'Снимет весь монитор.':'Снимет один экран под курсором.','PrtScr'];
 }
 if(k==='annotate'&&layout==='M'&&opts.mode==='С разметкой'&&button.closest('.l-bar'))return ['', 'Разовый снимок без редактора. Обычный режим останется прежним.'];
 if(k==='format'&&!beforeFormat&&opts.format==='Авто')return ['Автоматический формат',i18n.fill('Если PNG больше {limit} КБ, ShareY сохранит снимок в JPEG.',{limit:tuning.limit.toLocaleString(i18n.fmt())})];
 if(k==='view'&&last)return [last.name,i18n.fill('Открыть снимок · {size} пикселей.',{size:last.res})];
 if(k==='cursor')return ['Курсор на снимке',includeCursor?'Указатель мыши попадёт в кадр. Выключите эту настройку, чтобы скрыть его.':'Включите, если хотите показать на снимке, куда указывает мышь.'];
 if(k==='format'&&beforeFormat)return ['Свернуть настройки','Повторное нажатие сохранит выбранные значения. Esc вернёт прежние настройки.'];
 if(k==='profile'&&profileName()==='Свой')return ['Свой профиль','Вы изменили настройки вручную. Здесь можно выбрать готовую комбинацию режима, сохранения и формата.'];
 if(k==='custom'&&isSlim()&&floatingRail())return ['Настройки','Откроет список разделов рядом с панелью.'];
 if(k==='custom'&&expandedSettings)return ['Свернуть настройки','Скрывает дополнительные разделы бокового меню.'];
 if(k==='mode'&&opts.mode==='С разметкой')return ['С разметкой','После выделения откроются инструменты рисования. Выберите «Быстрый снимок», если они не нужны.'];
 if(k==='area'&&opts.mode==='С разметкой')return ['Снимок области','Выделите область, добавьте пометки и подтвердите снимок.','Ctrl PrtScr'];
 if(button.dataset.fmt==='reset'){
  const defaults=exportDefaults();
  return ['Восстановить значения',i18n.fill('Авто · порог {limit} КБ, сжатие PNG {png}, качество JPEG {jpeg}%.',defaults)];
 }
 if(button.dataset.fmt==='choose')return [
 ['Автоматический выбор','Если размер PNG больше заданного порога, ShareY сохранит снимок в JPEG.'],
 ['PNG без потерь','Подходит для текста и интерфейсов. Уровень сжатия влияет на время записи и размер файла.'],
 ['JPEG','Подходит для фотографий. Снижение качества уменьшает файл и может добавить заметные искажения.']
 ][+button.dataset.id];
 return why[k];
}
let tooltipTimer=0,tipOwner=null,tipHover=null;
function hideContext(){
 clearTimeout(tooltipTimer);tipBox.hidden=true;
 if(tipOwner?.getAttribute('aria-describedby')==='context-tip')tipOwner.removeAttribute('aria-describedby');
 tipOwner=null;
}
function showContext(b,now=false){
 hideContext();
 if(deskPages?.picker?.active())return;
 if(!now&&typeof deskPages!=="undefined"&&deskPages?.prefs?.settings.tips===false)return;
 if(!b||!b.isConnected||!describe(b)||b.closest('[inert]')||busy||layer.firstChild)return;
 if(b.title){if(!b.hasAttribute('aria-label')&&!b.textContent.trim())b.setAttribute('aria-label',b.title);b.removeAttribute('title')}
 const renderTip=()=>{
  if(!b.isConnected||!b.offsetWidth||layer.firstChild||busy||b.closest('[inert]'))return;
  const hint=describe(b);if(!hint)return;
  const [heading,body,keys]=hint;
  // Measure the final label, including the longer translations, before
  // anchoring it. Filenames and truncated window titles are user data.
  const data=b.dataset;
  const title=data.act==='view'?heading:i18n.t(heading);
  const desc=data.gPick||data.album||data.rec==='play'||(data.act==='window'&&b.querySelector('.source-name small')?.textContent===body)?body:i18n.t(body);
  tipBox.translate=false;
  const visibleKeys=all('kbd',b.closest('.command-field')||b).some(k=>k.offsetWidth&&k.offsetHeight&&getComputedStyle(k).visibility==='visible');
  const shortcutId={area:0,display:1,window:2,pipette:5}[b.dataset.act];
  const available=shortcutId==null?keys:(meta[b.dataset.act]?.[2]||'').replaceAll(' + ',' ');
  const hot=available&&!visibleKeys?press(available):'';
  const action=b.dataset.act,fullName=b.querySelector('.trim');
  const cut=fullName&&fullName.scrollWidth>fullName.clientWidth+1;
  if(!now&&layout==='M'&&!b.disabled&&!cut){
   if(['area','window','display','search'].includes(action)&&visibleKeys)return;
   if(['label','folder','record','gallery','railGroup','custom'].includes(action)&&!isSlim())return;
   if(['view','copy','edit','previous'].includes(action))return;
  }
  tipBox.classList.remove('dense');tipBox.classList.toggle('brief',!title);
  tipOwner=b;tipBox.innerHTML=title?'<div><b>'+esc(title)+'</b>'+hot+'</div><p>'+esc(desc)+'</p>':'<p>'+esc(desc)+hot+'</p>';
  b.setAttribute('aria-describedby','context-tip');tipBox.hidden=false;
  const root=desk.getBoundingClientRect(),r=b.getBoundingClientRect(),w=tipBox.offsetWidth,h=tipBox.offsetHeight;
  const x=(r.left-root.left)/frameRatio-1,y=(r.top-root.top)/frameRatio-1;
  let left=x+(b.offsetWidth-w)*.5,top=y+b.offsetHeight+8;
  if(top+h>desk.clientHeight-10)top=y-h-8;
  if(b.closest('.rail')){left=x+b.offsetWidth+10;top=y+(b.offsetHeight-h)*.5}
  if(b.classList.contains('hero')){left=x+16;top=y+b.offsetHeight+8}
  if(b.closest('.source')){
   const grouping=b.closest('.secondary'),parent=grouping.getBoundingClientRect();
   const above=(parent.top-root.top)/frameRatio-h-9,below=(parent.bottom-root.top)/frameRatio+8;
   if(above>=8)top=above;else if(below+h+8<=desk.clientHeight)top=below;
   left=(parent.right-root.left)/frameRatio-w-1;
   const names=all('.j-target .source-name',grouping).map(n=>n.getBoundingClientRect());
   if(names.length===2&&(names[1].top-names[0].bottom)/frameRatio>=h+5){
    top=((names[0].bottom+names[1].top)/2-root.top)/frameRatio-h/2-1;
    left=((parent.left+parent.right)/2-root.left)/frameRatio-w/2-1;
   }else{
    const gap=names.length===2?(names[1].top-names[0].bottom)/frameRatio:0;
    if(gap>=32&&h<40){
     tipBox.classList.add('dense');
     const th=tipBox.offsetHeight;
     top=((names[0].bottom+names[1].top)/2-root.top)/frameRatio-th/2-1;
     left=((parent.left+parent.right)/2-root.left)/frameRatio-tipBox.offsetWidth/2-1;
    }else if(below+h+8<=desk.clientHeight)top=below;
   }

  }
  tipBox.style.left=Math.max(8,Math.min(left,desk.clientWidth-w-8))+'px';tipBox.style.top=Math.max(8,Math.min(top,desk.clientHeight-h-8))+'px';
 };
 if(now)renderTip();else tooltipTimer=setTimeout(renderTip,570);
}
app.addEventListener('pointerover',e=>{
 if(e.buttons||e.pointerType==='touch')return;
 const b=e.target.closest('button,.header-input');if(!b||b===tipHover)return;
 tipHover=b;showContext(b);
});
app.addEventListener('pointerout',e=>{if(tipHover&&!tipHover.contains(e.relatedTarget)){tipHover=null;hideContext()}});
app.addEventListener('focusin',e=>{const b=e.target.closest('button');if(b?.matches(':focus-visible'))showContext(b)});
app.addEventListener('focusout',hideContext);
document.addEventListener('pointerdown',()=>{tipHover=null;hideContext()},true);
document.addEventListener('keydown',e=>{
 if(e.key==='F1'&&!layer.firstChild&&!busy){
  e.preventDefault();e.stopImmediatePropagation();
  const b=e.target.closest('#app button,#app .header-input');
  const target=tipHover?.isConnected?tipHover:b;
  if(target&&describe(target)){if(target===tipOwner)hideContext();else showContext(target,true)}
  else focusExampleHelp();
  return
 }
 if(e.key==='Escape'&&tipOwner&&!lookPanel?.active()&&!beforeFormat&&!busy&&!selecting){e.preventDefault();e.stopImmediatePropagation()}
 hideContext();
},true);
window.addEventListener('blur',hideContext);
window.addEventListener('resize',hideContext);
app.addEventListener('scroll',hideContext,true);
