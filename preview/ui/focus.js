'use strict';
const $=q=>document.querySelector(q),all=(s,p=document)=>[...p.querySelectorAll(s)];
const desk=$('#desk'),app=$('#app'),layer=$('#layer'),notice=$('#notice');
/*LANGUAGES*/
const labels=['Фокус','Компактный','Лёгкий','Мягкий'],layouts='JKLM';
const hints=Array(4).fill('F1   Подсказка　 ·　 Esc   Отмена');
const parts={
 more:'<circle cx="4" cy="8" r="1" fill="currentColor"/><circle cx="10" cy="8" r="1" fill="currentColor"/><circle cx="16" cy="8" r="1" fill="currentColor"/>',
 down:'M4 7l6 6 6-6',right:'M7 4l6 6-6 6',left:'M13 4l-6 6 6 6',
 close:'M4 4l12 12M16 4 4 16',max:'M3 3h14v14H3z',min:'M3 10h14',
 arrow:'M5 15 15 5M6 5h9v9',check:'M3 10l5 5 9-10',add:'M3 10h14M10 3v14',minus:'M3 10h14',
 search:'M15 8.5a6.5 6.5 0 1 1-13 0 6.5 6.5 0 1 1 13 0zM13 13l5 5',
 clock:'M18 11a8 8 0 1 1-16 0 8 8 0 0 1 16 0M10 7v4l3 2M8 1h4',
 qr:'M2 2h6v6H2zM12 2h6v6h-6zM2 12h6v6H2zM12 12h2v2h-2zM17 12v3h-2v3h-3M18 18h.1',
 dock:'M2 3h16v14H2zM12 3v14',fit:'M2 7V3h5M13 3h5v4M18 13v4h-5M7 17H2v-4',sliders:'M2 5h5m4 0h7M7 3h4v4H7zM2 14h9m4 0h3M11 12h4v4h-4z',
 list:'M2 4h1m4 0h11M2 10h1m4 0h11M2 16h1m4 0h11',sun:'M10 1v2M1 10h2M17 10h2M10 17v2M3.5 3.5l1.4 1.4M15.1 15.1l1.4 1.4M3.5 16.5l1.4-1.4M15.1 4.9l1.4-1.4M14 10a4 4 0 1 1-8 0 4 4 0 1 1 8 0'
};
function glyph(id,cls=''){
 let path=parts[id];return `<svg aria-hidden="true" class="${cls}" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.55" stroke-linecap="round" stroke-linejoin="round">${path.startsWith('<')?path:'<path d="'+path+'"/>'}</svg>`;
}
/*ICON_PACKS*/
const down=glyph('down','small-arrow'),sep='<span class="divider" aria-hidden="true"></span>',space='<span class="stretch"></span>',rule='<div class="rule"></div>';
const esc=v=>String(v).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;');
let layout='K',theme=5,manualWidth=0,manualHeight=0,frameRatio=1,focusBefore,drag=null,timer;
const keys=['area','window','display'];
const meta={
 area:['region','Снимок области','Ctrl + PrtScr'],window:['capture-window','Активное окно','Alt + PrtScr'],display:['capture-monitor','Весь монитор','PrtScr'],
 label:['capture','Захват'],record:['record','Запись экрана'],gallery:['recent','Галерея'],pipette:['eyedropper','Пипетка'],settings:['settings','Настройки'],folder:['open-folder','Папка снимков'],theme:['appearance','Цветовая тема'],pin:['pin','Закрепить'],search:['search','Поиск команд','Ctrl + K'],
 annotate:['tool-freehand','Разметка'],ocr:['copy-text','Распознать текст'],qr:['qr','Сканировать QR'],repeat:['refresh','Повторить область'],timer:['clock','Задержка'],extra:['more','Ещё способы захвата'],more:['more','Другие действия'],view:['fit','Открыть снимок'],copy:['copy','Копировать изображение'],path:['copy-path','Копировать путь'],reveal:['open-folder','Показать в папке'],measure:['tool-line','Линейка на снимке'],edit:['tool-freehand','Разметить снимок'],text:['copy-text','Скопировать текст'],export:['save','Сохранить в папку снимков'],saveAs:['save','Сохранить как…'],star:['star','Избранное'],details:['dock','Панель сведений'],tools:['tool-select','Панель редактора'],
 mode:['region','Режим'],dest:['after-capture','После захвата'],format:['format','Формат'],outputs:['sliders','Параметры снимка'],recent:['recent','Недавние файлы'],fit:['fit','По размеру'],plus:['add','Увеличить'],minus:['minus','Уменьшить'],help:['info','О макете'],exit:['close','Закрыть'],scroll:['capture-monitor','Снимок с прокруткой'],multi:['region','Несколько областей'],prev:['left','Предыдущий снимок'],next:['right','Следующий снимок'],sort:['down','Сортировка по времени'],list:['list','Выбрать фильтр']
};
function btn(id,text=null,cls='',opts={}){
 const [key,label,hot]=meta[id]||['',id,''];let ic=opts.ic??key;let name=text===null?label:text;
 let title=opts.title||label+(hot&&!opts.key?' · '+hot:'');
 return `<button data-act="${id}" class="${cls}" ${opts.key?'':'title="'+esc(title)+'"'} aria-label="${esc(title)}" ${opts.off?'disabled':''}>${icon(ic)}${name?'<span>'+esc(name)+'</span>':''}${opts.key?'<kbd>'+esc(hot||'')+'</kbd>':''}${opts.down?down:''}</button>`;
}
function solo(id,cls='',opts={}){return btn(id,'','icon-only '+cls,opts)}
const current=()=>last,name=f=>esc(f.name),imageOf=f=>`<img class="photo" draggable="false" src="${f.thumb||f.src||photos[f.key]}" alt="${name(f)}">`;

let slim=false,expandedOver=false;
const railBreakpoint=900;
const compact=()=>desk.offsetWidth<railBreakpoint;
const isSlim=()=>compact()?!expandedOver:slim;
Object.assign(parts,{fold:'M4 2.5h12q2 0 2 2v11q0 2-2 2H4q-2 0-2-2v-11q0-2 2-2M7.5 3v14',backNav:'M17 10H3m6-6-6 6 6 6',forwardNav:'M3 10h14m-6-6 6 6-6 6'});
Object.assign(meta,{fold:['fold','Свернуть панель','Ctrl + B'],backNav:['backNav','Назад'],forwardNav:['forwardNav','Вперёд'],regionSettings:['region','Захват области'],colors:['hdr','Цвет и HDR'],after:['after-capture','После захвата'],binds:['shortcuts','Горячие клавиши'],storage:['folder-settings','Файлы и папки'],quality:['format','Формат и качество'],video:['record','Видео и GIF'],look:['appearance','Внешний вид'],findSettings:['search','Поиск настроек','Ctrl + F'],about:['info','О программе'],pipette:['eyedropper','Пипетка','Ctrl + I']});
function setRail(){
 if(!$('.rail'))return;
 app.classList.toggle('slim',isSlim());app.classList.toggle('over',compact()&&expandedOver);syncFrameChrome();
 const b=$('[data-act=fold]');b.title=(isSlim()?'Развернуть':'Свернуть')+' панель · Ctrl + B';
 b.setAttribute('aria-label',b.title);b.setAttribute('aria-controls','rail');b.setAttribute('aria-expanded',String(!isSlim()));
}
function toggleRail(){
 if(compact())expandedOver=!expandedOver;else slim=!slim;
 setRail();
}
function inShell(content){
 return header()+`<section class="root">${side()}<section class="stage">${content}</section></section>`;
}

