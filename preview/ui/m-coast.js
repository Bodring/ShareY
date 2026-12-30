
// Sunset over a headland. An original, resolution-independent sample whose
// pixels can be inspected without touching the host's desktop.
photos.coast=fileData((()=>{
 let seed=4271;
 const rand=()=>((seed=Math.imul(1664525,seed)+1013904223>>>0)/4294967296);
 let flecks='',birds='',flowers='';
 for(let i=0;i<380;i++){
  const x=960*rand(),y=357+183*rand(),hot=Math.abs(x-372)+rand()*50<(y-352)*.38+32;
  flecks+=`<path opacity="${(.13+.48*rand()).toFixed(2)}" stroke="${hot?'#ffeb99':rand()>.55?'#ffad91':'#67508e'}" stroke-width="${(.6+rand()*2).toFixed(1)}" d="M${~~x} ${~~y}h${2+~~(rand()*44)}"/>`;
 }
 for(const [x,y,s] of [[155,171,1],[182,148,.69],[204,179,.6],[498,143,.75],[517,132,.44],[570,217,.64],[598,209,.48]]){
  birds+=`<path transform="translate(${x} ${y}) scale(${s})" fill="#473056" d="M-14-6Q-5-6 0 0Q4-5 16-6Q7-4 0 4Q-5-3-14-6"/>`;
 }
 for(let i=0;i<80;i++){
  const x=rand()*327,y=409+rand()*90+x*.28;
  flowers+=`<path stroke="#202046" stroke-width="1.6" d="M${~~x} ${~~y}l13 30"/><circle cx="${~~x}" cy="${~~y}" r="${(1+rand()*3).toFixed(1)}" fill="${rand()<.5?'#f7857c':'#db5178'}"/>`;
 }
 return `<svg xmlns="http://www.w3.org/2000/svg" width="960" height="540" viewBox="0 0 960 540">
  <defs>
   <linearGradient id="dawn" x1=".12" y1="0" x2=".1" y2=".69"><stop stop-color="#544090"/><stop offset=".25" stop-color="#a563b1"/><stop offset=".53" stop-color="#ee82a1"/><stop offset=".82" stop-color="#ffad76"/><stop offset="1" stop-color="#ffd586"/></linearGradient>
   <radialGradient id="aura"><stop stop-color="#ffe897"/><stop offset=".45" stop-color="#ffb772" stop-opacity=".62"/><stop offset="1" stop-color="#ffb15e" stop-opacity="0"/></radialGradient>
   <linearGradient id="sea" x2="0" y2="1"><stop stop-color="#ff9d7b"/><stop offset=".5" stop-color="#cc6786"/><stop offset="1" stop-color="#684583"/></linearGradient>
   <linearGradient id="sunbeam" x1="1" x2="0" y1="0" y2="0"><stop stop-color="#ffe8a3" stop-opacity=".55"/><stop offset="1" stop-color="#ffe8a3" stop-opacity="0"/></linearGradient>
   <linearGradient id="reflection" x2="0" y2="1"><stop stop-color="#ffe77b" stop-opacity=".95"/><stop offset="1" stop-color="#ffaa76" stop-opacity="0"/></linearGradient>
  </defs>
  <rect width="960" height="540" fill="url(#dawn)"/>
  <circle cx="365" cy="271" r="230" fill="url(#aura)"/>
  <circle cx="365" cy="271" r="63" fill="#fff4bd"/>
  <g fill="#ffd49e" opacity=".65">
   <path d="M-8 103h195l-59-6-24 1-56-6H-8zm151 8h50l55 3H131zM0 161h109l-80-6H0zM201 233q101-12 216 0M310 238q80-6 164 0M677 147h231l-34-4-22-1-66-5-73 7z"/>
   <path d="M391 254l45-5 37 1 78 4zm250-58q97-10 175 0M428 203q71-10 155 0M609 245h229l-49-7-40 2-35-2z"/>
  </g>
  <path d="M0 308L89 252 133 278 166 269 229 301 271 302 313 322 349 328 398 317 431 320 547 262 582 287 627 261 675 278 729 260 756 285 838 264 960 291V370H0Z" fill="#d5738c"/>
  <path d="M0 232L54 262 106 257 151 268 223 306 265 311 285 322 311 322 391 351H0Z" fill="#9d5687"/>
  <path d="M462 351L604 295 674 306 699 295 747 308 840 236 902 218 960 159V357Z" fill="#915389"/>
  <path d="M0 265l114 14 34 23 61 14 35 24 42 10H0zM474 350l67-19 105-13 101-27 48-34 165-17v116z" fill="#704583"/>
  <rect y="350" width="960" height="190" fill="url(#sea)"/>
  <path d="M347 350h43l69 190H278Z" fill="url(#reflection)"/>${flecks}
  <path d="M0 314L76 302l70 42 92 8 30 10H145l-4 9-141 7z" fill="#493269"/>
  <path d="M960 225l-72 34-39 13-24 23-71 9-57-7-53 14-42 32-54 43-59 13 158 4-41 6 94 2 48 24 212 2Z" fill="#412c60"/>
  <path d="M960 304l-107 5-79 8-43 20-76 2-29 15-21 29-32 7 51 6 67-2 36 9 40 29 193 9Z" fill="#28234e"/>
  <path d="M697 149L455 122v85l242-47Z" fill="url(#sunbeam)"/>
  <g transform="translate(699 154)">
   <path d="M-32 156l13-133h37l17 133z" fill="#fff0c9"/><path d="M5 23h13l17 133H12z" fill="#d68687"/>
   <path d="M-22 62h45l3 29h-51zM-28 121h58l4 31h-66z" fill="#d84563"/><path d="M7 62h16l3 29H9zM11 121h19l4 31H12z" fill="#9f345b"/>
   <path d="M-5 150v-15a5 5 0 0 1 10 0v15zM-7 112v-9h6v9zM-7 51V41h6v10z" fill="#39284b"/>
   <path d="M-24 13h48v14h-48zM-16-13h32v29h-32z" fill="#39274c"/>
   <path d="M-13-8h26v17h-26z" fill="#ffdf79"/><path d="M-9-7H0V8h-9z" fill="#fffbc8"/>
   <path d="M-21-13L0-29l21 16zM-1-36H1v14H-1z" fill="#332652"/>
   <path d="M-30 18h60v4h-60zM-28 6v13m56-13v13M-28 7h56" stroke="#312144" stroke-width="2" fill="none"/>
   <path d="M34 156v-27l24-18 26 17v29z" fill="#ee926d"/><path d="M27 131l30-25 33 25H81l-24-18-20 18z" fill="#472648"/><path d="M48 136h16v17H48z" fill="#ffdc87"/>
  </g>
  <path d="M621 329l22-22 28-6 32 2 26-2 64 5-18 12-98 13z" fill="#502d59"/>
  <path d="M0 372l56 21 57 14 31 31 80 13 48 31 86 58H0zM960 382l-42 14-63 42-45 8-61 23-98 71h309Z" fill="#211c46"/>
  ${birds}${flowers}
 </svg>`;
})());
