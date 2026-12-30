// The day/night pair lives in the Preview profile. Expose the active half at
// top level to keep both the capture screen and native settings in sync.
 const empty=()=>({color:5,accent:'auto',custom:'',paper:'',ink:''});
 const defaults={frame:'inset',scheme:'dark',tone:'quiet',...empty(),light:0,other:empty(),linked:true,library:[],
   scale:100,face:11,language:0,pack:0,title:'full'};
 const key='ShareY.Preview.appearance.v1';
 const media=matchMedia('(prefers-color-scheme: light)');
 let state=structuredClone(defaults),prior=null,showAll=false;
 const active=()=>!!prior;
 const equal=(a,b)=>JSON.stringify(a)===JSON.stringify(b);
 const ids={goLayout:'shell',goTheme:'palette',goAccent:'accent',goHover:'tone'};
 Object.assign(meta,{goLayout:['toggle-sidebar','Компоновка окна'],goTheme:['appearance','Цветовая тема'],goAccent:['eyedropper','Цвет акцента'],goHover:['region','Подсветка области']});
 const family=i=>themes[i].name.split(' · ')[0];
 const names=themes.map((_,i)=>family(i)).join(' ');
 const synonyms={goLayout:'рамка колонка отдельное меню интерфейс',goTheme:'тема оформление светлая тёмная система как в системе '+names,goAccent:'оформление цвет подсветка кнопок палитра HEX контраст',goHover:'наведение область анимация рамка фон'};
 synonyms.look='настройки темы внешний вид '+Object.values(synonyms).join(' ');
 why.look=['Внешний вид','Компоновка окна, тема и цвет акцента.'];
 const sideOf=s=>s==='system'?Number(media.matches):Number(s==='light');
 const scheme=()=>state.light;
 const current=p=>({color:p.color,accent:p.accent,custom:p.custom,paper:p.paper,ink:p.ink});
 const asPair=()=>scheme()?[current(state.other),current(state)]:[current(state),current(state.other)];
 function switchSide(mode){
  const light=sideOf(mode);
  if(light!==state.light){
   const last=current(state);Object.assign(state,state.other);state.other=last;state.light=light;
  }
  state.scheme=mode;
 }
 function link(){
  if(!state.linked)return;
  state.other={color:state.color,accent:state.accent,custom:state.custom,paper:'',ink:''};
 }
 function base(i,v=scheme()){
  const t={...themes[i].variants[v],name:family(i)};
  if(!v&&t.name==='Solarized')Object.assign(t,{text:'#d6e4df',accent:'#4bc8b8'});
  if(v&&t.name==='Rosé Pine')t.accent='#954362';
  if(v&&t.name==='Nord')t.accent='#376784';
  if(v&&t.name==='Solarized')Object.assign(t,{text:'#3a5158',accent:'#146c69'});
  return t;
 }
 function palette(i,v=scheme(),p=state){
  const t=base(i,v);
  if(p.accent!=='auto')t.accent=accents.find(a=>a[0]===p.accent)?.[2+v]||t.accent;
  if(p.custom)t.accent=p.custom;
  if(p.paper)t.base=p.paper;
  if(p.ink)t.text=p.ink;
  return t;
 }
 function setVars(){
  theme=state.color;frameStyle=state.frame;areaTone=state.tone;
  desk.dataset.accent=state.accent==='auto'&&!state.custom?'auto':'custom';
  desk.dataset.userColors=state.custom||state.paper||state.ink?'true':'false';
  desk.style.colorScheme=scheme()?'light':'dark';
 }
 const fromBgr=v=>Number.isInteger(v)&&v>=0&&v<16777216?'#'+[v&255,(v>>8)&255,(v>>16)&255].map(n=>n.toString(16).padStart(2,'0')).join(''):'';
 const source=(c,prefix,v)=>{
  const n=k=>+c[prefix+k];
  const id=n('Theme'),ix=themes.findIndex(t=>t.native===({2:1,12:24,4:16,5:16,6:10}[id]??id));
  const accent=fromBgr(n('Accent')),known=accents.find(a=>a[2+v]===accent);
  return {color:ix<0?defaults.color:ix,accent:known?.[0]||'auto',custom:known?'':accent,paper:fromBgr(n('Background')),ink:fromBgr(n('Foreground'))};
 };
 function fromEngine(initial=false){
  if(prior)return;
  const c=nativeApp.config(),mode=+c.Mode;
  const name=['system','light','dark'][mode]||'dark';
  const light=sideOf(name),other=c.OtherTheme!=null,swap=other&&+c.PaletteSide!==(light?1:2);
  const cur=source(c,swap?'Other':'',light);
  const alt=other?source(c,swap?'':'Other',1-light):{...empty(),color:cur.color,accent:cur.accent,custom:cur.custom};
  Object.assign(state,cur,{scheme:name,light,other:alt});
  if(cur.color!==alt.color||cur.accent!==alt.accent||cur.custom!==alt.custom)state.linked=false;
  readWindowOptions(c);
  if(!initial)apply();
 }
 const isHex=s=>typeof s==='string'&&/^#[0-9a-f]{6}$/i.test(s);
 const isSide=p=>p&&Number.isInteger(p.color)&&!!themes[p.color]&&accents.some(a=>a[0]===p.accent)&&['ink','paper','custom'].every(k=>p[k]===''||isHex(p[k]));
 function restore(){
  let pref;
  try{pref=JSON.parse(localStorage.getItem(key))}catch{}
  if(!pref||typeof pref!=='object')pref={};
  state=structuredClone(defaults);
  if(modes.some(x=>x[0]===pref.frame))state.frame=pref.frame;
  if(titles.some(([k])=>k===pref.title))state.title=pref.title;
  if(pref.tone==='accent')state.tone=pref.tone;
  state.linked=pref.linked!==false;
  if(Array.isArray(pref.library))state.library=pref.library.filter(item=>typeof item?.name==='string'&&item.name.trim()&&item.name.length<=48&&item.pair?.length===2&&isSide(item.pair[0])&&isSide(item.pair[1]));
  layout='M';fromEngine(true);setVars();applyWindowOptions();
 }
 function save(){
  try{
   localStorage.setItem(key,JSON.stringify(state));nativeApp.colors(state,accents);
   if(location.hash.startsWith('#M-'))history.replaceState(null,'',location.href.split('#')[0]);
   return '';
  }catch{return 'Оформление не удалось записать в профиль Preview.'}
 }
 // Keep a private sample on a draft until the user accepts the dialog.
 const channels=s=>s.match(/../g);
 const srgb=s=>channels(s.slice(1)).map(x=>parseInt(x,16));
 const mix=(a,b,t)=>{
  const end=srgb(b);
  return '#'+srgb(a).map((x,i)=>Math.round(x+(end[i]-x)*t).toString(16).padStart(2,'0')).join('');
 };
 const lum=c=>srgb(c).map(x=>x/255).map(v=>v<=.04045?v/12.92:((v+.055)/1.055)**2.4).reduce((l,v,i)=>l+v*[.2126,.7152,.0722][i],0);
 const contrast=(a,b)=>(Math.max(lum(a),lum(b))+.05)/(Math.min(lum(a),lum(b))+.05);
 function toward(c,target,contrastWith,threshold=4.5){
  if(contrast(c,contrastWith)>=threshold)return c;
  for(let i=1;i<=100;i++){
   const test=mix(c,target,i/100);
   if(contrast(test,contrastWith)>=threshold)return test;
  }
  return target;
 }
 function surfaces(t){
  const page=t.light?mix(t.base,'#ffffff',.31):mix(t.base,t.accent,.05);
  const card=t.light?'#ffffff':mix(page,t.text,.055);
  const chosen=mix(card,t.accent,.11);
  const backgrounds=[t.base,page,card,chosen];
  const weakest=c=>backgrounds.reduce((w,v)=>contrast(c,w)>contrast(c,v)?v:w,backgrounds[0]);
  const subtle=toward(mix(t.text,t.base,t.light?.35:.31),t.text,weakest(t.text),4.52);
  const mark=toward(mix(t.text,t.accent,t.light?.82:.48),t.text,weakest(t.text),4.52);
  const score=c=>contrast(c,weakest(c));
  return {page,card,chosen,subtle,mark,primary:score(t.text),secondary:score(subtle),score};
 }
 function accessibility(){
  const t=palette(theme),custom=desk.dataset.userColors==='true',s=surfaces(t);
  const on=contrast(t.accent,'#ffffff')>=4.5?'#ffffff':contrast(t.accent,'#10121b')>=4.5?'#10121b':'#000000';
  desk.style.setProperty('--on',on);
  // The original dark Linear theme has purpose-built ramps.
  const keep=t.name==='Linear'&&!t.light&&!custom&&state.accent==='auto';
  for(const n of [app,layer]){
   for(const [name,value] of Object.entries({'--m-hint':s.subtle,'--m-labelink':s.mark,'--m-label':toward(mix(t.text,t.base,.22),t.text,s.chosen)})){
    if(keep)n.style.removeProperty(name);else n.style.setProperty(name,value);
   }
  }
  for(const [name,value] of Object.entries({'--soft':s.subtle,'--muted':toward(mix(t.text,t.base,.23),t.text,s.chosen),'--legible-link':s.mark,'--focus':toward(t.accent,t.text,s.card,3)})){
   if(keep)desk.style.removeProperty(name);else desk.style.setProperty(name,value);
  }
 }
