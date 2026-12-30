
// Twilight over the inlet. The same local artwork is used in the recorder,
// its gallery poster and the sampler, with no screen or network access.
const fjordArt=(()=>{
 let seed=2173;
 const rand=()=>((seed=Math.imul(1664525,seed)+1013904223>>>0)/4294967296);
 const n=(v)=>v.toFixed(1);
 const ridge=(points,color,noise=2,pines=0)=>{
  let d='',last=0;
  for(let i=1;i<points.length;i++){
   const [x,y]=points[i-1],[u,v]=points[i];
   for(let k=x;k<u;k+=1.6){
    last=last*.83+(rand()-.5)*noise;
    const t=y+(k-x)*(v-y)/(u-x)+last;
    d+=(d?'L':'M')+n(k)+' '+n(t);
    if(pines&&rand()<.73)d+='l.6 -'+n(rand()*pines+1)+' .8 '+n(rand()*pines+1);
   }
  }
  return '<path fill="'+color+'" d="'+d+'L801 470H-1Z"/>';
 };
 let stars='',glow='',water='',trees='';
 for(let i=0;i<240;i++){
  const x=800*rand(),y=rand()*218,r=rand()**3*1.35+.31;
  stars+=`<circle cx="${n(x)}" cy="${n(y)}" r="${n(r)}" opacity="${n(rand()*.58+.27)}"/>`;
 }
 for(let i=-6;i<=810;i+=2.7){
  const wave=36*Math.sin((i-140)*.006)+25*Math.cos(i*.011+.3)+13*Math.sin(i*.019);
  const y=122+wave-93*Math.exp(-Math.pow((i-538)/100,2))+28*Math.exp(-Math.pow((i-380)/62,2));
  const h=96+rand()*80+30*Math.cos(i*.012);
  glow+=`<path d="M${n(i)} ${n(y)} l-${n(h*.31)} -${n(h)}" opacity="${n(.16+rand()*.41)}" stroke-width="4" stroke="url(#ray)"/>`;
 }
 for(let i=0;i<240;i++){
  const x=rand()*800,y=299+rand()*151;
  water+=`<path d="M${n(x)} ${n(y)}h${n(7+rand()*42)}" stroke="${Math.abs(x-452)+rand()*48<39?'#ffe7b1':'#78d5ee'}" opacity="${n(.09+rand()*.27)}" stroke-width="${n(.3+rand()*1.4)}"/>`;
 }
 function pine(x,y,h,color){
  let d=`M${n(x)} ${n(y-h)}`;
  for(let i=0;i<8;i++){
   const p=(i+1)/9;d+=`L${n(x+h*(.032+p*.13))} ${n(y-h*(.94-p))}l-${n(h*(.026+p*.054))} -${n(h*.016)}`;
  }
  d+=`L${n(x+h*.018)} ${n(y-h*.07)}V${n(y+1)}H${n(x-h*.018)}V${n(y-h*.07)}`;
  for(let i=7;i>=0;i--){
   const p=(i+1)/9;d+=`L${n(x-h*(.032+p*.13))} ${n(y-h*(.94-p))}l${n(h*(.026+p*.057))} -${n(h*.016)}`;
  }
  return `<path d="${d}Z" fill="${color}"/>`;
 }
 for(let i=0;i<26;i++){
  const x=rand()*245;
  trees+=pine(x,360+x*.4,(248-x)*(.24+rand()*.43),'#0b132e');
  trees+=pine(800-x,341+x*.42,(250-x)*(.14+rand()*.47),'#0b132e');
 }
 return `<svg xmlns="http://www.w3.org/2000/svg" width="800" height="450" viewBox="0 0 800 450" preserveAspectRatio="xMidYMid slice">
  <defs>
   <linearGradient id="sky" x1="0" y1="0" x2="0" y2=".65"><stop stop-color="#141845"/><stop offset=".42" stop-color="#263781"/><stop offset=".73" stop-color="#5d6cc0"/><stop offset="1" stop-color="#eda5cd"/></linearGradient>
   <radialGradient id="air"><stop stop-color="#57f3db" stop-opacity=".57"/><stop offset=".57" stop-color="#3adfc9" stop-opacity=".26"/><stop offset="1" stop-color="#61c9ff" stop-opacity="0"/></radialGradient>
   <linearGradient id="ray" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#77b5f0" stop-opacity="0"/><stop offset=".53" stop-color="#62e7ee" stop-opacity=".32"/><stop offset=".88" stop-color="#6af7cd" stop-opacity=".92"/><stop offset="1" stop-color="#89ffe0" stop-opacity=".16"/></linearGradient>
   <linearGradient id="lake" x1="0" y1="0" x2="0" y2="1"><stop stop-color="#93c1ec"/><stop offset=".15" stop-color="#537fc3"/><stop offset=".62" stop-color="#263771"/><stop offset="1" stop-color="#121943"/></linearGradient>
   <radialGradient id="aura"><stop stop-color="#ffdfd7" stop-opacity=".59"/><stop offset="1" stop-color="#ffe1f2" stop-opacity="0"/></radialGradient>
   <filter id="blur" x="-30%" y="-100%" width="160%" height="300%"><feGaussianBlur stdDeviation="5"/></filter>
  </defs>
  <rect width="800" height="450" fill="url(#sky)"/>
  <ellipse cx="411" cy="79" rx="427" ry="157" fill="url(#air)"/>
  <g fill="white">${stars}</g>
  <g opacity=".93" filter="url(#blur)">${glow}</g><g opacity=".36">${glow}</g>
  <path d="M222 71l83-35M248 182l24-10" stroke="#fef9da" stroke-width="1.5" stroke-linecap="round" opacity=".8"/>
  <circle cx="478" cy="184" r="113" fill="url(#aura)"/><circle cx="478" cy="184" r="23" fill="#fff8db"/>
  <path d="M289 189q63-5 123 0M315 193q56-3 102 0M475 203q67-4 137 0M417 200q30-2 57 0" fill="#ffe2cc" opacity=".64"/>
  ${ridge([[0,147],[73,176],[122,121],[194,206],[273,179],[316,204],[344,201],[398,223],[448,199],[504,227],[555,186],[586,202],[664,130],[723,172],[773,116],[801,147]],'#6264aa',2.6)}
  ${ridge([[0,131],[71,182],[155,203],[221,143],[249,174],[262,169],[318,218],[364,227],[448,252],[529,230],[581,199],[598,202],[652,160],[731,196],[801,143]],'#434e91',3)}
  <path d="M147 210l74-67 28 31 13-5 55 49-61-34-9 7-18-21-12 5-11-4-18 17 10-18zM585 214l67-54 68 34-50-10-14-14-10 9-8-1-14 17 3-9z" fill="#a7b5e9" opacity=".77"/>
  ${ridge([[0,197],[88,180],[174,222],[205,207],[268,237],[331,240],[418,266],[480,257],[533,238],[560,232],[593,212],[621,210],[689,178],[731,213],[781,203],[801,218]],'#2c3972',2.1)}
  ${ridge([[0,201],[145,253],[210,248],[273,268],[360,275],[405,288],[472,279],[513,283],[571,262],[663,246],[736,211],[801,191]],'#1e2b60',1.25,6)}
  ${ridge([[0,165],[120,224],[170,251],[222,259],[300,282],[368,287],[416,297],[498,290],[547,282],[601,278],[646,264],[740,251],[801,211]],'#101e46',1.15,12)}
  <rect x="0" y="299" width="800" height="151" fill="url(#lake)"/>
  <path d="M470 300h12l35 144h-90z" fill="#fbd3d8" opacity=".26"/>
  ${water}
  <path fill="#1a2451" d="M0 300h350l-67 5-132 1 67 8-79 2 65 9-1 22L0 382ZM800 300H520l83 4 60 1-31 5 32 2-40 11 55 11-4 14 125 27Z"/>
  <path fill="#111b3d" d="M0 244l204 62 41 1 42 11 35 5-41 3-15 9-79 11 17 39L0 401zM800 248l-108 28-41 23-89 20 66 1 25 18 147 60Z"/>
  <g transform="translate(231 287)">
   <path d="M0 9L14-3l16 12v15H0z" fill="#202448"/><path d="M30 9h30v15H30z" fill="#0d1736"/>
   <path d="M-4 10L14-6h35l15 16H30L14-2 2 10Z" fill="#a7c5ee"/>
   <path fill="#ffce88" d="M6 12h6v6H6zM17 12h6v6h-6zM36 13h7v6h-7zM49 13h6v6h-6z"/>
   <path d="M40-4v-9h5v9" fill="#111833"/>
  </g>
  ${pine(203,312,63,'#101932')+pine(219,310,44,'#101932')+pine(300,317,41,'#101932')+pine(625,313,43,'#111b3d')+pine(648,308,64,'#111b3d')}
  <path d="M0 290l152 80 40 6 64 53 66 21H0zM800 262l-93 73-49 42-71 28-71 45h284Z" fill="#0b132e"/>
  ${trees}
 </svg>`;
})();
photos.fjord=fileData(fjordArt);