let lookPanel=null,deskPages=null;
const sizes={560:640,760:600,960:680,1190:824,1440:900};
function palette(index){
 if(lookPanel)return lookPanel.palette(index);
 const raw=themes[index];
 const tone={'Solarized':{text:'#d6e4df',accent:'#4bc8b8'},'Rosé Pine':{accent:'#954362'}};
 return {...raw,...tone[raw.name.split(' · ')[0]]};
}
function appearance(){
 const t=palette(theme);desk.classList.toggle('light',!!t.light);
 desk.dataset.theme=t.name.split(' · ')[0];
 for(const n of ['base','text','accent'])desk.style.setProperty('--'+n,t[n]);
 const rgb=t.accent.match(/[a-f\d]{2}/gi).map(x=>parseInt(x,16)/255).map(x=>x<=.04045?x/12.92:((x+.055)/1.055)**2.4);
 desk.style.setProperty('--on',.2126*rgb[0]+.7152*rgb[1]+.0722*rgb[2]>.179?'#10121b':'#ffffff');
 $('#theme').value=theme;
 lookPanel?.accessibility();
}
function fit(){
 hideContext();
 const area=$('#work'),w=manualWidth||Number($('#viewport').value)||area.clientWidth,h=manualWidth?manualHeight:sizes[w]&&$('#viewport').value!=='0'?sizes[w]:area.clientHeight;
 frameRatio=Math.min(area.clientWidth/w,area.clientHeight/h,1);
 desk.style.width=w+'px';desk.style.height=h+'px';desk.style.transform='scale('+frameRatio+')';
 if(w>=railBreakpoint)expandedOver=false;setRail();
 $('#size').textContent=w+' × '+h+(frameRatio<.999?' · '+Math.round(frameRatio*100)+'%':'');
}
function render(){
 if(beforeFormat)stopDrawer(false,false);
 hideContext();
 const old=$('.h-scroll'),offset=old?.scrollTop||0;
 app.dataset.view=layout;
 $('.dock-heading')?.replaceChildren();
 if(!$('.stage'))app.innerHTML=inShell('');$('.stage').innerHTML=home();setRail();syncChrome();
 all('#choices button').forEach(b=>b.setAttribute('aria-pressed',String(b.dataset.view===layout)));
 updateFrameTools();
 const list=$('.h-scroll');if(list)list.scrollTop=offset;
 $('.rail').inert=$('.j-head').inert=$('[data-act=fold]').inert=!!selecting;

}
function route(){
 if(lookPanel){lookPanel.restore();appearance();fit();render();deskPages.init();return}
 const [kind,num,frame,tone]=location.hash.slice(1).split('-');layout=kind&&layouts.includes(kind)&&kind.length===1?kind:'K';
 if(frameReview)layout='M';
 frameStyle=frames.some(x=>x.id===frame)?frame:defaultFrame;
 areaTone=tone==='accent'?'accent':'quiet';
 theme=themes[+num]?+num:5;appearance();fit();render();
}
$('#choices').innerHTML=labels.map((n,i)=>`<button data-view="${layouts[i]}">${layouts[i]} · ${n}</button>`).join('');
themes.forEach((t,i)=>$('#theme').append(new Option(t.name,i)));
function setView(id=layout,color=theme){
 hideContext();hide(false);
 const keep=beforeFormat&&{...beforeFormat,split:$('.compare-frame input').value,scroll:$('#export-drawer').dataset.return};
 const original=document.activeElement;
 if(keep)stopDrawer(false,false);
 layout=id;theme=+color;appearance();render();
 if(keep){
  formatSheet(qbtn('format')||qbtn('quality')||$('.j-pref[data-act=format]'));
  if(beforeFormat){
   Object.assign(beforeFormat,{value:keep.value,params:keep.params,preview:keep.preview});
   $('.compare-frame input').value=keep.split;
   $('.compare-frame').style.setProperty('--split',keep.split+'%');
   $('#export-drawer').dataset.return=keep.scroll;
   syncFormat();drawerScroll(true,false);
   if(original?.closest('#lab'))original.focus({preventScroll:true});
  }
 }
 syncFrameUrl()
}
$('#choices').addEventListener('click',e=>{const c=e.target.closest('button');if(c)setView(c.dataset.view)});
$('#theme').onchange=e=>setView(layout,e.target.value);
$('#viewport').onchange=()=>{hide(false);manualWidth=manualHeight=0;fit()};
window.addEventListener('hashchange',()=>{hide(false);route()});
new ResizeObserver(()=>{if(!deskPages?.viewer?.active()&&!layer.querySelector('.shade [role=dialog]'))hide(false);fit()}).observe($('#work'));


function hide(focus=true){
 if($(".delivery-dialog"))cloudUI.forget();
 if(deskPages?.viewer?.active()){deskPages.viewer.close();return}
 if(!layer.firstChild)return;
 const field=$('.header-input.quickSearch');
 if(field){
  field.classList.remove('quickSearch');field.oninput=null;field.value='';
  field.setAttribute('aria-expanded','false');
  field.removeAttribute('aria-activedescendant');field.removeAttribute('aria-controls');
  if(focus&&document.activeElement===field)field.blur();
  deskPages?.syncFinderHint();
 }
 if(previewing)profilePreview(null);if(focusBefore?.matches('[aria-haspopup=menu],[aria-haspopup=dialog]'))focusBefore.setAttribute('aria-expanded','false');
 layer.replaceChildren();app.inert=!!busy;
 if(focus&&focusBefore?.isConnected)focusBefore.focus({preventScroll:true});focusBefore=null
}


function notify(s,undo=null){
 clearTimeout(timer);
 if(layer.querySelector('.shade')&&typeof undo!=='function'){notice.hidden=true;return}
 const text=document.createElement('span');text.textContent=s;
 notice.replaceChildren(text);notice.hidden=false;
 const dismiss=()=>{clearTimeout(timer);notice.hidden=true;notice.replaceChildren()};
 if(typeof undo==='function'){
  const btn=document.createElement('button');btn.textContent='Отменить';btn.title='Отменить последнее изменение · Ctrl + Z';
  btn.onclick=e=>{e.stopPropagation();dismiss();undo()};notice.append(btn);
 }
 const duration=typeof undo==='function'?5500:2600;
 const arm=()=>{clearTimeout(timer);timer=setTimeout(dismiss,duration)};
 notice.onpointerenter=notice.onfocusin=()=>clearTimeout(timer);
 notice.onpointerleave=notice.onfocusout=arm;arm();
}
function dialog(title,html,cls='',id=''){
 notice.hidden=true;
 if(!layer.querySelector('.shade'))focusBefore=document.activeElement;
 const context=deskPages?.current(),parent=context==='settings'?'Общие':meta[context]?.[1];
 const up=parent&&/\b(nav-editor|bind-dialog|bind-reset|source-dialog|delivery-dialog|subprefs)\b/.test(cls)&&!['label','gallery','record'].includes(context)?
  `<button class="dlg-parent" data-act="exit" title="Назад · Alt + ↑">${glyph('left')}${esc(parent)}</button>`:'';
 layer.innerHTML=`<div class="shade"><section role="dialog" aria-modal="true" aria-labelledby="dlg-title" class="dialog scroll ${cls}">${up}<div class="inline"><h2 id="dlg-title" class="trim" title="${esc(title)}">${esc(title)}</h2>${space}${solo('exit')}</div>${html}</section></div>`;
 app.inert=true;$(id||'#layer [data-act=exit]')?.focus({preventScroll:true})
}


function menu(b,html,title,point){
 notice.hidden=true;
 if(b){b.setAttribute('aria-haspopup','menu');b.setAttribute('aria-expanded','true')}
 focusBefore=b;
 layer.innerHTML=`<div class="pop" role="menu" aria-label="${esc(title)}">${title?'<div class="menuTitle">'+esc(title)+'</div>':''}${html}</div>`;
 all('.pop button').forEach(c=>c.setAttribute('role','menuitem'));
 positionMenu(b,point);
 const active=$('.pop .tinted:not(:disabled)')||$('.pop button:not(:disabled)');
 layer.dataset.opening='1';active?.focus({preventScroll:true});delete layer.dataset.opening;
 active?.scrollIntoView({block:'nearest'});
}
function positionMenu(b,point){
 const p=$('.pop');if(!p)return;
 const d=desk.getBoundingClientRect(),r=b.getBoundingClientRect();
 let x=((point?.x??r.left)-d.left)/frameRatio-1,y=((point?.y??r.bottom)-d.top)/frameRatio+3;
 if(!point&&(b.dataset.act==='profile'||x+p.offsetWidth>desk.clientWidth-8))x=(r.right-d.left)/frameRatio-p.offsetWidth-1;
 if(y+p.offsetHeight>desk.clientHeight-8)y=((point?.y??r.top)-d.top)/frameRatio-p.offsetHeight-5;
 p.style.top=Math.max(7,Math.min(y,desk.clientHeight-p.offsetHeight-7))+'px';
 p.style.left=Math.max(7,Math.min(x,desk.clientWidth-p.offsetWidth-7))+'px';
}

