"""Build one offline preview page from the real files plus sample data. No device access."""
import json,sys
from pathlib import Path
d=Path(__file__).parent
h=(d/'index.html').read_text()
mock=r'''
document.addEventListener('submit',e=>{if('file' in e.target.dataset)e.preventDefault()},true);
const CL=[{type:'iPhone',os:'iOS 26.2',browser:'Safari',ip:'4.3.2.2',mac:'6A:1F:0C:52:3A:7F',rssi:-48,phy:'802.11n (Wi-Fi 4)',since:260,self:true},{type:'Android',os:'Android',browser:'Chrome 143',ip:'4.3.2.3',mac:'D2:77:41:0E:C1:09',rssi:-66,phy:'802.11n (Wi-Fi 4)',since:130},{type:'',ip:'4.3.2.4',mac:'3C:22:FB:90:55:E2',rssi:-79,phy:'802.11g (Wi-Fi 3)',since:65}];
const D={temperature:23.4,humidity:46.3,mode:'Manual',stage:1,target:50,brightness:2,dim:false,sleep_display:2,identity:'known',risk:false,wifi_source:'original',clients:[],report:'# Compatibility report\n\n- Model on the label: please add\n- Original firmware: version 1.0.2.1 (not recognised)\n- Program check sum (SHA-256): 5e1f…c07a\n- Chip: ESP32, revision 3, 4 MB flash\n- Memory layout: same as AH510\n- Replacement software: B137\n- Controls: locked\n\nExample data for the preview.',service_days:8.2,service_due:false,water:false,error:'None',network:'Connected to Home Assistant',climate_ok:true,observed_stage:0,preview_stage:1,fan:'ready',restart:false,restart_every:5,pwm:true,can_return:true,refill:'Checked while the fan runs',model:'AH510 confirmed',last:'Accepted',visible:true,payload:'3FC0228B01',lit:'3FC0228B01',steady:'3FC0228B01',known:'MeinWLAN',original_network:'MeinWLAN',hotspot_manual:true,link:{ssid:'MeinWLAN',ip:'192.168.1.74',mac:'02:00:00:00:00:01',gateway:'192.168.1.1',dns:'192.168.1.1',bssid:'C8:0E:14:01:02:03',phy:'802.11n (Wi-Fi 4)',auth:'WPA2',rssi:-57,channel:6},panel:'Active',trial:'B137',token:'565342010101320102000000cf0dfd70',return_minutes:27,hotspot:false,unlocked:false,default_password:true,confirm_model:false,form:'x'};
window.fetch=async(u,o)=>{if(u.startsWith('/lang/')){const l=u.slice(6,8),k=Object.keys(LANG.de);return{ok:true,json:async()=>l=='en'?k:k.map(x=>LANG[l][x])}}
 if(o&&o.method&&u!='/control'){await new Promise(r=>setTimeout(r,500));const f=new URLSearchParams(o.body);let ok=true,m='';
 if(u=='/login'){ok=D.unlocked=f.get('password')=='venta-esphome';if(!ok)m='Wrong password.'}
 else if(u=='/setup/password'){ok=f.get('password')==f.get('repeat');if(ok)D.default_password=false;m=ok?'Password changed.':'The two passwords are not the same.'}
 else if(u=='/setup/risk')D.risk=f.get('value')=='1';else if(u=='/setup/model')D.confirm_model=false;
 else if(u=='/setup/hotspot'){D.hotspot=true;D.clients=CL;m='The hotspot starts. Connect to “Venta-…” now.'}
 else if(u=='/setup/wifi'){D.hotspot=false;D.clients=[];D.wifi_source='form';m='The Wi-Fi symbol blinks while the device connects.'}
 else if(u=='/setup/return')m='Restarting…';
 return{ok:true,json:async()=>({ok,m})}}await new Promise(r=>setTimeout(r,o&&o.method?350:20));
 if(o&&o.method){const q=new URLSearchParams(o.body),k=q.get('k'),v=+q.get('v');if(k=='mode')D.mode=['Off','Manual','Automatic','Sleep'][v];else if(k=='dim'||k=='restart')D[k]=!!v;else if(k=='service'){D.service_days=14;D.service_due=false}else{D[k]=v;if(k=='stage'&&D.observed_stage)D.observed_stage=v}}
 if(!(o&&o.method))for(const c of D.clients){c.since+=3;c.rssi=Math.max(-88,Math.min(-42,c.rssi+Math.round(Math.random()*4-2)))}
 return{ok:true,json:async()=>JSON.parse(JSON.stringify(D))}};
document.addEventListener('click',e=>{const a=e.target.closest('a');if(a){e.preventDefault();say(t('Preview: this link does not open here.'))}
 const p=e.target.dataset.p;if(!p)return;if(p=='net'){D.hotspot=!D.hotspot;D.clients=D.hotspot?CL:[]}else if(p=='water')D.water=!D.water;else if(p=='model')D.confirm_model=!D.confirm_model;else if(p=='service'){D.service_due=!D.service_due;D.service_days=D.service_due?0:8.2}else if(p=='run')D.observed_stage=D.observed_stage?0:D.stage;else if(p=='unknown'){D.identity=D.identity=='known'?'unknown':'known';D.risk=false}fetch('/state').then(r=>r.json()).then(x=>{s=x;draw(true)})});
document.body.insertAdjacentHTML('afterbegin','<div style="background:#12302c;color:#fff;padding:.5rem 1rem;font-size:.85rem"><b>Vorschau '''+(sys.argv[2] if len(sys.argv)>2 else '')+r''' mit Beispieldaten.</b> Umschalten: <button data-p="net" style="min-height:0;padding:.2rem .6rem">Heimnetz / Hotspot</button> <button data-p="water" style="min-height:0;padding:.2rem .6rem">Wasser leer</button> <button data-p="service" style="min-height:0;padding:.2rem .6rem">Reinigung fällig</button> <button data-p="run" style="min-height:0;padding:.2rem .6rem">Lüfter läuft</button> <button data-p="model" style="min-height:0;padding:.2rem .6rem">Modell unbestätigt</button> <button data-p="unknown" style="min-height:0;padding:.2rem .6rem">Unbekanntes Modell</button> Passwort: venta-esphome</div>');
'''
h=h.replace('<link rel="stylesheet" href="/app.css">','<style>'+(d/'app.css').read_text()+'</style>')
h=h.replace('<script src="/app.js"></script>','<script>const LANG='+json.dumps({f.stem:json.loads(f.read_text()) for f in (d/'lang').glob('*.json')},ensure_ascii=False).replace('<','\\u003c')+';'+mock+(d/'app.js').read_text()+'</script>')
Path(sys.argv[1]).write_text(h)
