 function record(snapshot=structuredClone(items)){
  past.push(snapshot);if(past.length>64)past.shift();future=[];stamp++;
 }
 function undo(redo){
  const [from,to]=redo?[future,past]:[past,future];if(!from.length)return;
  to.push(items);items=from.pop();chosen.clear();stamp++;controls();
 }
 function select(index,extend=false){
  if(!extend)chosen.clear();
  if(index>=0){
   if(extend&&chosen.has(index))chosen.delete(index);else chosen.add(index);
  }
  controls();
 }
 function defaultsFor(k){
  const last=styles.get(k);
  return last?{...last}:{ink:k==='cover'?'#171921':k==='cursor'?'#ffffff':colors[0][0],size:1,opacity:100};
 }
 function choose(k){
  if(k==='image'){insertFile();return}
  tool=k;style=defaultsFor(k);clonePoint=null;
  select(-1);
 }
 function add(a,focus=false){
  if(items.length>=256){message('До 256 объектов на одном снимке.');return}
  record();if(isCrop(a))items=items.filter(t=>!isCrop(t));
  items.push(a);chosen.clear();
  if(focus){tool='select';chosen.add(items.length-1)}
  controls();
 }
 function remove(){
  if(!chosen.size||selected().every(a=>a.locked))return;
  record();items=items.filter((a,i)=>!chosen.has(i)||a.locked);
  let n=0;for(const a of items)if(a.tool==='step'&&!a.locked)a.num=++n;else if(a.tool==='step')n=Math.max(n,a.num);
  select(-1);
 }
 function duplicate(dx=12,dy=12,log=true){
  const copy=structuredClone(selected().filter(a=>!a.locked&&!isCrop(a)));
  if(!copy.length||copy.length+items.length>256){message('Нет доступных объектов для копии.');return false}
  if(log)record();
  chosen.clear();
  for(const a of copy){
   shift(a,dx,dy);if(a.tool==='step')a.num=items.filter(t=>t.tool==='step').length+1;
   chosen.add(items.length);items.push(a);
  }
  contain(copy);tool='select';controls();return true;
 }
 const writable=()=>selected().filter(a=>!a.locked);
 function shiftSelection(dx,dy,assist=false){
  const targets=writable();if(!targets.length)return;
  targets.forEach(a=>shift(a,dx,dy));guides=[];
  if(assist&&markBar.guides())snap(targets,items.filter((_,i)=>!chosen.has(i)));
  contain(targets);
 }
 function align(dir){
  const targets=writable();if(targets.length<2)return;
  const vertical=['top','vcenter','bottom','space-y'].includes(dir),i=+vertical;
  const [left,top,p,q]=union(targets),length=vertical?q:p,start=vertical?top:left;
  const sorted=targets.map(a=>[a,outer(a)]).sort((a,b)=>a[1][i]-b[1][i]);
  const spaces=dir.startsWith('space-');if(spaces&&targets.length<3)return;
  const gap=(length-sorted.reduce((sum,[,b])=>sum+b[i+2],0))/(targets.length-1);
  let cursor=start;record();
  const k=['left','top'].includes(dir)?0:['right','bottom'].includes(dir)?1:.5;
  for(const [a,b] of sorted){
   const d=spaces?cursor-b[i]:start+k*(length-b[i+2])-b[i];
   shift(a,vertical?0:d,vertical?d:0);cursor+=b[i+2]+gap;
  }
  controls();
 }
 function reorder(id){
  const front=id==='front'||id==='up',extreme=id==='front'||id==='back';
  const slots=items.map((a,i)=>i).filter(i=>!items[i].locked&&!isCrop(items[i])&&items[i].tool!=='cover');
  if(front)slots.reverse();
  const order=slots.slice();
  for(let i=0;i<slots.length;i++)if(chosen.has(order[i])){
   let j=i;
   while(j>0&&!chosen.has(order[j-1])){
    [order[j-1],order[j]]=[order[j],order[j-1]];j--;if(!extreme)break;
   }
  }
  if(String(order)===String(slots))return;
  const original=[...items],keep=new Set(chosen);record();
  slots.forEach((slot,i)=>{items[slot]=original[order[i]];if(chosen.has(order[i]))keep.add(slot);else keep.delete(slot)});
  chosen=keep;controls();
 }
 function lock(all=false){
  const part=(all?items:selected()).filter(a=>!isCrop(a));if(!part.length)return;
  record();const value=!all&&part.some(a=>!a.locked);part.forEach(a=>a.locked=value);controls();
 }
 function copyStyle(){
  const a=one()||style;styleClip={ink:a.ink,size:a.size,opacity:a.opacity};message('Стиль скопирован');
 }
 function setStyle(patch,remember=true){
  const apply=a=>{
   if(a.locked)return;
   if(patch.ink&&needsColor(a.tool))a.ink=patch.ink;
   if(patch.size!==undefined&&weighted(a.tool)){
    a.size=patch.size;delete a.tw;delete a.th;delete a.radius;delete a.fontSize;
   }
   if(patch.opacity!==undefined&&canFade(a.tool))a.opacity=patch.opacity;
  };
  if(chosen.size){
   const list=writable();if(!list.length)return;
   if(remember)record();
   list.forEach(apply);contain(list);
  }else{
   const a={...style,tool};apply(a);style={ink:a.ink,size:a.size,opacity:a.opacity};styles.set(tool,{...style});
  }
  controls();
 }
 const pct=(x,y)=>'left:'+x/w*100+'%;top:'+y/h*100+'%';
 const pos=([x,y,p,q])=>pct(x,y)+';width:'+p/w*100+'%;height:'+q/h*100+'%';
 function paintBounds(){
  const selectedList=selected(),nodes=[],z=zoom();
  if(!entry&&selectedList.length){
   for(const a of selectedList){
    const b=box(a),[l,t,p,q]=b;
    nodes.push(`<div class="va-focus${a.locked?' locked':''}" style="${pos(b)};transform:rotate(${a.angle||0}rad)">${a.locked?'<i aria-label="Объект заблокирован"></i>':''}</div>`);
    if(a.tool==='clone')nodes.push(`<div class="clone-source" style="${pos([...a.source,p,q])}"></div>`);
   }
   const a=one(),list=writable();
   if(list.length&&!drag){
    const b=a?box(a):union(list),[x,y,p,q]=b,angle=a?.angle||0;
    const handle=(kind,u,v,title)=>{
     const [xx,yy]=turn(u,v,...mid(b),angle);
     nodes.push(`<i data-grabber="${kind}" title="${title}" style="${pct(xx,yy)}"></i>`);
    };
    if(isLine(a)){
     handle('start',a.x,a.y,'Начало');handle('end',a.u,a.v,'Конец');
    }else{
     for(const [i,j] of [[0,0],[1,0],[0,1],[1,1]])handle('edge'+i+j,x+i*p,y+j*q,'Изменить размер');
    }
    if(a&&!isCrop(a)&&a.tool!=='cover')handle('turn',x+p/2,y-23/z,'Повернуть · Shift — шаг 15°');
    if(a?.tail)handle('tail',...a.tail,'Хвост выноски');
   }
  }
  if(drag?.marquee)nodes.push(`<div class="va-marquee" style="${pos(drag.marquee)}"></div>`);
  if(clonePoint&&!selectedList.length)nodes.push(`<i class="clone-cross" style="${pct(...clonePoint)}"></i>`);
  for(const [i,x] of guides)nodes.push(`<i class="snap-${i}" style="${i?'top:'+x/h*100:'left:'+x/w*100}%"></i>`);
  bounds.innerHTML=nodes.join('');
 }
 function adjustHandle(k,u,v,shiftKey){
  const target=writable(),a=one(),b=a?box(a):union(target),[l,t,p,q]=b,c=mid(b),angle=a?.angle||0;
  if(!target.length)return;
  if(k==='turn'){
   const rad=Math.atan2(v-c[1],u-c[0])+Math.PI/2;
   a.angle=shiftKey?Math.round(rad*12/Math.PI)*Math.PI/12:rad;
  }else{
   const [x,y]=turn(u,v,...c,-angle);
   if(k==='tail')a.tail=[x,y];
   else if(k==='start'||k==='end'){
    const [first,last]=[turn(a.x,a.y,...c,angle),turn(a.u,a.v,...c,angle)];
    [a.x,a.y]=k==='start'?[u,v]:first;[a.u,a.v]=k==='end'?[u,v]:last;a.angle=0;
   }else{
    const right=+k[4],low=+k[5],fx=l+(1-right)*p,fy=t+(1-low)*q;
    let r=Math.max(3,right?x-fx:fx-x),s=Math.max(3,low?y-fy:fy-y);
    if(shiftKey||a?.tool==='step'||a?.tool==='image'&&!drag.stretch){
     const ratio=Math.max(r/p,s/q);r=p*ratio;s=q*ratio;
    }
    const dest=[fx-(right?0:r),fy-(low?0:s),r,s],pivot=mid(dest);
    const [tx,ty]=turn(...pivot,...c,angle);
    dest[0]+=tx-pivot[0];dest[1]+=ty-pivot[1];
    target.forEach(obj=>resize(obj,b,dest));
   }
  }
  contain(target);
 }