let windowIndex=0,fixedMonitor=false,selecting=null,selectionLast=null,previewing=false;
const examples=()=>nativeWindows.length?'normal':'noWindow';
const nativeWindows=[],nativeScreens=[],displays=[['Монитор','Определение экрана…']];
const defaultOptions=()=>({mode:'Быстрый снимок',dest:examples()==='clip'?'Только буфер':'Файл и буфер',format:'Авто',timer:'Без задержки'});
const changedOptions=()=>Object.keys(opts).filter(k=>opts[k]!==defaultOptions()[k]);
let opts=defaultOptions(),last=null,repeatable=false,busy=null,sequence=0,chosen='area',variant='area',monitor=0,searchIdx=0;
const targets={
 area:['area','annotate','repeat','multi','scroll'],
 window:['window','pickWindow','windowRegion','windowDense'],
 display:['display0','display1']
};
Object.assign(meta,{
 plainArea:['region','Снимок области без разметки'],area:['region','Снимок области','Ctrl + PrtScr'],display:['capture-monitor','Монитор','PrtScr'],
 annotate:['tool-freehand','Область с разметкой'],ocr:['copy-text','Текст с экрана'],qr:['qr','QR-код с экрана'],
 pickWindow:['window','Выбрать окно на экране'],windowRegion:['capture-window','Область окна'],windowDense:['capture-window','Область окна в HiDPI'],
 display0:['capture-monitor','Монитор 1'],display1:['capture-monitor','Монитор 2'],
 areaMenu:['down','Другие способы захвата области'],windowMenu:['down','Другие способы захвата окна'],displayMenu:['down','Выбор монитора'],
 reset:['refresh','Сбросить'],specific:['','Способ захвата'],run:['capture','Запустить захват'],cancel:['close','Отменить'],
 dest:['after-capture','Сохранение'],format:['format','Формат файла'],timer:['clock','Задержка'],more:['more','Действия с последним снимком'],
 measure:['tool-line','Линейка на снимке'],edit:['tool-freehand','Разметить снимок'],text:['copy-text','Текст со снимка'],folder:['open-folder','Папка снимков']
});
const canRun=id=>!(id==='repeat'&&!repeatable||['window','windowRegion','windowDense','windowMenu','pickWindow'].includes(id)&&!nativeWindows.length||/^display\d+$/.test(id)&&!nativeScreens[+id.slice(7)]);
function sourceInfo(id){
 if(id==='area')return ['Снимок области','Выделите фрагмент экрана'];
 if(id==='window')return [windowIndex?'Выбранное окно':'Активное окно',nativeWindows[windowIndex]?.title||'Нет доступных окон'];
 return displays[monitor]||displays[0];
}

const press=keys=>`<span class="keys">${keys.split(' ').map(k=>'<kbd>'+esc(k)+'</kbd>').join('')}</span>`;
const icButton=(id,text,cl='',extra={})=>btn(id,text,cl,extra);
Object.assign(parts,{bolt:'M11.5 1.5 3 11h6l-.6 7.5L17 8.5h-6z',history:'M2.5 9a7.5 7.5 0 1 1 2 6M2.5 4v5h5M10 6v4l3.5 2',expand:'M3 7V3h4M13 3h4v4m0 6v4h-4M7 17H3v-4'});
Object.assign(meta,{profile:['bolt','Профиль снимка'],editor:['sliders','Настроить быстрые действия'],previous:['history','Предыдущие снимки'],custom:['settings','Все настройки'],cursor:['tool-cursor','Курсор на снимке'],railGroup:['down','Разделы настроек'],mark:['tool-freehand','Снимок области с разметкой'],plainArea:['region','Снимок области без разметки'],area:['region','Снимок области','Ctrl + PrtScr'],display:['capture-monitor','Монитор под курсором','PrtScr'],mode:['region','Режим области'],dest:['after-capture','После захвата'],fullDisplay:['capture-monitor','Выбор монитора'],measure:['tool-line','Линейка на снимке'],edit:['tool-freehand','Разметить снимок'],openLast:['fit','Посмотреть снимок']});
const presets=[
 {name:'Быстрый',desc:'Сохранить файл и скопировать снимок',mode:'Быстрый снимок',dest:'Файл и буфер',format:'Авто'},
 {name:'С разметкой',desc:'Разметьте область, сохраните PNG и скопируйте',mode:'С разметкой',dest:'Файл и буфер',format:'PNG'},
 {name:'Только буфер',desc:'Скопировать без сохранения файла',mode:'Быстрый снимок',dest:'Только буфер',format:'Авто'},
 {name:'Только файл',desc:'Сохранить PNG и оставить буфер без изменений',mode:'Быстрый снимок',dest:'Только файл',format:'PNG'}
];
function profileName(){return captureProfiles.active()?.title||presets.find(x=>x.mode===opts.mode&&x.dest===opts.dest&&(x.dest==='Только буфер'||x.format===opts.format))?.name||'Свой'}
let includeCursor=false,expandedSettings=false,foldGroup=false,stars=new Set(),pinned=new Set(),chosenFile=1,clip=null;
let files=[];
function header(){
 return `<div class="titlebar">${solo('fold','',{title:'Боковая панель · Ctrl + B'})}<div class="brand">${icon('logo')}<span class="product">ShareY</span><small class="preview-badge">Preview</small></div>
 ${space}<div class="dock-heading"></div>
 ${captureEntry?'':solo('theme','',{ic:'sun'})}<div class="system" role="group" aria-label="Управление окном">${['min','max','close'].map((act,i)=>`<button data-system="${act}" aria-label="${['Свернуть','Развернуть','Скрыть в трей'][i]}" title="${['Свернуть','Развернуть','Скрыть в трей'][i]}">${glyph(act)}</button>`).join('')}</div></div>`
}

function navItem(id,text,attr='',tail=''){
 const [key,label]=meta[id],nm=text||label;
 return `<button data-act="${id}" title="${nm}" aria-label="${nm}" ${attr}>${icon(key)}<span>${nm}</span>${tail}</button>`
}
function navItems(){
 const main=deskPages.nav.list('main'),prefs=deskPages.nav.list('prefs');
 const item=id=>id==='pipette'?navItem(id,'Пипетка',meta.pipette[2]==='Ctrl + I'?'aria-keyshortcuts="Control+I"':'',meta.pipette[2]?'<kbd class="pick-shortcut" aria-hidden="true">'+meta.pipette[2]+'</kbd>':''):
  navItem(id,id==='label'?'Захват':id==='settings'?'Общие':null);
 return `<div class="quicklinks">${main.map(item).join('')}</div>
 <div class="navscroll scroll" ${!expandedSettings?'hidden':''}>${prefs.map(item).join('')}</div>
 <div class="navend">${navItem('folder')}${navItem('custom','Настройки','aria-expanded="'+expandedSettings+'"',glyph('right','sub'))}</div>`
}
function side(){return `<div class="railHost"><div class="nav-top"></div><nav id="rail" class="rail" aria-label="Разделы ShareY">${navItems()}</nav></div>`}
function syncChrome(){
 const total=deskPages?.total()??files.length;
 const item=$('.quicklinks [data-act=gallery]');if(item){item.title='Галерея · '+total;
 if(!$('.quicklinks .badge'))item.insertAdjacentHTML('beforeend','<small class="badge"></small>');
 $('.quicklinks .badge').textContent=total||'';}
 $('.rail').classList.toggle('minimal',layout!=='J'&&!expandedSettings);
 syncRailDetails();
}
function ridges(){
 let s=39112;const rand=()=>((s=Math.imul(1664525,s)+1013904223>>>0)/4294967296);
 const path=(coords,fill,rough,trees=false)=>{
 let pts='';for(let i=1;i<coords.length;i++){
 const [x,y]=coords[i-1],[u,v]=coords[i];let drift=0;
 for(let j=x;j<u;j+=1.4){
 const t=(j-x)/(u-x);
 drift=drift*.78+(rand()-.5)*rough;
 let val=(1-t)*y+t*v+drift;
 pts+=` L${j.toFixed(1)},${val.toFixed(1)}`;
 if(trees&&rand()<.42)pts+=`l.65,-${(1+rand()*5).toFixed(1)} .75,5`;
 }}
 return `<path fill="${fill}" d="M0 240${pts}L420 240Z"/>`;
 };
 const layers=[path([[0,105],[50,91],[76,103],[118,85],[161,118],[185,113],[196,119],[219,110],[231,117],[281,96],[300,103],[338,80],[375,92],[414,76],[420,90]],'#8871b4',2.3),
 path([[0,78],[65,102],[89,96],[150,113],[195,134],[217,125],[235,132],[282,109],[292,112],[305,105],[312,110],[333,100],[384,78],[402,88],[420,81]],'#574890',2),
 path([[0,60],[43,75],[94,104],[114,102],[147,117],[182,129],[212,139],[237,143],[272,145],[298,131],[337,120],[350,114],[373,101],[405,92],[420,80]],'#383773',1.4),
 path([[0,93],[57,104],[85,115],[114,126],[135,133],[163,146],[211,152],[256,156],[291,148],[318,135],[357,128],[370,116],[420,110]],'#242654',1,true)].join('');
 let stars='',ripples='';
 for(let i=0;i<100;i++){stars+=`<circle cx="${(rand()*420).toFixed(1)}" cy="${(rand()*88).toFixed(1)}" r="${(.28+rand()*.68).toFixed(2)}" opacity="${(.3+rand()*.6).toFixed(2)}"/>`}
 for(let i=0;i<130;i++){const d=rand()*86;let x=rand()<.7?235+(rand()-.5)*(d+25):rand()*420;
 ripples+=`<path d="M${x.toFixed(1)} ${(d+157).toFixed(1)}h${(1+rand()*20).toFixed(1)}" stroke="${Math.abs(x-235)<18?'#ffc5bb':'#a696ed'}" opacity="${(rand()*.49).toFixed(2)}" stroke-width=".7"/>`}
 return `<svg aria-hidden="true" viewBox="0 0 420 240" preserveAspectRatio="xMidYMid slice" xmlns="http://www.w3.org/2000/svg"><defs>
 <linearGradient id="sky" x1="0" x2=".05" y1="0" y2=".66"><stop stop-color="#192052"/><stop offset=".34" stop-color="#5c5eae"/><stop offset=".61" stop-color="#a282ce"/><stop offset=".88" stop-color="#fda39c"/><stop offset="1" stop-color="#ffd9a0"/></linearGradient>
 <radialGradient id="aura"><stop stop-color="#ffd9b6" stop-opacity=".95"/><stop offset=".45" stop-color="#ffb4a5" stop-opacity=".53"/><stop offset="1" stop-color="#ffb9a6" stop-opacity="0"/></radialGradient>
 <linearGradient id="water" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#a588c0"/><stop offset=".22" stop-color="#7566af"/><stop offset="1" stop-color="#282b68"/></linearGradient>
 <linearGradient id="sun" x1="0" x2="0" y1="0" y2="1"><stop stop-color="#fffadf"/><stop offset="1" stop-color="#ffe6c0"/></linearGradient>
 <linearGradient id="gleam" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#ffd2ad"/><stop offset="1" stop-color="#ffac95" stop-opacity="0"/></linearGradient>
 </defs><rect width="420" height="240" fill="url(#sky)"/><g fill="white">${stars}</g><circle cx="236" cy="99" r="83" fill="url(#aura)"/><circle cx="236" cy="93" r="23" fill="url(#sun)"/>
 <path d="M91 73q37-3 65 0M40 80q68-3 103 0M285 70q26-4 65-1M280 77q73-4 121-1M143 95q35-3 52 0" fill="#ffdfcf" opacity=".4"/>
 ${layers}<rect x="0" y="156" width="420" height="84" fill="url(#water)"/><path fill="url(#gleam)" opacity=".7" d="M231 156h10l29 84h-62z"/>${ripples}
 ${path([[0,115],[57,148],[93,156],[150,164],[180,178],[68+122,192],[210,199],[235,215],[246,233],[261,239],[277,233],[286,221],[333,189],[363,156],[396,147],[420,132]],'#131939',1.8,true)}
 <path d="M310 35l26-15" stroke="#e5e8ff" stroke-width=".9" opacity=".8"/></svg>`;
}
const graphic=ridges();


