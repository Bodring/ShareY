// Look up visible messages at the view boundary. The source language stays
// stable in native IDs, file paths, shortcut data and preference values.
const i18n=(()=>{
 const words=/*UI_WORDS*/;
 const tags=['ru','en','de','es','fr','zh-CN'];
 const original=new WeakMap(),translations=new Map();
 const free='[translate=no],.g-caption b,.g-name,.g-path h2,.vx-thumb,.vx-name,.own-theme .trim,.source-name [data-window-title],.match-file .trim,.slot-summary b,.g-album .trim,[data-g-save] .trim,[data-library] .trim,[data-appearance=language] option,[data-opt=windowMenu] .trim,.va-text,textarea,pre,script,style,[contenteditable=true]';
 const attrs=['title','aria-label','aria-description','aria-valuetext','placeholder','alt','data-tip'];
 const cyr=/[А-ЯЁа-яё]/;
 let index=0;
 const fmt=()=>tags[index];
 function direct(s){return index&&words[s]?.[index-1]||s}
 function piece(s){
  if(!index||!s||!cyr.test(s))return s;
  const match=direct(s);if(match!==s)return match;
  const value=s.trim(),key=value.replace(/[\s…!.,:]+$/u,'');
  let out=direct(value);
  if(out!==value)return s.replace(value,()=>out);
  if(key!==value&&direct(key)!==key)return s.replace(key,()=>direct(key));
  const d=value.replace(/^[0-9×%–.+−→# ∶/]+|[0-9×%–.+−→# ∶/]+$/gu,'').trim();
  if(d&&d!==value&&direct(d)!==d)return s.replace(d,()=>direct(d));
  return s;
 }
 function t(raw){
  if(!index||!raw||!cyr.test(raw))return raw;
  const literal=direct(raw.trim());if(literal!==raw.trim())return raw.replace(raw.trim(),()=>literal);
  if(/(?:[a-zA-Z]:\\|https?:\/\/|\\\\|[\wа-яё]\.(?:png|jpe?g|bmp|webp|gif|mp4|sharey|svg|pdf|ini|exe)(?:$|[, ]))/i.test(raw)&&raw!=='Северное сияние · декабрь 2026.png')return raw;
  const cached=translations.get(raw);if(cached)return cached;
  let out=piece(raw);
  if(out===raw&&raw.length<=1200){
   out=raw.split(/(\s*·\s*|\s*→\s*|\s*—\s*|\s*\n\s*|[«»]|\s+•\s+)/u).map(piece).join('');
   if(cyr.test(out)){
    out=out.replace(/[А-ЯЁа-яё]+(?:[- ][А-ЯЁа-яё]+)*/g,k=>direct(k));
   }
  }
  if(out!==raw&&translations.size<1600)translations.set(raw,out);
  return out;
 }
 function set(node,key,text){
  if(!text)return;
  let saved=original.get(node);
  const prev=saved?.[key],source=prev&&prev.last===text?prev.source:text;
  if(!prev&&!cyr.test(source))return;
  const value=t(source);
  if(value===text)return;
  if(!saved){saved=Object.create(null);original.set(node,saved)}
  saved[key]={source,last:value};
  if(key===':text'){
   const p=node.parentElement;
   if(p?.tagName==='OPTION'&&!p.hasAttribute('value'))p.value=source;
   node.nodeValue=value;
  }else node.setAttribute(key,value);
 }
 function localize(node){
  if(node.nodeType===3){
   if(!node.nodeValue||node.parentElement?.closest(free))return;
   set(node,':text',node.nodeValue);return;
  }
  if(node.nodeType!==1||node.matches(free))return;
  if(node.hasAttributes())for(const key of attrs)if(node.hasAttribute(key))set(node,key,node.getAttribute(key));
  if(['IMG','INPUT','SVG','VIDEO','CANVAS'].includes(node.tagName))return;
  for(let n=node.firstChild;n;n=n.nextSibling)localize(n);
 }
 const observer=new MutationObserver(records=>{
  const updates=new Set();
  for(const r of records){
   if(r.type==='attributes'){
    if(!r.target.closest(free))set(r.target,r.attributeName,r.target.getAttribute(r.attributeName));
   }else if(r.type==='characterData')updates.add(r.target);
   else for(const n of r.addedNodes)updates.add(n);
  }
  for(const n of updates)if(n.isConnected&&!updates.has(n.parentNode)&&!n.parentElement?.closest(free))localize(n);
 });
 function choose(id){
  if(!tags[id])id=0;
  document.documentElement.lang=tags[id];
  if(index===id)return;
  observer.disconnect();index=id;translations.clear();
  localize(desk);
  if(index)observer.observe(desk,{childList:true,subtree:true,characterData:true,attributes:true,attributeFilter:attrs});
  deskPages?.finder?.localeChanged?.();
  requestAnimationFrame(()=>deskPages?.syncFinderHint());
 }
 // Insert numbers and user text after translation so a window name never
 // becomes a dictionary key or changes a message's sentence structure.
 const fill=(source,values)=>t(source).replace(/\{(\w+)\}/g,(s,k)=>Object.hasOwn(values,k)?String(values[k]):s);
 return {choose,fmt,t,fill,id:()=>index};
})();
