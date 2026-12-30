 const patch=document.createElement('canvas');
 function outline(g,a){
  const [l,t,p,q]=box(a);
  if(a.tool==='region-ellipse')g.ellipse(l+p/2,t+q/2,p/2,q/2,0,0,Math.PI*2);
  else if(a.tool==='region-freehand'){
   g.moveTo(a.x,a.y);for(const point of a.points)g.lineTo(...point);g.closePath();
  }else g.rect(l,t,p,q);
 }
 function draw(g,a){
  if(isCrop(a))return;
  const {x,y,u,v}=a,s=width(a),[l,t,p,q]=box(a),cx=l+p/2,cy=t+q/2;
  g.save();g.lineWidth=s;g.strokeStyle=g.fillStyle=a.ink;g.lineCap=g.lineJoin='round';
  g.globalAlpha=canFade(a.tool)?a.opacity/100:1;
  if(a.angle){g.translate(cx,cy);g.rotate(a.angle);g.translate(-cx,-cy)}
  g.beginPath();
  switch(a.tool){
   case 'line':case 'arrow':case 'measure':{
    const d=Math.hypot(u-x,v-y),angle=Math.atan2(v-y,u-x),tip=Math.min(d*.75,5.6*s);
    if(d<.1)break;
    if(a.tool==='measure'){
     const r=6*scale;
     g.lineWidth=Math.max(1,scale*2);
     g.moveTo(x,y);g.lineTo(u,v);
     for(const [xx,yy] of [[x,y],[u,v]]){const a=Math.sin(angle)*r,b=Math.cos(angle)*r;g.moveTo(xx-a,yy+b);g.lineTo(xx+a,yy-b)}
     g.stroke();g.beginPath();const label=rulerText(a);
     g.font='600 '+Math.max(11,16*scale)+'px Inter, sans-serif';
     const z=g.measureText(label).width+16*scale;
     g.roundRect(cx-z/2,cy-14*scale,z,28*scale,6*scale);g.fill();
     g.fillStyle=inInk(a.ink);g.textAlign='center';g.textBaseline='middle';g.fillText(label,cx,cy);break;
    }
    g.translate(u,v);g.rotate(angle);
    g.moveTo(-d,0);g.lineTo(a.tool==='line'?0:-tip*.52,0);g.stroke();
    if(a.tool==='arrow'){
     g.beginPath();g.moveTo(0,0);g.lineTo(-tip,-tip*.47);g.lineTo(-tip*.67,0);g.lineTo(-tip,tip*.47);g.closePath();g.fill();
    }
    break;
   }
   case 'rectangle':g.roundRect(l,t,p,q,s*1.3);g.stroke();break;
   case 'ellipse':g.ellipse(cx,cy,p/2,q/2,0,0,Math.PI*2);g.stroke();break;
   case 'freehand':case 'highlight':{
    if(a.tool==='highlight'){g.globalAlpha*=.48;g.lineWidth=s*6;g.lineCap='square'}
    g.moveTo(x,y);for(const point of a.points)g.lineTo(...point);g.lineTo(u,v);g.stroke();break;
   }
   case 'step':{
    const r=stepSize(a);
    g.arc(x,y,r,0,Math.PI*2);g.fill();g.lineWidth=Math.max(1,2*scale);g.strokeStyle='#fff';g.stroke();
    g.fillStyle=inInk(a.ink);g.textAlign='center';g.textBaseline='middle';g.font='600 '+Math.max(8,r*1.23)+'px Inter, sans-serif';
    g.fillText(a.num,x,y+r*.06,r*1.65);break;
   }
   case 'text':case 'speech-balloon':{
    if(a.tool==='speech-balloon'&&a.tail){
     const dx=a.tail[0]-cx,dy=a.tail[1]-cy,r=Math.min(p/4,q/4,10*scale);
     if(Math.abs(dy)*p>Math.abs(dx)*q){g.moveTo(cx-r,cy);g.lineTo(...a.tail);g.lineTo(cx+r,cy)}
     else{g.moveTo(cx,cy-r);g.lineTo(...a.tail);g.lineTo(cx,cy+r)}
     g.closePath();g.fill();g.beginPath();
    }
    g.roundRect(l,t,p,q,Math.min(8*scale,q/5));g.fill();
    g.beginPath();g.rect(l,t,p,q);g.clip();
    const lines=a.text.split('\n'),height=Math.min(fontSize(a)*1.23,q/lines.length);
    g.fillStyle=inInk(a.ink);g.textBaseline='middle';g.font=font(a);
    const pad=Math.min(11*scale,p*.15);
    lines.forEach((line,i)=>{if(line)g.fillText(line,l+pad,cy+(i+.5-lines.length/2)*height,Math.max(1,p-2*pad))});break;
   }
   case 'cursor':{
    g.translate(l,t);g.scale(p/22,q/28);
    g.lineWidth=1.5;g.strokeStyle='#141720';g.fillStyle=a.ink||'#fff';
    for(const [i,point] of [[2,2],[2,22],[8,16],[12.5,26],[16.5,24],[12,14],[21,14]].entries())i?g.lineTo(...point):g.moveTo(...point);
    g.closePath();g.fill();g.stroke();break;
   }
   case 'image':{
    const asset=bank.get(a.asset);if(asset)g.drawImage(asset,l,t,p,q);break;
   }
   case 'cover':{
    // Hard cover is always drawn last and at full opacity, including on copy.
    g.fillRect(Math.floor(l),Math.floor(t),Math.ceil(l+p)-Math.floor(l),Math.ceil(t+q)-Math.floor(t));break;
   }
   case 'spotlight':{
    g.resetTransform();g.setTransform(sceneMatrix);
    g.rect(0,0,w,h);
    if(a.angle){g.translate(cx,cy);g.rotate(a.angle);g.translate(-cx,-cy)}
    g.roundRect(l,t,p,q,5*scale);g.fillStyle='rgba(0,0,0,'+([.35,.55,.75][a.size])+')';g.fill('evenodd');break;
   }
   case 'clone':case 'magnify':case 'blur':case 'pixelate':{
    if(p<.1||q<.1||!image.naturalWidth)break;
    const ratioX=image.naturalWidth/w,ratioY=image.naturalHeight/h;
    if(a.tool==='pixelate'){
     patch.width=Math.max(1,Math.round(p/(s*3.4)));patch.height=Math.max(1,Math.round(q/(s*3.4)));
     patch.getContext('2d').drawImage(image,l*ratioX,t*ratioY,p*ratioX,q*ratioY,0,0,patch.width,patch.height);
     g.imageSmoothingEnabled=false;g.drawImage(patch,l,t,p,q);
    }else if(a.tool==='blur'){
     // Blur a padded patch in source pixels, then crop away its feathered edges.
     const r=Math.max(2,amount(a)),pad=Math.ceil(r*3);
     patch.width=Math.ceil(p)+2*pad;patch.height=Math.ceil(q)+2*pad;
     const tmp=patch.getContext('2d');tmp.filter='blur('+r+'px)';
     tmp.drawImage(image,pad-l,pad-t,w,h);
     g.drawImage(patch,pad,pad,p,q,l,t,p,q);
    }else if(a.tool==='clone'){
     const [sx,sy]=a.source;g.drawImage(image,sx*ratioX,sy*ratioY,p*ratioX,q*ratioY,l,t,p,q);
    }else{
     const z=[1.5,2,3][a.size];g.ellipse(cx,cy,p/2,q/2,0,0,Math.PI*2);g.clip();
     g.drawImage(image,(cx-p/(2*z))*ratioX,(cy-q/(2*z))*ratioY,p/z*ratioX,q/z*ratioY,l,t,p,q);
     g.lineWidth=5*scale;g.strokeStyle='#fff';g.stroke();
    }
    break;
   }
  }
  g.restore();
 }
 let sceneMatrix;
 function compose(g,list){
  sceneMatrix=g.getTransform();
  for(const a of list)if(a.tool!=='cover')draw(g,a);
  for(const a of list)if(a.tool==='cover')draw(g,a);
 }
 function paint(){
  frame=0;if(disposed)return;
  ctx.clearRect(0,0,w,h);
  const list=entry?items.filter((_,i)=>i!==entry.index):[...items];
  if(drag?.draft)list.push(drag.draft);
  compose(ctx,list);
  const crop=list.findLast(isCrop);
  if(crop){
   ctx.save();ctx.beginPath();ctx.rect(0,0,w,h);outline(ctx,crop);
   ctx.fillStyle='#07091299';ctx.fill('evenodd');ctx.beginPath();outline(ctx,crop);
   ctx.strokeStyle='white';ctx.lineWidth=1/zoom();ctx.stroke();ctx.restore();
  }
  paintBounds();
 }
 function schedule(){if(!frame)frame=requestAnimationFrame(paint)}
