const savePath=(()=>{
 let draft=null,warning='',network=false,busy=false;
 const pref=()=>deskPages.prefs.storage;
 function html(folder){
  return `<div class="config-row storage-main">
    <div>Папка снимков и записей<small class="full-path" title="${esc(folder)}">${esc(folder)}</small>
    ${folder.startsWith('\\\\')?'<small>Сетевая папка используется только для сохранения.</small>':''}</div>
    <span><button type="button" class="pcmd plain" data-path="edit" aria-expanded="${draft!==null}" aria-controls="path-row">Ввести путь</button>
     <button type="button" data-host="pickFolder" class="pcmd" ${busy?'disabled':''}>Обзор…</button></span>
    </div><div id="path-row" ${draft===null?'hidden':''}>
     <input id="destination" type="text" value="${esc(draft||'')}" autocomplete="off" spellcheck="false" placeholder="Путь к существующей папке" aria-label="Новая папка снимков и записей" aria-describedby="path-note">
     <div><small id="path-note" role="status"></small>
     <span><button type="button" class="pcmd plain" data-path="cancel">Отмена</button>
     <button type="button" class="pcmd primary" data-path="save">Проверить и сохранить</button></span></div>
    </div>`;
 }
 function sync(){
  const input=$('#destination');if(!input)return;
  $('[data-path=edit]').setAttribute('aria-expanded',String(draft!==null));
  $('#path-row').hidden=draft===null;
  $('.storage-main').classList.toggle('editing',draft!==null);
  input.readOnly=busy;
  input.setAttribute('aria-invalid',String(!!warning));
  if(input.value!==(draft||''))input.value=draft||'';
  const note=$('#path-note');note.classList.toggle('alert',!!warning);
  note.textContent=busy?'Проверяю доступ для записи…':warning|| (network?'Это сетевая папка. Windows подключится к ней для проверки записи. Галерея и очистка её не сканируют.':'Проверка создаст временный файл и сразу его удалит.');
  const save=$('[data-path=save]');save.disabled=busy||!input.value.trim();
  save.textContent=network?'Подключиться и сохранить':'Проверить и сохранить';
  $('[data-host=pickFolder]').disabled=busy;
 }
 function edit(path){
  if(!$('#destination')||busy)return;
  notice.hidden=true;draft=path||pref().folder;warning='';network=false;sync();
  const input=$('#destination');input.focus({preventScroll:true});input.select();
  $('#path-row').scrollIntoView({block:'nearest'});
 }
 function leave(){
  if(busy)nativeApp.send('saveFolder',{cancel:1});
  draft=null;network=busy=false;warning='';
 }
 function done(m){
  busy=false;network=!!m.network;
  if(m.ok){leave();notify('Папка сохранена')}
  else if(network){draft=m.path;warning=''}
  else{warning=m.error||'Не удалось изменить папку.';if(!$('#destination'))notify(warning)}
  sync();
 }
 function click(kind){
  if(kind==='cancel'||kind==='edit'&&draft!==null){leave();sync();$('[data-path=edit]').focus({preventScroll:true});return}
  if(kind==='edit'){edit();return}
  if(!busy&&kind==='save'&&draft?.trim()){
   busy=true;warning='';sync();nativeApp.send('saveFolder',{path:draft,consent:+network});
  }
 }
 function mount(){
  const input=$('#destination');if(!input)return;
  input.oninput=()=>{draft=input.value;network=false;warning='';sync()};
  input.onkeydown=e=>{
   if(e.isComposing||!['Enter','Escape'].includes(e.key))return;
   e.preventDefault();e.stopPropagation();click(e.key==='Enter'?'save':'cancel');
  };
  sync();
 }
 return {html,mount,click,done,edit,leave};
})();
