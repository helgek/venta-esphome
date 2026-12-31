'use strict';
// Runs before the page of ESPHome, which is unchanged, and leads its requests to the simulated device.
(()=>{
const demo=parent.ventaDemo,own=location.pathname;
window.EventSource=class extends EventTarget{constructor(){super();this.readyState=0;demo.listen((type,data)=>{this.readyState=type=='error'?0:1;this.dispatchEvent(type=='error'?new Event(type):new MessageEvent(type,{data}))})}close(){this.readyState=2;demo.listen(null)}};
window.fetch=async(u,o={})=>{const r=await demo.dash(o.method||'GET',u.startsWith(own)?u.slice(own.length):u);if(!r)throw new TypeError('No connection');return {ok:r.status==200,status:r.status,json:async()=>JSON.parse(r.text),text:async()=>r.text}};
// The logo leads to esphome.io: in a tab of its own, not inside the demo.
addEventListener('click',e=>{const a=e.composedPath().find(x=>x.tagName=='A');if(a&&/^http/.test(a.getAttribute('href')||'')){a.target='_blank';a.rel='noopener'}else if(a)e.preventDefault()},true);
})();
