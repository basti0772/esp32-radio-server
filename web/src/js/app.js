// 4r: local demonstration only. No transport or persistent state.
const $ = id => document.getElementById(id);
const paths = {
  radio:'M3 9h18v11H3z M3 9l15-6 M7 14h4 M7 17h2 M18 15a2 2 0 1 1-4 0 2 2 0 1 1 4 0',
  list:'M8 6h13M8 12h13M8 18h13 M3 6h.5M3 12h.5M3 18h.5',
  heart:'M12 21 3.4 12C-2 4 8 0 12 7c4-7 14-3 8.6 5Z',
  globe:'M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M2 12h20M12 2q-9 10 0 20 9-10 0-20',
  clock:'M3 11a9 9 0 1 1 2 7M3 5v6h6M12 7v5l3 2',
  system:'M3 4h18v13H3zM12 17v4M8 21h8',
  graph:'M2 12h5l3-9 4 18 3-9h5',arrow:'M4 12h16M14 6l6 6-6 6',
  sound:'M3 9h4l5-4v14l-5-4H3zM16 8q4 4 0 8M19 5q6 7 0 14',
  wifi:'M2 8q10-9 20 0M5 12q7-6 14 0M9 16q3-3 6 0M12 20h.1',
  play:'M7 4v16l13-8Z', stop:'M6 6h12v12H6z',
  prev:'M5 5v14M19 5 8 12l11 7z',next:'M19 5v14M5 5l11 7-11 7z',
  bars:'M4 11v4M8 6v13M12 3v18M16 9v8M20 6v12'
};
function icon(name) {
  const svg = document.createElementNS('http://www.w3.org/2000/svg','svg');
  const path = document.createElementNS(svg.namespaceURI,'path');
  svg.setAttribute('viewBox','0 0 24 24');
  svg.setAttribute('aria-hidden','true');
  for (const [k,v] of Object.entries({fill:'none',stroke:'currentColor','stroke-width':1.8,'stroke-linecap':'round','stroke-linejoin':'round'})) svg.setAttribute(k,v);
  path.setAttribute('d',paths[name]);
  svg.append(path);
  return svg;
}
function el(tag, text, cls='') {
  const node=document.createElement(tag);
  node.className=cls;
  node.textContent=text;
  return node;
}
document.querySelectorAll('[data-icon]').forEach(n=>n.append(icon(n.dataset.icon)));
const stations=[
  ['Nordwelle','NW','Indie Pop','Afterglow','Nova Lane','Northern Lights','MP3',192],
  ['Studio Rot','SR','Jazz','Late Train','Mira West','Night Session','AAC',128],
  ['Orbit FM','O','Electronic','Phase Shift','Modul 7','Signal','MP3',320],
  ['Blauklang','BK','Ambient','Blue Hour','Elia Reed','Tides','AAC',192],
  ['Puls 92','92','Pop','In Motion','June River','Daybreak','MP3',128],
  ['Klanggold','KG','Soul','Slow Sunday','Lina May','Sundown','MP3',256]
];
const pages=['Radio','Sender','Favoriten','Radio Browser','Verlauf','System','Diagnose'];
const favorites=new Set(stations.keys());
const history=[0];
let current=0, playing=true, view=0;
const nav=document.querySelector('nav');
pages.forEach((name,i)=>{
  const button=el('button',name);
  button.prepend(icon(Object.keys(paths)[i]));
  button.onclick=()=>openView(i);
  nav.append(button);
});
function openView(i) {
  view=i;
  [...nav.children].forEach((b,j)=>{
    if(i===j) b.setAttribute('aria-current','page');
    else b.removeAttribute('aria-current');
  });
  $('radio').hidden=i!==0;
  $('other').hidden=i===0;
  $('heading').textContent=pages[i];
  $('query').hidden=i!==3;
  render();
}
function select(i) {
  current=i;
  playing=true;
  history.unshift(i);
  history.length=Math.min(10,history.length);
  openView(0);
}
function row(i, key=0, log=false) {
  const [name,short,genre,title,artist]=stations[i];
  const b=el('button','',key?'':'row');
  if(key) b.append(el('small',key));
  b.append(el('i',short,'mark c'+i));
  const label=el('span',log?title:name,'keyName');
  if(!key) label.append(el('small',log?artist+' · '+name:genre));
  b.append(label);
  b.onclick=()=>select(i);
  b.setAttribute('aria-pressed',String(i===current));
  if(!key && current===i && playing) b.append(icon('bars'));
  return b;
}
function render() {
  const [name,,genre,title,artist,album,codec,rate]=stations[current];
  const fields={station:name,title,artist,album,codec,rate:rate+' kbit/s',state:playing?'Wiedergabe':'Gestoppt'};
  for(const [id,value] of Object.entries(fields)) $(id).textContent=value;
  $('meter').hidden=!playing;
  $('heart').setAttribute('aria-pressed',String(favorites.has(current)));
  $('play').setAttribute('aria-label',playing?'Stopp':'Wiedergabe starten');
  $('play').replaceChildren(icon(playing?'stop':'play'));
  const keys=[...favorites];
  $('keys').replaceChildren(...keys.map((i,k)=>row(i,k+1)));
  if(!keys.length) $('keys').textContent='Noch keine Favoriten';
  const first=current<5?[0,1,2,3,4]:[0,1,2,3,5];
  $('stations').replaceChildren(...first.map(i=>row(i)));
  if(!view) return;
  const results=$('results');
  results.replaceChildren();
  if(view>=5) {
    const lines=view===5?['ESP32-WROOM-32','Flash · 4 MiB','WLAN · −54 dBm']:
      ['Lokale Vorschau · keine Geräteverbindung','Steuerbefehle und Netzwerkabfragen sind deaktiviert.'];
    lines.forEach(t=>results.append(el('p',t)));
    return;
  }
  const ids=view===2?keys:view===4?history:[...stations.keys()];
  const q=view===3?$('query').value.trim().toLowerCase():'';
  for(const i of ids) {
    const s=stations[i];
    if((s[0]+' '+s[2]).toLowerCase().includes(q)) results.append(row(i,0,view===4));
  }
  if(!results.childElementCount) results.append(el('p',view===2?'Noch keine Favoriten':'Keine Treffer'));
}
$('all').onclick=()=>openView(1);
$('query').oninput=render;
$('heart').onclick=()=>{
  if(favorites.has(current)) favorites.delete(current);
  else favorites.add(current);
  render();
};
$('play').onclick=()=>{playing=!playing; render();};
$('next').onclick=()=>select((current+1)%stations.length);
$('prev').onclick=()=>select((current+stations.length-1)%stations.length);
$('volume').oninput=event=>{document.querySelector('output').value=event.target.value;};
openView(0);