function illustrative(){
 return `<span class="art" aria-hidden="true">${graphic}
 <span class="marquee"><i></i><i></i><i></i><i></i><span class="red-mark"><svg viewBox="0 0 100 52"><path d="M5 45 Q25 20 68 16 M49 4 L72 15 55 33" stroke="#ff765c" stroke-width="5" fill="none" stroke-linecap="round" stroke-linejoin="round"/></svg></span><span class="pointer"><svg viewBox="0 0 24 27"><path fill="#fff" stroke="#191c37" stroke-width="1.25" stroke-linejoin="round" d="M2 2L22 16L13 17L8 25Z"/></svg></span></span></span>`
}
function profileLabel(title=profileName()){
 return layout==='M'&&title==='Быстрый'?'Стандартный':title;
}
function profileButton(){
 const hint='Профиль снимка · '+[opts.mode,opts.dest,...(opts.dest==='Только буфер'?[]:[opts.format])].join(' · ');
 return '<button data-act="profile" class="profile" aria-haspopup="menu" aria-expanded="false" aria-label="'+esc(hint)+'" title="'+esc(hint)+'">'+icon('bolt')+'<span class="profile-label">Профиль</span><span class="profile-value">'+esc(profileLabel())+'</span>'+down+'</button>';
}
function titleRow(){
 return `<div class="j-head"><h1>Захват</h1>${space}${btn('timer',opts.timer,'smalltool '+(opts.timer==='Без задержки'?'':'tinted'),{down:true,title:'Задержка для следующего снимка · '+opts.timer})}${profileButton()}</div>`
}
const defaults={J:['ocr','qr','scroll','repeat'],K:['annotate','ocr','qr','scroll','repeat'],L:['annotate','ocr','qr','repeat'],M:['annotate','ocr','qr','repeat']};
const toolbars={J:[...defaults.J],K:[...defaults.K],L:[...defaults.L],M:[...defaults.M]};
const quick=()=>toolbars[layout];
const qnames={annotate:'Разметка',ocr:'Текст с экрана',qr:'QR-код',scroll:'С прокруткой',repeat:'Повторить область',multi:'Несколько областей',windowRegion:'Часть окна',pickWindow:'Выбрать окно'};
function fullQuickBar(){
 return `<div class="j-quick" data-count="${quick().length+1}">${quick().map(id=>btn(id,qnames[id],'quick-'+id,{off:!canRun(id),title:id==='repeat'?repeatable?'Снять ту же область ещё раз':'Сначала сделайте снимок области':meta[id][1]})).join(sep)}${sep}${btn('extra','Ещё','',{down:true,ic:'more'})}</div>`;
}
function triggers(){
 const marked=opts.mode==='С разметкой',several=nativeScreens.length>1,windowOK=canRun('window'),blocked=nativeApp.conflict(1);
 const frameTitle=displays[monitor][0],cursorTarget=several&&!fixedMonitor;
 const monitorCaption=cursorTarget?'Под курсором · '+displayScale[monitor][0]:displays[monitor][1];
 const monitorTitle=cursorTarget?'Снять один монитор под курсором':'Снять '+frameTitle.toLowerCase();
 const windowLabel=sourceInfo('window')[1];

 return `<div class="act-panel">
 ${layout==='M'?'<div class="fit-fold fit-sources"><div class="fold-clip">':''}<div class="j-choices">
 <button class="hero ${marked?'marked':''}" data-act="area" aria-label="Выделить область${marked?' с разметкой':''}" ${nativeApp.aria(0)}>
 ${illustrative()}<span class="j-hero-text"><strong>Снимок области</strong><span>${marked?'Разметка после выделения':deskPages.prefs.regionSettings.space?'Пробел для текста':'Пробел для разметки'}</span></span>
 <span class="start-row"><span class="start">${icon('region')}${'Выделить область'}</span>${nativeApp.shortcut(0)}</span>
 </button>
 <div class="secondary">
 <div class="source"><button data-act="window" class="j-target" ${!windowOK?'disabled':''} aria-label="${windowOK?'Снять окно · ':''}${esc(windowLabel)}" ${!windowIndex&&windowOK?nativeApp.aria(2):''}>${icon('capture-window')}<span class="source-name"><b>${sourceInfo('window')[0]}</b><small class="trim" ${windowOK?'data-window-title':''}>${esc(sourceInfo('window')[1])}</small></span>${windowIndex||!windowOK?'':nativeApp.shortcut(2)}</button>${solo('windowMenu','target-drop',{title:'Выбрать другое окно',off:!windowOK})}</div>
 <div class="source"><button data-act="display" class="j-target" aria-label="${monitorTitle}" ${!blocked&&!fixedMonitor?nativeApp.aria(1):''}>${icon('capture-monitor')}<span class="source-name"><b>${several?frameTitle:'Весь монитор'}</b><small class="trim">${monitorCaption}</small></span>${fixedMonitor?'':nativeApp.shortcut(1)}</button>${several?solo('displayMenu','target-drop',{title:'Выбрать один монитор'}):''}</div></div>
 </div>${layout==='M'?'</div></div>':''}
 <div class="j-output">${['mode','dest','format'].map(id=>{
 const skip=id==='format'&&opts.dest==='Только буфер';
 const label=layout==='M'?({mode:'Режим области',dest:'Сохранение',format:'Формат файла'})[id]:id==='mode'?'При выделении':meta[id][1];
 return `<button data-act="${id}" class="j-pref" ${id==='format'?'aria-controls="export-drawer" aria-expanded="false"':''} ${skip?'disabled':''} title="${skip?'Для буфера файл не создаётся':id==='dest'?esc(cloudUI.hint()?.join(' · ')||label+' · '+opts[id]):label+' · '+opts[id]}"><span class="source-name"><small class="trim">${id==='dest'?esc(cloudUI.summary()):label}</small><b class="trim">${skip?'Без файла':id==='format'?formatCaption():id==='dest'?esc(cloudUI.policy()):opts[id]}</b></span>${down}</button>`;
 }).join(sep)}${layout!=='J'?cursorControl():''}</div>${['L','M'].includes(layout)?'':drawerMarkup}</div>${['L','M'].includes(layout)?lightBelow():quickBar()}`;
}
function recentPanel(){
 const f=last;
 if(!f&&!nativeApp.enabled('ShowRecent'))return `<div class="first-use">${icon('recent')}<span>История выключена. Сохранённые файлы остаются в папке.</span><button class="plain-link" data-pv="library">Настроить</button></div>`;
 if(!f)return `<div class="first-use">${icon('recent')}<span>Здесь появится первый снимок. Его можно будет открыть, разметить или скопировать.</span></div>`;
 if(layout==='K')return compactResult(f);
 const selected=captureLog[0]!==f&&!f.clipOnly,prior=captureRecent().filter(x=>x!==f).slice(0,4),fav=stars.has(f.id);
 return `<section class="j-recent"><div class="j-line"><h2>${selected?'Выбранный снимок':f.clipOnly?'Последний результат':'Последний снимок'}</h2>${f.copied?'<span class="in-clip"><i></i>В буфере</span>':''}${space}${prior.length?btn('previous','Недавние','quiet',{down:true,title:'Посмотреть недавние снимки'}):''}</div>
 <div class="j-result">
 <button class="shot" data-act="view" title="Открыть · ${name(f)}">${imageOf(f)}<span>${glyph('expand')}</span></button>
 <div class="fileinfo"><div class="metaLine"><button data-act="view" title="${name(f)}"><strong class="trim">${name(f)}</strong></button>${space}${f.clipOnly?'':solo('star','fav',{ic:fav?'star-filled':'star',title:fav?'Убрать из избранного':'В избранное'})}${solo('more')}</div>
 <small class="file-props">${esc(f.res)}${f.clipOnly?'　·　Без файла':'　·　'+esc(f.size)}　·　${f.time}</small>
 <div class="file-actions">${f.clipOnly?btn('export','Сохранить PNG')+btn('view','Открыть'):btn('copy','Копировать','copy')+btn('edit','Разметить')+btn('text','Скопировать текст','ocrFile')+btn('reveal','В папке','folderFile')}</div></div>
 </div>
 </section>`
}
function home(){
 const heading=layout==='M'&&!selecting?'<div class="fit-fold fit-heading"><div class="fold-clip">'+titleRow()+'</div></div>':titleRow();
 return `<div class="h-scroll scroll"><div class="j-main">${heading}${triggers()}${selecting||['L','M'].includes(layout)?'':recentPanel()}</div></div>`;
}

