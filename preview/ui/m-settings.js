(()=>{
 const {register,draw,go,heading,control,pick,group}=deskPages;
 const rec=deskPages.get('record'),pip=deskPages.picker;
 const init={
  settings:{startup:false,tray:true,tips:true,captureTips:true},
  regionSettings:{detect:true,shadow:true,buttons:0,move:true,compact:false,linked:true,bar:100,space:0,dim:20,aspect:'Свободно',zoom:8,grid:true,magnify:true},
  after:{thumbnail:false,corner:0,width:300,seconds:5,hover:true,double:0,click:true,end:true,clean:0},
  storage:{folder:'',dir:0,noApp:false,date:0,time:0,random:0,join:0},
  colors:{hdr:'auto'}
 };
 const config=structuredClone(init);
 const nav=(id,label,desc='')=>`<button class="config-nav" data-page="${id}">${icon(meta[id][0])}<span>${esc(label)}${desc?'<small>'+esc(desc)+'</small>':''}</span>${glyph('right')}</button>`;
 const legacy=(page,label,desc='',ic='window')=>`<button class="config-nav" data-classic="${page}">${icon(ic)}<span>${esc(label)}${desc?'<small>'+esc(desc)+'</small>':''}</span>${glyph('arrow')}</button>`;
 const section=(label,items,extra='')=>`<section class="config-part"><div class="bar-header"><h2>${esc(label)}</h2>${extra}</div><div class="page-surface config-list">${items}</div></section>`;
 const field=(title,option,note='')=>`<div class="config-row"><div>${esc(title)}${note?'<small>'+esc(note)+'</small>':''}</div>${option}</div>`;
 const value=(o,k)=>k.split('.').reduce((acc,key)=>acc[key],o);
 const set=(o,k,v)=>{const keys=k.split('.');const prop=keys.pop();const dest=keys.reduce((acc,part)=>acc[part],o);dest[prop]=typeof dest[prop]==='number'?Number(v):v};
 const toggle=(o,k,label,desc='')=>control(k,label,value(o,k),desc,'cfg-flag');
 const select=(o,k,label,values,description='')=>field(label,pick(k,values.map(v=>Array.isArray(v)?v:[v,v]),value(o,k),label,'cfg-id'),description);
 const range=(o,k,label,min,max,suffix,desc='')=>field(label,`<label class="config-meter"><input type="range" aria-label="${esc(label)}" data-cfg-id="${k}" min="${min}" max="${max}" value="${value(o,k)}" data-suffix="${suffix}"><output>${value(o,k)}${suffix}</output></label>`,desc);
 const image=(key,descr)=>`<img draggable="false" class="cfg-art" alt="${descr}" src="${photos[key]}">`;
 const intro=(key,content,ex='')=>`<section class="config-intro page-surface ${ex}"><div class="config-sample">${key?image(key,''):''}${ex==='region-sample'?regionPreview():''}</div><div class="intro-text">${content}</div></section>`;

 function profileTiles(){
  const i=captureProfiles.active()?-1:presets.findIndex(p=>p.name===profileName());
  return `<div class="config-presets" role="group" aria-label="Профиль снимка">${presets.map((p,n)=>`<button data-cfg-profile="${n}" aria-pressed="${i===n}"><span>${icon(['capture','tool-freehand','copy','save'][n])}${glyph('check')}</span><b>${profileLabel(p.name)}</b><small>${['Авто · файл и буфер','PNG · файл и буфер','Без сохранения файла','PNG · без копирования'][n]}</small></button>`).join('')}</div>`;
 }
 function classicTools(){
  return more('classicTools','Классические инструменты','Темы INI, локальные шрифты, значки и другие настройки',
   legacy(0,'Классическое окно','Галерея и «Копировать как…»','recent')+
   legacy(1,'Подготовка захвата','Как долго держать модуль захвата в памяти','region')+
   legacy(7,'Импорт и экспорт темы INI','Цвета классического окна','appearance')+
   legacy(14,'Язык и шрифты','Загрузка TTF и OTF','tool-text')+
   legacy(16,'Свои наборы значков','Выбрать набор или открыть папку','window')+
   legacy(19,'Облако Mail и rclone','Подключения классического окна','open-folder'));
 }
 function general(){
  const o=config.settings;
  return `<section class="config-part"><div class="bar-header"><h2>Профиль снимка</h2><button class="pcmd plain" data-profiles="manage">Мои профили…</button></div>${profileTiles()}</section>
    ${section('При запуске',systemUI.launch(o,toggle,field,group,more))}
    ${section('Подсказки',toggle(o,'tips','При наведении в окне','По запросу подсказка доступна по F1.')+toggle(o,'captureTips','При выделении области','Краткая инструкция на рамке при первом выделении.'))}
    ${section('Интерфейс',deskPages.nav.note()+nav('look','Внешний вид',palette(theme).name+' · '+({inset:'Рамка',column:'Колонка',panes:'Отдельное меню'})[frameStyle])+nav('binds','Горячие клавиши'))}
    ${section('Дополнительно',systemUI.extra(more) +
    `<button data-board="open" class="config-nav">${icon('tool-freehand')}<span>Панель редактора<small>Инструменты разметки, порядок и оформление</small></span>${glyph('right')}</button>`+
    classicTools())}`;
 }
 function regionPreview(){
  const pointer=includeCursor?`<svg class="sample-cursor" viewBox="0 0 24 27" aria-hidden="true"><path fill="white" stroke="#121629" stroke-width="1.4" stroke-linejoin="round" d="M2 2L22 16L13 17L8 25Z"/></svg>`:'';
  const mark=opts.mode==='С разметкой'?`<svg class="sample-mark" viewBox="0 0 94 58" aria-hidden="true"><path d="M7 51Q20 13 77 14M55 3l25 11-20 16" fill="none" stroke="#ff786e" stroke-width="4.2" stroke-linecap="round" stroke-linejoin="round"/></svg>`:'';
  return `<span class="region-crop" aria-hidden="true"><i></i><i></i><i></i><i></i>${mark}${pointer}</span>`;
 }
 const more=(key,title,summary,html)=>`<details class="config-more" data-group="${key}"><summary>${glyph('right')}<span>${esc(title)}<small>${esc(summary)}</small></span></summary>${html}</details>`;
 function region(){
  const o=config.regionSettings;
  return intro('mountains',`<h2>Действие после выделения</h2><p>${opts.mode==='С разметкой'?'После выделения откроются инструменты разметки.':o.space?'Пробел распознаёт текст, Ctrl + пробел открывает разметку.':'Пробел открывает разметку, Ctrl + пробел распознаёт текст.'}</p>${group('Режим выделения',domains.mode.map(s=>[s,s]),opts.mode,'cfg-mode')}`,'region-sample')+
   section('Рамка выделения',(opts.mode===domains.mode[0]?select(o,'space','Пробел при отпускании мыши',[[0,'Открыть разметку'],[1,'Распознать текст']]):'')+select(o,'aspect','Пропорции',nativeApp.ratios)+range(o,'dim','Затемнение вокруг рамки',0,90,'%')+control('cursor','Курсор в кадре',includeCursor,'','cfg-cursor'))+
   section('Лупа',toggle(o,'magnify','Показывать лупу')+(o.magnify?select(o,'zoom','Увеличение',[6,8,10,12,16,20,24].map(x=>[x,x+'×']))+toggle(o,'grid','Пиксельная сетка'):''))+section('Окна',toggle(o,'detect','Определять окна под курсором','Щелчок выделит окно. Удерживайте Alt для точной рамки.')+
     (nativeApp.canShadow()?toggle(o,'shadow','Сохранять тень окна','Для снимка целого окна. При выделении области тень не добавляется.'):''))
   +section('Панель захвата',toggle(o,'move','Сдвигать панель за границы выделения','Ручное перемещение имеет приоритет.')+
    more('bar','Вид и масштаб панели',(o.compact?'Компактная':'Обычная')+' · '+(o.linked?'Масштаб окна':o.bar+'%'),
     select(o,'buttons','Кнопки подтверждения',[[0,'При разметке'],[1,'Подтверждение'],[2,'Отмена'],[3,'Обе кнопки']])+
     toggle(o,'compact','Компактная панель')+
     toggle(o,'linked','Как в основном окне','Масштаб панели соответствует масштабу интерфейса.')+
     (o.linked?'':range(o,'bar','Масштаб панели',75,200,'%'))) +markBar.settings(more));
 }
 const cornerNames=['Справа внизу','Слева внизу','Справа вверху','Слева вверху'];
 const widths=[280,360,460];
 function thumbnailControls(o){
  const corners=[3,2,1,0].map(k=>`<button data-cfg-corner="${k}" aria-label="${cornerNames[k]}" title="${cornerNames[k]}" aria-pressed="${k===o.corner}"><i></i></button>`).join('');
  const picture=`<div class="sample-display"><b>Угол экрана</b><div class="sample-desk" role="group" aria-label="Угол экрана">${corners}</div><small>${cornerNames[o.corner]}</small></div>`;
  return `<div class="sample-panel">${picture}<div class="sample-settings">
   <b>Ширина миниатюры</b>
   ${group('Ширина миниатюры',widths.map((w,i)=>[w,['Малая','Средняя','Большая'][i]]),o.width,'cfg-width')}
   <label class="config-meter"><input type="range" aria-label="Ширина миниатюры" min="280" max="480" value="${o.width}" data-cfg-id="width" data-suffix=" пкс"><output>${o.width} пкс</output></label></div></div>`+
   range(o,'seconds','Скрывать через',2,30,' с','При наведении отсчёт приостанавливается.')+
   select(o,'double','Двойной щелчок',[[0,'Разметить'],[1,'Копировать'],[2,'Сохранить как…'],[3,'Скопировать текст'],[4,'Закрепить']],'Один щелчок откроет разметку.')+
   toggle(o,'hover','Показывать действия при наведении','При фокусе с клавиатуры кнопки видны всегда. Перейти к миниатюре из окна можно по F6.');
 }
 function after(){
  const o=config.after,save=opts.dest!=='Только буфер',copy=opts.dest!=='Только файл';
  const hint=save?(copy?'Сохранить на диск и скопировать для вставки.':'Сохранить на диск и оставить буфер без изменений.'):'Скопировать для вставки без сохранения на диск.';
  const dest=group('Куда отправить снимок',domains.dest.map(s=>[s,s]),opts.dest,'cfg-dest','dest-options');
  return section('Сохранение',field('Куда отправить снимок',dest,hint)+
   (save?nav('quality','Формат и качество',formatCaption())+nav('storage','Папка и имя файла',config.storage.folder):'')+
   (copy?select(o,'clean','Очищать буфер обмена',[[0,'Не очищать'],[15,'Через 15 секунд'],[30,'Через 30 секунд'],[60,'Через минуту'],[120,'Через 2 минуты'],[300,'Через 5 минут']]):''))+
   section('Миниатюра снимка',toggle(o,'thumbnail','Показывать после захвата')+(o.thumbnail?thumbnailControls(o):''),
    '<button class="pcmd" data-host="sample" title="Пример на встроенном изображении, без снимка экрана">'+icon('recent')+'Показать пример</button>')+
   section('Звуки',toggle(o,'click','Звук снимка')+toggle(o,'end','Звук завершения действия'))+
   `<div class="profile-return"><button class="plain-link" data-page="settings">${icon('bolt')}Профиль снимка · ${esc(profileLabel())}${glyph('right')}</button></div>`;
 }
 function nameSample(o){
  const now=new Date(),pad=n=>String(n).padStart(2,'0'),y=now.getFullYear(),m=pad(now.getMonth()+1),d=pad(now.getDate()),
     h=pad(now.getHours()),min=pad(now.getMinutes()),sec=pad(now.getSeconds()),day=y+'-'+m+'-'+d,
     month=[y+'-'+m,day,y+' / '+m,y+' / '+m+' / '+d,String(y),''][o.dir],
     parts=[o.noApp?'':'Блокнот',['',day,d+'.'+m+'.'+y,''+y+m+d][o.date],['',h+'-'+min+'-'+sec,h+'-'+min+'-'+sec+'-034',h+min+sec][o.time],
      '8C4D90FA35B70A24'.slice(0,[10,0,4,6,8,12,16][o.random])].filter(Boolean),
     join=['_','-',' ','.'][o.join],name=parts.join(join)||'ShareY',ext=opts.format==='JPEG'?'.jpg':'.png',
     fallback=(parts.slice(o.noApp?0:1).join(join)||'ShareY')+ext;
  return {folder:o.folder,month,filename:name+ext,fallback,collision:name+' (2)'+ext};
 }
 function storage(){
  const o=config.storage,{folder,month,filename,fallback,collision}=nameSample(o),copyOnly=opts.dest==='Только буфер';
  return `<section class="file-sample page-surface config-intro">
    <div class="file-thumb">${last?imageOf(last):image('lake','')}</div>
    <div class="file-path"><small>${copyOnly?'Пример при сохранении в файл':'Пример имени снимка'}</small>
     <h2><b title="${esc(filename)}">${esc(filename)}</b><span title="${esc(folder)}">${icon('open-folder')}<span class="trim">${esc(folder.split(/[\\/]/).filter(Boolean).at(-1)||folder)}</span>${month?glyph('right')+esc(month):''}</span></h2></div>
    <button data-host="folder" class="pcmd">Открыть папку ${glyph('arrow')}</button></section>`+
   section('Расположение',savePath.html(o.folder)+
     select(o,'dir','Вложенные папки для снимков',[[0,'Год и месяц'],[1,'Год, месяц и день'],[2,'Год / месяц'],[3,'Год / месяц / день'],[4,'Только год'],[5,'Без вложенных папок']]))+
   section('Имя снимка',toggle(o,'noApp','Скрывать название приложения')+
     select(o,'date','Дата',[[0,'Без даты'],[1,'ГГГГ-ММ-ДД'],[2,'ДД.ММ.ГГГГ'],[3,'ГГГГММДД']])+
     select(o,'time','Время',[[0,'Без времени'],[1,'ЧЧ-ММ-СС'],[2,'ЧЧ-ММ-СС-мс'],[3,'ЧЧММСС']])+
     select(o,'random','Случайная часть',[10,0,4,6,8,12,16].map((n,i)=>[i,n?n+' симв.':'Отключена']))+
     select(o,'join','Разделитель',[[0,'Подчёркивание'],[1,'Дефис'],[2,'Пробел'],[3,'Точка']])+
     more('examples','Примеры имён',o.noApp?'Если файл уже существует':'Если приложение неизвестно или файл уже существует',
      `<div class="naming-examples">${o.noApp?'':'<div><span>Приложение «Блокнот»</span><b>'+esc(filename)+'</b></div><div><span>Без названия приложения</span><b>'+esc(fallback)+'</b></div>'}
       <div><span>При совпадении имён</span><b>${esc(collision)}</b></div>${opts.format==='Авто'?'<div>В режиме «Авто» расширение зависит от размера PNG.</div>':''}</div>`),
     `<button class="pcmd plain" data-restore-name ${['noApp','date','time','random','join'].some(k=>o[k]!==init.storage[k])?'':'disabled'}>${icon('refresh')}Сбросить имя</button>`)+
   section('Галерея',libraryV3.settings())+section('Дополнительно',cloudUI.settings()+nav('after','После захвата',opts.dest)+(copyOnly?'':nav('quality','Формат и качество',formatCaption())));
 }

 function colors(){
  const o=config.colors;
  return hdrView.intro(o.hdr)+
   section('Снимки с HDR-экрана',select(o,'hdr','Преобразование в SDR',[['auto','Автоматически'],['manual','Проверять всегда'],['none','Отключено']])+more('displays','Правила для мониторов',hdrView.summary(),hdrView.rows(o.hdr)))+
   section('Пипетка',field('Формат копирования',group('Формат копирования',pip.formats.map(c=>[c,c]),pip.state.format,'cfg-code'))+
    control('keep','Помнить цвета между запусками',pip.state.keep,'Сохранять до восьми последних цветов в профиле Preview.','pip')+pip.historyPanel(),'<button class="pcmd" data-act="pipette">'+icon('eyedropper')+'Выбрать цвет</button>');
 }
 function video(){
  const o=rec.model,mp4=o.kind==='mp4',spec=o[o.kind],id=o.kind+'.';
  const presets=rec.profileRows(),quality=rec.quality();
  const details=`<div class="bar-header"><h2>Профиль качества</h2>${group('Формат',[['mp4','MP4'],['gif','GIF']],o.kind,'cfg-kind')}</div><p>${spec.fps} кадров/с · ${spec.width?'до '+spec.width+' пкс':'исходная ширина'} · ${mp4?spec.codec+' · '+rec.rateLabel():spec.colors+' цветов · без звука'}</p>${group('Профиль качества',presets.map(([name],i)=>[i,name]),quality,'cfg-quality')}`;
  return intro('fjord',details,'video-sample')+
   section('Качество записи',select(o,id+'fps','Частота кадров',(mp4?[15,24,25,30,50,60]:[5,8,10,12,15,20,25,30]).map(n=>[n,n+' кадров/с']))+
    select(o,id+'width','Максимальная ширина',(mp4?[0,640,854,960,1280,1600,1920,2560]:[0,320,480,640,800,960,1280,1920]).map(n=>[n,n?n+' пкс':'Исходная']))+
    (mp4?select(o,'mp4.rate','Битрейт',[[0,'По качеству (CRF)'],...[2,5,10,20,40].map(n=>[n,n+' Мбит/с'])],'При ручном битрейте режим CRF отключён.')+(spec.rate?'':select(o,'mp4.quality','Сжатие видео',[16,18,20,23,25,27,30].map(q=>[q,q+' CRF']),'Меньше значение — выше качество.'))+select(o,'mp4.codec','Кодек',['H.264','H.265']):select(o,'gif.colors','Количество цветов',[64,128,256])))+
   section('Во время записи',select(o,'delay','Начало записи',[[0,'Сразу'],[1,'Через 1 с'],[2,'Через 2 с'],[3,'Через 3 с'],[5,'Через 5 с'],[10,'Через 10 с']])+
    (mp4?'<div class="paired">'+toggle(o,'mic','Микрофон')+toggle(o,'audio','Системный звук')+'</div>':'')+
    select(o,'pointer','Курсор в кадре',[[1,'Показывать'],[2,'Скрывать'],[0,'Как на снимках']],o.pointer===0?'Курсор '+(includeCursor?'виден':'скрыт')+'. Зависит от настройки снимков.':'')+
    toggle(o,'clicks','Подсветка кликов','Кольцо в месте нажатия, даже если курсор скрыт.')+'<div class="paired">'+toggle(o,'outline','Рамка области')+toggle(o,'shade','Затемнение')+'</div>'+movieTools.preferences()+legacy(10,'Расширенные параметры записи','Битрейт и профили','record'));
 }
 let bindGroup='main';
 const bindTabs=()=>group('Сочетания клавиш',[['main','Основные'],['files','Файлы'],['draw','Разметка'],['video','Запись']],bindGroup,'cfg-keys','bind-tabs');
 function bindings(){
  const lines=items=>items.map(([iconId,n,keys])=>`<div class="config-row"><div class="binding-name">${['tool-arrow','tool-text'].includes(iconId)?icon(iconId).replace('class="ic','class="ic dark-ink'):icon(iconId)}${n}</div>${press(keys)}</div>`).join('');
  const globalItems=[0,2,1,5,6,7,3,4].map(i=>[nativeApp.keyIcons[i],nativeApp.keyLabels[i],i]);
  const binding=([ic,title,i])=>`<button class="config-nav binding-edit" data-host="binding" data-key-index="${i}" title="Изменить сочетание">
    ${icon(ic)}<span>${title}${nativeApp.conflict(i)?'<small class="key-busy">'+esc(nativeApp.keyStatus(i))+'</small>':''}</span>
    ${nativeApp.shortcutName(i)?press(nativeApp.shortcutName(i,' ')):'<small>Назначить</small>'}</button>`;
  const groups=[
   ['Снимки и цвет',[]],
   ['Навигация',[['tool-magnify','Поиск команд','Ctrl K'],['recent','Поиск в галерее','Ctrl F'],['fold','Боковая панель','Ctrl B'],['info','Подсказка','F1'],['forward','Следующая страница','Ctrl Tab'],['back','Назад','Alt ←'],['exit','Завершить Preview','Ctrl Q']]],
   ['Запись области',globalItems.slice(6).map(([ic,title,i])=>[ic,title,nativeApp.shortcutName(i,' ')||'—'])],
   ['Галерея',[['open','Открыть файл','Enter'],['fit','Добавить к выделению','Пробел'],['recent','Выделить всё','Ctrl A'],['undo','Снять выделение','Esc'],['star','Избранное','F'],['refresh','Обновить','Ctrl R']]]
  ];
  const cluster=([title,items])=>section(title,lines(items));
  const lists={
   files:[
    ['Файлы в галерее',[['menu','Контекстное меню','Shift F10'],['tool-text','Переименовать','F2'],['copy','Копировать файлы','Ctrl C'],['folder-settings','Копировать пути','Ctrl Shift C'],['copy-text','Распознать текст','Ctrl T'],['tool-freehand','Разметить снимок','E']]],
    ['Просмотр',[['open','Открыть в Windows','Ctrl O'],['recent','Соседние файлы','← →'],['open','Края списка','Home End'],['maximize','Развернуть просмотр','F'],['fit','Вписать в окно','0'],['tool-magnify','Исходный размер','1']]],
    ['Сравнение',[['refresh','Поменять местами','S'],['fit','Поменять режим','Пробел'],['tool-select','Сдвинуть границу','← →']]],
    ['Записи в просмотре',[['record','Пауза и воспроизведение','Пробел'],['forward','Перемотка на 5 секунд','Shift ← →']]]
   ],
   draw:[
    ['Рисование',[['tool-select','Выбор','V'],['tool-arrow','Стрелка','A'],['tool-rectangle','Рамка','R'],['tool-ellipse','Эллипс','O'],['tool-freehand','Перо','P'],['tool-highlight','Маркер','H'],['tool-text','Текст','T'],['tool-step','Номер','N'],['tool-pixelate','Мозаика','M']]],
    ['Изменения',[['undo','Отменить','Ctrl Z'],['redo','Повторить','Ctrl Y'],['delete','Удалить отметку','Delete'],['save','Сохранить','Ctrl S']]],
    ['Выделение области',[['tool-magnify','Показать или скрыть лупу','M'],['tool-freehand','Разметка при быстром захвате',config.regionSettings.space?'Ctrl Пробел':'Пробел'],['copy-text','Текст при быстром захвате',config.regionSettings.space?'Пробел':'Ctrl Пробел'],['check','Подтвердить область','Enter'],['back','Отменить','Esc']]]
   ],
   video:[
    groups[2],
    ['Во время записи',[['record','Пауза MP4','Ctrl Shift F9'],['record-stop','Завершить запись','Enter'],['delete','Отменить запись','Esc']]],
    ['Перед записью',[['tool-select','Сдвинуть область','← ↑ ↓ →'],['region','Изменить размер','Shift ← ↑ ↓ →']]]
   ]
  };
  const rows=lists[bindGroup];
  if(rows){
   const cols=bindGroup==='files'?[[0,2],[1,3]]:bindGroup==='draw'?[[0],[1,2]]:[[0,2],[1]];
   return `<div class="binding-grid">${cols.map(ids=>'<div>'+ids.map(i=>cluster(rows[i])).join('')+'</div>').join('')}</div>`+
    (bindGroup==='draw'?'<p class="config-note">Чтобы передвинуть снимок при увеличении, удерживайте пробел и тяните мышью. Для правки текста дважды щёлкните по нему инструментом «Выбор».</p>':
     bindGroup==='files'?'<p class="config-note">В галерее выберите два снимка и нажмите Enter для сравнения. В режиме наложения удерживайте Shift, чтобы сдвигать границу крупным шагом.</p>':
     '<p class="config-note">Во время отсчёта Esc останавливает таймер. После старта программа запросит подтверждение отмены.</p>');
  }
  const on=nativeApp.enabled('Keys');
  const switcher=control('hotkeys','Глобальные сочетания Preview',on,
    on?'Работают и при свёрнутом окне. Занятые сочетания останутся у других программ.':
       'Выключены, чтобы установленная ShareY продолжала получать PrtScr.','host');
  return `<section class="page-surface config-list host-switch">${switcher}${nativeApp.blocked()?field('Есть занятые клавиши','<button class="pcmd" data-host="retryKeys">Проверить снова</button>','Закройте приложение, которое использует эти сочетания, или назначьте другие.'):''}</section>
   <div class="bar-header section-gap bind-legend"><h2>Назначения</h2><button class="pcmd plain" data-host="defaults" ${nativeApp.bindings.every((key,i)=>nativeApp.number(key)===nativeApp.keyDefaults[i])?'disabled':''}>${icon('refresh')}Вернуть стандартные…</button></div>
   <div class="binding-grid editable-bindings"><div class="page-surface config-list">${globalItems.slice(0,4).map(binding).join('')}</div>
   <div class="page-surface config-list">${globalItems.slice(4).map(binding).join('')}</div></div>
   <div class="binding-grid reference-bindings section-gap"><div>${cluster(['Справочник · навигация',groups[1][1]])}</div><div>${cluster(['Галерея',groups[3][1]])}</div></div>`;
 }
 function about(){
  return `<div class="config-about page-surface">${icon('logo')}<div><h2>ShareY Preview</h2><p>${esc(nativeApp.build())} · Windows x64</p></div></div>
    ${section('Интерфейс',field('Набор значков','<span>'+esc(styleNames.find(([id])=>id===activePack)?.[1]||styleNames[0][1])+'</span>')+nav('look','Оформление окна',palette(theme).name)+nav('binds','Горячие клавиши'))}
    ${section('Приложение',legacy(0,'Классическое окно','Те же файлы и параметры Preview.')+
        field('Закрытие окна','<button class="pcmd" data-system="quit">Выйти из Preview</button>','Крестик скрывает окно в трей. Полный выход также доступен по Ctrl + Q.'))}
    ${systemUI.about(section,field,more)}`;
 }
 const titles={settings:'Общие',regionSettings:'Захват области',after:'После захвата',storage:'Файлы и папки',colors:'Цвет и HDR',video:'Видео и GIF',binds:'Горячие клавиши',about:'О программе'};
 const sections={settings:general,regionSettings:region,after,storage,colors,video,binds:bindings,about};
 const object=key=>key==='video'?rec.model:config[key];
 let previous=null,undoReset=null;
 // Keep the reversible settings together with the controls shared with Capture.
 function snapshot(id,defaults=false){
  const values=structuredClone(defaults?(id==='video'?rec.defaults():init[id]):object(id));
  if(id==='storage')values.folder=config.storage.folder;
  if(id==='settings'){values.startup=config.settings.startup;values.tray=config.settings.tray}
  if(id==='video')for(const key of ['kind','source','monitor'])values[key]=rec.model[key];
  const extra={};
  if(id==='regionSettings'){extra.mode=defaults?'Быстрый снимок':opts.mode;extra.cursor=defaults?false:includeCursor}
  if(id==='after')extra.dest=defaults?'Файл и буфер':opts.dest;
  if(id==='colors')extra.code=defaults?'HEX':pip.state.format;
  if(id==='settings'){
   const source=defaults?presets[0]:opts;
   for(const key of ['mode','format','dest'])extra[key]=source[key];
  }
  return {values,extra};
 }
 function applyState(id,{values,extra}){
  Object.assign(object(id),values);
  if(id==='colors')pip.state.format=extra.code;
  if(id==='regionSettings')includeCursor=extra.cursor;
  for(const k of ['mode','dest','format'])if(k in extra)opts[k]=extra[k];
  if(beforeFormat&&extra.format)beforeFormat.value=extra.format;
  if(['regionSettings','after','settings'].includes(id))deskPages.captureDirty();
 }
 let history=[];
 function dismissEdit(){
  if(notice.querySelector('button')){notice.hidden=true;notice.replaceChildren()}
 }
 function remember(id,before,text='Настройка изменена',hint=true){
  if(!before||JSON.stringify(before)===JSON.stringify(snapshot(id)))return;
  history.push({id,before,after:snapshot(id)});if(history.length>30)history.shift();
  if(hint)notify(text,undo);
 }
 function undo(){
  const entry=history.at(-1);
  if(!entry||deskPages.current()!==entry.id||layer.firstChild)return;
  const {id,before,after}=entry;
  if(JSON.stringify(snapshot(id))!==JSON.stringify(after)){
   history=[];dismissEdit();notify('Настройки изменились. Предыдущая отмена недоступна.');return;
  }
  const apply=()=>{
   history.pop();undoReset=null;dismissEdit();applyState(id,before);draw();nativeApp.persist();
   if(history.length)notify('Изменение отменено');
  };
  if(!before.extra.dest||!cloudUI.caution(before.extra.dest,apply))apply();
 }
 function changedFields(id){
  if(!object(id))return;
  const base=snapshot(id,true);
  for(const el of all('.config-page [data-cfg-flag],.config-page [data-cfg-id],.config-page [data-cfg-cursor]')){
   const cursor=el.dataset.cfgCursor!==undefined,key=cursor?'@cursor':el.dataset.cfgId||el.dataset.cfgFlag;
   if(!key||key==='startup')continue;
   const isChanged=cursor?base.extra.cursor!==includeCursor:value(object(id),key)!==value(base.values,key);
   let row=el.closest('.pref-toggle,.config-row');if(!row)continue;
   if(el.matches('.pref-toggle')){
    if(!el.parentElement.matches('.setting-line')){
     const holder=document.createElement('div');holder.className='setting-line';el.replaceWith(holder);holder.append(el);
    }
    row=el.parentElement;
   }
   let reset=row.querySelector('[data-reset-line]');
   if(!reset){
    reset=document.createElement('button');reset.dataset.resetLine=key;reset.className='restore-line';
    const title=el.getAttribute('aria-label')||row.querySelector('div,span')?.firstChild?.textContent.trim()||'настройку';
    reset.setAttribute('aria-label','Сбросить «'+title+'»');reset.title='Сбросить «'+title+'» · Alt + Backspace';
    reset.innerHTML=icon('undo');
    if(row.matches('.config-row'))row.firstElementChild.prepend(reset);else row.append(reset);
   }
   reset.hidden=!isChanged;
  }
 }
 function restoreOne(id,key){
  const base=snapshot(id,true),before=snapshot(id);
  const selector=key==='@cursor'?'[data-cfg-cursor]':'[data-cfg-id="'+key+'"],[data-cfg-flag="'+key+'"]';
  if(key==='@cursor'){includeCursor=base.extra.cursor;deskPages.captureDirty()}
  else set(object(id),key,value(base.values,key));
  if(id==='video'&&/^(mp4|gif)\.(fps|width|quality|rate|colors)$/.test(key))rec.rememberCustom(key.split('.')[0]);
  undoReset=null;draw(selector);remember(id,before,'Настройка сброшена');nativeApp.persist();
 }
 function resetState(id){
  const b=$('.config-page [data-cfg-reset]');if(!b)return;
  const changed=JSON.stringify(snapshot(id))!==JSON.stringify(snapshot(id,true));
  if(changed)undoReset=null;
  if(b.dataset.undo!==String(!!undoReset)){
   b.dataset.undo=String(!!undoReset);
   b.innerHTML=undoReset?icon('undo')+'Отменить сброс':icon('refresh')+'Сбросить раздел';
  }
  b.disabled=!changed&&!undoReset;
 }
 function sectionContent(id){
  const button=id==='binds'?bindTabs():object(id)?`<button class="pcmd plain" data-cfg-reset="${id}">${icon('refresh')}Сбросить раздел</button>`:'';
  return `<div class="page-scroll scroll"><div class="page-width config-page">${heading(titles[id],button)}${sections[id]()}</div></div>`;
 }
 function update(id){
  const sample=$('.config-sample'),o=object(id);
  if(o){resetState(id);changedFields(id)}
  if(id==='after'&&$('.sample-desk')){
   $('.sample-desk').style.setProperty('--sample',Math.round(25+(o.width-280)*.09)+'%');
   for(const b of all('[data-cfg-width]')){
    b.setAttribute('aria-checked',String(+b.dataset.cfgWidth===o.width));
    b.tabIndex=(+b.dataset.cfgWidth===o.width||(!widths.includes(o.width)&&+b.dataset.cfgWidth===widths[0]))?0:-1;
   }
  }
  if(id==='about')$('.config-about').style.setProperty('--about-art','url("'+photos.fjord+'")');
  if(id==='regionSettings'&&sample){
   const bar=$('[data-group=bar] summary small');
   if(bar)bar.textContent=(o.compact?'Компактная':'Обычная')+' · '+(o.linked?'Масштаб окна':o.bar+'%');
   const aspect={'Свободно':1.6,'16 ∶ 9':16/9,'4 ∶ 3':4/3,'1 ∶ 1':1,'9 ∶ 16':9/16}[o.aspect];
   sample.style.setProperty('--dim',o.dim+'%');sample.style.setProperty('--shape',String(aspect));
  }
  if(id==='video')$('.video-sample .intro-text h2').textContent=rec.quality()===3?'Свои настройки':'Профиль качества';
  if(id==='video'&&$('.video-sample .intro-text p')&&o.kind==='mp4'){
   const s=o.mp4;$('.video-sample .intro-text p').textContent=s.fps+' кадров/с · '+(s.width?'до '+s.width+' пкс':'исходная ширина')+' · '+s.codec+' · '+rec.rateLabel();
   const idx=rec.quality();
   for(const b of all('[data-cfg-quality]')){b.setAttribute('aria-checked',String(+b.dataset.cfgQuality===idx));b.tabIndex=+b.dataset.cfgQuality===Math.max(0,idx)?0:-1}
  }
 }
 let opened=[];
 function saveGroups(){opened=all('.config-more[open]').map(e=>e.dataset.group)}
 function mount(id){
  if(id==='colors')hdrView.mount();
  if(id==='storage')savePath.mount();
  if(id==='regionSettings')markBar.mount();
  for(const el of all('.config-more'))el.open=opened.includes(el.dataset.group);
  for(const n of all('[data-cfg-id]')){
   const key=n.dataset.cfgId;
   if(n.type==='range'){
    const sync=()=>{
     n.parentElement.querySelector('output').textContent=n.value+n.dataset.suffix;
     n.style.setProperty('--progress',(n.value-n.min)*100/(n.max-n.min)+'%');
     if(!oldState)oldState=snapshot(id);
     set(object(id),key,n.value);update(id);
    };
    let oldState=null;
    n.style.setProperty('--progress',(n.value-n.min)*100/(n.max-n.min)+'%');
    n.oninput=sync;n.onchange=()=>{remember(id,oldState);oldState=null;nativeApp.persist()};
   }else n.onchange=()=>{
    const before=snapshot(id);set(object(id),key,n.value);
    if(id==='video'&&/^(mp4|gif)\.(fps|width|quality|rate|colors)$/.test(key))rec.rememberCustom(key.split('.')[0]);
    draw('[data-cfg-id="'+key+'"]');remember(id,before);
   };
  }

  update(id);
 }
 function reset(id){
  const target=undoReset||snapshot(id,true);
  undoReset=undoReset?null:snapshot(id);
  applyState(id,target);
 }
 function action(b){
  const d=b.dataset,key=deskPages.current(),o=object(key);
  if(key==='colors'&&pip.action(b))return true;
  if(key==='storage'&&d.path){savePath.click(d.path);return true}
  if(key==='storage'&&d.restoreName!==undefined){
   const before=snapshot(key);
   for(const prop of ['noApp','date','time','random','join'])o[prop]=init.storage[prop];
   undoReset=null;draw();remember(key,before,'Шаблон имени сброшен');return true;
  }
  if(d.resetLine){restoreOne(key,d.resetLine);return true}
  if(!Object.keys(d).some(k=>k.startsWith('cfg')))return false;
  const previousState=o?snapshot(key):null;
  if(!d.cfgReset)undoReset=null;
  if(d.cfgKeys){
   bindGroup=d.cfgKeys;draw('[data-cfg-keys="'+bindGroup+'"]');
   $('.page-scroll').scrollTop=0;return true;
  }
  if(d.cfgFlag==='startup'||d.cfgStart){
   const enabled=d.cfgStart?true:!o.startup;
   const show=d.cfgStart?d.cfgStart==='window':!o.tray;
   nativeApp.send('startup',{enabled:+enabled,window:+show});return true;
  }
  if(d.cfgFlag)set(o,d.cfgFlag,!value(o,d.cfgFlag));

  else if(d.cfgCorner!==undefined)o.corner=+d.cfgCorner;
  else if(d.cfgWidth)o.width=+d.cfgWidth;
  else if(d.cfgMode){opts.mode=d.cfgMode;deskPages.captureDirty()}
  else if(d.cfgCursor){includeCursor=!includeCursor;deskPages.captureDirty()}
  else if(d.cfgDest){
   if(cloudUI.caution(d.cfgDest,()=>{opts.dest=d.cfgDest;deskPages.captureDirty();draw();remember(key,previousState)}))return true;
   opts.dest=d.cfgDest;deskPages.captureDirty();
  }
  else if(d.cfgCode)pip.state.format=d.cfgCode;
  else if(d.cfgKind)o.kind=d.cfgKind;
  else if(d.cfgQuality)rec.setQuality(+d.cfgQuality);
  else if(d.cfgProfile){
   const p=presets[+d.cfgProfile];
   if(cloudUI.caution(p.dest,()=>{captureProfiles.clear();opts.mode=p.mode;opts.dest=p.dest;if(p.dest!=='Только буфер')opts.format=p.format;deskPages.captureDirty();draw();remember(key,previousState)}))return true;
   captureProfiles.clear();opts.mode=p.mode;opts.dest=p.dest;
   if(p.dest!=='Только буфер'){
    opts.format=p.format;
    if(beforeFormat)beforeFormat.value=p.format;
   }
   deskPages.captureDirty();
  }else if(d.cfgReset){
   if(layer.firstChild)hide(false);
   const dest=(undoReset||snapshot(d.cfgReset,true)).extra.dest;
   if(dest&&cloudUI.caution(dest,()=>{reset(d.cfgReset);draw();remember(key,previousState,'Раздел сброшен',false)}))return true;
   const cancelReset=!!undoReset;reset(d.cfgReset);
   if(cancelReset&&history.length)history.pop();
   else remember(key,previousState,'Раздел сброшен',false);
   dismissEdit();draw('[data-cfg-reset]');return true;
  }else return false;
  const id=Object.keys(d).find(k=>k.startsWith('cfg'));
  draw('[data-'+id.replace(/[A-Z]/g,c=>'-'+c.toLowerCase())+'="'+d[id]+'"]');
  remember(key,previousState);return true;
 }
 for(const id of Object.keys(sections))register(id,{
  html:()=>sectionContent(id),beforeDraw:saveGroups,mount:()=>mount(id),action,
  enter(from){systemUI.enter(id);if(id==='colors')nativeApp.send('hdr');opened=[];history=[];dismissEdit();if(id==='binds')bindGroup='main';undoReset=null;previous=sections[from]?previous:from},
  leave(){if(id==='storage')savePath.leave();history=[];dismissEdit()},
  keys(e){
   if(e.ctrlKey&&!e.altKey&&!e.shiftKey&&e.code==='KeyZ'&&history.length&&!e.target.matches('textarea,input:not([type=range]),[contenteditable=true]')){undo();return true}
   if(e.altKey&&e.key==='Backspace'){
    const reset=e.target.closest('.config-row,.setting-line')?.querySelector('[data-reset-line]:not([hidden])');
    if(reset){reset.click();return true}
   }
   if(e.key==='Escape'&&!e.target.matches('select')){go(previous||'label');return true}return false},
  help:()=> 'Настройки Preview сохраняются автоматически. Расширенные параметры доступны в классическом окне.'
 });
 deskPages.prefs=config;
})();
