const browserLink=(()=>{
 let serial=0;
 const names=['Firefox','Chrome','Edge'];
 function request(i,command){
  const box=$('.browser-link');if(!box)return;
  if(command!=='folder'){
   ++serial;box.dataset.status='pending';box.dataset.index=String(i);
   for(const btn of all('.browser-link button[data-link]'))btn.disabled=true;
  }
  nativeApp.send('browser',{command,index:i,serial});
 }
 function open(i=0){
  const page=['about:debugging#/runtime/this-firefox','chrome://extensions','edge://extensions'][i];
  const instruction=i?'Включите режим разработчика и загрузите распакованное расширение из папки Chromium.':'Выберите «Загрузить временное дополнение» и откройте manifest.json. Повторите после перезапуска Firefox.';
  const tabs=names.map((name,j)=>`<button class="nav-tab" aria-pressed="${i===j}" data-browser="${j}">${name}</button>`).join('');
  dialog('Захват из браузера',`<div class="nav-groups" role="group" aria-label="Браузер">${tabs}</div>
   <div class="link-step"><span>1</span><div><b>Подключение к ShareY Preview</b><p role="status" id="link-info">Проверяем подключение…</p></div>
    <button data-link="info" class="pcmd">Проверить</button></div>
   <details class="link-path"><summary>Копия ShareY и папка расширения</summary><small></small></details>
   <div class="link-step"><span>2</span><div><b>Расширение ShareY Render</b>
    <p>Откройте в ${names[i]} <code>${page}</code></p><p>${instruction}</p>
    <button class="pcmd" data-link="folder">${icon('open-folder')}Открыть папку</button></div></div>
   <div class="link-step"><span>3</span><div><b>Снимок страницы</b>
    <p>Нажмите ${press('Alt Shift Y')} или значок расширения. В ShareY выберите масштаб и выделите область.</p></div></div>
   <div class="page-dialog-acts"><button data-act="exit" class="pcmd">Закрыть</button></div>`,'page-dialog pv-dialog browser-link','[data-browser="'+i+'"]');
  request(i,'info');
 }
 function receive(m){
  const box=$('.browser-link');if(!box||serial!==m.serial||+box.dataset.index!==m.index)return;
  box.dataset.status=m.status;
  const info=$('#link-info'),btn=$('.browser-link .link-step button[data-link]');
  const [text,command,name]=({
    Current:['Подключена эта копия.','disconnect','Отключить'],
    Empty:['Подключение действует только для вашей учётной записи Windows.','connect','Подключить'],
    Moved:['Связь с другой копией. Preview её не заменяет.','info','Проверить'],
    Conflict:['Подключение занято или недоступно. Изменений нет.','info','Проверить'],
    Error:['Не удалось проверить подключение.','info','Повторить']
  })[m.status];
  info.textContent=m.found?text:'Папка расширения недоступна. Проверьте файлы Preview.';
  btn.dataset.link=m.found?command:'info';btn.textContent=m.found?name:'Проверить';btn.disabled=false;
  $('.link-path small').textContent=m.host+'\n'+m.dir;
  $('[data-link=folder]').disabled=!m.found;
 }
 function click(b){
  if(b.dataset.browser!==undefined){open(+b.dataset.browser);return true}
  if(b.dataset.link){request(+$('.browser-link').dataset.index,b.dataset.link);return true}
  return false;
 }
 return {open,click,receive};
})();