let captureLog=[];
function captureRecent(){return clip?[clip,...captureLog]:captureLog}
function allRecent(){return clip?[clip,...files]:files}
const qbtn=(id,root=app)=>all('[data-act="'+id+'"]',root).find(el=>el.offsetWidth>0&&!el.disabled);
function restore(id){(qbtn(id)||qbtn('area'))?.focus({preventScroll:true})}
function refresh(id){render();if(id)restore(id)}
function fileData(s){return 'data:image/svg+xml;charset=utf-8,'+encodeURIComponent(s)}
const illustrationURL=fileData(graphic);
const groupNames={custom:'Все настройки',railGroup:'Настройки'};
const displayScale=[['',0,0]];
const initialBox=[76,38,344,192];
const domains={timer:['Без задержки',...Array.from({length:10},(_,i)=>(i+1)+' с')],mode:['Быстрый снимок','С разметкой'],dest:['Файл и буфер','Только файл','Только буфер'],format:['Авто','PNG','JPEG'],theme:themes.map(t=>t.name),profile:presets.map(x=>x.name),displayMenu:displays.map(x=>x[0]),windowMenu:[]};
const descriptions={profile:presets.map(x=>x.desc),mode:['Отпустите кнопку мыши, чтобы завершить','Добавьте пометки перед сохранением'],format:['PNG с переходом на JPEG по размеру файла','Без потерь для текста и интерфейсов','Сжатие для фотографий'],dest:['Сохранить и скопировать','Сохранить без копирования','Скопировать без создания файла'],displayMenu:displays.map(x=>x[1]),windowMenu:[]};
const shortcuts=['mode','dest','format','timer','windowMenu','displayMenu','editor','profile','extra','previous','more','theme','custom'];
function makePopRow(key,title,sub,chosen,attrs,off=false){
 return `<button class="subitem ${chosen?'tinted':''}" ${attrs} ${off?'disabled':''}>${key} <span class="name-sub"><span>${esc(title)}</span>${sub?'<small>'+esc(sub)+'</small>':''}</span>${space}${chosen?glyph('check'):''}</button>`
}
function profilePreview(idx){
 const pr=idx===null?opts:idx>3?captureProfiles.preview(idx-4):presets[idx];if(!pr)return;
 previewing=idx!==null;
 const marked=pr.mode==='С разметкой';
 const hero=$('.hero');if(!hero)return;
 hero.classList.toggle('marked',marked);
 $('.j-hero-text>span').textContent=marked?'Разметка после выделения':deskPages.prefs.regionSettings.space?'Пробел для текста':'Пробел для разметки';

 all('.j-pref').forEach(b=>{
  const name=b.dataset.act;const off=name==='format'&&pr.dest==='Только буфер';
  b.classList.toggle('suggested',previewing&&(opts[name]!==pr[name]||off!==b.disabled));
  b.querySelector('b').textContent=off?'Без файла':name==='format'?formatCaption(pr.format):name==='dest'?cloudUI.policy(pr[name]):pr[name];
  b.classList.toggle('will-disable',off&&previewing);
  b.classList.toggle('will-enable',!off&&previewing);
 });
}
function preference(k,b){
 const val={profile:captureProfiles.active()?-1:domains.profile.indexOf(profileName()),theme,displayMenu:!fixedMonitor?-1:monitor,windowMenu:windowIndex}[k]??domains[k].indexOf(opts[k]);
 let themeRows=domains[k].map((s,i)=>{
 if(k==='displayMenu'&&!canRun('display'+i))return '';
 const ic={
 theme:k==='theme'?`<i class="swatch" style="background:${themes[i].base};border-color:${themes[i].accent}"></i>`:'',
 displayMenu:`<i class="display-shape d${i}">${i+1}</i>`,profile:icon(['bolt','tool-freehand','copy','save'][i]),windowMenu:icon(i===0?'capture-window':'open')
 }[k]||'';
 let title=k==='profile'?profileLabel(s):s,desc=descriptions[k]?.[i]||'';
 if(k==='dest'&&cloudUI.state().mode&&i!==2){title=cloudUI.policy(s);desc=i?'Не менять буфер':'Скопировать для вставки'}
 if(k==='windowMenu'&&i===0){desc=title;title='Активное окно'}
 if(layout==='M'&&k==='profile')desc=['Сохранить файл и скопировать снимок','Разметить, сохранить в PNG и скопировать','Только скопировать, без файла','Сохранить в PNG, не меняя буфер'][i];
 return makePopRow(ic,title,desc,i===val,`data-opt="${k}" data-id="${i}"`)
 });
 if(k==='displayMenu'){
  const hint=examples()==='unbound'?'Клавиша снимка экрана занята':'Экран, на котором сейчас указатель';
  themeRows.unshift(makePopRow(icon('tool-cursor'),'Под курсором',hint,!fixedMonitor,'data-opt="displayMenu" data-id="-1"')+rule);
 }
 if(k==='windowMenu'&&nativeWindows.length)themeRows.push(rule+
  makePopRow(icon('region'),'Область окна · 1:1','Выделить фрагмент в исходном размере',false,'data-act="windowRegion"')+
  makePopRow(icon('capture-window'),'Область окна · HiDPI','Больше деталей, если окно поддерживает',false,'data-act="windowDense"'));
 const hint=k==='displayMenu'&&fixedMonitor&&examples()!=='unbound'?'<div class="pop-note">Клавиша снимка монитора всегда выбирает экран под курсором.</div>':'';
 menu(b,themeRows.join('')+(k==='profile'?captureProfiles.rows():'')+hint+(k==='dest'?cloudUI.options():''),({displayMenu:'Какой монитор снять',windowMenu:'Какое окно снять',timer:'Задержка захвата',profile:layout==='M'?'Профиль захвата':null})[k]||meta[k][1]);
}
function pickOption(b){
 const k=b.dataset.opt,i=+b.dataset.id;hide(false);
 if(k==='theme'){setView(layout,i);restore(k);return}
 if(k==='profile'){
 const p=presets[i],commit=()=>{captureProfiles.clear();Object.assign(opts,{mode:p.mode,dest:p.dest,format:p.dest==='Только буфер'?opts.format:p.format});refresh(k)};
 if(cloudUI.caution(p.dest,commit))return;
 commit();return;
 }else if(k==='dest'&&cloudUI.caution(domains.dest[i],()=>{opts.dest=domains.dest[i];refresh(k)})){return}
 else if(k==='displayMenu'){fixedMonitor=i!==-1;monitor=i<0?nativeApp.pointerIndex():i}
 else if(k==='windowMenu')windowIndex=i;
 else{
 opts[k]=domains[k][i];

 }
 refresh(k);
}
function listFiles(b){
 const history=captureRecent().filter(x=>x!==last);
 if(!history.length){notify('В истории пока нет других снимков');return}
 const rows=history.slice(0,10).map(f=>makePopRow('<span class="pop-thumb">'+imageOf(f)+'</span>',f.name,f.time+'  ·  '+f.res,false,'data-file="'+f.id+'"')).join('');
 menu(b,rows+(history.length>10?rule+btn('gallery','Вся галерея'):''),'Недавние снимки');
}
function fileMenu(b,point){
 if(!last)return;
 const acts=last.clipOnly?['view','edit','text','saveAs','export']:['view','copy','edit','text','editorNative','path','reveal','openNative'];
 menu(b,acts.map((id,i)=>(i===4?rule:'')+btn(id)).join(''),last.name,point)
}
function customize(b){
 const items=Object.keys(qnames),limit=defaults[layout].length;
 menu(b,items.map(id=>makePopRow(icon(meta[id][0]),qnames[id],'',quick().includes(id),'data-tool="'+id+'"',(!quick().includes(id)&&quick().length===limit)||(quick().includes(id)&&quick().length===1))).join('')+rule+btn('reset','По умолчанию'),'Быстрые действия · '+quick().length+' из '+limit)
}
function extra(b){
 const rest=Object.keys(qnames).filter(id=>!all('[data-act="'+id+'"]',app).some(el=>el.offsetWidth));
 menu(b,rest.map(id=>btn(id,null,'',{off:!canRun(id)})).join('')+rule+btn('openProject')+btn('openPDF')+btn('browser')+btn('classic')+(layout!=='K'?rule+btn('editor','Настроить быстрые действия','',{ic:'sliders'}):''),'Другие способы захвата')
}
function chooseHistory(fileid){
 const f=allRecent().find(x=>x.id===fileid);if(f){last=f;refresh('view')}
}
function preview(){
 const f=last;if(!f)return;
 if(deskPages?.viewer){deskPages.viewer.open(f,allRecent());return}
 dialog(f.name,`<div class="demo-photo">${imageOf(f)}</div><div class="inline pictureActions"><small>${f.res}</small>${space}${btn('copy','Копировать','soft')}${btn('edit','Разметить','soft')}</div>`,'wide')
}
function setDemoClipboard(f){
 if(clip&&clip!==f)clip=null;
 for(const img of allRecent())img.copied=img===f;
 if(last&&last!==f)last.copied=false;
 f.copied=true;
 if(!last||last.clipOnly&&last!==clip)last=f;
}
function copyImage(f){if(f)nativeApp.file('copy',f)}

