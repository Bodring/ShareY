
// Same numeric ranges and native sample as Windows Format and Quality.
const exportDefaults=()=>({png:1,jpeg:92,limit:2048,scale:100,filter:0,all:false});
let tuning=exportDefaults(),beforeFormat=null;
const ruNum=(value,digits=0)=>value.toLocaleString('ru-RU',{maximumFractionDigits:digits,minimumFractionDigits:digits});
const formatCaption=(fmt=opts.format)=>layout==='M'&&fmt==='Авто'?'Авто · PNG / JPEG':fmt==='PNG'?'PNG · сжатие '+tuning.png:fmt==='JPEG'?'JPEG · '+tuning.jpeg+'%':'Авто · '+ruNum(tuning.limit)+' КБ';
function nativePreview(fmt=opts.format){
 const png=encoding.png[tuning.png],jpg=fmt==='JPEG'||fmt==='Авто'&&png>tuning.limit*1000;
 return {jpg,bytes:jpg?encoding.jpeg[tuning.jpeg]:png,src:encoding.urls[jpg?tuning.jpeg:0]};
}
function sliderRow(key,title,sub,min,max){
 return `<section class="encode-line" data-level="${key}"><div class="encode-top"><label for="${key}-range">${title}</label>${space}
 <div class="encode-value"><input class="n-value" id="${key}-val" type="number" inputmode="numeric" aria-label="${title}, ввести число" min="${min}" max="${max}" step="1" data-key="${key}">${key==='jpeg'?'<span>%</span>':''}</div></div>
 <div class="meter"><canvas aria-hidden="true"></canvas><input type="range" min="${min}" max="${max}" id="${key}-range" data-key="${key}" step="1" aria-describedby="${key}-note"></div>
 <small id="${key}-note">${sub.split('|').map(t=>'<span>'+t+'</span>').join('')}</small></section>`
}
function formatSheet(origin){
 if(!origin||!$('.drawer-clip'))return;
 beforeFormat={value:opts.format,params:{...tuning},preview:null,origin};
 origin.setAttribute('aria-expanded','true');notice.hidden=true;
 $('.drawer-clip').innerHTML=`<section class="fmt-sheet" role="region" aria-labelledby="fmt-title">

 <div class="encode-cols"><div class="encode-options"><h2 id="fmt-title">Формат и качество</h2><div class="encoding-types" role="group" aria-label="Формат файла">${domains.format.map((value,i)=>`<button data-fmt="choose" data-id="${i}" >${value}</button>`).join('')}</div>
 ${opts.dest==='Только буфер'?'<small class="skip-note">Параметры пригодятся при следующем сохранении в файл.</small>':''}
 <div class="encode-top limit-line"><label for="limit-val">JPEG, если PNG больше</label><div class="encode-value"><input type="number" inputmode="numeric" id="limit-val" class="n-value" min="1" max="100000" step="1" data-key="limit"><span>КБ</span></div></div>
 ${sliderRow('png','Сжатие PNG','0 · быстрее|9 · сильнее, без потерь',0,9)}
 ${sliderRow('jpeg','Качество JPEG','Меньше файл|Больше деталей',1,100)}
 </div><div class="encode-picture"><span class="size-label"><small id="preview-caption">Пример · 336 × 144</small><b aria-live="polite" id="sample-bytes"></b></span> <div id="pair"><div class="compare-frame"><img src="${encoding.urls[0]}" alt="Оригинал" draggable="false"><img alt="После сжатия" draggable="false" class="processed"><i></i><span>Оригинал</span><span id="after-caption"></span><input type="range" min="0" max="100" value="50" aria-label="Сравнить изображение до и после" title="Потяните разделитель и сравните детали"></div></div>
<small class="encode-comment"></small></div></div>
 ${formatPreview.output()}
 <div class="encode-foot"><button data-fmt="reset" class="quiet">${icon('refresh')}По умолчанию</button>${space}<button data-fmt="cancel">Отмена</button><button class="primary" data-fmt="apply">Готово</button></div></section>`;
 setupMeters();formatPreview.mount();syncFormat();startDrawer();
}
function syncFormat(){
 const sheet=$('.fmt-sheet');if(!sheet)return;
 const current=opts.format;sheet.classList.toggle('is-auto',current==='Авто');
 all('[data-fmt=choose]').forEach(c=>c.setAttribute('aria-pressed',String(domains.format[c.dataset.id]===current)));
 $('.limit-line').hidden=current!=='Авто';$('[data-level=png]').hidden=current==='JPEG';$('[data-level=jpeg]').hidden=current==='PNG';
 for(const node of all('[data-key]',sheet)){
  const value=tuning[node.dataset.key];
  if(node.type==='range'||node!==document.activeElement)node.value=value;
  if(node.type==='range'){
   updateMeter(node);
   node.setAttribute('aria-valuetext',value+(node.dataset.key==='jpeg'?' процентов':' из 9'));
  }
 }
 const actual=nativePreview(),m=beforeFormat.preview&&current==='Авто'?nativePreview(beforeFormat.preview):actual;
 const fmt=m.jpg?'JPEG':'PNG';
 const cap=m.jpg?'JPEG · '+tuning.jpeg+'%':'PNG · '+tuning.png;
 $('#sample-bytes').textContent=fmt+' · ≈ '+ruNum(m.bytes/1000*(tuning.scale/100)**2,1)+' КБ';
 $('#after-caption').textContent=layout==='M'?'Результат':cap;
 $('#preview-caption').textContent=layout!=='M'&&m.jpg!==actual.jpg?'Проба '+fmt+' · авто '+(actual.jpg?'JPEG':'PNG'):'Пример · 336 × 144';
 formatPreview.note(m.jpg);
 const pic=$('.processed');if(pic.getAttribute('src')!==m.src)pic.src=m.src;
 formatPreview.sync();
 const out=$('.j-pref[data-act=format]');
 if(out&&!out.disabled){out.querySelector('b').textContent=formatCaption();out.setAttribute('aria-label','Формат и качество · '+formatCaption())}
 if($('.profile-value'))$('.profile-value').textContent=profileLabel();
}
function getFmtNumber(input){return Math.min(Number(input.max),Math.max(Number(input.min),Math.round(Number(input.value))))}
function finishNumber(input){
 const k=input.dataset.key;
 if(input.value!==''){if(getFmtNumber(input)!==tuning[k])beforeFormat.preview=['jpeg','png'].includes(k)?k.toUpperCase():null;tuning[k]=getFmtNumber(input);}
 input.value=tuning[k];input.removeAttribute('aria-invalid');syncFormat();
}
function saveOrRevertFormat(revert){
 if(!beforeFormat)return;
 if(revert){opts.format=beforeFormat.value;tuning=beforeFormat.params}
 else if(document.activeElement?.matches('.fmt-sheet .n-value'))finishNumber(document.activeElement);
 formatPreview.stop();beforeFormat=null;
 if(!revert)nativeApp.persist();
 const out=$('.j-pref[data-act=format]');if(out&&!out.disabled){
  out.querySelector('b').textContent=formatCaption();out.setAttribute('aria-label','Формат и качество · '+formatCaption());
 }
 if($('.profile-value'))$('.profile-value').textContent=profileLabel();

}
function changeFormatUI(b){
 switch(b.dataset.fmt){
  case 'choose':opts.format=domains.format[+b.dataset.id];break;
  case 'reset':$('#scale-settings').open=false;tuning=exportDefaults();opts.format='Авто';break;
  case 'cancel':stopDrawer(true);return;
  case 'apply':stopDrawer();return;
 }
 beforeFormat.preview=null;syncFormat();drawerScroll(true);
}
function fmtKeys(e){
 const k=e.key,el=e.target;
 if(k==='Escape'){e.preventDefault();stopDrawer(true);return}
 if(el.matches('.encoding-types button')&&['ArrowRight','ArrowLeft','Home','End'].includes(k)){
  const i=k==='Home'?0:k==='End'?2:(+el.dataset.id+(k==='ArrowRight'?1:2))%3;
  const n=$('.encoding-types [data-id="'+i+'"]');e.preventDefault();n.focus();changeFormatUI(n);return
 }
 if(el.matches('input')&&k==='Enter'){e.preventDefault();stopDrawer();return}
}
app.addEventListener('input',e=>{
 const n=e.target;if(!beforeFormat||!n.closest('.fmt-sheet'))return;
 if(n.closest('.compare-frame')){n.parentNode.style.setProperty('--split',n.value+'%');return}
 if(!n.dataset.key)return;
 beforeFormat.preview=['jpeg','png'].includes(n.dataset.key)?n.dataset.key.toUpperCase():null;
 if(n.value===''||!n.validity.valid){n.setAttribute('aria-invalid','true');return}
 n.removeAttribute('aria-invalid');tuning[n.dataset.key]=getFmtNumber(n);syncFormat();
});
app.addEventListener('focusout',e=>{if(beforeFormat&&e.target.matches('.fmt-sheet .n-value'))finishNumber(e.target)});
app.addEventListener('focusin',e=>{if(e.target.matches('.fmt-sheet .n-value'))e.target.select()});
