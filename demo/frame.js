'use strict';
// Runs before the web interface of the firmware and leads everything that would go over the network to the
// simulated device in the page around it. The interface gets these stand-ins as parameters (page.py).
const demo=parent.ventaDemo,web=demo.web;
window.demoLocation={get hostname(){return web.host},get hash(){return web.hash},get search(){return web.search},get href(){return 'http://'+web.host+'/'+web.hash},set href(u){demo.go(u)}};
window.demoHistory={replaceState(a,b,u){const x=new URL(u,'http://'+web.host+'/');web.hash=x.hash;web.search=x.search}};
window.demoFetch=async(u,o={})=>{const r=await demo.http(o.method||'GET',u,{headers:o.headers,body:o.body});if(!r)throw new TypeError('No connection');return {ok:r.status>=200&&r.status<300,status:r.status,json:async()=>JSON.parse(r.text()),text:async()=>r.text()}};
window.DemoRequest=class{
  constructor(){this.upload={};this.head={};this.responseText=''}open(m,u){this.m=m;this.u=u}setRequestHeader(k,v){this.head[k]=v}
  async send(file){const b=new Uint8Array(await file.arrayBuffer());for(let i=1;i<=20;++i){await new Promise(r=>setTimeout(r,90));if(this.upload.onprogress)this.upload.onprogress({loaded:b.length*i/20,total:b.length})}
    const r=demo.now(this.m,this.u,{headers:this.head,body:b});if(r)this.responseText=r.text();this.onloadend()}};
addEventListener('submit',e=>{const f=e.target;if(!('file' in f.dataset))return;e.preventDefault();const body=new URLSearchParams(new FormData(f)).toString();setTimeout(()=>demo.download(f.getAttribute('action'),body),400)});
addEventListener('click',e=>{const a=e.target.closest&&e.target.closest('a[href]');if(a&&demo.link(a)){e.preventDefault();return}
  const i=e.target;if(i.type=='file'){e.preventDefault();demo.choose((n,b)=>{const d=new DataTransfer();d.items.add(new File([b],n));i.files=d.files;i.dispatchEvent(new Event('change',{bubbles:true}))})}},true);
addEventListener('change',e=>{if(e.target.id=='lang')demo.lang(e.target.value)});
