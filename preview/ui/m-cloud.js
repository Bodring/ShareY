// The worker is the only component that reads saved credentials. The shell
// receives the recipient, policy and aggregate queue status, never a secret.
const cloudUI=(()=>{
 let state={mode:0,provider:0,address:'',user:'',revision:'',active:0,failed:0,other:0},busy=false,form=null;
 const providers=['Папка синхронизации или NAS','Яндекс Диск','WebDAV','Свой сервер','Облако Mail','Google Диск','OneDrive','Dropbox','MEGA','rclone'];
 const kinds=[[0,'Папка или NAS'],[1,'Яндекс Диск'],[2,'WebDAV'],[3,'Свой сервер'],[5,'Google Диск'],[6,'OneDrive'],[7,'Dropbox'],[8,'MEGA']];
 const signed=()=>state.exists&&!state.unreadable;
 const recipient=m=>{
  if([1,2,3,4].includes(m.provider)&&m.address){
   try{const url=new URL(m.address);return url.host+(url.pathname!=='/'?'/…':'')}catch{return providers[m.provider]}
  }
  return m.address||providers[m.provider];
 };
 const title=(m=state)=>recipient(m);
 function destinationIssue(address,provider){
  if(!address)return '';
  if([1,2,3].includes(provider)){
   try{
    const u=new URL(address);
    if(u.protocol!=='https:'||!/^https:\/\//i.test(address)||!u.hostname||address.includes('\\'))throw Error();
    if(u.password||u.username||u.hash||u.search)return 'Уберите логин, пароль и параметры из адреса. Для доступа есть отдельное поле.';
    if(provider===1&&(u.hostname!=='webdav.yandex.ru'||u.port))return 'Укажите адрес WebDAV на webdav.yandex.ru.';
   }catch{return 'Укажите полный адрес, начинающийся с https://';}
  }
  return '';
 }
 const policy=(dest=opts.dest)=>{
  if(dest==='Только буфер')return 'Только буфер';
  const copy=dest==='Файл и буфер'?' + буфер':'';
  if(state.unreadable)return 'Проверьте подключение';
  return state.mode===1?(copy?'Облако и буфер':'Только облако'):state.mode===2?(copy?'Файл, облако, буфер':'Файл и облако'):dest;
 };
 const active=()=>state.mode||state.unreadable||state.failed||state.last>=3;
 const queue=()=>[state.active?'В очереди · '+state.active:'',state.failed?'Ошибки · '+state.failed:'',state.other?'Остались задания от других подключений · '+state.other:''].filter(Boolean).join('  ·  ');
 const compact=(s=state)=>{
  const addr=s.address||'';
  if(s.provider===0||s.provider>=5&&s.provider<=8)return addr.split(/[\\/]/).filter(Boolean).at(-1)||'Папка';
  if(s.provider===2||s.provider===3)try{return new URL(addr).hostname}catch{}
  return providers[s.provider]||'Облако';
 };
 function summary(){
  const bad=state.unreadable||state.failed>0||state.last>=3;
  if(bad)return 'Ошибка отправки'+(state.failed?' · '+state.failed:'');
  if(!state.mode||opts.dest==='Только буфер')return 'Сохранение';
  return compact();
 }
 function options(){
  const enabled=state.mode&&!state.unreadable;
  const detail=enabled?providers[state.provider]+' · '+compact():state.unreadable?'Проверить подключение':'Настроить получателя';
  return rule+makePopRow(icon('folder-settings'),'Облако и отправка',detail,false,'data-cloud="manage"');
 }
 function hint(){
  return active()&&(opts.dest!=='Только буфер'||state.failed)?[policy(),state.unreadable?'Проверьте параметры подключения.':(opts.dest==='Только буфер'?'':title())+(queue()?' · '+queue():'')]:null;
 }
 function settings(){
  const desc=state.unreadable?'Проверьте подключение':signed()?((state.mode?policy('Только файл'):'Автоотправка выключена')+' · '+compact()):'Локальное сохранение · настроить подключение';
  return `<button class="config-nav" data-cloud="manage">${icon('folder-settings')}<span>Облако и отправка<small class="pv-path">${esc(desc)}${queue()?'<br>'+esc(queue()):''}</small></span>${glyph('right')}</button>`;
 }
 const cmd=(id,label,primary=false)=>`<button class="pcmd ${primary?'primary':''}" data-cloud="${id}">${label}</button>`;
 const actions=html=>'<div class="page-dialog-acts pv-actions">'+html+'</div>';
 const show=(name,html,focus)=>dialog(name,html+'<div role="status" class="cloud-status" aria-live="polite"></div>','page-dialog pv-dialog delivery-dialog',focus);
 const issue=code=>({
  3:'Истекло время ожидания. Проверьте сеть.',4:'Нет доступа к папке. Проверьте права записи.',
  5:'Не найден файл для отправки.',6:'Папка недоступна. Проверьте путь и подключение диска.',
  7:'Файл изменён или повреждён.',8:'Сервер недоступен. Проверьте сеть и адрес.',
  9:'Не удалось завершить операцию. Проверьте подключение.',11:'Проверьте адрес и данные для входа.',
  401:'Проверьте логин и пароль приложения.',403:'Сервер запретил запись в эту папку.',
  404:'Сервер не нашёл папку по этому адресу.',507:'На сервере закончилось место.'
 })[code]||(code>=100?'Сервер вернул ошибку HTTP '+code+'.':'Проверьте папку назначения.');
 function queueStatus(){
  const s=state,bad=s.failed||s.last>=3;
  const text=bad?'Не отправлено'+(s.failed?' · '+s.failed:''):s.active?'В очереди · '+s.active:'';
  return (text?`<div class="pv-progress-info" role="status"><div><strong>${text}</strong>${bad?'<small>'+esc(issue(s.last))+'</small>':''}</div>
   ${s.failed&&s.mode?cmd('retry','Повторить…',true):''}</div>`:'')+
   (s.other?'<p>Остались задания прежнего подключения · '+s.other+'. Они не будут отправлены другому получателю.</p>':'');
 }
 function manage(){
  form=null;
  const s=state;
  if(!s.exists&&!s.unreadable){edit(0);return}
  const direct=signed()&&![4,9].includes(s.provider);
  const desc=s.mode===1?'Временная копия хранится до подтверждения доставки.':'Снимки в режиме «Только буфер» не отправляются.';
  const text=signed()?`<div class="pv-progress-info"><div><strong>${esc(providers[s.provider])}</strong><small class="pv-path" title="${esc(title())}">${esc(title())}</small></div>
   ${cmd(direct?'edit':'classic','Изменить…')}</div>
   <div class="config-row">Автоотправка ${deskPages.pick('destination',[[0,'Выключена'],[2,'Файл и облако'],[1,'Только в облаке']],s.mode,'Автоотправка','cloud-select')}</div>
   ${s.mode?'<p>'+desc+'</p>':''}`:'<p>Не удалось прочитать подключение. Проверьте его в классическом окне или настройте заново.</p>';
  show('Облако и отправка',text+'<div class="pv-queue">'+queueStatus()+'</div>'+
   actions((s.exists?cmd('remove','Удалить подключение…'):'')+(s.unreadable?cmd('classic','Проверить…'):'')+
    (s.flags&4?cmd('pending','Временные файлы'):'')+'<button data-act="exit" class="pcmd">Готово</button>'));
  const select=$('[data-cloud-select]');
  if(select)select.onchange=()=>{if(+select.value!==s.mode)confirm(+select.value?7:2,+select.value)};
 }
 function edit(provider,old){
  const s=state;
  const folder=provider===0||provider>=5&&provider<=8;
  const stored=signed()&&s.provider===provider;
  const address=stored?s.address:state.suggestions?.[provider]||(provider===1?'https://webdav.yandex.ru/':'');
  const user=stored?s.user:'';
  const input=(n,label,value,ph,max,pass=false)=>`<label class="pv-entry">${label}<input data-cloud-input="${n}" type="${pass?'password':'text'}" maxlength="${max}" placeholder="${ph}" autocomplete="off" spellcheck="false" value="${esc(value)}"></label>`;
  show(signed()?'Изменить подключение':'Облако и отправка',`<div class="config-row">Куда отправлять ${deskPages.pick('service',kinds,provider,'Сервис','cloud-kind')}</div>
   ${folder?'<div class="pv-browse">'+input('address','Папка назначения',address,'Путь к папке',2048)+cmd('browse','Обзор…')+'</div>':input('address','Адрес HTTPS',address,'https://',2048)}
   ${provider===1||provider===2?input('user','Имя пользователя',user,'Логин',256):''}
   ${!folder?input('password',provider===3?'Токен Bearer (необязательно)':'Пароль приложения','',stored&&s.flags&1?'Сохранён для этого адреса':'',4096,true):''}
   <p class="destination-hint">${s.mode?'При сохранении автоотправка остановится. Получатель старых заданий не изменится.':provider===1?'Для Яндекс Диска нужен пароль приложения WebDAV.':provider===3?'Укажите адрес для отправки файлов методом POST.':folder&&provider?'Выберите локальную папку синхронизации клиента '+providers[provider]+'.':'Автоотправка включается отдельно.'}</p>
   ${actions((signed()?cmd('manage','Назад'):cmd('classic','Другие сервисы…'))+cmd('test','Проверить…')+cmd('save','Сохранить',true))}`,'[data-cloud-input=address]');
  $('[data-cloud-kind]').onchange=e=>edit(+e.target.value);
  if(old)for(const n of all('[data-cloud-input]'))n.value=old[n.dataset.cloudInput]||'';
  const hint=$('.destination-hint'),help=hint.textContent;
  const validate=()=>{
   const address=$('[data-cloud-input=address]').value.trim(),user=$('[data-cloud-input=user]')?.value.trim();
   const secret=$('[data-cloud-input=password]');
   const reuse=stored&&s.flags&1&&s.address===address&&s.user===(user||'');
   if(secret)secret.placeholder=reuse?'Сохранён для этого адреса':'';
   const error=destinationIssue(address,provider);
   $('[data-cloud-input=address]').setAttribute('aria-invalid',String(!!error));
   hint.textContent=error||help;
   const ok=!!address&&!error&&(folder||provider===3||!!(user&&!user.includes(':')&&(reuse||secret?.value)));
   for(const n of all('[data-cloud=test],[data-cloud=save]'))n.disabled=!ok;
  };
  for(const n of all('[data-cloud-input]'))n.oninput=validate;
  validate();
 }
 function payload(){
  const p={provider:+$('[data-cloud-kind]').value,user:'',address:'',password:''};
  for(const n of all('[data-cloud-input]'))p[n.dataset.cloudInput]=n.value;
  p.address=p.address.trim();p.user=p.user.trim();
  if(!p.address){$('.cloud-status').textContent='Укажите получателя.';return null}
  return p;
 }
 function confirm(action,mode=0,fields=null){
  const pairs={
   2:['Отключить автоотправку?','Подключение останется. Ожидающие копии останутся в очереди, уже начатая передача может завершиться.','Отключить'],
   3:['Отправить пример?','Отправится только созданный программой ShareY-test.png. Ваши снимки не будут использованы.','Отправить PNG'],
   4:['Удалить подключение?','Сохранённые реквизиты будут удалены. Файлы в облаке и временные копии останутся. Задания этой очереди нельзя будет повторить через новое подключение.','Удалить'],
   5:['Повторить отправку?','Ошибок · '+state.failed+'. Если получатель уже принял файл без подтверждения, может появиться копия.','Повторить'],
   6:['Изменить подключение?','Автоотправка выключится. Задания старого получателя не будут перенаправлены.','Сохранить'],
   7:['Включить автоотправку?',mode===1?'Новые снимки с сохранением файла будут отправляться в облако. После подтверждения временная копия удаляется, в галерее файла не останется.':'Новые снимки с сохранением файла останутся на диске, копии будут отправляться получателю.','Включить']};
  const [heading,body,label]=pairs[action];
  const prev=state.revision;
  show(heading,`<p class="pv-path"><strong>${esc(fields?recipient(fields):title())}</strong></p><p>${esc(body)}</p>${actions(cmd('back','Отмена')+cmd('confirm',label,action!==4))}`,'[data-cloud=back]');
  form={action,mode,fields,prev};
 }
 function post(action,mode,p={}){
  busy=true;
  const status=$('.cloud-status');
  if(status)status.textContent=action===3?'Отправка тестового PNG…':'Обновление…';
  for(const el of all('.delivery-dialog [data-cloud],.delivery-dialog input,.delivery-dialog select'))el.disabled=true;
  nativeApp.send('cloud',{action,mode,address:state.address,user:state.user,provider:state.provider,revision:state.revision,confirmed:1,...p});
  form=action===3||action===6?{action,fields:p}:null;
 }
 function recover(restore){
  const fields=restore&&form?.fields;
  form=null;
  if(fields)edit(fields.provider,fields);else manage();
 }
 function click(b){
  if(busy)return;
  const id=b.dataset.cloud;
  if(id==='manage'){if(layer.firstChild)hide(false);manage()}
  if(id==='classic'){hide(false);nativeApp.classic(19)}
  if(id==='pending')nativeApp.send('pending');

  if(id==='browse')nativeApp.send('cloudPath');
  if(id==='edit')edit(state.provider);
  if(id==='test'||id==='save'){
   const p=payload();if(!p)return;
   if(id==='save'&&!state.exists)post(6,0,p);else confirm(id==='save'?6:3,0,p);
  }
  if(id==='remove')confirm(4);
  if(id==='retry')confirm(5,state.mode);
  if(id==='back'&&form){if(form.fields)edit(form.fields.provider,form.fields);else manage();form=null}
  if(id==='confirm'&&form){
   if(form.prev!==state.revision){manage();notify('Получатель изменился. Проверьте подключение.');return}
   post(form.action,form.mode,form.fields||{});
  }
 }
 function receive(m){
  if(m.kind==='cloudPath'){const n=$('[data-cloud-input=address]');if(n){n.value=m.path;n.oninput?.()}return}
  const opened=$('.delivery-dialog');
  if(m.kind==='cloudError'){
   busy=false;
   if(opened){recover(true);$('.cloud-status').textContent=m.text}else notify(m.text);
   return;
  }
  const before=state;state=m;
  if(m.action!==1){
   busy=false;
   const notes={2:'Автоотправка выключена',3:'Тестовый PNG отправлен',4:'Подключение удалено',5:'Задания возвращены в очередь',6:'Подключение сохранено. Автоотправка выключена.',7:'Автоотправка включена'};
   const note=m.ok?notes[m.action]:issue(m.error);
   if(opened){recover(m.action===3||!m.ok);if(note)$('.cloud-status').textContent=note}else if(note)notify(note);
  }
  if(m.action===1&&!busy&&$('.pv-queue')){
   if(m.revision!==before.revision)manage();
   else $('.pv-queue').innerHTML=queueStatus();
  }
  if(m.revision!==before.revision||m.failed!==before.failed||m.last!==before.last||m.active!==before.active||m.action!==1){
   deskPages.captureDirty();
   if(!deskPages.away()&&!layer.firstChild&&!beforeFormat)nativeApp.updateCapture();
   const link=$('.config-page [data-cloud=manage]');if(link)link.outerHTML=settings();
  }
 }
 function caution(next,commit){
  if(next===opts.dest||next==='Только буфер'||opts.dest!=='Только буфер'&&!state.mode)return false;
  const extra=state.mode?'Получатель · '+title():'Снимок будет записан в папку захвата.';
  show('Изменить сохранение?',`<p>${esc(opts.dest)} → <strong>${esc(policy(next))}</strong></p><p class="pv-path">${esc(extra)}</p>${actions('<button data-act="exit" class="pcmd">Отмена</button><button class="pcmd primary" id="apply-dest">Применить</button>')}`,'[data-act=exit]');
  const version=state.revision;
  $('#apply-dest').onclick=e=>{e.stopPropagation();hide(false);if(version!==state.revision){notify('Параметры отправки изменились. Проверьте получателя.');return}commit();nativeApp.persist()};
  return true;
 }
 return {settings,summary,options,hint,click,receive,caution,policy,state:()=>state,forget:()=>{form=null}};
})();
