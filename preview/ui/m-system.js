const systemUI=(()=>{
 let info=null,credits=[],token=0;
 const btn=(id,label,main=false)=>`<button class="pcmd${main?' primary':''}" data-info="${id}">${label}</button>`;
 const infoRow=(label,detail,cmd='')=>`<div class="config-row"><div>${label}<small class="info-path">${esc(detail)}</small></div>${cmd}</div>`;
 function launch(o,toggle,field,group,more){
  const state=info?.state??(nativeApp.flags()&16?3:o.startup?1:0);
  const summary=['Выключен','Привязка к этой папке','Указана другая копия Preview','Запись занята другой командой','Не удалось прочитать запись','Слишком длинный путь'][state];
  const old=state===2?infoRow('Другая копия в автозапуске',info.other,btn('replace','Сменить копию…')):'';
  const normal=state<2?toggle(o,'startup','Запускать Preview при входе в Windows','Только для этой папки Preview.')+
     (o.startup?field('При входе',group('Запуск программы',[['tray','Запустить в трее'],['window','Открыть «Захват»']],o.tray?'tray':'window','cfg-start')):''):'';
  return normal+more('launch','Сведения об автозапуске',summary,
   infoRow('Эта копия',info?.path||'Проверяю…',btn('refresh','Обновить'))+old+
   (state===3?'<p class="sys-copy">ShareY не меняет нераспознанную команду.</p>':''));
 }
 function diagnostics(){
  const labels=['Показ рамки','Буфер обмена','Кодирование PNG','Миниатюра','Файл записан'];
  const ms=n=>n?ruNum(n/1000,1)+' мс':'—';
  const mb=n=>n?ruNum(n/1048576,1)+' МБ':'—';
  return `<div class="desk-stats">
    <div><h3>Последнее выделение области</h3>
    ${info?.times.some(Boolean)?`<dl>${labels.map((l,i)=>`<div><dt>${l}</dt><dd>${ms(info.times[i])}</dd></div>`).join('')}</dl><p>Рамка отсчитывается от запуска. Остальное время указано от подтверждения области и не суммируется.</p>`:
    '<p>После снимка области здесь появится время захвата, копирования и кодирования.</p>'}</div>
    <div><h3>Память ShareY</h3><dl><div><dt>Рабочий набор</dt><dd>${mb(info?.working)}</dd></div>
    <div><dt>Частная память</dt><dd>${mb(info?.privateBytes)}</dd></div></dl><p>Только основной процесс. WebView2 и обработчики работают отдельно.</p></div>
   </div><div class="system-foot">${btn('measure',icon('refresh')+'Обновить')}</div>`;
 }
 function extra(more){
  return more('transfer','Перенос настроек','Общие параметры ShareY для Windows и macOS',
   `<div class="ini-options"><p>В INI входят настройки захвата, файлов, миниатюры, базовая тема и режим оформления.</p>
    <p>Профили, собственные цвета, папки, клавиши, автозапуск и подключения остаются на компьютере.</p>
    <div class="system-foot">${btn('import','Импорт из INI…')}${btn('export','Экспорт в INI…')}</div></div>`)+
   more('stats','Диагностика','Время захвата и память',diagnostics());
 }
 function about(section,field,more){
  return section('Папки Preview',field('Программа',btn('program','Открыть папку '+glyph('arrow')))+
   field('Данные и настройки',btn('data','Открыть Data '+glyph('arrow')),'Отдельный профиль рядом с приложением.'))+
   section('Об этом выпуске',field('Автор',btn('author','@bodr1ng '+glyph('arrow')),'Откроется профиль в Telegram.')+
    more('credits','Компоненты и лицензии','ShareX, FFmpeg, WebView2, значки и шрифты',
    `<div class="ini-options"><div class="system-foot">${btn('licenses','Лицензии '+glyph('arrow'))}${btn('fonts','Шрифты '+glyph('arrow'))}${btn('icons','Значки '+glyph('arrow'))}</div>
    <p>ShareY · GPL-3.0. Полный текст находится в файле LICENSE в папке программы.</p>
    <div class="license-index">${credits.map(item=>`<span>${esc(item)}</span>`).join('')}</div>
    <details class="config-credit"><summary>Значки, фотографии и авторы</summary><pre>${esc(credit)}</pre></details></div>`));
 }
 function confirm(title,html,action,label){
  dialog(title,html+`<div class="page-dialog-acts pv-actions"><button class="pcmd" data-act="exit">Отмена</button>${btn(action,label,true)}</div>`,'page-dialog pv-dialog system-dialog','[data-act=exit]');
 }
 function click(id){
  if(id==='replace'&&info?.state===2){
   const {other,path,show}=info;
   confirm('Сменить копию Preview?',`<p>При входе в Windows будет запускаться эта копия${show?' с окном «Захват»':' в трее'}.</p>
     <p class="info-path">Сейчас<br><strong>${esc(other)}</strong></p><p class="info-path">После замены<br><strong>${esc(path)}</strong></p>`,'commit','Сменить копию');
   $('[data-info=commit]').onclick=e=>{
    e.stopPropagation();hide(false);nativeApp.send('startup',{enabled:1,window:+show,replace:other});
   };return;
  }
  if(id==='commit')return;
  if(id==='measure'||id==='refresh'){nativeApp.send('systemInfo');return}
  if(['import','export','apply'].includes(id)){
   if(id==='apply')hide(false);
   nativeApp.send('preferences',{action:id,token});token=0;return;
  }
  nativeApp.send('about',{item:id});
 }
 function receive(m){
  const page=deskPages.current();
  if(m.kind==='ini'){
   if(m.step!==1){notify(m.text);return}
   if(page!=='settings')return;
   token=m.token;
   const warning=cloudUI.state().mode?'<p>Включена автоотправка. При сохранении в файл новые снимки попадут указанному получателю.</p>':'';
   confirm('Применить настройки?',`<p>Общих параметров <strong>${m.count}</strong>. Пропущено <strong>${m.ignored}</strong>.</p>
    <p>Папки, горячие клавиши, профили, автозапуск и подключения сохранятся.</p>${warning}
    <details class="config-credit"><summary>Показать поля INI</summary><p>${m.keys.map(esc).join(', ')}</p></details>`,'apply','Применить');
   return;
  }
  if(m.kind==='credits'){
   credits=m.items;
   if(page==='about'&&$('.license-index'))$('.license-index').innerHTML=credits.map(item=>`<span>${esc(item)}</span>`).join('');
   return;
  }
  const prev=info;info=m;
  const o=deskPages.prefs.settings;o.startup=m.state===1;o.tray=!m.show;
  if(page!=='settings')return;
  const restore=document.activeElement?.dataset;
  const target=restore?.info?'[data-info="'+restore.info+'"]':restore?.cfgStart?'[data-cfg-start="'+restore.cfgStart+'"]':restore?.cfgFlag==='startup'?'[data-cfg-flag=startup]':'';
  if(prev&&prev.state===m.state&&prev.path===m.path&&prev.other===m.other&&prev.show===m.show){
   const stats=$('[data-group=stats] .desk-stats');
   if(stats){stats.nextElementSibling.remove();stats.outerHTML=diagnostics();if(target)$(target)?.focus({preventScroll:true})}
  }else deskPages.draw(target);
  if(info.state>1&&prev?.state!==info.state)$('[data-group=launch]').open=true;
 }
 function enter(id){
  if(id==='settings')nativeApp.send('systemInfo');
  if(id==='about')nativeApp.send('about',{item:'credits'});
 }
 return {launch,extra,about,receive,enter,click};
})();
