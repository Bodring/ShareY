
// Expands inside the capture surface. The rest of the desktop remains reachable.
let drawerFrame=0,formObserver=null,drawerUnmount=0;
// Allocate space to complete rows. The title or sources retract only when needed.
// Inner content keeps its natural dimensions while its outer grid animates.
function fitFormatParts(open,scroller,content){
 const heading=$('.fit-heading'),sources=$('.fit-sources');
 if(!heading||!sources)return null;
 const natural=el=>el.firstElementChild.firstElementChild.offsetHeight;
 const headH=heading.querySelector('.j-head')?natural(heading)+parseFloat(getComputedStyle($('.j-head')).marginBottom):0;
 const cardsH=natural(sources),controlsH=$('.j-output').offsetHeight+2;
 const pad=parseFloat(getComputedStyle($('.j-main')).paddingTop);
 const actionBottom=($('[data-fmt=apply]').getBoundingClientRect().bottom-content.getBoundingClientRect().top)/frameRatio;
 const room=scroller.clientHeight-controlsH-actionBottom-24;
 const shrinkSources=open&&room<cardsH;
 const shrinkTitle=open&&room<(shrinkSources?0:cardsH)+headH;
 for(const [el,shrink] of [[heading,shrinkTitle],[sources,shrinkSources]]){
  el.inert=shrink;
  el.classList.toggle('retract',shrink);
 }
 const bar=pad+(shrinkTitle?0:headH)+(shrinkSources?0:cardsH);
 return {bar,bottom:bar+controlsH+actionBottom};
}
function drawerScroll(open,animate=true){
 const scroller=$('.h-scroll'),box=$('#export-drawer'),content=$('.fmt-sheet');
 if(!box||!scroller||!content)return;
 cancelAnimationFrame(drawerFrame);
 const start=scroller.scrollTop;
 const r=scroller.getBoundingClientRect(),anchor=$('.j-output [data-act=format]').getBoundingClientRect();
 const y=(box.getBoundingClientRect().top-r.top)/frameRatio+start;
 const barTop=(anchor.top-r.top)/frameRatio+start;
 const fit=fitFormatParts(open,scroller,content);
 const saved=Number(box.dataset.return||0);
 const target=fit?Math.min(fit.bar-8,Math.max(saved,fit.bottom+14-scroller.clientHeight)):Math.min(barTop-8,Math.max(start,y+content.offsetHeight+14-scroller.clientHeight));
 const end=Math.max(0,open?target:saved);
 const t0=performance.now(),dur=reduceMotion.matches||!animate?0:open?244:178;
 function step(now){
  if(!box.isConnected)return;
  const p=dur?clamp01((now-t0)/dur):1;
  const eased=1-Math.pow(1-p,3);
  scroller.scrollTop=start+(end-start)*eased;
  if(p<1)drawerFrame=requestAnimationFrame(step);
 }
 if(Math.abs(start-end)>1)step(t0);
}
function startDrawer(){
 const box=$('#export-drawer'),origin=beforeFormat.origin;
 clearTimeout(drawerUnmount);formObserver?.disconnect();
 box.dataset.return=$('.h-scroll').scrollTop;
 if($('.l-normal'))$('.l-normal').inert=true;
 box.inert=false;box.setAttribute('aria-hidden','false');
 const out=$('[data-act=format].j-pref');
 if(out)out.setAttribute('aria-expanded','true');
 box.offsetHeight;
 box.classList.add('unfold');
 drawerScroll(true);
 const sheet=$('.fmt-sheet'),viewport=$('.h-scroll');let w=sheet.clientWidth,h=sheet.clientHeight,vw=viewport.clientWidth,vh=viewport.clientHeight;
 formObserver=new ResizeObserver(()=>{
  if(!box.classList.contains('unfold')||!beforeFormat)return;
  if(w===sheet.clientWidth&&h===sheet.clientHeight&&vw===viewport.clientWidth&&vh===viewport.clientHeight)return;
  w=sheet.clientWidth;h=sheet.clientHeight;vw=viewport.clientWidth;vh=viewport.clientHeight;
  all('.meter input',sheet).forEach(updateMeter);
  drawerScroll(true);
 });
 formObserver.observe(sheet);formObserver.observe(viewport);
 $('.encoding-types [aria-pressed=true]').focus({preventScroll:true});
}
function stopDrawer(undo=false,focus=true){
 if(!beforeFormat)return;
 const box=$('#export-drawer'),origin=beforeFormat.origin,returnPage=beforeFormat.returnPage;
 saveOrRevertFormat(undo);
 formObserver?.disconnect();formObserver=null;
 origin?.setAttribute('aria-expanded','false');
 $('[data-act=format].j-pref')?.setAttribute('aria-expanded','false');
 if(focus&&origin?.isConnected)origin.focus({preventScroll:true});
 if(!box)return;
 if($('.l-normal'))$('.l-normal').inert=false;
 box.inert=true;box.setAttribute('aria-hidden','true');box.classList.remove('unfold');
 drawerScroll(false);
 clearTimeout(drawerUnmount);
 const empty=()=>{if(!box.classList.contains('unfold'))box.firstElementChild?.replaceChildren()};
 if(reduceMotion.matches)empty();else drawerUnmount=setTimeout(empty,222);
 if(focus&&returnPage&&deskPages?.current()==='label'){
  deskPages.go(returnPage,{focus:false});
  $('.config-nav[data-page=quality]')?.focus({preventScroll:true});
 }
}
app.addEventListener('wheel',e=>{if(!e.target.closest('.meter'))cancelAnimationFrame(drawerFrame)},{passive:true});