function freeze(locked){all('#tools select,#tools button').forEach(x=>x.disabled=locked)}


function onProfileHover(e){
 if(layer.dataset.opening||!$('.hero'))return;
 const btn=e.target.closest('[data-opt=profile],[data-slot]');
 if(!btn){if(previewing)profilePreview(null);return}
 profilePreview(btn.dataset.slot!==undefined?+btn.dataset.slot+4:+btn.dataset.id);
 all('[data-opt=profile]').forEach(x=>x.classList.toggle('suggest',x===btn&&!x.classList.contains('tinted')))
}
layer.addEventListener('focusin',onProfileHover);
layer.addEventListener('pointerover',onProfileHover);
layer.addEventListener('pointerleave',()=>{if(previewing){profilePreview(null);all('.suggest').forEach(el=>el.classList.remove('suggest'))}});
function focusExampleHelp(){
 if(deskPages?.away()){deskPages.help();return}
 if(beforeFormat&&!deskPages)stopDrawer(false,false);
 hide(false);
 dialog('ShareY Preview',`<p>${esc(i18n.fill('Выделите область мышью. Для разметки удерживайте {key}. Меню справа от окна и монитора позволяют выбрать другую цель.',{key:i18n.t(deskPages.prefs.regionSettings.space?'Ctrl + пробел':'Пробел')}))}</p><p>Глобальные клавиши можно включить в разделе «Сочетания клавиш». Пока они выключены, Preview не перехватывает клавиши других программ.</p><p><kbd>Ctrl + B</kbd> Боковая панель<br><kbd>Ctrl + K</kbd> Поиск команд<br><kbd>F1</kbd> Подсказка для команды</p><details><summary>Авторы и лицензии</summary><pre>${esc(credit)}</pre></details>`)
}

$('#help').onclick=focusExampleHelp;
function dispatch(id,b,p){
 if(id==='exit'){hide();return}

 if(busy||!id)return;
 if(layer.firstChild){
 const origin=focusBefore;hide();b=qbtn(id)||origin||qbtn('search')
 }
 if(id==='outputScale'){
  if(deskPages.away())deskPages.go('label');
  if(!deskPages.away()&&!beforeFormat)formatSheet(qbtn('format'));
  if(beforeFormat)formatPreview.expand();return;
 }
 if(id==='browser'){browserLink.open();return}
 if(id==='classic'){nativeApp.classic(0);return}
 if(id==='openProject'||id==='openPDF'){nativeApp.send('run',{action:id==='openProject'?1002:115});return}
 if(deskPages?.route(id,b))return;
 if(expandedOver&&(floatingRail()||frameStyle==='bar')&&['quality','format','search'].includes(id)){
  expandedOver=false;setRail();if(id==='quality')b=qbtn('custom');
 }
 if(id==='format'||id==='quality'){if(beforeFormat)stopDrawer();else formatSheet(qbtn(id)||b);return}
 if(beforeFormat&&!['fold','railGroup','custom','label','theme'].includes(id))stopDrawer(false,false);
 if(id==='profile'){b.setAttribute('aria-expanded','true');preference('profile',b);return}
 if(domains[id]){preference(id,b);return}
 if(/^display\d+$/.test(id)||id in qnames||['area','display','display0','display1','window','windowDense'].includes(id)){launch(id,b);return}
 switch(id){
 case 'cursor':includeCursor=!includeCursor;refresh('cursor');break;
 case 'label':if(expandedOver){expandedOver=false;setRail()}break;
 case 'fold':toggleRail();break;
 case 'custom':
 if(floatingRail()&&isSlim()){railSettingsMenu(b);break}
 expandedSettings=!expandedSettings;foldGroup=false;$('.rail').innerHTML=navItems();syncChrome();refocusRail(id);if(expandedSettings)$('.navscroll').scrollTop=0;break;
 case 'railGroup':foldGroup=!foldGroup;$('.rail').innerHTML=navItems();syncChrome();refocusRail(id);break;
 case 'editor':customize(qbtn('editor')||qbtn('extra')||b);break;
 case 'extra':extra(b);break;
 case 'reset':toolbars[layout]=[...defaults[layout]];refresh(layout==='K'?'editor':'extra');break;
 case 'previous':listFiles(b);break;
 case 'view':preview();break;
 case 'more':fileMenu(b,p);break;
 case 'star':if(last){if(stars.has(last.id))stars.delete(last.id);else stars.add(last.id);refresh('star')}break;
 case 'saveAs':nativeApp.file('saveAs',last);break;
 case 'export':nativeApp.file('export',last);break;
 case 'copy':copyImage(last);break;
 case 'measure':if(last&&!last.type)deskPages.viewer.open(last,allRecent(),{edit:true,tool:'measure'});break;
 case 'edit':if(last){if(deskPages?.viewer)deskPages.viewer.open(last,allRecent(),{edit:true});}break;
 case 'text':nativeApp.file('ocr',last);break;
 case 'editorNative':nativeApp.file('editor',last);break;
 case 'openNative':nativeApp.file('open',last);break;

 case 'search':searchCommands();break;
 case 'folder':nativeApp.send('run',{action:104});break;
 case 'reveal':case 'path':nativeApp.file(id,last);break;
 default:notify('Эта команда доступна в классическом окне Preview.')
 }
}

