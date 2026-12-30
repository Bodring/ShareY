// Artwork is generated from the same role keys as the native editor. Window
// controls, logo, disclosure triangles and checks remain part of the chrome.
const [artPacks,windowsSymbols]=/*ART_PACKS*/;
let activePack=0;
const styleNames=[[0,'Классические'],[1,'Линейные'],[7,'Оптика'],[8,'Windows · Segoe'],[4,'Pixelarticons'],[5,'HackerNoon'],[6,'Retro 16']];
const masksByRole={scanAct:'copy-text',textAct:'copy-text',scrollAct:'tool-region-rectangle',history:'recent'};
const pictograms={qr:'M2 2h6v6H2zM12 2h6v6h-6zM2 12h6v6H2zM12 12h2v2h-2zM17 12v3h-2v3h-3M18 18h.1',clock:parts.clock,bolt:'M11 1 3 12h6l-1 7L17 8h-7l1-7Z',sliders:parts.sliders,scrollAct:'M3 5V2h14v3M3 15v3h14v-3M10 5v10m-3-3 3 3 3-3',scanAct:'M2 7V2h5m6 0h5v5M2 13v5h5m6 0h5v-5M6 7h8m-4 0v7'};
const blankArt='data:image/gif;base64,R0lGODlhAQABAAD/ACwAAAAAAQABAAACADs=';
function art(id,style,fixed=false){
 const attr='aria-hidden="true" data-art="'+id+'" data-style="'+style+'"'+(fixed?' data-fixed-style':'');
 const img=(url,cls='',extra='')=>`<img ${attr} class="ic${cls}" width="16" height="16" alt="" src="${url}" ${extra}>`;
 if(!style||['logo','tray'].includes(id)){
  if(adjunct[id])return img(adjunct[id],' k-art');
  return img(icons[id],/^tool-(?:arrow|line|text|blur|region-ellipse|region-freehand)$/.test(id)?' sy-tint':'');
 }
 const key=masksByRole[id]||id;
 if(style===8&&windowsSymbols[key])return `<span class="ic sy-symbol" ${attr}>&#${windowsSymbols[key]};</span>`;
 if(pictograms[id]&&!artPacks[style]?.[id]){
  const pixel=style>=4&&style<=6;
  return `<svg ${attr} class="ic sy-adj" viewBox="0 0 20 20" stroke="currentColor" fill="none" stroke-width="${pixel?2:1.65}" stroke-linecap="${pixel?'square':'round'}" stroke-linejoin="${pixel?'miter':'round'}" shape-rendering="${pixel?'crispEdges':'geometricPrecision'}"><path d="${pictograms[id]}"/></svg>`;
 }
 const url=artPacks[style]?.[key]||artPacks[1][key];
 if(!url)return art(id,0,fixed);
 if(style===6&&artPacks[6][key])return img(url,' sy-pixel');
 return img(blankArt,' sy-mask'+(style===4||style===5?' sy-pixel':''),`style="mask-image:url('${url}')"`);
}
function icon(id){
 if(!id)return '';
 if(id==='close')return atob(icons[id].split(',')[1]).replace('<svg ','<svg aria-hidden="true" ');
 if(adjunct[id]||icons[id]&&!parts[id])return art(id,activePack);
 return parts[id]?glyph(id):'';
}
function setIconPack(id){
 if(id===activePack)return;
 activePack=id;
 for(const img of all('#desk [data-art]:not([data-fixed-style])')){
  if(img.dataset.art==='logo'||img.dataset.art==='tray')continue;
  img.outerHTML=art(img.dataset.art,id);
 }
}
