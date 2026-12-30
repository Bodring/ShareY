// Desktop integration. The host validates the action, the selected HWND /
// HMONITOR and the file identity again immediately before performing I/O.
Object.assign(parts,{audio:'M2 7h4l5-4v14l-5-4H2zM14 7q3 3 0 6M16 4q6 6 0 12',muted:'M2 7h4l5-4v14l-5-4H2zM14 8l4 4m-4 0 4-4'});
const nativeApp=(()=>{
 let build='';
 const send=(op,data={})=>window.chrome.webview.postMessage({op,...data});
 const classic=page=>send('classic',{page});
 const file=(op,f)=>{if(f)send(op,{id:f.id})};
 const disk=(key,value)=>{
  try{
   const k='ShareY.Preview.'+key;
   if(value===undefined)return JSON.parse(localStorage.getItem(k));
   localStorage.setItem(k,JSON.stringify(value));
  }catch{return null}
 };
 const record=deskPages.get('record'),gallery=deskPages.get('gallery'),prefs=deskPages.prefs,pip=deskPages.picker;
 const targetsById={area:109,window:111,display:110,ocr:1003,qr:1007,repeat:1001,windowRegion:1004,windowDense:1005,annotate:1006,multi:119,scroll:120,plainArea:2001};
 const bindNames=['KeyRegion','KeyMonitor','KeyWindow','KeyVideo','KeyGIF','KeyPicker','KeyOCR','KeyRepeat'];
 const bindingActions=['area','display','window','recordMP4','recordGIF','pipette','text','repeat'];
 const ratios=['Свободно','1 ∶ 1','4 ∶ 3','16 ∶ 9','9 ∶ 16'];
 const fmts=['PNG','JPEG','Авто'];
 let config={},blocked=0,flags=0,pointer='',pending=0,started=false,seq=0,batch=[],lastModel={},lastLocal='',dirty=false;
 const number=(k,d=0)=>k in config?Number(config[k]):d;
 const enabled=k=>!!number(k);
 const conflict=i=>!!(blocked&(1<<i));
 const pointerIndex=()=>Math.max(0,nativeScreens.findIndex(d=>d.key===pointer));
 let keyNames=[],canShadow=false;
 const keyDefaults=[556,44,300,1068,1580,585,1589,1592];
 const keyIcons=['region','capture-monitor','capture-window','record','record-gif','eyedropper','copy-text','refresh'];
 const keyLabels=['Снимок области','Монитор под курсором','Активное окно','Видео MP4','GIF','Пипетка','Текст последнего снимка','Повторить область'];
 function showKey(key,sep=' + '){
  const vk=key&255;
  if(!key)return '';
  const fallback=keyNames[vk]?.replace(/\s+/g,'\u00a0')||'VK\u00a0'+vk.toString(16).toUpperCase();
  const text=({44:'PrtScr',32:'Space',13:'Enter',45:'Ins',46:'Del',35:'End',36:'Home',33:'PgUp',34:'PgDn',37:'←',38:'↑',39:'→',40:'↓'})[vk]||
    (vk>=48&&vk<=57||vk>=65&&vk<=90?String.fromCharCode(vk):vk>=112&&vk<=135?'F'+(vk-111):fallback);
  return [key&512?'Ctrl':'',key&256?'Alt':'',key&1024?'Shift':'',key&2048?'Win':'',text].filter(Boolean).join(sep)
 }
 const shortcutName=(i,sep=' + ')=>showKey(number(bindNames[i]),sep);
 const keyStatus=i=>!number(bindNames[i])?'Сочетание не назначено':conflict(i)?
  ((number(bindNames[i])&255)===44?'PrtScr недоступна. Проверьте «Ножницы» и другие программы захвата.':'Windows не зарегистрировала сочетание. Возможно, оно уже занято.'):
  enabled('Keys')?'Сочетание работает глобально':i===5&&number(bindNames[i])===585?'Работает в окне Preview':'Глобальные клавиши выключены';
 const aria=i=>enabled('Keys')&&!conflict(i)&&shortcutName(i)?'aria-keyshortcuts="'+shortcutName(i,'+').replace('Ctrl','Control').replace('PrtScr','PrintScreen')+'"':'';
 const shortcut=i=>{
  const keys=shortcutName(i,' ');if(!keys)return '';
  const off=!enabled('Keys')||conflict(i);
  if(off)return '';
  return press(keys);
 };
 function refreshKeys(){
  for(const [i,id] of ['area','display','window','recordMP4','recordGIF','pipette','text','repeat'].entries()){
   if(!meta[id])continue;
   meta[id][2]=(i===5&&!enabled('Keys')&&number('KeyPicker')===585||enabled('Keys')&&!conflict(i))?shortcutName(i):'';
  }
 }
 function targetData(m){
  const lastMonitor=fixedMonitor?nativeScreens[monitor]?.key:null;
  const lastWindow=windowIndex?nativeWindows[windowIndex]?.key:null;
  const priorRec=nativeScreens[record.model.monitor]?.key;
  const before=JSON.stringify([nativeWindows[windowIndex],nativeScreens,monitor]);
  nativeWindows.splice(0,nativeWindows.length,...m.windows);
  nativeScreens.splice(0,nativeScreens.length,...m.screens);
  pointer=m.pointer;
  windowIndex=Math.max(0,nativeWindows.findIndex(w=>w.key===lastWindow));
  const saved=nativeScreens.findIndex(s=>s.key===lastMonitor);
  fixedMonitor=saved>=0;monitor=fixedMonitor?saved:pointerIndex();
  if(priorRec&&nativeScreens.every(s=>s.key!==priorRec))record.refreshPreview();
  record.model.monitor=Math.max(0,nativeScreens.findIndex(s=>s.key===priorRec));
  displays.length=displayScale.length=0;
  nativeScreens.forEach(({name,width,height,primary},i)=>{
   const res=width+' × '+height;
   displayScale.push([res,width,height]);displays.push([name,(primary?'Основной · ':height>width?'Вертикальный · ':'')+res]);
   meta['display'+i]=['capture-monitor',name];
  });
  if(!displays.length){displays.push(['Монитор','Нет подключённых экранов']);displayScale.push(['',0,0])}
  targets.display=nativeScreens.map((_,i)=>'display'+i);
  domains.displayMenu=displays.map(d=>d[0]);descriptions.displayMenu=displays.map(d=>d[1]);
  domains.windowMenu=nativeWindows.map(w=>w.title);descriptions.windowMenu=[];
  if(lastMonitor&&!fixedMonitor)notify('Монитор отключён. Снова выбран экран под курсором.');
  if(before!==JSON.stringify([nativeWindows[windowIndex],nativeScreens,monitor])){
   updateCapture();
   if(deskPages.current()==='record'&&!record.running?.()&&!layer.firstChild)deskPages.draw();
  }
 }
 function updateCapture(){
  if(!started)return;
  if(deskPages.away()||deskPages.paused()){deskPages.captureDirty();deskPages.syncNav();return}
  const old=$('.j-choices');
  if(!old||deskPages.viewer.active())return;
  if(beforeFormat||layer.firstChild){dirty=true;return}
  const active=document.activeElement?.dataset?.act;
  render();deskPages.syncNav();if(active&&qbtn(active))restore(active);
 }
 function loadPersonal(){
  deskPages.nav.load();
  const local=disk('workspace')||{};
  libraryV3.migrate(local);
  if(Array.isArray(local.tools))toolbars.M=local.tools.filter(k=>Object.hasOwn(qnames,k));
  pip.state.keep=local.keepColors===true;
  if(pip.state.keep&&Array.isArray(local.colors)){
   pip.state.history=local.colors.filter(x=>/^#[a-f0-9]{6}$/i.test(x)).slice(0,8);
   send('colors',{write:1,colors:pip.state.history.join(',')});
  }else send('colors');
  if(['gif','mp4'].includes(local.kind))record.model.kind=local.kind;
  if(['region','screen','monitor'].includes(local.source))record.model.source=local.source;
  if(['list','grid'].includes(local.display))gallery.state.display=local.display;
  if([1,2,3,4].includes(local.zoom))gallery.state.zoom=local.zoom;
  if(local.group==='app')gallery.state.group='app';
  if(['recent','name','old'].includes(local.sort))gallery.state.sort=local.sort;
  prefs.settings.tips=local.tips!==false;
 }
 function savePersonal(){
  libraryV3.sync();
  const value={...libraryV3.legacy(),tools:toolbars.M,
     keepColors:!!pip.state.keep,colors:pip.state.keep?pip.state.history:[],kind:record.model.kind,source:record.model.source,display:gallery.state.display,
     sort:gallery.state.sort,group:gallery.state.group,zoom:gallery.state.zoom,tips:prefs.settings.tips};
  const key=JSON.stringify(value);
  if(key!==lastLocal){disk('workspace',value);lastLocal=key}
 }
 function hydrate(m){
  config=m.config;flags=m.flags;blocked=m.conflicts;repeatable=!!(flags&1);
  prefs.settings.captureTips=!enabled('HideCaptureTips');
  prefs.settings.startup=!!(flags&4);prefs.settings.tray=!(flags&8);
  opts.mode=domains.mode[enabled('FinishOnRelease')?0:1];includeCursor=enabled('Cursor');
  opts.dest=domains.dest[enabled('Save')?(enabled('Copy')?0:1):2];
  opts.timer=domains.timer[number('CaptureDelay')];
  if(!beforeFormat){
   opts.format=fmts[number('Format')];
   Object.assign(tuning,{png:number('Compression'),jpeg:number('Quality'),limit:number('Threshold'),scale:number('ExportScale',100),filter:number('ExportFilter'),all:enabled('ScaleAll')});
  }
  slim=enabled('SidebarSlim');
  Object.assign(prefs.regionSettings,{dim:number('RegionDim',20),aspect:ratios[number('FrameRatio')],zoom:number('LoupeZoom',8),
    detect:enabled('Detect'),shadow:enabled('Shadow'),buttons:number('FrameButtons'),compact:enabled('Compact'),
    linked:enabled('ToolbarLinked'),bar:number('Toolbar',100),move:enabled('AutoMoveToolbar'),
    space:number('SpaceText'),grid:enabled('LoupeGrid'),magnify:enabled('Magnifier')});
  Object.assign(prefs.after,{corner:number('PreviewCorner'),width:number('PreviewWidth',300),seconds:number('PreviewSeconds',5),
    hover:enabled('PreviewCompact'),double:number('PreviewDoubleClick'),thumbnail:enabled('ShowPreview'),click:enabled('CaptureSound'),end:enabled('ActionSound'),
    clean:enabled('ClearClipboard')?number('ClipboardSeconds',30):0});
  Object.assign(prefs.storage,{folder:config.Folder,dir:number('FileDir'),noApp:enabled('FileNoApp'),date:number('FileDate'),
      time:number('FileTime'),random:number('FileRandom'),join:number('FileJoin')});
  prefs.colors.hdr=enabled('HDR')?(enabled('HDRForce')?'manual':'auto'):'none';
  pip.state.format=pip.formats[number('PickerFormat')];
  Object.assign(record.model,{delay:number('RecordDelay'),pointer:number('RecordPointer'),
     clicks:enabled('ClickRings'),mic:enabled('RecordMicrophone'),audio:enabled('RecordSound'),shade:enabled('RecordDim'),outline:enabled('RecordBorder')});
  Object.assign(record.model.mp4,{preset:number('MP4Preset',1),fps:number('MP4Fps'),width:number('MP4Width'),quality:number('MP4Crf'),rate:number('Bitrate'),codec:enabled('UseHEVC')?'H.265':'H.264'});
  Object.assign(record.model.gif,{preset:number('GIFPreset',1),fps:number('GIFFps'),width:number('GIFWidth'),colors:number('GIFColors')});
  record.loadCustom(number,disk);refreshKeys();lastModel=snapshot();
 }
 function snapshot(){
  const r=record.model,z=prefs.regionSettings,a=prefs.after,f=prefs.storage;
  return {HideCaptureTips:+!prefs.settings.captureTips,FinishOnRelease:+(opts.mode===domains.mode[0]),Cursor:+includeCursor,Copy:+(opts.dest!==domains.dest[1]),Save:+(opts.dest!==domains.dest[2]),
   ExportScale:+tuning.scale,ExportFilter:+tuning.filter,ScaleAll:+tuning.all,Format:fmts.indexOf(opts.format),Compression:tuning.png,Quality:tuning.jpeg,Threshold:tuning.limit,CaptureDelay:domains.timer.indexOf(opts.timer),
   Detect:+z.detect,Shadow:+z.shadow,FrameButtons:z.buttons,Compact:+z.compact,ToolbarLinked:+z.linked,Toolbar:+z.bar,AutoMoveToolbar:+z.move,
   SpaceText:+z.space,RegionDim:+z.dim,FrameRatio:ratios.indexOf(z.aspect),LoupeZoom:+z.zoom,LoupeGrid:+z.grid,Magnifier:+z.magnify,ShowPreview:+a.thumbnail,
   PreviewCorner:+a.corner,PreviewWidth:+a.width,PreviewSeconds:+a.seconds,PreviewCompact:+a.hover,PreviewDoubleClick:+a.double,
   CaptureSound:+a.click,ActionSound:+a.end,ClearClipboard:+!!a.clean,ClipboardSeconds:+a.clean||number('ClipboardSeconds',30),
   FileDir:+f.dir,FileNoApp:+f.noApp,FileDate:+f.date,FileTime:+f.time,FileRandom:+f.random,FileJoin:+f.join,
   HDR:+(prefs.colors.hdr!=='none'),HDRForce:+(prefs.colors.hdr==='manual'),PickerFormat:pip.formats.indexOf(pip.state.format),
   RecordDelay:+r.delay,RecordPointer:r.pointer,RecordBorder:+r.outline,RecordDim:+r.shade,RecordSound:+r.audio,RecordMicrophone:+r.mic,
   ClickRings:+r.clicks,MP4Preset:r.mp4.preset,GIFPreset:r.gif.preset,MP4Fps:+r.mp4.fps,MP4Width:+r.mp4.width,MP4Crf:+r.mp4.quality,Bitrate:+r.mp4.rate,UseHEVC:+(r.mp4.codec==='H.265'),
   GIFFps:+r.gif.fps,GIFWidth:+r.gif.width,GIFColors:+r.gif.colors,SidebarSlim:+slim};
 }
 const apply=values=>{
  if(!Object.keys(values).length)return;
  pending=++seq;send('apply',{values,seq:pending});
 };
 function persist(){
  if(!started)return;
  savePersonal();
  const r=record.model,now=snapshot(),updates={};
  for(const [key,v] of Object.entries(now)){
   if(beforeFormat&&['Format','Quality','Compression','Threshold','ExportScale','ExportFilter','ScaleAll'].includes(key))continue;
   if(Number.isInteger(v)&&lastModel[key]!==v){updates[key]=v;lastModel[key]=v}
  }
  for(const [type,name,params] of [['mp4','MP4',['MP4Fps','MP4Width','MP4Crf']],['gif','GIF',['GIFFps','GIFWidth','GIFColors']]]){
   const mode=name+'Preset';
   if(mode in updates&&now[mode]!==3){
    for(const key of params)delete updates[key];
   }else if(mode in updates||params.some(key=>key in updates)){
    if(now[mode]===3){
     // Send all manual values atomically, including profiles identical to a preset.
     delete updates[mode];for(const key of params)updates[key]=now[key];
     record.rememberCustom(type);
     if(type==='mp4'){delete updates.Bitrate;updates.Bitrate=now.Bitrate}
    }
   }
  }
  apply(updates);
 }
 const bgr=color=>color?parseInt(color.slice(5,7)+color.slice(3,5)+color.slice(1,3),16):16777216;
 function colors(state,accents){
  const side=(p,light,prefix)=>{
   const color=p.custom||accents.find(c=>c[0]===p.accent)?.[light?3:2];
   return {[prefix+'Theme']:themes[p.color].native,[prefix+'Accent']:bgr(color),[prefix+'Background']:bgr(p.paper),[prefix+'Foreground']:bgr(p.ink)};
  };
  apply({Mode:state.scheme==='system'?0:state.light?1:2,...side(state,state.light,''),...side(state.other,!state.light,'Other'),...lookPanel.nativeOptions()});

 }

 function receiveFiles(m){
  if(m.start)batch=[];
  batch.push(...m.items);
  if(!m.done)return;
  const originals=disk('originals')||{},selected=last?.id;
  const sorted=batch.sort((a,b)=>b.created-a.created);
  for(const f of sorted){
   f.copied=f.id===m.copied;
   if(originals[f.id])f.originalId=originals[f.id];
  }
  files=sorted.filter(f=>!f.type);
  record.clips.splice(0,record.clips.length,...sorted.filter(f=>f.type));
  const lookup=new Map(files.map(f=>[f.id,f]));
  captureLog=(m.output||[]).map(id=>lookup.get(id)).filter(Boolean);
  last=!m.recent&&clip&&clip.id===selected?clip:lookup.get(m.recent||selected)||captureLog[0]||clip||null;
  libraryV3.afterIndex(m);
  if(!m.preview)galleryTools.indexed();
  deskPages.viewer.filesChanged?.(sorted);
  if(!deskPages.viewer.active()){
   if(deskPages.current()==='gallery'&&!layer.firstChild)gallery.refreshLibrary();
   if(deskPages.current()==='record'&&!layer.firstChild&&!record.running?.())deskPages.draw();
   updateCapture();
  }else deskPages.captureDirty();
  if(m.limited)notify('Показаны первые 50 000 файлов. Для остальных откройте папку.');
  if(!m.preview)desk.dataset.indexed='true';
 }
 function capture(id){
  const action=targetsById[id]||(/^display\d+$/.test(id)?110:null);
  if(!action)return;
  persist();
  let target='';
  if(action===110)target=id!=='display'?nativeScreens[+id.slice(7)]?.key:fixedMonitor?nativeScreens[monitor]?.key:'pointer';
  if([111,1004,1005].includes(action))target=nativeWindows[windowIndex]?.key||'';
  send('run',{action,target});
 }
 function onMessage({data:m}){
  switch(m.kind){
   case 'init':
    if(started)return;
    keyNames=m.keyNames||[];canShadow=!!m.canShadow;build=m.build;hydrate(m);loadPersonal();captureProfiles.init();route();started=true;
    if(m.page!=='label')deskPages.go(m.page,{focus:false});
    desk.dataset.ready='true';break;
   case 'config':{
    const own=pending>0&&config.ShowRecent===m.config.ShowRecent&&config.ExpireDays===m.config.ExpireDays;
    if(own&&!m.folder){
     const ch=blocked!==m.conflicts||config.Keys!==m.config.Keys||bindNames.some(k=>config[k]!==m.config[k]);
     config=m.config;flags=m.flags;blocked=m.conflicts;
     if(ch){refreshKeys();$('.rail').innerHTML=navItems();syncChrome();updateCapture();if(deskPages.current()==='binds')deskPages.draw()}
    }else{
     if(m.folder){galleryTools.reset();last=clip;files=[];captureLog=[];record.clips.splice(0);gallery.clear()}
     hydrate(m);lookPanel.fromEngine();$('.rail').innerHTML=navItems();syncChrome();updateCapture();
     if(deskPages.away()&&!layer.firstChild&&!deskPages.paused()&&!['gallery','look'].includes(deskPages.current()))deskPages.draw();
    }
    break;
   }
   case 'encoded':formatPreview.receive(m);break;
   case 'folderChosen':savePath.edit(m.path);break;
   case 'folderResult':savePath.done(m);break;
   case 'float':if(m.visible)pinned.add(m.id);else pinned.delete(m.id);break;
   case 'art':deskPages.viewer.deliver(m);break;
   case 'toolbar':markBar.receive(m);break;
   case 'systemInfo':case 'ini':case 'credits':systemUI.receive(m);break;
   case 'hdr':hdrView.receive(m);break;
   case 'cardSample':{
    const sample=$('[data-host=sample]');
    if(sample)sample.dataset.shown=m.ok?'true':'false';
    break;
   }
   case 'browser':browserLink.receive(m);break;
   case 'profile':captureProfiles.sent(m);break;
   case 'applied':if(m.id===-10){savePath.done(m);break}if(m.id===pending)pending=0;break;
   case 'windowZoom':lookPanel.zoomInfo(m.percent);break;
   case 'frame':{
    desk.classList.toggle('maximized',m.max);
    const b=$('[data-system=max]');if(b){b.title=m.max?'Восстановить':'Развернуть';b.setAttribute('aria-label',b.title)}
    break;
   }
   case 'go':
    if(!deskPages.viewer.active()&&!layer.firstChild&&!beforeFormat)deskPages.go(m.page,{focus:false});
    break;
   case 'targets':targetData(m);break;
   case 'cloud':case 'cloudPath':case 'cloudError':cloudUI.receive(m);break;
   case 'sourcesChanged':case 'workProgress':case 'moveFolder':case 'exportFolder':galleryTools.accept(m);break;
   case 'albumRemoved':case 'recyclePlan':case 'recycled':gallery.removal(m);break;
   case 'library':libraryV3.receive(m);break;
   case 'expiry':libraryV3.expiry(m);break;
   case 'files':receiveFiles(m);break;
   case 'error':case 'notice':notify(m.text);break;
   case 'renamed':hide(false);notify('Имя файла изменено');break;
   case 'copied':if(opts.dest==='Только буфер')notify('Снимок в буфере обмена');break;
   case 'clip':
    clip=last=m.file;setDemoClipboard(clip);updateCapture();break;
   case 'clipLost':case 'clipSaved':{
    const saved=m.kind==='clipSaved';
    if(clip?.id===m.id){
     if(last===clip)last=captureLog[0]||null;
     clip=null;
    }
    for(const f of files)f.copied=false;
    deskPages.viewer.dropClip(m.id);
    updateCapture();
    if(saved)notify('Сохранено в папку снимков · '+m.name);
    break;
   }
   case 'memoryStatus':if(deskPages.viewer.active())deskPages.viewer.message(m.text);else notify(m.text);break;
   case 'memorySaved':{
    if(m.edited)deskPages.viewer.exported(m.name);
    else if(deskPages.viewer.active())deskPages.viewer.message('Сохранено · '+m.name);else notify('Сохранено · '+m.name);
    break;
   }
   case 'exportCancelled':deskPages.viewer.exported(null);break;
   case 'imageCopy':{
    const item=files.find(f=>f.id===m.id);
    if(item)setDemoClipboard(item);
    if(deskPages.viewer.active())deskPages.viewer.message?.('Изображение скопировано');
    else{updateCapture();notify('Изображение скопировано')}
    break;
   }
   case 'saved':deskPages.viewer.saved?.(m.name);break;
   case 'saveFailed':deskPages.viewer.saveFailed?.();break;
   case 'colors':pip.load(m.colors);savePersonal();break;
   case 'paletteSample':lookPanel.receive(m.value);break;
   case 'color':
    pip.remember('#'+[m.value&255,m.value>>8&255,m.value>>16&255].map(n=>n.toString(16).padStart(2,'0')).join('').toUpperCase());
    savePersonal();break;
   case 'done':
    if(repeatable!==m.repeat){repeatable=!!m.repeat;updateCapture()}
    break;
   case 'snapshot':record.preview(m);break;
   case 'movieList':case 'movieDone':movieTools.receive(m);break;
   case 'record':record.nativeState?.(m);break;
   case 'closeRequest':
    if(deskPages.viewer.active()){deskPages.viewer.close();break}
    if(layer.firstChild){hide();break}
    if(beforeFormat)stopDrawer(false,false);
    persist();send('hide');break;
  }
 }
 let timer=0;
 const schedule=()=>{clearTimeout(timer);timer=setTimeout(persist,110)};
 function editBinding(index,button){
  const current=number(bindNames[index]),title=keyLabels[index],fallback=keyDefaults[index];
  dialog('Изменить сочетание',`<p class="key-title">${title}</p>
    <div class="key-entry" role="status" tabindex="0">${current?press(shortcutName(index,' ')):'Нажмите сочетание'}</div>
    <p class="key-hint">${conflict(index)?keyStatus(index):'Нажмите новое сочетание или Backspace, чтобы убрать назначение.'}</p>
    <div class="bind-standard"><button class="pcmd" data-bind="default" ${current===fallback?'disabled':''}>Вернуть стандартное</button><span>${esc(showKey(fallback))}</span><small>Стандартное сочетание</small></div>
    <div class="page-dialog-acts"><button class="pcmd" data-bind="clear" ${!current?'disabled':''}>Убрать</button>${space}
    <button class="pcmd" data-act="exit">Отмена</button><button class="pcmd primary" data-bind="ok" disabled>Сохранить</button></div>`,'page-dialog pv-dialog bind-dialog','.key-entry');
  const host=$('.bind-dialog'),ok=$('[data-bind=ok]'),entry=$('.key-entry'),hint=$('.key-hint');
  let value=current;
  function change(next){
   value=next;const conflict=value?bindNames.findIndex((k,i)=>i!==index&&number(k)===value):-1;
   entry.innerHTML=value?press(showKey(value,' ')):'Без сочетания';
   hint.textContent=conflict>=0?'Уже назначено команде «'+keyLabels[conflict]+'».':!value?'Команда останется доступна по кнопке.':
    value===current?keyStatus(index):enabled('Keys')?'После сохранения Preview проверит доступность.':'Глобальные клавиши пока выключены.';
   ok.disabled=conflict>=0||value===current;
   $('[data-bind=clear]').disabled=!value;$('[data-bind=default]').disabled=value===fallback;
   entry.focus({preventScroll:true});
  }
  $('[data-bind=clear]').onclick=e=>{e.stopPropagation();change(0)};
  $('[data-bind=default]').onclick=e=>{e.stopPropagation();change(fallback)};
  ok.onclick=e=>{e.stopPropagation();hide(false);apply({[bindNames[index]]:value})};
  const read=e=>{
   if(e.key==='Escape'||e.key==='Tab'||e.target.closest('button')&&['Enter',' '].includes(e.key))return;
   e.preventDefault();e.stopPropagation();
   if(e.key==='PrintScreen'&&e.type==='keydown')return;
   const vk=e.key==='PrintScreen'?44:e.keyCode,mods=(e.altKey?1:0)|(e.ctrlKey?2:0)|(e.shiftKey?4:0)|(e.metaKey?8:0);
   if([16,17,18,91,92].includes(vk))return;
   if(!mods&&e.key==='Backspace'){change(0);return}
   if(!mods&&e.key==='Enter'&&!ok.disabled){ok.click();return}
   const reserved=vk===123||vk===115&&e.altKey||[8,9,20,27,144,145].includes(vk);
   if(vk<8||vk>254||reserved||vk!==44&&(vk<112||vk>135)&&!(mods&11)){
    hint.textContent=reserved?'Эта клавиша зарезервирована. Выберите другую.':'Добавьте Ctrl, Alt или Win либо выберите функциональную клавишу.';ok.disabled=true;return;
   }
   change(vk|(mods<<8));
  };
  host.addEventListener('keydown',read,true);
  host.addEventListener('keyup',e=>{if(e.key==='PrintScreen')read(e)},true);
 }
 function defaultKeys(){
  const changed=bindNames.map((k,i)=>[k,i]).filter(([k,i])=>number(k)!==keyDefaults[i]);
  if(!changed.length)return;
  const rows=changed.map(([k,i])=>`<div class="bind-standard"><span>${esc(keyLabels[i])}</span><small>${esc(shortcutName(i)||'Нет')} → ${esc(showKey(keyDefaults[i]))}</small></div>`).join('');
  dialog('Вернуть стандартные сочетания?',`<p>Изменятся только перечисленные команды. Состояние глобальных клавиш останется прежним.</p>${rows}<div class="page-dialog-acts"><button class="pcmd" data-act="exit">Отмена</button><button class="pcmd primary" data-bind="confirm">Восстановить</button></div>`,'page-dialog pv-dialog bind-reset','button.pcmd[data-act=exit]');
  $('[data-bind=confirm]').onclick=e=>{e.stopPropagation();hide(false);apply(Object.fromEntries(changed.map(([key,i])=>[key,keyDefaults[i]])))};
 }
 function events(){
  document.addEventListener('mousedown',e=>{
   if(e.button!==0)return;
   const edge=e.target.closest('[data-edge]');
   if(edge){e.preventDefault();send('frame',{action:'size',edge:+edge.dataset.edge});return}
   if(e.target.closest('.titlebar')&&!e.target.closest('input,button,select,label,.finder,.system')){
    e.preventDefault();send('frame',{action:e.detail>=2?'max':'move'});
   }
  },true);
  document.addEventListener('click',e=>{
   const d=e.target.closest('button')?.dataset;
   if(!d)return;
   if(d.board){e.preventDefault();e.stopImmediatePropagation();markBar.click(e.target.closest('button'));return}
   if(d.info&&d.info!=='commit'){e.preventDefault();e.stopImmediatePropagation();systemUI.click(d.info);return}
   if(d.nav||d.shift||d.grip){e.preventDefault();e.stopImmediatePropagation();deskPages.nav.click(e.target.closest('button'));return}
   if(d.movie){e.preventDefault();e.stopImmediatePropagation();movieTools.command(d.movie);return}
   if(d.lib){e.preventDefault();e.stopImmediatePropagation();galleryTools.click(d.lib,e.target.closest('button'));return}
   if(d.cloud){e.preventDefault();e.stopImmediatePropagation();cloudUI.click(e.target.closest('button'));return}
   if(d.pv&&d.pv!=='apply-age'){e.preventDefault();e.stopImmediatePropagation();libraryV3.click(d.pv);return}
   if(d.system||d.classic||d.host){
    e.preventDefault();e.stopImmediatePropagation();
    if(d.system){if(d.system==='quit')persist();send('frame',{action:d.system})}
    else if(d.classic)classic(+d.classic);
    else if(d.host==='defaults')defaultKeys();
    else if(d.host==='binding')editBinding(+d.keyIndex,e.target.closest('button'));
    else if(d.host==='hotkeys')apply({Keys:+!enabled('Keys')});
    else if(d.host==='pickFolder')send('pickFolder');
    else if(d.host==='sample'){persist();send('sample',{focus:0})}
    else if(d.host==='folder')send('run',{action:104});
    else if(d.host==='retryKeys')apply({Keys:1});
    else if(d.host==='pdf')send('run',{action:115});
    else if(d.host==='project')send('run',{action:1002});
    return;
   }
   queueMicrotask(()=>{persist();if(dirty&&!layer.firstChild&&!beforeFormat){dirty=false;updateCapture()}});
  },true);
  document.addEventListener('input',e=>{if(e.target.matches('[data-cfg-id]'))schedule()});
  document.addEventListener('change',persist);
  document.addEventListener('keydown',e=>{
   if($('.bind-dialog'))return;
   if(captureProfiles.key(e)){e.preventDefault();e.stopImmediatePropagation();return}
   if(e.key==='F6'&&!layer.firstChild&&!e.ctrlKey&&!e.shiftKey&&!e.altKey){
    if(!e.repeat)send('sample',{focus:1});
    e.preventDefault();e.stopImmediatePropagation();return;
   }
   if(e.key==='F5'&&!e.ctrlKey){send(deskPages.current()==='gallery'?'reloadGallery':'refresh');e.preventDefault();return}
   if(e.ctrlKey&&!e.altKey&&!e.metaKey&&!e.shiftKey&&e.code==='KeyI'&&number('KeyPicker')===585&&!enabled('Keys')&&!deskPages.viewer.active()){
    e.preventDefault();e.stopImmediatePropagation();if(!e.repeat)pip.start();return;
   }
   if(e.ctrlKey&&e.code==='KeyQ'&&!deskPages.viewer.active()){e.preventDefault();send('frame',{action:'quit'});return}
   if(e.ctrlKey&&e.code==='KeyB'||e.code==='KeyF'||e.key==='Escape')schedule();
  },true);
  for(const edge of [10,11,12,13,14,15,16,17])document.body.insertAdjacentHTML('beforeend',`<i aria-hidden="true" data-edge="${edge}"></i>`);
 }
 function start(){
  Object.assign(meta,{outputScale:['fit','Масштаб готового снимка'],browser:['window','Настроить захват из браузера'],classic:['window','Классическое окно'],openProject:['open','Открыть проект…'],openPDF:['open','Открыть PDF…'],editorNative:['tool-freehand','Классический редактор'],openNative:['open','Открыть в Windows']});
  window.chrome.webview.addEventListener('message',onMessage);
  events();send('ready');
 }
 return {send,file,start,updateCapture,snapshot,persist,apply,classic,enabled,number,conflict,shortcut,aria,shortcutName,showKey,keyIcons,keyLabels,keyStatus,keyDefaults,colors,pointerIndex,capture,disk,
   canShadow:()=>canShadow,build:()=>build,flags:()=>flags,config:()=>config,bindings:bindNames,ratios,blocked:()=>blocked};
})();
