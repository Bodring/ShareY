
// The native Windows track uses a 6 px pitch, 2 px marks and a separate moving grip.
// Paint in logical coordinates; the actual range input stays keyboard-accessible.
const tracks=new WeakMap(),reduceMotion=matchMedia('(prefers-reduced-motion: reduce)');
const clamp01=x=>Math.min(1,Math.max(0,x)),easeInOut=x=>{const n=clamp01(x);return n*n*(3-2*n)};
function drawMeter(input,progress,glow){
 const cv=input.parentNode.querySelector('canvas'),w=cv.offsetWidth,h=cv.offsetHeight;
 if(!w||!h)return;
 const dpr=devicePixelRatio||1,ctx=cv.getContext('2d');
 const W=Math.round(w*dpr),H=Math.round(h*dpr);
 if(cv.width!==W||cv.height!==H){cv.width=W;cv.height=H}
 ctx.setTransform(W/w,0,0,H/h,0,0);ctx.clearRect(0,0,w,h);
 const style=getComputedStyle(desk),accent=style.getPropertyValue('--accent').trim(),ink=style.getPropertyValue('--text').trim();
 const rounded=(x,y,width,height,radius,fill,alpha=1)=>{
  ctx.globalAlpha=alpha;ctx.fillStyle=fill;ctx.beginPath();ctx.roundRect(x,y,width,height,radius);ctx.fill();
 };
 const grip=6,mark=2,span=w-grip,head=span*progress,count=Math.max(1,Math.round((w-mark)/6));
 const light=desk.classList.contains('light')?'#000':'#fff';
 const height=w<185?14:22,pad=Math.round(height*(.245-.075*glow)),mh=height-2*pad;
 for(let i=0;i<=count;i++){
  const x=Math.round(i*(w-mark)/count*dpr)/dpr;
  const distance=x+(mark-grip)/2-head;
  const k=easeInOut((Math.abs(distance)-(grip+mark)/2)/3.9);if(k<.005)continue;
  const lit=distance<0,alpha=lit?k:k*(.30+.07*glow);
  rounded(x,(h-mh)/2,mark,mh,1,lit?accent:ink,alpha);
  if(lit&&glow>.01){const edge=easeInOut(1+distance/Math.max(1,head*.16));if(edge>.01)rounded(x,(h-mh)/2,mark,mh,1,light,edge*glow*k*.38)}
 }
 const thumb=height-2*Math.round(height*.075*(1-glow));
 rounded(head,(h-thumb)/2,grip,thumb,3,accent);if(glow>.01)rounded(head,(h-thumb)/2,grip,thumb,3,light,glow*.38);
 ctx.globalAlpha=1;
}
function meterFraction(n){return (+n.value-+n.min)/(+n.max-+n.min)}
function updateMeter(n){
 const s=tracks.get(n);if(!s||!n.isConnected||!n.offsetWidth)return;
 const time=performance.now(),target=s.drag?s.drag.fraction:meterFraction(n),lit=+(s.over||s.drag||n.matches(':focus-visible')?1:0);
 if(s.current==null||s.drag||reduceMotion.matches){s.current=target;s.goal=target;s.motion=null}
 if(s.goal!==target){s.motion={from:s.current,at:time};s.goal=target}
 if(s.light!==lit){s.fade={from:s.heat,at:time};s.light=lit}
 if(reduceMotion.matches){s.fade=null;s.heat=lit}
 if(s.motion){
  const p=(time-s.motion.at)/96;s.current=s.motion.from+(target-s.motion.from)*easeInOut(p);if(p>=1)s.motion=null;
 }
 if(s.fade){
  const p=(time-s.fade.at)/(lit?125:150);s.heat=s.fade.from+(lit-s.fade.from)*easeInOut(p);if(p>=1)s.fade=null;
 }
 drawMeter(n,s.current,s.heat);
 if((s.motion||s.fade)&&!s.frame)s.frame=requestAnimationFrame(()=>{s.frame=0;updateMeter(n)});
}
function setupMeters(){
 for(const n of all('.meter input',app)){
  const s={current:null,heat:0,light:0,over:false,drag:null,frame:0,wheel:0,last:0};tracks.set(n,s);
  const move=e=>{
   if(!s.drag||s.drag.pointer!==e.pointerId)return;
   const r=n.getBoundingClientRect(),px=(e.clientX-r.left)*n.offsetWidth/r.width-3;
   const width=Math.max(1,n.offsetWidth-6);
   const q=px<=0?0:px>=width?1:clamp01((px+s.drag.offset)/width);
   s.drag.fraction=q;
   const v=Math.round(+n.min+q*(+n.max-+n.min));
   if(v!==+n.value){n.value=v;n.dispatchEvent(new Event('input',{bubbles:true}))}else updateMeter(n);
  };
  n.addEventListener('pointerdown',e=>{
   if(e.button!==0||s.drag)return;
   e.preventDefault();n.focus({preventScroll:true});n.setPointerCapture(e.pointerId);
   const r=n.getBoundingClientRect(),pos=(e.clientX-r.left)*n.offsetWidth/r.width-3;
   const current=meterFraction(n),delta=current*(n.offsetWidth-6)-pos;
   s.drag={offset:Math.abs(delta)<=4?delta:0,pointer:e.pointerId,fraction:current,start:n.value};
   move(e);
  });
  n.addEventListener('pointermove',move);
  n.addEventListener('pointerup',e=>{if(!s.drag||e.pointerId!==s.drag.pointer)return;move(e);s.drag=null;updateMeter(n)});
  n.addEventListener('pointercancel',()=>{if(s.drag){n.value=s.drag.start;s.drag=null;n.dispatchEvent(new Event('input',{bubbles:true}))}});
  n.addEventListener('lostpointercapture',()=>{s.drag=null;updateMeter(n)});
  for(const k of ['pointerenter','pointerleave','focus','blur'])n.addEventListener(k,()=>{if(k.startsWith('pointer'))s.over=k==='pointerenter';updateMeter(n)});
  n.closest('.encode-line').addEventListener('wheel',e=>{
   if(e.ctrlKey||e.altKey||e.shiftKey||s.drag||!e.target.matches('input,.encode-value,.encode-value span'))return;
   e.preventDefault();if(!e.deltaY)return;
   const now=performance.now();if(now-s.last>400||s.wheel*e.deltaY<0)s.wheel=0;
   s.last=now;s.wheel+=e.deltaY*(e.deltaMode?32:1);
   const steps=Math.trunc(s.wheel/88);if(!steps)return;s.wheel-=steps*88;
   n.value=Math.max(+n.min,Math.min(+n.max,+n.value-steps));n.dispatchEvent(new Event('input',{bubbles:true}));
   const field=$('#'+n.dataset.key+'-val');field.value=n.value;
  },{passive:false});
 }
}
