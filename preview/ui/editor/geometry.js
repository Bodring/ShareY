 const width=a=>[2.5,5,9][a.size]*scale,amount=a=>[7,14,24][a.size]*scale;
 const fontSize=a=>a.fontSize||Math.max(8,Math.round([20,27,38][a.size]*scale));
 const font=a=>'600 '+fontSize(a)+'px Inter, "Segoe UI", sans-serif';
 const stepSize=a=>a.radius||[15,21,30][a.size]*scale;
 const zoom=()=>canvas.getBoundingClientRect().width/w||1;
 const mid=b=>[b[0]+b[2]/2,b[1]+b[3]/2];
 const pointsBox=pts=>{
  let l=Infinity,t=Infinity,r=-Infinity,b=-Infinity;
  for(const [x,y] of pts){l=Math.min(x,l);t=Math.min(y,t);r=Math.max(x,r);b=Math.max(y,b)}
  return [l,t,Math.max(.1,r-l),Math.max(.1,b-t)];
 };
 function box(a){
  const {x,y,u,v}=a;
  if(isText(a)){
   ctx.font=font(a);
   const lines=(a.text||' ').split('\n');
   const tw=lines.reduce((p,l)=>Math.max(p,Math.ceil(ctx.measureText(l).width)),0);
   return [x,y,Math.min(w,a.tw||tw+22*scale),Math.min(h,a.th||fontSize(a)*1.23*lines.length+12*scale)];
  }
  if(a.tool==='step'){const r=stepSize(a);return [x-r,y-r,r*2,r*2]}
  if(a.points?.length){
   const b=pointsBox(a.points),pad=isCrop(a)?0:width(a)*(a.tool==='highlight'?3:.5);
   return [b[0]-pad,b[1]-pad,b[2]+2*pad,b[3]+2*pad];
  }
  return [Math.min(x,u),Math.min(y,v),Math.max(.1,Math.abs(u-x)),Math.max(.1,Math.abs(v-y))];
 }
 function turn(x,y,cx,cy,angle){
  const dx=x-cx,dy=y-cy,cos=Math.cos(angle),sin=Math.sin(angle);
  return [cx+cos*dx-sin*dy,cy+sin*dx+cos*dy];
 }
 function outer(a){
  const b=box(a);if(!a.angle)return b;
  const [x,y,p,q]=b,c=mid(b);
  return pointsBox([[x,y],[x+p,y],[x+p,y+q],[x,y+q]].map(([u,v])=>turn(u,v,...c,a.angle)));
 }
 function union(list){
  return pointsBox(list.flatMap(a=>{const [x,y,p,q]=outer(a);return [[x,y],[x+p,y+q]]}));
 }
 function shift(a,dx,dy){
  a.x+=dx;a.y+=dy;a.u+=dx;a.v+=dy;
  if(a.points)a.points=a.points.map(([x,y])=>[x+dx,y+dy]);
  if(a.tail)a.tail=[a.tail[0]+dx,a.tail[1]+dy];
 }
 function contain(list){
  if(!list.length)return;
  const [l,t,p,q]=union(list);
  const dx=clamp(l,Math.min(0,w-p),Math.max(0,w-p))-l,dy=clamp(t,Math.min(0,h-q),Math.max(0,h-q))-t;
  if(dx||dy)list.forEach(a=>shift(a,dx,dy));
 }
 function resize(a,source,dest){
  const [l,t,p,q]=source,[x,y,r,s]=dest,ratioX=r/p,ratioY=s/q;
  const map=(u,v)=>[x+(u-l)*ratioX,y+(v-t)*ratioY];
  const b=box(a);
  [a.x,a.y]=map(a.x,a.y);[a.u,a.v]=map(a.u,a.v);
  if(a.points)a.points=a.points.map(pt=>map(...pt));
  if(a.tail)a.tail=map(...a.tail);
  if(a.tool==='step')a.radius=Math.max(2,stepSize(a)*Math.min(ratioX,ratioY));
  if(isText(a)){
   a.tw=Math.max(4,b[2]*ratioX);a.th=Math.max(4,b[3]*ratioY);
   a.fontSize=clamp(fontSize(a)*ratioY,8,160);
  }
 }
 function hit(x,y){
  const gap=5/zoom();
  return items.findLastIndex(a=>{
   const b=box(a),[l,t,p,q]=b,m=gap+width(a)/2;
   const [u,v]=a.angle?turn(x,y,...mid(b),-a.angle):[x,y];
   if(u<l-m||u>l+p+m||v<t-m||v>t+q+m)return false;
   if(isLine(a)){
    const dx=a.u-a.x,dy=a.v-a.y;
    const f=clamp(((u-a.x)*dx+(v-a.y)*dy)/Math.max(.1,dx*dx+dy*dy),0,1);
    return Math.hypot(a.x+dx*f-u,a.y+dy*f-v)<m+width(a);
   }
   if(isCrop(a)&&chosen.size!==1)return Math.min(u-l,l+p-u,v-t,t+q-v)<m;
   return true;
  });
 }
 function snap(targets,others){
  const b=union(targets),dist=5/zoom();
  const reference=[[0,0,w,h],...others.filter(a=>!isCrop(a)).map(outer)];
  const align=index=>{
   const sides=rect=>[rect[index],rect[index]+rect[index+2]/2,rect[index]+rect[index+2]];
   let best=dist,delta=0,position;
   for(const k of reference)for(const p of sides(k))for(const n of sides(b)){
    const d=p-n;if(Math.abs(d)<best){best=Math.abs(d);delta=d;position=p}
   }
   if(position!==undefined)guides.push([index,position]);
   return delta;
  };
  const dx=align(0),dy=align(1);targets.forEach(a=>shift(a,dx,dy));
 }
 function cropBox(){
  const crop=items.find(isCrop);
  if(!crop)return [0,0,w,h];
  const [l,t,p,q]=box(crop),x=clamp(Math.floor(l),0,w-1),y=clamp(Math.floor(t),0,h-1);
  return [x,y,Math.max(1,Math.min(w,Math.ceil(l+p))-x),Math.max(1,Math.min(h,Math.ceil(t+q))-y)];
 }
 const inInk=ink=>{
  const [r,g,b]=ink.slice(1).match(/../g).map(n=>parseInt(n,16));
  return r*.30+g*.59+b*.11>142?'#12151c':'#ffffff';
 };
 const rulerText=a=>ruNum(Math.hypot(a.u-a.x,a.v-a.y),1)+' пкс';
