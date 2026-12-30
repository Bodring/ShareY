// A command, independent of the current workspace. Never navigate or change
// selection while the user is choosing a color.
deskPages.picker=(()=>{
 meta.pipette[2]='Ctrl + I';
 const formats=['HEX','RGB','HSL'];
 const state={format:'HEX',history:[],keep:false,copied:null};
 let session=null,pointer=null,undo=null,undoTimer,selected=null;
 const active=()=>!!session;
 const clamp=(n,min,max)=>Math.max(min,Math.min(max,n));
 const hex=arr=>'#'+Array.from(arr,n=>n.toString(16).padStart(2,'0')).join('').toUpperCase();
 const rgb=code=>code.slice(1).match(/../g).map(str=>parseInt(str,16));
 function hsl(arr){
  const [r,g,b]=arr.map(n=>n/255),lo=Math.min(r,g,b),hi=Math.max(r,g,b),diff=hi-lo,l=(hi+lo)/2;
  const h=diff===0?0:hi===r?((g-b)/diff+6)%6:hi===g?(b-r)/diff+2:(r-g)/diff+4;
  const s=diff?diff/(1-Math.abs(2*l-1)):0;
  return [Math.round(h*60)%360,Math.round(s*100),Math.round(l*100)];
 }
 function codes(value){
  const arr=rgb(value),[h,s,l]=hsl(arr);
  return {HEX:value,RGB:'rgb('+arr.join(', ')+')',HSL:'hsl('+h+', '+s+'%, '+l+'%)'};
 }
 function luminance(value){
  const [r,g,b]=rgb(value).map(v=>v/255).map(t=>t<=.04045?t/12.92:((t+.055)/1.055)**2.4);
  return r*.2126+g*.7152+b*.0722;
 }

 function historyPanel(){
  const colors=state.history;
  if(!colors.length)return `<div class="pick-history"><div class="history-title">Последние цвета${undo?'<button data-pip="restore" class="plain-link">'+icon('undo')+'Вернуть цвета</button>':''}</div><p>Здесь появятся восемь последних цветов, выбранных пипеткой в Preview.</p></div>`;
  const first=colors.includes(selected)?selected:colors[0],contrast=luminance(first)+.05;
  const ratio=v=>v.toFixed(1).replace('.',',')+'∶1';
  return `<div class="pick-history">
    <div class="history-title">Последние цвета<button class="plain-link" data-pip="clear">Очистить</button></div>
    <div class="pick-swatches">${colors.map(c=>`<button class="tone-chip" data-tint="${c}" aria-pressed="${c===first}" aria-label="Скопировать ${codes(c)[state.format]}" title="Скопировать ${codes(c)[state.format]}"><i style="background:${c}"></i><span>${c}</span></button>`).join('')}</div>
    <details class="pick-details"><summary><span>Коды и контраст</span><i style="background:${first}"></i>${first}${down}</summary>
     <div class="color-main"><div class="ink-preview" style="background:${first};--contrast-label:${contrast/.05>=1.05/contrast?'#000':'#fff'}">
     <div><span>Aa</span><small>${ratio(contrast/.05)}</small></div><div><span>Aa</span><small>${ratio(1.05/contrast)}</small></div></div>
     <div class="color-codes">${formats.map(f=>`<button data-color-copy="${f}" aria-label="Скопировать ${f} ${codes(first)[f]}"><span class="code-key">${f}</span><span class="code-string">${codes(first)[f]}</span>${icon('copy')}</button>`).join('')}</div>
     </div>
    </details>
   </div>`;
 }
 function paintHistory(focus=''){
  const host=$('.config-page .pick-history');if(!host)return;
  const open=host.querySelector('details')?.open;
  host.outerHTML=historyPanel();
  const details=$('.pick-details');if(open&&details)details.open=true;
  if(focus)$(focus)?.focus({preventScroll:true});
 }
 function copy(color,format=state.format){
  state.copied=codes(color)[format];
  nativeApp.send('text',{text:state.copied});notify(state.copied);
  const sample=document.createElement('i');
  sample.className='pick-swatch';sample.style.backgroundColor=color;sample.setAttribute('aria-hidden','true');notice.prepend(sample);
 }
 function remember(color){
  clearTimeout(undoTimer);undo=null;
  selected=color;state.history=[color,...state.history.filter(c=>c!==color)].slice(0,8);
  paintHistory();state.copied=codes(color)[state.format];notify('Скопировано · '+state.copied);
 }
 function load(colors){
  const next=colors.filter(c=>/^#[0-9a-f]{6}$/i.test(c)).slice(0,8);
  if(next.join(',')===state.history.join(','))return;
  clearTimeout(undoTimer);undo=null;state.history=next;selected=next[0]||null;paintHistory();
 }
 function action(b){
  const d=b.dataset;
  if(d.pip==='keep'){state.keep=!state.keep;b.setAttribute('aria-checked',String(state.keep));nativeApp.persist();return true}
  if(d.colorCopy&&state.history.length)copy(selected||state.history[0],d.colorCopy);
  else if(d.tint){selected=d.tint;paintHistory('[data-tint="'+selected+'"]');copy(selected)}
  else if(d.pip==='clear'){
   undo=state.history;state.history=[];paintHistory('[data-pip=restore]');
   clearTimeout(undoTimer);undoTimer=setTimeout(()=>{undo=null;paintHistory()},12000);
  }else if(d.pip==='restore'&&undo){
   state.history=undo;undo=null;clearTimeout(undoTimer);paintHistory('[data-pip=clear]');
  }else return false;
  if(d.pip){selected=state.history[0]||null;nativeApp.send('colors',{write:1,colors:state.history.join(',')})}
  return true;
 }
 function start(){nativeApp.send('run',{action:103})}
 return {start,load,active,action,state,codes,formats,historyPanel,remember};
})();
