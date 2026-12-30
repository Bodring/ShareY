 // The export template in Export.cs is the only source of application
 // information available on older files. Do not guess from window titles.
 const appCollator=new Intl.Collator('ru',{sensitivity:'base',numeric:true});
 const datePart=String.raw`(?:\d{4}-\d{2}-\d{2}|\d{2}\.\d{2}\.\d{4}|(?:19|20)\d{6})`;
 const timePart=String.raw`(?:[0-2]\d-[0-5]\d-[0-5]\d(?:-\d{3})?|[0-2]\d[0-5]\d[0-5]\d)`;
 const suffixPart=String.raw`(?:[a-zA-Z0-9]{4}(?:[a-zA-Z0-9]{2}){0,4}|[a-zA-Z0-9]{16})`;
 const legacyPattern=new RegExp('^(.{1,80}?)[_ .-]('+datePart+'(?:[_ .-]'+timePart+')?(?:[_ .-]'+suffixPart+')?|'+timePart+'(?:[_ .-]'+suffixPart+')?|'+suffixPart+')$','u');
 const hasSequence=new RegExp('^(?:'+datePart+'|'+timePart+')$');
 function appName(f){
  if(f.type)return '';
  const base=f.name.replace(/\.(jpe?g|png)$/i,'').replace(/ — разметка(?: \(\d+\))?$/,'').replace(/ \(\d+\)$/,'');
  const m=legacyPattern.exec(base);
  if(!m||hasSequence.test(m[1])||!/\p{L}/u.test(m[1])||/^ShareY$/i.test(m[1]))return '';
  if(/^[a-z0-9]+$/i.test(m[2])&&!hasSequence.test(m[2])){
   if(!/\d/.test(m[2])&&(!/[a-z]/.test(m[2])||!/[A-Z]/.test(m[2])))return '';
   if(/^\d+$/.test(m[2]))return '';
  }
  return m[1].trim();
 }
 function appIndex(records){
  const bins=new Map();
  for(const f of records){
   const label=appName(f),key=label.toLowerCase();
   if(!bins.has(key))bins.set(key,{key,label:label||'Без приложения',files:[]});
   bins.get(key).files.push(f);
  }
  const grouped=[...bins.values()].sort((a,b)=>Number(!a.key)-Number(!b.key)||appCollator.compare(a.key,b.key));
  const rows=[];
  for(const group of grouped)for(const f of group.files)rows.push(f);
  return rows;
 }
 function appDay(f){
  const time=f.created?new Date(f.created):new Date(Date.now()-86400000*f.day);
  return time.toLocaleDateString(i18n.fmt(),{day:'numeric',month:'short'}).replace(/\.$/,'');
 }
