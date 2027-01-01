// Clicks through the finished demo in build/demo. Usage: node demo/test.js <address> [part ...]
// Needs Playwright; BROWSER_CHANNEL=chrome uses an installed Chrome. Parts: control settings network starts dashboard
const {chromium}=require('playwright');const [,,base,...parts]=process.argv;let bad=0,n=0;
const ck=(name,ok,info='')=>{++n;if(!ok){++bad;console.log('FAIL',name,typeof info=='string'?info:JSON.stringify(info))}};
const visit=async(browser,scene)=>{
  const p=await browser.newPage({viewport:{width:1280,height:1000},locale:'de-DE'}),errors=[];p.setDefaultTimeout(6000);p.on('pageerror',e=>errors.push(String(e)));p.on('request',r=>{if(!r.url().startsWith(base)&&!/^(blob|data|about)/.test(r.url()))errors.push('leaves the page: '+r.url())});
  await p.goto(base);const f=p.frameLocator('#frame'),h={p,f,errors};
  h.state=()=>p.evaluate(()=>{const r=ventaDemo.now('GET','/state');return r?JSON.parse(r.text()):null});
  h.till=async(name,test,ms=9000)=>{const e=Date.now()+ms;let v;for(;;){v=await test().catch(()=>0);if(v||Date.now()>e)break;await p.waitForTimeout(80)}ck(name,v,await h.state());return v};
  h.is=(name,test,ms)=>h.till(name,async()=>test(await h.state()||{}),ms);
  h.text=(sel,re,ms)=>h.till(sel+' '+re,async()=>re.test(await f.locator(sel).innerText({timeout:300})),ms);
  h.cover=re=>h.till('cover '+re,async()=>re.test(await p.innerText('#cover',{timeout:300})));h.free=()=>h.till('cover gone',async()=>!await p.isVisible('#cover'),15000);
  h.fold=async id=>{const b=f.locator(`button[data-fold="${id}"]:visible`).first();if(await b.getAttribute('aria-expanded')!='true')await b.click()};
  h.login=async(pw='venta-esphome')=>{await f.locator('[data-tab=settings]').click();await f.locator('[name=password]').first().fill(pw);await f.locator('form[action="/login"] button').click()};
  h.send=async(action,...boxes)=>{const x=f.locator(`form[action="${action}"]:visible`).last();for(const b of boxes)await x.locator(`[name=${b}]`).check();await x.locator('button').click()};
  if(scene)await p.selectOption('#scene',scene);await p.waitForTimeout(200);await h.free();await f.locator('body').waitFor();return h};
