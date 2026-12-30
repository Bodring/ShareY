 let draftAfter=null,holdKey=false;
 function compare(on){
  if(on){
   if(draftAfter||!deskPages.paused())return;
   draftAfter=state;state=prior;
  }else{
   if(!draftAfter)return;
   state=draftAfter;draftAfter=null;
  }
  setVars();appearance();applyWindowOptions();syncFrameChrome();
  const button=$('[data-look=before]');
  if(button)button.setAttribute('aria-pressed',on);
 }
 const release=()=>{holdKey=false;compare(false)};
 document.addEventListener('pointerdown',e=>{
  const b=e.target.closest('[data-look=before]');
  if(!b||e.button!==0)return;
  b.focus({preventScroll:true});b.setPointerCapture(e.pointerId);compare(true);
 });
 document.addEventListener('lostpointercapture',release);
 document.addEventListener('pointerup',release);
 document.addEventListener('pointercancel',release);
 window.addEventListener('blur',release);
 document.addEventListener('keyup',e=>{
  if(e.key===' '&&holdKey){e.preventDefault();release()}
 });
 function previewKeys(e){
  const k=e.key;
  if(k==='Escape'){e.preventDefault();release();deskPages.preview(false);return true}
  if(k==='Tab'){
   e.preventDefault();release();
   const choices=all('.look-live button');
   const n=choices.indexOf(document.activeElement)+(e.shiftKey?-1:1);
   choices[(n+choices.length)%choices.length]?.focus();return true;
  }
  if(k===' '&&e.target.closest('[data-look=before]')){
   e.preventDefault();holdKey=true;compare(true);return true;
  }
  if(['Enter',' '].includes(k)&&e.target.closest('.look-live button'))return true;
  e.preventDefault();return true;
 }
 function layerKeys(e){
  if(e.key==='Enter'&&e.target.matches('input.own-title,input[data-hex]')){
   $('.page-dialog-acts .primary')?.click();return true;
  }
  return optionLayerKeys(e);
 }
 function close(commit,target){
  if(!prior)return;
  release();
  if(deskPages.paused())deskPages.preview(false);
  const error=commit?save():'';
  if(error){notify(error);return}
  if(!commit){state=prior;switchSide(state.scheme);apply()}
  prior=null;syncZoom(commit?'save':'cancel');
  deskPages.go(target||deskPages.previous()||'label',{force:true,remember:false});
 }
 function action(b,e){
  const d=b.dataset,prop=Object.keys(map).find(k=>k in d);
  if(prop){
   if(prop==='scheme')switchSide(d.scheme);
   else{
    if(prop==='palette'){state.paper='';state.ink=''}
    if(prop==='accent')state.custom='';
    state[map[prop]]=prop==='palette'?+d[prop]:d[prop];
    if(prop==='palette')link();
    if(prop==='accent'&&state.linked){state.other.accent=state.accent;state.other.custom=''}
   }
   apply();return true;
  }
  if(colorAction(d)||optionAction(d,b,e))return true;
  if(!d.look)return false;
  if(layer.contains(b))hide(false);
  if(d.look==='reset'){
   state={...structuredClone(defaults),language:state.language,library:state.library};
   showAll=false;paintColors(true);apply();$('[data-shell=inset]').focus();
  }else if(d.look==='preview'||d.look==='back'){release();deskPages.preview(d.look==='preview')}
  else if(d.look==='save'||d.look==='cancel')close(d.look==='save',d.next);
  return true;
 }