function refocusRail(id){qbtn(id)?.focus({preventScroll:true})}
desk.addEventListener('click',e=>{
 const b=e.target.closest('button');
 if(e.target.matches('.shade')){hide();return}
 if(!b||b.disabled)return;
 const d=b.dataset;
 if(formatPreview.adjust(b)||browserLink.click(b)||captureProfiles.click(d)||deskPages?.action(b,e))return;
 if(d.fmt){changeFormatUI(b);return}
 if(d.opt){pickOption(b);return}
 if(d.file){
  hide(false);
  if(!deskPages?.openFile(+d.file))chooseHistory(+d.file);return
 }
 if(d.tool){
 const id=d.tool;toolbars[layout]=quick().includes(id)?quick().filter(s=>s!==id):[...quick(),id];hide(false);render();customize(qbtn('editor')||qbtn('extra'));layer.querySelector('[data-tool="'+id+'"]:enabled')?.focus({preventScroll:true});return;
 }

 dispatch(d.act,b);
});
app.addEventListener('contextmenu',e=>{
 if(busy||selecting||deskPages?.away()||e.target.closest('.fmt-sheet'))return;
 if(beforeFormat)stopDrawer(false,false);
 if(e.target.closest('.j-result,.k-result')){e.preventDefault();fileMenu(qbtn('more'),{x:e.clientX,y:e.clientY});return}
 if(e.target.closest('.hero,.j-quick')){e.preventDefault();extra(e.target.closest('button')||qbtn('extra'));return}
 const arrow=e.target.closest('.source')?.querySelector('.target-drop:enabled');if(arrow){e.preventDefault();dispatch(arrow.dataset.act,arrow)}
});
let dismissed=null;
document.addEventListener('pointerdown',e=>{
 dismissed=null;
 if(layer.firstChild&&!layer.contains(e.target)&&!e.target.closest('.command-field:has(.quickSearch)')){
  if(e.target.closest('button')===focusBefore)dismissed=focusBefore;
  hide(false);
 }
 if(expandedOver&&!e.target.closest('.railHost,#layer,.titlebar')){expandedOver=false;setRail()}
},true);
document.addEventListener('click',e=>{
 if(dismissed&&e.detail&&e.target.closest('button')===dismissed){e.preventDefault();e.stopPropagation()}
 dismissed=null;
},true);

function cursorControl(){
 return sep+`<button data-act="cursor" class="togglePointer" role="switch" aria-label="Курсор на снимке" aria-checked="${includeCursor}" title="${includeCursor?'Не показывать курсор на снимке':'Показать курсор на снимке'}"><span>Курсор<span class="pointer-suffix"> в кадре</span></span><i></i></button>`;
}
function quickBar(){
 if(layout==='J')return fullQuickBar();
 const list=quick();
 const title={...qnames,annotate:'С разметкой',ocr:'Текст с экрана',qr:'Считать QR',repeat:'Та же область',multi:'Несколько областей'};
 const actions=list.map(id=>btn(id,title[id],'kitem',{off:!canRun(id),title:id==='repeat'&&!repeatable?'Сначала выделите область экрана':meta[id][1]})).join('');
 return `<section class="k-tools"><div class="j-line"><h2>Другие режимы</h2>${space}${btn('editor','Настроить','quiet',{ic:'sliders',title:'Настроить быстрые действия'})}</div><div class="j-quick kbar" data-count="${list.length+1}">${actions}${btn('extra','Ещё','',{down:true,ic:''})}</div></section>`;
}
function compactResult(f){
 const count=captureRecent().filter(x=>x!==f).length;
 return `<section class="k-recent"><div class="j-line"><h2>${f.clipOnly?'Последний результат':f!==captureLog[0]?'Выбранный снимок':'Последний снимок'}</h2>${f.copied?'<span class="in-clip"><i></i>В буфере</span>':''}${space}${count?btn('previous','Недавние','quiet',{down:true}):''}</div>
 <div class="k-result">
 <button data-act="view" class="k-open" title="${name(f)}"><span class="k-image">${imageOf(f)}</span><span class="source-name"><b class="trim">${name(f)}</b>
 <small class="trim">${f.res} <span>·</span> ${f.clipOnly?'Без файла':esc(f.size)} <span>·</span> ${f.time}</small></span></button>
 <div class="k-actions">${f.clipOnly?btn('export','Сохранить PNG','soft')+btn('view','Открыть','soft'):btn('copy','Копировать','soft')+btn('edit','Разметить','soft')+btn('text','Скопировать текст','soft k-aux')+btn('reveal','В папке','soft k-store')}${solo('more','soft')}</div>
 </div></section>`;
}


function launch(id,b){
 if(!canRun(id))return;
 if(id==='pickWindow'){preference('windowMenu',qbtn('windowMenu')||b);return}
 if(id==='annotate'&&opts.mode==='С разметкой'&&b?.closest('.l-bar'))id='plainArea';
 nativeApp.capture(id);
}

// A sidebar command opens the palette. A field in the title bar keeps the
// caret in place and shares the same command matching and keyboard handling.
function searchCommands(previous=null){
 if(busy||selecting)return;
 const field=$('.header-input'),modern=layout==='M';
 if(layer.firstChild){
  if(field?.classList.contains('quickSearch'))field.select();
  return;
 }
 const inLook=lookPanel?.active();
 if(beforeFormat&&!lookPanel)stopDrawer(false,false);
 if(expandedOver){expandedOver=false;setRail()}
 if(field){
  hideContext();notice.hidden=true;
  focusBefore=previous||document.activeElement;
  if(focusBefore===field||focusBefore===document.body)focusBefore=null;
  if(deskPages?.current()==='gallery'){field.value='';deskPages.finderText(field,'label');field.setAttribute('role','combobox');field.setAttribute('aria-autocomplete','list')}
  field.classList.add('quickSearch');field.setAttribute('aria-expanded','true');field.setAttribute('aria-controls','command-list');
  layer.innerHTML='<div id="command-list" class="results command-panel scroll" role="listbox" aria-label="Команды и снимки"></div>';
  if(inLook)$('#command-list').setAttribute('aria-label','Разделы оформления');
  const box=$('#command-list'),r=field.parentNode.getBoundingClientRect(),d=desk.getBoundingClientRect();
  const w=Math.min(desk.clientWidth-16,Math.max(388,r.width/frameRatio));
  box.style.width=w+'px';
  box.style.left=Math.max(8,Math.min(desk.clientWidth-w-8,((r.left+r.right)/2-d.left)/frameRatio-w/2-1))+'px';
  box.style.top=((r.bottom-d.top)/frameRatio+5)+'px';
  field.focus({preventScroll:true});
 }else if(modern){
  hideContext();
  dialog('Поиск команд и снимков',`<label class="command-line">${glyph('search')}<input type="search" class="quickSearch" role="combobox" aria-autocomplete="list" aria-controls="command-list" aria-expanded="true" aria-label="Поиск команд и снимков" placeholder="Поиск команд и снимков" spellcheck="false" autocomplete="off"></label><div class="results scroll" id="command-list" role="listbox" aria-label="Команды и снимки"></div>`,'command-dialog','.quickSearch');
  const close=$('.command-dialog [data-act=exit]');
  close.textContent='Esc';close.setAttribute('aria-label','Закрыть поиск');close.title='Закрыть поиск';
 }else{
  dialog('Команды и снимки','<input type="search" class="quickSearch" aria-label="Поиск команд и снимков" placeholder="Например, область, OCR или имя файла" autocomplete="off"><div class="results scroll"></div>','','.quickSearch');
 }
 const update=()=>{
 const query=$('.quickSearch').value.toLocaleLowerCase('ru').replaceAll('ё','е').trim();
 const ids=inLook?lookPanel.searchIds:['area','window',...targets.display,'annotate','repeat','ocr','qr','multi','scroll','pickWindow','windowRegion','windowDense','openProject','openPDF','browser','outputScale','classic','profile','timer','dest','format','mode',...(layout!=='J'?['cursor']:[]),'editor','fold',...(deskPages?deskPages.commands():['theme']),...(last&&!last.type?['measure']:[]),...(last?.clipOnly?['view','edit','text','saveAs','export']:last?['view','edit','copy','text','reveal']:[])];
 const synonyms={
  measure:'измерить расстояние пиксели длина измерение разметка ruler',classic:'старая версия расширенные настройки инструменты классический редактор',openProject:'редактор проект',openPDF:'пдф рендер',outputScale:'масштаб результата размер увеличить разрешение пиксели фильтр ланцош окно монитор интерполяция',browser:'chrome firefox edge расширение render рендеринг web браузер страница',windowDense:'окно hidpi разрешение четкость',area:'область выделить фрагмент скриншот регион ножницы скрин часть экрана',window:'окно скриншот',display0:'экран дисплей скриншот',display1:'экран дисплей скриншот',
  annotate:'разметка рисовать выделить',repeat:'область повторить',multi:'область области несколько',windowRegion:'окно 1:1 оригинал область',pickWindow:'окно',
  ocr:'ocr распознать скопировать текст',qr:'qr сканировать куар',timer:'таймер сек отложить',dest:'куда сохранить буфер файл',
  mode:'при выделении разметка',fold:'развернуть боковое меню',format:'качество сжатие сжать порог тип png jpeg jpg вес файла размер оптимизация',
  profile:'быстрый буфер',editor:'другие режимы настроить быстрые действия',text:'ocr распознать',theme:'цвет оформление темы',...lookPanel?.synonyms,...deskPages?.synonyms,edit:'разметка рисовать'
 };
 const matched=text=>query.split(/\s+/).every(word=>text.toLocaleLowerCase('ru').replaceAll('ё','е').includes(word));
 searchIdx=0;
 const found=ids.filter(id=>matched([meta[id][1],i18n.t(meta[id][1]),meta[id][2]||'',synonyms[id]||(/^display\d+$/.test(id)?'экран дисплей скриншот':'')].join(' '))&&canRun(id)&&(id!=='format'||opts.dest!=='Только буфер'));
 const suggestions=modern&&!query&&!inLook?(deskPages?.away()?deskPages.suggestions():['area','window','display0','ocr','format']).filter(id=>found.includes(id)):found;
 const items=suggestions.map(id=>btn(id,id==='window'&&windowIndex?'Снять выбранное окно':id==='fold'&&isSlim()?'Развернуть панель':id.startsWith('display')?'Снять монитор '+(Number(id.slice(7))+1):null,'',{key:!!meta[id][2]&&!(id==='window'&&windowIndex)}));
 const box=$('.results');
 if(!inLook&&deskPages?.finder){
  box.innerHTML=deskPages.finder.render(query,items);
 }else{
 const list=(inLook?[]:deskPages?.recent()||allRecent()).filter(f=>matched(f.name)).slice(0,modern&&!query?3:Infinity).map(f=>`<button class="match-file" data-file="${f.id}" title="Выбрать · ${name(f)}"><span class="pop-thumb">${imageOf(f)}</span><span class="trim">${name(f)}</span><small>${f.time}</small></button>`);

 const commands=modern&&items.length?'<div class="result-group" role="presentation">'+(inLook?'Внешний вид':'Команды')+'</div>':'';
 const shots=modern&&list.length?'<div class="result-group" role="presentation">'+(query?'Снимки':'Недавние снимки')+'</div>':'';
 box.innerHTML=commands+items.join('')+(items.length&&list.length?rule:'')+shots+list.join('')||'<p role="status">Ничего не найдено</p>';
 }
 if(modern){
  const input=$('.quickSearch');
  input.removeAttribute('aria-activedescendant');
  all('button',box).forEach((b,i)=>{
   b.removeAttribute('title');b.id='suggest-'+i;b.tabIndex=-1;b.setAttribute('role','option');b.setAttribute('aria-selected',String(i===0));
   if(!i)input.setAttribute('aria-activedescendant',b.id);
  });
 }
 box.querySelector('button')?.classList.add('tinted');box.scrollTop=0;
 };
 update();$('.quickSearch').oninput=update;
 if(modern){
  $('.results').onpointermove=e=>{
   const hit=e.target.closest('button');
   if(!hit||e.pointerType==='touch'||!(e.movementX||e.movementY))return;
   const entries=all('.results button',layer);
   if(entries[searchIdx]!==hit)selectResult(entries,entries.indexOf(hit),false);
  };
 }
}
function selectResult(items,index,reveal=true){
 if(!items[index])return;
 searchIdx=index;
 items.forEach((a,i)=>{
  a.classList.toggle('tinted',i===searchIdx);
  if(a.id)a.setAttribute('aria-selected',String(i===searchIdx));
 });
 const selected=items[searchIdx];
 if(selected.id)$('.quickSearch').setAttribute('aria-activedescendant',selected.id);
 if(reveal)selected.scrollIntoView({block:'nearest'});
}
app.addEventListener('focusin',e=>{
 if(e.target.matches('.header-input:not(.quickSearch)')&&deskPages?.current()!=='gallery')searchCommands(e.relatedTarget);
});
app.addEventListener('click',e=>{
 if(e.target.matches('.header-input:not(.quickSearch)')&&deskPages?.current()!=='gallery')searchCommands();
});
app.addEventListener('input',e=>{
 if(e.target.matches('.header-input:not(.quickSearch)')){
  if(deskPages?.current()==='gallery')deskPages.get('gallery').searchText(e.target.value);else searchCommands();
 }
});

