'use strict';
// The page around the simulated device: starts it, lets time pass, passes requests on and shows its surroundings.
// The web interface itself runs unchanged in the frame (frame.js).
(()=>{
const $=i=>document.getElementById(i),W=window.DEMO_WORDS,OWN=0x1f0000,FIRST=0x10000,HOTSPOT='4.3.2.1',PASSWORD='venta-esphome';
let lang='en';const t=k=>W[lang]&&W[lang][k]||k,fill=(k,...v)=>v.reduce((s,x,i)=>s.replace('$'+(i+1),x),t(k));
const wait=ms=>new Promise(r=>setTimeout(r,ms)),make=window.ventaDevice;

// ---- The device
let M=null,program=null,cookies={},busy=false,off=true,dev={},files=new Map();
const call=(f,r,types,args)=>M.ccall(f,r,types,args),get=k=>call('demo_get','number',['string'],[k]),set=(k,v)=>M&&call('demo_set',null,['string','number'],[k,v]),run=ms=>call('demo_run',null,['number'],[ms]);
const ip=()=>{const n=call('demo_ip','number',[],[]);return [24,16,8,0].map(x=>n>>>x&255).join('.')};
async function boot(reset){
  program=program||await WebAssembly.compileStreaming(fetch('device.wasm')).catch(async()=>WebAssembly.compile(await(await fetch('device.wasm')).arrayBuffer()));
  M=await make({instantiateWasm:(i,done)=>{WebAssembly.instantiate(program,i).then(x=>done(x,program));return {}}});
  let keep=0;if(dev.keep){keep=M._malloc(16384);M.HEAPU8.set(dev.keep,keep)}
  call('demo_start',null,Array(8).fill('number'),[+(dev.model=='known'),+dev.replaced,+dev.home,reset,dev.crashes||0,dev.replaced?dev.next:OWN,dev.next,keep]);
  if(keep)M._free(keep);cookies={};surroundings();off=false;
}
const store=()=>{const at=call('demo_settings','number',[],[]);dev.keep=M.HEAPU8.slice(at,at+16384);dev.next=get('next')?OWN:FIRST};
// A request as the browser would send it. null: nobody answers.
function http(method,path,{host,hotspot,headers={},body=''}={}){
  if(!M||off)return null;
  const bytes=typeof body=='string'?new TextEncoder().encode(body):body,at=M._malloc(bytes.length||1);M.HEAPU8.set(bytes,at);
  const head=[`${method} ${path} HTTP/1.1`,'Host: '+host,...(method=='POST'?['Origin: http://'+host]:[]),'Cookie: '+(cookies[host]||''),'User-Agent: '+navigator.userAgent.slice(0,390),'Accept-Language: '+lang,'Content-Length: '+bytes.length,...Object.entries(headers).map(([k,v])=>k+': '+v)].join('\r\n')+'\r\n';
  const p=call('demo_request','number',['string','number','number','number'],[head,at,bytes.length,+!!hotspot]);M._free(at);if(!p)return null;
  const all=M.HEAPU8.slice(p,p+call('demo_reply_size','number',[],[]));let e=0;while(!(all[e]==13&&all[e+1]==10&&all[e+2]==13&&all[e+3]==10))++e;
  const h=new TextDecoder().decode(all.subarray(0,e)),k=/^Set-Cookie: (venta=[^;]*)/m.exec(h);if(k)cookies[host]=k[1];
  return {status:+h.slice(9,12),head:n=>(new RegExp('^'+n+': (.*)$','m').exec(h.replace(/\r/g,''))||[])[1]||'',bytes:all.subarray(e+4),text(){return new TextDecoder().decode(this.bytes)}};
}

// ---- Where the browser of the visitor is
const web={hotspot:false,host:'',hash:'',search:'',page:'app'};
const frame=$('frame'),show=()=>{$('url').textContent=web.page=='portal'?t('Sign-in window of the hotspot'):'http://'+web.host+(web.page=='dash'?':8080/':'/');$('open').hidden=web.page=='app';$('open').textContent=t(web.page=='dash'?'Back to the web interface':'Open http://4.3.2.1')};
const load=()=>{hear=null;web.page='app';show();frame.removeAttribute('srcdoc');frame.src='app.html?'+Date.now()};
const dashboard=()=>{web.page='dash';show();frame.removeAttribute('srcdoc');frame.src='dash.html?'+Date.now()};
function portal(){
  const r=http('GET','/open',{host:HOTSPOT,hotspot:true});if(!r)return load();
  web.page='portal';show();frame.srcdoc=r.text().replace('href="/app.css"','href="app.css"').replace('src="/portal.js"','src="portal.js"').replace('<head>','<head><base href="'+new URL('./',location.href)+'">');
}
function join(hotspot){web.hotspot=hotspot;web.hash=web.search='';web.host=hotspot?HOTSPOT:ip();cover(null);if(hotspot)portal();else load()}
const reachable=()=>!off&&(web.hotspot?get('hotspot'):get('home')&&web.host==ip());

// ---- The page of ESPHome gets its messages as they come. After a restart it connects again by itself, as a browser does.
let hear=null,connected=false;
function talk(){
  if(!hear){if(connected){connected=false;call('demo_dash_close',null,[],[])}return}
  if(!connected){if(!reachable()||!call('demo_dash_open','number',['number'],[+web.hotspot]))return;connected=true;hear('open')}
  else if(!reachable()){hush();return}
  for(const x of call('demo_dash_events','string',[],[]).split('\x1e'))if(x){const [type,data]=x.split('\x1f');hear(type,data)}
}
function hush(){if(connected){connected=false;if(hear)hear('error')}}

// ---- Covers over the frame: restart, other network, Venta Original Firmware
let covered='',lost=0,seen='';
function cover(id,title,text,...acts){
  if(id===covered)return;covered=id;const c=$('cover');c.hidden=!id;frame.inert=!!id;if(!id)return;
  c.innerHTML=`<div class="box"><h2></h2><p></p><div class="acts"></div></div>`;c.querySelector('h2').textContent=t(title);c.querySelector('p').textContent=text;
  if(!acts.length)c.querySelector('.box').insertAdjacentHTML('afterbegin','<i class="spin"></i>');
  acts.forEach(([l,f],i)=>{const b=document.createElement('button');b.textContent=t(l);b.className=i?'btn':'btn main';b.onclick=f;c.querySelector('.acts').append(b)});
}
function watch(){
  if(off||busy)return;
  if(reachable()){lost=0;if(['lost','hot','cold','moved'].includes(covered))cover(null);return}
  if(seen!=ip()){seen=ip();lost=0}
  if(++lost<25)return; // a short gap is normal
  if(lost<150&&get('home')){const r=http('GET','/state',{host:ip()}),a=r&&r.status==200&&JSON.parse(r.text()).address_saved;if(a&&a!=ip())return} // the fixed address follows in a moment
  if(!web.hotspot&&get('hotspot'))cover('hot','The device now has its own Wi-Fi',t('It is no longer in your home network. Its hotspot is called “Venta-…”. A phone or computer has to join it first.'),['Join the hotspot',()=>join(true)]);
  else if(web.hotspot&&get('home'))cover('cold','The hotspot is off',t('The device is in the Wi-Fi again. Your phone or computer has to go back there too.'),['Back to the Wi-Fi',()=>join(false)]);
  else if(get('home')&&web.page!='portal')cover('moved','The device has another address',fill('It now answers at $1.','http://'+ip()+'/'),['Open this address',()=>{const d=web.page=='dash';join(false);if(d)dashboard()}]);
  else cover('lost','The device is connecting',t('This can take a moment.'));
}

// ---- Restart, power, update
async function restart(reset,cut){
  if(busy)return;busy=true;hush();store();dev.crashes=cut?0:get('crashes');off=true;hold(0);
  cover('boot',cut?'The device has no power':'The device is restarting',t(cut?'The plug goes back in right away.':'On a real device this takes about 30 seconds.'));
  await wait(cut?2500:3500);
  if(!dev.replaced&&dev.next==FIRST){M=null;busy=false;
    cover('original','The Venta Original Firmware is running now',t('This page and all new functions are gone, as on a real device. The demo does not contain the Venta Original Firmware.'),['Install the Venta ESPHome Firmware again',again],['Start over',()=>scene($('scene').value)]);return}
  await up(reset);
}
async function up(reset){await boot(reset);run(3000);busy=false;lost=0;cover(null);if(web.page=='portal'||web.hotspot&&!get('hotspot')&&get('home'))web.hotspot=false;if(!web.hotspot)web.host=ip();web.hash=web.search='';if(!get('home')&&!web.hotspot)run(12000);if(web.page=='dash')show();else load()}
async function again(){busy=true;dev.next=OWN;cover('boot','The device is restarting',t('On a real device this takes about 30 seconds.'));await wait(1500);await up(3)}
async function update(){
  if(busy||off)return;const r=call('demo_update','number',[],[]);
  if(!r){note('The device refused the update. The log says why:',call('demo_reason','string',[],[]));return}
  dev.replaced=true;note('The device received the update and restarts.');await wait(2500);if(!off)await restart(3);
}
const here=()=>({host:get('home')?ip():HOTSPOT,hotspot:!get('home')});

// ---- Starting points
const post=(p,b)=>{const r=http('POST',p,{...here(),headers:{'Content-Type':'application/x-www-form-urlencoded'},body:b});return r&&r.text()},state=()=>JSON.parse(http('GET','/state',here()).text());
async function scene(name){
  if(busy)return;busy=true;off=true;hear=null;connected=false;cover('boot','The demo is starting',t('The firmware is loaded into your browser.'));note();files.clear();
  dev={model:name=='other'?'other':'known',home:name!='hotspot',replaced:false,next:OWN};
  for(const i of['dry','lid','top','blocked'])$(i).checked=false;$('humidity').value=43;$('temperature').value=22.5;
  try{
    await boot(1);run(3000);
    if(name=='ready'||name=='updated'){
      post('/login','password='+PASSWORD);const f=()=>'token='+state().form;
      post('/setup/model',f()+'&model=AH510');run(2500);post('/setup/stay',f()+'&value=2&accept=lasting');run(75000);
      call('demo_past',null,[],[]);post('/control','k=resume&v=1');
      if(name=='updated'){post('/setup/overwrite',f()+'&value=2&accept=without-backup&password='+PASSWORD);run(1000);if(call('demo_update','number',[],[])){store();dev.replaced=true;dev.next=FIRST;await boot(3);run(75000);call('demo_past',null,[],[])}}
      post('/control','k=mode&v=2');run(20000);cookies={};
    }
    if(name=='hotspot')run(70000);
  }catch(e){busy=false;cover('fail','The demo could not start',t('Please try a current version of Chrome, Edge, Firefox or Safari.'));throw e}
  busy=false;lost=0;last=performance.now();cover(null);const h=!get('home')&&!!get('hotspot');web.hotspot=h;web.host=h?HOTSPOT:ip();web.hash=web.search='';
  document.body.dataset.scene=name;if(h)portal();else load();
}

// ---- Surroundings
const surroundings=()=>{for(const i of['dry','lid','top','blocked'])set(i,+$(i).checked);set('humidity',+$('humidity').value);set('temperature',+$('temperature').value)};
for(const i of['dry','lid','top','blocked'])$(i).onchange=()=>set(i,+$(i).checked);
for(const i of['humidity','temperature'])$(i).oninput=()=>set(i,+$(i).value);
let holding=0;function hold(ms){holding=ms;$('hold').classList.toggle('on',ms>0)}
$('hold').onclick=()=>{if(off||busy)return;hold(12000);set('hold',12000)};
$('cut').onclick=()=>{if(!off)restart(1,true)};$('update').onclick=update;$('cleaning').onclick=()=>set('cleaning',1);
for(const b of document.querySelectorAll('[data-min]'))b.onclick=async()=>{
  if(off||busy)return;const all=+b.dataset.min*60000;b.classList.add('on');
  for(let i=0;i<all&&!get('restart');i+=30000){run(Math.min(30000,all-i));if(i%600000==0)await wait(0)}
  b.classList.remove('on')};
$('scene').onchange=e=>scene(e.target.value);$('over').onclick=()=>scene($('scene').value);
$('reload').onclick=()=>{if(covered)return;if(web.page=='dash'){hear=null;talk();dashboard();return}web.hash=web.search='';load()};$('open').onclick=()=>{if(web.page!='dash')web.hash='';load()};
function note(k,extra){const n=$('note');n.hidden=!k;n.dataset.k=k||'';n.querySelector('p').textContent=k?t(k)+(extra?' '+extra:''):''}
$('note').querySelector('button').onclick=()=>note();
const dialog=(title,text)=>{const d=$('text');d.querySelector('h2').textContent=t(title);d.querySelector('pre').textContent=text;d.showModal()};
$('text').querySelector('button').onclick=()=>$('text').close();

// ---- What the frame may ask for
window.ventaDemo={web,
  async http(method,path,o={}){await wait(60);return this.now(method,path,o)},
  go(url){const u=new URL(url);web.host=u.host;web.hash=u.hash;web.search=u.search;load()},
  lang(l){if(l!=lang)language(l,true)},
  link(a){const h=a.getAttribute('href')||'';
    if(h=='/venta/diagnostics'){const r=this.now('GET',h);if(r)dialog('Live raw data',r.text());return true}
    if(/:8080\//.test(h)){web.hash='';dashboard();return true}
    if(/issues\/new/.test(h)){note('On a real device this opens a request on GitHub with the report filled in. The demo does not open it, because its report is invented.');return true}
    if(/setup\.html/.test(h)){note('On a real device this opens the installation page, where the ESPHome configuration for this device is created.');return true}
    return false},
  now(method,path,o={}){return !web.hotspot&&web.host!=ip2()?null:http(method,path,{host:web.host,hotspot:web.hotspot,...o})},
  listen(f){if(hear&&f){hear=null;talk()}hear=f},
  async dash(method,path){await wait(60);
    if(!M||off||!reachable())return null;const u=new URL(path,'http://x/'),[domain,name,action='']=u.pathname.slice(1).split('/').map(decodeURIComponent);
    const status=call('demo_dash','number',['string','string','string','string','number'],[domain,name||'',action,u.searchParams.get('value')??u.searchParams.get('option')??'',+web.hotspot]);
    return status?{status,text:call('demo_dash_reply','string',[],[])}:null},
  download(path,body){const r=this.now('POST',path,{headers:{'Content-Type':'application/x-www-form-urlencoded'},body});if(!r)return;
    if(r.status!=200){const u=new URL(r.head('Location')||'/','http://'+web.host);web.search=u.search;web.hash=u.hash;load();return}
    if(/report/.test(path)){dialog('Technical report',r.text());return}
    const name=(/filename="([^"]*)"/.exec(r.head('Content-Disposition'))||[])[1];files.set(name,r.bytes.slice());
    note('The backup is ready. The demo does not save it on your computer, but you can choose it when the backup is checked.')},
  choose(done){const d=$('files'),l=d.querySelector('div');l.textContent='';
    if(!files.size)l.append(Object.assign(document.createElement('p'),{textContent:t('There is no backup yet. Download one first, further up on this page.')}));
    for(const [n,b] of files){const x=Object.assign(document.createElement('button'),{textContent:n,className:'btn'});x.onclick=()=>{d.close();done(n,b)};l.append(x)}
    d.showModal()}};
const ip2=()=>M&&!off?ip():'';
$('files').querySelector('.close').onclick=()=>$('files').close();

// ---- Language and clock
function language(l,quiet){
  lang=W[l]||l=='en'?l:'en';document.documentElement.lang=$('lang').value=lang;try{localStorage.setItem('lang',lang)}catch(e){}
  for(const e of document.querySelectorAll('[data-t]'))e.textContent=t(e.dataset.t);for(const e of document.querySelectorAll('[data-al]'))e.setAttribute('aria-label',t(e.dataset.al));
  for(const a of document.querySelectorAll('[data-home]'))a.href='../';show();note();
  if(!quiet){const s=frame.contentDocument&&frame.contentDocument.getElementById('lang');if(s&&s.value!=lang){s.value=lang;s.dispatchEvent(new Event('change'))}if(web.page=='portal'&&!off)portal()}
  const c=covered;if(c&&['hot','cold','moved','lost'].includes(c)){covered='';lost=25}
}
$('lang').onchange=e=>language(e.target.value);
let last=0;
setInterval(()=>{
  const now=performance.now(),ms=Math.min(3000,now-last);last=now;if(off||busy||!M)return;
  run(ms);if(holding)hold(Math.max(0,holding-ms));
  if(get('restart')){restart(3);return}
  watch();talk();
  const s=get('stage'),n=(v,d)=>v.toLocaleString(lang,{maximumFractionDigits:d,minimumFractionDigits:d});
  $('spin').setAttribute('class','fan s'+s);$('speed').textContent=t(['The fan stands still','The fan runs at low speed','The fan runs at medium speed','The fan runs at high speed'][s]);
  $('air').textContent=n(get('humidity'),0)+' %';$('warm').textContent=n(get('temperature'),1)+' °C';
},100);
let first='en';try{first=localStorage.getItem('lang')||(navigator.languages||[navigator.language||'en']).map(x=>x.slice(0,2)).find(x=>x=='en'||W[x])||'en'}catch(e){}
language(first,true);scene('ready');
})();