const all={
  async control(b){
    const h=await visit(b),{p,f}=h;await h.is('runs in Auto',s=>s.mode=='Automatic'&&s.observed_stage>0&&s.stay_state=='On');
    await f.locator('[data-press="23"]').click();await h.is('Power key switches off',s=>s.mode=='Off'&&s.observed_stage===0);await f.locator('[data-press="23"]').click();await h.is('Power key switches on',s=>s.mode!='Off');
    await f.locator('[data-view=advanced]').click();for(const i of['air','fan','disp','water','care','wl','dev'])await h.fold(i);
    await f.locator('[data-k=mode][data-v="1"]').click();await f.locator('[data-k=stage][data-v="3"]').click();await h.is('Manual at 3',s=>s.mode=='Manual'&&s.observed_stage==3);await h.till('the page around it agrees',async()=>/hoher/.test(await p.innerText('#speed')));
    await f.locator('[data-k=target][data-d="1"]').click();await h.is('target',s=>s.target==55);await f.locator('[data-k=fix_humidity][data-d="1"]').click();await h.is('correction',s=>s.fix_humidity==1);await f.locator('[data-k=timer][data-v="1"]').click();await h.is('timer',s=>s.timer==1);
    for(const k of['dim','running_black','restart']){await f.locator(`[data-k=${k}]`).first().click();await h.is(k,s=>s[k]===true)}
    await f.locator('[data-k=running_black]').click();await f.locator('[data-k=restart_every][data-v="1"]').click();await h.is('every minute',s=>s.restart_every==1);
    ck('curves',await f.locator('[data-pick]').count()>0);
    await p.check('#dry');await h.is('empty tank: WATER',s=>s.water,15000);await h.text('#notice',/Wasser nachfüllen/i);await p.uncheck('#dry');await p.click('[data-min="10"]');await h.is('continues after refilling',s=>!s.water&&s.observed_stage==3,15000);
    await p.check('#lid');await h.is('open housing: E1',s=>s.error=='E1'&&s.mode=='Off');await p.uncheck('#lid');await h.is('E1 clears',s=>s.error=='None');
    await p.check('#blocked');await f.locator('[data-k=mode][data-v="1"]').click();await h.is('blocked fan: E2',s=>s.error=='E2',20000);await p.uncheck('#blocked');await p.waitForTimeout(5500);
    await f.locator('[data-k=mode][data-v="0"]').click();await f.locator('[data-k=mode][data-v="1"]').click();await h.is('runs again',s=>s.error=='None'&&s.observed_stage==3,20000);
    await p.click('#cleaning');await h.is('cleaning due',s=>s.service_due);await f.locator('[data-k=service]').click();await h.is('reminder starts again',s=>!s.service_due&&s.service_days>13);
    await p.fill('#humidity','70');await h.is('damp room',s=>s.humidity>68);await p.fill('#temperature','30');await h.is('warm room',s=>s.temperature>29);
    await f.locator('[data-k=timer][data-v="1"]').click();await h.is('timer again',s=>s.timer==1);await p.click('[data-min="60"]');await h.is('timer switched off',s=>s.mode=='Off',12000);
    await f.locator('a[href="/venta/diagnostics"]').click();ck('raw data',/B138/.test(await p.innerText('#text pre')));await p.click('#text button');
    await f.locator('[data-view=esphome]').click();await f.locator('#esp').click();await h.till('ESPHome opens',async()=>/:8080/.test(await p.innerText('#url')));await p.click('#open');await h.till('and closes',async()=>!/:8080/.test(await p.innerText('#url')));await f.locator('[data-view=esphome]').waitFor();
    for(const l of['fr','uk','en']){await p.selectOption('.top #lang',l);await h.till('language '+l,async()=>await f.locator('#lang').inputValue()==l);}await f.locator('#lang').selectOption('de');await h.till('language back',async()=>/Netzstecker/.test(await p.innerText('#cut')));
    return h},
  async settings(b){
    const h=await visit(b),{p,f}=h;await h.login('wrong-one');await h.text('#msg',/Falsches/);await h.login();await h.is('unlocked',s=>s.unlocked);
    for(const i of['wifi','pass','keep','orig','stay','upd','log','help'])await h.fold(i);await h.till('log lines',async()=>await f.locator('#log time').count()>5);
    await p.click('#update');await h.till('update refused with a reason',async()=>/protected/.test(await p.innerText('#note')));
    await h.is('still on',s=>s.mode=='Automatic');await f.locator('[data-tab=home]').click();await h.fold('fan');await f.locator('[data-k=mode][data-v="0"]').click();await h.is('off',s=>s.mode=='Off'&&s.observed_stage===0);await p.waitForTimeout(3500);await f.locator('[data-tab=settings]').click();
    await f.locator('input[type=file]').click();ck('no backup yet',/noch keine Sicherung/.test(await p.innerText('#files')));await p.click('#files .close');
    const ready=x=>h.till('backup '+x,async()=>/Sicherung ist fertig/.test(await p.innerText('#note')),9000);
    await h.send('/setup/backup');await ready('program');await p.click('#note button');await p.waitForTimeout(300);await h.send('/setup/recovery-private','consent');await ready('complete');
    for(const [file,re] of[['app',/nur das Programm/],['private',/passt zu diesem Gerät/]]){await f.locator('input[type=file]').click();await p.locator('#files .btn',{hasText:file}).first().click();await f.locator('form[data-upload] button').click();await h.text('#msg',re,15000)}
    await f.locator('form[action="/setup/overwrite"] button.danger').first().click();await h.is('overwriting allowed',s=>s.overwrite==1);
    await h.send('/setup/report');await h.till('report',async()=>/AH510/.test(await p.innerText('#text pre')));await p.click('#text button');
    await f.locator('#cfg').click();ck('note for the installation page',/Installationsseite/.test(await p.innerText('#note')));
    await p.click('#update');await h.cover(/startet neu/);await h.free();await h.is('replaced by the update',s=>s.alone&&!s.confirm_model);await h.is('new version selected',s=>s.stay_state=='On'||s.stay_state=='Checking');await p.click('[data-min="10"]');await h.is('proven',s=>s.stay_state=='On');
    await p.click('#hold');await h.cover(/startet neu/);await p.waitForTimeout(12000);await h.free();await h.is('previous version runs',s=>s.alone);
    await h.login();await h.is('unlocked again',s=>s.unlocked);await h.fold('pass');await f.locator('details summary',{hasText:'Passwort ändern'}).click();await f.locator('form[action="/setup/password"] [name=password]').fill('my-own-word');await f.locator('[name=repeat]').fill('my-own-word');await f.locator('form[action="/setup/password"] button').click();await h.is('own password',s=>!s.default_password);
    await p.waitForTimeout(4000);await p.click('#cut');await h.cover(/keinen Strom/);await h.free();await h.login('my-own-word');await h.is('password kept without power',s=>s.unlocked);
    await h.fold('stay');await h.till('restart offered',async()=>await f.locator('form[action="/setup/restart"]').count());await h.send('/setup/restart');await h.cover(/startet neu/);await h.free();
    await h.login('my-own-word');await h.is('unlocked 3',s=>s.unlocked);await h.fold('keep');await h.send('/setup/erase','accept');await h.is('erased',s=>s.kept=='Erased');return h},
  async network(b){
    const h=await visit(b),{p,f}=h;await f.locator('[data-press="23"]').click();await h.is('off',s=>s.mode=='Off'&&s.observed_stage===0);await h.login();await h.is('unlocked',s=>s.unlocked);await p.waitForTimeout(3000);
    await h.fold('wifi');await f.locator('details summary',{hasText:'Feste Adresse'}).click();await f.locator('[name=ip]').fill('192.168.77.40');await f.locator('form[action="/setup/address"] button').last().click();
    await h.till('address bar',async()=>/77\.40/.test(await p.innerText('#url')),12000);await h.is('on trial, still unlocked',s=>s.address_trial&&s.unlocked);await f.locator('[data-k=keep_address]').click();await h.is('kept',s=>s.address_fixed&&!s.address_trial);
    await p.waitForTimeout(2500);await h.fold('wifi');await h.send('/setup/hotspot');await h.cover(/eigenes WLAN/);await p.click('#cover .main');await h.till('sign-in window',async()=>/4\.3\.2\.1/.test(await f.locator('#address').inputValue()));await p.click('#open');
    await h.is('one phone in the hotspot',s=>s.hotspot&&s.clients.length==1&&s.clients[0].self,12000);await f.locator('[data-tab=settings]').click();await h.fold('wifi');
    const enter=async x=>{await f.locator('[name=ssid]').fill(x);await f.locator('form[action="/setup/wifi"] [name=password]').fill('any-password');await f.locator('form[action="/setup/wifi"] button').click()};
    await enter('Wrong-WiFi');await p.waitForTimeout(1500);await p.click('[data-min="1"]');await h.cover(/Hotspot ist aus/);await p.click('#cover .main');await h.is('wrong name: back in the previous Wi-Fi',s=>s.join_failed&&s.link.ssid=='Home-WiFi',12000);
    await p.waitForTimeout(1500);await h.is('still unlocked at the old address',s=>s.unlocked);await f.locator('[data-tab=settings]').click();await h.fold('wifi');await enter('Guest-WiFi');await h.cover(/andere Adresse/);await p.click('#cover .main');await h.is('in the other Wi-Fi',s=>s.link&&s.link.ssid=='Guest-WiFi',12000);return h},
  async dashboard(b){
    const h=await visit(b),{p,f}=h;await f.locator('[data-view=esphome]').click();await f.locator('#esp').click();
    const row=n=>f.locator('.entity-row').filter({has:p.locator(`xpath=.//div[normalize-space()="${n}"]`)}).first(),shows=(n,re,ms)=>h.till(n+' '+re,async()=>re.test(await row(n).innerText({timeout:300})),ms);
    await h.till('all entities',async()=>await f.locator('.entity-row').count()==49);await shows('Humidity',/4\d\.\d %/);await shows('IP address',/192\.168\.77\.10/);
    const log=re=>h.till('log '+re,async()=>re.test(await f.locator('esp-log').evaluate(e=>e.shadowRoot.textContent)),6000);await log(/ago\)/);
    await row('Mode').locator('select').selectOption('Manual');await h.is('mode',s=>s.mode=='Manual');await row('Fan speed').locator('input').evaluate(e=>{e.value=3;e.dispatchEvent(new Event('input',{bubbles:true}));e.dispatchEvent(new Event('change',{bubbles:true}))});await h.is('fan speed',s=>s.observed_stage==3);await shows('Actual fan speed',/3/);
    await row('Switch-off timer').locator('input').evaluate(e=>{e.value=1.5;e.dispatchEvent(new Event('input',{bubbles:true}));e.dispatchEvent(new Event('change',{bubbles:true}))});await h.is('timer',s=>s.timer==1.5);await shows('Time until switch-off',/(89|90) min/,12000);
    await row('Display black while running').locator('input,[role=switch],esp-switch').first().click();await h.is('black',s=>s.running_black);await h.till('Display on follows',async()=>await row('Display on').locator('.binary_sensor_off').count(),18000);
    await row('Lock keys on the device').locator('select').selectOption('Only Power works');await shows('Lock keys on the device',/Free/);await row('Log level').locator('select').selectOption('WARN');await h.till('level kept',async()=>await row('Log level').locator('select').inputValue()=='WARN');
    await p.check('#dry');await h.till('Refill water',async()=>await row('Refill water').locator('.binary_sensor_on').count(),15000);await p.uncheck('#dry');
    await row('Switch off').locator('button').click();await h.is('off',s=>s.mode=='Off'&&s.observed_stage===0);
    await p.waitForTimeout(3500);await p.click('#cut');await h.cover(/keinen Strom/);await h.free();await h.till('connects again',async()=>await f.locator('#beat.connected').count()&&/seconds/.test(await f.locator('header').innerText()));await shows('Reason of the last restart',/Power/);
    ck('stays on the page',/:8080/.test(await p.innerText('#url')));await h.is('settings kept',s=>s.running_black);
    const back=row('Return to Venta Original Firmware (press twice)').locator('button'),notice=re=>shows('Return to Venta Original Firmware',re);
    await h.till('return possible',async()=>!/Not possible/.test(await row('Return to Venta Original Firmware').innerText()),9000);await back.click();await notice(/again within/);await p.waitForTimeout(2500);await back.click();await h.cover(/läuft/);return h},
  async starts(b){
    const h=await visit(b,'first'),{p,f}=h;await h.is('first start',s=>s.confirm_model&&s.stay_state=='Trial');await h.login();await h.send('/setup/model');await h.is('confirmed',s=>!s.confirm_model&&s.fan=='ready');
    await p.click('[data-min="60"]');await h.cover(/Venta Original Firmware läuft|läuft die Venta Original/);await p.click('#cover .main');await h.free();await h.is('installed again, settings kept',s=>!s.confirm_model);
    await p.selectOption('#scene','other');await p.waitForTimeout(300);await h.free();await h.is('unknown model',s=>s.identity=='unknown'&&s.fan=='locked');await f.locator('[name=password]').fill('venta-esphome');await f.locator('form[action="/login"] button').click();await h.till('report shown',async()=>/demo/.test(await f.locator('#report').inputValue()));
    await f.locator('a',{hasText:'GitHub'}).first().click();ck('no request with invented data',/erfunden/.test(await p.innerText('#note')));await h.send('/setup/recovery-private','consent');await h.till('copy of an unknown model',async()=>/Sicherung ist fertig/.test(await p.innerText('#note')));
    await h.send('/setup/risk','accept');await h.is('own risk',s=>s.risk&&s.fan=='ready',12000);await h.fold('fan');await f.locator('[data-k=mode][data-v="1"]').click();await h.is('fan at own risk',s=>s.observed_stage==1);
    await p.selectOption('#scene','hotspot');await p.waitForTimeout(300);await h.free();ck('starts with the sign-in window',/Anmeldefenster/.test(await p.innerText('#url')));await p.click('#open');await h.is('own hotspot',s=>s.hotspot&&s.wifi_choice);
    await p.selectOption('#scene','updated');await p.waitForTimeout(300);await h.free();await h.is('without the original',s=>s.alone&&s.stay_state=='On');return h}};
(async()=>{const b=await chromium.launch({channel:process.env.BROWSER_CHANNEL||undefined});
  await Promise.all((parts.length?parts:Object.keys(all)).map(async k=>{const t=Date.now();try{const h=await all[k](b);ck(k+': errors',!h.errors.length,h.errors.slice(0,3))}catch(e){ck(k,false,String(e).slice(0,500))}console.log(k,Math.round((Date.now()-t)/1000)+' s')}));
  await b.close();console.log(n-bad,'of',n,'passed');process.exit(bad?1:0)})();