document.addEventListener('keydown',e=>{
 const k=e.key,b=e.target;
 if(deskPages&&layer.firstChild&&deskPages.layerKeys(e)){if(!e.target.matches('select'))e.preventDefault();return}
 const step=(items,n)=>items[(n+items.length)%items.length]?.focus();
 if(busy)return;
 if(deskPages&&!layer.firstChild&&deskPages.keys(e))return;
 if(beforeFormat&&!deskPages?.away()&&!layer.firstChild&&(k==='Escape'||b.closest('.fmt-sheet'))){fmtKeys(e);return}
 if(layer.firstChild){
 if($('#command-list')){
  if(k==='Tab'&&$('.command-panel')){hide(false);return}
  if(e.ctrlKey&&e.code==='KeyK'){e.preventDefault();$('.quickSearch').select();return}
  if(e.ctrlKey&&e.code==='KeyB'){e.preventDefault();hide();toggleRail();return}
 }
 if(k==='Escape'){hide();e.preventDefault();return}
 if(k==='Tab'){
  const items=all('button:enabled,input,select,summary',layer).filter(n=>n.offsetWidth&&n.tabIndex!==-1);
  e.preventDefault();step(items,items.indexOf(b)+(e.shiftKey?-1:1));return
 }
 const dn=k==='ArrowDown',up=k==='ArrowUp';
 if(b.matches('.quickSearch')&&(dn||up||k==='Enter')){
  e.preventDefault();const items=all('.results button',layer);if(!items.length)return;
  if(k==='Enter'){if(!e.isComposing)items[searchIdx].click();return}
  selectResult(items,(searchIdx+items.length+(dn?1:-1))%items.length);return
 }
 if((up||dn||k==='Home'||k==='End')&&b.closest('.pop,.results')){
  e.preventDefault();const items=all('button:enabled',b.closest('.pop,.results'));step(items,k==='Home'?0:k==='End'?items.length-1:items.indexOf(b)+(up?-1:1));return
 }
 return
 }

 if(k==='Escape'&&expandedSettings&&floatingRail()&&!isSlim()){dispatch('custom',qbtn('custom'));e.preventDefault();return}
 if(k==='Escape'&&expandedOver){expandedOver=false;setRail();refocusRail('fold');e.preventDefault();return}
 if(e.ctrlKey&&!e.altKey&&!e.shiftKey&&e.code==='KeyB'){if(!e.repeat)toggleRail();e.preventDefault();return}
 if(e.ctrlKey&&!e.altKey&&!e.shiftKey&&e.code==='KeyK'){searchCommands();e.preventDefault();return}
 if(b.matches('input,select'))return;
 if((e.shiftKey&&k==='F10'||k==='ContextMenu'||e.altKey&&k==='ArrowDown')){
  const opener=b.closest('.source')?.querySelector('.target-drop:enabled')||(b.closest('.j-result,.k-result')?qbtn('more'):b.matches('.j-pref,.profile')?b:null);
  if(opener){e.preventDefault();dispatch(opener.dataset.act,opener);return}
 }
 if(['ArrowUp','ArrowDown','ArrowLeft','ArrowRight'].includes(k)){
 const match=['.hero,.j-target','.rail button','.j-quick button','.j-pref,.togglePointer','.file-actions button,.k-actions button'].find(sel=>b.matches(sel));if(!match)return;
 e.preventDefault();const items=all(match).filter(n=>!n.disabled&&n.offsetWidth);step(items,items.indexOf(b)+(['ArrowUp','ArrowLeft'].includes(k)?-1:1));
 }
});


const grip=$('#grip');
grip.addEventListener('pointerdown',e=>{
 if(e.button!==0)return;
 e.preventDefault();grip.setPointerCapture(e.pointerId);hide(false);
 drag={x:e.clientX,y:e.clientY,w:desk.offsetWidth,h:desk.offsetHeight,scale:frameRatio};
});
grip.addEventListener('pointermove',e=>{
 if(!drag)return;
 const fitDim=(v,min,max)=>Math.round(Math.min(max,Math.max(min,v)));
 manualWidth=fitDim(drag.w+2*(e.clientX-drag.x)/drag.scale,Math.min(430,$('#work').clientWidth),Math.max(drag.w,$('#work').clientWidth));
 manualHeight=fitDim(drag.h+2*(e.clientY-drag.y)/drag.scale,Math.min(420,$('#work').clientHeight),Math.max(drag.h,$('#work').clientHeight));
 $('#viewport').value='0';fit();
});
grip.addEventListener('lostpointercapture',()=>drag=null);
grip.addEventListener('dblclick',()=>{manualWidth=manualHeight=0;$('#viewport').value='0';fit()});


/*EXTRAS*/
/*CAPTURE_APPEARANCE*/
nativeApp.start();
