
const drawerMarkup='<div class="inline-drawer" id="export-drawer" aria-hidden="true" inert><div class="drawer-clip"></div></div>';
function lightCommands(){
 const names={...qnames,annotate:'С разметкой',ocr:'Текст с экрана',qr:'Считать QR',repeat:'Та же область'};
 const plain=layout==='M'&&opts.mode==='С разметкой';
 const full={annotate:plain?'Снять без разметки':'Снять с разметкой',ocr:'Распознать текст',qr:'Считать QR-код',repeat:'Повторить область'};
 if(plain)names.annotate='Без разметки';
 const items=quick().map(id=>{
  const text=layout==='M'&&full[id]?full[id]:names[id];
  const button=btn(id,text,'',{off:!canRun(id),title:text,ic:plain&&id==='annotate'?'region':undefined});
  if(text===names[id])return button;
  return button.replace('<span>'+text+'</span>','<span class="roomy">'+text+'</span><span class="tight">'+names[id]+'</span>');
 });
 return `<div class="l-tools"><div class="j-quick l-bar" role="group" aria-label="Дополнительные способы захвата" data-count="${items.length+1}">${items.join('')}${btn('extra','Ещё','',{down:true,ic:''})}</div></div>`;
}
function lightHistory(){
 const f=last;if(!f)return recentPanel();
 const label=f.clipOnly?'Последний результат':f!==captureLog[0]?'Выбранный снимок':'Последний снимок';
 const count=captureRecent().filter(x=>x!==f).length;
 return `<section class="l-files"><header><h2>${label}</h2>${f.copied?'<span class="in-clip"><i></i>В буфере</span>':''}${space}${count?btn('previous','Недавние','quiet',{down:true,ic:''}):''}</header>
 <div class="k-result l-file">
 <button data-act="view" class="k-open" title="${name(f)}"><span class="k-image">${imageOf(f)}</span><span class="source-name"><b class="trim">${name(f)}</b>
 <small class="trim">${f.res} <span>·</span> ${f.clipOnly?'Без файла':esc(f.size)} <span>·</span> ${f.time}</small></span></button>
 <div class="k-actions l-actions">${f.clipOnly?btn('saveAs','Сохранить как…','soft')+btn('edit','Разметить','soft'):btn('copy','Копировать','soft')+btn('edit','Разметить','soft')}${solo('more','soft')}</div>
 </div></section>`
}
function lightBelow(){
 return `<div class="l-below">${drawerMarkup}<div class="l-normal">${lightCommands()}${lightHistory()}</div></div>`;
}
