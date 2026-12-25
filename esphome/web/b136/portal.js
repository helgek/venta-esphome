'use strict';
document.getElementById('copy').onclick=e=>{const a=document.getElementById('address');a.select();let ok=false;try{ok=document.execCommand('copy')}catch(x){}e.target.textContent=ok?e.target.dataset.ok:e.target.dataset.no};
