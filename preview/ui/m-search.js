// Same tokens in Ctrl+K and the gallery. Indexes only metadata, never bitmaps.
deskPages.finder=(()=>{
 const lower=s=>s.toLocaleLowerCase('ru').replaceAll('ё','е');
 const words=q=>lower(q).trim().split(/\s+/).filter(Boolean);
 const time=new Date(),dates=new Map();let cache=new WeakMap();
 const month='январь февраль март апрель май июнь июль август сентябрь октябрь ноябрь декабрь'.split(' ');
 function dayInfo(day=0){
  if(dates.has(day))return dates.get(day);
  const d=new Date(time.getFullYear(),time.getMonth(),time.getDate()-day,12);
  const full=d.toLocaleDateString(i18n.fmt(),{day:'numeric',month:'long',year:'numeric'});
  const short=day===0?'Сегодня':day===1?'Вчера':d.toLocaleDateString(i18n.fmt(),{day:'numeric',month:'short',...(time.getFullYear()!==d.getFullYear()?{year:'2-digit'}:{})});
  const text=lower([short,i18n.t(short),d.toLocaleDateString(i18n.fmt(),{month:'long',weekday:'long'}),full,month[d.getMonth()],d.toLocaleDateString(i18n.fmt()),day<7?'неделя неделю':'',d.toLocaleDateString(i18n.fmt(),{weekday:'long'})].join(' '));
  const info={short,text};dates.set(day,info);return info;
 }
 function tokens(f){
  let meta=cache.get(f);if(meta)return meta;
  const type=f.type?'запись '+(f.type==='mp4'?'видео ролик video mp4':'анимация гиф gif'):'снимок скриншот изображение фото '+(/\.jpe?g$/i.test(f.name)?'jpg jpeg':'');
  const res=f.res.replace(/\s+/g,'').replace('×','x');
  meta=lower([f.name,type,i18n.t(f.type?'Запись':'Снимок'),i18n.t(f.type==='mp4'?'Видео':f.type?'GIF':'Изображения'),res,f.time,dayInfo(f.day).text].join(' '));cache.set(f,meta);return meta;
 }
 function matcher(query){
  const keys=words(query).map(q=>q.replace(/(\d)[×х](?=\d)/g,'$1x'));
  if(!keys.length)return ()=>true;
  return f=>{
   const meta=tokens(f)+(stars.has(f.id)?' избранное избранные звезда '+lower(i18n.t('Избранное')):'');
   return keys.every(q=>meta.includes(q));
  };
 }
 const pages={
  settings:[
   ['startup','Запуск при входе в Windows','автозапуск автоматически старт windows'],
   ['@start','При открытии ShareY','свернуть в трей показывать окно'],
   ['#launch','Сведения об автозапуске','путь папка программа другая копия восстановить'],
   ['#transfer','Перенос настроек','импорт экспорт ini файл'],
   ['#classicTools','Классические инструменты','шрифты ttf otf значки иконки папка темы ini подготовка захвата память rclone облако mail'],
   ['#stats','Диагностика','память скорость время буфер захват сохранение кодирование задержка'],
   ['tips','Подсказки при наведении','помощь описание кнопок f1'],
   ['@profile','Профиль снимка','быстрый пресеты'],
   ['captureTips','Подсказки при выделении','помощь захват область f1'],
   ['#setup','Боковая панель','изменить скрыть вернуть пункты меню плотность компактный порядок сортировать']
  ],
  regionSettings:[
   ['#markbar','Панель редактора','панель разметки редактор инструменты порядок контраст значки рисунок эффекты'],
   ['#guides','Умные направляющие','выравнивание разметка привязка'],
   ['@mode','Действие после выделения','рамка режим разметка область'],
   ['space','Пробел при отпускании','разметка текст ocr пробел выделение'],
   ['aspect','Пропорции области','формат рамки стороны 16:9 квадрат'],
   ['dim','Затемнение вокруг рамки','область фон яркость'],
   ['@cursor','Курсор в кадре','указатель мыши снимок'],
   ['magnify','Показывать лупу','зум масштаб лупа'],
   ['zoom','Увеличение лупы','кратность масштаб лупа'],
   ['grid','Пиксельная сетка','лупа прицел пиксели'],
   ['detect','Определять окна под курсором','автоопределение привязка рамка alt'],
   ['shadow','Сохранять тень окна','окно тени dwm'],
   ['move','Сдвигать панель за границы выделения','автосдвиг панели перемещение'],
   ['compact','Компактная панель','панель захвата размер'],
   ['buttons','Кнопки подтверждения','рамка отмена enter esc панель'],
   ['linked','Масштаб панели как в окне','размер инструментов панель захвата'],
   ['bar','Масштаб панели захвата','собственный размер инструменты dpi']
  ],
  after:[
   ['@dest','Куда отправить снимок','файл буфер сохранение копировать'],
   ['clean','Очищать буфер обмена','автоочистка время'],
   ['thumbnail','Показывать миниатюру снимка','предпросмотр превью уведомления'],
   ['@corner','Угол экрана для миниатюры','положение превью место'],
   ['width','Ширина миниатюры','размер пкс превью'],
   ['seconds','Время показа миниатюры','таймер превью скрывать через секунд'],
   ['double','Двойной щелчок по миниатюре','действие клики превью'],
   ['hover','Действия при наведении','предпросмотр миниатюра превью кнопки'],
   ['click','Звук снимка','щелчок затвора'],
   ['end','Звук завершения действия','уведомления']
  ],
  storage:[
   ['folder','Папка снимков','сохранение куда сохранить путь файлы'],
   ['#sources','Папки галереи','источники архив подключить добавить'],
   ['#manage','Облако и отправка','webdav яндекс диск NAS синхронизация сервер google dropbox onedrive mega хранилище'],
   ['#history','История и галерея','отключить сканирование недавние'],
   ['#expiry','Хранение и очистка','срок хранения корзина автоочистка удалить через дней'],
   ['dir','Вложенные папки для снимков','группировка хранение даты месяца'],
   ['date','Имя снимка','название дата шаблон имя файла'],
   ['time','Время в имени','снимок часы'],
   ['noApp','Скрывать название приложения','имя файла'],
   ['random','Случайная часть имени','длина файла символы'],
   ['join','Разделитель','дефис имя снимка']
  ],
  colors:[
   ['hdr','Преобразование в SDR','hdr тон цветовой диапазон'],
   ['#displays','Правила для мониторов','hdr экраны исключения дисплеи коррекция'],
   ['@code','Формат копирования цвета','пипетка код rgb hex hsl']
  ],
  video:[
   ['#recover','Восстановить запись','прерванная mp4 видео сохранить копию'],
   ['@kind','Формат записи','видео mp4 gif'],
   ['@quality','Профиль качества','видео запись предустановка'],
   ['*.fps','Частота кадров','видео fps кадр секунду'],
   ['*.width','Максимальная ширина','размер разрешение видео пиксели'],
   ['mp4.quality','Сжатие видео','качество mp4 crf'],
   ['mp4.rate','Битрейт MP4','скорость потока мбит видео размер качество сжатие'],
   ['mp4.codec','Кодек','видео сжатие H.264 H.265 h264 h265'],
   ['gif.colors','Количество цветов','анимация gif палитра'],
   ['delay','Начало записи','задержка таймер'],
   ['mic','Микрофон','запись голоса микрофона звук аудио'],
   ['audio','Системный звук','звук компьютера запись аудио'],
   ['pointer','Курсор в кадре','запись мышь указатель как на снимках'],
   ['clicks','Подсветка кликов','щелчки клики мыши нажатия эффект'],
   ['outline','Рамка области','границы выделение'],
   ['shade','Затемнение','фон во время записи']
  ]
 };
 const details={grid:'tool-pixelate',magnify:'tool-magnify',zoom:'tool-magnify','@cursor':'tool-cursor',cursor:'tool-cursor','@profile':'capture',tips:'info',folder:'open-folder',pattern:'save',thumbnail:'recent','@code':'eyedropper',aspect:'tool-region-rectangle',outline:'tool-region-rectangle',clicks:'tool-cursor'};
 const entries=Object.entries(pages).flatMap(([page,rows])=>rows.map(([key,label,other])=>{
  const heading=page==='settings'?'Общие':meta[page][1];
  return {page,key,label,heading,text:lower(label+' '+heading+' '+other)};
 }));
 function settings(query){
  const keys=words(query);if(!keys.length)return [];
  return entries.filter(row=>(row.key!=='shadow'||nativeApp.canShadow())&&keys.every(q=>row.text.includes(q)||lower(i18n.t(row.label)+' '+i18n.t(row.heading)).includes(q))).sort((a,b)=>Number(lower(b.label).includes(query))-Number(lower(a.label).includes(query))).slice(0,6).map(row=>
   `<button class="match-cfg" data-lookup="${entries.indexOf(row)}">${icon(details[row.key]||meta[row.page][0])}<span class="trim">${esc(row.label)}</span><small>${esc(row.heading)}</small></button>`);
 }
 const sources=()=>[...(clip?[clip]:[]),...deskPages.get('gallery').catalog()].sort((a,b)=>(b.created||0)-(a.created||0)||(a.day||0)-(b.day||0)||b.time.localeCompare(a.time));
 const results=query=>sources().filter(matcher(query));
 function render(query,items){
  const list=results(query),saved=list.length-Number(!!clip&&list.includes(clip));
  const fields=settings(query),bindings=[];
  const compact=q=>lower(q).replace(/print\s*screen|принтскрин|prt(?:sc|scrn?)\b/g,'prtscr').replace(/control/g,'ctrl').replace(/[\s+]+/g,'');
  if(query&&compact(query).length>1){
   const pattern=compact(query);
   const indices=nativeApp.bindings.map((_,i)=>i).filter(i=>compact(nativeApp.shortcutName(i)).includes(pattern));
   indices.sort((a,b)=>Number(compact(nativeApp.shortcutName(b))===pattern)-Number(compact(nativeApp.shortcutName(a))===pattern));
   for(const i of indices){
    const state=nativeApp.keyStatus(i),special=nativeApp.conflict(i)?'Занято':state==='Работает в окне Preview'?'Только в окне':'';
    bindings.push(`<button data-rebind="${i}" class="find-binding" aria-label="${esc(nativeApp.keyLabels[i]+', '+nativeApp.shortcutName(i)+'. '+state+'. Изменить сочетание')}">${icon(nativeApp.keyIcons[i])}<span>${esc(nativeApp.keyLabels[i])}${special?'<small>'+special+'</small>':''}</span>${press(nativeApp.shortcutName(i,' '))}</button>`);
   }
   for(const [key,name,terms] of [['dark','Тёмная схема','темная тема ночь режим dark оформление'],['light','Светлая схема','светлая тема день режим light оформление'],['system','Системная схема','по умолчанию режим windows тема автоматически системная оформление']]){
    if(words(query).every(q=>lower(terms+' '+name+' '+i18n.t(name)).includes(q)))fields.push(`<button data-quick-scheme="${key}">${icon('appearance')}${name}${space}${lookPanel.config().scheme===key?glyph('check'):''}</button>`);
   }
  }
  const renderFile=f=>{
   const title=f.clipOnly?'Буфер обмена':dayInfo(f.day).short;
   return `<button class="match-file" data-file="${f.id}" aria-label="${name(f)}, ${esc(title)}, ${f.time}"><span class="pop-thumb">${imageOf(f)}</span><span class="trim">${name(f)}</span><small>${query?esc(title)+' · ':''}${f.time}</small></button>`;
  };
  const limit=query?5:3;
  const shots=list.slice(0,limit).map(renderFile);
  if(query&&list.length>limit)shots.push(`<button class="match-all" data-matches="all">${icon('recent')}<span>Все результаты в галерее</span><small>${saved.toLocaleString(i18n.fmt())}</small>${glyph('right')}</button>`);
  const groups=[['Команды',items],['Настройки',fields],[query?'Файлы':'Недавние файлы',shots]];
  if(query&&fields.length&&items.length&&!items.some(html=>html.includes('data-act="pipette"'))){
   const exact=fields.some(html=>lower(html).includes('>'+query+'</span>'));
   if(exact||!items.some(html=>lower(html).includes(query)))groups.unshift(...groups.splice(1,1));
  }
  if(bindings.length)groups.unshift([nativeApp.enabled("Keys")?"Глобальные клавиши включены":"Глобальные клавиши выключены",bindings]);
  return groups.filter(([,rows])=>rows.length).map(([label,rows])=>'<div class="result-group" role="presentation">'+label+'</div>'+rows.join('')).join(rule)||
   '<div class="find-empty" role="status"><b>Ничего не найдено</b><span>Попробуйте название настройки, имя файла или запрос «видео вчера».</span></div>';
 }
 function flash(group,until){
  const delay=until-performance.now();if(delay<=0)return;
  group.classList.add('find-point');
  group.dataset.searchUntil=String(until);
  setTimeout(()=>{
   if(group.dataset.searchUntil===String(until)){
    group.classList.remove('find-point');delete group.dataset.searchUntil;
   }
  },delay);
 }
 // System, storage and HDR details arrive after the first render. Preserve
 // focus only if it was still on the command selected in search.
 function pendingFocus(panel){
  const focus=document.activeElement,mark=focus?.closest('.find-point');
  if(!mark||!panel.contains(mark))return;
  const group=focus.closest('[data-group]');
  const attr=[...focus.attributes].find(a=>/^data-(cfg-|nav|info|pv|board|host|cloud|lib)/.test(a.name));
  const key=attr?'['+attr.name+'="'+CSS.escape(attr.value)+'"]':group&&focus.matches('summary')?'[data-group="'+CSS.escape(group.dataset.group)+'"] summary':'';
  if(!key)return;
  const until=+mark.dataset.searchUntil;
  return ()=>{
   const el=panel.querySelector(key);
   if(!el||el.disabled)return;
   const wrap=el.closest('.config-row,.pref-toggle,.switch-group,.config-presets')||el;
   el.focus({preventScroll:true});
   flash(wrap,until);
  };
 }
 function openSetting(row){
  deskPages.go(row.page);
  if(deskPages.current()!==row.page)return;
  const find=key=>key==='#guides'?$('[data-board=guides]'):['#markbar','#displays','#launch','#transfer','#stats','#classicTools'].includes(key)?$('.config-page [data-group="'+key.slice(1)+'"] summary'):key.startsWith('#')?$('.config-page [data-nav="'+key.slice(1)+'"],.config-page [data-cloud="'+key.slice(1)+'"],.config-page [data-lib="'+key.slice(1)+'"],.config-page [data-pv="'+key.slice(1)+'"]'):key==='folder'?$('[data-host=pickFolder]'):key.startsWith('@')?$('.config-page [data-cfg-'+key.slice(1)+'][aria-checked=true],.config-page [data-cfg-'+key.slice(1)+'][aria-pressed=true]')||$('.config-page [data-cfg-'+key.slice(1)+']'):
   $('.config-page [data-cfg-id="'+key+'"], .config-page [data-cfg-flag="'+key+'"]');
  let el=find(row.key.replace('*',deskPages.get('record').model.kind));
  if(!el){
   const [key,hint]={
    '#expiry':['#history','Включите историю для настройки хранения.'],
    '#sources':['#history','Включите историю, чтобы подключить папки.'],
    bar:['linked','Отключите общий масштаб, чтобы настроить панель отдельно.'],
    space:['@mode','Доступно в режиме «Быстрый снимок».'],
    'mp4.quality':['mp4.rate','Отключите ручной битрейт для настройки качества.'],
    '@start':['startup','Режим запуска доступен при включённом автозапуске.'],
    zoom:['magnify','Включите лупу, чтобы выбрать увеличение.'],
    grid:['magnify','Включите лупу, чтобы настроить сетку.'],
    clean:['@dest','Для очистки нужен режим с копированием в буфер.']
   }[row.key]||(['@corner','width','seconds','double','hover'].includes(row.key)?['thumbnail','Включите миниатюру для её настройки.']:null)||['@kind','Выберите '+(row.key==='gif.colors'?'GIF':'MP4')+', чтобы увидеть этот параметр.'];
   el=find(key);notify(hint);
  }
  if(!el)return;
  for(let d=el.closest('details');d;d=d.parentElement?.closest('details'))d.open=true;
  const wrap=el.closest('.config-row,.pref-toggle,.switch-group,.config-presets')||el;
  all('.find-point').forEach(n=>n.classList.remove('find-point'));
  el.focus({preventScroll:true});wrap.scrollIntoView({block:'center',inline:'nearest'});
  flash(wrap,performance.now()+2300);
 }
 function action(b){
  if(!b.closest('#command-list'))return false;
  const d=b.dataset;
  if(d.quickScheme){hide(false);lookPanel.quickScheme(d.quickScheme);return true}
  if(d.rebind!==undefined){
   hide(false);deskPages.go('binds');
   if(deskPages.current()!=='binds')return true;
   $('[data-cfg-keys=main]')?.click();
   const button=$('[data-key-index="'+d.rebind+'"]');
   button?.scrollIntoView({block:'center'});button?.focus({preventScroll:true});button?.click();
   return true;
  }
  if(!d.matches&&d.lookup===undefined&&!d.file)return false;
  const query=$('.quickSearch').value.trim();
  hide(false);
  if(d.matches){
   deskPages.go('gallery');if(deskPages.current()==='gallery')deskPages.get('gallery').filter('all',query);
  }else if(d.file){
   const seq=results(query),f=seq.find(row=>row.id===+d.file);
   if(f)deskPages.viewer.open(f,seq);
  }else openSetting(entries[+d.lookup]);
  return true;
 }
 return {matcher,render,action,pendingFocus,invalidate:f=>cache.delete(f),localeChanged(){dates.clear();cache=new WeakMap()}};
})();
