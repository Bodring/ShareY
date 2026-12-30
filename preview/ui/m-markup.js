// Source-pixel document. Project and flat export never capture editor chrome.
deskPages.markup=(root,f,{button,zoomBar,dimensions,src,message,save,cancel,capture,expand,quit})=>{
 const [w,h]=dimensions(f),scale=Math.max(.35,Math.min(3,Math.min(w,h)/820));
 const colors=[['#ff635b','Коралловый'],['#ffd265','Жёлтый'],['#4ee2b0','Мятный'],['#66afff','Голубой'],['#bb98ff','Лиловый'],['#ffffff','Белый'],['#171921','Чёрный']];
 const keyTool={KeyV:'select',KeyA:'arrow',KeyL:'line',KeyR:'rectangle',KeyO:'ellipse',KeyP:'freehand',KeyH:'highlight',KeyT:'text',KeyB:'speech-balloon',KeyN:'step',KeyM:'pixelate',KeyD:'blur',KeyX:'cover',KeyU:'magnify',KeyS:'spotlight',KeyC:'region-rectangle',KeyI:'image',KeyJ:'cursor',KeyK:'clone',KeyY:'measure'};
 const keysByTool=Object.fromEntries(Object.entries(keyTool).map(([k,v])=>[v,k.slice(3)]));
 const names=Object.fromEntries(markBar.defs.map(t=>[t.key,t.title]));
 Object.assign(names,{cover:'Скрыть данные',measure:'Линейка','region-rectangle':'Прямоугольник','region-freehand':'Лассо','region-ellipse':'Овал'});
 const local=s=>root.querySelector(s),btn=s=>local('[data-vx="'+s+'"]');
 const clamp=(x,min,max)=>Math.max(min,Math.min(max,x));
 const life=new AbortController(),listen=(el,kind,fn,opts={})=>el.addEventListener(kind,fn,{...opts,signal:life.signal});
 const id=crypto.randomUUID(),bank=new Map(),styles=new Map();
 const saveText=f.clipOnly?'Сохранить как…':'Сохранить копию';
 const art=k=>k==='cover'?'<i class="va-cover"></i>':k==='measure'?'<i class="va-ruler"></i>':icon('tool-'+k);
 const short=()=>[...new Set(['select',...markBar.active().map(k=>k==='line'?'arrow':k==='speech-balloon'?'text':k).filter(k=>!k.startsWith('region-')&&!['emoji','smart-eraser'].includes(k))])];
 let items=[],chosen=new Set(),tool='arrow',style={ink:colors[0][0],size:1,opacity:100},styleClip,entry,drag,asking,spaceHeld=false,frame=0,disposed=false,fly='',clonePoint=null,exportScale=100,savedState=null,currentStyle=null,displayBar='',stamp=0;
 let past=[],future=[],help='',guides=[],assetNext=1;
 const selected=()=>[...chosen].map(i=>items[i]).filter(Boolean),one=()=>chosen.size===1?items[chosen.values().next().value]:null;
 const isCrop=a=>a?.tool?.startsWith('region-'),isText=a=>['text','speech-balloon'].includes(a?.tool);
 const isLine=a=>['line','arrow','measure'].includes(a?.tool);
 const effect=a=>['blur','pixelate','magnify','spotlight','cover','clone'].includes(a?.tool);
 const needsColor=k=>!['image','select','clone','blur','pixelate','magnify','spotlight','cursor'].includes(k)&&!k.startsWith('region-');
 const canFade=k=>!['select','cover','pixelate','blur','clone','magnify','measure'].includes(k)&&!k.startsWith('region-');
 const weighted=k=>!['select','image','cover','cursor','clone'].includes(k)&&!k.startsWith('region-');
 const dirty=()=>!!(entry?.input.value.trim()||drag||(savedState===null?items.length:JSON.stringify(items)!==savedState));
 root.innerHTML=`<header class="vx-head">
    <div class="vx-title"><h2 class="trim" id="vx-title">Разметка</h2><small class="trim" translate="no" title="${name(f)}">${name(f)} · ${esc(f.res)}</small></div>
    <div class="vx-actions">
     ${button('undo',icon('undo'),'Отменить · Ctrl + Z','','','disabled')}
     ${button('redo',icon('redo'),'Повторить · Ctrl + Y','','','disabled')}
     ${button('remove',icon('delete'),'Удалить выделенное · Delete','','','disabled')}
     <i class="vx-divider"></i>
     ${button('cancel-edit',glyph('close'),'Отмена · Esc','Отмена','va-cancel')}
     <div class="va-split">${button('save',icon('save'),saveText+' · Ctrl + S',saveText,'vx-main','disabled title="'+saveText+' · Ctrl + S"')}
     ${button('save-options',glyph('down'),'Экспорт и проект','','','aria-expanded="false"')}</div>
    </div>
   </header>
   <div class="vx-toolbar" role="group" aria-label="Инструменты разметки"></div>
   <div class="vx-stage"><div class="vx-viewport" tabindex="0" role="group" aria-label="Разметка снимка. Колесо для масштаба, пробел для перемещения.">
    <div class="vx-plane"><div class="vx-asset"><img draggable="false" src="${src(f)}" alt="${name(f)}"></div>
     <canvas class="va-canvas" width="${w}" height="${h}" aria-label="Слой разметки"></canvas><div class="va-bounds"></div>
    </div>
   </div><div class="vx-note" role="status" hidden></div></div>
   <footer class="vx-foot"><div class="vx-group va-colors" role="group" aria-label="Цвет">${colors.map(([c,label],i)=>button('ink','<i style="--ink:'+c+'"></i>',label,'','','data-color="'+i+'"')).join('')}</div>
    <i class="vx-divider"></i>
    <div class="vx-group va-sizes" role="group" aria-label="Размер">${['Малый','Средний','Крупный'].map((label,i)=>button('weight','<i style="height:'+(i*2+2)+'px"></i>',label,'','','data-weight="'+i+'"')).join('')}</div>
    <div class="vx-group va-options"></div>
    <span class="va-tip trim" aria-live="polite"></span>
    ${zoomBar()}
   </footer><div class="va-fly scroll" hidden></div>`;
 const canvas=local('.va-canvas'),ctx=canvas.getContext('2d'),plane=local('.vx-plane'),image=local('.vx-asset img'),bounds=local('.va-bounds'),menuBox=local('.va-fly');
 /*EDITOR_GEOMETRY*/
 /*EDITOR_PAINT*/
 /*EDITOR_SELECTION*/
 /*EDITOR_MENUS*/
 /*EDITOR_DOCUMENT*/
 /*EDITOR_EVENTS*/
 controls();image.onload=schedule;
 return {action,keys,changed:dirty,canPan:()=>spaceHeld,ask,deliver,dispose(){
   if(privacyStamp!==null)nativeApp.send('art',{action:'clear',session:id});
   disposed=true;life.abort();if(entry){entry.ro.disconnect();entry.input.onblur=null}
   image.onload=null;cancelAnimationFrame(frame);bank.clear();observer.disconnect();
 }};
};
